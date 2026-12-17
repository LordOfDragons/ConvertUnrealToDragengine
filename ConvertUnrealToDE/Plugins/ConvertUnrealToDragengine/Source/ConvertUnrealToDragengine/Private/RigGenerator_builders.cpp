// Builder implementations for RigGenerator
// These call DEBridge helper functions to ensure all allocations use standard allocators

#include "RigGenerator.h"
#include "ConversionUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include <DEBridge.h>

// Rig Builder Implementation
void FRigBuilder::BuildRig(void* rigPtr)
{
	if (!RefSkeleton)
	{
		Context.LogError(TEXT("Null reference skeleton in builder"));
		return;
	}

	int32 BoneCount = RefSkeleton->GetNum();
	Context.LogInfo(FString::Printf(TEXT("Building rig with %d bones"), BoneCount));

	// Add bones to rig
	for (int32 BoneIndex = 0; BoneIndex < BoneCount; ++BoneIndex)
	{
		const FMeshBoneInfo& BoneInfo = RefSkeleton->GetRefBoneInfo()[BoneIndex];
		const FTransform& BonePose = RefSkeleton->GetRefBonePose()[BoneIndex];
		
		FString BoneName = FConversionUtils::SanitizeName(BoneInfo.Name.ToString());
		
		// Convert position from Unreal to Drag[en]gine coordinates
		FVector UEPos = BonePose.GetLocation();
		FVector DEPos = FConversionUtils::PositionUEToDE(UEPos);
		
		// Convert rotation from Unreal to Drag[en]gine coordinates
		FQuat UEQuat = BonePose.GetRotation();
		FQuat DEQuat = FConversionUtils::RotationUEToDE(UEQuat);
		FRotator DERot = DEQuat.Rotator();
		
		// Convert to radians
		float rotRad[3] = {
			FMath::DegreesToRadians(DERot.Roll),
			FMath::DegreesToRadians(DERot.Pitch),
			FMath::DegreesToRadians(DERot.Yaw)
		};
		
		// Create bone data structure
		DEBridge::RigBone bone;
		bone.name = TCHAR_TO_UTF8(*BoneName);
		bone.parent = BoneInfo.ParentIndex;
		bone.position[0] = DEPos.X;
		bone.position[1] = DEPos.Y;
		bone.position[2] = DEPos.Z;
		bone.rotation[0] = rotRad[0];
		bone.rotation[1] = rotRad[1];
		bone.rotation[2] = rotRad[2];
		bone.mass = 1.0f;
		bone.dynamic = false;
		
		// Add bone using DEBridge
		DEBridge::Rig::AddBone(rigPtr, bone);
	}
	
	// Set root bone (typically the first bone)
	if (BoneCount > 0)
	{
		DEBridge::Rig::SetRootBone(rigPtr, 0);
	}
	
	// Prepare the rig (calculates matrices)
	DEBridge::Rig::Prepare(rigPtr);
}
