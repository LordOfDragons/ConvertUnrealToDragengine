// Builder implementations for SkinGenerator
// These call DEBridge helper functions to ensure all allocations use standard allocators

#include "SkinGenerator.h"
#include "ConversionUtils.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceConstant.h"
#include <DEBridge.h>

// Skin Builder from Material Implementation
void FSkinBuilderFromMaterial::BuildSkin(void* skinPtr)
{
	if (!Material)
	{
		Context.LogError(TEXT("Null material in builder"));
		return;
	}

	Context.LogInfo(FString::Printf(TEXT("Building skin from material: %s"), *Material->GetName()));

	// Begin texture
	void* texturePtr = DEBridge::Skin::BeginTexture(skinPtr, "material");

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
	DEBridge::SkinProperty colorProp;
	colorProp.name = "color";
	colorProp.type = DEBridge::SkinPropertyType::Color;
	colorProp.r = BaseColor.R;
	colorProp.g = BaseColor.G;
	colorProp.b = BaseColor.B;
	colorProp.a = BaseColor.A;
	DEBridge::Skin::AddProperty(texturePtr, colorProp);

	// Add reflectivity property
	float Reflectivity = Metallic * 0.8f + 0.05f;
	DEBridge::SkinProperty reflectProp;
	reflectProp.name = "reflectivity";
	reflectProp.type = DEBridge::SkinPropertyType::Value;
	reflectProp.value = Reflectivity;
	DEBridge::Skin::AddProperty(texturePtr, reflectProp);

	// Add roughness property
	DEBridge::SkinProperty roughProp;
	roughProp.name = "roughness";
	roughProp.type = DEBridge::SkinPropertyType::Value;
	roughProp.value = Roughness;
	DEBridge::Skin::AddProperty(texturePtr, roughProp);

	// Add transparency property
	float Transparency = FMath::Clamp(1.0f - Opacity, 0.0f, 1.0f);
	DEBridge::SkinProperty transProp;
	transProp.name = "transparency";
	transProp.type = DEBridge::SkinPropertyType::Value;
	transProp.value = Transparency;
	DEBridge::Skin::AddProperty(texturePtr, transProp);

	// Add emissivity if present
	if (EmissiveColor.GetLuminance() > 0.01f)
	{
		DEBridge::SkinProperty emissiveProp;
		emissiveProp.name = "emissivity";
		emissiveProp.type = DEBridge::SkinPropertyType::Color;
		emissiveProp.r = EmissiveColor.R;
		emissiveProp.g = EmissiveColor.G;
		emissiveProp.b = EmissiveColor.B;
		emissiveProp.a = 1.0f;
		DEBridge::Skin::AddProperty(texturePtr, emissiveProp);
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
					FString TexPath = Generator->GetImagePath(Tex2D);
					if (!TexPath.IsEmpty())
					{
						DEBridge::SkinProperty imgProp;
						imgProp.name = TCHAR_TO_UTF8(*Param.Value);
						imgProp.type = DEBridge::SkinPropertyType::Image;
						imgProp.imagePath = TCHAR_TO_UTF8(*TexPath);
						DEBridge::Skin::AddProperty(texturePtr, imgProp);
					}
				}
			}
		}
	}

	// Finalize texture
	DEBridge::Skin::FinalizeTexture(skinPtr, texturePtr);
}

// Skin Builder from Texture Implementation
void FSkinBuilderFromTexture::BuildSkin(void* skinPtr)
{
	if (!Texture)
	{
		Context.LogError(TEXT("Null texture in builder"));
		return;
	}

	Context.LogInfo(FString::Printf(TEXT("Building skin from texture: %s"), *Texture->GetName()));

	// Begin texture
	void* texturePtr = DEBridge::Skin::BeginTexture(skinPtr, TCHAR_TO_UTF8(*TextureSlot));

	if (TextureSlot == TEXT("material"))
	{
		// Add image property
		if (!ImagePath.IsEmpty())
		{
			DEBridge::SkinProperty imgProp;
			imgProp.name = "color";
			imgProp.type = DEBridge::SkinPropertyType::Image;
			imgProp.imagePath = TCHAR_TO_UTF8(*ImagePath);
			DEBridge::Skin::AddProperty(texturePtr, imgProp);
		}

		// Add reflectivity property
		DEBridge::SkinProperty reflectProp;
		reflectProp.name = "reflectivity";
		reflectProp.type = DEBridge::SkinPropertyType::Value;
		reflectProp.value = 0.23f;
		DEBridge::Skin::AddProperty(texturePtr, reflectProp);

		// Add roughness property
		DEBridge::SkinProperty roughProp;
		roughProp.name = "roughness";
		roughProp.type = DEBridge::SkinPropertyType::Value;
		roughProp.value = 0.5f;
		DEBridge::Skin::AddProperty(texturePtr, roughProp);
	}
	else
	{
		// Add image property with texture slot as property name
		if (!ImagePath.IsEmpty())
		{
			DEBridge::SkinProperty imgProp;
			imgProp.name = TCHAR_TO_UTF8(*TextureSlot);
			imgProp.type = DEBridge::SkinPropertyType::Image;
			imgProp.imagePath = TCHAR_TO_UTF8(*ImagePath);
			DEBridge::Skin::AddProperty(texturePtr, imgProp);
		}
	}

	// Finalize texture
	DEBridge::Skin::FinalizeTexture(skinPtr, texturePtr);
}

// Skin Builder from Color Implementation
void FSkinBuilderFromColor::BuildSkin(void* skinPtr)
{
	Context.LogInfo(TEXT("Building skin from color"));

	// Begin texture
	void* texturePtr = DEBridge::Skin::BeginTexture(skinPtr, "material");

	// Add color property
	DEBridge::SkinProperty colorProp;
	colorProp.name = "color";
	colorProp.type = DEBridge::SkinPropertyType::Color;
	colorProp.r = Color.R;
	colorProp.g = Color.G;
	colorProp.b = Color.B;
	colorProp.a = Color.A;
	DEBridge::Skin::AddProperty(texturePtr, colorProp);

	// Add reflectivity property
	DEBridge::SkinProperty reflectProp;
	reflectProp.name = "reflectivity";
	reflectProp.type = DEBridge::SkinPropertyType::Value;
	reflectProp.value = 0.23f;
	DEBridge::Skin::AddProperty(texturePtr, reflectProp);

	// Add roughness property
	DEBridge::SkinProperty roughProp;
	roughProp.name = "roughness";
	roughProp.type = DEBridge::SkinPropertyType::Value;
	roughProp.value = 0.5f;
	DEBridge::Skin::AddProperty(texturePtr, roughProp);

	// Finalize texture
	DEBridge::Skin::FinalizeTexture(skinPtr, texturePtr);
}
