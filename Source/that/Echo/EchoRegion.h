// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EchoTypes.h"
#include "EchoRegion.generated.h"

class AEchoCrystal;
class AEchoRotaryDevice;
class UBoxComponent;
class UMaterialInstanceDynamic;

/**
 * Shared flow of a puzzle region: first-entry text, listening, the state machine,
 * colour recovery and the echo it leaves behind. Subclasses only hold their puzzle rules.
 */
UCLASS(Abstract)
class THAT_API AEchoRegion : public AActor
{
	GENERATED_BODY()

public:
	AEchoRegion();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Key shared with the voice table: Wind, Wood or Water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName RegionId;

	/** Where the echo appears when the puzzle is solved. Relative to this actor; drag it in the viewport. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(MakeEditWidget))
	FVector EchoLocation = FVector::ZeroVector;

	/** Box that sends the region-enter event the first time the player walks in. Relative to this actor; drag it in the viewport. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(MakeEditWidget))
	FVector EntryCenter = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FVector EntryExtent = FVector(400.0f);

	/** How long the listening hint plays. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.1", Units="s"))
	float ListenSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	bool bLockInputDuringHint = false;

	/** The player is put back on safe ground below this height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(Units="cm"))
	float ResetBelowZ = -500.0f;

	/** Scene meshes that recover colour when the puzzle is solved. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<FEchoRestoreGroup> RestoreGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="0.1", Units="s"))
	float RestoreSeconds = 2.5f;

	/** The court counts as occupied within this distance of this actor: the idle hint and ambient sounds only run here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(Units="cm"))
	float PlayRadius = 2600.0f;

	/** Without real progress for this long, the next thing to use flashes once and plays the hint sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(ClampMin="1.0", Units="s"))
	float IdleHintSeconds = 15.0f;

	bool CanListen() const;
	bool CanOperate() const;
	bool IsFinished() const;
	bool HasListened() const;
	bool IsHintPlaying() const { return bHintPlaying; }

	void StartListen();

	/** Shows the not-listened toast. */
	void RefuseOperation();

	virtual void OnDeviceTurned(AEchoRotaryDevice* Device) {}

	/** True when standing on this ground sends the player back to safe ground, such as open water. */
	virtual bool IsHazardGround(const AActor* Ground) const { return false; }

	/** Test tools. */
	void ResetPuzzle();
	void DebugSolve();
	virtual FString GetDebugText() const;

protected:
	/** Marks the puzzle solved once: restores colour and spawns the echo. */
	void CompletePuzzle();

	/** Plays the hint again without changing the state. */
	void PlayHint();

	/** World-space copy of route lines, whose points are stored relative to this actor. */
	TArray<FEchoPolyline> MakeWorldLines(const TArray<FEchoPolyline>& Lines) const;

	/** Real progress: restarts the idle hint countdown. */
	void NoteProgress() { IdleTime = 0.0f; }

	bool IsPlayerInCourt() const;

	/** Flashes the next thing to use and gives its location; false when there is nothing to point at. */
	virtual bool ShowIdleHint(FVector& OutLocation) { return false; }

	float GetHintElapsed() const { return HintElapsed; }
	virtual float GetHintSeconds() const { return ListenSeconds; }

	virtual void OnListenStarted() {}
	virtual void OnHintFinished() {}

	/** Puts the puzzle in its solved look. bInstant is true when restoring a saved or skipped puzzle. */
	virtual void ApplySolvedLook(bool bInstant) {}
	virtual void ApplyResetLook() {}

	/** Sets the devices to the answer before the test tool marks the puzzle solved. */
	virtual void ApplyDebugAnswer() {}

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

private:
	void SpawnEcho();
	void StartRestore(bool bInstant);
	void ApplyRestore(float Alpha);

	UFUNCTION()
	void OnEntryOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> EntryTrigger;

	UPROPERTY(Transient)
	TObjectPtr<AEchoCrystal> SpawnedEcho;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RestoreMaterials;

	TArray<FLinearColor> RestoreFrom;
	TArray<FLinearColor> RestoreTo;
	float RestoreTime = -1.0f;
	bool bHintPlaying = false;
	float HintElapsed = 0.0f;
	float IdleTime = 0.0f;
	bool bEntered = false;
};
