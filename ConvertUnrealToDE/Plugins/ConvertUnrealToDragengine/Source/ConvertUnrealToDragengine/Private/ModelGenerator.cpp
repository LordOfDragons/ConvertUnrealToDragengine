// Copyright Epic Games, Inc. All Rights Reserved.

#include "ModelGenerator.h"
#include "ConversionUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "StaticMeshResources.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include <dragengine/deEngine.h>
#include <dragengine/resources/model/deModel.h>
#include <dragengine/resources/model/deModelBuilder.h>
#include <dragengine/resources/model/deModelManager.h>
#include <dragengine/resources/model/deModelLOD.h>
#include <dragengine/resources/model/deModelVertex.h>
#include <dragengine/resources/model/deModelFace.h>
#include <dragengine/resources/model/deModelTexture.h>
#include <dragengine/resources/model/deModelBone.h>
#include <dragengine/resources/model/deModelWeight.h>
#include <dragengine/resources/model/deModelTextureCoordinatesSet.h>
#include <dragengine/systems/deGraphicSystem.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/graphic/deBaseGraphicModule.h>
#include <dragengine/systems/modules/model/deBaseModelModule.h>
#include <dragengine/resources/deFileResourceManager.h>
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>
#include <dragengine/common/string/decStringList.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/filesystem/deVirtualFileSystem.h>

/**
 * Concrete model builder that constructs model from Unreal static mesh.
 */
class FUnrealStaticMeshBuilder : public deModelBuilder
{
public:
	FModelGenerator* Generator;
	UStaticMesh* Mesh;

	FUnrealStaticMeshBuilder(FModelGenerator* InGenerator, UStaticMesh* InMesh)
		: Generator(InGenerator), Mesh(InMesh)
	{
	}

	virtual ~FUnrealStaticMeshBuilder() override = default;

	void BuildModel(deModel* Model) override
	{
		Generator->BuildModel(Model, Mesh);
	}
};

/**
 * Concrete model builder that constructs model from Unreal skeletal mesh.
 */
class FUnrealSkeletalMeshBuilder : public deModelBuilder
{
public:
	FModelGenerator* Generator;
	USkeletalMesh* Mesh;

	FUnrealSkeletalMeshBuilder(FModelGenerator* InGenerator, USkeletalMesh* InMesh)
		: Generator(InGenerator), Mesh(InMesh)
	{
	}

	virtual ~FUnrealSkeletalMeshBuilder() override = default;

	void BuildModel(deModel* Model) override
	{
		Generator->BuildModel(Model, Mesh);
	}
};

FModelGenerator::FModelGenerator(FConversionContext& InContext, deEngine* InEngine)
	: Context(InContext)
	, Engine(InEngine)
{
}

FModelGenerator::~FModelGenerator()
{
}

bool FModelGenerator::GenerateFromStaticMesh(UStaticMesh* Mesh, const FString& OutputPath)
{
	if (!Mesh)
	{
		LastError = TEXT("Null static mesh pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Generating model from static mesh: %s"), *Mesh->GetName()));

	try
	{
		// Create model builder
		FUnrealStaticMeshBuilder builder(this, Mesh);

		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create model resource using the builder (use VFS path as resource identifier)
		deModelManager& modelMgr = *Engine->GetModelManager();
		deModel::Ref model = modelMgr.CreateModel(deVFSPath.GetString(), builder);

		// Save to file using model module
		deBaseModelModule* modelModule = (deBaseModelModule*)Engine->GetModuleSystem()->GetModuleAbleToLoad(
			deModuleSystem::emtModel, deVFSPath.GetString());
		if (!modelModule)
		{
			LastError = TEXT("No model module able to save .demodel files");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = modelMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		modelModule->SaveModel(*writer, *model);

		Context.LogSuccess(FString::Printf(TEXT("Generated model: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		LastError = FString::Printf(TEXT("Error generating model %s: %s"),
			*Mesh->GetName(), UTF8_TO_TCHAR(e.GetDescription().GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating model: %s"),
			*Mesh->GetName());
		Context.LogError(LastError);
		return false;
	}
}

bool FModelGenerator::GenerateFromSkeletalMesh(USkeletalMesh* Mesh, const FString& OutputPath)
{
	if (!Mesh)
	{
		LastError = TEXT("Null skeletal mesh pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Generating model from skeletal mesh: %s"), *Mesh->GetName()));

	try
	{
		// Create model builder
		FUnrealSkeletalMeshBuilder builder(this, Mesh);

		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create model resource using the builder (use VFS path as resource identifier)
		deModelManager& modelMgr = *Engine->GetModelManager();
		deModel::Ref model = modelMgr.CreateModel(deVFSPath.GetString(), builder);

		// Save to file using model module
		deBaseModelModule* modelModule = (deBaseModelModule*)Engine->GetModuleSystem()->GetModuleAbleToLoad(
			deModuleSystem::emtModel, deVFSPath.GetString());
		if (!modelModule)
		{
			LastError = TEXT("No model module able to save .demodel files");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = modelMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		modelModule->SaveModel(*writer, *model);

		Context.LogSuccess(FString::Printf(TEXT("Generated model: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		// Copy description immediately to avoid memory issues across DLL boundaries
		LastError = FString::Printf(TEXT("Error generating model %s: %s"),
			*Mesh->GetName(), UTF8_TO_TCHAR(e.GetDescription().GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating model: %s"),
			*Mesh->GetName());
		Context.LogError(LastError);
		return false;
	}
}

void FModelGenerator::BuildModel(deModel* Model, UStaticMesh* Mesh)
{
	Context.LogInfo(FString::Printf(TEXT("Building model from static mesh: %s"), *Mesh->GetName()));

	// Get the render data
	const FStaticMeshRenderData* RenderData = Mesh->GetRenderData();
	if (!RenderData || RenderData->LODResources.Num() == 0)
	{
		Context.LogWarning(FString::Printf(TEXT("Static mesh '%s' has no render data or LODs"), *Mesh->GetName()));
		return;
	}

	// Process LOD 0 (highest detail)
	const FStaticMeshLODResources& LOD = RenderData->LODResources[0];

	// Get vertex buffers
	const FRawStaticIndexBuffer& IndexBuffer = LOD.IndexBuffer;
	const FPositionVertexBuffer& PositionBuffer = LOD.VertexBuffers.PositionVertexBuffer;
	const FStaticMeshVertexBuffer& VertexBuffer = LOD.VertexBuffers.StaticMeshVertexBuffer;
	const FColorVertexBuffer& ColorBuffer = LOD.VertexBuffers.ColorVertexBuffer;

	uint32 VertexCount = PositionBuffer.GetNumVertices();
	uint32 TriangleCount = IndexBuffer.GetNumIndices() / 3;
	uint32 UVCount = VertexBuffer.GetNumTexCoords();

	Context.LogInfo(FString::Printf(TEXT("  Vertices: %u, Triangles: %u, UV Channels: %u"),
		VertexCount, TriangleCount, UVCount));

	// Create LOD
	deModelLOD::Ref lod = deModelLOD::Ref::New();
if(false){
	// Set texture coordinates count
	lod->SetTextureCoordinatesCount(UVCount > 0 ? VertexCount : 0);

	// Add texture coordinates set if we have UVs
	if (UVCount > 0)
	{
		Model->GetTextureCoordinatesSets().Add("UVMap");
		
		deModelTextureCoordinatesSet tcSet;
		for (uint32 i = 0; i < VertexCount; i++)
		{
			FVector2f UV = VertexBuffer.GetVertexUV(i, 0);
			tcSet.GetTextureCoordinates().Add(decVector2(UV.X, UV.Y));
		}
		lod->GetTextureCoordinatesSets().Add(std::move(tcSet));
	}

	// Add vertices
	for (uint32 i = 0; i < VertexCount; i++)
	{
		// Convert position from Unreal (cm, Z-up) to Drag[en]gine (m, Y-up)
		FVector3f UEPos = PositionBuffer.VertexPosition(i);
		FVector DEPos = FConversionUtils::PositionUEToDE(FVector(UEPos));

		deModelVertex vertex;
		vertex.SetPosition(decVector(DEPos.X, DEPos.Y, DEPos.Z));
		lod->GetVertices().Add(vertex);
	}

	// Add faces
	for (uint32 Tri = 0; Tri < TriangleCount; Tri++)
	{
		int32 Idx0 = IndexBuffer.GetIndex(Tri * 3 + 0);
		int32 Idx1 = IndexBuffer.GetIndex(Tri * 3 + 1);
		int32 Idx2 = IndexBuffer.GetIndex(Tri * 3 + 2);

		deModelFace face;
		face.SetVertex1(Idx0);
		face.SetVertex2(Idx1);
		face.SetVertex3(Idx2);
		
		face.SetNormal1(Idx0);
		face.SetNormal2(Idx1);
		face.SetNormal3(Idx2);
		
		face.SetTangent1(Idx0);
		face.SetTangent2(Idx1);
		face.SetTangent3(Idx2);

		face.SetTextureCoordinates1(UVCount > 0 ? Idx0 : 0);
		face.SetTextureCoordinates2(UVCount > 0 ? Idx1 : 0);
		face.SetTextureCoordinates3(UVCount > 0 ? Idx2 : 0);

		face.SetTexture(0);

		// Calculate face normal from vertex positions
		const deModelVertex& v0 = lod->GetVertices().GetAt(Idx0);
		const deModelVertex& v1 = lod->GetVertices().GetAt(Idx1);
		const deModelVertex& v2 = lod->GetVertices().GetAt(Idx2);
		
		decVector edge1 = v1.GetPosition() - v0.GetPosition();
		decVector edge2 = v2.GetPosition() - v0.GetPosition();
		decVector faceNormal = edge1 % edge2;  // Cross product
		faceNormal.Normalize();
		face.SetFaceNormal(faceNormal);
		
		// Calculate face tangent (aligned with U texture coordinate direction)
		if (UVCount > 0)
		{
			const deModelTextureCoordinatesSet& tcSet = lod->GetTextureCoordinatesSets().GetAt(0);
			const decVector2& uv0 = tcSet.GetTextureCoordinates().GetAt(Idx0);
			const decVector2& uv1 = tcSet.GetTextureCoordinates().GetAt(Idx1);
			const decVector2& uv2 = tcSet.GetTextureCoordinates().GetAt(Idx2);
			
			decVector2 deltaUV1 = uv1 - uv0;
			decVector2 deltaUV2 = uv2 - uv0;
			
			float f = 1.0f / (deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y + 1e-6f);
			decVector faceTangent;
			faceTangent.x = f * (deltaUV2.y * edge1.x - deltaUV1.y * edge2.x);
			faceTangent.y = f * (deltaUV2.y * edge1.y - deltaUV1.y * edge2.y);
			faceTangent.z = f * (deltaUV2.y * edge1.z - deltaUV1.y * edge2.z);
			if (faceTangent.Length() > 1e-6f)
			{
				faceTangent.Normalize();
			}
			else
			{
				// Degenerate UVs, use arbitrary tangent perpendicular to normal
				if (fabs(faceNormal.x) < 0.9f)
					faceTangent = decVector(1.0f, 0.0f, 0.0f) % faceNormal;
				else
					faceTangent = decVector(0.0f, 1.0f, 0.0f) % faceNormal;
				if (faceTangent.Length() > 1e-6f)
					faceTangent.Normalize();
			}
			face.SetFaceTangent(faceTangent);
		}
		else
		{
			// No UVs, use arbitrary tangent perpendicular to normal
			decVector tangent;
			if (fabs(faceNormal.x) < 0.9f)
				tangent = decVector(1.0f, 0.0f, 0.0f) % faceNormal;
			else
				tangent = decVector(0.0f, 1.0f, 0.0f) % faceNormal;
			if (tangent.Length() > 1e-6f)
				tangent.Normalize();
			face.SetFaceTangent(tangent);
		}

		lod->GetFaces().Add(face);
	}

	// Set normal and tangent counts to match vertex count
	lod->SetNormalCount(VertexCount);
	lod->SetTangentCount(VertexCount);
}
	// Add textures for material slots
	const FStaticMeshSectionArray& Sections = LOD.Sections;
if(false){
	for (int32 SectionIdx = 0; SectionIdx < Sections.Num(); SectionIdx++)
	{
		const FStaticMeshSection& Section = Sections[SectionIdx];
		FString TexName = FString::Printf(TEXT("material_%d"), SectionIdx);
		// TODO - Get actual size from base color image if available
		deModelTexture::Ref texture = deModelTexture::Ref::New(TCHAR_TO_UTF8(*TexName), 1024, 1024);
		Model->AddTexture(std::move(texture));
	}
}
	// Add LOD to model
	Model->AddLOD(std::move(lod));

	Context.LogInfo(FString::Printf(TEXT("  Model built: %u vertices, %u faces, %d textures"),
		VertexCount, TriangleCount, Sections.Num()));
}

void FModelGenerator::BuildModel(deModel* Model, USkeletalMesh* Mesh)
{
	Context.LogInfo(FString::Printf(TEXT("Building model from skeletal mesh: %s"), *Mesh->GetName()));

	// Get the render data
	const FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering();
	if (!RenderData || RenderData->LODRenderData.Num() == 0)
	{
		Context.LogWarning(FString::Printf(TEXT("Skeletal mesh '%s' has no render data or LODs"), *Mesh->GetName()));
		return;
	}

	// Process LOD 0 (highest detail)
	const FSkeletalMeshLODRenderData& LOD = RenderData->LODRenderData[0];

	// Get vertex buffers
	const FStaticMeshVertexBuffer& VertexBuffer = LOD.StaticVertexBuffers.StaticMeshVertexBuffer;
	const FPositionVertexBuffer& PositionBuffer = LOD.StaticVertexBuffers.PositionVertexBuffer;
	const FSkinWeightVertexBuffer* WeightBuffer = &LOD.SkinWeightVertexBuffer;

	uint32 VertexCount = PositionBuffer.GetNumVertices();
	uint32 TriangleCount = LOD.GetTotalFaces();
	uint32 UVCount = VertexBuffer.GetNumTexCoords();

	Context.LogInfo(FString::Printf(TEXT("  Vertices: %u, Triangles: %u, UV Channels: %u"),
		VertexCount, TriangleCount, UVCount));

	// Get reference skeleton for bone info
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	int32 BoneCount = RefSkeleton.GetNum();

	// Create LOD
	deModelLOD::Ref lod = deModelLOD::Ref::New();
if(false){
	// Set texture coordinates count
	lod->SetTextureCoordinatesCount(UVCount > 0 ? VertexCount : 0);

	// Add texture coordinates set
	if (UVCount > 0)
	{
		Model->GetTextureCoordinatesSets().Add("UVMap");
		
		deModelTextureCoordinatesSet tcSet;
		for (uint32 i = 0; i < VertexCount; i++)
		{
			FVector2f UV = VertexBuffer.GetVertexUV(i, 0);
			tcSet.GetTextureCoordinates().Add(decVector2(UV.X, UV.Y));
		}
		lod->GetTextureCoordinatesSets().Add(std::move(tcSet));
	}

	// Add weight sets (bone weights for skinning)
	// The deModelLOD stores weights in a flat list grouped by influence count.
	if (WeightBuffer)
	{
		for (uint32 i = 0; i < VertexCount; i++)
		{
			FSkinWeightInfo WeightInfo = WeightBuffer->GetVertexSkinWeights(i);

			// Use first influence (simplified)
			if (WeightInfo.InfluenceWeights[0] > 0)
			{
				int32 BoneIndex = (int32)WeightInfo.InfluenceBones[0];
				float Weight = (float)WeightInfo.InfluenceWeights[0] / 65535.0f;

				if (BoneIndex < BoneCount)
				{
					lod->GetWeights().Add(deModelWeight(BoneIndex, Weight));
				}
				else
				{
					lod->GetWeights().Add(deModelWeight(0, 0.0f));
				}
			}
			else
			{
				lod->GetWeights().Add(deModelWeight(0, 0.0f));
			}
		}
		// Weight groups: count of 1-bone weight sets
		lod->GetWeightGroups().Add(VertexCount);
	}

	// Add vertices
	for (uint32 i = 0; i < VertexCount; i++)
	{
		FVector3f UEPos = PositionBuffer.VertexPosition(i);
		FVector DEPos = FConversionUtils::PositionUEToDE(FVector(UEPos));

		deModelVertex vertex;
		vertex.SetPosition(decVector(DEPos.X, DEPos.Y, DEPos.Z));

		if (WeightBuffer)
		{
			vertex.SetWeightSet((int)i);
		}
		else
		{
			vertex.SetWeightSet(-1);
		}

		lod->GetVertices().Add(vertex);
	}

	// Add faces
	const FMultiSizeIndexContainer& IndexContainer = LOD.MultiSizeIndexContainer;
	TArray<uint32> Indices;
	IndexContainer.GetIndexBuffer(Indices);

	for (uint32 Tri = 0; Tri < TriangleCount; Tri++)
	{
		int32 Idx0 = Indices[Tri * 3 + 0];
		int32 Idx1 = Indices[Tri * 3 + 1];
		int32 Idx2 = Indices[Tri * 3 + 2];

		deModelFace face;
		face.SetVertex1(Idx0);
		face.SetVertex2(Idx1);
		face.SetVertex3(Idx2);
		
		face.SetNormal1(Idx0);
		face.SetNormal2(Idx1);
		face.SetNormal3(Idx2);
		
		face.SetTangent1(Idx0);
		face.SetTangent2(Idx1);
		face.SetTangent3(Idx2);

		face.SetTextureCoordinates1(UVCount > 0 ? Idx0 : 0);
		face.SetTextureCoordinates2(UVCount > 0 ? Idx1 : 0);
		face.SetTextureCoordinates3(UVCount > 0 ? Idx2 : 0);

		face.SetTexture(0);

		// Calculate face normal from vertex positions
		const deModelVertex& v0 = lod->GetVertices().GetAt(Idx0);
		const deModelVertex& v1 = lod->GetVertices().GetAt(Idx1);
		const deModelVertex& v2 = lod->GetVertices().GetAt(Idx2);
		
		decVector edge1 = v1.GetPosition() - v0.GetPosition();
		decVector edge2 = v2.GetPosition() - v0.GetPosition();
		decVector faceNormal = edge1 % edge2;  // Cross product
		if (faceNormal.Length() > 1e-6f)
		{
			faceNormal.Normalize();
		}
		else
		{
			// Degenerate triangle, use default up vector
			faceNormal = decVector(0.0f, 1.0f, 0.0f);
		}
		face.SetFaceNormal(faceNormal);
		
		// Calculate face tangent (aligned with U texture coordinate direction)
		if (UVCount > 0)
		{
			const deModelTextureCoordinatesSet& tcSet = lod->GetTextureCoordinatesSets().GetAt(0);
			const decVector2& uv0 = tcSet.GetTextureCoordinates().GetAt(Idx0);
			const decVector2& uv1 = tcSet.GetTextureCoordinates().GetAt(Idx1);
			const decVector2& uv2 = tcSet.GetTextureCoordinates().GetAt(Idx2);
			
			decVector2 deltaUV1 = uv1 - uv0;
			decVector2 deltaUV2 = uv2 - uv0;
			
			float f = 1.0f / (deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y + 1e-6f);
			decVector faceTangent;
			faceTangent.x = f * (deltaUV2.y * edge1.x - deltaUV1.y * edge2.x);
			faceTangent.y = f * (deltaUV2.y * edge1.y - deltaUV1.y * edge2.y);
			faceTangent.z = f * (deltaUV2.y * edge1.z - deltaUV1.y * edge2.z);
			if (faceTangent.Length() > 1e-6f)
			{
				faceTangent.Normalize();
			}
			else
			{
				// Degenerate UVs, use arbitrary tangent perpendicular to normal
				if (fabs(faceNormal.x) < 0.9f)
					faceTangent = decVector(1.0f, 0.0f, 0.0f) % faceNormal;
				else
					faceTangent = decVector(0.0f, 1.0f, 0.0f) % faceNormal;
				if (faceTangent.Length() > 1e-6f)
					faceTangent.Normalize();
			}
			face.SetFaceTangent(faceTangent);
		}
		else
		{
			// No UVs, use arbitrary tangent perpendicular to normal
			decVector tangent;
			if (fabs(faceNormal.x) < 0.9f)
				tangent = decVector(1.0f, 0.0f, 0.0f) % faceNormal;
			else
				tangent = decVector(0.0f, 1.0f, 0.0f) % faceNormal;
			if (tangent.Length() > 1e-6f)
				tangent.Normalize();
			face.SetFaceTangent(tangent);
		}

		lod->GetFaces().Add(face);
	}

	// Set normal and tangent counts to match vertex count
	lod->SetNormalCount(VertexCount);
	lod->SetTangentCount(VertexCount);

	// Add bones from reference skeleton
	for (int32 BoneIdx = 0; BoneIdx < BoneCount; BoneIdx++)
	{
		const FMeshBoneInfo& BoneInfo = RefSkeleton.GetRefBoneInfo()[BoneIdx];
		const FTransform& BonePose = RefSkeleton.GetRefBonePose()[BoneIdx];

		FString BoneName = FConversionUtils::SanitizeName(BoneInfo.Name.ToString());
		deModelBone::Ref bone = deModelBone::Ref::New(TCHAR_TO_UTF8(*BoneName));

		bone->SetParent(BoneInfo.ParentIndex);

		FVector UEPos = BonePose.GetLocation();
		FVector DEPos = FConversionUtils::PositionUEToDE(UEPos);
		bone->SetPosition(decVector(DEPos.X, DEPos.Y, DEPos.Z));

		FQuat UEQuat = BonePose.GetRotation();
		FQuat DEQuat = FConversionUtils::RotationUEToDE(UEQuat);
		bone->SetOrientation(decQuaternion(DEQuat.X, DEQuat.Y, DEQuat.Z, DEQuat.W));

		Model->AddBone(std::move(bone));
	}
}

	// Add textures for material slots
	const TArray<FSkeletalMaterial>& Materials = Mesh->GetMaterials();
if(false){
	for (int32 MatIdx = 0; MatIdx < Materials.Num(); MatIdx++)
	{
		FString TexName = FString::Printf(TEXT("material_%d"), MatIdx);
		// TODO - Get actual size from base color image if available
		deModelTexture::Ref texture = deModelTexture::Ref::New(TCHAR_TO_UTF8(*TexName), 1024, 1024);
		Model->AddTexture(std::move(texture));
	}
}
	// Add LOD to model
	Model->AddLOD(std::move(lod));

	Context.LogInfo(FString::Printf(TEXT("  Model built: %u vertices, %u faces, %d bones, %d textures"),
		VertexCount, TriangleCount, BoneCount, Materials.Num()));
}
