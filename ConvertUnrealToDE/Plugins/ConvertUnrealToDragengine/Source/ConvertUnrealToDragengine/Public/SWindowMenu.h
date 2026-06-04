// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Text/SMultiLineEditableText.h"
#include "Widgets/Layout/SScrollBox.h"
#include "DragengineLibrary.h"
#include "ProjectAssets.h"
#include "ConversionManager.h"

/**
 * Main plugin window for Unreal to Drag[en]gine conversion.
 */
class CONVERTUNREALTODRAGENGINE_API SWindowMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWindowMenu)
	{}
	SLATE_END_ARGS()

	/** Constructs this widget with InArgs */
	void Construct(const FArguments& InArgs);

public:
	// Button handlers
	FReply OnConvertClicked();
	FReply OnTestButtonClicked();
	FReply OnPathDEProjectSelect();
	FText GetPathDEProject() const;
	void SetPathDEProject(const FText& Text, ETextCommit::Type CommitType);

protected:
	void pUpdateConversionProgress(float Progress, const FString& CurrentTask);
	void pOnConversionComplete(bool bSuccess);

	// UI Elements
	TSharedPtr<STextBlock> pLabConversionStatus;
	TSharedPtr<SProgressBar> pProgressBar;
	TSharedPtr<STextBlock> pLabProgressText;
	TSharedPtr<SButton> pButtonConvert;
	TSharedPtr<SScrollBox> pLogScrollBox;
	TSharedPtr<STextBlock> pLogOutput;

	// Data
	ProjectAssets pProjectAssets;
	DragengineLibrary pDragengineLibrary;
	TUniquePtr<FConversionManager> pConversionManager;

	bool bIsConverting;
	FText pPathDEProject;
};
