// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldConverter.h"
#include "ConversionUtils.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraActor.h"
#include "Components/SceneComponent.h"

FWorldConverter::FWorldConverter(FConversionContext& Context)
	: Context(Context)
{
}

FWorldConverter::~FWorldConverter()
{
}

bool FWorldConverter::GenerateFromWorld(UWorld* World, const FString& OutputPath)
{
	if (!World)
	{
		Context.LogError(TEXT("Null world pointer"));
		return false;
	}

	FDEXmlWriter Xml;
	Xml.BeginDocument();
	Xml.AddComment(FString::Printf(TEXT("Generated from Unreal World: %s"), *World->GetName()));
	Xml.AddComment(TEXT("Converted by ConvertUnrealToDragengine Plugin"));

	// Write world properties
	Xml.BeginElement(TEXT("world"));

	// Process each level
	for (ULevel* Level : World->GetLevels())
	{
		if (Level)
		{
			ProcessLevel(Xml, Level);
		}
	}

	Xml.EndElement(); // world
	Xml.EndDocument();

	if (!Xml.SaveToFile(OutputPath))
	{
		Context.LogError(FString::Printf(TEXT("Failed to save .deworld file: %s"), *OutputPath));
		return false;
	}

	Context.LogSuccess(FString::Printf(TEXT("Generated world: %s"), *OutputPath));
	return true;
}

void FWorldConverter::ProcessLevel(FDEXmlWriter& Xml, ULevel* Level)
{
	Xml.BeginElement(TEXT("layer"), {{TEXT("name"), Level->GetName()}});

	for (AActor* Actor : Level->Actors)
	{
		if (Actor)
		{
			ProcessActor(Xml, Actor);
		}
	}

	Xml.EndElement(); // layer
}

void FWorldConverter::ProcessActor(FDEXmlWriter& Xml, AActor* Actor)
{
	// Skip actors that shouldn't be placed in the world
	if (Actor->IsA<ACameraActor>() || Actor->GetName().Contains(TEXT("SkySphere")))
	{
		Xml.AddComment(FString::Printf(TEXT("Skipped: %s"), *Actor->GetName()));
		return;
	}

	FString ElementClass = GetElementClassForActor(Actor);
	if (ElementClass.IsEmpty())
	{
		ElementClass = FString::Printf(TEXT("EC_%s"), *FConversionUtils::SanitizeName(Actor->GetClass()->GetName()));
	}

	// Get actor transform and convert coordinates
	FVector UEPose = Actor->GetActorLocation();
	FVector DEPos = FConversionUtils::PositionUEToDE(UEPose);

	// Convert rotation from Unreal to Drag[en]gine using quaternion conversion
	FQuat UEQuat = Actor->GetActorQuat();
	FQuat DEQuat = FConversionUtils::RotationUEToDE(UEQuat);
	FRotator DERot = DEQuat.Rotator();

	FVector UEScale = Actor->GetActorScale3D();
	FVector DEScale = FConversionUtils::ScaleUEToDE(UEScale);

	// Write element instance
	Xml.BeginElement(TEXT("element"), {
		{TEXT("class"), ElementClass},
		{TEXT("id"), FConversionUtils::SanitizeName(Actor->GetName())}
	});

	// Position
	Xml.BeginElement(TEXT("position"));
	Xml.AddAttribute(TEXT("x"), FConversionUtils::FormatFloat(DEPos.X, 6));
	Xml.AddAttribute(TEXT("y"), FConversionUtils::FormatFloat(DEPos.Y, 6));
	Xml.AddAttribute(TEXT("z"), FConversionUtils::FormatFloat(DEPos.Z, 6));
	Xml.EndElement();

	// Rotation (Euler angles in degrees)
	Xml.BeginElement(TEXT("rotation"));
	Xml.AddAttribute(TEXT("x"), FConversionUtils::FormatFloat(DERot.Roll, 6));
	Xml.AddAttribute(TEXT("y"), FConversionUtils::FormatFloat(DERot.Pitch, 6));
	Xml.AddAttribute(TEXT("z"), FConversionUtils::FormatFloat(DERot.Yaw, 6));
	Xml.EndElement();

	// Scale
	if (!UEScale.Equals(FVector::OneVector))
	{
		Xml.BeginElement(TEXT("scale"));
		Xml.AddAttribute(TEXT("x"), FConversionUtils::FormatFloat(DEScale.X, 6));
		Xml.AddAttribute(TEXT("y"), FConversionUtils::FormatFloat(DEScale.Y, 6));
		Xml.AddAttribute(TEXT("z"), FConversionUtils::FormatFloat(DEScale.Z, 6));
		Xml.EndElement();
	}

	// Store actor properties as custom properties
	if (!Actor->Tags.IsEmpty())
	{
		for (const FName& Tag : Actor->Tags)
		{
			Xml.BeginElement(TEXT("property"));
			Xml.AddAttribute(TEXT("name"), FString::Printf(TEXT("tag.%s"), *FConversionUtils::SanitizeName(Tag.ToString())));
			Xml.AddAttribute(TEXT("type"), TEXT("string"));
			Xml.AddElementString(TEXT("value"), Tag.ToString());
			Xml.EndElement();
		}
	}

	Xml.EndElement(); // element
}

FString FWorldConverter::GetElementClassForActor(AActor* Actor) const
{
	// Check if we already have a mapping for this actor's class
	FString ClassName = Actor->GetClass()->GetName();
	FString ObjectPath = Actor->GetClass()->GetPathName();

	FString MappedPath;
	if (Context.FindAssetPathMapping(ObjectPath, MappedPath))
	{
		return MappedPath;
	}

	// Generate a default element class name
	FString ECName = FString::Printf(TEXT("EC_%s"), *FConversionUtils::SanitizeName(ClassName));
	Context.AddAssetPathMapping(ObjectPath, ECName);
	return ECName;
}
