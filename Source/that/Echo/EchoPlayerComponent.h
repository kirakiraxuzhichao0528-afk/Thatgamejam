// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EchoPlayerComponent.generated.h"

class AEchoInteractable;
class ACharacter;
class UEchoHudWidget;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;

/**
 * Everything the garden adds to the player character: the shared interact key,
 * choosing what to interact with, the HUD, the carried echo and the safe-ground reset.
 */
UCLASS(ClassGroup=(Echo), meta=(BlueprintSpawnableComponent))
class THAT_API UEchoPlayerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEchoPlayerComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Called from the character when its input component is ready. */
	void SetupInput(UEnhancedInputComponent* Input);

	void AddNearby(AEchoInteractable* Interactable);
	void RemoveNearby(AEchoInteractable* Interactable);

	ACharacter* GetCharacter() const;

	/** Actor the character is standing on, or null. */
	const AActor* GetStandingOnActor() const;

	/** Two low-saturation rings spreading out from the character. */
	void PlayListenRipple();

private:
	void OnInteractStarted();
	void OnInteractCompleted();
	void UpdateFocus();
	void UpdateHold(float DeltaTime);
	void UpdateSafeGround(float DeltaTime);
	void UpdateDebug();
	void UpdateCarriedOrb();
	void UpdateGuide(float DeltaTime);
	void UpdateRipple(float DeltaTime);
	void StartSafeReset();
	void FinishSafeReset();
	bool IsOnHazardGround() const;
	void OnCarriedChanged(FName RegionId);

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InteractContext;

	UPROPERTY(Transient)
	TObjectPtr<UEchoHudWidget> Hud;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CarriedOrb;

	/** Gold and violet beads of the way-home guide. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> GuideBeads;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> RippleRings;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RippleMaterials;

	TArray<TWeakObjectPtr<AEchoInteractable>> Nearby;
	TWeakObjectPtr<AEchoInteractable> Focus;
	FDelegateHandle CarriedHandle;

	bool bHolding = false;
	float HoldTime = 0.0f;
	FVector LastSafeLocation = FVector::ZeroVector;
	float SafeTimer = 0.0f;
	float HazardTime = 0.0f;
	bool bResetting = false;

	float GuideTimer = 0.0f;
	float GuideAge = -1.0f;
	FVector GuideStart = FVector::ZeroVector;
	FVector GuideDirection = FVector::ForwardVector;

	float RippleAge = -1.0f;
	FVector RippleCenter = FVector::ZeroVector;
};
