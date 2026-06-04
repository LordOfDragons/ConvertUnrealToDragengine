// Builder implementation for AnimationGenerator
// Calls DEBridge helper functions to ensure all allocations use standard allocators

#include "AnimationGenerator.h"
#include "ConversionUtils.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/AnimDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include <DEBridge.h>
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>

// Undefine Windows macros
#ifdef PlaySoundW
#undef PlaySoundW
#endif

// Animation Sequence Builder Implementation
void FAnimSequenceBuilder::BuildAnimation(void* animPtr)
{
	if (!AnimSeq)
	{
		Context.LogError(TEXT("Null animation sequence in builder"));
		return;
	}

	Context.LogInfo(FString::Printf(TEXT("Building animation from sequence: %s"), *AnimSeq->GetName()));

	// Get animation properties
	float Duration = AnimSeq->GetPlayLength();
	float FPS = AnimSeq->GetSamplingFrameRate().AsDecimal();

	// Get skeleton
	USkeleton* Skeleton = AnimSeq->GetSkeleton();
	if (!Skeleton)
	{
		Context.LogError(TEXT("Animation sequence has no skeleton"));
		return;
	}

	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	const int32 NumBones = RefSkeleton.GetNum();

	Context.LogInfo(FString::Printf(TEXT("  Duration: %.2fs, FPS: %.2f, Bones: %d"), Duration, FPS, NumBones));

	// Process each bone as a separate move
	for (int32 BoneIndex = 0; BoneIndex < NumBones; ++BoneIndex)
	{
		FName BoneName = RefSkeleton.GetBoneName(BoneIndex);
		FString SanitizedName = FConversionUtils::SanitizeName(BoneName.ToString());

		// Create move for this bone
		void* movePtr = DEBridge::Animation::CreateMove(animPtr, TCHAR_TO_UTF8(*SanitizedName), Duration, FPS);
		if (!movePtr)
		{
			Context.LogError(FString::Printf(TEXT("Failed to create move for bone: %s"), *BoneName.ToString()));
			continue;
		}

		// Sample keyframes for this bone
		float TimeStep = 1.0f / FPS;
		int32 NumFrames = FMath::CeilToInt(Duration * FPS) + 1;

		TArray<DEBridge::Keyframe> keyframes;
		keyframes.Reserve(NumFrames);

		for (int32 Frame = 0; Frame < NumFrames; ++Frame)
		{
			float Time = FMath::Min(Frame * TimeStep, Duration);

			FVector Position, Scale;
			FQuat Rotation;
			if (SampleBoneTransform(BoneIndex, Time, Position, Rotation, Scale))
			{
				// Convert to Drag[en]gine coordinate system
				FVector DEPos = FConversionUtils::PositionUEToDE(Position);
				FQuat DEQuat = FConversionUtils::RotationUEToDE(Rotation);
				FRotator DERot = DEQuat.Rotator();
				FVector DEScale = FConversionUtils::ScaleUEToDE(Scale);

				// Convert rotation to radians
				decVector deRotRad(
					FMath::DegreesToRadians(DERot.Roll),
					FMath::DegreesToRadians(DERot.Pitch),
					FMath::DegreesToRadians(DERot.Yaw)
				);

				DEBridge::Keyframe keyframe;
				keyframe.time = Time;
				keyframe.x = DEPos.X;
				keyframe.y = DEPos.Y;
				keyframe.z = DEPos.Z;
				keyframe.rx = deRotRad.x;
				keyframe.ry = deRotRad.y;
				keyframe.rz = deRotRad.z;
				keyframe.sx = DEScale.X;
				keyframe.sy = DEScale.Y;
				keyframe.sz = DEScale.Z;

				keyframes.Add(keyframe);
			}
		}

		// Add keyframes to move
		if (keyframes.Num() > 0)
		{
			DEBridge::Animation::AddKeyframes(movePtr, keyframes.GetData(), keyframes.Num());
		}

		// Finalize move
		DEBridge::Animation::FinalizeMove(animPtr, movePtr);
	}

	Context.LogInfo(TEXT("Animation building complete"));
}

bool FAnimSequenceBuilder::SampleBoneTransform(int32 BoneIndex, float Time, FVector& OutPosition, FQuat& OutRotation, FVector& OutScale)
{
	if (!AnimSeq)
		return false;

	// Get skeleton to convert bone index to name
	USkeleton* Skeleton = AnimSeq->GetSkeleton();
	if (!Skeleton)
		return false;

	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	if (BoneIndex >= RefSkeleton.GetNum())
		return false;

	FName BoneName = RefSkeleton.GetBoneName(BoneIndex);

	// Get the data model to sample animation
	const IAnimationDataModel* DataModel = AnimSeq->GetDataModel();
	if (!DataModel)
		return false;

	// Sample bone transform at time
	FFrameTime FrameTime = AnimSeq->GetSamplingFrameRate().AsFrameTime(Time);
	FTransform BoneTransform = DataModel->EvaluateBoneTrackTransform(BoneName, FrameTime, EAnimInterpolationType::Linear);

	OutPosition = BoneTransform.GetLocation();
	OutRotation = BoneTransform.GetRotation();
	OutScale = BoneTransform.GetScale3D();

	return true;
}
