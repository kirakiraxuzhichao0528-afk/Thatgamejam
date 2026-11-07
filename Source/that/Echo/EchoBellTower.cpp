// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoBellTower.h"

#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Echo/EchoArtSettings.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoPlayerComponent.h"
#include "Echo/EchoShell.h"
#include "Echo/EchoVisuals.h"
#include "Sound/SoundClass.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Quartz/QuartzSubsystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "that.h"

static const int32 EchoRingCount = 4;
// Smaller than the inner edge of the stairs, so the terrace never blocks the last steps from above.
static const float EchoTerraceRadius = 880.0f;
static const float EchoFlightSeconds = 1.5f;
static const float EchoRingMeshRadius = 100.0f; // SM_EchoRing is modelled at this radius
static const float EchoSlotHeight = 80.0f;

AEchoFinalePoint::AEchoFinalePoint()
{
	PromptKey = TEXT("FINALE_PLAY_PROMPT");
	HoldSeconds = 1.5f;
	InteractRadius = 700.0f;
}

bool AEchoFinalePoint::CanInteract(const UEchoPlayerComponent* Player) const
{
	return !bUsed;
}

void AEchoFinalePoint::Interact(UEchoPlayerComponent* Player)
{
	bUsed = true;
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->FireEvent(EchoEvents::FinalePlayed);
	}
}

AEchoDeliverySlot::AEchoDeliverySlot()
{
	PromptKey = TEXT("UI_HINT_DEPOSIT");
	InteractRadius = 260.0f;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderMesh(EchoAssets::Cylinder);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(CylinderMesh.Get());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Range->SetRelativeLocation(FVector(0.0f, 0.0f, EchoSlotHeight));
}

void AEchoDeliverySlot::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AEchoDeliverySlot::ApplyArt()
{
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	const FName Wood(TEXT("Wood"));
	const FName Water(TEXT("Water"));
	UEchoArtSettings::Apply(Mesh, RegionId == Wood ? Art.SlotWood : RegionId == Water ? Art.SlotWater : Art.SlotWind);
}

void AEchoDeliverySlot::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();

	TArray<UMaterialInstanceDynamic*> Found;
	EchoVisual::GetSurfaceMaterials(Mesh, Found);
	Material = Found.Num() > 0 ? Found[0] : nullptr;

	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		const int32 VoiceIndex = Garden->FindVoice(RegionId);
		if (Material && Material->Parent == LoadObject<UMaterialInterface>(nullptr, EchoAssets::SurfaceMaterial) && VoiceIndex != INDEX_NONE)
		{
			// Each slot keeps a dim tint of its voice, so the three can be told apart.
			Material->SetVectorParameterValue(TEXT("BaseColor"), Garden->GetVoices()[VoiceIndex].Color * 0.45f);
		}
		VoiceHandle = Garden->OnVoiceChanged.AddUObject(this, &AEchoDeliverySlot::OnVoiceChanged);
	}
	RefreshLook();
}

void AEchoDeliverySlot::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->OnVoiceChanged.Remove(VoiceHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AEchoDeliverySlot::CanInteract(const UEchoPlayerComponent* Player) const
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || !Tower || Tower->IsDelivering() || Garden->GetCarriedRegion() != RegionId)
	{
		return false;
	}
	const int32 VoiceIndex = Garden->FindVoice(RegionId);
	return VoiceIndex != INDEX_NONE && !Garden->GetVoices()[VoiceIndex].bUnlocked;
}

void AEchoDeliverySlot::Interact(UEchoPlayerComponent* Player)
{
	if (Tower && CanInteract(Player))
	{
		Tower->DeliverFrom(Player);
	}
}

void AEchoDeliverySlot::SetPlayerNear(bool bNear)
{
	if (bNear && !bPlayerNear)
	{
		if (const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
		{
			Garden->PlaySound2D(TEXT("Tower_Available"));
		}
	}
	bPlayerNear = bNear;
	RefreshLook();
}

void AEchoDeliverySlot::OnVoiceChanged(int32 VoiceIndex, bool bUnlocked)
{
	RefreshLook();
}

void AEchoDeliverySlot::RefreshLook()
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	const int32 VoiceIndex = Garden ? Garden->FindVoice(RegionId) : INDEX_NONE;
	if (!Material || VoiceIndex == INDEX_NONE)
	{
		return;
	}
	const FEchoVoice& Voice = Garden->GetVoices()[VoiceIndex];
	if (Voice.bUnlocked)
	{
		EchoVisual::SetEmissive(Material, Voice.Color, 6.0f);
	}
	else if (bPlayerNear)
	{
		EchoVisual::SetEmissive(Material, EchoVisual::FeedbackColor(EEchoFeedback::Available), 4.0f);
	}
	else
	{
		EchoVisual::SetEmissive(Material, FLinearColor::Black, 0.0f);
	}
}

AEchoBellTower::AEchoBellTower()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> SphereMesh(EchoAssets::Sphere);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderMesh(EchoAssets::Cylinder);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CubeMesh(EchoAssets::Cube);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	TowerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TowerMesh"));
	TowerMesh->SetupAttachment(SceneRoot);
	TowerMesh->SetMobility(EComponentMobility::Movable);
	TowerMesh->SetCollisionProfileName(TEXT("BlockAll"));

	for (int32 Index = 0; Index < EchoRingCount; ++Index)
	{
		UStaticMeshComponent* Ring = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Ring%d"), Index));
		Ring->SetupAttachment(SceneRoot);
		Ring->SetMobility(EComponentMobility::Movable);
		Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ring->SetCastShadow(false);
		Rings.Add(Ring);
	}

	Stairs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Stairs"));
	Stairs->SetupAttachment(SceneRoot);
	Stairs->SetMobility(EComponentMobility::Movable);
	Stairs->SetStaticMesh(CubeMesh.Get());
	Stairs->SetCollisionProfileName(TEXT("BlockAll"));
	Stairs->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Terrace = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Terrace"));
	Terrace->SetupAttachment(SceneRoot);
	Terrace->SetStaticMesh(CylinderMesh.Get());
	Terrace->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Terrace->SetHiddenInGame(true);

	Flyer = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flyer"));
	Flyer->SetupAttachment(SceneRoot);
	Flyer->SetMobility(EComponentMobility::Movable);
	Flyer->SetStaticMesh(SphereMesh.Get());
	Flyer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flyer->SetCastShadow(false);
	Flyer->SetHiddenInGame(true);
	Flyer->SetRelativeScale3D(FVector(0.4f));
}

void AEchoBellTower::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();

	Terrace->SetRelativeLocation(FVector(0.0f, 0.0f, TowerHeight));
	Terrace->SetRelativeScale3D(FVector(EchoTerraceRadius / 50.0f, EchoTerraceRadius / 50.0f, 0.4f));
}

void AEchoBellTower::ApplyArt()
{
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	if (!TowerMesh->GetStaticMesh())
	{
		TowerMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, EchoAssets::TowerMesh));
	}
	UEchoArtSettings::Apply(TowerMesh, Art.Tower, false);
	if (const UStaticMesh* Mesh = TowerMesh->GetStaticMesh())
	{
		const FBox Bounds = Mesh->GetBoundingBox();
		const float SourceHeight = FMath::Max(Bounds.GetSize().Z, 1.0f);
		TowerMesh->SetRelativeScale3D(Art.Tower.Scale * (TowerHeight / SourceHeight));
		TowerMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -Bounds.Min.Z * TowerHeight / SourceHeight) + Art.Tower.Offset);
	}

	for (int32 Index = 0; Index < Rings.Num(); ++Index)
	{
		const float Radius = RingRadii.IsValidIndex(Index) ? RingRadii[Index] : 800.0f;
		const float Height = RingHeights.IsValidIndex(Index) ? RingHeights[Index] : 500.0f;
		if (!Rings[Index]->GetStaticMesh())
		{
			Rings[Index]->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, EchoAssets::RingMesh));
		}
		UEchoArtSettings::Apply(Rings[Index], Art.TowerRing, false);
		if (Art.RingMaterials.IsValidIndex(Index) && Art.RingMaterials[Index])
		{
			Rings[Index]->SetMaterial(0, Art.RingMaterials[Index]);
		}
		Rings[Index]->SetRelativeLocation(FVector(0.0f, 0.0f, Height));
		Rings[Index]->SetRelativeScale3D(Art.TowerRing.Scale * (Radius / EchoRingMeshRadius));
	}
	ApplyRingRotation(RingYaw);
	UEchoArtSettings::Apply(Flyer, Art.EchoOrb, false);
}

void AEchoBellTower::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();

	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden)
	{
		return;
	}
	for (UStaticMeshComponent* Ring : Rings)
	{
		TArray<UMaterialInstanceDynamic*> Found;
		EchoVisual::GetSurfaceMaterials(Ring, Found);
		RingMaterials.Add(Found.Num() > 0 ? Found[0] : nullptr);
	}
	TArray<UMaterialInstanceDynamic*> FlyerFound;
	EchoVisual::GetSurfaceMaterials(Flyer, FlyerFound);
	FlyerMaterial = FlyerFound.Num() > 0 ? FlyerFound[0] : nullptr;

	const TArray<FEchoVoice>& Voices = Garden->GetVoices();
	for (int32 Index = 0; Index < Voices.Num(); ++Index)
	{
		LightRing(Index, Voices[Index].bUnlocked);
	}
	StartMusic();
	VoiceHandle = Garden->OnVoiceChanged.AddUObject(this, &AEchoBellTower::OnVoiceChanged);
	CheckStairs(true);
}

void AEchoBellTower::StartMusic()
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	const TArray<FEchoVoice>& Voices = Garden->GetVoices();

	UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(GetWorld());
	FQuartzClockSettings ClockSettings;
	MusicClock = Quartz ? Quartz->CreateNewClock(this, TEXT("EchoMusic"), ClockSettings, true) : nullptr;

	FQuartzQuantizationBoundary Boundary;
	Boundary.Quantization = EQuartzCommandQuantization::Bar;
	Boundary.bFireOnClockStart = true;
	const FOnQuartzCommandEventBP NoEvent;

	Stems.SetNum(Voices.Num());
	for (int32 Index = 0; Index < Voices.Num(); ++Index)
	{
		USoundBase* Sound = Garden->GetSound(Voices[Index].StemKey);
		UAudioComponent* Stem = Sound ? UGameplayStatics::CreateSound2D(this, Sound, 1.0f, 1.0f, 0.0f, nullptr, true, false) : nullptr;
		Stems[Index] = Stem;
		if (!Stem)
		{
			continue;
		}
		// The music slider drives this class, and the music plays on under the pause menu so the slider can be heard.
		if (const UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
		{
			Stem->SoundClassOverride = Shell->GetMusicClass();
		}
		Stem->bIsUISound = true;
		// Silent stems keep playing, so a voice that opens later is already in time.
		const float Volume = Voices[Index].bUnlocked ? 1.0f : 0.001f;
		if (MusicClock)
		{
			UQuartzClockHandle* Clock = MusicClock;
			Stem->PlayQuantized(this, Clock, Boundary, NoEvent, 0.0f, 0.5f, Volume);
		}
		else
		{
			Stem->FadeIn(0.5f, Volume);
		}
	}
	if (MusicClock)
	{
		UQuartzClockHandle* Clock = MusicClock;
		MusicClock->StartClock(this, Clock);
	}
}

void AEchoBellTower::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->OnVoiceChanged.Remove(VoiceHandle);
	}
	for (UAudioComponent* Stem : Stems)
	{
		if (Stem)
		{
			Stem->Stop();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AEchoBellTower::DeliverFrom(UEchoPlayerComponent* Player)
{
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || !Player || IsDelivering())
	{
		return;
	}
	// Set first: the voice-changed event below must leave the ring dark until the echo arrives.
	ShowVoice = Garden->FindVoice(Garden->GetCarriedRegion());
	if (Garden->DeliverCarried() == INDEX_NONE)
	{
		ShowVoice = INDEX_NONE;
		return;
	}
	Garden->PlaySound2D(TEXT("Tower_Deliver"));

	ShowTime = 0.0f;
	bRingLitInShow = false;
	FlyFrom = Player->GetOwner()->GetActorLocation();
	Flyer->SetWorldLocation(FlyFrom);
	Flyer->SetHiddenInGame(false);
	if (FlyerMaterial)
	{
		EchoVisual::SetEmissive(FlyerMaterial, EchoVisual::FeedbackColor(EEchoFeedback::Echo), 10.0f);
	}
}

void AEchoBellTower::ApplyRingRotation(float Yaw)
{
	for (int32 Index = 0; Index < Rings.Num(); ++Index)
	{
		// Neighbouring rings lean and turn in opposite directions.
		const float Sign = Index % 2 == 0 ? 1.0f : -1.0f;
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(Sign * Yaw + Index * 70.0f));
		const FQuat Lean(FVector::ForwardVector, FMath::DegreesToRadians(RingTilt));
		Rings[Index]->SetRelativeRotation(Turn * Lean);
	}
}

FVector AEchoBellTower::GetRingWorldLocation(int32 VoiceIndex) const
{
	return Rings.IsValidIndex(VoiceIndex) ? Rings[VoiceIndex]->GetComponentLocation() : GetActorLocation();
}

void AEchoBellTower::OnVoiceChanged(int32 VoiceIndex, bool bUnlocked)
{
	if (VoiceIndex == ShowVoice && bUnlocked)
	{
		return;
	}
	LightRing(VoiceIndex, bUnlocked);
	SetVoiceAudible(VoiceIndex, bUnlocked, bUnlocked ? VoiceFadeSeconds : 1.0f);
	CheckStairs(false);
}

void AEchoBellTower::LightRing(int32 VoiceIndex, bool bLit)
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (Garden && RingMaterials.IsValidIndex(VoiceIndex) && Garden->GetVoices().IsValidIndex(VoiceIndex))
	{
		EchoVisual::SetEmissive(RingMaterials[VoiceIndex], Garden->GetVoices()[VoiceIndex].Color, bLit ? 6.0f : 0.0f);
	}
}

void AEchoBellTower::SetVoiceAudible(int32 VoiceIndex, bool bAudible, float FadeSeconds)
{
	UE_LOG(Logthat, Log, TEXT("Echo stem: %d %d %.2f"), VoiceIndex, bAudible ? 1 : 0, FadeSeconds);
	if (Stems.IsValidIndex(VoiceIndex) && Stems[VoiceIndex])
	{
		Stems[VoiceIndex]->AdjustVolume(FadeSeconds, bAudible ? 1.0f : 0.001f);
	}
}

int32 AEchoBellTower::GetStairStepCount() const
{
	return FMath::CeilToInt(TowerHeight / FMath::Max(StairRise, 5.0f));
}

void AEchoBellTower::CheckStairs(bool bInstant)
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!bBuildStairs || bStairsStarted || !Garden || !Garden->AreAllDelivered())
	{
		return;
	}
	bStairsStarted = true;
	if (bInstant)
	{
		while (StairStepsBuilt < GetStairStepCount())
		{
			AddStairStep();
		}
		FinishStairs();
	}
}

void AEchoBellTower::AddStairStep()
{
	const float Yaw = StairStartYaw + StairStepsBuilt * StairStepAngle;
	const FVector Direction = FRotator(0.0f, Yaw, 0.0f).Vector();
	// Steps overlap a little so the climb has no gaps; the cube is 100 cm with its origin in the middle.
	const FVector Location = Direction * StairRadius + FVector(0.0f, 0.0f, (StairStepsBuilt + 1) * StairRise - 15.0f);
	const FVector Scale(3.2f, FMath::DegreesToRadians(StairStepAngle) * StairRadius / 100.0f + 0.6f, 0.3f);
	Stairs->AddInstance(FTransform(FRotator(0.0f, Yaw, 0.0f), Location, Scale));
	++StairStepsBuilt;
}

void AEchoBellTower::FinishStairs()
{
	bStairsFinished = true;
	Terrace->SetHiddenInGame(false);
	Terrace->SetCollisionProfileName(TEXT("BlockAll"));
	Terrace->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	FinalePoint = GetWorld()->SpawnActor<AEchoFinalePoint>(GetActorLocation() + FVector(0.0f, 0.0f, TowerHeight + 120.0f), FRotator::ZeroRotator);
}

void AEchoBellTower::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden)
	{
		return;
	}

	if (Garden->AreAllDelivered())
	{
		RingYaw = FMath::Fmod(RingYaw + RingTurnSpeed * DeltaSeconds, 360.0f);
		ApplyRingRotation(RingYaw);
	}

	if (ShowVoice != INDEX_NONE)
	{
		ShowTime += DeltaSeconds;
		const float Alpha = FMath::Clamp(ShowTime / EchoFlightSeconds, 0.0f, 1.0f);
		const FVector Target = GetRingWorldLocation(ShowVoice);
		Flyer->SetWorldLocation(FMath::Lerp(FlyFrom, Target, FMath::SmoothStep(0.0f, 1.0f, Alpha)) + FVector(0.0f, 0.0f, FMath::Sin(Alpha * PI) * 200.0f));
		if (Alpha >= 1.0f && !bRingLitInShow)
		{
			bRingLitInShow = true;
			Flyer->SetHiddenInGame(true);
			LightRing(ShowVoice, true);
			SetVoiceAudible(ShowVoice, true, VoiceFadeSeconds);
		}
		if (ShowTime >= DeliverySeconds)
		{
			ShowVoice = INDEX_NONE;
			if (bBuildStairs && !bStairsStarted && Garden->AreAllDelivered())
			{
				Garden->Say(EEchoLine::Toast, TEXT("FINALE_STAIRS_OPEN"), 8.0f);
			}
			CheckStairs(false);
		}
	}

	if (bStairsStarted && !bStairsFinished)
	{
		const int32 StepCount = GetStairStepCount();
		StairTimer += DeltaSeconds;
		const float StepSeconds = FMath::Max(StairBuildSeconds, 0.1f) / StepCount;
		while (StairTimer >= StepSeconds && StairStepsBuilt < StepCount)
		{
			StairTimer -= StepSeconds;
			AddStairStep();
		}
		if (StairStepsBuilt >= StepCount)
		{
			FinishStairs();
		}
	}
}
