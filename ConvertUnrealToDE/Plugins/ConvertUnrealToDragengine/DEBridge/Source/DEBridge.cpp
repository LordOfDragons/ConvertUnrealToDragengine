// DEBridge Implementation
// Isolated from Unreal's memory management

#include "../Include/DEBridge.h"
#include "../Include/NullScriptModule.h"
#include "../Include/NullInputModule.h"
#include "../Include/NullCrashRecoveryModule.h"

#include <dragengine/deEngine.h>
#include <dragengine/app/deOSWindows.h>
#include <dragengine/resources/model/deModel.h>
#include <dragengine/resources/model/deModelBuilder.h>
#include <dragengine/resources/model/deModelManager.h>
#include <dragengine/resources/model/deModelTexture.h>
#include <dragengine/resources/model/deModelBone.h>
#include <dragengine/resources/model/deModelWeight.h>
#include <dragengine/resources/animation/deAnimation.h>
#include <dragengine/resources/animation/deAnimationBuilder.h>
#include <dragengine/resources/animation/deAnimationManager.h>
#include <dragengine/systems/deInputSystem.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/model/deBaseModelModule.h>
#include <dragengine/systems/modules/animation/deBaseAnimationModule.h>
#include <dragengine/resources/deFileResourceManager.h>
#include <dragengine/filesystem/deVirtualFileSystem.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/common/string/decString.h>
#include <delauncher/delLauncher.h>
#include <delauncher/engine/delEngineInstanceDirect.h>

#include <string>
#include <map>

namespace DEBridge
{
	// Thread-local error storage
	thread_local std::string g_lastError;
	
	// Temporary storage for moves being built (keeps Ref alive until FinalizeMove)
	thread_local std::map<void*, deAnimationMove::Ref> g_pendingMoves;

	void SetLastError(const char* error)
	{
		g_lastError = error ? error : "";
	}
	
	// Adapter class: bridges DEBridge::ModelBuilder to deModelBuilder
	class ModelBuilderAdapter : public deModelBuilder
	{
	private:
		ModelBuilder* builder;
		
	public:
		ModelBuilderAdapter(ModelBuilder* b) : builder(b) {}
		
		void BuildModel(deModel* model) override
		{
			// Call DEBridge builder (which calls DEBridge helpers)
			builder->BuildModel(static_cast<void*>(model));
		}
	};
	
	// Adapter class: bridges DEBridge::AnimationBuilder to deAnimationBuilder
	class AnimationBuilderAdapter : public deAnimationBuilder
	{
	private:
		AnimationBuilder* builder;
		
	public:
		AnimationBuilderAdapter(AnimationBuilder* b) : builder(b) {}
		
		void BuildAnimation(deAnimation* animation) override
		{
			// Call DEBridge builder (which calls DEBridge helpers)
			builder->BuildAnimation(static_cast<void*>(animation));
		}
	};

	// Engine implementation
	class Engine::Impl
	{
	public:
		delLauncher* launcher;
		delEngineInstance::Ref engineInstance;
		deEngine* engine;
		bool running;
		HMODULE foxDll;
		decString pathDragengine;

		Impl() : launcher(nullptr), engine(nullptr), running(false), foxDll(nullptr) {}
		~Impl()
		{
			if (engineInstance)
			{
				engineInstance = nullptr;
			}
			if (launcher)
			{
				delete launcher;
				launcher = nullptr;
			}
			if (foxDll)
			{
				FreeLibrary(foxDll);
				foxDll = nullptr;
			}
		}
	};

	Engine::Engine() : pImpl(new Impl()) {}
	Engine::~Engine() { delete pImpl; }

	decString pGetLastError()
	{
		const DWORD le = GetLastError();
		if (le == 0)
		{
			return decString("<no last error>");
		}

		LPWSTR buf = nullptr;
		size_t size = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
			| FORMAT_MESSAGE_IGNORE_INSERTS, NULL, le, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			(LPSTR)&buf, 0, NULL);

		decString message = deOSWindows::WideToUtf8(buf);
		LocalFree(buf);

		return message;
	}

	Engine* Engine::Create(const char* loggerName, const char* dataDirectory)
	{
		try
		{
			Engine* engine = new Engine();
			
			// find dragengine
			engine->pImpl->pathDragengine = deOSWindows::GetRegistryValue("SOFTWARE\\Drag[en]gine", "PathEngine", "");
			
			// Preload fox-1.7.dll explicitly before creating launcher
			// This is needed because demodules.dll depends on it but Windows can't find it when loaded as a plugin
			decString foxDllPath = engine->pImpl->pathDragengine + "\\Launchers\\Bin\\fox-1.7.dll";
			engine->pImpl->foxDll = LoadLibraryA(foxDllPath);
			if (!engine->pImpl->foxDll)
			{
				SetLastError(decString::Formatted("Failed to preload fox-1.7.dll from: {0} (Error: {1})",
					foxDllPath, pGetLastError()));
				return nullptr;
			}
			
			// Create launcher
			engine->pImpl->launcher = new delLauncher("UEConvert", loggerName);
			engine->pImpl->launcher->AddFileLogger(loggerName);
			
			// Set engine instance factory
			engine->pImpl->launcher->SetEngineInstanceFactory(delEngineInstanceDirect::Factory::Ref::New());
			
			// Prepare launcher
			engine->pImpl->launcher->Prepare();
			
			// Create engine instance
			engine->pImpl->engineInstance = engine->pImpl->launcher->GetEngineInstanceFactory()
				.CreateEngineInstance(*engine->pImpl->launcher, loggerName);
			
			if (!engine->pImpl->engineInstance)
			{
				SetLastError("Failed to create engine instance");
				delete engine;
				return nullptr;
			}
			
			// Start the engine (creates OS, engine, loads modules)
			if (!engine->pImpl->engineInstance->StartEngine())
			{
				SetLastError("Failed to start engine instance");
				delete engine;
				return nullptr;
			}
			
			// Register null modules
			deEngine* engEngine = engine->pImpl->engineInstance.StaticCast<delEngineInstanceDirect>()->GetEngine();
			if (!engEngine)
			{
				SetLastError("Failed to get engine from engine instance");
				delete engine;
				return nullptr;
			}
			
			deModuleSystem* moduleSystem = engEngine->GetModuleSystem();

			auto nullCrashModule = NullCrashRecoveryModule::cModule::Ref::New(moduleSystem);
			nullCrashModule->LoadModule();
			moduleSystem->AddModule(nullCrashModule);

			auto nullInputModule = NullInputModule::cModule::Ref::New(moduleSystem);
			nullInputModule->LoadModule();
			moduleSystem->AddModule(nullInputModule);

			auto nullScriptModule = NullScriptModule::cModule::Ref::New(moduleSystem);
			nullScriptModule->LoadModule();
			moduleSystem->AddModule(nullScriptModule);

			// We have to set a cache application identifier for the game. The identifier is stored
			// in the "project.xml" file.
			// TODO - Generate "project.xml" in the data directory and read the identifier from
			//        there instead of hardcoding it here
			auto identifier = decUuid::Random();
			engine->pImpl->engineInstance->SetCacheAppID(identifier.ToHexString(false));

			// Load engine modules (loads the engine and game modules, must be called after StartEngine)
			engine->pImpl->engineInstance->LoadModules();

			// Activate game profile. This activates the modules and applies profile settings to the engine
			const auto &gameProfile = engine->pImpl->launcher->GetGameManager().GetDefaultProfile();
			gameProfile->Activate(*engine->pImpl->launcher, engine->pImpl->engineInstance);

			// Activate null modules
			engine->pImpl->engineInstance->ActivateModule("NullInput", "");
			engine->pImpl->engineInstance->ActivateModule("NullCrashRecovery", "");
			engine->pImpl->engineInstance->ActivateModule("NullScript", "");

			// Set the data directory. This is the same as for exporting
			engine->pImpl->engineInstance->SetDataDirectory(dataDirectory);

			// Set up virtual file system. We can use a minimal setup here but the data directory
			// has to be writeable for storing converted files into it
			engine->pImpl->engineInstance->VFSAddDiskDir("/", dataDirectory, false);

			// Do not capture input devices
			engEngine->GetInputSystem()->SetCaptureInputDevices(false);

			// Create a render window. Still required for the time being
			engine->pImpl->engineInstance->CreateRenderWindow(1, 1, false, "UEConvert", "");

			// Start running the game engine in non-blocking mode. This is enough for what we
			// are using it here. We are responsible to call RunSingleFrame() if we need an engine
			// module to do something which is potentially asynchronous
			if(!engEngine->StartRun("/scripts", "1.0", "GameApp"))
			{
				SetLastError("Failed to start engine run");
				delete engine;
				return nullptr;
			}

			// We do a single update just in case
			engEngine->RunSingleFrame();
			
			// Get engine
			engine->pImpl->engine = engEngine;
			engine->pImpl->running = true;
			return engine;
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
			return nullptr;
		}
		catch (const std::exception& e)
		{
			SetLastError(e.what());
			return nullptr;
		}
		catch (...)
		{
			SetLastError("Unknown exception in Engine::Create");
			return nullptr;
		}
	}

	void Engine::Destroy(Engine* engine)
	{
		delete engine;
	}

	EngineHandle Engine::GetHandle() const
	{
		return pImpl->engine;
	}

	bool Engine::IsRunning() const
	{
		return pImpl->running;
	}

	void* Engine::GetModelManager() const
	{
		return pImpl->engine ? pImpl->engine->GetModelManager() : nullptr;
	}

	void* Engine::GetAnimationManager() const
	{
		return pImpl->engine ? pImpl->engine->GetAnimationManager() : nullptr;
	}

	void* Engine::GetVirtualFileSystem() const
	{
		return pImpl->engine ? pImpl->engine->GetVirtualFileSystem() : nullptr;
	}

	deEngine* Engine::GetInternalEngine() const
	{
		return pImpl->engine;
	}

	// Model implementation - uses manager with builder pattern
	ModelHandle Model::Create(Engine* engine, const char* vfsPath, ModelBuilder* builder)
	{
		try
		{
			if (!engine || !vfsPath || !builder)
			{
				SetLastError("Invalid parameters to Model::Create");
				return nullptr;
			}

			deEngine* de = static_cast<deEngine*>(engine->GetHandle());
			if (!de)
			{
				SetLastError("Invalid engine handle");
				return nullptr;
			}

			// Create adapter and use manager to create model
			ModelBuilderAdapter adapter(builder);
			deModelManager& modelMgr = *de->GetModelManager();
			deModel::Ref model = modelMgr.CreateModel(vfsPath, adapter);
			
			// Transfer ownership to caller
			model->AddReference();
			return model.operator->();
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
			return nullptr;
		}
		catch (const std::exception& e)
		{
			SetLastError(e.what());
			return nullptr;
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::Create");
			return nullptr;
		}
	}

	void* Model::BeginLOD(ModelHandle model)
	{
		try
		{
			if (!model)
			{
				SetLastError("Invalid model handle");
				return nullptr;
			}

			deModel* demodel = static_cast<deModel*>(model);
			
			// Create LOD - uses standard allocators (DEBridge context)
			deModelLOD::Ref lod = deModelLOD::Ref::New();
			demodel->AddLOD(std::move(lod));
			int lodIndex = demodel->GetLODCount() - 1;
			
			// Return pointer to the LOD just added
			return demodel->GetLODAt(lodIndex).operator->();
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
			return nullptr;
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::BeginLOD");
			return nullptr;
		}
	}

	void Model::AddVertices(ModelHandle model, int lodIndex, const Vertex* vertices, int count)
	{
		try
		{
			if (!model || !vertices || count <= 0 || lodIndex < 0)
			{
				SetLastError("Invalid parameters to Model::AddVertices");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			if (lodIndex >= demodel->GetLODCount())
			{
				SetLastError("Invalid LOD index");
				return;
			}

			deModelLOD& lod = demodel->GetLODAt(lodIndex);
			
			// Add vertices - all allocations use standard allocators (DEBridge context)
			for (int i = 0; i < count; i++)
			{
				const Vertex& v = vertices[i];
				deModelVertex vertex;
				vertex.SetPosition(decVector(v.x, v.y, v.z));
				lod.GetVertices().Add(vertex);
			}
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::AddVertices");
		}
	}

	void Model::AddTriangles(ModelHandle model, int lodIndex, const Triangle* triangles, int count)
	{
		try
		{
			if (!model || !triangles || count <= 0 || lodIndex < 0)
			{
				SetLastError("Invalid parameters to Model::AddTriangles");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			if (lodIndex >= demodel->GetLODCount())
			{
				SetLastError("Invalid LOD index");
				return;
			}

			deModelLOD& lod = demodel->GetLODAt(lodIndex);
			
			int normalCount = 0;
			int tangentCount = 0;
			int texCoordCount = 0;
			
			// Add faces - all allocations use standard allocators (DEBridge context)
			for (int i = 0; i < count; i++)
			{
				const Triangle& tri = triangles[i];
				deModelFace face;
				face.SetVertex1(tri.v0);
				face.SetVertex2(tri.v1);
				face.SetVertex3(tri.v2);
				face.SetNormal1(tri.n0);
				face.SetNormal2(tri.n1);
				face.SetNormal3(tri.n2);
				face.SetTangent1(tri.t0);
				face.SetTangent2(tri.t1);
				face.SetTangent3(tri.t2);
				face.SetTextureCoordinates1(tri.tc0);
				face.SetTextureCoordinates2(tri.tc1);
				face.SetTextureCoordinates3(tri.tc2);
				face.SetFaceNormal(decVector(tri.fnX, tri.fnY, tri.fnZ));
				face.SetFaceTangent(decVector(tri.ftX, tri.ftY, tri.ftZ));
				lod.GetFaces().Add(face);
				
				normalCount = decMath::max(normalCount, tri.n0 + 1);
				normalCount = decMath::max(normalCount, tri.n1 + 1);
				normalCount = decMath::max(normalCount, tri.n2 + 1);
				
				tangentCount = decMath::max(tangentCount, tri.t0 + 1);
				tangentCount = decMath::max(tangentCount, tri.t1 + 1);
				tangentCount = decMath::max(tangentCount, tri.t2 + 1);
				
				texCoordCount = decMath::max(texCoordCount, tri.tc0 + 1);
				texCoordCount = decMath::max(texCoordCount, tri.tc1 + 1);
				texCoordCount = decMath::max(texCoordCount, tri.tc2 + 1);
			}
			
			lod.SetNormalCount(normalCount);
			lod.SetTangentCount(tangentCount);
			lod.SetTextureCoordinatesCount(texCoordCount);
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::AddTriangles");
		}
	}

	void Model::AddTexCoordSet(ModelHandle model, const char* setName, const TexCoord* coords, int count, int lodIndex)
	{
		try
		{
			if (!model || !setName || !coords || count <= 0 || lodIndex < 0)
			{
				SetLastError("Invalid parameters to Model::AddTexCoordSet");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			if (lodIndex >= demodel->GetLODCount())
			{
				SetLastError("Invalid LOD index");
				return;
			}

			deModelLOD& lod = demodel->GetLODAt(lodIndex);
			
			// Add texture coordinate set name to model if not already present
			bool found = false;
			for (int i = 0; i < demodel->GetTextureCoordinatesSets().GetCount(); i++)
			{
				if (demodel->GetTextureCoordinatesSets().GetAt(i) == setName)
				{
					found = true;
					break;
				}
			}
			if (!found)
			{
				demodel->GetTextureCoordinatesSets().Add(setName);
			}
			
			// Add texture coordinate set - all allocations use standard allocators (DEBridge context)
			deModelTextureCoordinatesSet tcSet;
			for (int i = 0; i < count; i++)
			{
				const TexCoord& tc = coords[i];
				tcSet.GetTextureCoordinates().Add(decVector2(tc.u, tc.v));
			}
			lod.GetTextureCoordinatesSets().Add(std::move(tcSet));
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::AddTexCoordSet");
		}
	}

	void Model::AddTexture(ModelHandle model, const char* name, int width, int height)
	{
		try
		{
			if (!model || !name || width <= 0 || height <= 0)
			{
				SetLastError("Invalid parameters to Model::AddTexture");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			
			// Create texture - uses standard allocators (DEBridge context)
			deModelTexture::Ref texture = deModelTexture::Ref::New(name, width, height);
			demodel->AddTexture(std::move(texture));
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::AddTexture");
		}
	}

	void Model::AddBone(ModelHandle model, const char* name, int parentIndex, const BoneTransform& transform)
	{
		try
		{
			if (!model || !name)
			{
				SetLastError("Invalid parameters to Model::AddBone");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			
			// Create bone - uses standard allocators (DEBridge context)
			deModelBone::Ref bone = deModelBone::Ref::New(name);
			bone->SetParent(parentIndex);
			bone->SetPosition(decVector(transform.px, transform.py, transform.pz));
			bone->SetOrientation(decQuaternion(transform.qx, transform.qy, transform.qz, transform.qw));
			
			demodel->AddBone(std::move(bone));
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::AddBone");
		}
	}

	void Model::SetVertexWeights(ModelHandle model, int lodIndex, int vertexIndex, const VertexWeight* weights, int count)
	{
		try
		{
			if (!model || lodIndex < 0 || vertexIndex < 0 || !weights || count <= 0)
			{
				SetLastError("Invalid parameters to Model::SetVertexWeights");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			if (lodIndex >= demodel->GetLODCount())
			{
				SetLastError("Invalid LOD index");
				return;
			}

			deModelLOD& lod = demodel->GetLODAt(lodIndex);
			if (vertexIndex >= lod.GetVertices().GetCount())
			{
				SetLastError("Invalid vertex index");
				return;
			}

			// Set weight set index on vertex
			deModelVertex& vertex = lod.GetVertices().GetAt(vertexIndex);
			vertex.SetWeightSet(vertexIndex);  // Weight set index = vertex index

			// Add weights - uses standard allocators (DEBridge context)
			for (int i = 0; i < count; i++)
			{
				const VertexWeight& vw = weights[i];
				lod.GetWeights().Add(deModelWeight(vw.boneIndex, vw.weight));
			}
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::SetVertexWeights");
		}
	}

	void Model::SetWeightCounts(ModelHandle model, int lodIndex, const int* groupCounts, int groupCount)
	{
		try
		{
			if (!model || lodIndex < 0 || !groupCounts || groupCount <= 0)
			{
				SetLastError("Invalid parameters to Model::SetWeightCounts");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			if (lodIndex >= demodel->GetLODCount())
			{
				SetLastError("Invalid LOD index");
				return;
			}

			deModelLOD& lod = demodel->GetLODAt(lodIndex);
			
			// Add weight group counts - uses standard allocators (DEBridge context)
			for (int i = 0; i < groupCount; i++)
			{
				lod.GetWeightGroups().Add(groupCounts[i]);
			}
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::SetWeightCounts");
		}
	}

	void Model::Save(Engine* engine, ModelHandle model, const char* vfsPath)
	{
		try
		{
			if (!engine || !model || !vfsPath)
			{
				SetLastError("Invalid parameters to Model::Save");
				return;
			}

			deEngine* de = static_cast<deEngine*>(engine->GetHandle());
			if (!de)
			{
				SetLastError("Invalid engine handle");
				return;
			}

			deModel* demodel = static_cast<deModel*>(model);
			deModelManager& modelMgr = *de->GetModelManager();
			
			// Get model module
			deBaseModelModule* modelModule = (deBaseModelModule*)de->GetModuleSystem()->GetModuleAbleToLoad(
				deModuleSystem::emtModel, vfsPath);
			
			if (!modelModule)
			{
				SetLastError("No model module found");
				return;
			}
			
			// Save model
			decBaseFileWriter::Ref writer = modelMgr.OpenFileForWriting(*de->GetVirtualFileSystem(), vfsPath);
			modelModule->SaveModel(*writer, *demodel);
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (const std::exception& e)
		{
			SetLastError(e.what());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Model::Save");
		}
	}

	void Model::Release(ModelHandle model)
	{
		if (model)
		{
			deModel* demodel = static_cast<deModel*>(model);
			demodel->FreeReference();
		}
	}

	// Animation implementation - uses manager with builder pattern
	AnimationHandle Animation::Create(Engine* engine, const char* vfsPath, AnimationBuilder* builder)
	{
		try
		{
			if (!engine || !vfsPath || !builder)
			{
				SetLastError("Invalid parameters to Animation::Create");
				return nullptr;
			}

			deEngine* de = static_cast<deEngine*>(engine->GetHandle());
			if (!de)
			{
				SetLastError("Invalid engine handle");
				return nullptr;
			}

			// Create adapter and use manager to create animation
			AnimationBuilderAdapter adapter(builder);
			deAnimationManager& animMgr = *de->GetAnimationManager();
			deAnimation::Ref animation = animMgr.CreateAnimation(vfsPath, adapter);
			
			// Transfer ownership to caller
			animation->AddReference();
			return animation.operator->();
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
			return nullptr;
		}
		catch (const std::exception& e)
		{
			SetLastError(e.what());
			return nullptr;
		}
		catch (...)
		{
			SetLastError("Unknown exception in Animation::Create");
			return nullptr;
		}
	}

	// Helper function: Create move - uses standard allocators (DEBridge context)
	void* Animation::CreateMove(AnimationHandle animation, const char* moveName, float playtime, float fps)
	{
		try
		{
			if (!animation || !moveName)
			{
				SetLastError("Invalid parameters to Animation::CreateMove");
				return nullptr;
			}

			// Create move - uses standard allocators (DEBridge context)
			deAnimationMove::Ref move = deAnimationMove::Ref::New();
			move->SetName(moveName);
			move->SetPlaytime(playtime);
			move->SetFPS(fps);
			
			// Store in pending map to keep alive until FinalizeMove
			void* ptr = move.operator->();
			g_pendingMoves[ptr] = std::move(move);
			return ptr;
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
			return nullptr;
		}
		catch (...)
		{
			SetLastError("Unknown exception in Animation::CreateMove");
			return nullptr;
		}
	}

	// Helper function: Add keyframes to a move - uses standard allocators (DEBridge context)
	void Animation::AddKeyframes(void* move, const Keyframe* keyframes, int count)
	{
		try
		{
			if (!move || !keyframes || count <= 0)
			{
				SetLastError("Invalid parameters to Animation::AddKeyframes");
				return;
			}

			deAnimationMove* demove = static_cast<deAnimationMove*>(move);
			
			// Create keyframe list for this move - uses standard allocators (DEBridge context)
			deAnimationMove::KeyframeListRef keyframeList = deAnimationMove::KeyframeListRef::New();
			
			// Add keyframes
			for (int i = 0; i < count; i++)
			{
				const Keyframe& kf = keyframes[i];
				
				deAnimationKeyframe keyframe;
				keyframe.SetTime(kf.time);
				keyframe.SetPosition(decVector(kf.x, kf.y, kf.z));
				keyframe.SetRotation(decVector(kf.rx, kf.ry, kf.rz)); // euler angles in radians
				keyframe.SetScale(decVector(kf.sx, kf.sy, kf.sz));
				
				keyframeList->Add(keyframe);
			}
			
			// Add keyframe list to move
			demove->AddKeyframeList(std::move(keyframeList));
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Animation::AddKeyframes");
		}
	}

	// Helper function: Finalize move and add to animation
	void Animation::FinalizeMove(AnimationHandle animation, void* move)
	{
		try
		{
			if (!animation || !move)
			{
				SetLastError("Invalid parameters to Animation::FinalizeMove");
				return;
			}

			deAnimation* deanim = static_cast<deAnimation*>(animation);
			
			// Retrieve move from pending map
			auto it = g_pendingMoves.find(move);
			if (it == g_pendingMoves.end())
			{
				SetLastError("Move not found in pending map");
				return;
			}
			
			// Transfer move to animation
			deAnimationMove::Ref moveRef = std::move(it->second);
			g_pendingMoves.erase(it);
			deanim->AddMove(std::move(moveRef));
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Animation::FinalizeMove");
		}
	}

	void Animation::Save(Engine* engine, AnimationHandle animation, const char* vfsPath)
	{
		try
		{
			if (!engine || !animation || !vfsPath)
			{
				SetLastError("Invalid parameters to Animation::Save");
				return;
			}

			deEngine* de = static_cast<deEngine*>(engine->GetHandle());
			if (!de)
			{
				SetLastError("Invalid engine handle");
				return;
			}

			deAnimation* deanim = static_cast<deAnimation*>(animation);
			deAnimationManager& animMgr = *de->GetAnimationManager();
			
			// Get animation module
			deBaseAnimationModule* animModule = (deBaseAnimationModule*)de->GetModuleSystem()->GetModuleAbleToLoad(
				deModuleSystem::emtAnimation, vfsPath);
			
			if (!animModule)
			{
				SetLastError("No animation module found");
				return;
			}
			
			// Save animation
			decBaseFileWriter::Ref writer = animMgr.OpenFileForWriting(*de->GetVirtualFileSystem(), vfsPath);
			animModule->SaveAnimation(*writer, *deanim);
			
			SetLastError(nullptr); // Success
		}
		catch (const deException& e)
		{
			SetLastError(DEJoin(e.FormatOutput(), "\n").GetString());
		}
		catch (const std::exception& e)
		{
			SetLastError(e.what());
		}
		catch (...)
		{
			SetLastError("Unknown exception in Animation::Save");
		}
	}

	void Animation::Release(AnimationHandle animation)
	{
		if (animation)
		{
			deAnimation* deanim = static_cast<deAnimation*>(animation);
			deanim->FreeReference();
		}
	}

	// Exception handling
	const char* Exception::GetLastError()
	{
		return g_lastError.c_str();
	}

	void Exception::ClearLastError()
	{
		g_lastError.clear();
	}
}
