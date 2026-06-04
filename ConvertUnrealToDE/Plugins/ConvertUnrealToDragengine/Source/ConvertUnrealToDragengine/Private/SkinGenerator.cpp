// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkinGenerator.h"
#include "ConversionUtils.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceConstant.h"

// CRITICAL: Undefine Unreal's custom 'new' to prevent memory allocator mismatch
// with Drag[en]gine. Objects allocated with Unreal's new and deleted with
// standard delete cause heap corruption. See ModelGenerator.cpp for details.
#pragma push_macro("new")
#pragma push_macro("delete")
#undef new
#undef delete

#include <dragengine/deEngine.h>
#include <dragengine/resources/skin/deSkin.h>
#include <dragengine/resources/skin/deSkinBuilder.h>
#include <dragengine/resources/skin/deSkinManager.h>
#include <dragengine/resources/skin/deSkinTexture.h>
#include <dragengine/resources/skin/property/deSkinProperty.h>
#include <dragengine/resources/skin/property/deSkinPropertyValue.h>
#include <dragengine/resources/skin/property/deSkinPropertyColor.h>
#include <dragengine/resources/skin/property/deSkinPropertyImage.h>
#include <dragengine/systems/deGraphicSystem.h>
#include <dragengine/systems/modules/skin/deBaseSkinModule.h>
#include <dragengine/resources/deFileResourceManager.h>
#include <dragengine/common/math/decMath.h>
#include <dragengine/common/string/decString.h>
#include <dragengine/common/string/decStringList.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/common/file/decPath.h>
#include <dragengine/filesystem/deVirtualFileSystem.h>

/**
 * Concrete skin builder that constructs skin from Unreal material.
 */
class FUnrealSkinBuilder : public deSkinBuilder
{
public:
	FSkinGenerator* Generator;
	UMaterialInterface* Material;

	FUnrealSkinBuilder(FSkinGenerator* InGenerator, UMaterialInterface* InMaterial)
		: Generator(InGenerator), Material(InMaterial)
	{
	}

	void BuildSkin(deSkin* Skin) override
	{
		Generator->BuildSkin(Skin, Material);
	}
};

FSkinGenerator::FSkinGenerator(FConversionContext& InContext, deEngine* InEngine)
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

	try
	{
		// Create skin using builder
		FUnrealSkinBuilder builder(this, Material);
		deSkinManager& skinMgr = *Engine->GetSkinManager();

		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		Context.LogInfo(FString::Printf(TEXT("Creating skin from material: %s"), *Material->GetName()));
		deSkin::Ref skin = skinMgr.CreateSkin(deVFSPath.GetString(), builder);

		// Save skin using graphics module
		deGraphicSystem* graphicSys = Engine->GetGraphicSystem();
		if (!graphicSys)
		{
			LastError = TEXT("Graphic system not available");
			Context.LogError(LastError);
			return false;
		}

			deBaseSkinModule* skinModule = (deBaseSkinModule*)graphicSys->GetActiveModule();
		if (!skinModule)
		{
			LastError = TEXT("No active skin module in graphic system");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = skinMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		skinModule->SaveSkin(*writer, *skin);

		Context.LogSuccess(FString::Printf(TEXT("Generated skin: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		LastError = FString::Printf(TEXT("Error generating skin %s: %s"),
			*Material->GetName(), UTF8_TO_TCHAR(e.GetDescription().GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating skin: %s"),
			*Material->GetName());
		Context.LogError(LastError);
		return false;
	}
}

void FSkinGenerator::BuildSkin(deSkin* Skin, UMaterialInterface* Material)
{
	Context.LogInfo(FString::Printf(TEXT("Building skin from material: %s"), *Material->GetName()));

	// Create a texture for the material
	deSkinTexture::Ref texture = deSkinTexture::Ref::New("material");

	// Extract material parameters from the Unreal material
	FLinearColor BaseColor(1.0f, 1.0f, 1.0f, 1.0f);
	float Metallic = 0.0f;
	float Roughness = 0.5f;
	float Opacity = 1.0f;
	FLinearColor EmissiveColor(0.0f, 0.0f, 0.0f, 0.0f);

	if (UMaterialInstance* MI = Cast<UMaterialInstance>(Material))
	{
		float ScalarValue;
		if (MI->GetScalarParameterValue(FName("Metallic"), ScalarValue))
		{
			Metallic = ScalarValue;
		}
		if (MI->GetScalarParameterValue(FName("Roughness"), ScalarValue))
		{
			Roughness = ScalarValue;
		}
		if (MI->GetScalarParameterValue(FName("Opacity"), ScalarValue))
		{
			Opacity = ScalarValue;
		}

		FLinearColor VectorValue;
		if (MI->GetVectorParameterValue(FName("BaseColor"), VectorValue) ||
			MI->GetVectorParameterValue(FName("Color"), VectorValue) ||
			MI->GetVectorParameterValue(FName("DiffuseColor"), VectorValue))
		{
			BaseColor = VectorValue;
		}
		if (MI->GetVectorParameterValue(FName("EmissiveColor"), VectorValue))
		{
			EmissiveColor = VectorValue;
		}
	}

	// Add color property
	deSkinPropertyColor::Ref colorProp = deSkinPropertyColor::Ref::New("color");
	colorProp->SetColor(decColor(BaseColor.R, BaseColor.G, BaseColor.B, BaseColor.A));
	texture->AddProperty(std::move(colorProp));

	// Add reflectivity property
	float Reflectivity = Metallic * 0.8f + 0.05f;
	deSkinPropertyValue::Ref reflectProp = deSkinPropertyValue::Ref::New("reflectivity");
	reflectProp->SetValue(Reflectivity);
	texture->AddProperty(std::move(reflectProp));

	// Add roughness property
	deSkinPropertyValue::Ref roughProp = deSkinPropertyValue::Ref::New("roughness");
	roughProp->SetValue(Roughness);
	texture->AddProperty(std::move(roughProp));

	// Add transparency property
	float Transparency = FMath::Clamp(1.0f - Opacity, 0.0f, 1.0f);
	deSkinPropertyValue::Ref transProp = deSkinPropertyValue::Ref::New("transparency");
	transProp->SetValue(Transparency);
	texture->AddProperty(std::move(transProp));

	// Add emissivity if present
	if (EmissiveColor.GetLuminance() > 0.01f)
	{
		deSkinPropertyColor::Ref emissiveProp = deSkinPropertyColor::Ref::New("emissivity");
		emissiveProp->SetColor(decColor(EmissiveColor.R, EmissiveColor.G, EmissiveColor.B));
		texture->AddProperty(std::move(emissiveProp));
	}

	// Try to find and reference texture parameters
	if (UMaterialInstance* MI = Cast<UMaterialInstance>(Material))
	{
		TArray<TPair<FName, FString>> TextureParams = {
			{FName("BaseColorTexture"),    TEXT("color")},
			{FName("NormalTexture"),        TEXT("normal")},
			{FName("RoughnessTexture"),      TEXT("roughness")},
			{FName("MetallicTexture"),       TEXT("reflectivity")},
			{FName("OpacityTexture"),        TEXT("transparency")},
			{FName("EmissiveTexture"),       TEXT("emissivity")},
		};

		for (const auto& Param : TextureParams)
		{
			UTexture* Tex = nullptr;
			if (MI->GetTextureParameterValue(Param.Key, Tex))
			{
				UTexture2D* Tex2D = Cast<UTexture2D>(Tex);
				if (Tex2D)
				{
					FString TexPath = GetImagePath(Tex2D);
					if (!TexPath.IsEmpty())
					{
						deSkinPropertyImage::Ref imgProp = deSkinPropertyImage::Ref::New(TCHAR_TO_UTF8(*Param.Value));
						imgProp->SetPath(TCHAR_TO_UTF8(*TexPath));
						texture->AddProperty(std::move(imgProp));
					}
				}
			}
		}
	}

	// Add texture to skin
	Skin->AddTexture(std::move(texture));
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

	try
	{
		FString ImagePath = GetImagePath(Texture);

		// Create inline builder for texture skin
		class FTextureSkinBuilder : public deSkinBuilder
		{
		public:
			FString TextureSlot;
			FString ImagePath;

			void BuildSkin(deSkin* Skin) override
			{
				deSkinTexture::Ref texture = deSkinTexture::Ref::New(TCHAR_TO_UTF8(*TextureSlot));

				if (TextureSlot == TEXT("material"))
				{
					if (!ImagePath.IsEmpty())
					{
						deSkinPropertyImage::Ref imgProp = deSkinPropertyImage::Ref::New("color");
						imgProp->SetPath(TCHAR_TO_UTF8(*ImagePath));
						texture->AddProperty(std::move(imgProp));
					}

					deSkinPropertyValue::Ref reflectProp = deSkinPropertyValue::Ref::New("reflectivity");
					reflectProp->SetValue(0.23f);
					texture->AddProperty(std::move(reflectProp));

					deSkinPropertyValue::Ref roughProp = deSkinPropertyValue::Ref::New("roughness");
					roughProp->SetValue(0.5f);
					texture->AddProperty(std::move(roughProp));
				}
				else
				{
					if (!ImagePath.IsEmpty())
					{
						deSkinPropertyImage::Ref imgProp = deSkinPropertyImage::Ref::New(TCHAR_TO_UTF8(*TextureSlot));
						imgProp->SetPath(TCHAR_TO_UTF8(*ImagePath));
						texture->AddProperty(std::move(imgProp));
					}
				}

				Skin->AddTexture(std::move(texture));
			}
		};

		FTextureSkinBuilder builder;
		builder.TextureSlot = TextureSlot;
		builder.ImagePath = ImagePath;

		deSkinManager& skinMgr = *Engine->GetSkinManager();

		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		Context.LogInfo(FString::Printf(TEXT("Creating skin from texture: %s"), *Texture->GetName()));
		deSkin::Ref skin = skinMgr.CreateSkin(deVFSPath.GetString(), builder);

		// Save skin using graphics module
		deGraphicSystem* graphicSys = Engine->GetGraphicSystem();
		if (!graphicSys)
		{
			LastError = TEXT("Graphic system not available");
			Context.LogError(LastError);
			return false;
		}

		deBaseSkinModule* skinModule = (deBaseSkinModule*)graphicSys->GetActiveModule();
		if (!skinModule)
		{
			LastError = TEXT("No active skin module in graphic system");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = skinMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		skinModule->SaveSkin(*writer, *skin);

		Context.LogSuccess(FString::Printf(TEXT("Generated skin: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		// Copy description immediately to avoid memory issues across DLL boundaries
		decString desc = e.GetDescription();
		LastError = FString::Printf(TEXT("Error generating skin %s: %s"),
			*Texture->GetName(), UTF8_TO_TCHAR(desc.GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = FString::Printf(TEXT("Unknown exception while generating skin: %s"),
			*Texture->GetName());
		Context.LogError(LastError);
		return false;
	}
}

bool FSkinGenerator::GenerateFromColor(const FLinearColor& Color, const FString& OutputPath)
{
	if (!Engine)
	{
		LastError = TEXT("Drag[en]gine engine not initialized");
		Context.LogError(LastError);
		return false;
	}

	try
	{
		// Create inline builder for color skin
		class FColorSkinBuilder : public deSkinBuilder
		{
		public:
			FLinearColor Color;

			void BuildSkin(deSkin* Skin) override
			{
				deSkinTexture::Ref texture = deSkinTexture::Ref::New("material");

				deSkinPropertyColor::Ref colorProp = deSkinPropertyColor::Ref::New("color");
				colorProp->SetColor(decColor(Color.R, Color.G, Color.B, Color.A));
				texture->AddProperty(std::move(colorProp));

				deSkinPropertyValue::Ref reflectProp = deSkinPropertyValue::Ref::New("reflectivity");
				reflectProp->SetValue(0.23f);
				texture->AddProperty(std::move(reflectProp));

				deSkinPropertyValue::Ref roughProp = deSkinPropertyValue::Ref::New("roughness");
				roughProp->SetValue(0.5f);
				texture->AddProperty(std::move(roughProp));

				Skin->AddTexture(std::move(texture));
			}
		};

		FColorSkinBuilder builder;
		builder.Color = Color;

		deSkinManager& skinMgr = *Engine->GetSkinManager();

		// Convert native path to VFS path (relative to data directory)
		FString VFSPath = TEXT("/") + OutputPath.Replace(*Context.GetDataDirectory(), TEXT("")).Replace(TEXT("\\"), TEXT("/"));
		if (VFSPath.StartsWith(TEXT("//"))) VFSPath = VFSPath.RightChop(1);
		decString deVFSPath(TCHAR_TO_UTF8(*VFSPath));

		Context.LogInfo(TEXT("Creating color skin"));
		deSkin::Ref skin = skinMgr.CreateSkin(deVFSPath.GetString(), builder);

		// Save skin using graphics module
		deGraphicSystem* graphicSys = Engine->GetGraphicSystem();
		if (!graphicSys)
		{
			LastError = TEXT("Graphic system not available");
			Context.LogError(LastError);
			return false;
		}

		deBaseSkinModule* skinModule = (deBaseSkinModule*)graphicSys->GetActiveModule();
		if (!skinModule)
		{
			LastError = TEXT("No active skin module in graphic system");
			Context.LogError(LastError);
			return false;
		}

		decBaseFileWriter::Ref writer = skinMgr.OpenFileForWriting(*Engine->GetVirtualFileSystem(), deVFSPath.GetString());
		skinModule->SaveSkin(*writer, *skin);

		Context.LogSuccess(FString::Printf(TEXT("Generated color skin: %s"), *OutputPath));
		return true;
	}
	catch (const deException& e)
	{
		// Copy description immediately to avoid memory issues across DLL boundaries
		decString desc = e.GetDescription();
		LastError = FString::Printf(TEXT("Error generating color skin: %s"), UTF8_TO_TCHAR(desc.GetString()));
		Context.LogError(LastError);
		return false;
	}
	catch (...)
	{
		LastError = TEXT("Unknown exception while generating color skin");
		Context.LogError(LastError);
		return false;
	}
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

#pragma pop_macro("delete")
#pragma pop_macro("new")
