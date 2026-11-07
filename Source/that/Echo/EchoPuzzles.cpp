// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoPuzzles.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Echo/EchoArtSettings.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoPlayerComponent.h"
#include "Echo/EchoVisuals.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "that.h"

#if UE_BUILD_SHIPPING
static const int32 EchoTreeNumbersDefault = 0;
#else
static const int32 EchoTreeNumbersDefault = 1;
#endif
static TAutoConsoleVariable<int32> CVarEchoTreeNumbers(TEXT("Echo.TreeNumbers"), EchoTreeNumbersDefault, TEXT("1 shows tree numbers in 落叶院. Read when the level starts."));

// ---------------------------------------------------------------- 风铃院

AEchoWindRegion::AEchoWindRegion()
{
	Flow = CreateDefaultSubobject<UEchoFlowComponent>(TEXT("Flow"));
	Flow->SetupAttachment(SceneRoot);
}

void AEchoWindRegion::BeginPlay()
{
	Flow->SetSegments(MakeWorldLines(FlowSegments), UEchoArtSettings::Get().FlowColor);
	for (const FEchoActorGroup& Group : ChimeGroups)
	{
		FChimeState& State = Chimes.AddDefaulted_GetRef();
		FBox Bounds(ForceInit);
		for (const AActor* Actor : Group.Actors)
		{
			State.Initial.Add(Actor ? Actor->GetActorTransform() : FTransform::Identity);
			if (Actor)
			{
				Bounds += Actor->GetComponentsBoundingBox();
			}
		}
		// Swing from the top of the group.
		State.Pivot = Bounds.IsValid ? FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z) : FVector::ZeroVector;
	}
	for (const AActor* Actor : SwayActors)
	{
		FSwayState& State = Sways.AddDefaulted_GetRef();
		if (Actor)
		{
			const FBox Bounds = Actor->GetComponentsBoundingBox();
			State.Initial = Actor->GetActorTransform();
			// Plants lean from the ground.
			State.Pivot = FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		}
	}
	Super::BeginPlay();
	Refresh();
}

int32 AEchoWindRegion::CountConnected() const
{
	int32 Count = 0;
	for (int32 Index = 0; Index < Vanes.Num() && Answer.IsValidIndex(Index); ++Index)
	{
		if (!Vanes[Index] || Vanes[Index]->GetDirection() != Answer[Index])
		{
			break;
		}
		++Count;
	}
	return Count;
}

void AEchoWindRegion::Refresh()
{
	const bool bFinished = IsFinished();
	const bool bListened = HasListened();
	const int32 Previous = Connected;
	Connected = CountConnected();
	Flow->SetVisibleCount(bListened || bFinished ? Connected + 1 : 0);
	if (Connected > Previous && bListened && !bFinished)
	{
		NoteProgress();
		if (const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
		{
			Garden->PlaySound2D(TEXT("Sfx_Correct"));
			if (Connected <= ChimeGroups.Num())
			{
				Garden->PlaySound2D(*FString::Printf(TEXT("Chime_%d"), Connected));
			}
		}
	}

	for (int32 Index = 0; Index < Vanes.Num(); ++Index)
	{
		if (!Vanes[Index])
		{
			continue;
		}
		if (!bListened && !bFinished)
		{
			Vanes[Index]->SetFeedback(EEchoFeedback::Inactive);
		}
		else if (Index < Connected)
		{
			Vanes[Index]->SetFeedback(EEchoFeedback::Correct);
		}
		else
		{
			Vanes[Index]->SetFeedback(EEchoFeedback::Available, Index == Connected);
		}
	}
	if (bListened && !bFinished && Vanes.Num() > 0 && Connected == Vanes.Num())
	{
		CompletePuzzle();
	}
}

void AEchoWindRegion::OnDeviceTurned(AEchoRotaryDevice* Device)
{
	Refresh();
}

void AEchoWindRegion::OnListenStarted()
{
	Refresh();
}

void AEchoWindRegion::ApplySolvedLook(bool bInstant)
{
	for (int32 Index = 0; Index < Vanes.Num() && Answer.IsValidIndex(Index); ++Index)
	{
		if (Vanes[Index] && bInstant)
		{
			Vanes[Index]->SnapToDirection(Answer[Index]);
		}
	}
	Refresh();
}

void AEchoWindRegion::ApplyResetLook()
{
	for (AEchoRotaryDevice* Vane : Vanes)
	{
		if (Vane)
		{
			Vane->SnapToDirection(0);
		}
	}
	Refresh();
	SwayStrength = 0.0f;
	for (int32 Index = 0; Index < SwayActors.Num() && Sways.IsValidIndex(Index); ++Index)
	{
		if (SwayActors[Index])
		{
			SwayActors[Index]->SetActorTransform(Sways[Index].Initial);
		}
	}
}

bool AEchoWindRegion::ShowIdleHint(FVector& OutLocation)
{
	if (!Vanes.IsValidIndex(Connected) || !Vanes[Connected])
	{
		return false;
	}
	Vanes[Connected]->FlashHint();
	OutLocation = Vanes[Connected]->GetActorLocation();
	return true;
}

void AEchoWindRegion::UpdateChimeSounds(float DeltaSeconds)
{
	const int32 Ringing = FMath::Min(Connected, ChimeGroups.Num());
	if (Ringing == 0 || !IsPlayerInCourt())
	{
		return;
	}
	ChimeSoundTimer -= DeltaSeconds;
	if (ChimeSoundTimer <= 0.0f)
	{
		ChimeSoundTimer = FMath::FRandRange(4.0f, 7.0f);
		const int32 Group = FMath::RandHelper(Ringing);
		const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
		USoundBase* Sound = Garden ? Garden->GetSound(*FString::Printf(TEXT("Chime_%d"), Group + 1)) : nullptr;
		if (Sound && Chimes.IsValidIndex(Group))
		{
			UE_LOG(Logthat, Log, TEXT("Echo sound: Chime_%d"), Group + 1);
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Chimes[Group].Pivot);
		}
	}
}

void AEchoWindRegion::UpdateSway(float DeltaSeconds)
{
	if (!IsFinished() || !IsPlayerInCourt())
	{
		return;
	}
	SwayStrength = FMath::Min(SwayStrength + DeltaSeconds / 3.0f, 1.0f);
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < SwayActors.Num() && Sways.IsValidIndex(Index); ++Index)
	{
		if (AActor* Actor = SwayActors[Index])
		{
			const FSwayState& State = Sways[Index];
			const float Angle = SwayStrength * SwayAngle * FMath::Sin(Time * 1.2f + Index * 1.7f);
			const FQuat Lean(FVector(0.8f, 0.6f, 0.0f), FMath::DegreesToRadians(Angle));
			Actor->SetActorLocationAndRotation(State.Pivot + Lean.RotateVector(State.Initial.GetLocation() - State.Pivot), Lean * State.Initial.GetRotation());
		}
	}
}

void AEchoWindRegion::ApplyDebugAnswer()
{
	for (int32 Index = 0; Index < Vanes.Num() && Answer.IsValidIndex(Index); ++Index)
	{
		if (Vanes[Index])
		{
			Vanes[Index]->SnapToDirection(Answer[Index]);
		}
	}
}

void AEchoWindRegion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 GroupIndex = 0; GroupIndex < ChimeGroups.Num() && Chimes.IsValidIndex(GroupIndex); ++GroupIndex)
	{
		const FChimeState& State = Chimes[GroupIndex];
		const float Angle = GroupIndex < Connected ? ChimeSwingAngle * FMath::Sin(Time * 2.4f + GroupIndex) : 0.0f;
		const FQuat Swing(FVector::ForwardVector, FMath::DegreesToRadians(Angle));
		const TArray<TObjectPtr<AActor>>& Actors = ChimeGroups[GroupIndex].Actors;
		for (int32 Index = 0; Index < Actors.Num(); ++Index)
		{
			if (Actors[Index] && (GroupIndex < Connected || !FMath::IsNearlyZero(Actors[Index]->GetActorRotation().Roll - State.Initial[Index].Rotator().Roll)))
			{
				const FTransform& Initial = State.Initial[Index];
				Actors[Index]->SetActorLocationAndRotation(State.Pivot + Swing.RotateVector(Initial.GetLocation() - State.Pivot), Swing * Initial.GetRotation());
			}
		}
	}
	UpdateChimeSounds(DeltaSeconds);
	UpdateSway(DeltaSeconds);
}

FString AEchoWindRegion::GetDebugText() const
{
	FString Text = Super::GetDebugText() + TEXT(" vanes");
	for (const AEchoRotaryDevice* Vane : Vanes)
	{
		Text += FString::Printf(TEXT(" %d"), Vane ? Vane->GetDirection() : -1);
	}
	return Text + FString::Printf(TEXT(" connected %d"), Connected);
}

// ---------------------------------------------------------------- 落叶院

AEchoTreeNode::AEchoTreeNode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Touch = CreateDefaultSubobject<USphereComponent>(TEXT("Touch"));
	SetRootComponent(Touch);
	// The tree and its fallen leaves are attached here, so dragging this actor moves them together.
	Touch->SetMobility(EComponentMobility::Static);
	Touch->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Touch->SetCollisionObjectType(ECC_WorldDynamic);
	Touch->SetCollisionResponseToAllChannels(ECR_Ignore);
	Touch->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Touch->SetGenerateOverlapEvents(true);
	Touch->SetCanEverAffectNavigation(false);

	Feedback = CreateDefaultSubobject<UEchoFeedbackComponent>(TEXT("Feedback"));
	Feedback->GlowStrength = 1.2f;

	GroundFeedback = CreateDefaultSubobject<UEchoFeedbackComponent>(TEXT("GroundFeedback"));
	GroundFeedback->GlowStrength = 1.6f;

	NumberText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NumberText"));
	NumberText->SetupAttachment(Touch);
	NumberText->SetMobility(EComponentMobility::Movable);
	NumberText->SetRelativeLocation(FVector(0.0f, 0.0f, 260.0f));
	NumberText->SetHorizontalAlignment(EHTA_Center);
	NumberText->SetWorldSize(120.0f);
	NumberText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NumberText->SetHiddenInGame(true);
}

void AEchoTreeNode::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Touch->SetSphereRadius(TouchRadius);
}

void AEchoTreeNode::BeginPlay()
{
	Super::BeginPlay();
	Feedback->AddActors(TreeActors);
	GroundFeedback->AddActors(GroundActors);

	FBox TreeBounds(ForceInit);
	for (const AActor* Tree : TreeActors)
	{
		if (Tree)
		{
			TreeBounds += Tree->GetComponentsBoundingBox();
		}
	}
	if (TreeBounds.IsValid)
	{
		const float Height = TreeBounds.GetSize().Z;
		Feedback->SetHeightMask(TreeBounds.Min.Z + Height * CrownStart, Height * 0.12f);
	}
	Touch->OnComponentBeginOverlap.AddDynamic(this, &AEchoTreeNode::OnTouched);

	if (CVarEchoTreeNumbers.GetValueOnGameThread() != 0)
	{
		NumberText->SetText(FText::AsNumber(Number));
		NumberText->SetHiddenInGame(false);
		SetActorTickEnabled(true);
	}
}

void AEchoTreeNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The number always faces the player's camera.
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FRotator Face = UKismetMathLibrary::FindLookAtRotation(NumberText->GetComponentLocation(), Camera->GetCameraLocation());
		NumberText->SetWorldRotation(FRotator(0.0f, Face.Yaw, 0.0f));
	}
}

void AEchoTreeNode::OnTouched(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (Region && Cast<ACharacter>(OtherActor))
	{
		Region->OnTreeTouched(this);
	}
}

void AEchoTreeNode::SetGlow(EEchoFeedback State, bool bGroundBreathes)
{
	Feedback->SetFeedback(State);
	if (State == EEchoFeedback::Off && bGroundBreathes)
	{
		GroundFeedback->SetFeedback(EEchoFeedback::Available, true);
	}
	else
	{
		GroundFeedback->SetFeedback(State);
	}
}

void AEchoTreeNode::FlashHint()
{
	Feedback->Flash(EEchoFeedback::Selected, 1.0f);
	GroundFeedback->Flash(EEchoFeedback::Selected, 1.0f);
}

void AEchoTreeNode::FlashError()
{
	Feedback->Flash(EEchoFeedback::Error, 0.5f);
	GroundFeedback->Flash(EEchoFeedback::Error, 0.5f);
}

void AEchoTreeNode::PlayNote()
{
	if (const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->PlaySound2D(*FString::Printf(TEXT("Tree_%d"), Number));
	}
}

AEchoWoodRegion::AEchoWoodRegion()
{
	bLockInputDuringHint = true;
}

/** Where a tree's leaves start: high in the crown of the meshes attached to the tree. */
static FVector EchoCrownOf(const AActor* Tree)
{
	FBox Box(ForceInit);
	TArray<AActor*> Parts;
	Tree->GetAttachedActors(Parts, true, true);
	Parts.Add(const_cast<AActor*>(Tree));
	for (const AActor* Part : Parts)
	{
		TArray<UStaticMeshComponent*> Meshes;
		Part->GetComponents(Meshes);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetStaticMesh() && Mesh->IsVisible())
			{
				Box += Mesh->Bounds.GetBox();
			}
		}
	}
	if (!Box.IsValid)
	{
		return Tree->GetActorLocation() + FVector(0.0f, 0.0f, 400.0f);
	}
	return FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z - Box.GetSize().Z * 0.3f);
}

void AEchoWoodRegion::BeginPlay()
{
	// The pattern drawn by the art materials centres on the lawn; MPC_EchoArt carries the centre, radius and start angle.
	FBox Lawn(ForceInit);
	for (const AActor* Actor : GroundPatternActors)
	{
		TArray<UStaticMeshComponent*> Meshes;
		if (Actor)
		{
			Actor->GetComponents(Meshes);
		}
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			Lawn += Mesh->Bounds.GetBox();
		}
	}
	if (Lawn.IsValid)
	{
		if (UMaterialParameterCollection* Parameters = LoadObject<UMaterialParameterCollection>(nullptr, EchoAssets::ArtParameters, nullptr, LOAD_NoWarn))
		{
			const FVector Extent = Lawn.GetExtent();
			UKismetMaterialLibrary::SetVectorParameterValue(this, Parameters, TEXT("WoodPattern"),
				FLinearColor(Lawn.GetCenter().X, Lawn.GetCenter().Y, FMath::Max(Extent.X, Extent.Y) * 0.95f, 0.0f));
		}
	}
	if (UMaterialInterface* Pattern = UEchoArtSettings::Get().GroundPattern)
	{
		for (const AActor* Actor : GroundPatternActors)
		{
			TArray<UStaticMeshComponent*> Meshes;
			if (Actor)
			{
				Actor->GetComponents(Meshes);
			}
			for (UStaticMeshComponent* Mesh : Meshes)
			{
				PatternMaterials.Add(Mesh->CreateDynamicMaterialInstance(0, Pattern));
			}
		}
	}
	UpdatePattern(0.0f);
	Super::BeginPlay();
}

void AEchoWoodRegion::UpdatePattern(float Progress)
{
	for (UMaterialInstanceDynamic* Material : PatternMaterials)
	{
		Material->SetScalarParameterValue(TEXT("Progress"), Progress);
	}
	if (UMaterialParameterCollection* Parameters = LoadObject<UMaterialParameterCollection>(nullptr, EchoAssets::ArtParameters, nullptr, LOAD_NoWarn))
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Parameters, TEXT("WoodPatternProgress"), Progress);
	}
}

bool AEchoWoodRegion::ShowIdleHint(FVector& OutLocation)
{
	const int32 Index = Sequence.IsValidIndex(InputIndex) ? Sequence[InputIndex] - 1 : INDEX_NONE;
	if (!Trees.IsValidIndex(Index) || !Trees[Index] || ErrorLock > 0.0f)
	{
		return false;
	}
	Trees[Index]->FlashHint();
	OutLocation = Trees[Index]->GetActorLocation();
	return true;
}

float AEchoWoodRegion::GetHintSeconds() const
{
	return FMath::Max(Sequence.Num() * (HintGlowSeconds + HintGapSeconds), 0.1f);
}

void AEchoWoodRegion::OnListenStarted()
{
	ErrorCount = 0;
	bReplayAfterError = false;
}

void AEchoWoodRegion::OnTreeTouched(AEchoTreeNode* Tree)
{
	if (IsFinished())
	{
		return;
	}
	if (!HasListened())
	{
		RefuseOperation();
		return;
	}
	if (!CanOperate() || ErrorLock > 0.0f || !Sequence.IsValidIndex(InputIndex))
	{
		return;
	}
	Lit.SetNum(Trees.Num());
	if (Tree->Number == Sequence[InputIndex])
	{
		if (Lit.IsValidIndex(Tree->Number - 1))
		{
			Lit[Tree->Number - 1] = true;
		}
		Tree->PlayNote();
		NoteProgress();
		++InputIndex;
		UpdatePattern(static_cast<float>(InputIndex) / Sequence.Num());
		const UEchoArtSettings& Art = UEchoArtSettings::Get();
		// An artist's Niagara effect wins; without one the built-in leaves play.
		if (Art.TreeTouchEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Art.TreeTouchEffect, Tree->GetActorLocation());
		}
		else
		{
			AEchoLeafFx::SpawnFall(GetWorld(), EchoCrownOf(Tree));
		}
		if (InputIndex == Sequence.Num())
		{
			if (Art.GatherEffect)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Art.GatherEffect, GetActorTransform().TransformPosition(EchoLocation));
			}
			else
			{
				TArray<FVector> Crowns;
				for (const AEchoTreeNode* Each : Trees)
				{
					if (Each)
					{
						Crowns.Add(EchoCrownOf(Each));
					}
				}
				AEchoLeafFx::SpawnGather(GetWorld(), Crowns, GetActorTransform().TransformPosition(EchoLocation) + FVector(0.0f, 0.0f, 120.0f));
			}
			CompletePuzzle();
		}
		return;
	}

	Tree->FlashError();
	UpdatePattern(0.0f);
	InputIndex = 0;
	++ErrorCount;
	ErrorLock = ErrorLockSeconds;
	ClearTimer = 0.0f;
	// First mistake replays the order; after that the player goes back to listen.
	bReplayAfterError = ErrorCount == 1;
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->Say(EEchoLine::Toast, TEXT("WOOD_TOAST_RESET"), 4.0f);
		Garden->PlaySound2D(TEXT("Sfx_Error"));
	}
}

void AEchoWoodRegion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ErrorLock > 0.0f)
	{
		ErrorLock -= DeltaSeconds;
		// Lit trees go out one after another.
		ClearTimer += DeltaSeconds;
		if (ClearTimer >= 0.08f)
		{
			ClearTimer = 0.0f;
			const int32 Next = Lit.Find(true);
			if (Next != INDEX_NONE)
			{
				Lit[Next] = false;
			}
		}
		if (ErrorLock <= 0.0f)
		{
			Lit.Init(false, Trees.Num());
			if (bReplayAfterError)
			{
				bReplayAfterError = false;
				PlayHint();
			}
		}
	}
	UpdateGlows();
}

void AEchoWoodRegion::UpdateGlows()
{
	int32 HintTree = INDEX_NONE;
	if (IsHintPlaying() && Sequence.Num() > 0)
	{
		const float Period = FMath::Max(HintGlowSeconds + HintGapSeconds, 0.05f);
		const int32 Step = FMath::FloorToInt(GetHintElapsed() / Period);
		if (Sequence.IsValidIndex(Step) && GetHintElapsed() - Step * Period <= HintGlowSeconds)
		{
			HintTree = Sequence[Step] - 1;
		}
	}
	const bool bBreathing = HasListened() && !IsFinished();
	for (int32 Index = 0; Index < Trees.Num(); ++Index)
	{
		if (Trees[Index])
		{
			const bool bOn = Index == HintTree || (Lit.IsValidIndex(Index) && Lit[Index]);
			Trees[Index]->SetGlow(bOn ? EEchoFeedback::Correct : EEchoFeedback::Off, bBreathing);
		}
	}
}

void AEchoWoodRegion::ApplySolvedLook(bool bInstant)
{
	Lit.Init(true, Trees.Num());
	ErrorLock = 0.0f;
	UpdatePattern(1.0f);
}

void AEchoWoodRegion::ApplyResetLook()
{
	Lit.Init(false, Trees.Num());
	InputIndex = 0;
	ErrorCount = 0;
	ErrorLock = 0.0f;
	bReplayAfterError = false;
	UpdatePattern(0.0f);
}

FString AEchoWoodRegion::GetDebugText() const
{
	FString Text = Super::GetDebugText() + FString::Printf(TEXT(" input %d/%d:"), InputIndex, Sequence.Num());
	for (int32 Index = 0; Index < InputIndex && Sequence.IsValidIndex(Index); ++Index)
	{
		Text += FString::Printf(TEXT(" %d"), Sequence[Index]);
	}
	return Text;
}

// ---------------------------------------------------------------- 镜水院

AEchoFloat::AEchoFloat()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderMesh(EchoAssets::Cylinder);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Movable);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(CylinderMesh.Get());
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCanEverAffectNavigation(false);

	Lotus = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lotus"));
	Lotus->SetupAttachment(SceneRoot);
	Lotus->SetMobility(EComponentMobility::Movable);
	Lotus->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEchoFloat::ApplyArt()
{
	// The engine cylinder is 100 cm across and 100 cm tall, with its origin in the middle. Its top is the actor's origin.
	Mesh->SetRelativeScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.2f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));

	const FEchoArtPart& Part = UEchoArtSettings::Get().LotusFloat;
	UEchoArtSettings::Apply(Lotus, Part, false);
	const UStaticMesh* Leaf = Lotus->GetStaticMesh();
	Mesh->SetHiddenInGame(Leaf != nullptr);
	if (Leaf)
	{
		// The leaf's own pivot may be far from the leaf, so it is placed by its bounds: centred, with its top on the surface.
		const FBox Bounds = Leaf->GetBoundingBox();
		const FVector Extent = Bounds.GetExtent();
		const FVector Scale = Part.Scale * (Radius / FMath::Max(FMath::Max(Extent.X, Extent.Y), 0.01f));
		Lotus->SetRelativeScale3D(Scale);
		Lotus->SetRelativeLocation(Part.Offset - FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z) * Scale);
	}
}

void AEchoFloat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AEchoFloat::BeginPlay()
{
	Super::BeginPlay();
	BaseTransform = GetActorTransform();
	ApplyArt();

	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	if (!Art.LotusFloat.Material)
	{
		TArray<UMaterialInstanceDynamic*> Materials;
		EchoVisual::GetSurfaceMaterials(Lotus, Materials);
		for (UMaterialInstanceDynamic* Material : Materials)
		{
			Material->SetVectorParameterValue(TEXT("BaseColor"), Art.LotusColor);
		}
	}
}

void AEchoFloat::ApplyHeight()
{
	SetActorLocation(BaseTransform.TransformPosition(RaisedOffset * FMath::SmoothStep(0.0f, 1.0f, Height)));
}

void AEchoFloat::SetRaised(bool bRaised, float Delay)
{
	bTargetRaised = bRaised;
	DelayRemaining = Delay;
}

bool AEchoFloat::IsPlayerOnTop() const
{
	const ACharacter* Character = UGameplayStatics::GetPlayerCharacter(this, 0);
	const UPrimitiveComponent* Base = Character ? Character->GetMovementBase() : nullptr;
	return Base && Base->GetOwner() == this;
}

void AEchoFloat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Target = bTargetRaised ? 1.0f : 0.0f;
	if (FMath::IsNearlyEqual(Height, Target))
	{
		return;
	}
	if (DelayRemaining > 0.0f)
	{
		DelayRemaining -= DeltaSeconds;
		return;
	}
	if (!bTargetRaised && IsPlayerOnTop())
	{
		return;
	}
	Height = FMath::FInterpConstantTo(Height, Target, DeltaSeconds, 1.0f / FMath::Max(MoveSeconds, 0.1f));
	ApplyHeight();
}

AEchoPillar::AEchoPillar()
{
	PrimaryActorTick.bCanEverTick = true;
	InteractRadius = 450.0f;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderMesh(EchoAssets::Cylinder);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(CylinderMesh.Get());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Feedback = CreateDefaultSubobject<UEchoFeedbackComponent>(TEXT("Feedback"));
	Feedback->GlowStrength = 3.0f;
	Feedback->SetFeedback(EEchoFeedback::Inactive);

	BarrierVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrierVisual"));
	BarrierVisual->SetupAttachment(SceneRoot);
	BarrierVisual->SetMobility(EComponentMobility::Movable);
	BarrierVisual->SetStaticMesh(CylinderMesh.Get());
	BarrierVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BarrierVisual->SetCastShadow(false);

	Barrier = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrier"));
	Barrier->SetupAttachment(SceneRoot);
	Barrier->SetMobility(EComponentMobility::Movable);
	Barrier->SetStaticMesh(CylinderMesh.Get());
	Barrier->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Barrier->SetCollisionObjectType(ECC_WorldStatic);
	Barrier->SetCollisionResponseToAllChannels(ECR_Ignore);
	Barrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Barrier->SetCastShadow(false);
	Barrier->SetCanEverAffectNavigation(false);
	Barrier->SetHiddenInGame(true);
}

void AEchoPillar::ApplyArt()
{
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	UEchoArtSettings::Apply(Mesh, Art.Pillar);
	UEchoArtSettings::Apply(BarrierVisual, Art.WaterCurtain, false);
}

void AEchoPillar::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	Range->SetRelativeLocation(FVector(0.0f, 0.0f, 250.0f));
	ApplyBarrier();
}

void AEchoPillar::ApplyBarrier()
{
	const float Top = FMath::Lerp(BarrierRaisedTop, BarrierLoweredTop, FMath::SmoothStep(0.0f, 1.0f, BarrierLowerAlpha));
	const float WallHeight = FMath::Max(Top - BarrierBottom, 1.0f);
	const float Middle = BarrierBottom + WallHeight * 0.5f;
	Barrier->SetRelativeLocation(FVector(0.0f, 0.0f, Middle));
	Barrier->SetRelativeScale3D(FVector(BarrierRadius / 50.0f, BarrierRadius / 50.0f, WallHeight / 100.0f));

	// The visible curtain fills the same space, whatever size its model was made at.
	if (const UStaticMesh* Curtain = BarrierVisual->GetStaticMesh())
	{
		const FBox Bounds = Curtain->GetBoundingBox();
		const FVector Extent = Bounds.GetExtent();
		const FVector Scale(BarrierRadius / FMath::Max(Extent.X, 0.01f), BarrierRadius / FMath::Max(Extent.Y, 0.01f), WallHeight * 0.5f / FMath::Max(Extent.Z, 0.01f));
		BarrierVisual->SetRelativeScale3D(Scale);
		BarrierVisual->SetRelativeLocation(FVector(0.0f, 0.0f, Middle) - Bounds.GetCenter() * Scale);
	}
}

void AEchoPillar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bBarrierLowered ? 1.0f : 0.0f;
	if (!FMath::IsNearlyEqual(BarrierLowerAlpha, Target))
	{
		BarrierLowerAlpha = FMath::FInterpConstantTo(BarrierLowerAlpha, Target, DeltaSeconds, 1.0f);
		ApplyBarrier();
	}
}

void AEchoPillar::SetBarrierLowered(bool bLowered)
{
	bBarrierLowered = bLowered;
}

void AEchoPillar::FlashHint()
{
	Feedback->Flash(EEchoFeedback::Selected, 1.0f);
}

void AEchoPillar::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
	ApplyBarrier();
	Feedback->AddMesh(Mesh);

	// An artist's curtain material is used as it is; the placeholder gets a pale glow.
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	if (!Art.WaterCurtain.Material)
	{
		if (UMaterialInstanceDynamic* Water = EchoVisual::MakeGlow(this, nullptr, Art.CurtainColor, 0.5f, 0.16f))
		{
			BarrierVisual->SetMaterial(0, Water);
		}
	}
}

bool AEchoPillar::CanInteract(const UEchoPlayerComponent* Player) const
{
	if (bActivated || !Player || !RequiredFloat || !RequiredFloat->IsFullyRaised())
	{
		return false;
	}
	// The top of the lowered curtain joins the last leaf, so standing on it counts too.
	const AActor* Ground = Player->GetStandingOnActor();
	return Ground == RequiredFloat || Ground == this;
}

void AEchoPillar::Interact(UEchoPlayerComponent* Player)
{
	if (bActivated)
	{
		return;
	}
	SetActivated(true);
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->FireEvent(EchoEvents::PillarActivated, SideId);
	}
	if (Region)
	{
		Region->OnPillarActivated();
	}
}

void AEchoPillar::SetPlayerNear(bool bNear)
{
	Feedback->SetPlayerNear(bNear);
}

void AEchoPillar::SetActivated(bool bInActivated)
{
	bActivated = bInActivated;
	Feedback->SetFeedback(bActivated ? EEchoFeedback::Correct : EEchoFeedback::Inactive);
}

void AEchoPillar::SetFeedback(EEchoFeedback State, bool bBreathe)
{
	Feedback->SetFeedback(State, bBreathe);
}

AEchoWaterRegion::AEchoWaterRegion()
{
	Flow = CreateDefaultSubobject<UEchoFlowComponent>(TEXT("Flow"));
	Flow->SetupAttachment(SceneRoot);
}

bool AEchoWaterRegion::IsHazardGround(const AActor* Ground) const
{
	for (const AActor* Water : WaterActors)
	{
		if (Water == Ground)
		{
			return true;
		}
	}
	return false;
}

bool AEchoWaterRegion::ShowIdleHint(FVector& OutLocation)
{
	const int32 Direction = Diverter ? Diverter->GetDirection() : 0;
	const bool bLeftDone = LeftPillar && LeftPillar->IsActivated();
	AEchoPillar* Next = bLeftDone ? RightPillar.Get() : LeftPillar.Get();
	// With the water already running to the unfinished side, the pillar is next; otherwise the diverter is.
	if (Next && Direction == (bLeftDone ? 2 : 1))
	{
		Next->FlashHint();
		OutLocation = Next->GetActorLocation();
		return true;
	}
	if (Diverter)
	{
		Diverter->FlashHint();
		OutLocation = Diverter->GetActorLocation();
		return true;
	}
	return false;
}

void AEchoWaterRegion::BeginPlay()
{
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	Flow->SetSegments(MakeWorldLines(FlowSegments), Art.FlowColor);
	// The diverter follows wherever the pillars and the centre were placed.
	if (Diverter && CentreTarget && LeftPillar && RightPillar)
	{
		Diverter->AimStatesAt({CentreTarget->GetComponentsBoundingBox().GetCenter(), LeftPillar->GetActorLocation(), RightPillar->GetActorLocation()});
	}
	Super::BeginPlay();
	if (Diverter && !IsFinished())
	{
		Diverter->SetFeedback(EEchoFeedback::Inactive);
	}
}

void AEchoWaterRegion::RefreshPillars()
{
	const int32 Direction = Diverter ? Diverter->GetDirection() : 0;
	const auto Show = [this](AEchoPillar* Pillar, bool bWaterHere)
	{
		if (Pillar && !Pillar->IsActivated())
		{
			Pillar->SetFeedback(bWaterHere ? EEchoFeedback::Available : EEchoFeedback::Inactive, bWaterHere);
		}
	};
	Show(LeftPillar, Direction == 1);
	Show(RightPillar, Direction == 2);
}

void AEchoWaterRegion::ApplyDirection()
{
	const int32 Direction = Diverter ? Diverter->GetDirection() : 0;
	const auto MoveFloats = [this](const TArray<TObjectPtr<AEchoFloat>>& Floats, bool bRaised)
	{
		for (int32 Index = 0; Index < Floats.Num(); ++Index)
		{
			if (Floats[Index])
			{
				Floats[Index]->SetRaised(bRaised, Index * FloatStagger);
			}
		}
	};
	MoveFloats(LeftFloats, Direction == 1);
	MoveFloats(RightFloats, Direction == 2);
	if (LeftPillar)
	{
		LeftPillar->SetBarrierLowered(Direction == 1 || LeftPillar->IsActivated());
	}
	if (RightPillar)
	{
		RightPillar->SetBarrierLowered(Direction == 2 || RightPillar->IsActivated());
	}

	Flow->SetSegmentVisible(0, Direction == 1);
	Flow->SetSegmentVisible(1, Direction == 2);
	Flow->SetSegmentVisible(2, false);
	RefreshPillars();
}

void AEchoWaterRegion::OnDeviceTurned(AEchoRotaryDevice* Device)
{
	ApplyDirection();
	const int32 Direction = Diverter ? Diverter->GetDirection() : 0;
	const bool bLeftDone = LeftPillar && LeftPillar->IsActivated();
	const bool bRightDone = RightPillar && RightPillar->IsActivated();
	if ((Direction == 1 && !bLeftDone) || (Direction == 2 && !bRightDone))
	{
		NoteProgress();
	}
	if (Direction == 0 && bLeftDone != bRightDone)
	{
		if (const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
		{
			Garden->PlaySound2D(TEXT("Water_SideEcho"));
		}
	}
}

void AEchoWaterRegion::OnPillarActivated()
{
	NoteProgress();
	RefreshPillars();
	if (LeftPillar && RightPillar && LeftPillar->IsActivated() && RightPillar->IsActivated())
	{
		CompletePuzzle();
	}
}

void AEchoWaterRegion::OnListenStarted()
{
	// Both water routes and pillars show for the length of the hint.
	Flow->SetSegmentVisible(0, true);
	Flow->SetSegmentVisible(1, true);
	if (Diverter)
	{
		Diverter->SetFeedback(EEchoFeedback::Available, true);
	}
	for (AEchoPillar* Pillar : {LeftPillar.Get(), RightPillar.Get()})
	{
		if (Pillar && !Pillar->IsActivated())
		{
			Pillar->SetFeedback(EEchoFeedback::Available, true);
		}
	}
}

void AEchoWaterRegion::OnHintFinished()
{
	ApplyDirection();
}

void AEchoWaterRegion::ApplySolvedLook(bool bInstant)
{
	if (LeftPillar)
	{
		LeftPillar->SetActivated(true);
	}
	if (RightPillar)
	{
		RightPillar->SetActivated(true);
	}
	if (Diverter)
	{
		if (bInstant)
		{
			Diverter->SnapToDirection(0);
		}
		Diverter->SetFeedback(EEchoFeedback::Correct);
	}
	// Everything stays up: the player is on a far bank when the puzzle ends and has to walk back.
	for (const auto* Floats : {&LeftFloats, &RightFloats})
	{
		for (AEchoFloat* Float : *Floats)
		{
			if (Float)
			{
				Float->SetRaised(true, 0.0f);
			}
		}
	}
	for (AEchoPillar* Pillar : {LeftPillar.Get(), RightPillar.Get()})
	{
		if (Pillar)
		{
			Pillar->SetBarrierLowered(true);
		}
	}
	Flow->SetSegmentVisible(0, false);
	Flow->SetSegmentVisible(1, false);
	Flow->SetSegmentVisible(2, true);
}

void AEchoWaterRegion::ApplyResetLook()
{
	if (LeftPillar)
	{
		LeftPillar->SetActivated(false);
	}
	if (RightPillar)
	{
		RightPillar->SetActivated(false);
	}
	if (Diverter)
	{
		Diverter->SnapToDirection(0);
		Diverter->SetFeedback(EEchoFeedback::Inactive);
	}
	ApplyDirection();
}

void AEchoWaterRegion::ApplyDebugAnswer()
{
	if (Diverter)
	{
		Diverter->SnapToDirection(0);
	}
}

FString AEchoWaterRegion::GetDebugText() const
{
	return Super::GetDebugText() + FString::Printf(TEXT(" diverter %d left %d right %d"),
		Diverter ? Diverter->GetDirection() : -1,
		LeftPillar && LeftPillar->IsActivated(),
		RightPillar && RightPillar->IsActivated());
}
