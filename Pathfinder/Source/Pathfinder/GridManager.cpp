// Copyright Epic Games, Inc. All Rights Reserved.

#include "GridManager.h"

#include "Algo/Reverse.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "RescueDrone.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

namespace
{
	/**
	 * A* keeps one record per grid cell.
	 *
	 * GCost: exact cost from the start cell to this cell.
	 * HCost: estimated cost from this cell to the goal cell.
	 * FCost: GCost + HCost, the value used to choose the next best cell.
	 */
	struct FAStarNodeRecord
	{
		int32 GCost = MAX_int32;
		int32 HCost = 0;
		bool bIsInOpenSet = false;
		bool bIsClosed = false;

		int32 GetFCost() const
		{
			return GCost == MAX_int32 ? MAX_int32 : GCost + HCost;
		}
	};
}

AGridManager::AGridManager()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	GridWidth = 16;
	GridHeight = 16;
	CellSize = 100.0f;

	bDrawPathMarkers = false;
	PathMarkerZOffset = 85.0f;
	PathMarkerScale = FVector(0.82f, 0.82f, 0.08f);
	InitialDroneGridIndex = FIntPoint(0, 0);
	bUseDroneLocationAsPathStart = true;
	bUseFixedGoal = true;
	FixedGoalGridIndex = FIntPoint(15, 15);
	MaxObstacleCount = 28;
	bLimitObstacleCount = true;
	MissionState = EPuzzleMissionState::WaitingForGoal;
	bMissionStarted = false;
	LabelZOffset = 18.0f;
	LabelWorldSize = 34.0f;
	StartLabelColor = FColor(80, 255, 120);
	GoalLabelColor = FColor(255, 210, 40);
	LastRequestedGoalIndex = FIntPoint::ZeroValue;
	bHasRequestedGoal = false;
	CurrentObstacleCount = 0;
	LastPathStepCount = 0;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		PathMarkerMesh = CubeMeshFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PathMaterialFinder(TEXT("/Game/Meshes/M_Path.M_Path"));
	if (PathMaterialFinder.Succeeded())
	{
		PathMarkerMaterial = PathMaterialFinder.Object;
	}

	ResizeGridStorage();
}

void AGridManager::BeginPlay()
{
	Super::BeginPlay();

	ResizeGridStorage();
	EnsureRescueDrone();
	UpdateEndpointLabels();
}

void AGridManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	ResizeGridStorage();
	UpdateEndpointLabels();
}

void AGridManager::InitializeGrid(int32 InGridWidth, int32 InGridHeight)
{
	GridWidth = FMath::Max(1, InGridWidth);
	GridHeight = FMath::Max(1, InGridHeight);

	const int32 CellCount = GetGridCellCount();

	WalkableGrid.Init(true, CellCount);
	CurrentObstacleCount = 0;
	LastPathStepCount = 0;
	bMissionStarted = false;
	bHasRequestedGoal = false;
	SetMissionState(EPuzzleMissionState::WaitingForGoal);

	TileActors.Empty();
	TileActors.SetNum(CellCount);
	UpdateEndpointLabels();
}

void AGridManager::RegisterTileActor(FIntPoint GridIndex, AActor* TileActor)
{
	ResizeGridStorage();

	if (!IsValidGridIndex(GridIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("RegisterTileActor failed: invalid grid index (%d, %d)."), GridIndex.X, GridIndex.Y);
		return;
	}

	TileActors[ToLinearIndex(GridIndex)] = TileActor;
}

AActor* AGridManager::GetTileActor(FIntPoint GridIndex) const
{
	if (!IsValidGridIndex(GridIndex))
	{
		return nullptr;
	}

	const int32 LinearIndex = ToLinearIndex(GridIndex);
	if (TileActors.IsValidIndex(LinearIndex) && TileActors[LinearIndex])
	{
		return TileActors[LinearIndex].Get();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AActor> ActorIterator(World); ActorIterator; ++ActorIterator)
	{
		AActor* CandidateActor = *ActorIterator;
		if (!CandidateActor)
		{
			continue;
		}

		const FStructProperty* GridIndexProperty =
			FindFProperty<FStructProperty>(CandidateActor->GetClass(), TEXT("MyGridIndex"));

		if (!GridIndexProperty || GridIndexProperty->Struct != TBaseStructure<FIntPoint>::Get())
		{
			continue;
		}

		const FIntPoint* CandidateGridIndex =
			GridIndexProperty->ContainerPtrToValuePtr<FIntPoint>(CandidateActor);

		if (CandidateGridIndex && *CandidateGridIndex == GridIndex)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("GetTileActor recovered tile (%d, %d) by scanning actors. Check BP_GridManager RegisterTileActor wiring."),
				GridIndex.X, GridIndex.Y);
			return CandidateActor;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("GetTileActor failed: no tile actor registered at (%d, %d)."), GridIndex.X, GridIndex.Y);
	return nullptr;
}

void AGridManager::SetTileWalkable(FIntPoint GridIndex, bool bNewWalkable)
{
	ResizeGridStorage();

	if (!IsValidGridIndex(GridIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("SetTileWalkable failed: invalid grid index (%d, %d)."), GridIndex.X, GridIndex.Y);
		return;
	}

	if (!CanChangeTileWalkable(GridIndex, bNewWalkable))
	{
		return;
	}

	const int32 LinearIndex = ToLinearIndex(GridIndex);
	const bool bWasWalkable = WalkableGrid[LinearIndex];
	if (bWasWalkable == bNewWalkable)
	{
		return;
	}

	WalkableGrid[LinearIndex] = bNewWalkable;
	CurrentObstacleCount += bNewWalkable ? -1 : 1;
	CurrentObstacleCount = FMath::Max(0, CurrentObstacleCount);
	ApplyTileVisualState(GridIndex, bNewWalkable ? 0 : 1);

	UE_LOG(LogTemp, Display,
		TEXT("SetTileWalkable: tile (%d, %d) is now %s."),
		GridIndex.X, GridIndex.Y, bNewWalkable ? TEXT("walkable") : TEXT("blocked"));

	RecalculatePathToLastGoal();
}

bool AGridManager::IsTileWalkable(FIntPoint GridIndex) const
{
	if (!IsValidGridIndex(GridIndex))
	{
		return false;
	}

	const int32 LinearIndex = ToLinearIndex(GridIndex);
	return WalkableGrid.IsValidIndex(LinearIndex) && WalkableGrid[LinearIndex];
}

bool AGridManager::IsValidGridIndex(FIntPoint GridIndex) const
{
	return GridIndex.X >= 0
		&& GridIndex.Y >= 0
		&& GridIndex.X < GridWidth
		&& GridIndex.Y < GridHeight;
}

TArray<FIntPoint> AGridManager::FindPath(FIntPoint StartIndex, FIntPoint GoalIndex)
{
	ResizeGridStorage();

	TArray<FIntPoint> EmptyPath;

	if (bUseFixedGoal)
	{
		GoalIndex = FixedGoalGridIndex;
	}

	if (bUseDroneLocationAsPathStart)
	{
		if (const ARescueDrone* RescueDrone = GetRescueDrone())
		{
			StartIndex = RescueDrone->GetCurrentGridIndex();
		}
	}

	if (!bMissionStarted)
	{
		LastRequestedGoalIndex = GoalIndex;
		bHasRequestedGoal = true;
		LastPathStepCount = 0;
		ClearDisplayedPath();
		StopRescueDrone();
		SetMissionState(EPuzzleMissionState::WaitingForGoal);
		UpdateEndpointLabels();
		UE_LOG(LogTemp, Display,
			TEXT("FindPath ignored: mission has not started yet. Press START to launch the rescue drone."));
		return EmptyPath;
	}

	if (!IsValidGridIndex(StartIndex) || !IsValidGridIndex(GoalIndex))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("FindPath failed: invalid start (%d, %d) or goal (%d, %d). Grid size is %d x %d."),
			StartIndex.X, StartIndex.Y, GoalIndex.X, GoalIndex.Y, GridWidth, GridHeight);
		LastPathStepCount = 0;
		ClearDisplayedPath();
		StopRescueDrone();
		SetMissionState(EPuzzleMissionState::Failed);
		return EmptyPath;
	}

	LastRequestedGoalIndex = GoalIndex;
	bHasRequestedGoal = true;
	UpdateEndpointLabels();

	const bool bStartWasBlocked = !IsTileWalkable(StartIndex);
	const bool bGoalWasBlocked = !IsTileWalkable(GoalIndex);

	if (bGoalWasBlocked)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("FindPath failed: goal tile (%d, %d) is blocked."),
			GoalIndex.X, GoalIndex.Y);
		LastPathStepCount = 0;
		ClearDisplayedPath();
		StopRescueDrone();
		SetMissionState(EPuzzleMissionState::Failed);
		return EmptyPath;
	}

	if (bStartWasBlocked)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("FindPath: start tile (%d, %d) is blocked, but it will be treated as passable because the drone is already there."),
			StartIndex.X, StartIndex.Y);
	}

	const int32 StartLinearIndex = ToLinearIndex(StartIndex);
	const int32 GoalLinearIndex = ToLinearIndex(GoalIndex);

	if (StartLinearIndex == GoalLinearIndex)
	{
		ClearDisplayedPath();
		DisplayPath({ StartIndex });
		LastPathStepCount = 0;
		SetMissionState(EPuzzleMissionState::Cleared);
		UE_LOG(LogTemp, Display, TEXT("FindPath succeeded: start and goal are the same cell (%d, %d)."), StartIndex.X, StartIndex.Y);
		return { StartIndex };
	}

	ClearDisplayedPath();

	const int32 CellCount = GetGridCellCount();

	// One score/parent record per cell. No manual new/delete is used.
	TArray<FAStarNodeRecord> NodeRecords;
	NodeRecords.SetNum(CellCount);

	// ParentIndices[Child] = Parent lets us rebuild the path after the goal is reached.
	TArray<int32> ParentIndices;
	ParentIndices.Init(INDEX_NONE, CellCount);

	// The open set contains discovered cells that may still lead to the best path.
	TArray<int32> OpenSet;

	NodeRecords[StartLinearIndex].GCost = 0;
	NodeRecords[StartLinearIndex].HCost = CalculateManhattanDistance(StartIndex, GoalIndex);
	NodeRecords[StartLinearIndex].bIsInOpenSet = true;
	OpenSet.Add(StartLinearIndex);

	// Manhattan Distance is correct here because movement is limited to 4 directions
	// and each move costs 1. If diagonal movement is added, change the heuristic too.
	const FIntPoint Directions[4] =
	{
		FIntPoint(1, 0),
		FIntPoint(-1, 0),
		FIntPoint(0, 1),
		FIntPoint(0, -1)
	};

	while (!OpenSet.IsEmpty())
	{
		// Select the open cell with the smallest F = G + H.
		// On ties, smaller H is preferred because it is closer to the goal.
		int32 BestOpenSetPosition = 0;
		for (int32 OpenSetPosition = 1; OpenSetPosition < OpenSet.Num(); ++OpenSetPosition)
		{
			const FAStarNodeRecord& Candidate = NodeRecords[OpenSet[OpenSetPosition]];
			const FAStarNodeRecord& CurrentBest = NodeRecords[OpenSet[BestOpenSetPosition]];

			const bool bHasLowerFCost = Candidate.GetFCost() < CurrentBest.GetFCost();
			const bool bTieBreaksCloserToGoal =
				Candidate.GetFCost() == CurrentBest.GetFCost()
				&& Candidate.HCost < CurrentBest.HCost;

			if (bHasLowerFCost || bTieBreaksCloserToGoal)
			{
				BestOpenSetPosition = OpenSetPosition;
			}
		}

		const int32 CurrentLinearIndex = OpenSet[BestOpenSetPosition];
		OpenSet.RemoveAtSwap(BestOpenSetPosition);

		FAStarNodeRecord& CurrentRecord = NodeRecords[CurrentLinearIndex];
		CurrentRecord.bIsInOpenSet = false;
		CurrentRecord.bIsClosed = true;

		if (CurrentLinearIndex == GoalLinearIndex)
		{
			TArray<FIntPoint> Path = ReconstructPath(ParentIndices, GoalLinearIndex);
			DisplayPath(Path);
			LastPathStepCount = FMath::Max(0, Path.Num() - 1);
			SetMissionState(EPuzzleMissionState::Moving);
			UE_LOG(LogTemp, Display,
				TEXT("FindPath succeeded: start (%d, %d), goal (%d, %d), path length %d."),
				StartIndex.X, StartIndex.Y, GoalIndex.X, GoalIndex.Y, Path.Num());
			return Path;
		}

		const FIntPoint CurrentGridIndex = ToGridIndex(CurrentLinearIndex);

		for (const FIntPoint& Direction : Directions)
		{
			const FIntPoint NeighborGridIndex(
				CurrentGridIndex.X + Direction.X,
				CurrentGridIndex.Y + Direction.Y);

			// Keep normal obstacles blocked. The start cell is allowed even if
			// it was blocked later, because the drone can already be standing there.
			const bool bIsStartCell = NeighborGridIndex == StartIndex;
			if (!bIsStartCell && !IsTileWalkable(NeighborGridIndex))
			{
				continue;
			}

			const int32 NeighborLinearIndex = ToLinearIndex(NeighborGridIndex);
			FAStarNodeRecord& NeighborRecord = NodeRecords[NeighborLinearIndex];

			if (NeighborRecord.bIsClosed)
			{
				continue;
			}

			const int32 TentativeGCost = CurrentRecord.GCost + 1;

			// First visit or a strictly better route to the same neighbor.
			if (!NeighborRecord.bIsInOpenSet || TentativeGCost < NeighborRecord.GCost)
			{
				ParentIndices[NeighborLinearIndex] = CurrentLinearIndex;
				NeighborRecord.GCost = TentativeGCost;
				NeighborRecord.HCost = CalculateManhattanDistance(NeighborGridIndex, GoalIndex);

				if (!NeighborRecord.bIsInOpenSet)
				{
					NeighborRecord.bIsInOpenSet = true;
					OpenSet.Add(NeighborLinearIndex);
				}
			}
		}
	}

	// All reachable cells were checked, but the goal was never reached.
	UE_LOG(LogTemp, Warning,
		TEXT("FindPath failed: no reachable path from (%d, %d) to (%d, %d)."),
		StartIndex.X, StartIndex.Y, GoalIndex.X, GoalIndex.Y);
	LastPathStepCount = 0;
	StopRescueDrone();
	SetMissionState(EPuzzleMissionState::Failed);
	return EmptyPath;
}

void AGridManager::ResizeGridStorage()
{
	GridWidth = FMath::Max(1, GridWidth);
	GridHeight = FMath::Max(1, GridHeight);

	const int32 CellCount = GetGridCellCount();

	const int32 OldWalkableCount = WalkableGrid.Num();
	WalkableGrid.SetNum(CellCount);

	for (int32 Index = OldWalkableCount; Index < CellCount; ++Index)
	{
		WalkableGrid[Index] = true;
	}

	TileActors.SetNum(CellCount);
}

void AGridManager::DisplayPath(const TArray<FIntPoint>& Path)
{
	LastDisplayedPath = Path;

	for (const FIntPoint& PathIndex : LastDisplayedPath)
	{
		ApplyTileVisualState(PathIndex, 2);
	}

	if (bDrawPathMarkers)
	{
		SpawnPathMarkerComponents(LastDisplayedPath);
	}

	SendPathToRescueDrone(LastDisplayedPath);
}

void AGridManager::ClearDisplayedPath()
{
	ClearPathMarkerComponents();

	for (const FIntPoint& PathIndex : LastDisplayedPath)
	{
		if (IsValidGridIndex(PathIndex))
		{
			ApplyTileVisualState(PathIndex, IsTileWalkable(PathIndex) ? 0 : 1);
		}
	}

	LastDisplayedPath.Empty();
}

void AGridManager::ApplyTileVisualState(FIntPoint GridIndex, int32 StateIndex) const
{
	AActor* TileActor = GetTileActor(GridIndex);
	if (!TileActor)
	{
		return;
	}

	if (FIntProperty* CurrentStateProperty = FindFProperty<FIntProperty>(TileActor->GetClass(), TEXT("CurrentState")))
	{
		CurrentStateProperty->SetPropertyValue_InContainer(TileActor, StateIndex);
	}

	UMaterialInterface* Material = GetMaterialForVisualState(StateIndex);
	if (!Material)
	{
		UE_LOG(LogTemp, Warning, TEXT("ApplyTileVisualState failed: no material for state %d."), StateIndex);
		return;
	}

	TArray<UPrimitiveComponent*> PrimitiveComponents;
	TileActor->GetComponents<UPrimitiveComponent>(PrimitiveComponents);

	bool bAppliedMaterial = false;
	for (UPrimitiveComponent* PrimitiveComponent : PrimitiveComponents)
	{
		if (!PrimitiveComponent)
		{
			continue;
		}

		const int32 MaterialCount = FMath::Max(1, PrimitiveComponent->GetNumMaterials());
		for (int32 MaterialIndex = 0; MaterialIndex < MaterialCount; ++MaterialIndex)
		{
			PrimitiveComponent->SetMaterial(MaterialIndex, Material);
		}
		bAppliedMaterial = true;
	}

	if (!bAppliedMaterial)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("ApplyTileVisualState failed: tile (%d, %d) has no primitive component to receive material %s."),
			GridIndex.X, GridIndex.Y, *Material->GetName());
	}
}

UMaterialInterface* AGridManager::GetMaterialForVisualState(int32 StateIndex) const
{
	switch (StateIndex)
	{
	case 0:
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Meshes/M_Normal.M_Normal"));
	case 1:
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Meshes/M_Obstacle.M_Obstacle"));
	case 2:
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Meshes/M_Path.M_Path"));
	default:
		return nullptr;
	}
}

UStaticMesh* AGridManager::GetPathMarkerMesh() const
{
	if (PathMarkerMesh)
	{
		return PathMarkerMesh;
	}

	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}

UMaterialInterface* AGridManager::GetPathMarkerMaterial() const
{
	if (PathMarkerMaterial)
	{
		return PathMarkerMaterial;
	}

	return GetMaterialForVisualState(2);
}

FVector AGridManager::GetPathMarkerLocation(FIntPoint GridIndex) const
{
	return GetTileWorldLocation(GridIndex, PathMarkerZOffset);
}

void AGridManager::ClearPathMarkerComponents()
{
	for (UStaticMeshComponent* PathMarkerComponent : PathMarkerComponents)
	{
		if (PathMarkerComponent)
		{
			PathMarkerComponent->DestroyComponent();
		}
	}

	PathMarkerComponents.Empty();
}

void AGridManager::SpawnPathMarkerComponents(const TArray<FIntPoint>& Path)
{
	if (!bDrawPathMarkers || Path.IsEmpty())
	{
		return;
	}

	UWorld* World = GetWorld();
	UStaticMesh* MarkerMesh = GetPathMarkerMesh();
	UMaterialInterface* MarkerMaterial = GetPathMarkerMaterial();

	if (!World || !MarkerMesh || !MarkerMaterial)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("SpawnPathMarkerComponents failed: World=%s Mesh=%s Material=%s"),
			World ? TEXT("valid") : TEXT("null"),
			MarkerMesh ? *MarkerMesh->GetName() : TEXT("null"),
			MarkerMaterial ? *MarkerMaterial->GetName() : TEXT("null"));
		return;
	}

	for (const FIntPoint& PathIndex : Path)
	{
		const FName ComponentName = MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("PathMarker"));
		UStaticMeshComponent* PathMarkerComponent = NewObject<UStaticMeshComponent>(this, ComponentName);
		if (!PathMarkerComponent)
		{
			continue;
		}

		PathMarkerComponent->SetStaticMesh(MarkerMesh);
		PathMarkerComponent->SetMaterial(0, MarkerMaterial);
		PathMarkerComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PathMarkerComponent->SetGenerateOverlapEvents(false);
		PathMarkerComponent->SetCanEverAffectNavigation(false);
		PathMarkerComponent->SetCastShadow(false);
		PathMarkerComponent->SetWorldLocation(GetPathMarkerLocation(PathIndex));
		PathMarkerComponent->SetWorldScale3D(PathMarkerScale);
		PathMarkerComponent->SetVisibility(true, true);

		AddInstanceComponent(PathMarkerComponent);
		PathMarkerComponent->RegisterComponentWithWorld(World);

		if (RootComponent)
		{
			PathMarkerComponent->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
			PathMarkerComponent->SetWorldLocation(GetPathMarkerLocation(PathIndex));
		}

		PathMarkerComponents.Add(PathMarkerComponent);
	}

	UE_LOG(LogTemp, Display,
		TEXT("SpawnPathMarkerComponents: spawned %d visible path markers with material %s."),
		PathMarkerComponents.Num(), *MarkerMaterial->GetName());
}

ARescueDrone* AGridManager::GetRescueDrone() const
{
	if (ManagedRescueDrone)
	{
		return ManagedRescueDrone.Get();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ARescueDrone> DroneIterator(World); DroneIterator; ++DroneIterator)
	{
		return *DroneIterator;
	}

	return nullptr;
}

ARescueDrone* AGridManager::EnsureRescueDrone()
{
	if (ARescueDrone* ExistingDrone = GetRescueDrone())
	{
		const bool bNeedsInitialPlacement = ManagedRescueDrone.Get() != ExistingDrone;
		ManagedRescueDrone = ExistingDrone;
		ManagedRescueDrone->SetGridManager(this);

		if (bNeedsInitialPlacement)
		{
			ManagedRescueDrone->SetCurrentGridIndex(InitialDroneGridIndex);
			ManagedRescueDrone->SetActorLocation(GetTileWorldLocation(InitialDroneGridIndex, ManagedRescueDrone->FlightHeightOffset));
		}

		return ManagedRescueDrone.Get();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UClass* ClassToSpawn = RescueDroneClass ? RescueDroneClass.Get() : ARescueDrone::StaticClass();
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ARescueDrone* SpawnedDrone = World->SpawnActor<ARescueDrone>(
		ClassToSpawn,
		GetTileWorldLocation(InitialDroneGridIndex, 170.0f),
		FRotator::ZeroRotator,
		SpawnParameters);

	if (SpawnedDrone)
	{
		ManagedRescueDrone = SpawnedDrone;
		ManagedRescueDrone->SetGridManager(this);
		ManagedRescueDrone->SetCurrentGridIndex(InitialDroneGridIndex);
		ManagedRescueDrone->SetActorLocation(GetTileWorldLocation(InitialDroneGridIndex, ManagedRescueDrone->FlightHeightOffset));

		UE_LOG(LogTemp, Display,
			TEXT("GridManager spawned RescueDrone at tile (%d, %d)."),
			InitialDroneGridIndex.X, InitialDroneGridIndex.Y);
	}

	return SpawnedDrone;
}

FVector AGridManager::GetTileWorldLocation(FIntPoint GridIndex, float ZOffset) const
{
	if (const AActor* TileActor = GetTileActor(GridIndex))
	{
		return TileActor->GetActorLocation() + FVector(0.0f, 0.0f, ZOffset);
	}

	return FVector(
		static_cast<float>(GridIndex.X) * CellSize,
		static_cast<float>(GridIndex.Y) * CellSize,
		ZOffset);
}

void AGridManager::SendPathToRescueDrone(const TArray<FIntPoint>& Path)
{
	if (Path.IsEmpty())
	{
		return;
	}

	ARescueDrone* RescueDrone = EnsureRescueDrone();
	if (!RescueDrone)
	{
		UE_LOG(LogTemp, Warning, TEXT("SendPathToRescueDrone failed: no RescueDrone available."));
		return;
	}

	RescueDrone->FollowPath(Path, this);
}

void AGridManager::StopRescueDrone()
{
	if (ARescueDrone* RescueDrone = GetRescueDrone())
	{
		RescueDrone->StopFollowingPath();
	}
}

void AGridManager::RecalculatePathToLastGoal()
{
	if (!bMissionStarted || MissionState == EPuzzleMissionState::Cleared)
	{
		return;
	}

	if (!HasActiveGoal())
	{
		return;
	}

	const FIntPoint GoalIndex = GetActiveGoalGridIndex();
	if (!IsValidGridIndex(GoalIndex))
	{
		LastPathStepCount = 0;
		ClearDisplayedPath();
		StopRescueDrone();
		return;
	}

	FindPath(InitialDroneGridIndex, GoalIndex);
}

bool AGridManager::CanChangeTileWalkable(FIntPoint GridIndex, bool bNewWalkable) const
{
	if (bNewWalkable)
	{
		return true;
	}

	if (IsProtectedGridIndex(GridIndex))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("SetTileWalkable blocked: tile (%d, %d) is protected as start, goal, or drone position."),
			GridIndex.X, GridIndex.Y);
		return false;
	}

	if (bLimitObstacleCount && CurrentObstacleCount >= MaxObstacleCount)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("SetTileWalkable blocked: obstacle limit reached (%d/%d)."),
			CurrentObstacleCount, MaxObstacleCount);
		return false;
	}

	return true;
}

bool AGridManager::IsProtectedGridIndex(FIntPoint GridIndex) const
{
	if (GridIndex == InitialDroneGridIndex)
	{
		return true;
	}

	if (bHasRequestedGoal && GridIndex == LastRequestedGoalIndex)
	{
		return true;
	}

	if (bUseFixedGoal && GridIndex == FixedGoalGridIndex)
	{
		return true;
	}

	if (const ARescueDrone* RescueDrone = GetRescueDrone())
	{
		if (GridIndex == RescueDrone->GetCurrentGridIndex())
		{
			return true;
		}
	}

	return false;
}

void AGridManager::SetMissionState(EPuzzleMissionState NewState)
{
	if (MissionState == NewState)
	{
		return;
	}

	MissionState = NewState;

	const TCHAR* StateText = TEXT("Unknown");
	switch (MissionState)
	{
	case EPuzzleMissionState::WaitingForGoal:
		StateText = TEXT("WaitingForGoal");
		break;
	case EPuzzleMissionState::Moving:
		StateText = TEXT("Moving");
		break;
	case EPuzzleMissionState::Cleared:
		StateText = TEXT("Cleared");
		break;
	case EPuzzleMissionState::Failed:
		StateText = TEXT("Failed");
		break;
	default:
		break;
	}

	UE_LOG(LogTemp, Display, TEXT("Mission state changed: %s"), StateText);
}

UTextRenderComponent* AGridManager::EnsureLabelComponent(TObjectPtr<UTextRenderComponent>& LabelComponent, FName ComponentName)
{
	if (LabelComponent)
	{
		return LabelComponent.Get();
	}

	UTextRenderComponent* NewLabel = NewObject<UTextRenderComponent>(this, ComponentName);
	if (!NewLabel)
	{
		return nullptr;
	}

	NewLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NewLabel->SetGenerateOverlapEvents(false);
	NewLabel->SetCanEverAffectNavigation(false);
	NewLabel->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	NewLabel->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
	NewLabel->SetWorldSize(LabelWorldSize);
	NewLabel->SetVisibility(true, true);

	AddInstanceComponent(NewLabel);

	if (UWorld* World = GetWorld())
	{
		NewLabel->RegisterComponentWithWorld(World);
	}

	if (RootComponent)
	{
		NewLabel->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
	}

	LabelComponent = NewLabel;
	return LabelComponent.Get();
}

void AGridManager::UpdateEndpointLabels()
{
	UTextRenderComponent* StartLabel = EnsureLabelComponent(StartLabelComponent, TEXT("StartLabel"));
	if (StartLabel)
	{
		StartLabel->SetText(FText::FromString(TEXT("START")));
		StartLabel->SetTextRenderColor(StartLabelColor);
		StartLabel->SetWorldSize(LabelWorldSize);
		StartLabel->SetWorldLocation(GetTileWorldLocation(InitialDroneGridIndex, LabelZOffset));
		StartLabel->SetWorldRotation(FRotator(70.0f, 0.0f, 0.0f));
		StartLabel->SetVisibility(true, true);
	}

	UTextRenderComponent* GoalLabel = EnsureLabelComponent(GoalLabelComponent, TEXT("GoalLabel"));
	if (GoalLabel)
	{
		const FIntPoint GoalIndex = GetActiveGoalGridIndex();
		GoalLabel->SetText(FText::FromString(TEXT("GOAL")));
		GoalLabel->SetTextRenderColor(GoalLabelColor);
		GoalLabel->SetWorldSize(LabelWorldSize);
		GoalLabel->SetWorldLocation(GetTileWorldLocation(GoalIndex, LabelZOffset));
		GoalLabel->SetWorldRotation(FRotator(70.0f, 0.0f, 0.0f));
		GoalLabel->SetVisibility(HasActiveGoal(), true);
	}
}

int32 AGridManager::GetCurrentObstacleCount() const
{
	return CurrentObstacleCount;
}

int32 AGridManager::GetRemainingObstacleCount() const
{
	if (!bLimitObstacleCount)
	{
		return MAX_int32;
	}

	return FMath::Max(0, MaxObstacleCount - CurrentObstacleCount);
}

EPuzzleMissionState AGridManager::GetMissionState() const
{
	return MissionState;
}

FIntPoint AGridManager::GetActiveGoalGridIndex() const
{
	return bUseFixedGoal ? FixedGoalGridIndex : LastRequestedGoalIndex;
}

bool AGridManager::HasActiveGoal() const
{
	return bUseFixedGoal || bHasRequestedGoal;
}

int32 AGridManager::GetLastPathStepCount() const
{
	return LastPathStepCount;
}

bool AGridManager::IsMissionStarted() const
{
	return bMissionStarted;
}

TArray<FIntPoint> AGridManager::StartMission()
{
	bMissionStarted = true;

	if (bUseFixedGoal)
	{
		LastRequestedGoalIndex = FixedGoalGridIndex;
		bHasRequestedGoal = true;
	}

	SetMissionState(EPuzzleMissionState::WaitingForGoal);
	UpdateEndpointLabels();

	UE_LOG(LogTemp, Display, TEXT("Mission started by START button."));
	return FindPathToActiveGoal();
}

TArray<FIntPoint> AGridManager::FindPathToActiveGoal()
{
	if (!bMissionStarted)
	{
		LastPathStepCount = 0;
		ClearDisplayedPath();
		StopRescueDrone();
		SetMissionState(EPuzzleMissionState::WaitingForGoal);
		UpdateEndpointLabels();
		return {};
	}

	if (!HasActiveGoal())
	{
		LastPathStepCount = 0;
		ClearDisplayedPath();
		StopRescueDrone();
		SetMissionState(EPuzzleMissionState::WaitingForGoal);
		return {};
	}

	return FindPath(InitialDroneGridIndex, GetActiveGoalGridIndex());
}

void AGridManager::ResetMission()
{
	ClearDisplayedPath();
	StopRescueDrone();
	ResizeGridStorage();

	for (int32 Index = 0; Index < WalkableGrid.Num(); ++Index)
	{
		WalkableGrid[Index] = true;
	}

	CurrentObstacleCount = 0;
	LastPathStepCount = 0;
	bMissionStarted = false;
	LastRequestedGoalIndex = bUseFixedGoal ? FixedGoalGridIndex : FIntPoint::ZeroValue;
	bHasRequestedGoal = false;
	SetMissionState(EPuzzleMissionState::WaitingForGoal);

	if (ARescueDrone* RescueDrone = EnsureRescueDrone())
	{
		RescueDrone->SetCurrentGridIndex(InitialDroneGridIndex);
		RescueDrone->SetActorLocation(GetTileWorldLocation(InitialDroneGridIndex, RescueDrone->FlightHeightOffset));
	}

	for (int32 LinearIndex = 0; LinearIndex < TileActors.Num(); ++LinearIndex)
	{
		ApplyTileVisualState(ToGridIndex(LinearIndex), 0);
	}

	UpdateEndpointLabels();
}

void AGridManager::NotifyDroneReachedGridIndex(FIntPoint GridIndex)
{
	if (HasActiveGoal() && GridIndex == GetActiveGoalGridIndex())
	{
		SetMissionState(EPuzzleMissionState::Cleared);
		UE_LOG(LogTemp, Display,
			TEXT("Mission Clear: rescue drone reached goal tile (%d, %d)."),
			GridIndex.X, GridIndex.Y);
	}
}

int32 AGridManager::GetGridCellCount() const
{
	return GridWidth * GridHeight;
}

int32 AGridManager::ToLinearIndex(FIntPoint GridIndex) const
{
	return GridIndex.Y * GridWidth + GridIndex.X;
}

FIntPoint AGridManager::ToGridIndex(int32 LinearIndex) const
{
	return FIntPoint(LinearIndex % GridWidth, LinearIndex / GridWidth);
}

int32 AGridManager::CalculateManhattanDistance(FIntPoint From, FIntPoint To) const
{
	return FMath::Abs(From.X - To.X) + FMath::Abs(From.Y - To.Y);
}

TArray<FIntPoint> AGridManager::ReconstructPath(const TArray<int32>& ParentIndices, int32 GoalLinearIndex) const
{
	TArray<FIntPoint> Path;

	for (int32 CurrentLinearIndex = GoalLinearIndex;
		CurrentLinearIndex != INDEX_NONE;
		CurrentLinearIndex = ParentIndices[CurrentLinearIndex])
	{
		Path.Add(ToGridIndex(CurrentLinearIndex));
	}

	Algo::Reverse(Path);
	return Path;
}
