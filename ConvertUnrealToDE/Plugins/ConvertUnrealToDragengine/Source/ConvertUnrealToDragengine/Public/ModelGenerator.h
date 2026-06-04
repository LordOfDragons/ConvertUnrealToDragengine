// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEBridge.h"

class UStaticMesh;
class USkeletalMesh;

namespace DEBridge {
	class Engine;
	typedef void* ModelHandle;
}

// Builder for static meshes
class FStaticMeshBuilder : public DEBridge::ModelBuilder
{
public:
	FStaticMeshBuilder(UStaticMesh* Mesh, FConversionContext& Ctx)
		: StaticMesh(Mesh), Context(Ctx) {}
	
	void BuildModel(void* model) override;
	
private:
	UStaticMesh* StaticMesh;
	FConversionContext& Context;
};

// Builder for skeletal meshes
class FSkeletalMeshBuilder : public DEBridge::ModelBuilder
{
public:
	FSkeletalMeshBuilder(USkeletalMesh* Mesh, FConversionContext& Ctx)
		: SkeletalMesh(Mesh), Context(Ctx) {}
	
	void BuildModel(void* model) override;
	
private:
	USkeletalMesh* SkeletalMesh;
	FConversionContext& Context;
};

/**
 * Generates Drag[en]gine Model (.demodel) binary files
 * from Unreal meshes using DEBridge.
 */
class CONVERTUNREALTODRAGENGINE_API FModelGenerator
{
public:
	FModelGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine);
	~FModelGenerator();

	// Generate a .demodel file from a static mesh
	bool GenerateFromStaticMesh(UStaticMesh* Mesh, const FString& OutputPath);

	// Generate a .demodel file from a skeletal mesh
	bool GenerateFromSkeletalMesh(USkeletalMesh* Mesh, const FString& OutputPath);

private:
	FConversionContext& Context;
	DEBridge::Engine* Engine;
	FString LastError;
};
