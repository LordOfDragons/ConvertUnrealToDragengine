// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEBridge.h"

class USkeletalMesh;
class USkeleton;
struct FReferenceSkeleton;

namespace DEBridge {
	class Engine;
	typedef void* RigHandle;
}

// Builder for rigs from reference skeletons
class FRigBuilder : public DEBridge::RigBuilder
{
public:
	FRigBuilder(const FReferenceSkeleton* RefSkel, FConversionContext& Ctx)
		: RefSkeleton(RefSkel), Context(Ctx) {}
	
	void BuildRig(void* rig) override;
	
private:
	const FReferenceSkeleton* RefSkeleton;
	FConversionContext& Context;
};

/**
 * Generates Drag[en]gine .derig files from Unreal skeletal meshes.
 * Uses DEBridge to safely create rigs with proper memory allocation.
 */
class CONVERTUNREALTODRAGENGINE_API FRigGenerator
{
public:
	FRigGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine);
	~FRigGenerator();

	/**
	 * Generate a .derig file from a skeletal mesh.
	 * Uses DEBridge::RigBuilder to construct the rig programmatically.
	 */
	bool GenerateFromSkeletalMesh(USkeletalMesh* SkeletalMesh, const FString& OutputPath);

	/**
	 * Generate a .derig file from a skeleton asset.
	 * Uses DEBridge::RigBuilder to construct the rig programmatically.
	 */
	bool GenerateFromSkeleton(USkeleton* Skeleton, const FString& OutputPath);

	const FString& GetLastError() const { return LastError; }

private:
	FConversionContext& Context;
	DEBridge::Engine* Engine;
	FString LastError;
};
