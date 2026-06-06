// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PuzzleHUD.generated.h"

class AGridManager;
class UPuzzleStatusWidget;

/**
 * Gameplay HUD that owns the Korean mission panel widget.
 */
UCLASS()
class PATHFINDER_API APuzzleHUD : public AHUD
{
	GENERATED_BODY()

public:
	APuzzleHUD();

	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UPuzzleStatusWidget> StatusWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	float LeftMargin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	float TopMargin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	float LineHeight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	float TextScale;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FColor NormalTextColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FColor AccentTextColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FColor WarningTextColor;

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<AGridManager> CachedGridManager;

	UPROPERTY(Transient)
	TObjectPtr<UPuzzleStatusWidget> StatusWidget;

	AGridManager* GetGridManager();
	void DrawHudLine(const FString& Text, FColor Color, float& YPosition);
	FString GetMissionStateText(const AGridManager& GridManager) const;
};
