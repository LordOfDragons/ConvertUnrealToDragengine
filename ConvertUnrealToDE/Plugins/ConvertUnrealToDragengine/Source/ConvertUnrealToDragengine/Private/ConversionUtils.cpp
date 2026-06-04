// Copyright Epic Games, Inc. All Rights Reserved.

#include "ConversionUtils.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include <dragengine/common/file/decPath.h>

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif

FVector FConversionUtils::PositionUEToDE(const FVector& UEPosition)
{
	// Unreal: X=forward, Y=right, Z=up (cm)
	// Drag[en]gine: X=right, Y=up, Z=forward (m)
	return FVector(
		UEPosition.Y * 0.01f,  // right
		UEPosition.Z * 0.01f,  // up
		UEPosition.X * 0.01f   // forward
	);
}

FVector FConversionUtils::DirectionUEToDE(const FVector& UEDirection)
{
	// Unreal: X=forward, Y=right, Z=up
	// Drag[en]gine: X=right, Y=up, Z=forward
	// Same axis remap as position but no scaling (directions are unit vectors)
	return FVector(
		UEDirection.Y,  // right
		UEDirection.Z,  // up
		UEDirection.X   // forward
	);
}

FQuat FConversionUtils::RotationUEToDE(const FQuat& UERotation)
{
	// Axis remap: UE(X,Y,Z,W) -> DE(Z,X,Y,W)
	return FQuat(
		UERotation.Z,
		UERotation.X,
		UERotation.Y,
		UERotation.W
	);
}

FVector FConversionUtils::ScaleUEToDE(const FVector& UEScale)
{
	// Scale axes remap same as position
	return FVector(
		UEScale.Y,
		UEScale.Z,
		UEScale.X
	);
}

FTransform FConversionUtils::TransformUEToDE(const FTransform& UETransform)
{
	return FTransform(
		RotationUEToDE(UETransform.GetRotation()),
		PositionUEToDE(UETransform.GetTranslation()),
		ScaleUEToDE(UETransform.GetScale3D())
	);
}

FVector FConversionUtils::PositionDEToUE(const FVector& DEPosition)
{
	return FVector(
		DEPosition.Z * 100.0f,
		DEPosition.X * 100.0f,
		DEPosition.Y * 100.0f
	);
}

FQuat FConversionUtils::RotationDEToUE(const FQuat& DERotation)
{
	return FQuat(
		DERotation.Y,
		DERotation.Z,
		DERotation.X,
		DERotation.W
	);
}

float FConversionUtils::LightIntensityUEToDE(float UEIntensity)
{
	// Unreal uses candelas for point/spot lights
	// Drag[en]gine uses a different scale; approximate conversion
	return UEIntensity * 0.01f;
}

float FConversionUtils::LightRangeUEToDE(float UERange)
{
	// Unreal: cm, Drag[en]gine: meters
	return UERange * 0.01f;
}

float FConversionUtils::LightSpotAngleUEToDE(float UESpotAngle)
{
	// Unreal uses degrees, Drag[en]gine uses degrees
	// But Unreal's outer angle is full angle, Drag[en]gine uses half-angle
	return UESpotAngle * 0.5f;
}

FString FConversionUtils::FormatFloat(float Value, int32 Precision)
{
	return FString::Printf(TEXT("%.*f"), Precision, Value);
}

FString FConversionUtils::FormatColor(const FLinearColor& Color, bool bIncludeAlpha)
{
	if (bIncludeAlpha)
	{
		return FString::Printf(TEXT("r='%s' g='%s' b='%s' a='%s'"),
			*FormatFloat(Color.R, 6),
			*FormatFloat(Color.G, 6),
			*FormatFloat(Color.B, 6),
			*FormatFloat(Color.A, 6));
	}
	return FString::Printf(TEXT("r='%s' g='%s' b='%s'"),
		*FormatFloat(Color.R, 6),
		*FormatFloat(Color.G, 6),
		*FormatFloat(Color.B, 6));
}

FString FConversionUtils::FormatVector(const FVector& Vec, int32 Precision)
{
	return FString::Printf(TEXT("x='%s' y='%s' z='%s'"),
		*FormatFloat(Vec.X, Precision),
		*FormatFloat(Vec.Y, Precision),
		*FormatFloat(Vec.Z, Precision));
}

FString FConversionUtils::FormatPoint2(const FVector2D& Point, int32 Precision)
{
	return FString::Printf(TEXT("x='%s' y='%s'"),
		*FormatFloat(Point.X, Precision),
		*FormatFloat(Point.Y, Precision));
}

FString FConversionUtils::FormatPoint3(const FVector& Point, int32 Precision)
{
	return FString::Printf(TEXT("x='%s' y='%s' z='%s'"),
		*FormatFloat(Point.X, Precision),
		*FormatFloat(Point.Y, Precision),
		*FormatFloat(Point.Z, Precision));
}

FString FConversionUtils::SanitizeName(const FString& Name)
{
	// Replace characters not valid in XML names
	FString Result = Name;
	Result.ReplaceInline(TEXT(" "), TEXT("_"));
	Result.ReplaceInline(TEXT("."), TEXT("_"));
	Result.ReplaceInline(TEXT("/"), TEXT("_"));
	Result.ReplaceInline(TEXT("\\"), TEXT("_"));
	Result.ReplaceInline(TEXT(":"), TEXT("_"));
	Result.ReplaceInline(TEXT("("), TEXT("_"));
	Result.ReplaceInline(TEXT(")"), TEXT("_"));
	Result.ReplaceInline(TEXT("["), TEXT("_"));
	Result.ReplaceInline(TEXT("]"), TEXT("_"));
	Result.ReplaceInline(TEXT("{"), TEXT("_"));
	Result.ReplaceInline(TEXT("}"), TEXT("_"));
	Result.ReplaceInline(TEXT("<"), TEXT("_"));
	Result.ReplaceInline(TEXT(">"), TEXT("_"));
	Result.ReplaceInline(TEXT("&"), TEXT("_"));
	Result.ReplaceInline(TEXT("'"), TEXT("_"));
	Result.ReplaceInline(TEXT("\""), TEXT("_"));
	return Result;
}

FString FConversionUtils::AssetPathToDEPath(const FString& AssetPath, const FString& Category)
{
	// Convert /Game/Characters/Hero/Mesh to content/characters/hero/Mesh
	// Preserving the Unreal project's directory structure under /Game/ without resource-specific prefixes
	FString CleanPath = AssetPath;

	// Strip the /Game/ prefix
	CleanPath.RemoveFromStart(TEXT("/Game/"));

	// Use decPath to parse the unix-style path and extract components
	decPath path = decPath::CreatePathUnix(TCHAR_TO_UTF8(*CleanPath));

	// Build the output path: content/<sanitized_dir_components>/<sanitized_name>
	// No resource-specific directory (models, skins, etc.)
	decPath resultPath;
	resultPath.AddUnixPath("content");

	// Add sanitized directory components
	const decStringList &components = path.GetComponents();
	for (int i = 0; i < components.GetCount(); i++)
	{
		FString component = UTF8_TO_TCHAR(components.GetAt(i).GetString());
		resultPath.AddUnixPath(TCHAR_TO_UTF8(*SanitizeName(component).ToLower()));
	}

	return UTF8_TO_TCHAR(resultPath.GetPathUnix().GetString());
}

FString FConversionUtils::MakeRelativePath(const FString& TargetPath, const FString& ReferencingFilePath)
{
	// Use decPath to compute the relative path from the referencing file's directory to the target
	decPath target = decPath::CreatePathUnix(TCHAR_TO_UTF8(*TargetPath));

	// Get the directory of the referencing file
	FString RefDir = FPaths::GetPath(ReferencingFilePath);
	if (RefDir.IsEmpty() || RefDir == TEXT("."))
	{
		return TargetPath;
	}

	decPath baseDir = decPath::CreatePathUnix(TCHAR_TO_UTF8(*RefDir));
	decPath relativePath = decPath::RelativePathUnix(target.GetPathUnix().GetString(), baseDir.GetPathUnix().GetString());

	return UTF8_TO_TCHAR(relativePath.GetPathUnix().GetString());
}

FString FConversionUtils::GetDEFileExtension(const FString& AssetType)
{
	if (AssetType == TEXT("model")) return TEXT(".demodel");
	if (AssetType == TEXT("skin")) return TEXT(".deskin");
	if (AssetType == TEXT("rig")) return TEXT(".derig");
	if (AssetType == TEXT("animation")) return TEXT(".deanim");
	if (AssetType == TEXT("animator")) return TEXT(".deanimator");
	if (AssetType == TEXT("elementClass")) return TEXT(".deeclass");
	if (AssetType == TEXT("behaviorTree")) return TEXT(".debt");
	if (AssetType == TEXT("stateMachine")) return TEXT(".desm");
	if (AssetType == TEXT("emitter")) return TEXT(".depemit");
	if (AssetType == TEXT("world")) return TEXT(".deworld");
	if (AssetType == TEXT("sound")) return TEXT(".ogg");
	if (AssetType == TEXT("image")) return TEXT(".png");
	return TEXT("");
}
