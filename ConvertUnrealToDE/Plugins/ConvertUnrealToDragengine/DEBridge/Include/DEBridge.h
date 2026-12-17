// DEBridge - Memory-safe bridge between Unreal Engine and Drag[en]gine
// This DLL isolates Drag[en]gine memory management from Unreal's custom allocators
#pragma once

#ifdef DEBRIDGE_EXPORTS
#define DEBRIDGE_API __declspec(dllexport)
#else
#define DEBRIDGE_API __declspec(dllimport)
#endif

// Forward declarations to avoid exposing Drag[en]gine headers to Unreal
class deEngine;
class delLauncher;

namespace DEBridge
{
	// Opaque handles for Drag[en]gine objects
	typedef void* EngineHandle;
	typedef void* ModelHandle;
	typedef void* AnimationHandle;

	// Engine lifecycle management
	class DEBRIDGE_API Engine
	{
	public:
		static Engine* Create(const char* loggerName, const char* dataDirectory);
		static void Destroy(Engine* engine);

		EngineHandle GetHandle() const;
		bool IsRunning() const;
		void* GetModelManager() const;
		void* GetAnimationManager() const;
		void* GetRigManager() const;
		void* GetSkinManager() const;
		void* GetVirtualFileSystem() const;

		// Get internal deEngine pointer (for components that need direct access)
		// WARNING: Direct use bypasses memory safety - use only when necessary
		deEngine* GetInternalEngine() const;

	private:
		Engine();
		~Engine();
		Engine(const Engine&) = delete;
		Engine& operator=(const Engine&) = delete;

		class Impl;
		Impl* pImpl;
	};

	// Model builder interface - BuildModel is called from DEBridge context via model manager
	// IMPORTANT: Do NOT call Drag[en]gine new/allocation APIs directly in BuildModel
	// Instead, call DEBridge helper functions to ensure allocations use standard allocators
	class DEBRIDGE_API ModelBuilder
	{
	public:
		virtual ~ModelBuilder() = default;
		virtual void BuildModel(void* model) = 0;  // model is deModel*, called from DEBridge
	};

	// Animation builder interface - BuildAnimation is called from DEBridge context via animation manager
	// IMPORTANT: Do NOT call Drag[en]gine new/allocation APIs directly in BuildAnimation  
	// Instead, call DEBridge helper functions to ensure allocations use standard allocators
	class DEBRIDGE_API AnimationBuilder
	{
	public:
		virtual ~AnimationBuilder() = default;
		virtual void BuildAnimation(void* animation) = 0;  // animation is deAnimation*, called from DEBridge
	};

	// Rig builder interface - BuildRig is called from DEBridge context via rig manager
	// IMPORTANT: Do NOT call Drag[en]gine new/allocation APIs directly in BuildRig
	// Instead, call DEBridge helper functions to ensure allocations use standard allocators
	class DEBRIDGE_API RigBuilder
	{
	public:
		virtual ~RigBuilder() = default;
		virtual void BuildRig(void* rig) = 0;  // rig is deRig*, called from DEBridge
	};

	// Skin builder interface - BuildSkin is called from DEBridge context via skin manager
	// IMPORTANT: Do NOT call Drag[en]gine new/allocation APIs directly in BuildSkin
	// Instead, call DEBridge helper functions to ensure allocations use standard allocators
	class DEBRIDGE_API SkinBuilder
	{
	public:
		virtual ~SkinBuilder() = default;
		virtual void BuildSkin(void* skin) = 0;  // skin is deSkin*, called from DEBridge
	};

	// Simple geometry data structures (POD - safe across DLL boundary)
	struct Vertex
	{
		float x, y, z;
	};

	struct Triangle
	{
		int v0, v1, v2;  // vertex indices
		int n0, n1, n2;  // normal indices
		int t0, t1, t2;  // tangent indices
		int tc0, tc1, tc2; // texcoord indices
		float fnX, fnY, fnZ; // face normal
		float ftX, ftY, ftZ; // face tangent
	};

	struct TexCoord
	{
		float u, v;
	};

	struct Quaternion
	{
		float x, y, z, w;
	};

	struct BoneTransform
	{
		float px, py, pz;      // position
		float qx, qy, qz, qw;  // orientation (quaternion)
	};

	struct VertexWeight
	{
		int boneIndex;
		float weight;
	};

	// Model management
	class DEBRIDGE_API Model
	{
	public:
		// Create model using builder - model manager calls builder->BuildModel() from DEBridge context
		static ModelHandle Create(Engine* engine, const char* vfsPath, ModelBuilder* builder);
		
		// Helper functions to call FROM builder callback - these execute in DEBridge with standard allocators
		static void* BeginLOD(ModelHandle model);  // Returns deModelLOD* for direct use
		static void AddVertices(ModelHandle model, int lodIndex, const Vertex* vertices, int count);
		static void AddTriangles(ModelHandle model, int lodIndex, const Triangle* triangles, int count);
		static void AddTexCoordSet(ModelHandle model, const char* setName, const TexCoord* coords, int count, int lodIndex);
		
		// Texture management
		static void AddTexture(ModelHandle model, const char* name, int width, int height);
		
		// Bone hierarchy (for skeletal meshes)
		static void AddBone(ModelHandle model, const char* name, int parentIndex, const BoneTransform& transform);
		
		// Vertex weights (for skinning)
		static void SetVertexWeights(ModelHandle model, int lodIndex, int vertexIndex, const VertexWeight* weights, int count);
		static void SetWeightCounts(ModelHandle model, int lodIndex, const int* groupCounts, int groupCount);
		
		// Save and release
		static void Save(Engine* engine, ModelHandle model, const char* vfsPath);
		static void Release(ModelHandle model);
	};

	// Animation data structures
	struct Keyframe
	{
		float time;
		float x, y, z;           // position
		float rx, ry, rz;        // rotation (euler angles in radians)
		float sx, sy, sz;        // scale
	};

	// Animation management  
	class DEBRIDGE_API Animation
	{
	public:
		// Create animation using builder - animation manager calls builder->BuildAnimation() from DEBridge context
		static AnimationHandle Create(Engine* engine, const char* vfsPath, AnimationBuilder* builder);
		
		// Helper functions to call FROM builder callback - these execute in DEBridge with standard allocators
		static void* CreateMove(AnimationHandle animation, const char* moveName, float playtime, float fps);  // Returns deAnimationMove*
		static void AddKeyframes(void* move, const Keyframe* keyframes, int count);  // move is deAnimationMove*
		static void FinalizeMove(AnimationHandle animation, void* move);  // Adds move to animation
		
		// Save and release
		static void Save(Engine* engine, AnimationHandle animation, const char* vfsPath);
		static void Release(AnimationHandle animation);
	};

	// Rig data structures
	struct RigBone
	{
		const char* name;
		int parentIndex;
		float px, py, pz;        // position
		float rx, ry, rz;        // rotation (euler angles in radians)
		float mass;
		bool dynamic;
	};

	// Rig management
	class DEBRIDGE_API Rig
	{
	public:
		typedef void* RigHandle;
		
		// Create rig using builder - rig manager calls builder->BuildRig() from DEBridge context
		static RigHandle Create(Engine* engine, const char* vfsPath, RigBuilder* builder);
		
		// Helper functions to call FROM builder callback - these execute in DEBridge with standard allocators
		static void AddBone(RigHandle rig, const RigBone& bone);
		static void SetRootBone(RigHandle rig, int boneIndex);
		static void Prepare(RigHandle rig);  // Calculate matrices
		
		// Save and release
		static void Save(Engine* engine, RigHandle rig, const char* vfsPath);
		static void Release(RigHandle rig);
	};

	// Skin data structures
	enum class SkinPropertyType
	{
		Color,
		Value,
		Image
	};

	struct SkinProperty
	{
		const char* name;
		SkinPropertyType type;
		
		// For Color type
		float r, g, b, a;
		
		// For Value type
		float value;
		
		// For Image type
		const char* imagePath;
	};

	// Skin management
	class DEBRIDGE_API Skin
	{
	public:
		typedef void* SkinHandle;
		
		// Create skin using builder - skin manager calls builder->BuildSkin() from DEBridge context
		static SkinHandle Create(Engine* engine, const char* vfsPath, SkinBuilder* builder);
		
		// Helper functions to call FROM builder callback - these execute in DEBridge with standard allocators
		static void* BeginTexture(SkinHandle skin, const char* textureName);  // Returns deSkinTexture*
		static void AddProperty(void* texture, const SkinProperty& property);  // texture is deSkinTexture*
		static void FinalizeTexture(SkinHandle skin, void* texture);  // Adds texture to skin
		
		// Save and release
		static void Save(Engine* engine, SkinHandle skin, const char* vfsPath);
		static void Release(SkinHandle skin);
	};

	// Utility functions for exception handling
	class DEBRIDGE_API Exception
	{
	public:
		static const char* GetLastError();
		static void ClearLastError();
	};
}
