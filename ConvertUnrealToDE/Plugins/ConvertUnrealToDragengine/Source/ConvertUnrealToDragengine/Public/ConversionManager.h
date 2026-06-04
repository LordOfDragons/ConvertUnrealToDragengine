// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "AssetExporter.h"
#include "ElementClassGenerator.h"
#include "SkinGenerator.h"
#include "WorldConverter.h"
#include "ProjectFileGenerator.h"
#include "DragengineLibrary.h"
#include "ModelGenerator.h"

class UWorld;
class ULevel;
class FRigGenerator;
class FAnimatorGenerator;
class FAnimationGenerator;
class FModelGenerator;

/**
 * Main conversion orchestrator that coordinates the entire
 * Unreal-to-Drag[en]gine conversion process.
 */
class CONVERTUNREALTODRAGENGINE_API FConversionManager
{
public:
	FConversionManager();
	~FConversionManager();

	// Initialize with output directory and optional engine library
	bool Initialize(const FString& OutputDirectory, DragengineLibrary* EngineLibrary = nullptr);

	// Run the full conversion
	bool ConvertProject();

	// Get the conversion context
	FConversionContext& GetContext() { return *Context; }
	const FConversionContext& GetContext() const { return *Context; }

	// Progress delegate
	DECLARE_DELEGATE_TwoParams(FOnConversionProgress, float /*Progress*/, const FString& /*CurrentTask*/);
	DECLARE_DELEGATE_OneParam(FOnConversionComplete, bool /*bSuccess*/);

	FOnConversionProgress OnProgress;
	FOnConversionComplete OnComplete;

	// Drag[en]gine engine library (not owned)
	DragengineLibrary* EngineLibrary;

private:
	TUniquePtr<FConversionContext> Context;
	TUniquePtr<FAssetExporter> AssetExporter;
	TUniquePtr<FElementClassGenerator> ElementClassGen;
	TUniquePtr<FSkinGenerator> SkinGen;
	TUniquePtr<FRigGenerator> RigGen;
	TUniquePtr<FAnimatorGenerator> AnimatorGen;
	TUniquePtr<FAnimationGenerator> AnimGen;
	TUniquePtr<FModelGenerator> ModelGen;
	TUniquePtr<FWorldConverter> WorldConverter;
	TUniquePtr<FProjectFileGenerator> ProjectGen;

	// Conversion steps
	bool Step_CreateDirectories();
	bool Step_ExportAndConvertAssets();
	bool Step_GenerateElementClasses();
	bool Step_GenerateSkins();
	bool Step_GenerateRigs();
	bool Step_GenerateAnimators();
	bool Step_ConvertLevels();
	bool Step_GenerateProjectFiles();
	bool Step_GenerateConversionReport();

	// Helper to update progress
	void UpdateProgress(float Progress, const FString& Task);

	// Collect all actors from the current world
	void CollectActors(TArray<AActor*>& OutActors);

	// Collect all blueprints from the project
	void CollectBlueprints(TArray<UBlueprint*>& OutBlueprints);
};
