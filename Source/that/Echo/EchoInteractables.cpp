// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoInteractables.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Echo/EchoArtSettings.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoPlayerComponent.h"
#include "Echo/EchoRegion.h"
#include "Echo/EchoVisuals.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AEchoInteractable::AEchoInteractable()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	Range = CreateDefaultSubobject<USphereComponent>(TEXT("Range"));
	Range->SetupAttachment(SceneRoot);
	Range->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Range->SetCollisionObjectType(ECC_WorldDynamic);
	Range->SetCollisionResponseToAllChannels(ECR_Ignore);
	Range->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Range->SetGenerateOverlapEvents(true);
	Range->SetCanEverAffectNavigation(false);
}

void AEchoInteractable::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Range->SetSphereRadius(InteractRadius);
}

void AEchoInteractable::BeginPlay()
{
	Super::BeginPlay();
	Range->OnComponentBeginOverlap.AddDynamic(this, &AEchoInteractable::OnRangeBeginOverlap);
	Range->OnComponentEndOverlap.AddDynamic(this, &AEchoInteractable::OnRangeEndOverlap);

	// A spawned crystal can appear on top of the player, where no begin-overlap will fire.
	TArray<AActor*> Overlapping;
	Range->GetOverlappingActors(Overlapping, ACharacter::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		if (UEchoPlayerComponent* Player = Actor->FindComponentByClass<UEchoPlayerComponent>())
		{
			Player->AddNearby(this);
		}
	}
}

void AEchoInteractable::OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (UEchoPlayerComponent* Player = OtherActor ? OtherActor->FindComponentByClass<UEchoPlayerComponent>() : nullptr)
	{
		Player->AddNearby(this);
	}
}

void AEchoInteractable::OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (UEchoPlayerComponent* Player = OtherActor ? OtherActor->FindComponentByClass<UEchoPlayerComponent>() : nullptr)
	{
		Player->RemoveNearby(this);
	}
}

AEchoListenPoint::AEchoListenPoint()
{
	PromptKey = TEXT("UI_HINT_LISTEN");
}

bool AEchoListenPoint::CanInteract(const UEchoPlayerComponent* Player) const
{
	return Region && Region->CanListen();
}

void AEchoListenPoint::Interact(UEchoPlayerComponent* Player)
{
	if (Region && Player)
	{
		Player->PlayListenRipple();
		Region->StartListen();
	}
}

AEchoTutorialPoint::AEchoTutorialPoint()
{
	PromptKey = TEXT("UI_HINT_LISTEN");
	InteractRadius = 420.0f;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> SphereMesh(EchoAssets::Sphere);

	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(SceneRoot);
	Marker->SetMobility(EComponentMobility::Movable);
	Marker->SetStaticMesh(SphereMesh.Get());
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	EnterRange = CreateDefaultSubobject<USphereComponent>(TEXT("EnterRange"));
	EnterRange->SetupAttachment(SceneRoot);
	EnterRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EnterRange->SetCollisionObjectType(ECC_WorldDynamic);
	EnterRange->SetCollisionResponseToAllChannels(ECR_Ignore);
	EnterRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EnterRange->SetGenerateOverlapEvents(true);
	EnterRange->SetCanEverAffectNavigation(false);

	Feedback = CreateDefaultSubobject<UEchoFeedbackComponent>(TEXT("Feedback"));
	Feedback->GlowStrength = 3.0f;
}

void AEchoTutorialPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	EnterRange->SetSphereRadius(EnterRadius);
	UEchoArtSettings::Apply(Marker, UEchoArtSettings::Get().TutorialMarker);
}

void AEchoTutorialPoint::BeginPlay()
{
	Super::BeginPlay();
	UEchoArtSettings::Apply(Marker, UEchoArtSettings::Get().TutorialMarker);
	Feedback->AddMesh(Marker);
	EnterRange->OnComponentBeginOverlap.AddDynamic(this, &AEchoTutorialPoint::OnEnter);
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	const bool bDone = Garden && Garden->IsFirstListenDone();
	bEntered = bDone;
	Feedback->SetFeedback(bDone ? EEchoFeedback::Correct : EEchoFeedback::Available, !bDone);
}

void AEchoTutorialPoint::OnEnter(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bEntered && Cast<ACharacter>(OtherActor))
	{
		bEntered = true;
		if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
		{
			Garden->FireEvent(EchoEvents::TutorialEnter);
		}
	}
}

bool AEchoTutorialPoint::CanInteract(const UEchoPlayerComponent* Player) const
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	return Garden && !Garden->IsFirstListenDone() && !bListening;
}

void AEchoTutorialPoint::Interact(UEchoPlayerComponent* Player)
{
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || !Player || !CanInteract(Player))
	{
		return;
	}
	bListening = true;
	Player->PlayListenRipple();
	Garden->FireEvent(EchoEvents::FirstListenStart);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, this, &AEchoTutorialPoint::FinishListen, ListenSeconds, false);
}

void AEchoTutorialPoint::FinishListen()
{
	bListening = false;
	Feedback->SetFeedback(EEchoFeedback::Correct);
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->SetFirstListenDone();
		Garden->FireEvent(EchoEvents::FirstListenDone);
	}
}

void AEchoTutorialPoint::SetPlayerNear(bool bNear)
{
	Feedback->SetPlayerNear(bNear);
}

AEchoRotaryDevice::AEchoRotaryDevice()
{
	PrimaryActorTick.bCanEverTick = true;
	Feedback = CreateDefaultSubobject<UEchoFeedbackComponent>(TEXT("Feedback"));
	Feedback->SetFeedback(EEchoFeedback::Inactive);
}

void AEchoRotaryDevice::BeginPlay()
{
	Super::BeginPlay();

	CaptureInitialTransforms();
	Feedback->AddActors(CoreActors);
	SnapToDirection(Direction);
}

void AEchoRotaryDevice::CaptureInitialTransforms()
{
	// The region can restore a saved state before this actor's BeginPlay runs.
	if (InitialTransforms.Num() == TurningActors.Num())
	{
		return;
	}
	InitialTransforms.Reset();
	for (const AActor* Actor : TurningActors)
	{
		InitialTransforms.Add(Actor ? Actor->GetActorTransform() : FTransform::Identity);
	}
	if (CoreActors.Num() > 0 && CoreActors[0])
	{
		const FVector Head = CoreActors[0]->GetComponentsBoundingBox().GetCenter() - GetActorLocation();
		HeadBearing = FMath::RadiansToDegrees(FMath::Atan2(Head.Y, Head.X));
	}
}

void AEchoRotaryDevice::AimStatesAt(const TArray<FVector>& Targets)
{
	CaptureInitialTransforms();
	DirectionYaw.Reset();
	for (const FVector& Target : Targets)
	{
		const FVector Toward = Target - GetActorLocation();
		DirectionYaw.Add(FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)) - HeadBearing);
	}
	SnapToDirection(Direction);
}

void AEchoRotaryDevice::ApplyYaw(float Yaw)
{
	CaptureInitialTransforms();
	const FVector Pivot = GetActorLocation();
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(Yaw));
	for (int32 Index = 0; Index < TurningActors.Num() && Index < InitialTransforms.Num(); ++Index)
	{
		if (AActor* Actor = TurningActors[Index])
		{
			const FTransform& Initial = InitialTransforms[Index];
			Actor->SetActorLocationAndRotation(Pivot + Turn.RotateVector(Initial.GetLocation() - Pivot), Turn * Initial.GetRotation());
		}
	}
}

void AEchoRotaryDevice::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bTurning)
	{
		return;
	}
	TurnTime += DeltaSeconds;
	const float Alpha = FMath::Clamp(TurnTime / FMath::Max(TurnSeconds, 0.05f), 0.0f, 1.0f);
	ApplyYaw(FMath::Lerp(TurnFromYaw, TurnToYaw, FMath::SmoothStep(0.0f, 1.0f, Alpha)));
	if (Alpha >= 1.0f)
	{
		bTurning = false;
		if (Region)
		{
			Region->OnDeviceTurned(this);
		}
	}
}

bool AEchoRotaryDevice::CanInteract(const UEchoPlayerComponent* Player) const
{
	return Region && !Region->IsFinished() && !bTurning;
}

void AEchoRotaryDevice::Interact(UEchoPlayerComponent* Player)
{
	if (!Region || bTurning || DirectionYaw.Num() == 0)
	{
		return;
	}
	if (!Region->CanOperate())
	{
		Region->RefuseOperation();
		return;
	}
	const int32 Next = (Direction + 1) % DirectionYaw.Num();
	TurnFromYaw = DirectionYaw[Direction];
	TurnToYaw = DirectionYaw[Next];
	if (bShortestTurn)
	{
		TurnToYaw = TurnFromYaw + FMath::FindDeltaAngleDegrees(TurnFromYaw, TurnToYaw);
	}
	else
	{
		while (TurnToYaw <= TurnFromYaw)
		{
			TurnToYaw += 360.0f;
		}
	}
	Direction = Next;
	TurnTime = 0.0f;
	bTurning = true;
	Feedback->Flash(EEchoFeedback::Selected, TurnSeconds);
	if (const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->PlaySound2D(TEXT("Sfx_Interact"));
	}
}

void AEchoRotaryDevice::SetPlayerNear(bool bNear)
{
	Feedback->SetPlayerNear(bNear);
}

void AEchoRotaryDevice::SnapToDirection(int32 NewDirection)
{
	if (DirectionYaw.IsValidIndex(NewDirection))
	{
		Direction = NewDirection;
		bTurning = false;
		ApplyYaw(DirectionYaw[Direction]);
	}
}

void AEchoRotaryDevice::SetFeedback(EEchoFeedback State, bool bBreathe)
{
	Feedback->SetFeedback(State, bBreathe);
}

void AEchoRotaryDevice::FlashHint()
{
	Feedback->Flash(EEchoFeedback::Selected, 1.0f);
}

AEchoCrystal::AEchoCrystal()
{
	PrimaryActorTick.bCanEverTick = true;
	PromptKey = TEXT("UI_HINT_COLLECT");
	InteractRadius = 320.0f;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> SphereMesh(EchoAssets::Sphere);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderMesh(EchoAssets::Cylinder);

	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	Orb->SetupAttachment(SceneRoot);
	Orb->SetMobility(EComponentMobility::Movable);
	Orb->SetStaticMesh(SphereMesh.Get());
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Ripple = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ripple"));
	Ripple->SetupAttachment(SceneRoot);
	Ripple->SetMobility(EComponentMobility::Movable);
	Ripple->SetStaticMesh(CylinderMesh.Get());
	Ripple->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ripple->SetCastShadow(false);
}

void AEchoCrystal::BeginPlay()
{
	Super::BeginPlay();

	BaseLocation = GetActorLocation();

	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	UEchoArtSettings::Apply(Orb, Art.EchoOrb);
	UEchoArtSettings::Apply(Ripple, Art.EchoRipple, false);

	TArray<UMaterialInstanceDynamic*> Materials;
	EchoVisual::GetSurfaceMaterials(Orb, Materials);
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		EchoVisual::SetEmissive(Material, Color, 8.0f);
	}
	RippleMaterial = EchoVisual::MakeGlow(this, Art.EchoRipple.Material, Color, 2.0f, 1.0f);
	if (RippleMaterial)
	{
		Ripple->SetMaterial(0, RippleMaterial);
	}
}

void AEchoCrystal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	GrowTime += DeltaSeconds;
	const float Grow = FMath::SmoothStep(0.0f, 1.0f, GrowTime / FMath::Max(GrowSeconds, 0.1f));
	Orb->SetRelativeScale3D(UEchoArtSettings::Get().EchoOrb.Scale * FMath::Max(Grow, 0.01f));

	const float Time = GetWorld()->GetTimeSeconds();
	SetActorLocation(BaseLocation + FVector(0.0f, 0.0f, FMath::Sin(Time * 1.6f) * 12.0f - (1.0f - Grow) * 110.0f));

	const float Wave = FMath::Fmod(Time * 0.5f, 1.0f);
	Ripple->SetRelativeScale3D(FVector(0.5f + Wave * 3.0f, 0.5f + Wave * 3.0f, 0.01f));
	if (RippleMaterial)
	{
		RippleMaterial->SetScalarParameterValue(TEXT("Fade"), 1.0f - Wave);
	}
}

bool AEchoCrystal::CanInteract(const UEchoPlayerComponent* Player) const
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	return Garden && !Garden->IsCarrying();
}

void AEchoCrystal::Interact(UEchoPlayerComponent* Player)
{
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || Garden->IsCarrying())
	{
		return;
	}
	Garden->SetRegionState(RegionId, EEchoRegionState::Collected);
	Garden->SetCarried(RegionId);
	Garden->FireEvent(EchoEvents::EchoCollected, RegionId);
	Destroy();
}
