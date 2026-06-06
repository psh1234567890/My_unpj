// Copyright Epic Games, Inc. All Rights Reserved.

#include "RescueDrone.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GridManager.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ARescueDrone::ARescueDrone()
{
	PrimaryActorTick.bCanEverTick = true;

	DroneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DroneRoot"));
	RootComponent = DroneRoot;

	ImportedDroneMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImportedDroneMesh"));
	ImportedDroneMeshComponent->SetupAttachment(DroneRoot);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	BodyMesh->SetupAttachment(DroneRoot);
	BodyMesh->SetRelativeScale3D(FVector(0.65f, 0.45f, 0.22f));

	ArmXMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmX"));
	ArmXMesh->SetupAttachment(DroneRoot);
	ArmXMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
	ArmXMesh->SetRelativeScale3D(FVector(1.7f, 0.08f, 0.05f));

	ArmYMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmY"));
	ArmYMesh->SetupAttachment(DroneRoot);
	ArmYMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
	ArmYMesh->SetRelativeScale3D(FVector(0.08f, 1.7f, 0.05f));

	CameraMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Camera"));
	CameraMesh->SetupAttachment(DroneRoot);
	CameraMesh->SetRelativeLocation(FVector(42.0f, 0.0f, -22.0f));
	CameraMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.14f));

	RescueLightMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RescueLight"));
	RescueLightMesh->SetupAttachment(DroneRoot);
	RescueLightMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 28.0f));
	RescueLightMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.12f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ImportedDroneMeshFinder(TEXT("/Game/Meshes/Drone/SM_RescueDrone.SM_RescueDrone"));

	if (ImportedDroneMeshFinder.Succeeded())
	{
		ImportedDroneMesh = ImportedDroneMeshFinder.Object;
		ImportedDroneMeshComponent->SetStaticMesh(ImportedDroneMesh);
	}

	if (CubeMeshFinder.Succeeded())
	{
		BodyMesh->SetStaticMesh(CubeMeshFinder.Object);
		ArmXMesh->SetStaticMesh(CubeMeshFinder.Object);
		ArmYMesh->SetStaticMesh(CubeMeshFinder.Object);
	}

	if (SphereMeshFinder.Succeeded())
	{
		CameraMesh->SetStaticMesh(SphereMeshFinder.Object);
		RescueLightMesh->SetStaticMesh(SphereMeshFinder.Object);
	}

	const FVector PropellerLocations[4] =
	{
		FVector(82.0f, 82.0f, 20.0f),
		FVector(82.0f, -82.0f, 20.0f),
		FVector(-82.0f, 82.0f, 20.0f),
		FVector(-82.0f, -82.0f, 20.0f)
	};

	for (int32 PropellerIndex = 0; PropellerIndex < 4; ++PropellerIndex)
	{
		const FName ComponentName = *FString::Printf(TEXT("Propeller_%d"), PropellerIndex);
		UStaticMeshComponent* PropellerMesh = CreateDefaultSubobject<UStaticMeshComponent>(ComponentName);
		PropellerMesh->SetupAttachment(DroneRoot);
		PropellerMesh->SetRelativeLocation(PropellerLocations[PropellerIndex]);
		PropellerMesh->SetRelativeScale3D(FVector(0.36f, 0.36f, 0.035f));

		if (CylinderMeshFinder.Succeeded())
		{
			PropellerMesh->SetStaticMesh(CylinderMeshFinder.Object);
		}

		PropellerMeshes.Add(PropellerMesh);
	}

	UMaterialInterface* BodyMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Meshes/M_Normal.M_Normal"));
	UMaterialInterface* AccentMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Meshes/M_Path.M_Path"));

	if (BodyMaterial)
	{
		BodyMesh->SetMaterial(0, BodyMaterial);
		ArmXMesh->SetMaterial(0, BodyMaterial);
		ArmYMesh->SetMaterial(0, BodyMaterial);
		CameraMesh->SetMaterial(0, BodyMaterial);
		for (UStaticMeshComponent* PropellerMesh : PropellerMeshes)
		{
			PropellerMesh->SetMaterial(0, BodyMaterial);
		}
	}

	if (AccentMaterial)
	{
		RescueLightMesh->SetMaterial(0, AccentMaterial);
	}

	ConfigureVisualComponent(BodyMesh);
	ConfigureVisualComponent(ImportedDroneMeshComponent);
	ConfigureVisualComponent(ArmXMesh);
	ConfigureVisualComponent(ArmYMesh);
	ConfigureVisualComponent(CameraMesh);
	ConfigureVisualComponent(RescueLightMesh);
	for (UStaticMeshComponent* PropellerMesh : PropellerMeshes)
	{
		ConfigureVisualComponent(PropellerMesh);
	}

	MovementSpeed = 220.0f;
	AcceptanceRadius = 8.0f;
	FlightHeightOffset = 170.0f;
	PropellerSpinSpeed = 1440.0f;
	ImportedDroneMeshRelativeLocation = FVector::ZeroVector;
	ImportedDroneMeshRelativeRotation = FRotator::ZeroRotator;
	ImportedDroneMeshRelativeScale = FVector::OneVector;
	bShowFallbackPropellersWithImportedMesh = true;

	CurrentPathPointIndex = 0;
	CurrentGridIndex = FIntPoint(0, 0);
	bFollowingPath = false;

	ApplyDroneVisualMode();
}

void ARescueDrone::BeginPlay()
{
	Super::BeginPlay();

	ApplyDroneVisualMode();
}

void ARescueDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	RotatePropellers(DeltaSeconds);
	MoveAlongPath(DeltaSeconds);
}

void ARescueDrone::FollowPath(const TArray<FIntPoint>& NewPath, AGridManager* InGridManager)
{
	SetGridManager(InGridManager);
	CurrentPath = NewPath;
	CurrentPathPointIndex = CurrentPath.Num() > 1 ? 1 : 0;
	bFollowingPath = CurrentPath.IsValidIndex(CurrentPathPointIndex);

	if (CurrentPath.Num() > 0)
	{
		CurrentGridIndex = CurrentPath[0];
	}

	UE_LOG(LogTemp, Display,
		TEXT("RescueDrone FollowPath: received %d path points. Moving=%s"),
		CurrentPath.Num(), bFollowingPath ? TEXT("true") : TEXT("false"));
}

void ARescueDrone::StopFollowingPath()
{
	CurrentPath.Empty();
	CurrentPathPointIndex = 0;
	bFollowingPath = false;
}

bool ARescueDrone::IsFollowingPath() const
{
	return bFollowingPath;
}

FIntPoint ARescueDrone::GetCurrentGridIndex() const
{
	return CurrentGridIndex;
}

void ARescueDrone::SetCurrentGridIndex(FIntPoint NewGridIndex)
{
	CurrentGridIndex = NewGridIndex;
}

void ARescueDrone::SetGridManager(AGridManager* InGridManager)
{
	GridManager = InGridManager;
}

FVector ARescueDrone::GetWorldLocationForGridIndex(FIntPoint GridIndex) const
{
	if (GridManager)
	{
		if (const AActor* TileActor = GridManager->GetTileActor(GridIndex))
		{
			return TileActor->GetActorLocation() + FVector(0.0f, 0.0f, FlightHeightOffset);
		}

		return FVector(
			static_cast<float>(GridIndex.X) * GridManager->CellSize,
			static_cast<float>(GridIndex.Y) * GridManager->CellSize,
			FlightHeightOffset);
	}

	return FVector(
		static_cast<float>(GridIndex.X) * 100.0f,
		static_cast<float>(GridIndex.Y) * 100.0f,
		FlightHeightOffset);
}

void ARescueDrone::MoveAlongPath(float DeltaSeconds)
{
	if (!bFollowingPath || !CurrentPath.IsValidIndex(CurrentPathPointIndex))
	{
		return;
	}

	const FIntPoint TargetGridIndex = CurrentPath[CurrentPathPointIndex];
	const FVector CurrentLocation = GetActorLocation();
	const FVector TargetLocation = GetWorldLocationForGridIndex(TargetGridIndex);
	const FVector NewLocation = FMath::VInterpConstantTo(CurrentLocation, TargetLocation, DeltaSeconds, MovementSpeed);

	SetActorLocation(NewLocation);
	UpdateFacingDirection(CurrentLocation, NewLocation);

	if (FVector::DistSquared(NewLocation, TargetLocation) <= FMath::Square(AcceptanceRadius))
	{
		SetActorLocation(TargetLocation);
		CurrentGridIndex = TargetGridIndex;
		++CurrentPathPointIndex;

		if (!CurrentPath.IsValidIndex(CurrentPathPointIndex))
		{
			bFollowingPath = false;
			if (GridManager)
			{
				GridManager->NotifyDroneReachedGridIndex(CurrentGridIndex);
			}
			UE_LOG(LogTemp, Display,
				TEXT("RescueDrone reached destination tile (%d, %d)."),
				CurrentGridIndex.X, CurrentGridIndex.Y);
		}
	}
}

void ARescueDrone::RotatePropellers(float DeltaSeconds)
{
	const float SpinDelta = PropellerSpinSpeed * DeltaSeconds;

	for (int32 PropellerIndex = 0; PropellerIndex < PropellerMeshes.Num(); ++PropellerIndex)
	{
		UStaticMeshComponent* PropellerMesh = PropellerMeshes[PropellerIndex];
		if (!PropellerMesh)
		{
			continue;
		}

		const float Direction = PropellerIndex % 2 == 0 ? 1.0f : -1.0f;
		PropellerMesh->AddLocalRotation(FRotator(0.0f, SpinDelta * Direction, 0.0f));
	}
}

void ARescueDrone::UpdateFacingDirection(const FVector& PreviousLocation, const FVector& NewLocation)
{
	const FVector MovementDelta = NewLocation - PreviousLocation;
	if (MovementDelta.SizeSquared2D() <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const FRotator DesiredRotation = MovementDelta.GetSafeNormal2D().Rotation();
	SetActorRotation(FRotator(0.0f, DesiredRotation.Yaw, 0.0f));
}

void ARescueDrone::ConfigureVisualComponent(UStaticMeshComponent* Component) const
{
	if (!Component)
	{
		return;
	}

	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(true);
}

void ARescueDrone::ApplyDroneVisualMode()
{
	const bool bHasImportedMesh = ImportedDroneMesh != nullptr;

	if (ImportedDroneMeshComponent)
	{
		ImportedDroneMeshComponent->SetStaticMesh(ImportedDroneMesh);
		ImportedDroneMeshComponent->SetRelativeLocation(ImportedDroneMeshRelativeLocation);
		ImportedDroneMeshComponent->SetRelativeRotation(ImportedDroneMeshRelativeRotation);
		ImportedDroneMeshComponent->SetRelativeScale3D(ImportedDroneMeshRelativeScale);
		ImportedDroneMeshComponent->SetVisibility(bHasImportedMesh, true);
		ImportedDroneMeshComponent->SetHiddenInGame(!bHasImportedMesh, true);
	}

	const bool bShowPrimitiveBody = !bHasImportedMesh;
	if (BodyMesh)
	{
		BodyMesh->SetVisibility(bShowPrimitiveBody, true);
		BodyMesh->SetHiddenInGame(!bShowPrimitiveBody, true);
	}
	if (ArmXMesh)
	{
		ArmXMesh->SetVisibility(bShowPrimitiveBody, true);
		ArmXMesh->SetHiddenInGame(!bShowPrimitiveBody, true);
	}
	if (ArmYMesh)
	{
		ArmYMesh->SetVisibility(bShowPrimitiveBody, true);
		ArmYMesh->SetHiddenInGame(!bShowPrimitiveBody, true);
	}
	if (CameraMesh)
	{
		CameraMesh->SetVisibility(bShowPrimitiveBody, true);
		CameraMesh->SetHiddenInGame(!bShowPrimitiveBody, true);
	}
	if (RescueLightMesh)
	{
		RescueLightMesh->SetVisibility(bShowPrimitiveBody, true);
		RescueLightMesh->SetHiddenInGame(!bShowPrimitiveBody, true);
	}

	const bool bShowPropellers = !bHasImportedMesh || bShowFallbackPropellersWithImportedMesh;
	for (UStaticMeshComponent* PropellerMesh : PropellerMeshes)
	{
		if (!PropellerMesh)
		{
			continue;
		}

		PropellerMesh->SetVisibility(bShowPropellers, true);
		PropellerMesh->SetHiddenInGame(!bShowPropellers, true);
	}
}
