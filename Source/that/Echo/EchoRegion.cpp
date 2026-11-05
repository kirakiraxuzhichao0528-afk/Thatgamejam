// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoRegion.h"

#include "Components/BoxComponent.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoInteractables.h"
#include "Echo/EchoVisuals.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

static const FName EchoBaseColorName(TEXT("BaseColor"));

AEchoRegion::AEchoRegion()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	// Every part of the court is attached to this actor, so dragging it moves the whole court.
	SceneRoot->SetMobility(EComponentMobility::Static);

	EntryTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("EntryTrigger"));
	EntryTrigger->SetupAttachment(SceneRoot);
	EntryTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EntryTrigger->SetCollisionObjectType(ECC_WorldDynamic);
	EntryTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	EntryTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EntryTrigger->SetGenerateOverlapEvents(true);
	EntryTrigger->SetCanEverAffectNavigation(false);
}

void AEchoRegion::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	EntryTrigger->SetRelativeLocation(EntryCenter);
	EntryTrigger->SetBoxExtent(EntryExtent);
}

void AEchoRegion::BeginPlay()
{
	Super::BeginPlay();

	EntryTrigger->OnComponentBeginOverlap.AddDynamic(this, &AEchoRegion::OnEntryOverlap);

	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden)
	{
		return;
	}
	Garden->ResetBelowZ = ResetBelowZ;

	const EEchoRegionState State = Garden->GetRegionState(RegionId);
	if (State >= EEchoRegionState::Completed)
	{
		ApplySolvedLook(true);
		StartRestore(true);
		if (State == EEchoRegionState::Completed)
		{
			SpawnEcho();
		}
	}
}

void AEchoRegion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bHintPlaying)
	{
		HintElapsed += DeltaSeconds;
		if (HintElapsed >= GetHintSeconds())
		{
			bHintPlaying = false;
			OnHintFinished();
		}
	}
	if (HasListened() && !IsFinished() && !bHintPlaying && IsPlayerInCourt())
	{
		IdleTime += DeltaSeconds;
		if (IdleTime >= IdleHintSeconds)
		{
			IdleTime = 0.0f;
			FVector HintLocation;
			const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
			if (ShowIdleHint(HintLocation) && Garden)
			{
				if (USoundBase* Sound = Garden->GetSound(TEXT("Sfx_Hint")))
				{
					UGameplayStatics::PlaySoundAtLocation(this, Sound, HintLocation);
				}
			}
		}
	}
	if (RestoreTime >= 0.0f)
	{
		RestoreTime += DeltaSeconds;
		const float Alpha = FMath::Clamp(RestoreTime / FMath::Max(RestoreSeconds, 0.1f), 0.0f, 1.0f);
		ApplyRestore(FMath::SmoothStep(0.0f, 1.0f, Alpha));
		if (Alpha >= 1.0f)
		{
			RestoreTime = -1.0f;
		}
	}
}

void AEchoRegion::OnEntryOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bEntered && Cast<ACharacter>(OtherActor))
	{
		bEntered = true;
		if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
		{
			Garden->FireEvent(EchoEvents::RegionEnter, RegionId);
		}
	}
}

bool AEchoRegion::IsFinished() const
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	return Garden && Garden->GetRegionState(RegionId) >= EEchoRegionState::Completed;
}

bool AEchoRegion::HasListened() const
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	return Garden && Garden->GetRegionState(RegionId) >= EEchoRegionState::Solving;
}

bool AEchoRegion::IsPlayerInCourt() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	return Player && FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation()) <= FMath::Square(PlayRadius);
}

TArray<FEchoPolyline> AEchoRegion::MakeWorldLines(const TArray<FEchoPolyline>& Lines) const
{
	TArray<FEchoPolyline> World = Lines;
	const FTransform& ToWorld = GetActorTransform();
	for (FEchoPolyline& Line : World)
	{
		for (FVector& Point : Line.Points)
		{
			Point = ToWorld.TransformPosition(Point);
		}
	}
	return World;
}

bool AEchoRegion::CanListen() const
{
	return !IsFinished() && !bHintPlaying;
}

bool AEchoRegion::CanOperate() const
{
	return HasListened() && !IsFinished() && !(bLockInputDuringHint && bHintPlaying);
}

void AEchoRegion::RefuseOperation()
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		if (!HasListened())
		{
			Garden->Say(EEchoLine::Toast, TEXT("TOAST_NOT_LISTEN"), 3.0f);
			Garden->PlaySound2D(TEXT("Sfx_Error"));
		}
	}
}

void AEchoRegion::StartListen()
{
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || !CanListen())
	{
		return;
	}
	Garden->SetRegionState(RegionId, EEchoRegionState::Solving);
	Garden->FireEvent(EchoEvents::ListenStart, RegionId);
	NoteProgress();
	PlayHint();
	OnListenStarted();
}

void AEchoRegion::PlayHint()
{
	bHintPlaying = true;
	HintElapsed = 0.0f;
}

void AEchoRegion::CompletePuzzle()
{
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || IsFinished())
	{
		return;
	}
	Garden->SetRegionState(RegionId, EEchoRegionState::Completed);
	bHintPlaying = false;
	ApplySolvedLook(false);
	StartRestore(false);
	Garden->FireEvent(EchoEvents::PuzzleDone, RegionId);
	SpawnEcho();
	Garden->FireEvent(EchoEvents::EchoSpawned, RegionId);
}

void AEchoRegion::SpawnEcho()
{
	if (SpawnedEcho)
	{
		return;
	}
	const FTransform Where(GetActorTransform().TransformPosition(EchoLocation));
	AEchoCrystal* Echo = GetWorld()->SpawnActorDeferred<AEchoCrystal>(AEchoCrystal::StaticClass(), Where, this);
	if (Echo)
	{
		Echo->RegionId = RegionId;
		Echo->Color = EchoVisual::FeedbackColor(EEchoFeedback::Echo);
		Echo->FinishSpawning(Where);
		SpawnedEcho = Echo;
	}
}

void AEchoRegion::StartRestore(bool bInstant)
{
	if (RestoreMaterials.Num() == 0)
	{
		for (const FEchoRestoreGroup& Group : RestoreGroups)
		{
			TArray<UMaterialInstanceDynamic*> Found;
			EchoVisual::GetSurfaceMaterials(Group.Actors, Found);
			for (UMaterialInstanceDynamic* Material : Found)
			{
				FLinearColor Start(0.55f, 0.55f, 0.55f);
				Material->GetVectorParameterValue(FHashedMaterialParameterInfo(EchoBaseColorName), Start);
				RestoreMaterials.Add(Material);
				RestoreFrom.Add(Start);
				RestoreTo.Add(Group.Color);
			}
		}
	}
	if (bInstant)
	{
		ApplyRestore(1.0f);
		RestoreTime = -1.0f;
	}
	else
	{
		RestoreTime = 0.0f;
	}
}

void AEchoRegion::ApplyRestore(float Alpha)
{
	for (int32 Index = 0; Index < RestoreMaterials.Num(); ++Index)
	{
		if (RestoreMaterials[Index])
		{
			RestoreMaterials[Index]->SetVectorParameterValue(EchoBaseColorName, FMath::Lerp(RestoreFrom[Index], RestoreTo[Index], Alpha));
		}
	}
}

void AEchoRegion::ResetPuzzle()
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->ResetRegion(RegionId);
	}
	if (SpawnedEcho)
	{
		SpawnedEcho->Destroy();
		SpawnedEcho = nullptr;
	}
	bHintPlaying = false;
	RestoreTime = -1.0f;
	ApplyRestore(0.0f);
	ApplyResetLook();
}

void AEchoRegion::DebugSolve()
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->SetRegionState(RegionId, EEchoRegionState::Solving);
	}
	ApplyDebugAnswer();
	CompletePuzzle();
}

FString AEchoRegion::GetDebugText() const
{
	return FString::Printf(TEXT("%s listened=%d hint=%d"), *RegionId.ToString(), HasListened(), bHintPlaying);
}
