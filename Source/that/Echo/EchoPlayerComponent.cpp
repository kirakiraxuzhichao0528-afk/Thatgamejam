// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoPlayerComponent.h"

#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Echo/EchoArtSettings.h"
#include "Echo/EchoBellTower.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoHudWidget.h"
#include "Echo/EchoInteractables.h"
#include "Echo/EchoRegion.h"
#include "Echo/EchoShell.h"
#include "Echo/EchoUIStyle.h"
#include "Echo/EchoVisuals.h"
#include "thatCharacter.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "TimerManager.h"

static const float HazardGraceSeconds = 0.35f;
static const float ResetFadeSeconds = 0.35f;
static const float RippleSeconds = 1.25f;
static const float RippleRingDelay = 0.25f;
static const float RippleRadius = 700.0f;
static const float GuideIntervalSeconds = 3.5f;
static const float GuideFlightSeconds = 1.6f;
static const float GuideBeadGap = 0.09f;
static const float GuideDistance = 800.0f;
static const int32 GuideBeadsPerColor = 4;

static TAutoConsoleVariable<int32> CVarEchoDebug(TEXT("Echo.Debug"), 0, TEXT("1 shows region states, device directions and tree input on screen."));

UEchoPlayerComponent::UEchoPlayerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

ACharacter* UEchoPlayerComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

const AActor* UEchoPlayerComponent::GetStandingOnActor() const
{
	const ACharacter* Character = GetCharacter();
	const UPrimitiveComponent* Base = Character ? Character->GetMovementBase() : nullptr;
	return Base ? Base->GetOwner() : nullptr;
}

void UEchoPlayerComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	LastSafeLocation = Character->GetActorLocation();

	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden)
	{
		return;
	}
	if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		Hud = CreateWidget<UEchoHudWidget>(Controller, UEchoHudWidget::StaticClass());
		if (Hud)
		{
			Hud->AddToViewport(10);
			Garden->SetHud(Hud);
		}
	}
	CarriedHandle = Garden->OnCarriedChanged.AddUObject(this, &UEchoPlayerComponent::OnCarriedChanged);
	OnCarriedChanged(Garden->GetCarriedRegion());
	// The shell shows the main menu first and sends PlayerSpawned when play starts.
	if (UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
	{
		Shell->OnPlayerReady(this);
	}
	else
	{
		Garden->FireEvent(EchoEvents::PlayerSpawned);
	}
}

void UEchoPlayerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->OnCarriedChanged.Remove(CarriedHandle);
	}
	if (Hud)
	{
		Hud->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void UEchoPlayerComponent::SetupInput(UEnhancedInputComponent* Input)
{
	const ACharacter* Character = GetCharacter();
	const APlayerController* Controller = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!Input || !Controller)
	{
		return;
	}

	if (!InteractAction)
	{
		InteractAction = NewObject<UInputAction>(this, TEXT("IA_EchoInteract"));
		InteractAction->ValueType = EInputActionValueType::Boolean;
		InteractContext = NewObject<UInputMappingContext>(this, TEXT("IMC_EchoInteract"));
		InteractContext->MapKey(InteractAction, EKeys::E);
		InteractContext->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Right);
		PauseAction = NewObject<UInputAction>(this, TEXT("IA_EchoPause"));
		PauseAction->ValueType = EInputActionValueType::Boolean;
		InteractContext->MapKey(PauseAction, EKeys::Escape);
		InteractContext->MapKey(PauseAction, EKeys::Gamepad_Special_Right);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(InteractContext, 1);
	}
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &UEchoPlayerComponent::OnInteractStarted);
	Input->BindAction(InteractAction, ETriggerEvent::Completed, this, &UEchoPlayerComponent::OnInteractCompleted);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &UEchoPlayerComponent::OnPausePressed);
}

void UEchoPlayerComponent::OnPausePressed()
{
	if (UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
	{
		Shell->TogglePause();
	}
}

TArray<FKey> UEchoPlayerComponent::GetActionKeys(EEchoInputAction Action, bool bGamepad) const
{
	TArray<const UInputAction*> Actions;
	const AthatCharacter* Character = Cast<AthatCharacter>(GetOwner());
	switch (Action)
	{
	case EEchoInputAction::Move:
		Actions.Add(Character ? Character->GetMoveAction() : nullptr);
		break;
	case EEchoInputAction::Look:
		Actions.Add(Character ? Character->GetLookAction() : nullptr);
		Actions.Add(Character ? Character->GetMouseLookAction() : nullptr);
		break;
	case EEchoInputAction::Jump:
		Actions.Add(Character ? Character->GetJumpAction() : nullptr);
		break;
	case EEchoInputAction::Interact:
		Actions.Add(InteractAction);
		break;
	case EEchoInputAction::Pause:
		Actions.Add(PauseAction);
		break;
	}

	TArray<FKey> Keys;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
	if (!Subsystem)
	{
		return Keys;
	}
	for (const UInputAction* Each : Actions)
	{
		if (!Each)
		{
			continue;
		}
		for (const FKey& Key : Subsystem->QueryKeysMappedToAction(Each))
		{
			if (Key.IsGamepadKey() == bGamepad)
			{
				Keys.AddUnique(Key);
			}
		}
	}
	return Keys;
}

void UEchoPlayerComponent::StartBasics()
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Garden || Garden->AreBasicsDone() || BasicsStep != 0)
	{
		return;
	}
	BasicsStep = 1;
	// Leave the opening line a moment to itself before the first hint.
	BasicsWait = 1.5f;
	BasicsShown = 0.0f;
	BasicsAmount = 0.0f;
	BasicsLastLocation = GetOwner()->GetActorLocation();
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		BasicsLastRotation = Pawn->GetControlRotation();
	}
}

void UEchoPlayerComponent::UpdateBasics(float DeltaTime)
{
	if (BasicsStep < 1 || BasicsStep > 3)
	{
		return;
	}
	if (BasicsWait > 0.0f)
	{
		BasicsWait -= DeltaTime;
		BasicsLastLocation = GetOwner()->GetActorLocation();
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			BasicsLastRotation = Pawn->GetControlRotation();
		}
		return;
	}
	BasicsShown += DeltaTime;
	const ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	bool bDone = false;
	if (BasicsStep == 1)
	{
		// Three metres of walking.
		const FVector Location = Character->GetActorLocation();
		BasicsAmount += FVector::Dist2D(Location, BasicsLastLocation);
		BasicsLastLocation = Location;
		bDone = BasicsAmount >= 300.0f;
	}
	else if (BasicsStep == 2)
	{
		// A quarter turn of the camera, either axis.
		const FRotator Rotation = Character->GetControlRotation();
		BasicsAmount += FMath::Abs(FRotator::NormalizeAxis(Rotation.Yaw - BasicsLastRotation.Yaw)) + FMath::Abs(FRotator::NormalizeAxis(Rotation.Pitch - BasicsLastRotation.Pitch));
		BasicsLastRotation = Rotation;
		bDone = BasicsAmount >= 90.0f;
	}
	else
	{
		bDone = Character->GetCharacterMovement()->IsFalling() && Character->GetVelocity().Z > 100.0f;
	}
	// Each hint stays at least a second, so a player already moving still sees it.
	if (bDone && BasicsShown >= 1.0f)
	{
		++BasicsStep;
		BasicsWait = 0.6f;
		BasicsShown = 0.0f;
		BasicsAmount = 0.0f;
		if (BasicsStep > 3)
		{
			if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
			{
				Garden->SetBasicsDone();
			}
		}
	}
}

void UEchoPlayerComponent::UpdatePrompt(float DeltaTime)
{
	PressedTime = FMath::Max(PressedTime - DeltaTime, 0.0f);
	if (!Hud)
	{
		return;
	}
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	const UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	const bool bGamepad = Shell && Shell->IsUsingGamepad();
	FEchoPromptView View;
	if (const AEchoInteractable* Target = Focus.Get())
	{
		// The nearest thing to use always wins over the opening hints.
		View.Keys = GetActionKeys(EEchoInputAction::Interact, bGamepad);
		View.Icon = EchoUI::PromptGlyph(Target->GetPromptKey());
		View.bHold = Target->HoldSeconds > 0.0f;
		View.bPressed = bHolding || PressedTime > 0.0f;
		View.Verb = Garden ? Garden->GetText(Target->GetPromptKey()) : FText::GetEmpty();
	}
	else if (BasicsStep >= 1 && BasicsStep <= 3 && BasicsWait <= 0.0f && Garden)
	{
		static const EEchoInputAction Actions[] = {EEchoInputAction::Move, EEchoInputAction::Look, EEchoInputAction::Jump};
		static const TCHAR* const Verbs[] = {TEXT("UI_TUTORIAL_MOVE"), TEXT("UI_TUTORIAL_LOOK"), TEXT("UI_TUTORIAL_JUMP")};
		View.Keys = GetActionKeys(Actions[BasicsStep - 1], bGamepad);
		View.Verb = Garden->GetText(Verbs[BasicsStep - 1]);
	}
	Hud->SetPrompt(View);
}

void UEchoPlayerComponent::AddNearby(AEchoInteractable* Interactable)
{
	Nearby.AddUnique(Interactable);
}

void UEchoPlayerComponent::RemoveNearby(AEchoInteractable* Interactable)
{
	Nearby.Remove(Interactable);
	if (Focus == Interactable)
	{
		Interactable->SetPlayerNear(false);
		Focus = nullptr;
		bHolding = false;
	}
}

void UEchoPlayerComponent::OnInteractStarted()
{
	AEchoInteractable* Target = Focus.Get();
	if (!Target)
	{
		return;
	}
	PressedTime = 0.15f;
	if (Target->HoldSeconds > 0.0f)
	{
		bHolding = true;
		HoldTime = 0.0f;
	}
	else
	{
		Target->Interact(this);
	}
}

void UEchoPlayerComponent::OnInteractCompleted()
{
	bHolding = false;
	HoldTime = 0.0f;
}

void UEchoPlayerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateFocus();
	UpdateHold(DeltaTime);
	UpdateSafeGround(DeltaTime);
	UpdateCarriedOrb();
	UpdateGuide(DeltaTime);
	UpdateRipple(DeltaTime);
	if (UMaterialParameterCollection* Parameters = LoadObject<UMaterialParameterCollection>(nullptr, EchoAssets::ArtParameters, nullptr, LOAD_NoWarn))
	{
		// Grass leans away from the player.
		UKismetMaterialLibrary::SetVectorParameterValue(this, Parameters, TEXT("PlayerPosition"), FLinearColor(GetOwner()->GetActorLocation()));
	}
	UpdateBasics(DeltaTime);
	UpdatePrompt(DeltaTime);
	if (Hud)
	{
		Hud->UpdateLines(DeltaTime);
	}
	UpdateDebug();
}

void UEchoPlayerComponent::UpdateFocus()
{
	const FVector Location = GetOwner()->GetActorLocation();
	AEchoInteractable* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (int32 Index = Nearby.Num() - 1; Index >= 0; --Index)
	{
		AEchoInteractable* Candidate = Nearby[Index].Get();
		if (!Candidate)
		{
			Nearby.RemoveAt(Index);
			continue;
		}
		const float Distance = FVector::DistSquared(Location, Candidate->GetActorLocation());
		if (Distance < BestDistance && Candidate->CanInteract(this))
		{
			Best = Candidate;
			BestDistance = Distance;
		}
	}

	// Another echo within reach while one is already carried: say why it cannot be taken, once per approach.
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	bool bBlockedEcho = false;
	if (Garden && Garden->IsCarrying())
	{
		for (const TWeakObjectPtr<AEchoInteractable>& Each : Nearby)
		{
			bBlockedEcho |= Each.IsValid() && Each->IsA<AEchoCrystal>();
		}
	}
	if (bBlockedEcho && !bNearBlockedEcho)
	{
		Garden->Say(EEchoLine::Toast, TEXT("TOAST_CARRY_FULL"), 4.0f);
	}
	bNearBlockedEcho = bBlockedEcho;
	if (Focus != Best)
	{
		if (AEchoInteractable* Previous = Focus.Get())
		{
			Previous->SetPlayerNear(false);
		}
		if (Best)
		{
			Best->SetPlayerNear(true);
		}
		Focus = Best;
		bHolding = false;
	}
}

void UEchoPlayerComponent::UpdateHold(float DeltaTime)
{
	AEchoInteractable* Target = Focus.Get();
	if (bHolding && Target)
	{
		HoldTime += DeltaTime;
		if (HoldTime >= Target->HoldSeconds)
		{
			bHolding = false;
			Target->Interact(this);
		}
	}
}

void UEchoPlayerComponent::UpdateSafeGround(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	if (!Character || !Garden)
	{
		return;
	}
	if (bResetting)
	{
		return;
	}
	const FVector Location = Character->GetActorLocation();
	// A short touch of the water is forgiven, so a player hopping between lotus leaves is not sent back.
	const bool bOnHazard = IsOnHazardGround();
	HazardTime = bOnHazard ? HazardTime + DeltaTime : 0.0f;
	if (Location.Z < Garden->ResetBelowZ || HazardTime >= HazardGraceSeconds)
	{
		StartSafeReset();
		return;
	}
	SafeTimer += DeltaTime;
	const UPrimitiveComponent* Base = Character->GetMovementBase();
	const bool bOnStaticGround = Base && Base->Mobility != EComponentMobility::Movable && !bOnHazard;
	if (SafeTimer >= 0.5f && Character->GetCharacterMovement()->IsMovingOnGround() && bOnStaticGround)
	{
		SafeTimer = 0.0f;
		LastSafeLocation = Location;
	}
}

bool UEchoPlayerComponent::IsOnHazardGround() const
{
	const AActor* Ground = GetStandingOnActor();
	if (!Ground)
	{
		return false;
	}
	for (TActorIterator<AEchoRegion> It(GetWorld()); It; ++It)
	{
		if (It->IsHazardGround(Ground))
		{
			return true;
		}
	}
	return false;
}

void UEchoPlayerComponent::StartSafeReset()
{
	ACharacter* Character = GetCharacter();
	APlayerController* Controller = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!Controller)
	{
		FinishSafeReset();
		return;
	}
	bResetting = true;
	Character->DisableInput(Controller);
	if (Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, ResetFadeSeconds, FLinearColor::Black, false, true);
	}
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer, this, &UEchoPlayerComponent::FinishSafeReset, ResetFadeSeconds, false);
}

void UEchoPlayerComponent::FinishSafeReset()
{
	bResetting = false;
	HazardTime = 0.0f;
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->TeleportTo(LastSafeLocation, Character->GetActorRotation(), false, true);
	if (APlayerController* Controller = Cast<APlayerController>(Character->GetController()))
	{
		Character->EnableInput(Controller);
		if (Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, ResetFadeSeconds, FLinearColor::Black, false, false);
		}
	}
}

void UEchoPlayerComponent::PlayListenRipple()
{
	if (RippleRings.Num() == 0)
	{
		const UEchoArtSettings& Art = UEchoArtSettings::Get();
		UStaticMesh* RingMesh = Art.ListenRing.Mesh ? Art.ListenRing.Mesh.Get() : LoadObject<UStaticMesh>(nullptr, EchoAssets::RingMesh);
		for (int32 Index = 0; Index < 2; ++Index)
		{
			UStaticMeshComponent* Ring = NewObject<UStaticMeshComponent>(GetOwner());
			Ring->SetMobility(EComponentMobility::Movable);
			Ring->SetStaticMesh(RingMesh);
			Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ring->SetCastShadow(false);
			Ring->SetAbsolute(true, true, true);
			Ring->SetupAttachment(GetOwner()->GetRootComponent());
			Ring->RegisterComponent();
			Ring->SetVisibility(false);
			RippleRings.Add(Ring);
			if (UMaterialInstanceDynamic* Material = EchoVisual::MakeGlow(this, Art.ListenRing.Material, Art.RippleColor, 2.5f, 1.0f))
			{
				Ring->SetMaterial(0, Material);
				RippleMaterials.Add(Material);
			}
		}
	}
	RippleAge = 0.0f;
	RippleCenter = GetOwner()->GetActorLocation();
}

void UEchoPlayerComponent::UpdateRipple(float DeltaTime)
{
	if (RippleAge < 0.0f)
	{
		return;
	}
	RippleAge += DeltaTime;
	bool bStillPlaying = false;
	for (int32 Index = 0; Index < RippleRings.Num(); ++Index)
	{
		const float Alpha = (RippleAge - Index * RippleRingDelay) / RippleSeconds;
		const bool bShow = Alpha >= 0.0f && Alpha <= 1.0f;
		bStillPlaying |= Alpha <= 1.0f;
		RippleRings[Index]->SetVisibility(bShow);
		if (bShow)
		{
			const float Radius = FMath::Lerp(40.0f, RippleRadius, FMath::Sqrt(Alpha));
			RippleRings[Index]->SetWorldLocation(RippleCenter);
			RippleRings[Index]->SetWorldScale3D(FVector(Radius / 100.0f, Radius / 100.0f, 0.25f));
			if (RippleMaterials.IsValidIndex(Index))
			{
				RippleMaterials[Index]->SetScalarParameterValue(TEXT("Fade"), 1.0f - Alpha);
			}
		}
	}
	if (!bStillPlaying)
	{
		RippleAge = -1.0f;
	}
}

void UEchoPlayerComponent::UpdateGuide(float DeltaTime)
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	const bool bCarrying = Garden && Garden->IsCarrying();
	if (bCarrying && GuideBeads.Num() == 0)
	{
		const UEchoArtSettings& Art = UEchoArtSettings::Get();
		UStaticMesh* Sphere = Art.GuideBead.Mesh ? Art.GuideBead.Mesh.Get() : LoadObject<UStaticMesh>(nullptr, EchoAssets::Sphere);
		for (const FLinearColor& Color : {Art.GuideColorA, Art.GuideColorB})
		{
			UInstancedStaticMeshComponent* Beads = NewObject<UInstancedStaticMeshComponent>(GetOwner());
			Beads->SetMobility(EComponentMobility::Movable);
			Beads->SetStaticMesh(Sphere);
			Beads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Beads->SetCastShadow(false);
			Beads->SetAbsolute(true, true, true);
			Beads->SetupAttachment(GetOwner()->GetRootComponent());
			Beads->RegisterComponent();
			Beads->SetWorldTransform(FTransform::Identity);
			if (UMaterialInstanceDynamic* Material = EchoVisual::MakeGlow(this, Art.GuideBead.Material, Color, 5.0f, 1.0f))
			{
				Beads->SetMaterial(0, Material);
			}
			for (int32 Index = 0; Index < GuideBeadsPerColor; ++Index)
			{
				Beads->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), true);
			}
			GuideBeads.Add(Beads);
		}
	}
	if (bCarrying && GuideAge < 0.0f)
	{
		GuideTimer += DeltaTime;
		TActorIterator<AEchoBellTower> Tower(GetWorld());
		if (GuideTimer >= GuideIntervalSeconds && Tower && CarriedOrb)
		{
			GuideTimer = 0.0f;
			GuideAge = 0.0f;
			GuideStart = CarriedOrb->GetComponentLocation();
			GuideDirection = (Tower->GetActorLocation() - GuideStart).GetSafeNormal2D();
		}
	}
	if (GuideAge < 0.0f)
	{
		return;
	}
	GuideAge += DeltaTime;
	const float Span = GuideFlightSeconds + GuideBeadGap * (GuideBeadsPerColor * 2 - 1);
	for (int32 ColorIndex = 0; ColorIndex < GuideBeads.Num(); ++ColorIndex)
	{
		for (int32 Bead = 0; Bead < GuideBeadsPerColor; ++Bead)
		{
			const float Alpha = (GuideAge - (Bead * 2 + ColorIndex) * GuideBeadGap) / GuideFlightSeconds;
			const bool bShow = bCarrying && Alpha >= 0.0f && Alpha <= 1.0f;
			const FVector Location = GuideStart + GuideDirection * GuideDistance * Alpha + FVector(0.0f, 0.0f, FMath::Sin(Alpha * PI) * 45.0f);
			const float Size = bShow ? 0.14f * (1.0f - Alpha * 0.7f) : 0.0f;
			GuideBeads[ColorIndex]->UpdateInstanceTransform(Bead, FTransform(FQuat::Identity, Location, FVector(Size)), true, Bead == GuideBeadsPerColor - 1, true);
		}
	}
	if (GuideAge > Span)
	{
		GuideAge = -1.0f;
	}
}

void UEchoPlayerComponent::OnCarriedChanged(FName RegionId)
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	const int32 VoiceIndex = Garden ? Garden->FindVoice(RegionId) : INDEX_NONE;
	if (VoiceIndex == INDEX_NONE)
	{
		if (CarriedOrb)
		{
			CarriedOrb->DestroyComponent();
			CarriedOrb = nullptr;
		}
		return;
	}
	if (!CarriedOrb)
	{
		CarriedOrb = NewObject<UStaticMeshComponent>(GetOwner());
		CarriedOrb->SetMobility(EComponentMobility::Movable);
		CarriedOrb->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, EchoAssets::Sphere));
		CarriedOrb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CarriedOrb->SetCastShadow(false);
		CarriedOrb->SetupAttachment(GetOwner()->GetRootComponent());
		CarriedOrb->RegisterComponent();
		UEchoArtSettings::Apply(CarriedOrb, UEchoArtSettings::Get().CarriedOrb);
	}
	TArray<UMaterialInstanceDynamic*> Materials;
	EchoVisual::GetSurfaceMaterials(CarriedOrb, Materials);
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		EchoVisual::SetEmissive(Material, Garden->GetVoices()[VoiceIndex].Color, 6.0f);
	}
}

void UEchoPlayerComponent::UpdateCarriedOrb()
{
	if (CarriedOrb)
	{
		const float Time = GetWorld()->GetTimeSeconds();
		CarriedOrb->SetRelativeLocation(FVector(FMath::Cos(Time * 1.3f) * 55.0f, FMath::Sin(Time * 1.3f) * 55.0f, 55.0f + FMath::Sin(Time * 2.1f) * 12.0f));
	}
}

void UEchoPlayerComponent::UpdateDebug()
{
	if (!Hud)
	{
		return;
	}
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	FString Text;
	if (CVarEchoDebug.GetValueOnGameThread() != 0 && Garden)
	{
		for (const FEchoVoice& Voice : Garden->GetVoices())
		{
			if (!Voice.RegionId.IsNone())
			{
				Text += FString::Printf(TEXT("%s: state %d, voice %s\n"), *Voice.RegionId.ToString(), static_cast<int32>(Garden->GetRegionState(Voice.RegionId)), Voice.bUnlocked ? TEXT("on") : TEXT("off"));
			}
		}
		Text += FString::Printf(TEXT("carried: %s\n"), *Garden->GetCarriedRegion().ToString());
		for (TActorIterator<AEchoRegion> It(GetWorld()); It; ++It)
		{
			Text += It->GetDebugText() + TEXT("\n");
		}
	}
	Hud->SetDebugText(Text);
}
