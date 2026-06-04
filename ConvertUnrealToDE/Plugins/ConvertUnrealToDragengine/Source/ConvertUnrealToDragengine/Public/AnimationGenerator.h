// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEBridge.h"

class UAnimSequence;
class USkeletalMesh;

namespace DEBridge {
	class Engine;
	typedef void* AnimationHandle;
}

// Builder for animation sequences
class FAnimSequenceBuilder : public DEBridge::AnimationBuilder
{
public:
	FAnimSequenceBuilder(UAnimSequence* Seq, FConversionContext& Ctx)
		: AnimSeq(Seq), Context(Ctx) {}
	
	void BuildAnimation(void* animation) override;
	
private:
	UAnimSequence* AnimSeq;
	FConversionContext& Context;
	
	bool SampleBoneTransform(int32 BoneIndex, float Time, FVector& OutPosition, FQuat& OutRotation, FVector& OutScale);
};

/**
 * Generates Drag[en]gine .deanim files from Unreal animation sequences.
 * Uses DEBridge API to create animations and save them.
 */
class CONVERTUNREALTODRAGENGINE_API FAnimationGenerator
{
public:
	FAnimationGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine);
	~FAnimationGenerator();

	/**
	 * Generate a .deanim file from an animation sequence.
	 * Uses builder pattern with DEBridge API.
	 * @param AnimSequence The animation sequence to convert
	 * @param OutputPath Full path to the output .deanim file
	 * @return true if generation succeeded
	 */
	bool GenerateFromAnimSequence(UAnimSequence* AnimSequence, const FString& OutputPath);

private:
	FConversionContext& Context;
	DEBridge::Engine* Engine;
};
