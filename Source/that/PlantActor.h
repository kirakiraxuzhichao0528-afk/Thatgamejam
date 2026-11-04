// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlantActor.generated.h"

class UCapsuleComponent;
class UCharacterMovementComponent;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A placeable plant: the mesh itself never blocks anything, a capsule blocks
 * the trunk, and a second capsule around the crown slows walking characters.
 * All sizes are in centimetres, measured from the plant's base (actor origin).
 */
UCLASS()
class THAT_API APlantActor : public AActor
{
	GENERATED_BODY()

public:
	APlantActor();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Trunk collider radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Plant|Trunk", meta=(ClampMin="1.0", Units="cm"))
	float TrunkRadius = 7.0f;

	/** Trunk collider height from the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Plant|Trunk", meta=(ClampMin="1.0", Units="cm"))
	float TrunkHeight = 35.0f;

	/** Crown (leaves) area radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Plant|Leaves", meta=(ClampMin="1.0", Units="cm"))
	float CrownRadius = 45.0f;

	/** Height where the leaves start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Plant|Leaves", meta=(ClampMin="0.0", Units="cm"))
	float CrownBottom = 29.0f;

	/** Height where the leaves end. A capsule cannot be flatter than a sphere, so a short crown becomes a sphere of CrownRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Plant|Leaves", meta=(ClampMin="0.0", Units="cm"))
	float CrownTop = 93.0f;

	/** Walking speed while inside the leaves, as a fraction of normal speed (0.34 = 34%, like a Minecraft sweet berry bush). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Plant|Leaves", meta=(ClampMin="0.01", ClampMax="1.0"))
	float LeafSpeedMultiplier = 0.34f;

private:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCapsuleComponent> Trunk;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCapsuleComponent> Crown;

	UFUNCTION()
	void OnCrownBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnCrownEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);
};

/**
 * Tracks which characters are inside plant leaves so overlapping plants do not
 * stack: the slowest multiplier applies once, and the original speed comes back
 * when the character leaves the last plant.
 */
UCLASS()
class THAT_API UPlantSlowdownSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Enter(UCharacterMovementComponent* Movement, const APlantActor* Plant, float Multiplier);
	void Leave(UCharacterMovementComponent* Movement, const APlantActor* Plant);

private:
	struct FSlowState
	{
		float BaseWalkSpeed = 0.0f;
		TMap<TWeakObjectPtr<const APlantActor>, float> Plants;
	};

	TMap<TWeakObjectPtr<UCharacterMovementComponent>, FSlowState> States;

	static void Apply(UCharacterMovementComponent* Movement, const FSlowState& State);
};
