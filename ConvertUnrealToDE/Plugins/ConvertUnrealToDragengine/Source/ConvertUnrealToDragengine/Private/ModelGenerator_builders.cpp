// Builder implementations for ModelGenerator
// These call DEBridge helper functions to ensure all allocations use standard allocators

#include "ModelGenerator.h"
#include "ConversionUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "StaticMeshResources.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include <DEBridge.h>

// Helper function to get texture size from material
static void GetTextureSizeFromMaterial(UMaterialInterface* Material, int32& OutWidth, int32& OutHeight)
{
	OutWidth = 1024;
	OutHeight = 1024;
	
	if (!Material)
	{
		return;
	}
	
	// Try to get base color texture
	UTexture* BaseColorTexture = nullptr;
	Material->GetTextureParameterValue(FName(TEXT("BaseColor")), BaseColorTexture);
	
	if (!BaseColorTexture)
	{
		// Try common alternative names
		Material->GetTextureParameterValue(FName(TEXT("Diffuse")), BaseColorTexture);
	}
	
	if (!BaseColorTexture)
	{
		Material->GetTextureParameterValue(FName(TEXT("Albedo")), BaseColorTexture);
	}
	
	if (BaseColorTexture)
	{
		OutWidth = BaseColorTexture->GetSurfaceWidth();
		OutHeight = BaseColorTexture->GetSurfaceHeight();
	}
}

// Static Mesh Builder Implementation
void FStaticMeshBuilder::BuildModel(void* modelPtr)
{
	if (!StaticMesh)
	{
		Context.LogError(TEXT("Null static mesh in builder"));
		return;
	}

	Context.LogInfo(FString::Printf(TEXT("Building model from static mesh: %s"), *StaticMesh->GetName()));

	// Get render data
	FStaticMeshRenderData* RenderData = StaticMesh->GetRenderData();
	if (!RenderData || RenderData->LODResources.Num() == 0)
	{
		Context.LogError(TEXT("No render data available for static mesh"));
		return;
	}

	// Process LOD 0 only for now
	const FStaticMeshLODResources& LOD = RenderData->LODResources[0];
	const FPositionVertexBuffer& PositionBuffer = LOD.VertexBuffers.PositionVertexBuffer;
	const FRawStaticIndexBuffer& IndexBuffer = LOD.IndexBuffer;
	const FStaticMeshVertexBuffer& VertexBuffer = LOD.VertexBuffers.StaticMeshVertexBuffer;

	uint32 VertexCount = PositionBuffer.GetNumVertices();
	uint32 TriangleCount = IndexBuffer.GetNumIndices() / 3;
	uint32 UVCount = VertexBuffer.GetNumTexCoords();

	Context.LogInfo(FString::Printf(TEXT("  Vertices: %u, Triangles: %u"), VertexCount, TriangleCount));

	// Begin LOD in DEBridge context
	void* lodPtr = DEBridge::Model::BeginLOD(modelPtr);
	if (!lodPtr)
	{
		Context.LogError(TEXT("Failed to begin LOD"));
		return;
	}

	// Prepare vertex array
	TArray<DEBridge::Vertex> vertices;
	vertices.Reserve(VertexCount);
	
	for (uint32 i = 0; i < VertexCount; i++)
	{
		// Convert position from Unreal (cm, Z-up) to Drag[en]gine (m, Y-up)
		FVector3f UEPos = PositionBuffer.VertexPosition(i);
		FVector DEPos = FConversionUtils::PositionUEToDE(FVector(UEPos));

		DEBridge::Vertex vertex;
		vertex.x = DEPos.X;
		vertex.y = DEPos.Y;
		vertex.z = DEPos.Z;
		
		vertices.Add(vertex);
	}

	// Add vertices through DEBridge
	DEBridge::Model::AddVertices(modelPtr, 0, vertices.GetData(), vertices.Num());

	// Prepare triangle array
	TArray<DEBridge::Triangle> triangles;
	triangles.Reserve(TriangleCount);
	
	for (uint32 Tri = 0; Tri < TriangleCount; Tri++)
	{
		DEBridge::Triangle triangle;
		triangle.v0 = IndexBuffer.GetIndex(Tri * 3 + 0);
		triangle.v1 = IndexBuffer.GetIndex(Tri * 3 + 1);
		triangle.v2 = IndexBuffer.GetIndex(Tri * 3 + 2);
		triangle.n0 = triangle.v0;
		triangle.n1 = triangle.v1;
		triangle.n2 = triangle.v2;
		triangle.t0 = triangle.v0;
		triangle.t1 = triangle.v1;
		triangle.t2 = triangle.v2;
		triangle.tc0 = UVCount > 0 ? triangle.v0 : 0;
		triangle.tc1 = UVCount > 0 ? triangle.v1 : 0;
		triangle.tc2 = UVCount > 0 ? triangle.v2 : 0;
		
		// Calculate face normal from triangle edges
		FVector p0(vertices[triangle.v0].x, vertices[triangle.v0].y, vertices[triangle.v0].z);
		FVector p1(vertices[triangle.v1].x, vertices[triangle.v1].y, vertices[triangle.v1].z);
		FVector p2(vertices[triangle.v2].x, vertices[triangle.v2].y, vertices[triangle.v2].z);
		FVector edge1 = p1 - p0;
		FVector edge2 = p2 - p0;
		FVector normal = FVector::CrossProduct(edge1, edge2);
		normal.Normalize();
		
		// Calculate tangent perpendicular to normal (use edge1 direction projected onto normal plane)
		FVector tangent = edge1 - normal * FVector::DotProduct(edge1, normal);
		if (tangent.SizeSquared() < 0.001f)
		{
			// If edge1 is parallel to normal, use edge2
			tangent = edge2 - normal * FVector::DotProduct(edge2, normal);
		}
		tangent.Normalize();
		
		triangle.fnX = normal.X;
		triangle.fnY = normal.Y;
		triangle.fnZ = normal.Z;
		triangle.ftX = tangent.X;
		triangle.ftY = tangent.Y;
		triangle.ftZ = tangent.Z;
		
		triangles.Add(triangle);
	}

	// Add triangles through DEBridge
	DEBridge::Model::AddTriangles(modelPtr, 0, triangles.GetData(), triangles.Num());

	// Add UVs if available
	if (UVCount > 0)
	{
		TArray<DEBridge::TexCoord> texCoords;
		texCoords.Reserve(VertexCount);
		
		for (uint32 i = 0; i < VertexCount; i++)
		{
			FVector2f UV = VertexBuffer.GetVertexUV(i, 0);
			DEBridge::TexCoord tc;
			tc.u = UV.X;
			tc.v = UV.Y;
			texCoords.Add(tc);
		}

		DEBridge::Model::AddTexCoordSet(modelPtr, "UVMap", texCoords.GetData(), texCoords.Num(), 0);
	}

	// Add textures for material slots
	const FStaticMeshSectionArray& Sections = LOD.Sections;
	for (int32 SectionIdx = 0; SectionIdx < Sections.Num(); SectionIdx++)
	{
		FString TexName = FString::Printf(TEXT("material_%d"), SectionIdx);
		
		// Get texture size from material if available
		int32 TexWidth = 1024;
		int32 TexHeight = 1024;
		UMaterialInterface* Material = StaticMesh->GetMaterial(SectionIdx);
		GetTextureSizeFromMaterial(Material, TexWidth, TexHeight);
		
		DEBridge::Model::AddTexture(modelPtr, TCHAR_TO_UTF8(*TexName), TexWidth, TexHeight);
	}

	Context.LogInfo(TEXT("Model building complete"));
}

// Skeletal Mesh Builder Implementation
void FSkeletalMeshBuilder::BuildModel(void* modelPtr)
{
	if (!SkeletalMesh)
	{
		Context.LogError(TEXT("Null skeletal mesh in builder"));
		return;
	}

	Context.LogInfo(FString::Printf(TEXT("Building model from skeletal mesh: %s"), *SkeletalMesh->GetName()));

	// Get render data
	FSkeletalMeshRenderData* RenderData = SkeletalMesh->GetResourceForRendering();
	if (!RenderData || RenderData->LODRenderData.Num() == 0)
	{
		Context.LogError(TEXT("No render data available for skeletal mesh"));
		return;
	}

	const FSkeletalMeshLODRenderData& LOD = RenderData->LODRenderData[0];
	uint32 VertexCount = LOD.StaticVertexBuffers.PositionVertexBuffer.GetNumVertices();
	uint32 IndexCount = LOD.MultiSizeIndexContainer.GetIndexBuffer()->Num();
	uint32 TriangleCount = IndexCount / 3;

	// Get reference skeleton for bone info
	const FReferenceSkeleton& RefSkeleton = SkeletalMesh->GetRefSkeleton();
	int32 BoneCount = RefSkeleton.GetNum();

	Context.LogInfo(FString::Printf(TEXT("  Vertices: %u, Triangles: %u, Bones: %d"), VertexCount, TriangleCount, BoneCount));

	// Add bones first
	for (int32 BoneIdx = 0; BoneIdx < BoneCount; BoneIdx++)
	{
		const FMeshBoneInfo& BoneInfo = RefSkeleton.GetRefBoneInfo()[BoneIdx];
		const FTransform& BonePose = RefSkeleton.GetRefBonePose()[BoneIdx];

		FString BoneName = FConversionUtils::SanitizeName(BoneInfo.Name.ToString());

		// Convert transforms
		FVector UEPos = BonePose.GetLocation();
		FVector DEPos = FConversionUtils::PositionUEToDE(UEPos);

		FQuat UEQuat = BonePose.GetRotation();
		FQuat DEQuat = FConversionUtils::RotationUEToDE(UEQuat);

		DEBridge::BoneTransform transform;
		transform.px = DEPos.X;
		transform.py = DEPos.Y;
		transform.pz = DEPos.Z;
		transform.qx = DEQuat.X;
		transform.qy = DEQuat.Y;
		transform.qz = DEQuat.Z;
		transform.qw = DEQuat.W;

		DEBridge::Model::AddBone(modelPtr, TCHAR_TO_UTF8(*BoneName), BoneInfo.ParentIndex, transform);
	}

	// Begin LOD
	void* lodPtr = DEBridge::Model::BeginLOD(modelPtr);
	if (!lodPtr)
	{
		Context.LogError(TEXT("Failed to begin LOD"));
		return;
	}

	// Prepare vertices
	TArray<DEBridge::Vertex> vertices;
	vertices.Reserve(VertexCount);
	
	for (uint32 i = 0; i < VertexCount; i++)
	{
		FVector3f UEPos = LOD.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(i);
		FVector DEPos = FConversionUtils::PositionUEToDE(FVector(UEPos));

		DEBridge::Vertex vertex;
		vertex.x = DEPos.X;
		vertex.y = DEPos.Y;
		vertex.z = DEPos.Z;
		
		vertices.Add(vertex);
	}

	DEBridge::Model::AddVertices(modelPtr, 0, vertices.GetData(), vertices.Num());

	// Prepare triangles
	uint32 UVCount = LOD.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords();
	TArray<DEBridge::Triangle> triangles;
	triangles.Reserve(TriangleCount);
	
	const FRawStaticIndexBuffer16or32Interface* IndexBuffer = LOD.MultiSizeIndexContainer.GetIndexBuffer();
	for (uint32 Tri = 0; Tri < TriangleCount; Tri++)
	{
		DEBridge::Triangle triangle;
		triangle.v0 = IndexBuffer->Get(Tri * 3 + 0);
		triangle.v1 = IndexBuffer->Get(Tri * 3 + 1);
		triangle.v2 = IndexBuffer->Get(Tri * 3 + 2);
		triangle.n0 = triangle.v0;
		triangle.n1 = triangle.v1;
		triangle.n2 = triangle.v2;
		triangle.t0 = triangle.v0;
		triangle.t1 = triangle.v1;
		triangle.t2 = triangle.v2;
		triangle.tc0 = UVCount > 0 ? triangle.v0 : 0;
		triangle.tc1 = UVCount > 0 ? triangle.v1 : 0;
		triangle.tc2 = UVCount > 0 ? triangle.v2 : 0;
		
		// Calculate face normal from triangle edges
		FVector p0(vertices[triangle.v0].x, vertices[triangle.v0].y, vertices[triangle.v0].z);
		FVector p1(vertices[triangle.v1].x, vertices[triangle.v1].y, vertices[triangle.v1].z);
		FVector p2(vertices[triangle.v2].x, vertices[triangle.v2].y, vertices[triangle.v2].z);
		FVector edge1 = p1 - p0;
		FVector edge2 = p2 - p0;
		FVector normal = FVector::CrossProduct(edge1, edge2);
		normal.Normalize();
		
		// Calculate tangent perpendicular to normal (use edge1 direction projected onto normal plane)
		FVector tangent = edge1 - normal * FVector::DotProduct(edge1, normal);
		if (tangent.SizeSquared() < 0.001f)
		{
			// If edge1 is parallel to normal, use edge2
			tangent = edge2 - normal * FVector::DotProduct(edge2, normal);
		}
		tangent.Normalize();
		
		triangle.fnX = normal.X;
		triangle.fnY = normal.Y;
		triangle.fnZ = normal.Z;
		triangle.ftX = tangent.X;
		triangle.ftY = tangent.Y;
		triangle.ftZ = tangent.Z;
		
		triangles.Add(triangle);
	}

	DEBridge::Model::AddTriangles(modelPtr, 0, triangles.GetData(), triangles.Num());

	// Add UVs
	if (UVCount > 0)
	{
		TArray<DEBridge::TexCoord> texCoords;
		texCoords.Reserve(VertexCount);
		
		for (uint32 i = 0; i < VertexCount; i++)
		{
			FVector2f UV = LOD.StaticVertexBuffers.StaticMeshVertexBuffer.GetVertexUV(i, 0);
			DEBridge::TexCoord tc;
			tc.u = UV.X;
			tc.v = UV.Y;
			texCoords.Add(tc);
		}

		DEBridge::Model::AddTexCoordSet(modelPtr, "UVMap", texCoords.GetData(), texCoords.Num(), 0);
	}

	// Add vertex weights for skinning
	const FSkinWeightVertexBuffer* WeightBuffer = &LOD.SkinWeightVertexBuffer;
	if (WeightBuffer)
	{
		for (uint32 i = 0; i < VertexCount; i++)
		{
			FSkinWeightInfo WeightInfo = WeightBuffer->GetVertexSkinWeights(i);

			// Collect non-zero weights (simplified: use first influence only for now)
			if (WeightInfo.InfluenceWeights[0] > 0)
			{
				int32 BoneIndex = (int32)WeightInfo.InfluenceBones[0];
				float Weight = (float)WeightInfo.InfluenceWeights[0] / 65535.0f;

				if (BoneIndex < BoneCount)
				{
					DEBridge::VertexWeight vw;
					vw.boneIndex = BoneIndex;
					vw.weight = Weight;
					DEBridge::Model::SetVertexWeights(modelPtr, 0, i, &vw, 1);
				}
			}
		}

		// Set weight group counts (number of 1-bone weight sets)
		int weightCount = VertexCount;
		DEBridge::Model::SetWeightCounts(modelPtr, 0, &weightCount, 1);
	}

	// Add textures for material slots
	const TArray<FSkeletalMaterial>& Materials = SkeletalMesh->GetMaterials();
	for (int32 MatIdx = 0; MatIdx < Materials.Num(); MatIdx++)
	{
		FString TexName = FString::Printf(TEXT("material_%d"), MatIdx);
		
		// Get texture size from material if available
		int32 TexWidth = 1024;
		int32 TexHeight = 1024;
		UMaterialInterface* Material = Materials[MatIdx].MaterialInterface;
		GetTextureSizeFromMaterial(Material, TexWidth, TexHeight);
		
		DEBridge::Model::AddTexture(modelPtr, TCHAR_TO_UTF8(*TexName), TexWidth, TexHeight);
	}

	Context.LogInfo(TEXT("Model building complete"));
}
