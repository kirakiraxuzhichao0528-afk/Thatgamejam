// Copyright Epic Games, Inc. All Rights Reserved.

#include "TowerEffectActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace TowerEffect
{
	constexpr int32 RingCount = 3;

	template <typename T>
	T* FindAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinderOptional<T> Finder(Path);
		return Finder.Get();
	}

	float SmoothStep01(float X)
	{
		X = FMath::Clamp(X, 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}

	void ApplyMaterial(UStaticMeshComponent* Component, UMaterialInterface* Material)
	{
		if (Component && Material)
		{
			for (int32 Slot = 0; Slot < FMath::Max(Component->GetNumMaterials(), 1); ++Slot)
			{
				Component->SetMaterial(Slot, Material);
			}
		}
	}
}

ATowerEffectActor::ATowerEffectActor()
{
	using namespace TowerEffect;

	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	auto MakeMesh = [this](const TCHAR* Name, const TCHAR* MeshPath, USceneComponent* Parent, bool bCollision)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetStaticMesh(FindAsset<UStaticMesh>(MeshPath));
		if (!bCollision)
		{
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return Component;
	};

	// Static parts. Their vertices are already in FBX scene space, so an identity
	// relative transform reproduces the FBX assembly exactly.
	Column = MakeMesh(TEXT("Column"), TEXT("/Game/LEVEL/Tower1/Cylinder.Cylinder"), SceneRoot, true);
	Collar = MakeMesh(TEXT("Collar"), TEXT("/Game/LEVEL/Tower1/Cylinder_002.Cylinder_002"), SceneRoot, true);
	Finial = MakeMesh(TEXT("Finial"), TEXT("/Game/LEVEL/Tower1/Sphere_002.Sphere_002"), SceneRoot, true);
	BarsFront = MakeMesh(TEXT("BarsFront"), TEXT("/Game/LEVEL/Tower1/Cylinder_004.Cylinder_004"), SceneRoot, false);
	BarsBack = MakeMesh(TEXT("BarsBack"), TEXT("/Game/LEVEL/Tower1/Cylinder_001.Cylinder_001"), SceneRoot, false);
	Diamond = MakeMesh(TEXT("Diamond"), TEXT("/Game/LEVEL/Tower1/Plane_001.Plane_001"), SceneRoot, false);
	Diamond->SetCastShadow(false);

	BasePivot = CreateDefaultSubobject<USceneComponent>(TEXT("BasePivot"));
	BasePivot->SetupAttachment(SceneRoot);
	Base = MakeMesh(TEXT("Base"), TEXT("/Game/LEVEL/Tower1/Sphere_001.Sphere_001"), BasePivot, true);

	const TCHAR* RingMeshes[RingCount] = {
		TEXT("/Game/LEVEL/Tower1/Circle.Circle"),
		TEXT("/Game/LEVEL/Tower1/Circle_001.Circle_001"),
		TEXT("/Game/LEVEL/Tower1/Circle_002.Circle_002"),
	};
	const TCHAR* RingNames[RingCount] = { TEXT("BottomRing"), TEXT("MiddleRing"), TEXT("TopRing") };
	for (int32 Index = 0; Index < RingCount; ++Index)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("%sPivot"), RingNames[Index]));
		Pivot->SetupAttachment(SceneRoot);
		RingPivots.Add(Pivot);
		Rings.Add(MakeMesh(RingNames[Index], RingMeshes[Index], Pivot, false));
	}

	Particles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Particles"));
	Particles->SetupAttachment(SceneRoot);
	Particles->SetMobility(EComponentMobility::Movable);
	Particles->SetStaticMesh(FindAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Particles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Particles->SetCastShadow(false);

	BodyMaterial = FindAsset<UMaterialInterface>(TEXT("/Game/LEVEL/Tower1/Materials/MI_TowerBody.MI_TowerBody"));
	BaseMaterial = FindAsset<UMaterialInterface>(TEXT("/Game/LEVEL/Tower1/Materials/MI_TowerBase.MI_TowerBase"));
	RingMaterial = FindAsset<UMaterialInterface>(TEXT("/Game/LEVEL/Tower1/Materials/MI_TowerRing.MI_TowerRing"));
	DiamondMaterial = FindAsset<UMaterialInterface>(TEXT("/Game/LEVEL/Tower1/Materials/M_TowerDiamond.M_TowerDiamond"));
	ParticleMaterial = FindAsset<UMaterialInterface>(TEXT("/Game/LEVEL/Tower1/Materials/M_TowerParticle.M_TowerParticle"));

	// Defaults measured from the reference video (24 fps).
	BottomRing.StartTime = 1.00f; BottomRing.TargetScale = 1.70f; BottomRing.ExpandSpeed = 0.64f; // ~1.09 s
	MiddleRing.StartTime = 1.64f; MiddleRing.TargetScale = 1.70f; MiddleRing.ExpandSpeed = 0.95f; // ~0.74 s
	TopRing.StartTime    = 1.97f; TopRing.TargetScale    = 1.72f; TopRing.ExpandSpeed    = 0.86f; // ~0.84 s
}

void ATowerEffectActor::OnConstruction(const FTransform& Transform)
{
	using namespace TowerEffect;

	Super::OnConstruction(Transform);

	// The base turns around the tower's vertical axis, i.e. the XY centre of the
	// base mesh. Move the pivot there and offset the mesh back so it stays put.
	FVector Axis = FVector::ZeroVector;
	if (const UStaticMesh* BaseMesh = Base->GetStaticMesh())
	{
		const FVector Center = BaseMesh->GetBoundingBox().GetCenter();
		Axis = FVector(Center.X, Center.Y, 0.0f);
	}
	BasePivot->SetRelativeLocation(Axis);
	Base->SetRelativeLocation(-Axis);

	// Each ring scales around its own centre so it grows in place.
	for (int32 Index = 0; Index < Rings.Num(); ++Index)
	{
		FVector Center = FVector::ZeroVector;
		if (const UStaticMesh* RingMesh = Rings[Index]->GetStaticMesh())
		{
			Center = RingMesh->GetBoundingBox().GetCenter();
		}
		RingPivots[Index]->SetRelativeLocation(Center);
		Rings[Index]->SetRelativeLocation(-Center);
	}

	ParticleOrigin = FVector(Axis.X, Axis.Y, ParticleEmitHeight);

	ApplyMaterial(Column, BodyMaterial);
	ApplyMaterial(Collar, BodyMaterial);
	ApplyMaterial(Finial, BodyMaterial);
	ApplyMaterial(BarsFront, BodyMaterial);
	ApplyMaterial(BarsBack, BodyMaterial);
	ApplyMaterial(Base, BaseMaterial);
	for (UStaticMeshComponent* Ring : Rings)
	{
		ApplyMaterial(Ring, RingMaterial);
	}

	DiamondMID = DiamondMaterial ? UMaterialInstanceDynamic::Create(DiamondMaterial, this) : nullptr;
	ApplyMaterial(Diamond, DiamondMID);

	Particles->SetMaterial(0, ParticleMaterial);
	SetupParticleInstances();

	ApplyAnimationTime(AnimTime);
}

void ATowerEffectActor::BeginPlay()
{
	Super::BeginPlay();

	AnimTime = 0.0f;
	bPlaying = bAutoPlay;
	ApplyAnimationTime(0.0f);
}

void ATowerEffectActor::Play()
{
	AnimTime = 0.0f;
	bPlaying = true;
	ApplyAnimationTime(0.0f);
}

void ATowerEffectActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	const bool bEditorPreview = World && !World->IsGameWorld();
	if (bEditorPreview)
	{
		if (!bPreviewInEditor)
		{
			return;
		}
		bPlaying = true;
	}
	if (!bPlaying)
	{
		return;
	}

	AnimTime += DeltaSeconds * FMath::Max(PlayRate, 0.01f);
	if ((bLoop || bEditorPreview) && AnimTime > GetSequenceLength() + LoopHoldTime)
	{
		AnimTime = 0.0f;
	}
	ApplyAnimationTime(AnimTime);
}

void ATowerEffectActor::ApplyAnimationTime(float Time)
{
	using namespace TowerEffect;

	BasePivot->SetRelativeRotation(FRotator(0.0f, GetBaseYaw(Time), 0.0f));

	const FTowerRingSettings* RingSettings[RingCount] = { &BottomRing, &MiddleRing, &TopRing };
	for (int32 Index = 0; Index < RingPivots.Num() && Index < RingCount; ++Index)
	{
		RingPivots[Index]->SetRelativeScale3D(FVector(GetRingScale(*RingSettings[Index], Time)));
	}

	if (DiamondMID)
	{
		const float Fade = DiamondFadeDuration > KINDA_SMALL_NUMBER
			? SmoothStep01((Time - DiamondFadeStartTime) / DiamondFadeDuration)
			: (Time >= DiamondFadeStartTime ? 1.0f : 0.0f);
		DiamondMID->SetScalarParameterValue(TEXT("Fade"), Fade);
		DiamondMID->SetScalarParameterValue(TEXT("Intensity"), DiamondGlowIntensity);
	}
	Diamond->SetVisibility(Time >= DiamondFadeStartTime);

	UpdateParticles(Time);
}

float ATowerEffectActor::GetSequenceLength() const
{
	float Length = DiamondFadeStartTime + DiamondFadeDuration;
	for (const FTowerRingSettings* Ring : { &BottomRing, &MiddleRing, &TopRing })
	{
		Length = FMath::Max(Length, Ring->StartTime + FMath::Abs(Ring->TargetScale - 1.0f) / FMath::Max(Ring->ExpandSpeed, 0.01f));
	}
	if (BaseRotationSteps > 0)
	{
		const float StepDuration = FMath::Abs(BaseRotationAngle) / FMath::Max(BaseRotationSpeed, 0.01f);
		Length = FMath::Max(Length, BaseRotationStartTime + BaseRotationSteps * StepDuration + (BaseRotationSteps - 1) * BaseRotationStepPause);
	}
	return Length;
}

float ATowerEffectActor::GetBaseYaw(float Time) const
{
	using namespace TowerEffect;

	const float Local = Time - BaseRotationStartTime;
	const float StepDuration = FMath::Abs(BaseRotationAngle) / FMath::Max(BaseRotationSpeed, 0.01f);
	if (Local <= 0.0f || StepDuration <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}

	const float Period = StepDuration + FMath::Max(BaseRotationStepPause, 0.0f);
	const int32 Step = FMath::FloorToInt(Local / Period);
	float Steps;
	if (BaseRotationSteps > 0 && Step >= BaseRotationSteps)
	{
		Steps = static_cast<float>(BaseRotationSteps);
	}
	else
	{
		Steps = Step + SmoothStep01((Local - Step * Period) / StepDuration);
	}

	// Positive yaw is clockwise seen from above.
	const float Yaw = FMath::Fmod(Steps * BaseRotationAngle, 360.0f);
	return bBaseClockwise ? Yaw : -Yaw;
}

float ATowerEffectActor::GetRingScale(const FTowerRingSettings& Ring, float Time)
{
	using namespace TowerEffect;

	const float Duration = FMath::Abs(Ring.TargetScale - 1.0f) / FMath::Max(Ring.ExpandSpeed, 0.01f);
	if (Duration <= KINDA_SMALL_NUMBER)
	{
		return Time >= Ring.StartTime ? Ring.TargetScale : 1.0f;
	}
	return FMath::Lerp(1.0f, Ring.TargetScale, SmoothStep01((Time - Ring.StartTime) / Duration));
}

void ATowerEffectActor::SetupParticleInstances()
{
	const int32 Count = bEnableParticles ? FMath::Clamp(ParticleCount, 0, 2000) : 0;
	if (Particles->GetInstanceCount() != Count)
	{
		Particles->ClearInstances();
		ParticleTransforms.Init(FTransform(FQuat::Identity, ParticleOrigin, FVector::ZeroVector), Count);
		Particles->AddInstances(ParticleTransforms, false);
	}
	ParticleTransforms.SetNum(Count);
}

void ATowerEffectActor::UpdateParticles(float Time)
{
	const int32 Count = ParticleTransforms.Num();
	if (Count == 0 || Particles->GetInstanceCount() != Count)
	{
		return;
	}

	const float Lifetime = FMath::Max(ParticleLifetime, 0.1f);
	const float Elapsed = Time - ParticleStartTime;
	const float BaseScale = ParticleSize / 100.0f; // engine sphere is 100 cm across

	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Births are spread evenly over one lifetime, then each particle respawns.
		const float SinceBirth = Elapsed - (static_cast<float>(Index) / Count) * Lifetime;
		if (SinceBirth < 0.0f)
		{
			ParticleTransforms[Index] = FTransform(FQuat::Identity, ParticleOrigin, FVector::ZeroVector);
			continue;
		}

		const int32 Cycle = FMath::FloorToInt(SinceBirth / Lifetime);
		const float Age = SinceBirth - Cycle * Lifetime;
		FRandomStream Random(Index * 7919 + Cycle * 104729 + 17);

		FVector Direction = Random.GetUnitVector();
		Direction.Z *= 0.8f;
		const float Speed = ParticleSpeed * Random.FRandRange(0.25f, 1.0f);
		const float Travel = ParticleDrag > KINDA_SMALL_NUMBER
			? Speed * (1.0f - FMath::Exp(-ParticleDrag * Age)) / ParticleDrag
			: Speed * Age;

		const FVector Position = ParticleOrigin + Direction * Travel + FVector(0.0f, 0.0f, ParticleRise * Age);
		const float LifeAlpha = Age / Lifetime;
		const float Shrink = LifeAlpha > 0.8f ? (1.0f - LifeAlpha) / 0.2f : 1.0f;
		const float Grow = FMath::Min(Age / 0.1f, 1.0f);
		ParticleTransforms[Index] = FTransform(FQuat::Identity, Position, FVector(BaseScale * Shrink * Grow * Random.FRandRange(0.6f, 1.0f)));
	}

	Particles->BatchUpdateInstancesTransforms(0, ParticleTransforms, false, true, true);
}
