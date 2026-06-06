// Copyright Epic Games, Inc. All Rights Reserved.

#include "PuzzleStatusWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "EngineUtils.h"
#include "GridManager.h"

namespace
{
	const TCHAR* StatusTitle = TEXT("\uAD6C\uC870 \uB4DC\uB860 \uAD00\uC81C"); // Rescue drone control
	const TCHAR* StatusReady = TEXT("\uC784\uBB34 \uC0C1\uD0DC: \uC900\uBE44 \uC911");
	const TCHAR* ObstacleZero = TEXT("\uC7A5\uC560\uBB3C: 0 / 0");
	const TCHAR* RemainingZero = TEXT("\uB0A8\uC740 \uC124\uCE58 \uC218: 0");
	const TCHAR* PathUnknown = TEXT("\uACBD\uB85C \uAE38\uC774: -");
	const TCHAR* StartZero = TEXT("\uCD9C\uBC1C\uC810: (0, 0)");
	const TCHAR* GoalZero = TEXT("\uBAA9\uD45C\uC810: (0, 0)");
	const TCHAR* EditHint = TEXT("\uC88C\uD074\uB9AD: \uC7A5\uC560\uBB3C \uC124\uCE58/\uC81C\uAC70\nSTART: \uB4DC\uB860 \uCD9C\uBC1C");
	const TCHAR* LiveHint = TEXT("\uC7A5\uC560\uBB3C\uC744 \uBC14\uAFB8\uBA74 \uB4DC\uB860\uC774 \uC989\uC2DC \uC6B0\uD68C \uACBD\uB85C\uB97C \uB2E4\uC2DC \uACC4\uC0B0\uD569\uB2C8\uB2E4.");
	const TCHAR* ResetLabel = TEXT("\uCD08\uAE30\uD654");
}

TSharedRef<SWidget> UPuzzleStatusWidget::RebuildWidget()
{
	BuildWidget();
	return Super::RebuildWidget();
}

void UPuzzleStatusWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Refresh();
}

void UPuzzleStatusWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	Refresh();
}

void UPuzzleStatusWidget::BuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	UBorder* PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MissionPanel"));
	PanelBorder->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.03f, 0.86f));
	PanelBorder->SetPadding(FMargin(18.0f, 16.0f));

	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(PanelBorder))
	{
		PanelSlot->SetPosition(FVector2D(24.0f, 24.0f));
		PanelSlot->SetSize(FVector2D(410.0f, 460.0f));
		PanelSlot->SetAutoSize(false);
	}

	UVerticalBox* RootBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MissionPanelBox"));
	PanelBorder->SetContent(RootBox);

	auto AddLine = [RootBox](UTextBlock* TextBlock, float BottomPadding)
	{
		if (UVerticalBoxSlot* Slot = RootBox->AddChildToVerticalBox(TextBlock))
		{
			Slot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPadding));
		}
	};

	AddLine(CreateTextBlock(StatusTitle, 30, FLinearColor(1.0f, 0.82f, 0.18f, 1.0f)), 14.0f);

	MissionText = CreateTextBlock(StatusReady, 22, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f));
	ObstacleText = CreateTextBlock(ObstacleZero, 22, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f));
	RemainingText = CreateTextBlock(RemainingZero, 22, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f));
	PathText = CreateTextBlock(PathUnknown, 22, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f));
	StartText = CreateTextBlock(StartZero, 22, FLinearColor(0.62f, 1.0f, 0.62f, 1.0f));
	GoalText = CreateTextBlock(GoalZero, 22, FLinearColor(1.0f, 0.86f, 0.24f, 1.0f));
	HintText = CreateTextBlock(EditHint, 18, FLinearColor(0.76f, 0.82f, 0.88f, 1.0f));

	AddLine(MissionText, 8.0f);
	AddLine(ObstacleText, 8.0f);
	AddLine(RemainingText, 8.0f);
	AddLine(PathText, 8.0f);
	AddLine(StartText, 8.0f);
	AddLine(GoalText, 14.0f);
	AddLine(HintText, 16.0f);

	UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonRow"));
	if (UVerticalBoxSlot* ButtonRowSlot = RootBox->AddChildToVerticalBox(ButtonRow))
	{
		ButtonRowSlot->SetPadding(FMargin(0.0f));
	}

	StartButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("StartButton"));
	StartButtonText = CreateTextBlock(TEXT("START"), 23, FLinearColor::Black);
	StartButtonText->SetJustification(ETextJustify::Center);
	StartButton->SetContent(StartButtonText);
	StartButton->SetBackgroundColor(FLinearColor(1.0f, 0.82f, 0.18f, 1.0f));
	StartButton->OnClicked.AddDynamic(this, &UPuzzleStatusWidget::HandleStartClicked);

	if (UHorizontalBoxSlot* StartSlot = ButtonRow->AddChildToHorizontalBox(StartButton))
	{
		StartSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		StartSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	ResetButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ResetButton"));
	ResetButtonText = CreateTextBlock(ResetLabel, 21, FLinearColor::White);
	ResetButtonText->SetJustification(ETextJustify::Center);
	ResetButton->SetContent(ResetButtonText);
	ResetButton->SetBackgroundColor(FLinearColor(0.18f, 0.22f, 0.27f, 1.0f));
	ResetButton->OnClicked.AddDynamic(this, &UPuzzleStatusWidget::HandleResetClicked);

	if (UHorizontalBoxSlot* ResetSlot = ButtonRow->AddChildToHorizontalBox(ResetButton))
	{
		ResetSlot->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
		ResetSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	UE_LOG(LogTemp, Display, TEXT("PuzzleStatusWidget: mission panel widget tree built."));
}

void UPuzzleStatusWidget::Refresh()
{
	AGridManager* GridManager = GetGridManager();
	if (!GridManager)
	{
		if (MissionText)
		{
			MissionText->SetText(FText::FromString(TEXT("\uC784\uBB34 \uC0C1\uD0DC: GridManager \uC5C6\uC74C")));
		}
		return;
	}

	const FIntPoint StartIndex = GridManager->InitialDroneGridIndex;
	const FIntPoint GoalIndex = GridManager->GetActiveGoalGridIndex();
	const int32 PathSteps = GridManager->GetLastPathStepCount();

	if (MissionText)
	{
		MissionText->SetText(FText::FromString(FString::Printf(
			TEXT("\uC784\uBB34 \uC0C1\uD0DC: %s"),
			*GetMissionStateKorean(*GridManager))));
	}

	if (ObstacleText)
	{
		if (GridManager->bLimitObstacleCount)
		{
			ObstacleText->SetText(FText::FromString(FString::Printf(
				TEXT("\uC7A5\uC560\uBB3C: %d / %d"),
				GridManager->GetCurrentObstacleCount(),
				GridManager->MaxObstacleCount)));
		}
		else
		{
			ObstacleText->SetText(FText::FromString(FString::Printf(
				TEXT("\uC7A5\uC560\uBB3C: %d"),
				GridManager->GetCurrentObstacleCount())));
		}
	}

	if (RemainingText)
	{
		RemainingText->SetVisibility(GridManager->bLimitObstacleCount ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		RemainingText->SetText(FText::FromString(FString::Printf(
			TEXT("\uB0A8\uC740 \uC124\uCE58 \uC218: %d"),
			GridManager->GetRemainingObstacleCount())));
	}

	if (PathText)
	{
		const FString PathStepText = PathSteps > 0 ? FString::FromInt(PathSteps) : FString(TEXT("-"));
		PathText->SetText(FText::FromString(FString::Printf(TEXT("\uACBD\uB85C \uAE38\uC774: %s"), *PathStepText)));
	}

	if (StartText)
	{
		StartText->SetText(FText::FromString(FString::Printf(TEXT("\uCD9C\uBC1C\uC810: (%d, %d)"), StartIndex.X, StartIndex.Y)));
	}

	if (GoalText)
	{
		if (GridManager->HasActiveGoal())
		{
			GoalText->SetText(FText::FromString(FString::Printf(TEXT("\uBAA9\uD45C\uC810: (%d, %d)"), GoalIndex.X, GoalIndex.Y)));
		}
		else
		{
			GoalText->SetText(FText::FromString(TEXT("\uBAA9\uD45C\uC810: \uBBF8\uC120\uD0DD")));
		}
	}

	if (HintText)
	{
		HintText->SetText(FText::FromString(GridManager->IsMissionStarted() ? LiveHint : EditHint));
	}

	if (StartButton && StartButtonText)
	{
		const EPuzzleMissionState State = GridManager->GetMissionState();
		const bool bCanStart =
			!GridManager->IsMissionStarted()
			|| State == EPuzzleMissionState::Failed
			|| State == EPuzzleMissionState::WaitingForGoal;

		StartButton->SetIsEnabled(bCanStart && State != EPuzzleMissionState::Moving && State != EPuzzleMissionState::Cleared);

		if (State == EPuzzleMissionState::Failed)
		{
			StartButtonText->SetText(FText::FromString(TEXT("\uB2E4\uC2DC \uC2DC\uC791")));
		}
		else if (State == EPuzzleMissionState::Cleared)
		{
			StartButtonText->SetText(FText::FromString(TEXT("\uC644\uB8CC")));
		}
		else
		{
			StartButtonText->SetText(FText::FromString(TEXT("START")));
		}
	}
}

AGridManager* UPuzzleStatusWidget::GetGridManager()
{
	if (CachedGridManager.IsValid())
	{
		return CachedGridManager.Get();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AGridManager> ManagerIterator(World); ManagerIterator; ++ManagerIterator)
	{
		CachedGridManager = *ManagerIterator;
		return CachedGridManager.Get();
	}

	return nullptr;
}

UTextBlock* UPuzzleStatusWidget::CreateTextBlock(const FString& Text, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TextBlock->SetText(FText::FromString(Text));
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	TextBlock->SetAutoWrapText(true);
	TextBlock->SetWrapTextAt(360.0f);

	FSlateFontInfo FontInfo = TextBlock->GetFont();
	FontInfo.Size = FontSize;
	TextBlock->SetFont(FontInfo);

	return TextBlock;
}

FString UPuzzleStatusWidget::GetMissionStateKorean(const AGridManager& GridManager) const
{
	switch (GridManager.GetMissionState())
	{
	case EPuzzleMissionState::WaitingForGoal:
		return GridManager.IsMissionStarted()
			? TEXT("\uACBD\uB85C \uACC4\uC0B0 \uB300\uAE30")
			: TEXT("\uC900\uBE44 \uC911");
	case EPuzzleMissionState::Moving:
		return TEXT("\uC774\uB3D9 \uC911");
	case EPuzzleMissionState::Cleared:
		return TEXT("\uAD6C\uC870 \uC644\uB8CC");
	case EPuzzleMissionState::Failed:
		return TEXT("\uACBD\uB85C \uC5C6\uC74C");
	default:
		return TEXT("\uC54C \uC218 \uC5C6\uC74C");
	}
}

void UPuzzleStatusWidget::HandleStartClicked()
{
	if (AGridManager* GridManager = GetGridManager())
	{
		GridManager->StartMission();
		Refresh();
	}
}

void UPuzzleStatusWidget::HandleResetClicked()
{
	if (AGridManager* GridManager = GetGridManager())
	{
		GridManager->ResetMission();
		Refresh();
	}
}
