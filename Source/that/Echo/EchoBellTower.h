// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Echo/EchoInteractables.h"
#include "EchoBellTower.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UQuartzClockHandle;
class UStaticMeshComponent;

/** The spot on the top terrace, only reachable when the optional stairs are on. Sends an event when used. */
UCLASS()
class THAT_API AEchoFinalePoint : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoFinalePoint();

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;

	bool bUsed = false;
};

/** One of the three places at the foot of the tower that takes the echo of one court. */
UCLASS()
class THAT_API AEchoDeliverySlot : public AEchoInteractable
{
	GENERATED_BODY()

public:
	AEchoDeliverySlot();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual bool CanInteract(const UEchoPlayerComponent* Player) const override;
	virtual void Interact(UEchoPlayerComponent* Player) override;
	virtual void SetPlayerNear(bool bNear) override;

	/** The only echo this slot accepts: Wind, Wood or Water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName RegionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TObjectPtr<class AEchoBellTower> Tower;

	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void ApplyArt();
	void OnVoiceChanged(int32 VoiceIndex, bool bUnlocked);
	void RefreshLook();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	FDelegateHandle VoiceHandle;
	bool bPlayerNear = false;
};

/**
 * Central bell tower: plays the four synchronised stems, lights one ring per voice and
 * fades a voice in when its echo is delivered. The stairs are off until the writers decide.
 */
UCLASS()
class THAT_API AEchoBellTower : public AActor
{
	GENERATED_BODY()

public:
	AEchoBellTower();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Takes the echo the player is carrying. Called by the delivery slots. */
	void DeliverFrom(UEchoPlayerComponent* Player);
	bool IsDelivering() const { return ShowVoice != INDEX_NONE; }

	/** Final height of the tower model. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Tower", meta=(ClampMin="100.0", Units="cm"))
	float TowerHeight = 3000.0f;

	/** Ring height from the tower base, per voice: base, wind, wood, water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Tower")
	TArray<float> RingHeights = {850.0f, 1200.0f, 1750.0f, 2300.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Tower")
	TArray<float> RingRadii = {880.0f, 640.0f, 620.0f, 460.0f};

	/** Rings lean a little, so their slow turn shows once all voices are lit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Tower", meta=(Units="deg"))
	float RingTilt = 7.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Tower", meta=(Units="deg/s"))
	float RingTurnSpeed = 18.0f;

	/** Length of the delivery show; another delivery waits until it ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Tower", meta=(ClampMin="1.0", Units="s"))
	float DeliverySeconds = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Music", meta=(ClampMin="0.1", Units="s"))
	float VoiceFadeSeconds = 4.0f;

	/** Whether the stairs up the tower open after the last delivery. Off until the writers decide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Stairs")
	bool bBuildStairs = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Stairs", meta=(Units="cm"))
	float StairRadius = 1050.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Stairs", meta=(Units="cm"))
	float StairRise = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Stairs", meta=(Units="deg"))
	float StairStepAngle = 10.0f;

	/** Yaw where the stairs start, measured from the tower's forward axis. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Stairs", meta=(Units="deg"))
	float StairStartYaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo|Stairs", meta=(Units="s"))
	float StairBuildSeconds = 6.0f;

private:
	void ApplyArt();
	void StartMusic();
	void OnVoiceChanged(int32 VoiceIndex, bool bUnlocked);
	void LightRing(int32 VoiceIndex, bool bLit);
	void SetVoiceAudible(int32 VoiceIndex, bool bAudible, float FadeSeconds);
	void CheckStairs(bool bInstant);
	void AddStairStep();
	int32 GetStairStepCount() const;
	void FinishStairs();
	FVector GetRingWorldLocation(int32 VoiceIndex) const;
	void ApplyRingRotation(float Yaw);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> TowerMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Rings;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UInstancedStaticMeshComponent> Stairs;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Terrace;

	/** The echo flying from the player to its ring. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Flyer;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RingMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Stems;

	/** Starts every stem on the same audio frame, so the voices stay in time. */
	UPROPERTY(Transient)
	TObjectPtr<UQuartzClockHandle> MusicClock;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlyerMaterial;

	UPROPERTY(Transient)
	TObjectPtr<AEchoFinalePoint> FinalePoint;

	FDelegateHandle VoiceHandle;

	int32 ShowVoice = INDEX_NONE;
	float ShowTime = 0.0f;
	bool bRingLitInShow = false;
	FVector FlyFrom = FVector::ZeroVector;

	bool bStairsStarted = false;
	bool bStairsFinished = false;
	int32 StairStepsBuilt = 0;
	float StairTimer = 0.0f;

	float RingYaw = 0.0f;
};
