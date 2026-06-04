// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"

class UStaticMesh;
class USkeletalMesh;
class UTexture2D;
class USoundWave;
class UAnimSequence;

/**
 * Handles exporting Unreal assets to intermediate formats
 * that can be converted to Drag[en]gine formats.
 */
class CONVERTUNREALTODRAGENGINE_API FAssetExporter
{
public:
	FAssetExporter(FConversionContext& Context);
	~FAssetExporter();

	// Export a static mesh to FBX
	bool ExportStaticMesh(UStaticMesh* Mesh, const FString& OutputPath);

	// Export a skeletal mesh to FBX
	bool ExportSkeletalMesh(USkeletalMesh* Mesh, const FString& OutputPath);

	// Export a texture to PNG
	bool ExportTexture(UTexture2D* Texture, const FString& OutputPath);

	// Export a sound wave to WAV
	bool ExportSoundWave(USoundWave* Sound, const FString& OutputPath);

	// Export an animation sequence to FBX
	bool ExportAnimation(UAnimSequence* Anim, USkeletalMesh* SkeletalMesh, const FString& OutputPath);

	// Get the last error message
	const FString& GetLastError() const { return LastError; }

private:
	FConversionContext& Context;
	FString LastError;

	// Helper to ensure output directory exists
	bool EnsureDirectoryExists(const FString& FilePath);
};
