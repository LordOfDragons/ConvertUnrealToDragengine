// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEXmlWriter.h"

class UWorld;
class ULevel;
class AActor;

/**
 * Converts Unreal Levels/Worlds to Drag[en]gine World (.deworld) XML files.
 */
class CONVERTUNREALTODRAGENGINE_API FWorldConverter
{
public:
	FWorldConverter(FConversionContext& Context);
	~FWorldConverter();

	bool GenerateFromWorld(UWorld* World, const FString& OutputPath);

private:
	FConversionContext& Context;
	void ProcessLevel(FDEXmlWriter& Xml, ULevel* Level);
	void ProcessActor(FDEXmlWriter& Xml, AActor* Actor);
	FString GetElementClassForActor(AActor* Actor) const;
};
