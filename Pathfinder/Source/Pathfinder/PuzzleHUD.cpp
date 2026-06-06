// Copyright Epic Games, Inc. All Rights Reserved.

#include "PuzzleHUD.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GridManager.h"
#include "PuzzleStatusWidget.h"

APuzzleHUD::APuzzleHUD()
{
	StatusWidgetClass = UPuzzleStatusWidget::StaticClass();

	LeftMargin = 28.0f;
	TopMargin = 28.0f;
	LineHeight = 24.0f;
	TextScale = 1.05f;

	NormalTextColor = FColor(235, 240, 245);
	AccentTextColor = FColor(255, 210, 40);
	WarningTextColor = FColor(255, 90, 80);
}

void APuzzleHUD::BeginPlay()
{
	Super::BeginPlay();

	if (!StatusWidgetClass)
	{
		StatusWidgetClass = UPuzzleStatusWidget::StaticClass();
	}

	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return;
	}

	PlayerController->bShowMouseCursor = true;
	PlayerController->bEnableClickEvents = true;
	PlayerController->bEnableMouseOverEvents = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputMode);

	StatusWidget = CreateWidget<UPuzzleStatusWidget>(PlayerController, StatusWidgetClass);
	if (StatusWidget)
	{
		StatusWidget->AddToViewport(0);
		UE_LOG(LogTemp, Display, TEXT("PuzzleHUD: status widget added to viewport."));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("PuzzleHUD: failed to create status widget."));
	}
}

void APuzzleHUD::DrawHUD()
{
	Super::DrawHUD();

	if (StatusWidget)
	{
		return;
	}

	if (!Canvas)
	{
		return;
	}

	AGridManager* GridManager = GetGridManager();
	if (!GridManager)
	{
		float YPosition = TopMargin;
		DrawHudLine(TEXT("GridManager를 찾을 수 없음"), WarningTextColor, YPosition);
		return;
	}

	const FIntPoint StartIndex = GridManager->InitialDroneGridIndex;
	const FIntPoint GoalIndex = GridManager->GetActiveGoalGridIndex();
	const int32 CurrentObstacles = GridManager->GetCurrentObstacleCount();
	const int32 MaxObstacles = GridManager->MaxObstacleCount;
	const int32 PathSteps = GridManager->GetLastPathStepCount();

	float YPosition = TopMargin;

	DrawHudLine(TEXT("구조 드론 관제"), AccentTextColor, YPosition);
	DrawHudLine(FString::Printf(TEXT("임무 상태: %s"), *GetMissionStateText(*GridManager)), NormalTextColor, YPosition);

	if (GridManager->bLimitObstacleCount)
	{
		DrawHudLine(FString::Printf(TEXT("장애물: %d / %d"), CurrentObstacles, MaxObstacles), NormalTextColor, YPosition);
		DrawHudLine(FString::Printf(TEXT("남은 설치 수: %d"), GridManager->GetRemainingObstacleCount()), NormalTextColor, YPosition);
	}
	else
	{
		DrawHudLine(FString::Printf(TEXT("장애물: %d"), CurrentObstacles), NormalTextColor, YPosition);
	}

	DrawHudLine(FString::Printf(TEXT("경로 길이: %s"), PathSteps > 0 ? *FString::FromInt(PathSteps) : TEXT("-")), NormalTextColor, YPosition);
	DrawHudLine(FString::Printf(TEXT("출발점: (%d, %d)"), StartIndex.X, StartIndex.Y), NormalTextColor, YPosition);

	if (GridManager->HasActiveGoal())
	{
		DrawHudLine(FString::Printf(TEXT("목표점: (%d, %d)"), GoalIndex.X, GoalIndex.Y), AccentTextColor, YPosition);
	}
	else
	{
		DrawHudLine(TEXT("목표점: 미선택"), WarningTextColor, YPosition);
	}

	YPosition += LineHeight * 0.5f;
	DrawHudLine(TEXT("좌클릭: 장애물 설치/제거"), NormalTextColor, YPosition);
	DrawHudLine(TEXT("START 버튼: 드론 출발"), NormalTextColor, YPosition);
}

AGridManager* APuzzleHUD::GetGridManager()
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

void APuzzleHUD::DrawHudLine(const FString& Text, FColor Color, float& YPosition)
{
	if (!Canvas)
	{
		return;
	}

	DrawText(Text, Color, LeftMargin, YPosition, GEngine ? GEngine->GetSmallFont() : nullptr, TextScale, false);
	YPosition += LineHeight;
}

FString APuzzleHUD::GetMissionStateText(const AGridManager& GridManager) const
{
	switch (GridManager.GetMissionState())
	{
	case EPuzzleMissionState::WaitingForGoal:
		return GridManager.IsMissionStarted() ? TEXT("경로 계산 대기") : TEXT("준비 중");
	case EPuzzleMissionState::Moving:
		return TEXT("이동 중");
	case EPuzzleMissionState::Cleared:
		return TEXT("구조 완료");
	case EPuzzleMissionState::Failed:
		return TEXT("경로 없음");
	default:
		return TEXT("알 수 없음");
	}
}
