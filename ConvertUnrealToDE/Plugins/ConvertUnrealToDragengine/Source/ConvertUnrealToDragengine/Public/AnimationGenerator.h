// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"

class UAnimSequence;
class USkeletalMesh;
class deEngine;
class deAnimation;
class deAnimationMove;

/**
 * Generates Drag[en]gine .deanim files from Unreal animation sequences.
 * Uses deAnimation API to create animations and deAnimationManager to save them.
 */
class CONVERTUNREALTODRAGENGINE_API FAnimationGenerator
{
public:
	FAnimationGenerator(FConversionContext& InContext, deEngine* InEngine);
	~FAnimationGenerator();

	/**
	 * Generate a .deanim file from an animation sequence.
	 * Uses deAnimationBuilder to create animation structure, then saves using deAnimationManager.
	 * @param AnimSequence The animation sequence to convert
	 * @param OutputPath Full path to the output .deanim file
	 * @return true if generation succeeded
	 */
	bool GenerateFromAnimSequence(UAnimSequence* AnimSequence, const FString& OutputPath);

	/**
	 * Build animation structure from Unreal AnimSequence.
	 * Called by deAnimationBuilder implementation.
	 */
	void BuildAnimation(deAnimation* Animation, UAnimSequence* AnimSequence);

private:
	FConversionContext& Context;
	deEngine* Engine;

	void BuildBoneKeyframes(deAnimationMove* Move, UAnimSequence* AnimSequence, int32 BoneIndex, const FName& BoneName, float Duration, float FPS);
	
	/**
	 * Sample animation at a specific time and extract bone transform.
	 */
	bool SampleBoneTransform(UAnimSequence* AnimSequence, int32 BoneIndex, float Time, FVector& OutPosition, FQuat& OutRotation, FVector& OutScale);
};
