// Copyright Epic Games, Inc. All Rights Reserved.

#include "RigGenerator.h"
#include "ConversionUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include "Misc/Paths.h"

// CRITICAL: Undefine Unreal's custom 'new' to prevent memory allocator mismatch
// with Drag[en]gine. Objects allocated with Unreal's new and deleted with
// standard delete cause heap corruption. See ModelGenerator.cpp for details.
#pragma push_macro("new")
#pragma push_macro("delete")
#undef new
#undef delete

#include <dragengine/deEngine.h>
#include <dragengine/resources/rig/deRig.h>
#include <dragengine/resources/rig/deRigBuilder.h>
#include <dragengine/resources/rig/deRigManager.h>
#include <dragengine/resources/rig/deRigBone.h>

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif
#include <dragengine/systems/dePhysicsSystem.h>
#include <dragengine/systems/modules/rig/deBaseRigModule.h>
#include <dragengine/resources/deFileResourceManager.h>
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>
#include <dragengine/common/string/decStringList.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/common/file/decPath.h>
#include <dragengine/filesystem/deVirtualFileSystem.h>

/**
 * Concrete rig builder that constructs rig from Unreal skeleton.
 */
class FUnrealRigBuilder : public deRigBuilder
{
public:
	FUnrealRigBuilder(FRigGenerator& InGenerator, const FReferenceSkeleton& InRefSkeleton)
		: Generator(InGenerator)
		, RefSkeleton(InRefSkeleton)
	{
	}

	virtual ~FUnrealRigBuilder() = default;

	virtual void BuildRig(deRig* rig) override
	{
		Generator.BuildRig(rig, RefSkeleton);
	}

private:
	FRigGenerator& Generator;
	const FReferenceSkeleton& RefSkeleton;
};

FRigGenerator::FRigGenerator(FConversionContext& InContext, deEngine* InEngine)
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

	try
	{
		// Create rig builder
		FUnrealRigBuilder builder(*this, RefSkeleton);
		
		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create rig resource using the builder (use VFS path as resource identifier)
		deRigManager& rigMgr = *Engine->GetRigManager();
		deRig::Ref rig = rigMgr.CreateRig(deVFSPath.GetString(), builder);

		// Save to file using physics module
		dePhysicsSystem* physicsSystem = Engine->GetPhysicsSystem();
		if (!physicsSystem)
		{
			LastError = TEXT("Physics system not available");
			Context.LogError(LastError);
			return false;
		}

		deBaseRigModule* rigModule = (deBaseRigModule*)physicsSystem->GetActiveModule();
		if (!rigModule)
		{
			LastError = TEXT("No active rig module in physics system");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = rigMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		rigModule->SaveRig(*writer, *rig);

		Context.LogSuccess(FString::Printf(TEXT("Generated rig: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		LastError = FString::Printf(TEXT("Error generating rig %s: %s"),
			*SkeletalMesh->GetName(), UTF8_TO_TCHAR(e.GetDescription().GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating rig: %s"),
			*SkeletalMesh->GetName());
		Context.LogError(LastError);
		return false;
	}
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

	try
	{
		// Create rig builder
		FUnrealRigBuilder builder(*this, RefSkeleton);
		
		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create rig resource using the builder (use VFS path as resource identifier)
		deRigManager& rigMgr = *Engine->GetRigManager();
		deRig::Ref rig = rigMgr.CreateRig(deVFSPath.GetString(), builder);

		// Save to file using physics module
		dePhysicsSystem* physicsSystem = Engine->GetPhysicsSystem();
		if (!physicsSystem)
		{
			LastError = TEXT("Physics system not available");
			Context.LogError(LastError);
			return false;
		}

		deBaseRigModule* rigModule = (deBaseRigModule*)physicsSystem->GetActiveModule();
		if (!rigModule)
		{
			LastError = TEXT("No active rig module in physics system");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = rigMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		rigModule->SaveRig(*writer, *rig);

		Context.LogSuccess(FString::Printf(TEXT("Generated rig: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		// Copy description immediately to avoid memory issues across DLL boundaries
		decString desc = e.GetDescription();
		LastError = FString::Printf(TEXT("Error generating rig %s: %s"),
			*Skeleton->GetName(), UTF8_TO_TCHAR(desc.GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating rig: %s"),
			*Skeleton->GetName());
		Context.LogError(LastError);
		return false;
	}
}

void FRigGenerator::BuildRig(deRig* Rig, const FReferenceSkeleton& RefSkeleton)
{
	int32 BoneCount = RefSkeleton.GetNum();

	Context.LogInfo(FString::Printf(TEXT("Building rig with %d bones"), BoneCount));

	// Add bones to rig
	for (int32 BoneIndex = 0; BoneIndex < BoneCount; ++BoneIndex)
	{
		const FMeshBoneInfo& BoneInfo = RefSkeleton.GetRefBoneInfo()[BoneIndex];
		const FTransform& BonePose = RefSkeleton.GetRefBonePose()[BoneIndex];
		
		FString BoneName = FConversionUtils::SanitizeName(BoneInfo.Name.ToString());
		
		// Create bone
		deRigBone::Ref bone = deRigBone::Ref::New(TCHAR_TO_UTF8(*BoneName));
		
		// Set parent bone index
		bone->SetParent(BoneInfo.ParentIndex);
		
		// Convert position from Unreal to Drag[en]gine coordinates
		FVector UEPos = BonePose.GetLocation();
		FVector DEPos = FConversionUtils::PositionUEToDE(UEPos);
		bone->SetPosition(decVector(DEPos.X, DEPos.Y, DEPos.Z));
		
		// Convert rotation from Unreal to Drag[en]gine coordinates
		FQuat UEQuat = BonePose.GetRotation();
		FQuat DEQuat = FConversionUtils::RotationUEToDE(UEQuat);
		FRotator DERot = DEQuat.Rotator();
		
		// Convert to radians
		decVector rotRad(
			FMath::DegreesToRadians(DERot.Roll),
			FMath::DegreesToRadians(DERot.Pitch),
			FMath::DegreesToRadians(DERot.Yaw)
		);
		bone->SetRotation(rotRad);
		
		// Set default mass (1 kg for dynamic bones)
		bone->SetMass(1.0f);
		bone->SetDynamic(false);
		
		// Add bone to rig
		Rig->AddBone(std::move(bone));
	}
	
	// Set root bone (typically the first bone)
	if (BoneCount > 0)
	{
		Rig->SetRootBone(0);
	}
	
	// Prepare the rig (calculates matrices)
	Rig->Prepare();
}

#pragma pop_macro("delete")
#pragma pop_macro("new")
