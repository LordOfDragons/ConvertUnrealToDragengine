// Copyright Epic Games, Inc. All Rights Reserved.

#include "AssetExporter.h"
#include "ConversionUtils.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundWave.h"
#include "Animation/AnimSequence.h"
#include "Exporters/Exporter.h"
#include "Modules/ModuleManager.h"

FAssetExporter::FAssetExporter(FConversionContext& InContext)
	: Context(InContext)
{
}

FAssetExporter::~FAssetExporter()
{
}

bool FAssetExporter::ExportStaticMesh(UStaticMesh* Mesh, const FString& OutputPath)
{
	if (!Mesh)
	{
		LastError = TEXT("Null mesh pointer");
		return false;
	}

	if (!EnsureDirectoryExists(OutputPath))
	{
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Exporting static mesh: %s -> %s"), *Mesh->GetName(), *OutputPath));

	FString OutputFile = OutputPath + TEXT(".fbx");
	UExporter* Exporter = UExporter::FindExporter(Mesh, TEXT("FBX"));
	if (!Exporter)
	{
		Exporter = UExporter::FindExporter(Mesh, TEXT("OBJ"));
		if (!Exporter)
		{
			Context.LogWarning(FString::Printf(TEXT("No exporter found for static mesh: %s"), *Mesh->GetName()));
			return false;
		}
		OutputFile = OutputPath + TEXT(".obj");
	}

	int32 bSuccess = UExporter::ExportToFile(Mesh, Exporter, *OutputFile, false, false, false);
	if (bSuccess > 0)
	{
		Context.LogSuccess(FString::Printf(TEXT("Exported static mesh to: %s"), *OutputFile));
	}
	else
	{
		Context.LogWarning(FString::Printf(TEXT("Failed to export static mesh: %s"), *Mesh->GetName()));
	}
	return bSuccess > 0;
}

bool FAssetExporter::ExportSkeletalMesh(USkeletalMesh* Mesh, const FString& OutputPath)
{
	if (!Mesh)
	{
		LastError = TEXT("Null skeletal mesh pointer");
		return false;
	}

	if (!EnsureDirectoryExists(OutputPath))
	{
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Exporting skeletal mesh: %s -> %s"), *Mesh->GetName(), *OutputPath));

	FString OutputFile = OutputPath + TEXT(".fbx");
	UExporter* Exporter = UExporter::FindExporter(Mesh, TEXT("FBX"));
	if (!Exporter)
	{
		Context.LogWarning(FString::Printf(TEXT("No FBX exporter found for skeletal mesh: %s"), *Mesh->GetName()));
		return false;
	}

	int32 bSuccess = UExporter::ExportToFile(Mesh, Exporter, *OutputFile, false, false, false);
	if (bSuccess > 0)
	{
		Context.LogSuccess(FString::Printf(TEXT("Exported skeletal mesh to: %s"), *OutputFile));
	}
	else
	{
		Context.LogWarning(FString::Printf(TEXT("Failed to export skeletal mesh: %s"), *Mesh->GetName()));
	}
	return bSuccess > 0;
}

bool FAssetExporter::ExportTexture(UTexture2D* Texture, const FString& OutputPath)
{
	if (!Texture)
	{
		LastError = TEXT("Null texture pointer");
		return false;
	}

	if (!EnsureDirectoryExists(OutputPath))
	{
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Exporting texture: %s -> %s"), *Texture->GetName(), *OutputPath));

	FString OutputFile = OutputPath + TEXT(".png");
	UExporter* Exporter = UExporter::FindExporter(Texture, TEXT("PNG"));
	if (!Exporter)
	{
		Exporter = UExporter::FindExporter(Texture, TEXT("BMP"));
		if (!Exporter)
		{
			Context.LogWarning(FString::Printf(TEXT("No image exporter found for texture: %s"), *Texture->GetName()));
			return false;
		}
		OutputFile = OutputPath + TEXT(".bmp");
	}

	int32 bSuccess = UExporter::ExportToFile(Texture, Exporter, *OutputFile, false, false, false);
	if (bSuccess > 0)
	{
		Context.LogSuccess(FString::Printf(TEXT("Exported texture to: %s"), *OutputFile));
	}
	else
	{
		Context.LogWarning(FString::Printf(TEXT("Failed to export texture: %s"), *Texture->GetName()));
	}
	return bSuccess > 0;
}

bool FAssetExporter::ExportSoundWave(USoundWave* Sound, const FString& OutputPath)
{
	if (!Sound)
	{
		LastError = TEXT("Null sound pointer");
		return false;
	}

	if (!EnsureDirectoryExists(OutputPath))
	{
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Exporting sound: %s -> %s"), *Sound->GetName(), *OutputPath));

	FString OutputFile = OutputPath + TEXT(".wav");
	UExporter* Exporter = UExporter::FindExporter(Sound, TEXT("WAV"));
	if (!Exporter)
	{
		Context.LogWarning(FString::Printf(TEXT("No WAV exporter found for sound: %s"), *Sound->GetName()));
		return false;
	}

	int32 bSuccess = UExporter::ExportToFile(Sound, Exporter, *OutputFile, false, false, false);
	if (bSuccess > 0)
	{
		Context.LogSuccess(FString::Printf(TEXT("Exported sound to: %s"), *OutputFile));
	}
	else
	{
		Context.LogWarning(FString::Printf(TEXT("Failed to export sound: %s"), *Sound->GetName()));
	}
	return bSuccess > 0;
}

bool FAssetExporter::ExportAnimation(UAnimSequence* Anim, USkeletalMesh* SkeletalMesh, const FString& OutputPath)
{
	if (!Anim)
	{
		LastError = TEXT("Null animation pointer");
		return false;
	}

	if (!EnsureDirectoryExists(OutputPath))
	{
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Exporting animation: %s -> %s"), *Anim->GetName(), *OutputPath));

	FString OutputFile = OutputPath + TEXT(".fbx");
	UExporter* Exporter = UExporter::FindExporter(Anim, TEXT("FBX"));
	if (!Exporter)
	{
		Context.LogWarning(FString::Printf(TEXT("No FBX exporter found for animation: %s"), *Anim->GetName()));
		return false;
	}

	int32 bSuccess = UExporter::ExportToFile(Anim, Exporter, *OutputFile, false, false, false);
	if (bSuccess > 0)
	{
		Context.LogSuccess(FString::Printf(TEXT("Exported animation to: %s"), *OutputFile));
	}
	else
	{
		Context.LogWarning(FString::Printf(TEXT("Failed to export animation: %s"), *Anim->GetName()));
	}
	return bSuccess > 0;
}

bool FAssetExporter::EnsureDirectoryExists(const FString& FilePath)
{
	FString Dir = FPaths::GetPath(FilePath);
	if (!Dir.IsEmpty() && !FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir))
	{
		LastError = FString::Printf(TEXT("Failed to create directory: %s"), *Dir);
		Context.LogError(LastError);
		return false;
	}
	return true;
}
