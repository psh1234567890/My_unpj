// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RescueDrone.generated.h"

class AGridManager;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Simple rescue drone pawn that follows a grid path computed by AGridManager.
 *
 * The visual model is intentionally built from engine primitive meshes so the
 * gameplay can progress before a final imported drone asset exists.
 */
UCLASS()
class PATHFINDER_API ARescueDrone : public APawn
{
	GENERATED_BODY()

public:
	ARescueDrone();

	virtual void Tick(float DeltaSeconds) override;

	/** Movement speed in world units per second while following the path. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Movement", meta = (ClampMin = "1.0"))
	float MovementSpeed;

	/** Distance at which the drone considers a path point reached. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Movement", meta = (ClampMin = "1.0"))
	float AcceptanceRadius;

	/** Height above each tile center while flying. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Movement")
	float FlightHeightOffset;

	/** Degrees per second for the visual propeller spin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Visual", meta = (ClampMin = "0.0"))
	float PropellerSpinSpeed;

	/** Imported full drone mesh. If set, it replaces the primitive placeholder body. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Visual")
	TObjectPtr<UStaticMesh> ImportedDroneMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Visual")
	FVector ImportedDroneMeshRelativeLocation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Visual")
	FRotator ImportedDroneMeshRelativeRotation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Visual")
	FVector ImportedDroneMeshRelativeScale;

	/** Keeps the simple rotating propeller discs visible over the imported mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drone|Visual")
	bool bShowFallbackPropellersWithImportedMesh;

	/** Starts following the given grid path. */
	UFUNCTION(BlueprintCallable, Category = "Drone|Movement")
	void FollowPath(const TArray<FIntPoint>& NewPath, AGridManager* InGridManager);

	/** Stops current path following. */
	UFUNCTION(BlueprintCallable, Category = "Drone|Movement")
	void StopFollowingPath();

	UFUNCTION(BlueprintPure, Category = "Drone|Movement")
	bool IsFollowingPath() const;

	UFUNCTION(BlueprintPure, Category = "Drone|Grid")
	FIntPoint GetCurrentGridIndex() const;

	UFUNCTION(BlueprintCallable, Category = "Drone|Grid")
	void SetCurrentGridIndex(FIntPoint NewGridIndex);

	UFUNCTION(BlueprintCallable, Category = "Drone|Grid")
	void SetGridManager(AGridManager* InGridManager);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<USceneComponent> DroneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<UStaticMeshComponent> ImportedDroneMeshComponent;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<UStaticMeshComponent> ArmXMesh;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<UStaticMeshComponent> ArmYMesh;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<UStaticMeshComponent> CameraMesh;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TObjectPtr<UStaticMeshComponent> RescueLightMesh;

	UPROPERTY(VisibleAnywhere, Category = "Drone|Visual")
	TArray<TObjectPtr<UStaticMeshComponent>> PropellerMeshes;

	UPROPERTY(Transient)
	TObjectPtr<AGridManager> GridManager;

	UPROPERTY(Transient)
	TArray<FIntPoint> CurrentPath;

	UPROPERTY(Transient)
	int32 CurrentPathPointIndex;

	UPROPERTY(Transient)
	FIntPoint CurrentGridIndex;

	UPROPERTY(Transient)
	bool bFollowingPath;

	FVector GetWorldLocationForGridIndex(FIntPoint GridIndex) const;
	void MoveAlongPath(float DeltaSeconds);
	void RotatePropellers(float DeltaSeconds);
	void UpdateFacingDirection(const FVector& PreviousLocation, const FVector& NewLocation);
	void ConfigureVisualComponent(UStaticMeshComponent* Component) const;
	void ApplyDroneVisualMode();
};
