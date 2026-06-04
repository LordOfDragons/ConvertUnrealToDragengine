// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"

class UTexture2D;
class UMaterialInterface;
class deEngine;
class deSkin;

/**
 * Generates Drag[en]gine Skin (.deskin) binary files
 * from Unreal materials and textures using deSkinBuilder.
 */
class CONVERTUNREALTODRAGENGINE_API FSkinGenerator
{
public:
	FSkinGenerator(FConversionContext& Context, deEngine* InEngine);
	~FSkinGenerator();

	// Generate a .deskin file from a material instance
	bool GenerateFromMaterial(UMaterialInterface* Material, const FString& OutputPath);

	// Generate a simple .deskin file from a single texture
	bool GenerateFromTexture(UTexture2D* Texture, const FString& OutputPath, const FString& TextureSlot = TEXT("material"));

	// Generate a .deskin file with solid color
	bool GenerateFromColor(const FLinearColor& Color, const FString& OutputPath);

	// Build skin from material (called by builder)
	void BuildSkin(deSkin* Skin, UMaterialInterface* Material);

private:
	FConversionContext& Context;
	deEngine* Engine;
	FString LastError;

	// Get the Drag[en]gine image path for a texture
	FString GetImagePath(UTexture2D* Texture);
};
