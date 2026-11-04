// Copyright Epic Games, Inc. All Rights Reserved.

#include "PlantActor.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

APlantActor::APlantActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	// The visible mesh never blocks: no player, camera or physics collision.
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);

	// Trunk blocks pawns and physics, but not the camera, so the third-person
	// camera does not jump in when passing behind a tree.
	Trunk = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Trunk"));
	Trunk->SetupAttachment(SceneRoot);
	Trunk->SetCollisionProfileName(TEXT("BlockAll"));
	Trunk->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Trunk->SetGenerateOverlapEvents(false);
	Trunk->SetCanEverAffectNavigation(true);

	// Crown only detects pawns.
	Crown = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Crown"));
	Crown->SetupAttachment(SceneRoot);
	Crown->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Crown->SetCollisionObjectType(ECC_WorldDynamic);
	Crown->SetCollisionResponseToAllChannels(ECR_Ignore);
	Crown->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Crown->SetGenerateOverlapEvents(true);
	Crown->SetCanEverAffectNavigation(false);
}

void APlantActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const float TrunkHalf = FMath::Max(TrunkHeight * 0.5f, TrunkRadius);
	Trunk->SetCapsuleSize(TrunkRadius, TrunkHalf);
	Trunk->SetRelativeLocation(FVector(0.0f, 0.0f, TrunkHalf));

	const float Bottom = FMath::Min(CrownBottom, CrownTop);
	const float Top = FMath::Max(CrownBottom, CrownTop);
	const float CrownHalf = FMath::Max((Top - Bottom) * 0.5f, CrownRadius);
	Crown->SetCapsuleSize(CrownRadius, CrownHalf);
	Crown->SetRelativeLocation(FVector(0.0f, 0.0f, (Top + Bottom) * 0.5f));

	Crown->OnComponentBeginOverlap.RemoveDynamic(this, &APlantActor::OnCrownBeginOverlap);
	Crown->OnComponentEndOverlap.RemoveDynamic(this, &APlantActor::OnCrownEndOverlap);
	Crown->OnComponentBeginOverlap.AddDynamic(this, &APlantActor::OnCrownBeginOverlap);
	Crown->OnComponentEndOverlap.AddDynamic(this, &APlantActor::OnCrownEndOverlap);
}

void APlantActor::OnCrownBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const ACharacter* Character = Cast<ACharacter>(OtherActor);
	UWorld* World = GetWorld();
	if (!Character || !World || OtherComp != Character->GetCapsuleComponent())
	{
		return;
	}
	if (UPlantSlowdownSubsystem* Slowdown = World->GetSubsystem<UPlantSlowdownSubsystem>())
	{
		Slowdown->Enter(Character->GetCharacterMovement(), this, LeafSpeedMultiplier);
	}
}

void APlantActor::OnCrownEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	const ACharacter* Character = Cast<ACharacter>(OtherActor);
	UWorld* World = GetWorld();
	if (!Character || !World || OtherComp != Character->GetCapsuleComponent())
	{
		return;
	}
	if (UPlantSlowdownSubsystem* Slowdown = World->GetSubsystem<UPlantSlowdownSubsystem>())
	{
		Slowdown->Leave(Character->GetCharacterMovement(), this);
	}
}

void UPlantSlowdownSubsystem::Enter(UCharacterMovementComponent* Movement, const APlantActor* Plant, float Multiplier)
{
	if (!Movement || !Plant)
	{
		return;
	}
	FSlowState* State = States.Find(Movement);
	if (!State)
	{
		State = &States.Add(Movement);
		State->BaseWalkSpeed = Movement->MaxWalkSpeed;
	}
	State->Plants.Add(Plant, FMath::Clamp(Multiplier, 0.01f, 1.0f));
	Apply(Movement, *State);
}

void UPlantSlowdownSubsystem::Leave(UCharacterMovementComponent* Movement, const APlantActor* Plant)
{
	FSlowState* State = Movement ? States.Find(Movement) : nullptr;
	if (!State)
	{
		return;
	}
	State->Plants.Remove(Plant);
	// Drop plants that were destroyed while the character stood in them.
	for (auto It = State->Plants.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (State->Plants.Num() == 0)
	{
		Movement->MaxWalkSpeed = State->BaseWalkSpeed;
		States.Remove(Movement);
		return;
	}
	Apply(Movement, *State);
}

void UPlantSlowdownSubsystem::Apply(UCharacterMovementComponent* Movement, const FSlowState& State)
{
	float Slowest = 1.0f;
	for (const TPair<TWeakObjectPtr<const APlantActor>, float>& Pair : State.Plants)
	{
		Slowest = FMath::Min(Slowest, Pair.Value);
	}
	Movement->MaxWalkSpeed = State.BaseWalkSpeed * Slowest;
}
