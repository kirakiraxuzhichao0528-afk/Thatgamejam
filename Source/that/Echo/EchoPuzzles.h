// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Echo/EchoInteractables.h"
#include "Echo/EchoRegion.h"
#include "EchoPuzzles.generated.h"

class UEchoFeedbackComponent;
class UEchoFlowComponent;
class UMaterialInstanceDynamic;
class USphereComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * 风铃院: four vanes in a row must each face the right way. The wind only reaches as
 * far as the first wrong vane, so turning a correct vane away cuts everything after it.
 */
UCLASS()
class THAT_API AEchoWindRegion : public AEchoRegion
{
	GENERATED_BODY()

public:
	AEchoWindRegion();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnDeviceTurned(AEchoRotaryDevice* Device) override;
	virtual FString GetDebugText() const override;

	/** Vanes A, B, C, D in order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind")
	TArray<TObjectPtr<AEchoRotaryDevice>> Vanes;

	/** Correct state of each vane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind")
	TArray<int32> Answer = {1, 2, 1, 2};

	/** One more than the vanes: before A, then after each vane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind")
	TArray<FEchoPolyline> FlowSegments;

	/** Chime groups in order; group N starts swinging when N+1 vanes are connected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind")
	TArray<FEchoActorGroup> ChimeGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind", meta=(Units="deg"))
	float ChimeSwingAngle = 7.0f;

	/** Existing plants that lean in the wind once the air flows through the whole court. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind")
	TArray<TObjectPtr<AActor>> SwayActors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wind", meta=(Units="deg"))
	float SwayAngle = 0.6f;

protected:
	virtual void OnListenStarted() override;
	virtual void ApplySolvedLook(bool bInstant) override;
	virtual void ApplyResetLook() override;
	virtual void ApplyDebugAnswer() override;
	virtual bool ShowIdleHint(FVector& OutLocation) override;

private:
	int32 CountConnected() const;
	void Refresh();
	void UpdateChimeSounds(float DeltaSeconds);
	void UpdateSway(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFlowComponent> Flow;

	struct FChimeState
	{
		TArray<FTransform> Initial;
		FVector Pivot = FVector::ZeroVector;
	};
	TArray<FChimeState> Chimes;
	int32 Connected = 0;
	float ChimeSoundTimer = 2.0f;

	struct FSwayState
	{
		FTransform Initial;
		FVector Pivot = FVector::ZeroVector;
	};
	TArray<FSwayState> Sways;
	float SwayStrength = 0.0f;
};

/** One of the eight trees of 落叶院. Walking into its platform counts as touching it. */
UCLASS()
class THAT_API AEchoTreeNode : public AActor
{
	GENERATED_BODY()

public:
	AEchoTreeNode();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** bGroundBreathes keeps a faint breathing light under the tree while it is off, after the player has listened. */
	void SetGlow(EEchoFeedback State, bool bGroundBreathes = false);
	void FlashError();
	void FlashHint();
	void PlayNote();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TObjectPtr<class AEchoWoodRegion> Region;

	/** Development number, 1 to 8. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	int32 Number = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<TObjectPtr<AActor>> TreeActors;

	/** Fallen leaves and other pieces under the tree; they glow with the crown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<TObjectPtr<AActor>> GroundActors;

	/** Where the crown starts, as a fraction of the tree's height; the trunk below it stays dark. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.0", ClampMax="1.0"))
	float CrownStart = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="10.0", Units="cm"))
	float TouchRadius = 430.0f;

private:
	UFUNCTION()
	void OnTouched(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> Touch;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFeedbackComponent> Feedback;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFeedbackComponent> GroundFeedback;

	/** Tree number for test builds; shipping builds never show it. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UTextRenderComponent> NumberText;
};

/** 落叶院: watch the trees light up in order, then touch them in the same order. One wrong tree clears everything. */
UCLASS()
class THAT_API AEchoWoodRegion : public AEchoRegion
{
	GENERATED_BODY()

public:
	AEchoWoodRegion();

	virtual void Tick(float DeltaSeconds) override;
	virtual FString GetDebugText() const override;

	void OnTreeTouched(AEchoTreeNode* Tree);

	/** Trees in number order: index 0 is tree 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wood")
	TArray<TObjectPtr<AEchoTreeNode>> Trees;

	/** Target order as tree numbers. Any length; a tree may appear more than once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wood")
	TArray<int32> Sequence = {3, 7, 1, 5, 8, 2, 6, 4};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wood", meta=(ClampMin="0.05", Units="s"))
	float HintGlowSeconds = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wood", meta=(ClampMin="0.0", Units="s"))
	float HintGapSeconds = 0.15f;

	/** Input stays locked this long after a mistake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wood", meta=(ClampMin="0.0", Units="s"))
	float ErrorLockSeconds = 0.8f;

	/** Meshes that receive the ground pattern material from the art asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Wood")
	TArray<TObjectPtr<AActor>> GroundPatternActors;

	virtual void BeginPlay() override;

protected:
	virtual float GetHintSeconds() const override;
	virtual void OnListenStarted() override;
	virtual void ApplySolvedLook(bool bInstant) override;
	virtual void ApplyResetLook() override;
	virtual bool ShowIdleHint(FVector& OutLocation) override;

private:
	void UpdateGlows();
	void UpdatePattern(float Progress);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PatternMaterials;

	TArray<bool> Lit;
	int32 InputIndex = 0;
	int32 ErrorCount = 0;
	float ErrorLock = 0.0f;
	float ClearTimer = 0.0f;
	bool bReplayAfterError = false;
};

/** Lotus leaf stepping platform that rises when water flows to its side. */
UCLASS()
class THAT_API AEchoFloat : public AActor
{
	GENERATED_BODY()

public:
	AEchoFloat();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Starts moving after Delay. A float with the player on it waits before going down. */
	void SetRaised(bool bRaised, float Delay);
	bool IsFullyRaised() const { return bTargetRaised && Height >= 1.0f; }

	/**
	 * Where the leaf rises to, relative to where it is placed. The actor itself marks the lowered
	 * position and its origin is the walking surface. Drag this point in the viewport.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(MakeEditWidget))
	FVector RaisedOffset = FVector(0.0f, 0.0f, 100.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.1", Units="s"))
	float MoveSeconds = 1.0f;

	/** Size of the walking surface; the leaf model is fitted to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="10.0", Units="cm"))
	float Radius = 110.0f;

private:
	void ApplyArt();
	void ApplyHeight();
	bool IsPlayerOnTop() const;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Lotus;

	FTransform BaseTransform;
	bool bTargetRaised = false;
	float Height = 0.0f;
	float DelayRemaining = 0.0f;
};

/** Resonance pillar on a bank, behind a water curtain. Activated from above the lowered curtain, and stays lit. */
UCLASS()
class THAT_API AEchoPillar : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoPillar();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;
	virtual void SetPlayerNear(bool bNear) override;

	bool IsActivated() const { return bActivated; }
	void SetActivated(bool bInActivated);
	void SetFeedback(EEchoFeedback State, bool bBreathe = false);
	void FlashHint();
	void SetBarrierLowered(bool bLowered);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TObjectPtr<class AEchoWaterRegion> Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TObjectPtr<AEchoFloat> RequiredFloat;

	/** Region sent with the pillar-activated event: WaterLeft or WaterRight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName SideId;

	/**
	 * Placeholder water curtain around the bank; the court model has no curtain of its own.
	 * Tall while the water runs elsewhere, so the pillar cannot be reached.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Bank", meta=(Units="cm"))
	float BarrierRadius = 270.0f;

	/** Height of the curtain's top when lowered, relative to this actor; must stay below the walking surface of the last float. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Bank", meta=(Units="cm"))
	float BarrierLoweredTop = 100.0f;

	/** Height of the curtain's top when up, relative to this actor; too high to jump over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Bank", meta=(Units="cm"))
	float BarrierRaisedTop = 320.0f;

	/** Height of the curtain's bottom, relative to this actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Bank", meta=(Units="cm"))
	float BarrierBottom = -200.0f;

private:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Invisible cylinder that actually blocks the player. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Barrier;

	/** What the player sees of the curtain; replaced from the art asset. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BarrierVisual;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFeedbackComponent> Feedback;

	void ApplyArt();
	void ApplyBarrier();

	bool bActivated = false;
	bool bBarrierLowered = false;
	float BarrierLowerAlpha = 0.0f;
};

/** 镜水院: send water left or right to lower that side's curtain and raise its lotus leaves; activating both pillars solves it. */
UCLASS()
class THAT_API AEchoWaterRegion : public AEchoRegion
{
	GENERATED_BODY()

public:
	AEchoWaterRegion();

	virtual void BeginPlay() override;
	virtual void OnDeviceTurned(AEchoRotaryDevice* Device) override;
	virtual FString GetDebugText() const override;
	virtual bool IsHazardGround(const AActor* Ground) const override;

	void OnPillarActivated();

	/** The diverter's centre state points at this actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TObjectPtr<AActor> CentreTarget;

	/** Open water: standing on it sends the player back to safe ground. It starts out dull and recovers its colour when solved. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TArray<TObjectPtr<AActor>> WaterActors;

	/** State 0 centre, 1 left, 2 right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TObjectPtr<AEchoRotaryDevice> Diverter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TArray<TObjectPtr<AEchoFloat>> LeftFloats;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TArray<TObjectPtr<AEchoFloat>> RightFloats;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TObjectPtr<AEchoPillar> LeftPillar;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TObjectPtr<AEchoPillar> RightPillar;

	/** Water lines: 0 left, 1 right, 2 centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water")
	TArray<FEchoPolyline> FlowSegments;

	/** Delay between neighbouring floats starting to move. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Water", meta=(ClampMin="0.0", Units="s"))
	float FloatStagger = 0.15f;

protected:
	virtual void OnListenStarted() override;
	virtual void OnHintFinished() override;
	virtual void ApplySolvedLook(bool bInstant) override;
	virtual void ApplyResetLook() override;
	virtual void ApplyDebugAnswer() override;
	virtual bool ShowIdleHint(FVector& OutLocation) override;

private:
	void ApplyDirection();
	void RefreshPillars();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UEchoFlowComponent> Flow;
};
