// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnimationGenerator.h"
#include "ConversionUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Misc/Paths.h"
#include <dragengine/deEngine.h>
#include <dragengine/resources/animation/deAnimation.h>
#include <dragengine/resources/animation/deAnimationBuilder.h>
#include <dragengine/resources/animation/deAnimationManager.h>
#include <dragengine/resources/animation/deAnimationBone.h>
#include <dragengine/resources/animation/deAnimationMove.h>
#include <dragengine/resources/animation/deAnimationKeyframe.h>
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>
#include <dragengine/common/string/decStringList.h>
#include <dragengine/common/exceptions.h>

/**
 * Concrete animation builder that constructs animation from Unreal AnimSequence.
 */
class FUnrealAnimationBuilder : public deAnimationBuilder
{
public:
	FUnrealAnimationBuilder(FAnimationGenerator& InGenerator, UAnimSequence* InAnimSequence)
		: Generator(InGenerator)
		, AnimSequence(InAnimSequence)
	{
	}

	virtual ~FUnrealAnimationBuilder() = default;

	virtual void BuildAnimation(deAnimation* animation) override
	{
		Generator.BuildAnimation(animation, AnimSequence);
	}

private:
	FAnimationGenerator& Generator;
	UAnimSequence* AnimSequence;
};

FAnimationGenerator::FAnimationGenerator(FConversionContext& InContext, deEngine* InEngine)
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
		// Create animation builder
		FUnrealAnimationBuilder builder(*this, AnimSequence);
		
		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create animation resource using the builder (use VFS path as resource identifier)
		deAnimationManager& animMgr = *Engine->GetAnimationManager();
		deAnimation::Ref animation = animMgr.CreateAnimation(deVFSPath.GetString(), builder);

		// Save to file
		animMgr.SaveAnimation(*animation, deVFSPath.GetString());

		Context.LogSuccess(FString::Printf(TEXT("Generated animation: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		Context.LogError(FString::Printf(TEXT("Error generating animation %s: %s"),
			*AnimSequence->GetName(), UTF8_TO_TCHAR(e.GetDescription().GetString())));
		return false;
	}
	catch (...)
	{
		Context.LogError(FString::Printf(TEXT("Unknown exception while generating animation: %s"),
			*AnimSequence->GetName()));
		return false;
	}
}

void FAnimationGenerator::BuildAnimation(deAnimation* Animation, UAnimSequence* AnimSequence)
{
	// Get animation properties
	float Duration = AnimSequence->GetPlayLength();
	float FPS = AnimSequence->GetSamplingFrameRate().AsDecimal();
	
	// Get the skeleton
	USkeleton* Skeleton = AnimSequence->GetSkeleton();
	check(Skeleton);

	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	const int32 NumBones = RefSkeleton.GetNum();

	Context.LogInfo(FString::Printf(TEXT("Building animation with %d bones, duration %.2fs at %.2f fps"),
		NumBones, Duration, FPS));

	// Add bones to animation (just names, no keyframe data yet)
	for (int32 BoneIndex = 0; BoneIndex < NumBones; ++BoneIndex)
	{
		FName BoneName = RefSkeleton.GetBoneName(BoneIndex);
		deAnimationBone::Ref bone = deAnimationBone::Ref::New();
		bone->SetName(TCHAR_TO_UTF8(*BoneName.ToString()));
		Animation->AddBone(std::move(bone));
	}

	// Create a single move for this animation sequence
	deAnimationMove::Ref move = deAnimationMove::Ref::New();
	move->SetName(TCHAR_TO_UTF8(*FConversionUtils::SanitizeName(AnimSequence->GetName())));
	move->SetPlaytime(Duration);
	move->SetFPS(FPS);

	// Add keyframe lists for each bone
	for (int32 BoneIndex = 0; BoneIndex < NumBones; ++BoneIndex)
	{
		FName BoneName = RefSkeleton.GetBoneName(BoneIndex);
		BuildBoneKeyframes(move, AnimSequence, BoneIndex, BoneName, Duration, FPS);
	}

	// Add the move to the animation
	Animation->AddMove(std::move(move));
}

void FAnimationGenerator::BuildBoneKeyframes(deAnimationMove* Move, UAnimSequence* AnimSequence, 
	int32 BoneIndex, const FName& BoneName, float Duration, float FPS)
{
	// Create keyframe list for this bone
	deAnimationMove::KeyframeListRef keyframeList = deAnimationMove::KeyframeListRef::New();

	// Sample the animation at regular intervals
	float TimeStep = 1.0f / FPS;
	int32 NumFrames = FMath::CeilToInt(Duration * FPS) + 1;

	for (int32 Frame = 0; Frame < NumFrames; ++Frame)
	{
		float Time = FMath::Min(Frame * TimeStep, Duration);

		FVector Position, Scale;
		FQuat Rotation;
		if (SampleBoneTransform(AnimSequence, BoneIndex, Time, Position, Rotation, Scale))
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
			
			// Create keyframe
			deAnimationKeyframe keyframe;
			keyframe.SetTime(Time);
			keyframe.SetPosition(decVector(DEPos.X, DEPos.Y, DEPos.Z));
			keyframe.SetRotation(deRotRad);
			keyframe.SetScale(decVector(DEScale.X, DEScale.Y, DEScale.Z));
			
			keyframeList->Add(keyframe);
		}
	}

	// Add the keyframe list to the move
	Move->AddKeyframeList(std::move(keyframeList));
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
