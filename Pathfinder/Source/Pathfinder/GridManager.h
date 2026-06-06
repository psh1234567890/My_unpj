// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GridManager.generated.h"

UENUM(BlueprintType)
enum class EPuzzleMissionState : uint8
{
	WaitingForGoal UMETA(DisplayName = "Waiting For Goal"),
	Moving UMETA(DisplayName = "Moving"),
	Cleared UMETA(DisplayName = "Cleared"),
	Failed UMETA(DisplayName = "Failed")
};

/**
 * 2D grid controller that owns the pathfinding data used by A*.
 *
 * Grid coordinates are represented as FIntPoint:
 *   X = column, Y = row
 *
 * Internally, the 2D grid is stored as a 1D row-major array:
 *   LinearIndex = Y * GridWidth + X
 */
UCLASS()
class PATHFINDER_API AGridManager : public AActor
{
	GENERATED_BODY()

public:
	AGridManager();

	/** Number of columns in the grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grid", meta = (ClampMin = "1"))
	int32 GridWidth;

	/** Number of rows in the grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grid", meta = (ClampMin = "1"))
	int32 GridHeight;

	/** Distance between two neighboring grid cells in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grid", meta = (ClampMin = "1.0"))
	float CellSize;

	/** Optional debug overlay. When false, the path is shown only by changing tile materials. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pathfinding|Visual")
	bool bDrawPathMarkers;

	/** Height added above each tile center when placing the blue path marker mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pathfinding|Visual")
	float PathMarkerZOffset;

	/** World scale used for the path marker cube. The engine cube is 100 cm before scaling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pathfinding|Visual")
	FVector PathMarkerScale;

	/** Mesh used by the explicit blue path marker. Defaults to the engine cube. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pathfinding|Visual")
	TObjectPtr<class UStaticMesh> PathMarkerMesh;

	/** Material used by the explicit blue path marker. Defaults to /Game/Meshes/M_Path. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pathfinding|Visual")
	TObjectPtr<class UMaterialInterface> PathMarkerMaterial;

	/** Spawn this drone class automatically if the level does not already contain one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone")
	TSubclassOf<class ARescueDrone> RescueDroneClass;

	/** Initial tile used when the manager creates the rescue drone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone")
	FIntPoint InitialDroneGridIndex;

	/** When true, pathfinding starts from the drone's current tile instead of the input StartIndex. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone")
	bool bUseDroneLocationAsPathStart;

	/** When true, all path requests use FixedGoalGridIndex instead of the clicked goal tile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules")
	bool bUseFixedGoal;

	/** Fixed rescue target used by the puzzle mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules")
	FIntPoint FixedGoalGridIndex;

	/** Maximum number of blocked tiles the player may place. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules", meta = (ClampMin = "0"))
	int32 MaxObstacleCount;

	/** When true, SetTileWalkable refuses new obstacles after MaxObstacleCount is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules")
	bool bLimitObstacleCount;

	/** Current mission state for Blueprint UI or reports. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Puzzle Rules")
	EPuzzleMissionState MissionState;

	/** True after the player presses START. Before this, obstacle edits only prepare the board. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Puzzle Rules")
	bool bMissionStarted;

	/** Height above tile centers used by START/GOAL text labels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules|Labels")
	float LabelZOffset;

	/** Text size for START/GOAL labels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules|Labels", meta = (ClampMin = "1.0"))
	float LabelWorldSize;

	/** Color of the START text label. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules|Labels")
	FColor StartLabelColor;

	/** Color of the GOAL text label. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle Rules|Labels")
	FColor GoalLabelColor;

	/**
	 * Rebuilds the grid data and marks every cell walkable.
	 * Call this from Blueprint when creating a new board size.
	 */
	UFUNCTION(BlueprintCallable, Category = "Grid")
	void InitializeGrid(int32 InGridWidth, int32 InGridHeight);

	/** Stores the visual tile actor that belongs to a grid cell. */
	UFUNCTION(BlueprintCallable, Category = "Grid|Tiles")
	void RegisterTileActor(FIntPoint GridIndex, AActor* TileActor);

	/** Returns the tile actor registered at the given grid cell, if any. */
	UFUNCTION(BlueprintPure, Category = "Grid|Tiles")
	AActor* GetTileActor(FIntPoint GridIndex) const;

	/** Changes whether a cell can be used by the pathfinder. */
	UFUNCTION(BlueprintCallable, Category = "Grid")
	void SetTileWalkable(FIntPoint GridIndex, bool bNewWalkable);

	/** Returns true only when the cell is inside the grid and not blocked. */
	UFUNCTION(BlueprintPure, Category = "Grid")
	bool IsTileWalkable(FIntPoint GridIndex) const;

	/** Returns true when X/Y is inside the current grid bounds. */
	UFUNCTION(BlueprintPure, Category = "Grid")
	bool IsValidGridIndex(FIntPoint GridIndex) const;

	/**
	 * Finds the shortest path from StartIndex to GoalIndex using A*.
	 *
	 * Returns an ordered list of grid coordinates from start to goal.
	 * If the input is invalid or no path exists, returns an empty array.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pathfinding")
	TArray<FIntPoint> FindPath(FIntPoint StartIndex, FIntPoint GoalIndex);

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	int32 GetCurrentObstacleCount() const;

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	int32 GetRemainingObstacleCount() const;

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	EPuzzleMissionState GetMissionState() const;

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	FIntPoint GetActiveGoalGridIndex() const;

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	bool HasActiveGoal() const;

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	int32 GetLastPathStepCount() const;

	UFUNCTION(BlueprintPure, Category = "Puzzle Rules")
	bool IsMissionStarted() const;

	UFUNCTION(BlueprintCallable, Category = "Puzzle Rules")
	TArray<FIntPoint> StartMission();

	UFUNCTION(BlueprintCallable, Category = "Puzzle Rules")
	TArray<FIntPoint> FindPathToActiveGoal();

	UFUNCTION(BlueprintCallable, Category = "Puzzle Rules")
	void ResetMission();

	UFUNCTION(BlueprintCallable, Category = "Puzzle Rules")
	void NotifyDroneReachedGridIndex(FIntPoint GridIndex);

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	/**
	 * True = passable, false = obstacle.
	 * Stored as UPROPERTY so Unreal owns the memory and the data is visible to reflection.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Grid", meta = (AllowPrivateAccess = "true"))
	TArray<bool> WalkableGrid;

	/**
	 * GC-safe references to spawned/placed tile actors.
	 *
	 * This stays typed as AActor so AGridManager can compile before AGridTile is created.
	 * After AGridTile exists, this can be narrowed to TObjectPtr<AGridTile>.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Grid|Tiles", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<AActor>> TileActors;

	UPROPERTY(Transient)
	TArray<FIntPoint> LastDisplayedPath;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UStaticMeshComponent>> PathMarkerComponents;

	UPROPERTY(Transient)
	TObjectPtr<class ARescueDrone> ManagedRescueDrone;

	UPROPERTY(Transient)
	FIntPoint LastRequestedGoalIndex;

	UPROPERTY(Transient)
	bool bHasRequestedGoal;

	UPROPERTY(Transient)
	int32 CurrentObstacleCount;

	UPROPERTY(Transient)
	int32 LastPathStepCount;

	UPROPERTY(Transient)
	TObjectPtr<class UTextRenderComponent> StartLabelComponent;

	UPROPERTY(Transient)
	TObjectPtr<class UTextRenderComponent> GoalLabelComponent;

	void ResizeGridStorage();
	void DisplayPath(const TArray<FIntPoint>& Path);
	void ClearDisplayedPath();
	void ApplyTileVisualState(FIntPoint GridIndex, int32 StateIndex) const;
	class UMaterialInterface* GetMaterialForVisualState(int32 StateIndex) const;
	class UStaticMesh* GetPathMarkerMesh() const;
	class UMaterialInterface* GetPathMarkerMaterial() const;
	FVector GetPathMarkerLocation(FIntPoint GridIndex) const;
	void ClearPathMarkerComponents();
	void SpawnPathMarkerComponents(const TArray<FIntPoint>& Path);
	class ARescueDrone* GetRescueDrone() const;
	class ARescueDrone* EnsureRescueDrone();
	FVector GetTileWorldLocation(FIntPoint GridIndex, float ZOffset) const;
	void SendPathToRescueDrone(const TArray<FIntPoint>& Path);
	void StopRescueDrone();
	void RecalculatePathToLastGoal();
	bool CanChangeTileWalkable(FIntPoint GridIndex, bool bNewWalkable) const;
	bool IsProtectedGridIndex(FIntPoint GridIndex) const;
	void SetMissionState(EPuzzleMissionState NewState);
	void UpdateEndpointLabels();
	class UTextRenderComponent* EnsureLabelComponent(TObjectPtr<class UTextRenderComponent>& LabelComponent, FName ComponentName);

	int32 GetGridCellCount() const;
	int32 ToLinearIndex(FIntPoint GridIndex) const;
	FIntPoint ToGridIndex(int32 LinearIndex) const;
	int32 CalculateManhattanDistance(FIntPoint From, FIntPoint To) const;
	TArray<FIntPoint> ReconstructPath(const TArray<int32>& ParentIndices, int32 GoalLinearIndex) const;
};
