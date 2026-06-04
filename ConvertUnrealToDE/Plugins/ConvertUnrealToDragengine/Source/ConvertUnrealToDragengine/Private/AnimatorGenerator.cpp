// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnimatorGenerator.h"
#include "DEXmlWriter.h"
#include "ConversionUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/Skeleton.h"
#include "Misc/Paths.h"

FAnimatorGenerator::FAnimatorGenerator(FConversionContext& InContext)
	: Context(InContext)
{
}

FAnimatorGenerator::~FAnimatorGenerator()
{
}

bool FAnimatorGenerator::GenerateFromSkeletalMesh(USkeletalMesh* SkeletalMesh, const TArray<UAnimSequence*>& AnimSequences, const FString& OutputPath)
{
	if (!SkeletalMesh)
	{
		Context.LogError(TEXT("Cannot generate animator from null skeletal mesh"));
		return false;
	}

	CurrentOutputPath = OutputPath;

	if (AnimSequences.Num() == 0)
	{
		Context.LogWarning(FString::Printf(TEXT("No animation sequences for skeletal mesh: %s"), *SkeletalMesh->GetName()));
		// Still generate a basic animator file
	}

	Context.LogInfo(FString::Printf(TEXT("Generating animator for skeletal mesh: %s with %d animations"),
		*SkeletalMesh->GetName(), AnimSequences.Num()));

	FDEXmlWriter Xml;
	Xml.BeginDocument();
	WriteAnimatorXml(Xml, SkeletalMesh, AnimSequences);
	Xml.EndDocument();

	if (Xml.SaveToFile(OutputPath))
	{
		Context.LogSuccess(FString::Printf(TEXT("Generated animator: %s"), *OutputPath));
		return true;
	}
	else
	{
		Context.LogError(FString::Printf(TEXT("Failed to save animator to: %s"), *OutputPath));
		return false;
	}
}

bool FAnimatorGenerator::GenerateFromAnimBlueprint(UAnimBlueprint* AnimBlueprint, const FString& OutputPath)
{
	if (!AnimBlueprint)
	{
		Context.LogError(TEXT("Cannot generate animator from null animation blueprint"));
		return false;
	}

	Context.LogWarning(FString::Printf(TEXT("Animation blueprint conversion not fully implemented: %s"), *AnimBlueprint->GetName()));
	// TODO: Implement animation blueprint graph analysis and conversion
	// For now, create a placeholder file

	FDEXmlWriter Xml;
	Xml.BeginDocument();
	Xml.BeginElement(TEXT("animator"));
	Xml.AddComment(FString::Printf(TEXT("Converted from Animation Blueprint: %s"), *AnimBlueprint->GetName()));
	Xml.AddComment(TEXT("Note: Animation blueprint logic requires manual conversion"));
	Xml.EndElement();
	Xml.EndDocument();

	return Xml.SaveToFile(OutputPath);
}

void FAnimatorGenerator::WriteAnimatorXml(FDEXmlWriter& Xml, USkeletalMesh* SkeletalMesh, const TArray<UAnimSequence*>& AnimSequences)
{
	Xml.BeginElement(TEXT("animator"));

	// Write display section with model references
	WriteDisplaySection(Xml, SkeletalMesh);

	// Write animation controllers if we have sequences
	if (AnimSequences.Num() > 0)
	{
		WriteAnimationControllers(Xml, AnimSequences);
		WriteLocomotionSection(Xml, AnimSequences);
	}

	Xml.EndElement(); // animator
}

void FAnimatorGenerator::WriteDisplaySection(FDEXmlWriter& Xml, USkeletalMesh* SkeletalMesh)
{
	Xml.BeginElement(TEXT("display"));

	// Reference the model file using relative path
	FString ModelPath = GetRelativeAssetPath(SkeletalMesh, TEXT("model"));
	Xml.AddElementString(TEXT("model"), ModelPath);

	// Reference the skin file (use skeletal mesh name as fallback skin name)
	FString SkinPath = GetRelativeAssetPath(SkeletalMesh, TEXT("skin"));
	Xml.AddElementString(TEXT("skin"), SkinPath);

	// Reference the rig file
	FString RigPath = GetRelativeAssetPath(SkeletalMesh, TEXT("rig"));
	Xml.AddElementString(TEXT("rig"), RigPath);

	Xml.EndElement(); // display
}

void FAnimatorGenerator::WriteAnimationControllers(FDEXmlWriter& Xml, const TArray<UAnimSequence*>& AnimSequences)
{
	// Create a simple controller for each animation
	for (UAnimSequence* AnimSeq : AnimSequences)
	{
		if (!AnimSeq)
		{
			continue;
		}

		FString AnimName = FConversionUtils::SanitizeName(AnimSeq->GetName());
		FString Category = CategorizeAnimation(AnimName);

		Xml.BeginElement(TEXT("controller"));
		Xml.AddAttribute(TEXT("name"), Category);

		// Animation reference using relative path
		FString AnimPath = GetRelativeAssetPath(AnimSeq, TEXT("animation"));
		Xml.AddElementString(TEXT("animation"), AnimPath);

		// Play mode
		Xml.AddElementString(TEXT("playMode"), TEXT("once"));

		// Blend time
		Xml.AddElementFloat(TEXT("blendTime"), 0.2f, 2);

		Xml.EndElement(); // controller
	}
}

void FAnimatorGenerator::WriteLocomotionSection(FDEXmlWriter& Xml, const TArray<UAnimSequence*>& AnimSequences)
{
	// Build locomotion section based on categorized animations
	TMap<FString, UAnimSequence*> CategorizedAnims;
	for (UAnimSequence* AnimSeq : AnimSequences)
	{
		if (AnimSeq)
		{
			FString Category = CategorizeAnimation(AnimSeq->GetName());
			if (!CategorizedAnims.Contains(Category))
			{
				CategorizedAnims.Add(Category, AnimSeq);
			}
		}
	}

	if (CategorizedAnims.Num() == 0)
	{
		return;
	}

	Xml.BeginElement(TEXT("locomotion"));

	// Walk
	if (UAnimSequence** WalkAnim = CategorizedAnims.Find(TEXT("walk")))
	{
		Xml.BeginElement(TEXT("walk"));
		Xml.AddElementString(TEXT("animation"), GetRelativeAssetPath(*WalkAnim, TEXT("animation")));
		Xml.AddElementFloat(TEXT("speed"), 1.0f, 2);
		Xml.EndElement(); // walk
	}

	// Run
	if (UAnimSequence** RunAnim = CategorizedAnims.Find(TEXT("run")))
	{
		Xml.BeginElement(TEXT("run"));
		Xml.AddElementString(TEXT("animation"), GetRelativeAssetPath(*RunAnim, TEXT("animation")));
		Xml.AddElementFloat(TEXT("speed"), 3.0f, 2);
		Xml.EndElement(); // run
	}

	// Idle
	if (UAnimSequence** IdleAnim = CategorizedAnims.Find(TEXT("idle")))
	{
		Xml.BeginElement(TEXT("idle"));
		Xml.AddElementString(TEXT("animation"), GetRelativeAssetPath(*IdleAnim, TEXT("animation")));
		Xml.EndElement(); // idle
	}

	Xml.EndElement(); // locomotion
}

FString FAnimatorGenerator::GetRelativeAssetPath(UObject* Asset, const FString& AssetType) const
{
	if (!Asset) return TEXT("");
	FString AP = Asset->GetPathName();
	FString MP;
	if (Context.FindAssetPathMapping(AP, MP))
	{
		return FConversionUtils::MakeRelativePath(MP, CurrentOutputPath);
	}
	// Fallback: construct a path from the asset name
	FString AN = FConversionUtils::SanitizeName(Asset->GetName());
	FString Ext = FConversionUtils::GetDEFileExtension(AssetType);
	FString DP = FString::Printf(TEXT("content/%s/%s%s"), *AssetType.ToLower(), *AN, *Ext);
	return FConversionUtils::MakeRelativePath(DP, CurrentOutputPath);
}

FString FAnimatorGenerator::CategorizeAnimation(const FString& AnimName) const
{
	FString LowerName = AnimName.ToLower();

	// Common animation categories
	if (LowerName.Contains(TEXT("walk")))
	{
		return TEXT("walk");
	}
	if (LowerName.Contains(TEXT("run")))
	{
		return TEXT("run");
	}
	if (LowerName.Contains(TEXT("idle")))
	{
		return TEXT("idle");
	}
	if (LowerName.Contains(TEXT("jump")))
	{
		return TEXT("jump");
	}
	if (LowerName.Contains(TEXT("crouch")))
	{
		return TEXT("crouch");
	}
	if (LowerName.Contains(TEXT("attack")) || LowerName.Contains(TEXT("hit")))
	{
		return TEXT("attack");
	}
	if (LowerName.Contains(TEXT("death")) || LowerName.Contains(TEXT("die")))
	{
		return TEXT("death");
	}

	// Default to the sanitized name
	return FConversionUtils::SanitizeName(AnimName);
}
