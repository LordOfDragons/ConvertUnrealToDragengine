// Fill out your copyright notice in the Description page of Project Settings.

#include "SWindowMenu.h"
#include "SlateOptMacros.h"
#include "IDesktopPlatform.h"
#include "DesktopPlatformModule.h"
#include "AssetRegistry/AssetRegistryModule.h"

#include <dragengine/app/deOSWindows.h>
#include <Winreg.h>

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif

#define LOCTEXT_NAMESPACE "SWindowMenu"

BEGIN_SLATE_FUNCTION_BUILD_OPTIMIZATION
void SWindowMenu::Construct(const FArguments& InArgs)
{
	// Initialize conversion manager
	pConversionManager = MakeUnique<FConversionManager>();
	pConversionManager->OnProgress.BindRaw(this, &SWindowMenu::pUpdateConversionProgress);
	pConversionManager->OnComplete.BindRaw(this, &SWindowMenu::pOnConversionComplete);
	bIsConverting = false;

	if (pDragengineLibrary.IsReady())
	{
		UE_LOG(LogTemp, Warning, TEXT("Drag[en]gine Ready"));
		UE_LOG(LogTemp, Warning, TEXT("- Engine Path: %s."), *pDragengineLibrary.GetPathDragengine());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Drag[en]gine Not Ready: %s"), *pDragengineLibrary.GetProblem());
	}

	ChildSlot
	[
	    SNew(SVerticalBox)

	    // === Output Directory ===
	    +SVerticalBox::Slot()
	    .AutoHeight()
	    .Padding(0, 0, 0, 10)
	    [
	        SNew(SHorizontalBox)
	        +SHorizontalBox::Slot()
	        .VAlign(VAlign_Top)
			.AutoWidth()
			.Padding(0, 0, 10, 0)
	        [
	            SNew(STextBlock)
	            .Text(FText::FromString("Output Directory:"))
	        ]
	        +SHorizontalBox::Slot()
	        .VAlign(VAlign_Top)
	        [
	            SNew(SEditableTextBox)
					.Text(this, &SWindowMenu::GetPathDEProject)
					.HintText(LOCTEXT("PathDEProjectHint",
						"Full path to output directory"))
					.OnTextCommitted(this, &SWindowMenu::SetPathDEProject)
	        ]
	        +SHorizontalBox::Slot()
	        .VAlign(VAlign_Top)
			.AutoWidth()
	        [
	            SNew(SButton)
	            .Text(FText::FromString("..."))
				.OnClicked(this, &SWindowMenu::OnPathDEProjectSelect)
	        ]
	    ]

	    // === Convert Button ===
	    +SVerticalBox::Slot()
	    .AutoHeight()
	    .Padding(0, 0, 0, 10)
	    [
	        SNew(SHorizontalBox)
	        +SHorizontalBox::Slot()
	        .VAlign(VAlign_Top)
	        [
	            SAssignNew(pButtonConvert, SButton)
		        .Text(FText::FromString("Convert Project"))
				.OnClicked(this, &SWindowMenu::OnConvertClicked)
				.IsEnabled(true)
	        ]
	    ]

	    // === Progress Bar ===
	    +SVerticalBox::Slot()
	    .AutoHeight()
	    .Padding(0, 0, 0, 5)
	    [
			SNew(SHorizontalBox)
			+SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			[
				SAssignNew(pProgressBar, SProgressBar)
				.Percent(0.0f)
			]
	    ]
	    +SVerticalBox::Slot()
	    .AutoHeight()
	    .Padding(0, 0, 0, 10)
	    [
			SAssignNew(pLabProgressText, STextBlock)
			.Text(FText::FromString("Ready"))
	    ]

	    // === Conversion Status ===
	    +SVerticalBox::Slot()
	    .AutoHeight()
	    .Padding(0, 0, 0, 5)
	    [
			SAssignNew(pLabConversionStatus, STextBlock)
			.Text(FText::FromString(""))
	    ]

	    // === Log Output ===
	    +SVerticalBox::Slot()
	    .FillHeight(1.0f)
	    [
			SNew(SBorder)
			.BorderBackgroundColor(FLinearColor(0.1f, 0.1f, 0.1f))
			.Padding(4)
			[
				SAssignNew(pLogScrollBox, SScrollBox)
				.Orientation(Orient_Vertical)
				+SScrollBox::Slot()
				[
					SAssignNew(pLogOutput, STextBlock)
					.AutoWrapText(true)
				]
			]
	    ]
	];
}
END_SLATE_FUNCTION_BUILD_OPTIMIZATION

FReply SWindowMenu::OnConvertClicked()
{
	if (bIsConverting)
	{
		return FReply::Handled();
	}

	FString OutputDir = pPathDEProject.ToString();
	if (OutputDir.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("No output directory specified"));
		return FReply::Handled();
	}

	if (pDragengineLibrary.IsNotReady())
	{
		UE_LOG(LogTemp, Error, TEXT("Drag[en]gine library not ready"));
		return FReply::Handled();
	}

	// Initialize conversion manager
	if (!pConversionManager->Initialize(OutputDir, &pDragengineLibrary))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to initialize conversion manager"));
		return FReply::Handled();
	}

	bIsConverting = true;
	pButtonConvert->SetEnabled(false);
	pLabConversionStatus->SetText(FText::FromString("Converting..."));
	pLogOutput->SetText(FText::FromString("Starting conversion...\n"));

	// Run conversion synchronously on game thread (required for asset registry access)
	// UI updates happen via delegates during conversion
	pConversionManager->ConvertProject();

	return FReply::Handled();
}

void SWindowMenu::pUpdateConversionProgress(float Progress, const FString& CurrentTask)
{
	pProgressBar->SetPercent(Progress);
	pLabProgressText->SetText(FText::FromString(CurrentTask));

	// Append to log
	FString CurrentLog = pLogOutput->GetText().ToString();
	CurrentLog += FString::Printf(TEXT("[%.0f%%] %s\n"), Progress * 100.0f, *CurrentTask);
	pLogOutput->SetText(FText::FromString(CurrentLog));
	
	// Force UI update - Tick the slate application to process pending draw commands
	FSlateApplication& SlateApp = FSlateApplication::Get();
	SlateApp.PumpMessages();
	SlateApp.Tick();
	
	// Scroll to bottom to show latest log entries (after layout update)
	pLogScrollBox->ScrollToEnd();
}

void SWindowMenu::pOnConversionComplete(bool bSuccess)
{
	// Update UI on game thread
	bIsConverting = false;
	pButtonConvert->SetEnabled(true);

	if (bSuccess)
	{
		pLabConversionStatus->SetText(FText::FromString("Conversion completed successfully!"));
		pLabProgressText->SetText(FText::FromString("Done"));
	}
	else
	{
		pLabConversionStatus->SetText(FText::FromString("Conversion completed with errors. Check the log for details."));
	}

	// Append final log entries
	if (pConversionManager.IsValid())
	{
		FString CurrentLog = pLogOutput->GetText().ToString();
		CurrentLog += TEXT("\n=== Conversion Log ===\n");

		for (const FConversionContext::FLogEntry& Entry : pConversionManager->GetContext().GetLogEntries())
		{
			FString TypeStr;
			switch (Entry.Type)
			{
			case FConversionContext::ELogEntryType::Info: TypeStr = TEXT("INFO"); break;
			case FConversionContext::ELogEntryType::Warning: TypeStr = TEXT("WARN"); break;
			case FConversionContext::ELogEntryType::Error: TypeStr = TEXT("ERROR"); break;
			case FConversionContext::ELogEntryType::Success: TypeStr = TEXT("OK"); break;
			}

			CurrentLog += FString::Printf(TEXT("[%s] %s\n"), *TypeStr, *Entry.Message);
		}

		CurrentLog += FString::Printf(TEXT("\nErrors: %d, Warnings: %d\n"),
			pConversionManager->GetContext().GetErrorCount(),
			pConversionManager->GetContext().GetWarningCount());

		pLogOutput->SetText(FText::FromString(CurrentLog));
		
		// Force UI update
		FSlateApplication& SlateApp = FSlateApplication::Get();
		SlateApp.PumpMessages();
		SlateApp.Tick();
		
		// Scroll to bottom to show final summary
		pLogScrollBox->ScrollToEnd();
	}
}

FText SWindowMenu::GetPathDEProject() const
{
	return pPathDEProject;
}

void SWindowMenu::SetPathDEProject(const FText& Text, ETextCommit::Type CommitType)
{
	pPathDEProject = Text;
}

FReply SWindowMenu::OnPathDEProjectSelect()
{
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (DesktopPlatform)
	{
		FString SelectedFolder;
		const bool bFolderSelected = DesktopPlatform->OpenDirectoryDialog(
			FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr),
			TEXT("Select Output Directory"),
			FPaths::ProjectDir(),
			SelectedFolder
		);

		if (bFolderSelected && !SelectedFolder.IsEmpty())
		{
			pPathDEProject = FText::FromString(SelectedFolder);
		}
	}

	return FReply::Handled();
}

FReply SWindowMenu::OnTestButtonClicked()
{
	if (pDragengineLibrary.IsNotReady())
	{
		return FReply::Handled();
	}

	deOSWindows os;
	TCHAR ws[1024];
	deOSWindows::Utf8ToWide(os.GetPathEngine(), ws, sizeof(ws));

	UE_LOG(LogTemp, Warning, TEXT("TEST: %s."), ws);

	pProjectAssets.ScanAssets();

	UE_LOG(LogTemp, Warning, TEXT("Assets: %d"), pProjectAssets.GetAssetCount());
	for (ProjectAssets::IterAssets i = pProjectAssets.CreateAssetsIter(); i; ++i)
	{
		const ProjectAsset& asset = *i.Value();
		UE_LOG(LogTemp, Warning, TEXT("- %s [%s]"),
			*asset.GetObjectPath(), *asset.GetAssetPath().ToString());
	}

	return FReply::Handled();
}
