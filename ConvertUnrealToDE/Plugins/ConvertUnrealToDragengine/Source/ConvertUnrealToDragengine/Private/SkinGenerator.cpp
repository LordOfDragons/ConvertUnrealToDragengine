// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkinGenerator.h"
#include "ConversionUtils.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceConstant.h"
#include <DEBridge.h>

FSkinGenerator::FSkinGenerator(FConversionContext& InContext, DEBridge::Engine* InEngine)
	: Context(InContext)
	, Engine(InEngine)
{
}

FSkinGenerator::~FSkinGenerator()
{
}

bool FSkinGenerator::GenerateFromMaterial(UMaterialInterface* Material, const FString& OutputPath)
{
	if (!Material)
	{
		LastError = TEXT("Null material pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	Context.LogInfo(FString::Printf(TEXT("Creating skin from material: %s"), *Material->GetName()));

	// Convert native path to VFS path (relative to data directory)
	FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
	if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);

	// Create skin using builder
	FSkinBuilderFromMaterial builder(Material, this, Context);
	DEBridge::SkinHandle skin = DEBridge::Skin::Create(Engine, TCHAR_TO_UTF8(*VFSPath), &builder);
	if (!skin)
	{
		LastError = TEXT("Failed to create skin");
		Context.LogError(LastError);
		return false;
	}

	// Save skin
	if (!DEBridge::Skin::Save(skin, TCHAR_TO_UTF8(*OutputPath)))
	{
		LastError = TEXT("Failed to save skin");
		Context.LogError(LastError);
		DEBridge::Skin::Release(skin);
		return false;
	}

	// Release skin
	DEBridge::Skin::Release(skin);

	Context.LogSuccess(FString::Printf(TEXT("Generated skin: %s"), *OutputPath));
	return true;
}

bool FSkinGenerator::GenerateFromTexture(UTexture2D* Texture, const FString& OutputPath, const FString& TextureSlot)
{
	if (!Texture)
	{
		LastError = TEXT("Null texture pointer");
		Context.LogError(LastError);
		return false;
	}

	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	FString ImagePath = GetImagePath(Texture);

	// Convert native path to VFS path (relative to data directory)
	FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
	if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);

	Context.LogInfo(FString::Printf(TEXT("Creating skin from texture: %s"), *Texture->GetName()));

	// Create skin using builder
	FSkinBuilderFromTexture builder(Texture, TextureSlot, ImagePath, Context);
	DEBridge::SkinHandle skin = DEBridge::Skin::Create(Engine, TCHAR_TO_UTF8(*VFSPath), &builder);
	if (!skin)
	{
		LastError = TEXT("Failed to create skin");
		Context.LogError(LastError);
		return false;
	}

	// Save skin
	if (!DEBridge::Skin::Save(skin, TCHAR_TO_UTF8(*OutputPath)))
	{
		LastError = TEXT("Failed to save skin");
		Context.LogError(LastError);
		DEBridge::Skin::Release(skin);
		return false;
	}

	// Release skin
	DEBridge::Skin::Release(skin);

	Context.LogSuccess(FString::Printf(TEXT("Generated skin: %s"), *OutputPath));
	return true;
}

bool FSkinGenerator::GenerateFromColor(const FLinearColor& Color, const FString& OutputPath)
{
	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	// Convert native path to VFS path (relative to data directory)
	FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
	if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);

	Context.LogInfo(TEXT("Creating color skin"));

	// Create skin using builder
	FSkinBuilderFromColor builder(Color, Context);
	DEBridge::SkinHandle skin = DEBridge::Skin::Create(Engine, TCHAR_TO_UTF8(*VFSPath), &builder);
	if (!skin)
	{
		LastError = TEXT("Failed to create skin");
		Context.LogError(LastError);
		return false;
	}

	// Save skin
	if (!DEBridge::Skin::Save(skin, TCHAR_TO_UTF8(*OutputPath)))
	{
		LastError = TEXT("Failed to save skin");
		Context.LogError(LastError);
		DEBridge::Skin::Release(skin);
		return false;
	}

	// Release skin
	DEBridge::Skin::Release(skin);

	Context.LogSuccess(FString::Printf(TEXT("Generated color skin: %s"), *OutputPath));
	return true;
}

FString FSkinGenerator::GetImagePath(UTexture2D* Texture)
{
	if (!Texture)
	{
		return TEXT("");
	}

	FString AssetPath = Texture->GetPathName();

	FString MappedPath;
	if (Context.FindAssetPathMapping(AssetPath, MappedPath))
	{
		return MappedPath;
	}

	FString AssetName = FConversionUtils::SanitizeName(Texture->GetName());
	FString DEPath = FString::Printf(TEXT("content/images/%s.png"), *AssetName);

	Context.AddAssetPathMapping(AssetPath, DEPath);
	return DEPath;
}
