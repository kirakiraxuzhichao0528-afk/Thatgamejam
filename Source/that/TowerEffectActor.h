// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TowerEffectActor.generated.h"

class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** Expansion settings for one of the three horizontal rings. */
USTRUCT(BlueprintType)
struct FTowerRingSettings
{
	GENERATED_BODY()

	/** Time (seconds after the animation starts) when this ring begins to expand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ring", meta=(ClampMin="0.0", Units="s"))
	float StartTime = 1.0f;

	/** Final size of the ring as a multiple of its imported size (1.7 = 170%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ring", meta=(ClampMin="0.01"))
	float TargetScale = 1.7f;

	/** Expansion speed in scale units per second. Duration = (TargetScale - 1) / ExpandSpeed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ring", meta=(ClampMin="0.01"))
	float ExpandSpeed = 0.65f;
};

/**
 * Small tower from 小塔1.fbx. Every mesh keeps the exact position it has in the FBX;
 * this actor only adds the animation seen in the reference video:
 *   - the diamond in the upper opening dissolves in,
 *   - particles burst out of the lower opening,
 *   - the flower-shaped base makes one eased 180 degree clockwise turn,
 *   - the three rings expand one after another, bottom to top.
 * All timings default to values measured from the reference video.
 */
UCLASS()
class THAT_API ATowerEffectActor : public AActor
{
	GENERATED_BODY()

public:
	ATowerEffectActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return bPreviewInEditor; }

	/** Restart the animation from the beginning. */
	UFUNCTION(BlueprintCallable, Category="Tower")
	void Play();

	/** Sets every part to the pose it has at the given animation time. */
	UFUNCTION(BlueprintCallable, Category="Tower")
	void ApplyAnimationTime(float Time);

	// ---------------------------------------------------------------- Playback

	/** Start playing automatically when the game starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Playback")
	bool bAutoPlay = true;

	/** Restart the sequence after it finishes. When off it holds the final pose, like the video. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Playback")
	bool bLoop = false;

	/** Pause on the final pose before restarting (only when looping or previewing in the editor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Playback", meta=(ClampMin="0.0", Units="s"))
	float LoopHoldTime = 1.5f;

	/** Global speed multiplier for the whole animation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Playback", meta=(ClampMin="0.01"))
	float PlayRate = 1.0f;

	/** Play (looping) in the editor viewport without pressing Play. Requires the viewport to be in Realtime mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Playback")
	bool bPreviewInEditor = true;

	// --------------------------------------------------------- Bottom rotation

	/** Time when the base starts turning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Bottom Rotation", meta=(ClampMin="0.0", Units="s"))
	float BaseRotationStartTime = 1.04f;

	/** Angle turned in each step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Bottom Rotation", meta=(Units="deg"))
	float BaseRotationAngle = 180.0f;

	/** Average rotation speed. Each step takes BaseRotationAngle / BaseRotationSpeed seconds and is eased in and out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Bottom Rotation", meta=(ClampMin="0.01", Units="deg/s"))
	float BaseRotationSpeed = 91.4f;

	/** Number of steps. The video is a single eased 180 degree turn. 0 = keep turning forever. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Bottom Rotation", meta=(ClampMin="0"))
	int32 BaseRotationSteps = 1;

	/** Pause between steps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Bottom Rotation", meta=(ClampMin="0.0", Units="s"))
	float BaseRotationStepPause = 0.0f;

	/** Clockwise when seen from above (as in the video). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Bottom Rotation")
	bool bBaseClockwise = true;

	// ------------------------------------------------------------------ Rings

	/** Lowest (largest) ring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Ring Expansion")
	FTowerRingSettings BottomRing;

	/** Middle ring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Ring Expansion")
	FTowerRingSettings MiddleRing;

	/** Highest (smallest) ring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Ring Expansion")
	FTowerRingSettings TopRing;

	// ---------------------------------------------------------------- Diamond

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Diamond", meta=(ClampMin="0.0", Units="s"))
	float DiamondFadeStartTime = 0.17f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Diamond", meta=(ClampMin="0.0", Units="s"))
	float DiamondFadeDuration = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Diamond", meta=(ClampMin="0.0"))
	float DiamondGlowIntensity = 3.0f;

	// -------------------------------------------------------------- Particles

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles")
	bool bEnableParticles = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(ClampMin="0.0", Units="s"))
	float ParticleStartTime = 0.33f;

	/** Particles alive at the same time once emission is running. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(ClampMin="0", ClampMax="2000"))
	int32 ParticleCount = 150;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(ClampMin="0.1", Units="s"))
	float ParticleLifetime = 2.5f;

	/** Maximum launch speed; each particle gets a random fraction of it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(ClampMin="0.0", Units="cm/s"))
	float ParticleSpeed = 800.0f;

	/** How quickly particles slow down after launch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(ClampMin="0.0"))
	float ParticleDrag = 1.5f;

	/** Constant upward drift. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(Units="cm/s"))
	float ParticleRise = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(ClampMin="0.1", Units="cm"))
	float ParticleSize = 4.0f;

	/** Emitter height relative to the actor (the lower opening of the tower is around 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Particles", meta=(Units="cm"))
	float ParticleEmitHeight = -20.0f;

	// -------------------------------------------------------------- Materials

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Materials")
	TObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Materials")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Materials")
	TObjectPtr<UMaterialInterface> RingMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Materials")
	TObjectPtr<UMaterialInterface> DiamondMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tower|Materials")
	TObjectPtr<UMaterialInterface> ParticleMaterial;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Column with the two openings (FBX: Cylinder). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Column;

	/** Band under the top cone (FBX: Cylinder.002). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Collar;

	/** Finial on top (FBX: Sphere.002). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Finial;

	/** Bar clusters inside the lower opening (FBX: Cylinder.004 front, Cylinder.001 back). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BarsFront;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BarsBack;

	/** Diamond in the upper opening (FBX: Plane.001). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Diamond;

	/** Pivot on the tower's vertical axis; the base turns around it. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> BasePivot;

	/** Flower-shaped base (FBX: Sphere.001). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Base;

	/** Ring pivots sit at each ring's centre so the rings grow in place. Order: bottom, middle, top. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<USceneComponent>> RingPivots;

	/** FBX: Circle (bottom), Circle.001 (middle), Circle.002 (top). */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Rings;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UInstancedStaticMeshComponent> Particles;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DiamondMID;

	float AnimTime = 0.0f;
	bool bPlaying = false;
	FVector ParticleOrigin = FVector::ZeroVector;
	TArray<FTransform> ParticleTransforms;

	float GetSequenceLength() const;
	float GetBaseYaw(float Time) const;
	static float GetRingScale(const FTowerRingSettings& Ring, float Time);
	void UpdateParticles(float Time);
	void SetupParticleInstances();
};
