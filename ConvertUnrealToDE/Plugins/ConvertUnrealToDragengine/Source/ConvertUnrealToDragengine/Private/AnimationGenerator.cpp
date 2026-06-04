// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnimationGenerator.h"
#include "ConversionUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Misc/Paths.h"
#include <DEBridge.h>

// Dragengine headers still needed for data structures
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif

FAnimationGenerator::FAnimationGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine)
	: Context(InContext)
	, Engine(InEngine)
{
}

FAnimationGenerator::~FAnimationGenerator()
{
}

bool FAnimationGenerator::GenerateFromAnimSequence(UAnimSequence* AnimSequence, const FString& OutputPath)
{
	if (!AnimSequence)
	{
		Context.LogError(TEXT("Cannot generate animation from null sequence"));
		return false;
	}

	if (!Engine)
	{
		Context.LogError(TEXT("Drag[en]gine engine not initialized"));
		return false;
	}

	if (!AnimSequence->GetSkeleton())
	{
		Context.LogError(FString::Printf(TEXT("Animation sequence has no skeleton: %s"), *AnimSequence->GetName()));
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Generating animation: %s (%.2f seconds, %.2f fps)"),
		*AnimSequence->GetName(),
		AnimSequence->GetPlayLength(),
		AnimSequence->GetSamplingFrameRate().AsDecimal()));

	try
	{
		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create builder for this animation sequence
		FAnimSequenceBuilder builder(AnimSequence, Context);

		// Create animation through DEBridge with builder
		DEBridge::AnimationHandle animHandle = DEBridge::Animation::Create(Engine, deVFSPath.GetString(), &builder);
		if (!animHandle)
		{
			const char* error = DEBridge::Exception::GetLastError();
			Context.LogError(FString::Printf(TEXT("Failed to create animation: %s"), 
				error ? UTF8_TO_TCHAR(error) : TEXT("Unknown error")));
			DEBridge::Exception::ClearLastError();
			return false;
		}

		// Save animation using DEBridge
		DEBridge::Animation::Save(Engine, animHandle, deVFSPath.GetString());
		DEBridge::Animation::Release(animHandle);

		const char* saveError = DEBridge::Exception::GetLastError();
		if (saveError[0])
		{
			Context.LogError(FString::Printf(TEXT("Failed to save animation: %s"), UTF8_TO_TCHAR(saveError)));
			DEBridge::Exception::ClearLastError();
			return false;
		}

		Context.LogSuccess(FString::Printf(TEXT("Generated animation: %s"), *OutputPath));
		return true;
	}
	catch (...)
	{
		Context.LogError(FString::Printf(TEXT("Unknown exception while generating animation: %s"),
			*AnimSequence->GetName()));
		return false;
	}
}

#if 0 // Old Build methods disabled - using builder pattern now

bool FAnimationGenerator::BuildAnimationFromSequence(DEBridge::AnimationHandle animHandle, UAnimSequence* AnimSequence)
{
	Context.LogInfo(FString::Printf(TEXT("Building animation from sequence: %s"), *AnimSequence->GetName()));

	// Get skeleton
	USkeleton* Skeleton = AnimSequence->GetSkeleton();
	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	int32 BoneCount = RefSkeleton.GetNum();

	// Get animation properties
	float Duration = AnimSequence->GetPlayLength();
	float FPS = AnimSequence->GetSamplingFrameRate().AsDecimal();
	int32 FrameCount = FMath::CeilToInt(Duration * FPS);

	Context.LogInfo(FString::Printf(TEXT("  Bones: %d, Duration: %.2f s, FPS: %.2f, Frames: %d"),
		BoneCount, Duration, FPS, FrameCount));

	// Process each bone
	for (int32 BoneIndex = 0; BoneIndex < BoneCount; BoneIndex++)
	{
		const FName BoneName = RefSkeleton.GetBoneName(BoneIndex);
		decString deBoneName(TCHAR_TO_UTF8(*BoneName.ToString()));

		// Add move for this bone
		int moveIndex = DEBridge::Animation::AddMove(animHandle, deBoneName.GetString());
		if (moveIndex < 0)
		{
			const char* error = DEBridge::Exception::GetLastError();
			Context.LogError(FString::Printf(TEXT("Failed to add move for bone %s: %s"),
				*BoneName.ToString(), error ? UTF8_TO_TCHAR(error) : TEXT("Unknown error")));
			DEBridge::Exception::ClearLastError();
			continue;
		}

		// Extract keyframes - NO Drag[en]gine allocations here!
		TArray<DEBridge::Keyframe> keyframes;
		keyframes.Reserve(FrameCount);

		for (int32 FrameIndex = 0; FrameIndex < FrameCount; FrameIndex++)
		{
			float Time = (float)FrameIndex / FPS;
			if (Time > Duration) Time = Duration;

			FVector Position;
			FQuat Rotation;
			FVector Scale;

			if (SampleBoneTransform(AnimSequence, BoneIndex, Time, Position, Rotation, Scale))
			{
				// Convert from Unreal to Drag[en]gine coordinate system
				FVector DEPos = FConversionUtils::PositionUEToDE(Position);
				FQuat DERot = FConversionUtils::RotationUEToDE(Rotation);
				FVector DEScale = FConversionUtils::ScaleUEToDE(Scale);

				DEBridge::Keyframe kf;
				kf.time = Time;
				kf.x = DEPos.X;
				kf.y = DEPos.Y;
				kf.z = DEPos.Z;
				kf.qx = DERot.X;
				kf.qy = DERot.Y;
				kf.qz = DERot.Z;
				kf.qw = DERot.W;
				kf.sx = DEScale.X;
				kf.sy = DEScale.Y;
				kf.sz = DEScale.Z;
				keyframes.Add(kf);
			}
		}

		// Add keyframes to DEBridge - Drag[en]gine allocations happen in DEBridge.dll!
		if (keyframes.Num() > 0)
		{
			DEBridge::Animation::AddKeyframes(animHandle, moveIndex, keyframes.GetData(), keyframes.Num());

			const char* kfError = DEBridge::Exception::GetLastError();
			if (kfError)
			{
				Context.LogError(FString::Printf(TEXT("Failed to add keyframes for bone %s: %s"),
					*BoneName.ToString(), UTF8_TO_TCHAR(kfError)));
				DEBridge::Exception::ClearLastError();
			}
		}
	}

	Context.LogInfo(FString::Printf(TEXT("  Animation built with %d bones"), BoneCount));
	return true;
}

bool FAnimationGenerator::SampleBoneTransform(UAnimSequence* AnimSequence, int32 BoneIndex, float Time, 
	FVector& OutPosition, FQuat& OutRotation, FVector& OutScale)
{
	if (!AnimSequence || !AnimSequence->GetSkeleton())
	{
		return false;
	}

	USkeleton* Skeleton = AnimSequence->GetSkeleton();
	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	
	if (BoneIndex < 0 || BoneIndex >= RefSkeleton.GetNum())
	{
		return false;
	}

	// Create skeleton pose bone index
	FSkeletonPoseBoneIndex SkeletonBoneIndex(BoneIndex);

	// Sample the animation at the specified time using the UE 5.7 API
	FTransform BoneTransform;
	FAnimExtractContext ExtractionContext(static_cast<double>(Time));
	
	// GetBoneTransform will return reference pose if there's no track for this bone
	AnimSequence->GetBoneTransform(BoneTransform, SkeletonBoneIndex, ExtractionContext, false);

	OutPosition = BoneTransform.GetLocation();
	OutRotation = BoneTransform.GetRotation();
	OutScale = BoneTransform.GetScale3D();

	return true;
}

#endif // Old Build methods
