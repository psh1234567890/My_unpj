// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PuzzleStatusWidget.generated.h"

class AGridManager;
class UButton;
class UTextBlock;

/**
 * Korean mission panel with a real START button.
 *
 * The widget is built in C++ so the project does not need an extra Widget
 * Blueprint just to show the first playable UI.
 */
UCLASS()
class PATHFINDER_API UPuzzleStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<AGridManager> CachedGridManager;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MissionText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ObstacleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RemainingText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PathText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StartText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GoalText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StartButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ResetButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResetButtonText;

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleResetClicked();

	void BuildWidget();
	void Refresh();
	AGridManager* GetGridManager();
	UTextBlock* CreateTextBlock(const FString& Text, int32 FontSize, const FLinearColor& Color);
	FString GetMissionStateKorean(const AGridManager& GridManager) const;
};
