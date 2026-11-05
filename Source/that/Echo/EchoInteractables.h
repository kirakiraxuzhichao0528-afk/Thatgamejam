// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EchoTypes.h"
#include "EchoInteractables.generated.h"

class AEchoRegion;
class UEchoFeedbackComponent;
class UEchoPlayerComponent;
class UMaterialInstanceDynamic;
class USphereComponent;
class UStaticMeshComponent;

/** Anything the player can use with the shared interact key while inside its range. */
UCLASS(Abstract)
class THAT_API AEchoInteractable : public AActor
{
	GENERATED_BODY()

public:
	AEchoInteractable();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const { return true; }
	virtual FName GetPromptKey() const { return PromptKey; }
	virtual void Interact(UEchoPlayerComponent* Player) {}
	virtual void SetPlayerNear(bool bNear) {}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="10.0", Units="cm"))
	float InteractRadius = 300.0f;

	/** Above zero the key must be held this long. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.0", Units="s"))
	float HoldSeconds = 0.0f;

	/** Text table key of the prompt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName PromptKey = TEXT("UI_HINT_USE");

protected:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> Range;

private:
	UFUNCTION()
	void OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);
};

/** Listening spot of a region. */
UCLASS()
class THAT_API AEchoListenPoint : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoListenPoint();

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TObjectPtr<AEchoRegion> Region;
};

/**
 * First listening lesson at the far end of the entrance bridge. It only sends events;
 * how the lesson looks and sounds comes from the event table and later performances.
 */
UCLASS()
class THAT_API AEchoTutorialPoint : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoTutorialPoint();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;
	virtual void SetPlayerNear(bool bNear) override;

	/** Walking inside this distance sends the tutorial-enter event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="10.0", Units="cm"))
	float EnterRadius = 900.0f;

	/** Time from the start of the first listen to its completion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.1", Units="s"))
	float ListenSeconds = 1.5f;

private:
	UFUNCTION()
	void OnEnter(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void FinishListen();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Marker;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> EnterRange;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFeedbackComponent> Feedback;

	bool bEntered = false;
	bool bListening = false;
};

/**
 * Three-state turning mechanism: the wind vanes and the water diverter. Turns scene
 * meshes around its own location, clockwise from above, one state per interaction.
 */
UCLASS()
class THAT_API AEchoRotaryDevice : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoRotaryDevice();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;
	virtual void SetPlayerNear(bool bNear) override;

	int32 GetDirection() const { return Direction; }
	bool IsTurning() const { return bTurning; }

	/** Jumps straight to a state without animation or notifying the region. */
	void SnapToDirection(int32 NewDirection);

	/** Sets each state's turn so the first core mesh points at that world location. */
	void AimStatesAt(const TArray<FVector>& Targets);

	void SetFeedback(EEchoFeedback State, bool bBreathe = false);
	void FlashHint();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TObjectPtr<AEchoRegion> Region;

	/** Meshes that turn; the base stays where it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<TObjectPtr<AActor>> TurningActors;

	/** Meshes that show the feedback colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<TObjectPtr<AActor>> CoreActors;

	/** Yaw of each state, in order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<float> DirectionYaw = {0.0f, 120.0f, 240.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.05", Units="s"))
	float TurnSeconds = 0.5f;

	/** Off: always turns clockwise. On: takes the shorter way, for states that point somewhere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	bool bShortestTurn = false;

private:
	void CaptureInitialTransforms();
	void ApplyYaw(float Yaw);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFeedbackComponent> Feedback;

	TArray<FTransform> InitialTransforms;
	float HeadBearing = 0.0f;
	int32 Direction = 0;
	bool bTurning = false;
	float TurnTime = 0.0f;
	float TurnFromYaw = 0.0f;
	float TurnToYaw = 0.0f;
};

/** The floating echo a solved region leaves behind. */
UCLASS()
class THAT_API AEchoCrystal : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoCrystal();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName RegionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FLinearColor Color = FLinearColor(0.7f, 0.3f, 1.0f);

	/** The echo rises from below its spot and grows to full size over this time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.1", Units="s"))
	float GrowSeconds = 1.5f;

private:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Ripple;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RippleMaterial;

	FVector BaseLocation = FVector::ZeroVector;
	float GrowTime = 0.0f;
};
