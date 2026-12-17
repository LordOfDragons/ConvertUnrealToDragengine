// Copyright Epic Games, Inc. All Rights Reserved.

#include "RigGenerator.h"
#include "ConversionUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include "Misc/Paths.h"
#include <DEBridge.h>

FRigGenerator::FRigGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine)
	: Context(InContext)
	, Engine(InEngine)
{
}

FRigGenerator::~FRigGenerator()
{
}

bool FRigGenerator::GenerateFromSkeletalMesh(USkeletalMesh* SkeletalMesh, const FString& OutputPath)
{
	if (!SkeletalMesh)
	{
		LastError = TEXT("Null skeletal mesh pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	USkeleton* Skeleton = SkeletalMesh->GetSkeleton();
	if (!Skeleton)
	{
		LastError = FString::Printf(TEXT("Skeletal mesh %s has no skeleton"), *SkeletalMesh->GetName());
		Context.LogWarning(LastError);
		return false;
	}

	const FReferenceSkeleton& RefSkeleton = SkeletalMesh->GetRefSkeleton();
	
	Context.LogInfo(FString::Printf(TEXT("Generating rig from skeletal mesh: %s"), *SkeletalMesh->GetName()));

	// Convert native path to VFS path (relative to data directory)
	FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
	if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);

	// Create rig builder
	FRigBuilder builder(&RefSkeleton, Context);
	
	// Create rig resource using the builder through DEBridge
	DEBridge::RigHandle rig = DEBridge::Rig::Create(Engine, TCHAR_TO_UTF8(*VFSPath), &builder);
	if (!rig)
	{
		LastError = TEXT("Failed to create rig");
		Context.LogError(LastError);
		return false;
	}

	// Save to file
	if (!DEBridge::Rig::Save(rig, TCHAR_TO_UTF8(*OutputPath)))
	{
		LastError = TEXT("Failed to save rig");
		Context.LogError(LastError);
		DEBridge::Rig::Release(rig);
		return false;
	}

	// Release rig
	DEBridge::Rig::Release(rig);

	Context.LogSuccess(FString::Printf(TEXT("Generated rig: %s"), *OutputPath));
	return true;
}

bool FRigGenerator::GenerateFromSkeleton(USkeleton* Skeleton, const FString& OutputPath)
{
	if (!Skeleton)
	{
		LastError = TEXT("Null skeleton pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	
	Context.LogInfo(FString::Printf(TEXT("Generating rig from skeleton: %s"), *Skeleton->GetName()));

	// Convert native path to VFS path (relative to data directory)
	FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
	if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);

	// Create rig builder
	FRigBuilder builder(&RefSkeleton, Context);
	
	// Create rig resource using the builder through DEBridge
	DEBridge::RigHandle rig = DEBridge::Rig::Create(Engine, TCHAR_TO_UTF8(*VFSPath), &builder);
	if (!rig)
	{
		LastError = TEXT("Failed to create rig");
		Context.LogError(LastError);
		return false;
	}

	// Save to file
	if (!DEBridge::Rig::Save(rig, TCHAR_TO_UTF8(*OutputPath)))
	{
		LastError = TEXT("Failed to save rig");
		Context.LogError(LastError);
		DEBridge::Rig::Release(rig);
		return false;
	}

	// Release rig
	DEBridge::Rig::Release(rig);

	Context.LogSuccess(FString::Printf(TEXT("Generated rig: %s"), *OutputPath));
	return true;
}
