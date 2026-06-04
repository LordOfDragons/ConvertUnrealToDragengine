// Copyright Epic Games, Inc. All Rights Reserved.

#include "ElementClassGenerator.h"
#include "ConversionUtils.h"
#include "DEXmlWriter.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/CapsuleComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Engine/Blueprint.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"

FElementClassGenerator::FElementClassGenerator(FConversionContext& InContext, void* Engine)
	: Context(InContext), pEngine(Engine)
{
}

FElementClassGenerator::~FElementClassGenerator()
{
}

bool FElementClassGenerator::GenerateFromActor(AActor* Actor, const FString& OutputPath)
{
	if (!Actor)
	{
		Context.LogError(TEXT("Null actor pointer"));
		return false;
	}
	CurrentOutputPath = OutputPath;
	FString ElementClassName = FConversionUtils::SanitizeName(Actor->GetName());
	FString BaseClass = DetermineBaseClass(Actor);
	FDEXmlWriter Xml;
	Xml.BeginDocument();
	Xml.AddComment(FString::Printf(TEXT("Generated from Unreal Actor: %s"), *Actor->GetName()));
	Xml.AddComment(TEXT("Converted by ConvertUnrealToDragengine Plugin"));
	Xml.BeginElement(TEXT("elementClass"), {{TEXT("name"), ElementClassName}, {TEXT("class"), BaseClass}});
	TArray<UActorComponent*> Components;
	Actor->GetComponents(Components);
	for (UActorComponent* Component : Components)
	{
		if (!Component || Component == Actor->GetRootComponent()) continue;
		if (UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Component)) WriteComponentBehavior(Xml, SMC);
		else if (USkeletalMeshComponent* SkMC = Cast<USkeletalMeshComponent>(Component)) WriteComponentBehavior(Xml, SkMC);
		else if (UPointLightComponent* PLC = Cast<UPointLightComponent>(Component)) WriteComponentBehavior(Xml, PLC);
		else if (USpotLightComponent* SLC = Cast<USpotLightComponent>(Component)) WriteComponentBehavior(Xml, SLC);
		else if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(Component)) WriteComponentBehavior(Xml, DLC);
		else if (URectLightComponent* RLC = Cast<URectLightComponent>(Component)) WriteComponentBehavior(Xml, RLC);
		else if (UAudioComponent* AC = Cast<UAudioComponent>(Component)) WriteComponentBehavior(Xml, AC);
		else if (UCameraComponent* CC = Cast<UCameraComponent>(Component)) WriteComponentBehavior(Xml, CC);
		else if (UBoxComponent* BC = Cast<UBoxComponent>(Component)) WriteComponentBehavior(Xml, BC);
		else if (USphereComponent* SC = Cast<USphereComponent>(Component)) WriteComponentBehavior(Xml, SC);
		else if (UCapsuleComponent* CapC = Cast<UCapsuleComponent>(Component)) WriteComponentBehavior(Xml, CapC);
		else if (UParticleSystemComponent* PSC = Cast<UParticleSystemComponent>(Component)) WriteComponentBehavior(Xml, PSC);
		else if (UBillboardComponent* BBC = Cast<UBillboardComponent>(Component)) WriteComponentBehavior(Xml, BBC);
		else WriteUnsupportedComponentStub(Xml, Component);
	}
	WriteCollisionBehaviors(Xml, Actor);
	WriteActorProperties(Xml, Actor);
	Xml.EndElement();
	Xml.EndDocument();
	if (!Xml.SaveToFile(OutputPath))
	{
		Context.LogError(FString::Printf(TEXT("Failed to save .deeclass file: %s"), *OutputPath));
		return false;
	}
	Context.LogSuccess(FString::Printf(TEXT("Generated element class: %s"), *OutputPath), Actor->GetName());
	return true;
}

bool FElementClassGenerator::GenerateFromBlueprint(UBlueprint* Blueprint, const FString& OutputPath)
{
	if (!Blueprint)
	{
		Context.LogError(TEXT("Null blueprint pointer"));
		return false;
	}
	UClass* GeneratedClass = Blueprint->GeneratedClass;
	if (!GeneratedClass)
	{
		Context.LogError(FString::Printf(TEXT("Blueprint has no generated class: %s"), *Blueprint->GetName()));
		return false;
	}
	return GenerateFromActorClass(GeneratedClass, OutputPath);
}

bool FElementClassGenerator::GenerateFromActorClass(UClass* ActorClass, const FString& OutputPath)
{
	if (!ActorClass)
	{
		Context.LogError(TEXT("Null actor class pointer"));
		return false;
	}
	CurrentOutputPath = OutputPath;
	FString ElementClassName = FConversionUtils::SanitizeName(ActorClass->GetName());
	FString BaseClass = DetermineBaseClass(ActorClass);
	FDEXmlWriter Xml;
	Xml.BeginDocument();
	Xml.AddComment(FString::Printf(TEXT("Generated from Unreal Class: %s"), *ActorClass->GetName()));
	Xml.AddComment(TEXT("Converted by ConvertUnrealToDragengine Plugin"));
	Xml.BeginElement(TEXT("elementClass"), {{TEXT("name"), ElementClassName}, {TEXT("class"), BaseClass}});
	if (UBlueprintGeneratedClass* BPGC = Cast<UBlueprintGeneratedClass>(ActorClass))
	{
		if (BPGC->SimpleConstructionScript)
		{
			const TArray<USCS_Node*>& Nodes = BPGC->SimpleConstructionScript->GetAllNodes();
			for (const USCS_Node* Node : Nodes)
			{
				if (!Node || !Node->ComponentTemplate) continue;
				UActorComponent* Template = Node->ComponentTemplate;
				if (UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Template)) WriteComponentBehavior(Xml, SMC);
				else if (USkeletalMeshComponent* SkMC = Cast<USkeletalMeshComponent>(Template)) WriteComponentBehavior(Xml, SkMC);
				else if (UPointLightComponent* PLC = Cast<UPointLightComponent>(Template)) WriteComponentBehavior(Xml, PLC);
				else if (USpotLightComponent* SLC = Cast<USpotLightComponent>(Template)) WriteComponentBehavior(Xml, SLC);
				else if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(Template)) WriteComponentBehavior(Xml, DLC);
				else if (URectLightComponent* RLC = Cast<URectLightComponent>(Template)) WriteComponentBehavior(Xml, RLC);
				else if (UAudioComponent* AC = Cast<UAudioComponent>(Template)) WriteComponentBehavior(Xml, AC);
				else if (UCameraComponent* CC = Cast<UCameraComponent>(Template)) WriteComponentBehavior(Xml, CC);
				else if (UBoxComponent* BC = Cast<UBoxComponent>(Template)) WriteComponentBehavior(Xml, BC);
				else if (USphereComponent* SC = Cast<USphereComponent>(Template)) WriteComponentBehavior(Xml, SC);
				else if (UCapsuleComponent* CapC = Cast<UCapsuleComponent>(Template)) WriteComponentBehavior(Xml, CapC);
				else if (UParticleSystemComponent* PSC = Cast<UParticleSystemComponent>(Template)) WriteComponentBehavior(Xml, PSC);
				else WriteUnsupportedComponentStub(Xml, Template);
			}
		}
	}
	Xml.EndElement();
	Xml.EndDocument();
	if (!Xml.SaveToFile(OutputPath))
	{
		Context.LogError(FString::Printf(TEXT("Failed to save .deeclass file: %s"), *OutputPath));
		return false;
	}
	Context.LogSuccess(FString::Printf(TEXT("Generated element class: %s"), *OutputPath), ActorClass->GetName());
	return true;
}

FString FElementClassGenerator::DetermineBaseClass(AActor* Actor) const
{
	if (!Actor) return TEXT("SimpleElement");
	return DetermineBaseClass(Actor->GetClass());
}

FString FElementClassGenerator::DetermineBaseClass(UClass* ActorClass) const
{
	if (!ActorClass) return TEXT("SimpleElement");
	if (ActorClass->IsChildOf(ACharacter::StaticClass())) return TEXT("Actor");
	if (ActorClass->GetName().Contains(TEXT("Light"))) return TEXT("BaseLight");
	if (ActorClass->GetName().Contains(TEXT("Camera"))) return TEXT("Camera");
	if (ActorClass->GetName().Contains(TEXT("Trigger"))) return TEXT("Trigger");
	if (ActorClass->GetName().Contains(TEXT("Character")) || ActorClass->GetName().Contains(TEXT("Pawn"))) return TEXT("Actor");
	return TEXT("SimpleElement");
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UStaticMeshComponent* Component)
{
	if (!Component || !Component->GetStaticMesh()) return;
	UStaticMesh* Mesh = Component->GetStaticMesh();
	FString MeshPath = GetDEAssetPath(Mesh, TEXT("model"));
	Xml.AddComment(TEXT("Static Mesh Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorComponent")}});
	Xml.AddElementString(TEXT(".model"), MeshPath);
	if (Component->GetNumMaterials() > 0)
	{
		UMaterialInterface* Mat = Component->GetMaterial(0);
		if (Mat)
		{
			FString SkinPath = GetDEAssetPath(Mat, TEXT("skin"));
			if (!SkinPath.IsEmpty()) Xml.AddElementString(TEXT(".skin"), SkinPath);
		}
	}
	Xml.AddElementBool(TEXT(".static"), !Component->IsPhysicsStateCreated());
	FVector RelPos = Component->GetRelativeLocation();
	if (!RelPos.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(RelPos));
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, USkeletalMeshComponent* Component)
{
	if (!Component || !Component->GetSkeletalMeshAsset()) return;
	USkeletalMesh* Mesh = Component->GetSkeletalMeshAsset();
	FString MeshPath = GetDEAssetPath(Mesh, TEXT("model"));
	FString RigPath = GetDEAssetPath(Mesh, TEXT("rig"));
	Xml.AddComment(TEXT("Skeletal Mesh Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorComponent")}});
	Xml.AddElementString(TEXT(".model"), MeshPath);
	if (!RigPath.IsEmpty()) Xml.AddElementString(TEXT(".rig"), RigPath);
	if (Component->GetNumMaterials() > 0)
	{
		UMaterialInterface* Mat = Component->GetMaterial(0);
		if (Mat)
		{
			FString SkinPath = GetDEAssetPath(Mat, TEXT("skin"));
			if (!SkinPath.IsEmpty()) Xml.AddElementString(TEXT(".skin"), SkinPath);
		}
	}
	Xml.EndElement();
	if (Component->GetAnimInstance())
	{
		Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorAnimated")}});
		Xml.EndElement();
	}
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UPointLightComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Point Light Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorLight")}});
	Xml.AddElementFloat(TEXT(".intensity"), FConversionUtils::LightIntensityUEToDE(Component->Intensity));
	Xml.AddElementFloat(TEXT(".range"), FConversionUtils::LightRangeUEToDE(Component->AttenuationRadius));
	Xml.AddElementFloat(TEXT(".halfIntensityDistance"), FConversionUtils::LightRangeUEToDE(Component->AttenuationRadius) * 0.25f);
	WriteColorProperty(Xml, TEXT(".color"), Component->LightColor);
	FVector RelPos = Component->GetRelativeLocation();
	if (!RelPos.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(RelPos));
	Xml.AddElementBool(TEXT(".activated"), Component->IsVisible());
	Xml.AddElementBool(TEXT(".castShadows"), Component->CastShadows);
	Xml.AddElementBool(TEXT(".staticLight"), Component->Mobility == EComponentMobility::Static);
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, USpotLightComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Spot Light Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorLight")}});
	Xml.AddElementFloat(TEXT(".intensity"), FConversionUtils::LightIntensityUEToDE(Component->Intensity));
	Xml.AddElementFloat(TEXT(".range"), FConversionUtils::LightRangeUEToDE(Component->AttenuationRadius));
	Xml.AddElementFloat(TEXT(".halfIntensityDistance"), FConversionUtils::LightRangeUEToDE(Component->AttenuationRadius) * 0.25f);
	Xml.AddElementFloat(TEXT(".spotAngle"), FConversionUtils::LightSpotAngleUEToDE(Component->OuterConeAngle));
	Xml.AddElementFloat(TEXT(".spotSmoothness"), 0.1f);
	Xml.AddElementFloat(TEXT(".spotExponent"), 2.0f);
	WriteColorProperty(Xml, TEXT(".color"), Component->LightColor);
	FVector RelPos = Component->GetRelativeLocation();
	if (!RelPos.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(RelPos));
	FRotator RelRot = Component->GetRelativeRotation();
	WriteVectorProperty(Xml, TEXT(".direction"), FConversionUtils::PositionUEToDE(RelRot.Vector()));
	Xml.AddElementBool(TEXT(".activated"), Component->IsVisible());
	Xml.AddElementBool(TEXT(".castShadows"), Component->CastShadows);
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UDirectionalLightComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Directional Light Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorLight")}});
	Xml.AddElementFloat(TEXT(".intensity"), FConversionUtils::LightIntensityUEToDE(Component->Intensity));
	Xml.AddElementFloat(TEXT(".range"), 1000.0f);
	WriteColorProperty(Xml, TEXT(".color"), Component->LightColor);
	FRotator RelRot = Component->GetRelativeRotation();
	WriteVectorProperty(Xml, TEXT(".direction"), FConversionUtils::PositionUEToDE(RelRot.Vector()));
	Xml.AddElementBool(TEXT(".activated"), Component->IsVisible());
	Xml.AddElementBool(TEXT(".castShadows"), Component->CastShadows);
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, URectLightComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Rect Light Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorLight")}});
	Xml.AddElementFloat(TEXT(".intensity"), FConversionUtils::LightIntensityUEToDE(Component->Intensity));
	Xml.AddElementFloat(TEXT(".range"), FConversionUtils::LightRangeUEToDE(Component->AttenuationRadius));
	Xml.AddElementFloat(TEXT(".halfIntensityDistance"), FConversionUtils::LightRangeUEToDE(Component->AttenuationRadius) * 0.25f);
	WriteColorProperty(Xml, TEXT(".color"), Component->LightColor);
	FVector RelPos = Component->GetRelativeLocation();
	if (!RelPos.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(RelPos));
	Xml.AddElementFloat(TEXT(".size.width"), Component->SourceWidth * 0.01f);
	Xml.AddElementFloat(TEXT(".size.height"), Component->SourceHeight * 0.01f);
	Xml.AddElementBool(TEXT(".activated"), Component->IsVisible());
	Xml.AddElementBool(TEXT(".castShadows"), Component->CastShadows);
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UAudioComponent* Component)
{
	if (!Component || !Component->Sound) return;
	Xml.AddComment(TEXT("Audio Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorSpeaker")}});
	Xml.AddElementString(TEXT(".sound"), GetDEAssetPath(Component->Sound, TEXT("sound")));
	Xml.AddElementFloat(TEXT(".volume"), Component->VolumeMultiplier);
	Xml.AddElementFloat(TEXT(".range"), Component->AttenuationOverrides.FalloffDistance * 0.01f);
	Xml.AddElementBool(TEXT(".playing"), Component->bAutoActivate);
	FVector RelPos = Component->GetRelativeLocation();
	if (!RelPos.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(RelPos));
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UCameraComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Camera Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCamera")}});
	Xml.AddElementFloat(TEXT(".fov"), Component->FieldOfView);
	Xml.AddElementFloat(TEXT(".aspectRatio"), Component->AspectRatio);
	WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(Component->GetRelativeLocation()));
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UBoxComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Box Collision Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
	FVector DEExt = FConversionUtils::PositionUEToDE(Component->GetUnscaledBoxExtent());
	Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("box:position,0,0,0:extends,%s,%s,%s"),
		*FConversionUtils::FormatFloat(DEExt.X), *FConversionUtils::FormatFloat(DEExt.Y), *FConversionUtils::FormatFloat(DEExt.Z)));
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, USphereComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Sphere Collision Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
	float R = Component->GetUnscaledSphereRadius() * 0.01f;
	Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("sphere:position,0,0,0:radius,%s"), *FConversionUtils::FormatFloat(R)));
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UCapsuleComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Capsule Collision Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
	float R = Component->GetUnscaledCapsuleRadius() * 0.01f;
	float HH = Component->GetUnscaledCapsuleHalfHeight() * 0.01f;
	Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("capsule:position,0,0,0:radius,%s:height,%s"),
		*FConversionUtils::FormatFloat(R), *FConversionUtils::FormatFloat(HH)));
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UParticleSystemComponent* Component)
{
	if (!Component || !Component->Template) return;
	Xml.AddComment(TEXT("Particle System Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorParticleEmitter")}});
	Xml.AddElementString(TEXT(".path"), GetDEAssetPath(Component->Template, TEXT("emitter")));
	FVector RelPos = Component->GetRelativeLocation();
	if (!RelPos.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".position"), FConversionUtils::PositionUEToDE(RelPos));
	FRotator RelRot = Component->GetRelativeRotation();
	if (!RelRot.IsNearlyZero()) WriteVectorProperty(Xml, TEXT(".orientation"), FVector(RelRot.Pitch, RelRot.Yaw, RelRot.Roll));
	Xml.AddElementBool(TEXT(".casting"), Component->bAutoActivate);
	Xml.EndElement();
}

void FElementClassGenerator::WriteComponentBehavior(FDEXmlWriter& Xml, UBillboardComponent* Component)
{
	if (!Component) return;
	Xml.AddComment(TEXT("Billboard Component"));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorBillboard")}});
	if (Component->Sprite) Xml.AddElementString(TEXT(".image"), GetDEAssetPath(Component->Sprite, TEXT("image")));
	Xml.EndElement();
}

void FElementClassGenerator::WriteUnsupportedComponentStub(FDEXmlWriter& Xml, UActorComponent* Component)
{
	if (!Component) return;
	FString CName = Component->GetClass()->GetName();
	Xml.AddComment(FString::Printf(TEXT("Component: %s (%s)"), *Component->GetName(), *CName));
	Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), FString::Printf(TEXT("ECB%s"), *FConversionUtils::SanitizeName(CName))}});
	Xml.AddComment(TEXT("TODO: Map this behavior to the appropriate Drag[en]gine element behavior"));
	Xml.EndElement();
}

void FElementClassGenerator::WriteCollisionBehaviors(FDEXmlWriter& Xml, AActor* Actor)
{
	if (!Actor) return;
	UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
	if (!Root || Root->GetCollisionEnabled() == ECollisionEnabled::NoCollision) return;
	if (UBoxComponent* BC = Cast<UBoxComponent>(Root))
	{
		FVector E = FConversionUtils::PositionUEToDE(BC->GetUnscaledBoxExtent());
		Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
		Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("box:position,0,0,0:extends,%s,%s,%s"),
			*FConversionUtils::FormatFloat(E.X), *FConversionUtils::FormatFloat(E.Y), *FConversionUtils::FormatFloat(E.Z)));
		Xml.EndElement();
	}
	else if (USphereComponent* SC = Cast<USphereComponent>(Root))
	{
		float R = SC->GetUnscaledSphereRadius() * 0.01f;
		Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
		Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("sphere:position,0,0,0:radius,%s"), *FConversionUtils::FormatFloat(R)));
		Xml.EndElement();
	}
	else if (UCapsuleComponent* CC = Cast<UCapsuleComponent>(Root))
	{
		float R = CC->GetUnscaledCapsuleRadius() * 0.01f;
		float HH = CC->GetUnscaledCapsuleHalfHeight() * 0.01f;
		Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
		Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("capsule:position,0,0,0:radius,%s:height,%s"),
			*FConversionUtils::FormatFloat(R), *FConversionUtils::FormatFloat(HH)));
		Xml.EndElement();
	}
	else if (UStaticMeshComponent* MC = Cast<UStaticMeshComponent>(Root))
	{
		if (MC->GetStaticMesh())
		{
			Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorCollider")}});
			Xml.AddElementString(TEXT(".shape"), FString::Printf(TEXT("mesh:%s"), *GetDEAssetPath(MC->GetStaticMesh(), TEXT("model"))));
			Xml.EndElement();
		}
	}
	if (Root->GetCollisionResponseToChannel(ECC_WorldDynamic) == ECR_Block ||
		Root->GetCollisionResponseToChannel(ECC_WorldStatic) == ECR_Block)
	{
		Xml.BeginElement(TEXT("behavior"), {{TEXT("type"), TEXT("ECBehaviorNavigationBlocker")}});
		Xml.EndElement();
	}
}

void FElementClassGenerator::WriteActorProperties(FDEXmlWriter& Xml, AActor* Actor)
{
	if (!Actor) return;
	for (const FName& Tag : Actor->Tags)
	{
		FString TN = FConversionUtils::SanitizeName(Tag.ToString());
		Xml.BeginElement(TEXT("string"), {{TEXT("name"), FString::Printf(TEXT("tag.%s"), *TN)}});
		Xml.AddText(Tag.ToString());
		Xml.EndElement();
	}
	FString Label = Actor->GetActorLabel();
	if (!Label.IsEmpty())
	{
		Xml.BeginElement(TEXT("string"), {{TEXT("name"), TEXT("label")}});
		Xml.AddText(Label);
		Xml.EndElement();
	}
}

FString FElementClassGenerator::GetDEAssetPath(UObject* Asset, const FString& AssetType)
{
	if (!Asset) return TEXT("");
	FString AP = Asset->GetPathName();
	FString MP;
	if (Context.FindAssetPathMapping(AP, MP))
	{
		// Convert the stored data-relative path to a path relative to the current .deeclass file
		return FConversionUtils::MakeRelativePath(MP, CurrentOutputPath);
	}

	// Use the asset path conversion that preserves directory structure
	// e.g., /Game/Characters/Hero/Mesh -> content/models/characters/hero/Mesh.demodel
	FString DP = FConversionUtils::AssetPathToDEPath(AP, AssetType);
	FString Ext = FConversionUtils::GetDEFileExtension(AssetType);
	DP += Ext;

	Context.AddAssetPathMapping(AP, DP);

	// Convert the stored data-relative path to a path relative to the current .deeclass file
	return FConversionUtils::MakeRelativePath(DP, CurrentOutputPath);
}

void FElementClassGenerator::WriteColorProperty(FDEXmlWriter& Xml, const FString& Name, const FLinearColor& Color)
{
	Xml.BeginElement(TEXT("color"), {{TEXT("name"), Name}});
	Xml.AddAttribute(TEXT("r"), FConversionUtils::FormatFloat(Color.R, 6));
	Xml.AddAttribute(TEXT("g"), FConversionUtils::FormatFloat(Color.G, 6));
	Xml.AddAttribute(TEXT("b"), FConversionUtils::FormatFloat(Color.B, 6));
	Xml.EndElement();
}

void FElementClassGenerator::WriteVectorProperty(FDEXmlWriter& Xml, const FString& Name, const FVector& Vec)
{
	Xml.BeginElement(TEXT("vector"), {{TEXT("name"), Name}});
	Xml.AddAttribute(TEXT("x"), FConversionUtils::FormatFloat(Vec.X, 6));
	Xml.AddAttribute(TEXT("y"), FConversionUtils::FormatFloat(Vec.Y, 6));
	Xml.AddAttribute(TEXT("z"), FConversionUtils::FormatFloat(Vec.Z, 6));
	Xml.EndElement();
}
