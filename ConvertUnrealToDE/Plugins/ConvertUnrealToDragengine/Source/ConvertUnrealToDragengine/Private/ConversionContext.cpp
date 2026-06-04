// Copyright Epic Games, Inc. All Rights Reserved.

#include "ConversionContext.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"

FConversionContext::FConversionContext(const FString& OutputDirectory)
	: OutputDir(OutputDirectory)
	, ErrorCount(0)
	, WarningCount(0)
	, Progress(0.0f)
{
	DataDir = OutputDir / TEXT("data");
	ContentDir = DataDir / TEXT("content");
}

FConversionContext::~FConversionContext()
{
}

void FConversionContext::AddAssetPathMapping(const FString& UEAssetPath, const FString& DEAssetPath)
{
	AssetPathMappings.Add(UEAssetPath, DEAssetPath);
}

bool FConversionContext::FindAssetPathMapping(const FString& UEAssetPath, FString& OutDEPath) const
{
	const FString* Found = AssetPathMappings.Find(UEAssetPath);
	if (Found)
	{
		OutDEPath = *Found;
		return true;
	}
	return false;
}

void FConversionContext::LogInfo(const FString& Message, const FString& AssetPath)
{
	FLogEntry Entry;
	Entry.Type = ELogEntryType::Info;
	Entry.Message = Message;
	Entry.AssetPath = AssetPath;
	LogEntries.Add(Entry);
	UE_LOG(LogTemp, Log, TEXT("[ConvertDE] %s"), *Message);
}

void FConversionContext::LogWarning(const FString& Message, const FString& AssetPath)
{
	FLogEntry Entry;
	Entry.Type = ELogEntryType::Warning;
	Entry.Message = Message;
	Entry.AssetPath = AssetPath;
	LogEntries.Add(Entry);
	WarningCount++;
	UE_LOG(LogTemp, Warning, TEXT("[ConvertDE] %s"), *Message);
}

void FConversionContext::LogError(const FString& Message, const FString& AssetPath)
{
	FLogEntry Entry;
	Entry.Type = ELogEntryType::Error;
	Entry.Message = Message;
	Entry.AssetPath = AssetPath;
	LogEntries.Add(Entry);
	ErrorCount++;
	UE_LOG(LogTemp, Error, TEXT("[ConvertDE] %s"), *Message);
}

void FConversionContext::LogSuccess(const FString& Message, const FString& AssetPath)
{
	FLogEntry Entry;
	Entry.Type = ELogEntryType::Success;
	Entry.Message = Message;
	Entry.AssetPath = AssetPath;
	LogEntries.Add(Entry);
	UE_LOG(LogTemp, Log, TEXT("[ConvertDE] %s"), *Message);
}

bool FConversionContext::CreateOutputDirectories()
{
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

	TArray<FString> DirsToCreate;
	DirsToCreate.Add(DataDir);
	DirsToCreate.Add(ContentDir);
	DirsToCreate.Add(DataDir / TEXT("cache"));

	for (const FString& Dir : DirsToCreate)
	{
		if (!FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir))
		{
			LogError(FString::Printf(TEXT("Failed to create directory: %s"), *Dir));
			return false;
		}
	}

	LogInfo(TEXT("Output directories created successfully."));
	return true;
}
