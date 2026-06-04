// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"

class USkeletalMesh;
class UAnimSequence;
class UAnimBlueprint;

/**
 * Generates Drag[en]gine .deanimator files from Unreal animation data.
 * Handles animation sequences and animation blueprints.
 */
class CONVERTUNREALTODRAGENGINE_API FAnimatorGenerator
{
public:
	FAnimatorGenerator(FConversionContext& InContext);
	~FAnimatorGenerator();

	/**
	 * Generate a .deanimator file from a skeletal mesh and its animation sequences.
	 * @param SkeletalMesh The skeletal mesh to generate animator for
	 * @param AnimSequences Array of animation sequences to include
	 * @param OutputPath Full path to the output .deanimator file
	 * @return true if generation succeeded
	 */
	bool GenerateFromSkeletalMesh(USkeletalMesh* SkeletalMesh, const TArray<UAnimSequence*>& AnimSequences, const FString& OutputPath);

	/**
	 * Generate a .deanimator file from an animation blueprint.
	 * @param AnimBlueprint The animation blueprint to convert
	 * @param OutputPath Full path to the output .deanimator file
	 * @return true if generation succeeded
	 */
	bool GenerateFromAnimBlueprint(UAnimBlueprint* AnimBlueprint, const FString& OutputPath);

private:
	FConversionContext& Context;
	FString CurrentOutputPath; // Path of the .deanimator file currently being written

	void WriteAnimatorXml(class FDEXmlWriter& Xml, USkeletalMesh* SkeletalMesh, const TArray<UAnimSequence*>& AnimSequences);
	void WriteDisplaySection(class FDEXmlWriter& Xml, USkeletalMesh* SkeletalMesh);
	void WriteAnimationControllers(class FDEXmlWriter& Xml, const TArray<UAnimSequence*>& AnimSequences);
	void WriteLocomotionSection(class FDEXmlWriter& Xml, const TArray<UAnimSequence*>& AnimSequences);

	// Get the relative path for a referenced asset, looking up the actual generated path
	FString GetRelativeAssetPath(UObject* Asset, const FString& AssetType) const;

	/**
	 * Try to categorize animation sequence by name conventions.
	 * Returns a category like "walk", "run", "idle", "jump", etc.
	 */
	FString CategorizeAnimation(const FString& AnimName) const;
};
