// Copyright Epic Games, Inc. All Rights Reserved.

#include "ModelGenerator.h"
#include "ConversionUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "StaticMeshResources.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include <DEBridge.h>

// Dragengine headers still needed for building models (casted from void*)
#include <dragengine/resources/model/deModel.h>
#include <dragengine/resources/model/deModelLOD.h>
#include <dragengine/resources/model/deModelVertex.h>
#include <dragengine/resources/model/deModelFace.h>
#include <dragengine/resources/model/deModelTexture.h>
#include <dragengine/resources/model/deModelBone.h>
#include <dragengine/resources/model/deModelWeight.h>
#include <dragengine/resources/model/deModelTextureCoordinatesSet.h>
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif

FModelGenerator::FModelGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine)
	: Context(InContext)
	, Engine(InEngine)
{
}

FModelGenerator::~FModelGenerator()
{
}

bool FModelGenerator::GenerateFromStaticMesh(UStaticMesh* Mesh, const FString& OutputPath)
{
	if (!Mesh)
	{
		LastError = TEXT("Null static mesh pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Generating model from static mesh: %s"), *Mesh->GetName()));

	try
	{
		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create builder for this mesh
		FStaticMeshBuilder builder(Mesh, Context);
		
		// Create model through DEBridge with builder
		DEBridge::ModelHandle modelHandle = DEBridge::Model::Create(Engine, deVFSPath.GetString(), &builder);
		if (!modelHandle)
		{
			const char* error = DEBridge::Exception::GetLastError();
			LastError = FString::Printf(TEXT("Failed to create model: %s"), 
				error ? UTF8_TO_TCHAR(error) : TEXT("Unknown error"));
			DEBridge::Exception::ClearLastError();
			Context.LogError(LastError);
			return false;
		}

		// Save model using DEBridge
		DEBridge::Model::Save(Engine, modelHandle, deVFSPath.GetString());
		DEBridge::Model::Release(modelHandle);

		const char* saveError = DEBridge::Exception::GetLastError();
		if (saveError[0])
		{
			LastError = FString::Printf(TEXT("Failed to save model: %s"), UTF8_TO_TCHAR(saveError));
			DEBridge::Exception::ClearLastError();
			Context.LogError(LastError);
			return false;
		}

		Context.LogSuccess(FString::Printf(TEXT("Generated model: %s"), *OutputPath));
		return true;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating model: %s"),
			*Mesh->GetName());
		Context.LogError(LastError);
		return false;
	}
}

bool FModelGenerator::GenerateFromSkeletalMesh(USkeletalMesh* Mesh, const FString& OutputPath)
{
	if (!Mesh)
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

	Context.LogInfo(FString::Printf(TEXT("Generating model from skeletal mesh: %s"), *Mesh->GetName()));

	try
	{
		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		// Create builder for this mesh
		FSkeletalMeshBuilder builder(Mesh, Context);
		
		// Create model through DEBridge with builder
		DEBridge::ModelHandle modelHandle = DEBridge::Model::Create(Engine, deVFSPath.GetString(), &builder);
		if (!modelHandle)
		{
			const char* error = DEBridge::Exception::GetLastError();
			LastError = FString::Printf(TEXT("Failed to create model: %s"), 
				error ? UTF8_TO_TCHAR(error) : TEXT("Unknown error"));
			DEBridge::Exception::ClearLastError();
			Context.LogError(LastError);
			return false;
		}

		// Save model using DEBridge
		DEBridge::Model::Save(Engine, modelHandle, deVFSPath.GetString());
		DEBridge::Model::Release(modelHandle);

		const char* saveError = DEBridge::Exception::GetLastError();
		if (saveError[0])
		{
			LastError = FString::Printf(TEXT("Failed to save model: %s"), UTF8_TO_TCHAR(saveError));
			DEBridge::Exception::ClearLastError();
			Context.LogError(LastError);
			return false;
		}

		Context.LogSuccess(FString::Printf(TEXT("Generated model: %s"), *OutputPath));
		return true;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating model: %s"),
			*Mesh->GetName());
		Context.LogError(LastError);
		return false;
	}
}
