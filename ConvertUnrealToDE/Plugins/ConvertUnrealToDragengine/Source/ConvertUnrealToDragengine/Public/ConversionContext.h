// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionUtils.h"
#include "WindowsUndefs.h"

/**
 * Tracks the state of a conversion operation.
 * Holds the output directory, conversion log, and asset path mappings.
 */
class CONVERTUNREALTODRAGENGINE_API FConversionContext
{
public:
	FConversionContext(const FString& OutputDirectory);
	~FConversionContext();

	// Output directory access
	const FString& GetOutputDirectory() const { return OutputDir; }
	const FString& GetDataDirectory() const { return DataDir; }
	const FString& GetContentDirectory() const { return ContentDir; }

	// Sub-content directories
	FString GetModelsDirectory() const { return ContentDir / TEXT("models"); }
	FString GetSkinsDirectory() const { return ContentDir / TEXT("skins"); }
	FString GetRigsDirectory() const { return ContentDir / TEXT("rigs"); }
	FString GetAnimationsDirectory() const { return ContentDir / TEXT("animations"); }
	FString GetAnimatorsDirectory() const { return ContentDir / TEXT("animators"); }
	FString GetSoundsDirectory() const { return ContentDir / TEXT("sounds"); }
	FString GetElementClassesDirectory() const { return ContentDir / TEXT("elementClasses"); }
	FString GetBehaviorsDirectory() const { return ContentDir / TEXT("behaviors"); }
	FString GetStateMachinesDirectory() const { return ContentDir / TEXT("stateMachines"); }
	FString GetEmittersDirectory() const { return ContentDir / TEXT("emitters"); }
	FString GetImagesDirectory() const { return ContentDir / TEXT("images"); }
	FString GetWorldsDirectory() const { return ContentDir / TEXT("worlds"); }
	FString GetMaterialsDirectory() const { return ContentDir / TEXT("materials"); }

	// Asset path mapping: Unreal asset path -> Drag[en]gine relative path
	void AddAssetPathMapping(const FString& UEAssetPath, const FString& DEAssetPath);
	bool FindAssetPathMapping(const FString& UEAssetPath, FString& OutDEPath) const;
	const TMap<FString, FString>& GetAssetPathMappings() const { return AssetPathMappings; }

	// Conversion log
	enum class ELogEntryType
	{
		Info,
		Warning,
		Error,
		Success
	};

	struct FLogEntry
	{
		ELogEntryType Type;
		FString Message;
		FString AssetPath;
	};

	void LogInfo(const FString& Message, const FString& AssetPath = TEXT(""));
	void LogWarning(const FString& Message, const FString& AssetPath = TEXT(""));
	void LogError(const FString& Message, const FString& AssetPath = TEXT(""));
	void LogSuccess(const FString& Message, const FString& AssetPath = TEXT(""));

	const TArray<FLogEntry>& GetLogEntries() const { return LogEntries; }
	int32 GetErrorCount() const { return ErrorCount; }
	int32 GetWarningCount() const { return WarningCount; }

	// Progress tracking
	void SetProgress(float InProgress) { Progress = InProgress; }
	float GetProgress() const { return Progress; }

	void SetCurrentTask(const FString& Task) { CurrentTask = Task; }
	const FString& GetCurrentTask() const { return CurrentTask; }

	// Project name
	void SetProjectName(const FString& Name) { ProjectName = Name; }
	const FString& GetProjectName() const { return ProjectName; }

	// Ensure all output directories exist
	bool CreateOutputDirectories();

private:
	FString OutputDir;
	FString DataDir;
	FString ContentDir;
	FString ProjectName;

	TMap<FString, FString> AssetPathMappings;
	TArray<FLogEntry> LogEntries;
	int32 ErrorCount;
	int32 WarningCount;

	float Progress;
	FString CurrentTask;
};
