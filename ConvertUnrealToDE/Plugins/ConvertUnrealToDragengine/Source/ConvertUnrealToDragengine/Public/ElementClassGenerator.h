// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEXmlWriter.h"

class AActor;
class UBlueprint;
class UActorComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class UDirectionalLightComponent;
class URectLightComponent;
class UAudioComponent;
class UCameraComponent;
class UBoxComponent;
class USphereComponent;
class UCapsuleComponent;
class UParticleSystemComponent;
class UBillboardComponent;

/**
 * Generates Drag[en]gine Element Class (.deeclass) XML files
 * from Unreal Actors and Blueprints.
 */
class CONVERTUNREALTODRAGENGINE_API FElementClassGenerator
{
public:
	FElementClassGenerator(FConversionContext& Context, void* Engine = nullptr);
	~FElementClassGenerator();

	// Set the Drag[en]gine engine pointer (obtained from delEngineInstance::GetEngine)
	void SetEngine(void* Engine) { pEngine = Engine; }

	bool GenerateFromActor(AActor* Actor, const FString& OutputPath);
	bool GenerateFromBlueprint(UBlueprint* Blueprint, const FString& OutputPath);
	bool GenerateFromActorClass(UClass* ActorClass, const FString& OutputPath);

private:
	FConversionContext& Context;
	void* pEngine; // Drag[en]gine engine pointer (deEngine*)
	FString CurrentOutputPath; // Path of the .deeclass file currently being written

	FString DetermineBaseClass(AActor* Actor) const;
	FString DetermineBaseClass(UClass* ActorClass) const;

	// Get the DE asset path for a referenced asset, relative to the current .deeclass file
	FString GetDEAssetPath(UObject* Asset, const FString& AssetType);

	void WriteComponentBehavior(FDEXmlWriter& Xml, UStaticMeshComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, USkeletalMeshComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UPointLightComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, USpotLightComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UDirectionalLightComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, URectLightComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UAudioComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UCameraComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UBoxComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, USphereComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UCapsuleComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UParticleSystemComponent* Component);
	void WriteComponentBehavior(FDEXmlWriter& Xml, UBillboardComponent* Component);

	void WriteUnsupportedComponentStub(FDEXmlWriter& Xml, UActorComponent* Component);
	void WriteCollisionBehaviors(FDEXmlWriter& Xml, AActor* Actor);
	void WriteActorProperties(FDEXmlWriter& Xml, AActor* Actor);

	void WriteColorProperty(FDEXmlWriter& Xml, const FString& Name, const FLinearColor& Color);
	void WriteVectorProperty(FDEXmlWriter& Xml, const FString& Name, const FVector& Vec);
};
