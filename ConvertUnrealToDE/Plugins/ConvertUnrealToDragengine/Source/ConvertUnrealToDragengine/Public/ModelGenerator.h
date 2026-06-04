// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"

class UStaticMesh;
class USkeletalMesh;
class deEngine;
class deModel;

/**
 * Generates Drag[en]gine Model (.demodel) binary files
 * from Unreal meshes using deModelBuilder.
 */
class CONVERTUNREALTODRAGENGINE_API FModelGenerator
{
public:
	FModelGenerator(FConversionContext& InContext, deEngine* InEngine);
	~FModelGenerator();

	// Generate a .demodel file from a static mesh
	bool GenerateFromStaticMesh(UStaticMesh* Mesh, const FString& OutputPath);

	// Generate a .demodel file from a skeletal mesh
	bool GenerateFromSkeletalMesh(USkeletalMesh* Mesh, const FString& OutputPath);

	// Build model from static mesh (called by builder)
	void BuildModel(deModel* Model, UStaticMesh* Mesh);

	// Build model from skeletal mesh (called by builder)
	void BuildModel(deModel* Model, USkeletalMesh* Mesh);

private:
	FConversionContext& Context;
	deEngine* Engine;
	FString LastError;
};
