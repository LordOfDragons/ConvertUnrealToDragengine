// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"

class USkeletalMesh;
class USkeleton;
class deEngine;
class deRig;

/**
 * Generates Drag[en]gine .derig files from Unreal skeletal meshes.
 * Uses deRigBuilder to create rigs and deRigManager to save them.
 */
class CONVERTUNREALTODRAGENGINE_API FRigGenerator
{
public:
	FRigGenerator(FConversionContext& InContext, deEngine* InEngine);
	~FRigGenerator();

	/**
	 * Generate a .derig file from a skeletal mesh.
	 * Uses deRigBuilder to construct the rig programmatically.
	 */
	bool GenerateFromSkeletalMesh(USkeletalMesh* SkeletalMesh, const FString& OutputPath);

	/**
	 * Generate a .derig file from a skeleton asset.
	 * Uses deRigBuilder to construct the rig programmatically.
	 */
	bool GenerateFromSkeleton(USkeleton* Skeleton, const FString& OutputPath);

	const FString& GetLastError() const { return LastError; }

	/**
	 * Build rig structure from Unreal skeleton.
	 * Called by deRigBuilder implementation.
	 */
	void BuildRig(deRig* Rig, const struct FReferenceSkeleton& RefSkeleton);

private:
	FConversionContext& Context;
	deEngine* Engine;
	FString LastError;
};
