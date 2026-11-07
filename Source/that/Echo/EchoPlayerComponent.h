// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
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

/** Player actions the prompts, the opening hints and the controls page show keys for. */
enum class EEchoInputAction : uint8
{
	Move,
	Look,
	Jump,
	Interact,
	Pause
};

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

	/** Presses the interact button for console testing. */
	void DebugInteract() { OnInteractStarted(); }

	UEchoHudWidget* GetHud() const { return Hud; }

	/** Keys mapped to an action right now, read from the input mappings, for one kind of device. */
	TArray<FKey> GetActionKeys(EEchoInputAction Action, bool bGamepad) const;

	/** Starts the opening move, look and jump hints, unless this save has done them (需求表 UI-18). */
	void StartBasics();

private:
	void OnInteractStarted();
	void OnInteractCompleted();
	void OnPausePressed();
	void UpdatePrompt(float DeltaTime);
	void UpdateBasics(float DeltaTime);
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

	/** Esc or the gamepad start button. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseAction;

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

	/** Key cap shows pressed for a moment after a tap, and for the whole of a hold. */
	float PressedTime = 0.0f;

	/** Opening hints: 0 off, 1 move, 2 look, 3 jump, 4 done. */
	int32 BasicsStep = 0;
	float BasicsWait = 0.0f;
	float BasicsShown = 0.0f;
	float BasicsAmount = 0.0f;
	FVector BasicsLastLocation = FVector::ZeroVector;
	FRotator BasicsLastRotation = FRotator::ZeroRotator;

	/** Carrying an echo while standing by another one; the toast plays once per approach (需求表 UI-12). */
	bool bNearBlockedEcho = false;
};
