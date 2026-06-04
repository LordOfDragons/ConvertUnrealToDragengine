// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Math/Vector.h"
#include "Math/Rotator.h"
#include "Math/Quat.h"
#include "Math/Transform.h"

/**
 * Coordinate system conversion utilities.
 *
 * Unreal: Z-up, X=forward, Y=right, units=centimeters
 * Drag[en]gine: Y-up, X=right, Y=up, Z=forward, units=meters
 */
class CONVERTUNREALTODRAGENGINE_API FConversionUtils
{
public:
	// Position: Unreal(cm) -> Drag[en]gine(m)
	static FVector PositionUEToDE(const FVector& UEPosition);

	// Direction: Unreal -> Drag[en]gine (for normals, tangents - no scaling)
	static FVector DirectionUEToDE(const FVector& UEDirection);

	// Rotation: Unreal(quat) -> Drag[en]gine(quat)
	static FQuat RotationUEToDE(const FQuat& UERotation);

	// Scale: Unreal -> Drag[en]gine (cm to m)
	static FVector ScaleUEToDE(const FVector& UEScale);

	// Full transform conversion
	static FTransform TransformUEToDE(const FTransform& UETransform);

	// Position: Drag[en]gine(m) -> Unreal(cm)
	static FVector PositionDEToUE(const FVector& DEPosition);

	// Rotation: Drag[en]gine -> Unreal
	static FQuat RotationDEToUE(const FQuat& DERotation);

	// Convert Unreal intensity (candelas) to Drag[en]gine intensity
	static float LightIntensityUEToDE(float UEIntensity);

	// Convert Unreal attenuation radius (cm) to Drag[en]gine range (m)
	static float LightRangeUEToDE(float UERange);

	// Convert Unreal spot angle (degrees) to Drag[en]gine spot angle
	static float LightSpotAngleUEToDE(float UESpotAngle);

	// Format a float for XML output
	static FString FormatFloat(float Value, int32 Precision = 6);

	// Format a color for XML output
	static FString FormatColor(const FLinearColor& Color, bool bIncludeAlpha = false);

	// Format a vector for XML output
	static FString FormatVector(const FVector& Vec, int32 Precision = 6);

	// Format a point2 for XML output
	static FString FormatPoint2(const FVector2D& Point, int32 Precision = 6);

	// Format a point3 for XML output
	static FString FormatPoint3(const FVector& Point, int32 Precision = 6);

	// Sanitize a name for use as an XML element/attribute value
	static FString SanitizeName(const FString& Name);

	// Convert a Unreal asset path to a Drag[en]gine relative path
	static FString AssetPathToDEPath(const FString& AssetPath, const FString& Category);

	// Get the file extension for a Drag[en]gine asset type
	static FString GetDEFileExtension(const FString& AssetType);

	// Make a relative path from a referencing file's directory to a target asset path
	// Both paths are relative to the data directory
	// e.g., ReferencingFilePath="content/elements/hero.deeclass", TargetPath="content/models/hero/mesh.demodel" -> "../models/hero/mesh.demodel"
	static FString MakeRelativePath(const FString& TargetPath, const FString& ReferencingFilePath);
};
