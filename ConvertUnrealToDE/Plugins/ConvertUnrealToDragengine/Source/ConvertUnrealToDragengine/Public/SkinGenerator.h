// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEBridge.h"

class UTexture2D;
class UMaterialInterface;

namespace DEBridge {
	class Engine;
	typedef void* SkinHandle;
}

// Forward declaration
class FSkinGenerator;

// Builder for skins from materials
class FSkinBuilderFromMaterial : public DEBridge::SkinBuilder
{
public:
	FSkinBuilderFromMaterial(UMaterialInterface* Mat, FSkinGenerator* Gen, FConversionContext& Ctx)
		: Material(Mat), Generator(Gen), Context(Ctx) {}
	
	void BuildSkin(void* skin) override;
	
private:
	UMaterialInterface* Material;
	FSkinGenerator* Generator;
	FConversionContext& Context;
};

// Builder for skins from textures
class FSkinBuilderFromTexture : public DEBridge::SkinBuilder
{
public:
	FSkinBuilderFromTexture(UTexture2D* Tex, const FString& Slot, const FString& Path, FConversionContext& Ctx)
		: Texture(Tex), TextureSlot(Slot), ImagePath(Path), Context(Ctx) {}
	
	void BuildSkin(void* skin) override;
	
private:
	UTexture2D* Texture;
	FString TextureSlot;
	FString ImagePath;
	FConversionContext& Context;
};

// Builder for skins from colors
class FSkinBuilderFromColor : public DEBridge::SkinBuilder
{
public:
	FSkinBuilderFromColor(const FLinearColor& Col, FConversionContext& Ctx)
		: Color(Col), Context(Ctx) {}
	
	void BuildSkin(void* skin) override;
	
private:
	FLinearColor Color;
	FConversionContext& Context;
};

/**
 * Generates Drag[en]gine Skin (.deskin) binary files
 * from Unreal materials and textures using DEBridge.
 */
class CONVERTUNREALTODRAGENGINE_API FSkinGenerator
{
public:
	FSkinGenerator(FConversionContext& Context, DEBridge::Engine* InEngine);
	~FSkinGenerator();

	// Generate a .deskin file from a material instance
	bool GenerateFromMaterial(UMaterialInterface* Material, const FString& OutputPath);

	// Generate a simple .deskin file from a single texture
	bool GenerateFromTexture(UTexture2D* Texture, const FString& OutputPath, const FString& TextureSlot = TEXT("material"));

	// Generate a .deskin file with solid color
	bool GenerateFromColor(const FLinearColor& Color, const FString& OutputPath);

	// Get the Drag[en]gine image path for a texture (public for builder access)
	FString GetImagePath(UTexture2D* Texture);

private:
	FConversionContext& Context;
	DEBridge::Engine* Engine;
	FString LastError;
};
