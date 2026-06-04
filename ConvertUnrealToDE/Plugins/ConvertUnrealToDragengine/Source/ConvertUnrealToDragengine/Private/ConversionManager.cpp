// Copyright Epic Games, Inc. All Rights Reserved.

#include "ConversionManager.h"
#include "ConversionUtils.h"
#include "AssetExporter.h"
#include "ElementClassGenerator.h"
#include "SkinGenerator.h"
#include "RigGenerator.h"
#include "AnimatorGenerator.h"
#include "AnimationGenerator.h"
#include "WorldConverter.h"
#include "ProjectFileGenerator.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/Blueprint.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundWave.h"
#include "GameFramework/Actor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"

FConversionManager::FConversionManager() :
	EngineLibrary(nullptr)
{
}

FConversionManager::~FConversionManager()
{
}

bool FConversionManager::Initialize(const FString& OutputDirectory, DragengineLibrary* EngineLib)
{
	EngineLibrary = EngineLib;
	Context = MakeUnique<FConversionContext>(OutputDirectory);

	// Set project name from output directory
	FString ProjectName = FPaths::GetBaseFilename(OutputDirectory);
	Context->SetProjectName(ProjectName);

	// Initialize the Drag[en]gine engine instance BEFORE creating generators
	// so they get a valid engine pointer
	if (EngineLibrary && EngineLibrary->IsReady())
	{
		if (EngineLibrary->CreateEngineInstance(Context->GetDataDirectory()))
		{
			FString logPath = EngineLibrary->GetEngineLogPath();
			logPath.ReplaceInline(TEXT("/"), TEXT("\\"));
			Context->LogInfo(TEXT("Drag[en]gine engine initialized successfully"));
			Context->LogInfo(FString::Printf(TEXT("Engine log file: %s"), *logPath));
		}
		else
		{
			Context->LogWarning(FString::Printf(TEXT("Failed to initialize engine: %s."), *EngineLibrary->GetProblem()));
			return false;
		}
	}
	
	if(!EngineLibrary || !EngineLibrary->GetEngine())
	{
		Context->LogWarning(FString::Printf(TEXT("Game engine not ready.")));
		return false;
	}

	AssetExporter = MakeUnique<FAssetExporter>(*Context);
	ElementClassGen = MakeUnique<FElementClassGenerator>(*Context, EngineLibrary->GetEngine());
	SkinGen = MakeUnique<FSkinGenerator>(*Context, EngineLibrary->GetInternalEngine());
	RigGen = MakeUnique<FRigGenerator>(*Context, EngineLibrary->GetInternalEngine());
	AnimatorGen = MakeUnique<FAnimatorGenerator>(*Context);
	AnimGen = MakeUnique<FAnimationGenerator>(*Context, EngineLibrary->GetEngine());
	ModelGen = MakeUnique<FModelGenerator>(*Context, EngineLibrary->GetEngine());
	WorldConverter = MakeUnique<FWorldConverter>(*Context);
	ProjectGen = MakeUnique<FProjectFileGenerator>(*Context);

	Context->LogInfo(FString::Printf(TEXT("Conversion initialized. Output: %s"), *OutputDirectory));
	return true;
}

bool FConversionManager::ConvertProject()
{
	Context->LogInfo(TEXT("=== Starting Unreal to Drag[en]gine Conversion ==="));

	bool bSuccess = true;

	// Engine already initialized during Initialize(), just start conversion
	bSuccess &= Step_CreateDirectories();
	UpdateProgress(0.05f, TEXT("Creating directories..."));

	bSuccess &= Step_ExportAndConvertAssets();
	UpdateProgress(0.30f, TEXT("Exporting and converting assets..."));

	bSuccess &= Step_GenerateElementClasses();
	UpdateProgress(0.50f, TEXT("Generating element classes..."));

//	bSuccess &= Step_GenerateSkins();
//	UpdateProgress(0.60f, TEXT("Generating skins..."));

//	bSuccess &= Step_GenerateRigs();
//	UpdateProgress(0.65f, TEXT("Generating rigs..."));

	bSuccess &= Step_GenerateAnimators();
	UpdateProgress(0.70f, TEXT("Generating animators..."));

	bSuccess &= Step_ConvertLevels();
	UpdateProgress(0.80f, TEXT("Converting levels..."));

	bSuccess &= Step_GenerateProjectFiles();
	UpdateProgress(0.90f, TEXT("Generating project files..."));

	bSuccess &= Step_GenerateConversionReport();
	UpdateProgress(1.0f, TEXT("Generating conversion report..."));

	if (bSuccess)
	{
		Context->LogInfo(TEXT("=== Conversion completed successfully ==="));
	}
	else
	{
		Context->LogWarning(TEXT("=== Conversion completed with warnings/errors ==="));
	}

	Context->LogInfo(FString::Printf(TEXT("Errors: %d, Warnings: %d"),
		Context->GetErrorCount(), Context->GetWarningCount()));

	OnComplete.ExecuteIfBound(bSuccess);
	return bSuccess;
}

bool FConversionManager::Step_CreateDirectories()
{
	Context->LogInfo(TEXT("Step 1: Creating output directories..."));
	return Context->CreateOutputDirectories();
}

bool FConversionManager::Step_ExportAndConvertAssets()
{
	Context->LogInfo(TEXT("Step 2: Exporting and converting assets..."));

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(FName("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FString> PathsToScan;
	PathsToScan.Add(TEXT("/Game/"));
	AssetRegistry.ScanPathsSynchronous(PathsToScan);

	bool bSuccess = true;

	// Collect and export static meshes
	{
		TArray<FAssetData> MeshAssets;
		AssetRegistry.GetAssetsByClass(UStaticMesh::StaticClass()->GetClassPathName(), MeshAssets, true);
		Context->LogInfo(FString::Printf(TEXT("Found %d static meshes"), MeshAssets.Num()));

		int32 ProcessedCount = 0;
		for (const FAssetData& AssetData : MeshAssets)
		{
			UStaticMesh* Mesh = Cast<UStaticMesh>(AssetData.GetAsset());
			if (Mesh)
			{
				FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("models"));
				FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".demodel");
				Context->AddAssetPathMapping(Mesh->GetPathName(), RelPath + TEXT(".demodel"));
				ModelGen->GenerateFromStaticMesh(Mesh, OutputPath);
			}
			
			ProcessedCount++;
			if (ProcessedCount % 10 == 0)
			{
				float Progress = 0.05f + (0.10f * ProcessedCount / MeshAssets.Num());
				UpdateProgress(Progress, FString::Printf(TEXT("Converting static meshes (%d/%d)..."), ProcessedCount, MeshAssets.Num()));
			}
		}
	}

	// Collect and export skeletal meshes
	{
		TArray<FAssetData> SkelMeshAssets;
		AssetRegistry.GetAssetsByClass(USkeletalMesh::StaticClass()->GetClassPathName(), SkelMeshAssets, true);
		Context->LogInfo(FString::Printf(TEXT("Found %d skeletal meshes"), SkelMeshAssets.Num()));

		int32 ProcessedCount = 0;
		for (const FAssetData& AssetData : SkelMeshAssets)
		{
			USkeletalMesh* Mesh = Cast<USkeletalMesh>(AssetData.GetAsset());
			if (Mesh)
			{
				FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("models"));
				FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".demodel");
				Context->AddAssetPathMapping(Mesh->GetPathName(), RelPath + TEXT(".demodel"));
				ModelGen->GenerateFromSkeletalMesh(Mesh, OutputPath);
			}
			
			ProcessedCount++;
			if (ProcessedCount % 5 == 0)
			{
				float Progress = 0.15f + (0.05f * ProcessedCount / SkelMeshAssets.Num());
				UpdateProgress(Progress, FString::Printf(TEXT("Converting skeletal meshes (%d/%d)..."), ProcessedCount, SkelMeshAssets.Num()));
			}
		}
	}

	// Collect and export textures
	if(false){
		TArray<FAssetData> TextureAssets;
		AssetRegistry.GetAssetsByClass(UTexture2D::StaticClass()->GetClassPathName(), TextureAssets, true);
		Context->LogInfo(FString::Printf(TEXT("Found %d textures"), TextureAssets.Num()));

		int32 ProcessedCount = 0;
		for (const FAssetData& AssetData : TextureAssets)
		{
			UTexture2D* Texture = Cast<UTexture2D>(AssetData.GetAsset());
			if (Texture)
			{
				FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("images"));
				FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".png");
				Context->AddAssetPathMapping(Texture->GetPathName(), RelPath + TEXT(".png"));
				AssetExporter->ExportTexture(Texture, OutputPath);
			}
			
			ProcessedCount++;
			if (ProcessedCount % 20 == 0)
			{
				float Progress = 0.20f + (0.05f * ProcessedCount / TextureAssets.Num());
				UpdateProgress(Progress, FString::Printf(TEXT("Exporting textures (%d/%d)..."), ProcessedCount, TextureAssets.Num()));
			}
		}
	}

	// Collect and export sounds
	if(false){
		TArray<FAssetData> SoundAssets;
		AssetRegistry.GetAssetsByClass(USoundWave::StaticClass()->GetClassPathName(), SoundAssets, true);
		Context->LogInfo(FString::Printf(TEXT("Found %d sounds"), SoundAssets.Num()));

		for (const FAssetData& AssetData : SoundAssets)
		{
			USoundWave* Sound = Cast<USoundWave>(AssetData.GetAsset());
			if (Sound)
			{
				FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("sounds"));
				FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".wav");
				Context->AddAssetPathMapping(Sound->GetPathName(), RelPath + TEXT(".wav"));
				AssetExporter->ExportSoundWave(Sound, OutputPath);
			}
		}
	}

	return bSuccess;
}

bool FConversionManager::Step_GenerateElementClasses()
{
	Context->LogInfo(TEXT("Step 3: Generating element classes..."));

	bool bSuccess = true;

	// Convert blueprints
	TArray<UBlueprint*> Blueprints;
	CollectBlueprints(Blueprints);
	Context->LogInfo(FString::Printf(TEXT("Found %d blueprints"), Blueprints.Num()));

	for (UBlueprint* Blueprint : Blueprints)
	{
		if (!Blueprint)
		{
			continue;
		}

		FString ClassName = FConversionUtils::SanitizeName(Blueprint->GetName());
		FString OutputPath = Context->GetElementClassesDirectory() / ClassName + TEXT(".deeclass");

		if (!ElementClassGen->GenerateFromBlueprint(Blueprint, OutputPath))
		{
			Context->LogWarning(FString::Printf(TEXT("Failed to generate element class for blueprint: %s"), *Blueprint->GetName()));
		}
	}

	// Convert actors from current world
	TArray<AActor*> Actors;
	CollectActors(Actors);
	Context->LogInfo(FString::Printf(TEXT("Found %d actors in current world"), Actors.Num()));

	TSet<FString> ProcessedClasses;
	for (AActor* Actor : Actors)
	{
		if (!Actor)
		{
			continue;
		}

		FString ClassName = FConversionUtils::SanitizeName(Actor->GetClass()->GetName());
		if (ProcessedClasses.Contains(ClassName))
		{
			continue;
		}
		ProcessedClasses.Add(ClassName);

		FString OutputPath = Context->GetElementClassesDirectory() / ClassName + TEXT(".deeclass");

		if (!ElementClassGen->GenerateFromActorClass(Actor->GetClass(), OutputPath))
		{
			Context->LogWarning(FString::Printf(TEXT("Failed to generate element class for actor class: %s"), *Actor->GetClass()->GetName()));
		}
	}

	return bSuccess;
}

bool FConversionManager::Step_GenerateSkins()
{
	Context->LogInfo(TEXT("Step 4: Generating skins..."));

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(FName("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetData> TextureAssets;
	AssetRegistry.GetAssetsByClass(UTexture2D::StaticClass()->GetClassPathName(), TextureAssets, true);

	for (const FAssetData& AssetData : TextureAssets)
	{
		UTexture2D* Texture = Cast<UTexture2D>(AssetData.GetAsset());
		if (Texture)
		{
			FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("skins"));
			FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".deskin");
			Context->AddAssetPathMapping(Texture->GetPathName(), RelPath + TEXT(".deskin"));
			SkinGen->GenerateFromTexture(Texture, OutputPath);
		}
	}

	return true;
}

bool FConversionManager::Step_GenerateRigs()
{
	Context->LogInfo(TEXT("Step 4.5: Generating rigs..."));

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(FName("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetData> SkeletalMeshAssets;
	AssetRegistry.GetAssetsByClass(USkeletalMesh::StaticClass()->GetClassPathName(), SkeletalMeshAssets, true);

	for (const FAssetData& AssetData : SkeletalMeshAssets)
	{
		USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(AssetData.GetAsset());
		if (SkeletalMesh)
		{
			FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("rigs"));
			FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".derig");
			Context->AddAssetPathMapping(SkeletalMesh->GetPathName(), RelPath + TEXT(".derig"));
			RigGen->GenerateFromSkeletalMesh(SkeletalMesh, OutputPath);
		}
	}

	return true;
}

bool FConversionManager::Step_GenerateAnimators()
{
	Context->LogInfo(TEXT("Step 5: Generating animators and animations..."));

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(FName("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	// Get all skeletal meshes
	TArray<FAssetData> SkeletalMeshAssets;
	AssetRegistry.GetAssetsByClass(USkeletalMesh::StaticClass()->GetClassPathName(), SkeletalMeshAssets, true);

	// Get all animation sequences
	TArray<FAssetData> AnimSequenceAssets;
	AssetRegistry.GetAssetsByClass(UAnimSequence::StaticClass()->GetClassPathName(), AnimSequenceAssets, true);

	Context->LogInfo(FString::Printf(TEXT("Found %d skeletal meshes and %d animation sequences"),
		SkeletalMeshAssets.Num(), AnimSequenceAssets.Num()));

	// First, generate .deanim files for all animation sequences
	for (const FAssetData& AssetData : AnimSequenceAssets)
	{
		UAnimSequence* AnimSeq = Cast<UAnimSequence>(AssetData.GetAsset());
		if (AnimSeq)
		{
			FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("animations"));
			FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".deanim");
			Context->AddAssetPathMapping(AnimSeq->GetPathName(), RelPath + TEXT(".deanim"));
			AnimGen->GenerateFromAnimSequence(AnimSeq, OutputPath);
		}
	}

	// Group animation sequences by their skeleton
	TMap<USkeleton*, TArray<UAnimSequence*>> AnimsBySkeletonMap;
	for (const FAssetData& AssetData : AnimSequenceAssets)
	{
		UAnimSequence* AnimSeq = Cast<UAnimSequence>(AssetData.GetAsset());
		if (AnimSeq && AnimSeq->GetSkeleton())
		{
			TArray<UAnimSequence*>& AnimArray = AnimsBySkeletonMap.FindOrAdd(AnimSeq->GetSkeleton());
			AnimArray.Add(AnimSeq);
		}
	}

	// Generate .deanimator files for each skeletal mesh
	for (const FAssetData& AssetData : SkeletalMeshAssets)
	{
		USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(AssetData.GetAsset());
		if (!SkeletalMesh || !SkeletalMesh->GetSkeleton())
		{
			continue;
		}

		// Find animations for this skeleton
		TArray<UAnimSequence*> Animations;
		if (TArray<UAnimSequence*>* FoundAnims = AnimsBySkeletonMap.Find(SkeletalMesh->GetSkeleton()))
		{
			Animations = *FoundAnims;
		}

		FString RelPath = FConversionUtils::AssetPathToDEPath(AssetData.GetObjectPathString(), TEXT("animators"));
		FString OutputPath = Context->GetDataDirectory() / RelPath + TEXT(".deanimator");
		FString AnimatorName = FConversionUtils::SanitizeName(SkeletalMesh->GetName());
		Context->AddAssetPathMapping(SkeletalMesh->GetPathName(), RelPath + TEXT(".deanimator"));

		if (AnimatorGen->GenerateFromSkeletalMesh(SkeletalMesh, Animations, OutputPath))
		{
			Context->LogSuccess(FString::Printf(TEXT("Generated animator: %s (%d animations)"),
				*AnimatorName, Animations.Num()));
		}
		else
		{
			Context->LogWarning(FString::Printf(TEXT("Failed to generate animator: %s"), *AnimatorName));
		}
	}

	return true;
}

bool FConversionManager::Step_ConvertLevels()
{
	Context->LogInfo(TEXT("Step 6: Converting levels..."));

	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World)
	{
		Context->LogWarning(TEXT("No current world to convert"));
		return true;
	}

	FString WorldName = FConversionUtils::SanitizeName(World->GetName());
	Context->LogInfo(FString::Printf(TEXT("Converting world: %s"), *World->GetName()));

	// Generate .deworld file
	FString WorldPath = Context->GetWorldsDirectory() / WorldName + TEXT(".deworld");
	if (WorldConverter && WorldConverter->GenerateFromWorld(World, WorldPath))
	{
		Context->LogSuccess(FString::Printf(TEXT("Generated world file: %s"), *WorldPath));
	}
	else
	{
		Context->LogWarning(FString::Printf(TEXT("Failed to generate world file: %s"), *WorldPath));
	}

	// Also generate a text report for reference
	FString ReportPath = Context->GetWorldsDirectory() / WorldName + TEXT("_level_report.txt");
	FString ReportContent;
	ReportContent += FString::Printf(TEXT("Level Conversion Report: %s\n"), *World->GetName());
	ReportContent += TEXT("=====================================\n\n");

	TArray<AActor*> Actors;
	CollectActors(Actors);

	for (AActor* Actor : Actors)
	{
		if (!Actor)
		{
			continue;
		}

		FVector UEPose = Actor->GetActorLocation();
		FVector DEPos = FConversionUtils::PositionUEToDE(UEPose);
		FRotator UERot = Actor->GetActorRotation();
		FVector UEScale = Actor->GetActorScale3D();

		ReportContent += FString::Printf(TEXT("Actor: %s\n"), *Actor->GetName());
		ReportContent += FString::Printf(TEXT("  Class: %s\n"), *Actor->GetClass()->GetName());
		ReportContent += FString::Printf(TEXT("  Position (UE): %s -> (DE): %s\n"), *UEPose.ToString(), *DEPos.ToString());
		ReportContent += FString::Printf(TEXT("  Rotation (UE): %s\n"), *UERot.ToString());
		ReportContent += FString::Printf(TEXT("  Scale (UE): %s -> (DE): %s\n"), *UEScale.ToString(), *FConversionUtils::ScaleUEToDE(UEScale).ToString());
		ReportContent += TEXT("\n");
	}

	FFileHelper::SaveStringToFile(ReportContent, *ReportPath);
	Context->LogInfo(FString::Printf(TEXT("Level report saved: %s"), *ReportPath));

	return true;
}

bool FConversionManager::Step_GenerateProjectFiles()
{
	Context->LogInfo(TEXT("Step 7: Generating project files..."));

	FString ProjectName = Context->GetProjectName();
	if (ProjectName.IsEmpty())
	{
		ProjectName = TEXT("ConvertedProject");
	}

	bool bSuccess = true;

	FString DegpPath = Context->GetOutputDirectory() / ProjectName + TEXT(".degp");
	bSuccess &= ProjectGen->GenerateGameProject(DegpPath);

	FString DegdPath = Context->GetOutputDirectory() / ProjectName + TEXT(".degd");
	bSuccess &= ProjectGen->GenerateGameDefinition(DegdPath);

	return bSuccess;
}

bool FConversionManager::Step_GenerateConversionReport()
{
	Context->LogInfo(TEXT("Step 8: Generating conversion report..."));

	FString ReportPath = Context->GetOutputDirectory() / TEXT("conversion_report.txt");
	FString ReportContent;

	ReportContent += TEXT("Unreal to Drag[en]gine Conversion Report\n");
	ReportContent += TEXT("======================================\n\n");
	ReportContent += FString::Printf(TEXT("Project: %s\n"), *Context->GetProjectName());
	ReportContent += FString::Printf(TEXT("Output: %s\n"), *Context->GetOutputDirectory());

	if (EngineLibrary && EngineLibrary->IsReady())
	{
		ReportContent += FString::Printf(TEXT("Engine: %s\n"), *EngineLibrary->GetPathDragengine());
		ReportContent += FString::Printf(TEXT("Engine Running: %s\n"), EngineLibrary->IsEngineRunning() ? TEXT("Yes") : TEXT("No"));
	}
	else
	{
		ReportContent += TEXT("Engine: Not available (XML-only conversion)\n");
	}

	ReportContent += FString::Printf(TEXT("Errors: %d\n"), Context->GetErrorCount());
	ReportContent += FString::Printf(TEXT("Warnings: %d\n\n"), Context->GetWarningCount());

	ReportContent += TEXT("Conversion Log:\n");
	ReportContent += TEXT("---------------\n");

	for (const FConversionContext::FLogEntry& Entry : Context->GetLogEntries())
	{
		FString TypeStr;
		switch (Entry.Type)
		{
		case FConversionContext::ELogEntryType::Info: TypeStr = TEXT("INFO"); break;
		case FConversionContext::ELogEntryType::Warning: TypeStr = TEXT("WARN"); break;
		case FConversionContext::ELogEntryType::Error: TypeStr = TEXT("ERROR"); break;
		case FConversionContext::ELogEntryType::Success: TypeStr = TEXT("OK"); break;
		}

		ReportContent += FString::Printf(TEXT("[%s] %s"), *TypeStr, *Entry.Message);
		if (!Entry.AssetPath.IsEmpty())
		{
			ReportContent += FString::Printf(TEXT(" (Asset: %s)"), *Entry.AssetPath);
		}
		ReportContent += TEXT("\n");
	}

	ReportContent += TEXT("\nAsset Path Mappings:\n");
	ReportContent += TEXT("-------------------\n");

	for (const auto& Pair : Context->GetAssetPathMappings())
	{
		ReportContent += FString::Printf(TEXT("%s -> %s\n"), *Pair.Key, *Pair.Value);
	}

	FFileHelper::SaveStringToFile(ReportContent, *ReportPath);
	Context->LogSuccess(FString::Printf(TEXT("Conversion report saved: %s"), *ReportPath));

	return true;
}

void FConversionManager::UpdateProgress(float Progress, const FString& Task)
{
	Context->SetProgress(Progress);
	Context->SetCurrentTask(Task);
	OnProgress.ExecuteIfBound(Progress, Task);
}

void FConversionManager::CollectActors(TArray<AActor*>& OutActors)
{
	OutActors.Empty();

	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World)
	{
		return;
	}

	for (ULevel* Level : World->GetLevels())
	{
		if (Level)
		{
			for (AActor* Actor : Level->Actors)
			{
				if (Actor)
				{
					OutActors.Add(Actor);
				}
			}
		}
	}
}

void FConversionManager::CollectBlueprints(TArray<UBlueprint*>& OutBlueprints)
{
	OutBlueprints.Empty();

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(FName("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetData> BlueprintAssets;
	AssetRegistry.GetAssetsByClass(UBlueprint::StaticClass()->GetClassPathName(), BlueprintAssets, true);

	for (const FAssetData& AssetData : BlueprintAssets)
	{
		UBlueprint* Blueprint = Cast<UBlueprint>(AssetData.GetAsset());
		if (Blueprint)
		{
			OutBlueprints.Add(Blueprint);
		}
	}
}
