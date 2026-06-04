// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ConversionContext.h"
#include "DEXmlWriter.h"

/**
 * Generates Drag[en]gine project files (.degp and .degd).
 */
class CONVERTUNREALTODRAGENGINE_API FProjectFileGenerator
{
public:
	FProjectFileGenerator(FConversionContext& Context);
	~FProjectFileGenerator();

	// Generate the .degp (game project) file
	bool GenerateGameProject(const FString& OutputPath);

	// Generate the .degd (game definition) file
	bool GenerateGameDefinition(const FString& OutputPath);

private:
	FConversionContext& Context;
};
