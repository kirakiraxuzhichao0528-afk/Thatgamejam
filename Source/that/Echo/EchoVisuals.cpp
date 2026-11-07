// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Echo/EchoArtSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "that.h"

FLinearColor EchoVisual::FeedbackColor(EEchoFeedback State)
{
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	switch (State)
	{
	case EEchoFeedback::Inactive: return Art.ColorInactive;
	case EEchoFeedback::Available: return Art.ColorAvailable;
	case EEchoFeedback::Selected: return Art.ColorSelected;
	case EEchoFeedback::Correct: return Art.ColorCorrect;
	case EEchoFeedback::Error: return Art.ColorError;
	case EEchoFeedback::Echo: return Art.ColorEcho;
	default: return FLinearColor::Black;
	}
}

UMaterialInstanceDynamic* EchoVisual::MakeGlow(UObject* Outer, UMaterialInterface* Override, const FLinearColor& Color, float Intensity, float Fade)
{
	UMaterialInterface* Source = Override ? Override : LoadObject<UMaterialInterface>(nullptr, EchoAssets::GlowMaterial);
	UMaterialInstanceDynamic* Glow = Source ? UMaterialInstanceDynamic::Create(Source, Outer) : nullptr;
	if (Glow)
	{
		Glow->SetVectorParameterValue(TEXT("Color"), Color);
		Glow->SetScalarParameterValue(TEXT("Intensity"), Intensity);
		Glow->SetScalarParameterValue(TEXT("Fade"), Fade);
	}
	return Glow;
}

/** Materials that came with the white-box models, which the game may freely replace. */
static bool IsWhiteboxMaterial(const UMaterialInterface* Material)
{
	if (!Material)
	{
		return true;
	}
	const FString Path = Material->GetPathName();
	return Path.Contains(TEXT("/MI_TowerBody")) || Path.Contains(TEXT("_Assets/")) || Material->GetName().StartsWith(TEXT("Material"));
}

void EchoVisual::GetSurfaceMaterials(UStaticMeshComponent* Mesh, TArray<UMaterialInstanceDynamic*>& OutMaterials)
{
	static const FName BaseColorName(TEXT("BaseColor"));
	static const FName GlowName(TEXT("EmissiveStrength"));
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, EchoAssets::SurfaceMaterial);
	if (!Mesh || !Surface)
	{
		return;
	}
	for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
	{
		UMaterialInterface* Existing = Mesh->GetMaterial(Index);
		float Unused = 0.0f;
		if (Existing && Existing->GetScalarParameterValue(FHashedMaterialParameterInfo(GlowName), Unused))
		{
			UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Existing);
			OutMaterials.Add(Dynamic ? Dynamic : Mesh->CreateDynamicMaterialInstance(Index, Existing));
		}
		else if (IsWhiteboxMaterial(Existing))
		{
			FLinearColor BaseColor(0.55f, 0.55f, 0.55f);
			if (Existing)
			{
				Existing->GetVectorParameterValue(FHashedMaterialParameterInfo(BaseColorName), BaseColor);
			}
			UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(Index, Surface);
			Dynamic->SetVectorParameterValue(BaseColorName, BaseColor);
			OutMaterials.Add(Dynamic);
		}
		else
		{
			UE_LOG(Logthat, Display, TEXT("%s keeps material %s; without an EmissiveStrength parameter it cannot show machine states or recover colour."), *Mesh->GetPathName(), *Existing->GetName());
		}
	}
}

void EchoVisual::GetSurfaceMaterials(const TArray<TObjectPtr<AActor>>& Actors, TArray<UMaterialInstanceDynamic*>& OutMaterials)
{
	for (const AActor* Actor : Actors)
	{
		if (!Actor)
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Meshes;
		Actor->GetComponents(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			GetSurfaceMaterials(Mesh, OutMaterials);
		}
	}
}

void EchoVisual::SetEmissive(UMaterialInstanceDynamic* Material, const FLinearColor& Color, float Strength)
{
	static const FName ColorName(TEXT("EmissiveColor"));
	static const FName StrengthName(TEXT("EmissiveStrength"));
	if (Material)
	{
		Material->SetVectorParameterValue(ColorName, Color);
		Material->SetScalarParameterValue(StrengthName, Strength);
	}
}

void EchoVisual::SetEmissiveMask(UMaterialInstanceDynamic* Material, float MinZ, float Soft)
{
	static const FName MinZName(TEXT("EmissiveMinZ"));
	static const FName SoftName(TEXT("EmissiveSoft"));
	if (Material)
	{
		Material->SetScalarParameterValue(MinZName, MinZ);
		Material->SetScalarParameterValue(SoftName, FMath::Max(Soft, 1.0f));
	}
}

UEchoFeedbackComponent::UEchoFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UEchoFeedbackComponent::AddActors(const TArray<TObjectPtr<AActor>>& Actors)
{
	TArray<UMaterialInstanceDynamic*> Found;
	EchoVisual::GetSurfaceMaterials(Actors, Found);
	Materials.Append(Found);
}

void UEchoFeedbackComponent::AddMesh(UStaticMeshComponent* Mesh)
{
	TArray<UMaterialInstanceDynamic*> Found;
	EchoVisual::GetSurfaceMaterials(Mesh, Found);
	Materials.Append(Found);
}

void UEchoFeedbackComponent::SetHeightMask(float MinZ, float Soft)
{
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		EchoVisual::SetEmissiveMask(Material, MinZ, Soft);
	}
}

void UEchoFeedbackComponent::SetFeedback(EEchoFeedback State, bool bBreathe)
{
	Current = State;
	bBreathing = bBreathe;
}

void UEchoFeedbackComponent::Flash(EEchoFeedback State, float Seconds)
{
	FlashState = State;
	FlashRemaining = Seconds;
}

void UEchoFeedbackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	FlashRemaining = FMath::Max(FlashRemaining - DeltaTime, 0.0f);
	const EEchoFeedback Shown = FlashRemaining > 0.0f ? FlashState : Current;

	float TargetStrength = Shown == EEchoFeedback::Off ? 0.0f : GlowStrength;
	if (bBreathing && FlashRemaining <= 0.0f)
	{
		TargetStrength *= 0.65f + 0.35f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.0f);
	}
	if (bPlayerNear && Shown != EEchoFeedback::Off && Shown != EEchoFeedback::Inactive)
	{
		TargetStrength *= 1.5f;
	}

	const float Blend = FMath::Clamp(DeltaTime * 12.0f, 0.0f, 1.0f);
	if (Shown != EEchoFeedback::Off)
	{
		DisplayedColor = FMath::Lerp(DisplayedColor, EchoVisual::FeedbackColor(Shown), Blend);
	}
	DisplayedStrength = FMath::Lerp(DisplayedStrength, TargetStrength, Blend);
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		EchoVisual::SetEmissive(Material, DisplayedColor, DisplayedStrength);
	}
}

AEchoDriftActor::AEchoDriftActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Beads = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Beads"));
	SetRootComponent(Beads);
	Beads->SetMobility(EComponentMobility::Movable);
	Beads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beads->SetCastShadow(false);
}

void AEchoDriftActor::BeginPlay()
{
	Super::BeginPlay();

	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	Beads->SetStaticMesh(Art.DriftBead.Mesh ? Art.DriftBead.Mesh.Get() : LoadObject<UStaticMesh>(nullptr, EchoAssets::Sphere));
	const int32 ColorIndex = static_cast<int32>(Kind);
	const FLinearColor Color = Art.DriftColors.IsValidIndex(ColorIndex) ? Art.DriftColors[ColorIndex] : FLinearColor::White;
	if (UMaterialInstanceDynamic* Glow = EchoVisual::MakeGlow(this, Art.DriftBead.Material, Color, Kind == EEchoDrift::Fireflies ? 6.0f : 1.5f, 1.0f))
	{
		Beads->SetMaterial(0, Glow);
	}
	FRandomStream Random(static_cast<int32>(Kind) * 977 + 1105);
	Items.SetNum(Count);
	Transforms.SetNum(Count);
	const FVector Center = GetActorLocation();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Angle = Random.FRandRange(0.0f, UE_TWO_PI);
		const float Reach = FMath::Sqrt(Random.FRand()) * Radius;
		Items[Index].Start = Center + FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, 0.0f);
		Items[Index].Random = FVector4f(Random.FRand(), Random.FRand(), Random.FRand(), Random.FRand());
		Transforms[Index] = FTransform(FQuat::Identity, Items[Index].Start, FVector::ZeroVector);
	}
	Beads->AddInstances(Transforms, false, true);
}

void AEchoDriftActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(Radius + ActiveMargin) || Items.Num() == 0)
	{
		return;
	}
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FDriftItem& Item = Items[Index];
		const FVector4f& R = Item.Random;
		FVector P = Item.Start;
		float Fade = 1.0f;
		FVector Size(0.09f);
		FQuat Spin = FQuat::Identity;
		if (Kind == EEchoDrift::Petals || Kind == EEchoDrift::Leaves)
		{
			const bool bPetal = Kind == EEchoDrift::Petals;
			const float Height = bPetal ? 520.0f : 640.0f;
			const float Fall = FMath::Fractional(R.Y + Time * (bPetal ? 34.0f : 46.0f) * (0.7f + 0.6f * R.X) / Height);
			P.Z += Height * (1.0f - Fall);
			P.X += FMath::Sin(Time * 0.7f + R.Z * 6.3f) * 70.0f + (Fall - 0.5f) * 160.0f;
			P.Y += FMath::Cos(Time * 0.6f + R.W * 6.3f) * 70.0f;
			Fade = FMath::SmoothStep(0.0f, 0.08f, Fall) * (1.0f - FMath::SmoothStep(0.92f, 1.0f, Fall));
			Size = bPetal ? FVector(0.11f, 0.06f, 0.015f) : FVector(0.15f, 0.08f, 0.015f);
			Spin = FQuat(FVector(0.6f, 0.3f, 0.75f).GetSafeNormal(), Time * (1.0f + R.X) + R.Z * 6.3f);
		}
		else if (Kind == EEchoDrift::Fireflies)
		{
			P.X += FMath::Sin(Time * 0.5f + R.X * 6.3f) * 90.0f;
			P.Y += FMath::Cos(Time * 0.4f + R.Y * 6.3f) * 90.0f;
			P.Z += FMath::Sin(Time * 0.9f + R.Z * 6.3f) * 40.0f + 40.0f + R.W * 220.0f;
			Fade = 0.25f + 0.75f * FMath::Pow(0.5f + 0.5f * FMath::Sin(Time * 2.0f + R.X * 30.0f), 3.0f);
			Size = FVector(0.05f);
		}
		else
		{
			const float Rise = FMath::Fractional(R.Y + Time * 0.03f * (0.6f + R.X));
			P.Z += Rise * 700.0f;
			P.X += FMath::Sin(Time * 0.4f + R.Z * 6.3f) * 60.0f;
			P.Y += FMath::Cos(Time * 0.3f + R.W * 6.3f) * 60.0f;
			Fade = FMath::SmoothStep(0.0f, 0.1f, Rise) * (1.0f - FMath::SmoothStep(0.8f, 1.0f, Rise));
			Size = FVector(0.03f);
		}
		Transforms[Index] = FTransform(Spin, P, Size * Fade);
	}
	Beads->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
}

// ---------------------------------------------------------------- 落叶院 leaves

/** A leaf about 9 by 22 cm wearing MI_Art_fallenLeaf, made by Scripts/ue/art_props.py. */
static const TCHAR* const EchoLeafMesh = TEXT("/Game/LEVEL/Echo/Art/Meshes/SM_ArtLeafBit.SM_ArtLeafBit");

AEchoLeafFx::AEchoLeafFx()
{
	PrimaryActorTick.bCanEverTick = true;
	Leaves = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Leaves"));
	SetRootComponent(Leaves);
	Leaves->SetMobility(EComponentMobility::Movable);
	Leaves->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Leaves->SetCastShadow(false);
}

AEchoLeafFx* AEchoLeafFx::SpawnFall(UWorld* World, const FVector& Crown)
{
	AEchoLeafFx* Fx = World ? World->SpawnActor<AEchoLeafFx>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
	if (!Fx)
	{
		return nullptr;
	}
	FRandomStream Random(FMath::Rand());
	for (int32 Index = 0; Index < 28; ++Index)
	{
		FLeaf& Leaf = Fx->Items.AddDefaulted_GetRef();
		const float Angle = Random.FRandRange(0.0f, UE_TWO_PI);
		const float Reach = Random.FRand() * 110.0f;
		Leaf.Position = Crown + FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, (Random.FRand() - 0.5f) * 80.0f);
		Leaf.Velocity = FVector(FMath::Cos(Angle) * 70.0f, FMath::Sin(Angle) * 70.0f, 90.0f + Random.FRand() * 90.0f);
		Leaf.Life = 2.4f + Random.FRand() * 0.8f;
		Leaf.Spin = FVector(Random.FRand(), Random.FRand(), Random.FRand()) * 6.0f;
		Leaf.Phase = Random.FRand() * 6.0f;
	}
	Fx->Start();
	return Fx;
}

AEchoLeafFx* AEchoLeafFx::SpawnGather(UWorld* World, const TArray<FVector>& Crowns, const FVector& Target)
{
	AEchoLeafFx* Fx = World && Crowns.Num() > 0 ? World->SpawnActor<AEchoLeafFx>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
	if (!Fx)
	{
		return nullptr;
	}
	Fx->Target = Target;
	FRandomStream Random(FMath::Rand());
	for (int32 Tree = 0; Tree < Crowns.Num(); ++Tree)
	{
		for (int32 Index = 0; Index < 16; ++Index)
		{
			FLeaf& Leaf = Fx->Items.AddDefaulted_GetRef();
			Leaf.bGather = true;
			Leaf.From = Crowns[Tree] + FVector((Random.FRand() - 0.5f) * 160.0f, (Random.FRand() - 0.5f) * 160.0f, (Random.FRand() - 0.5f) * 80.0f);
			Leaf.Position = Leaf.From;
			Leaf.Age = -(Tree * 0.08f + Index * 0.03f);
			Leaf.Life = 2.8f;
			Leaf.Lift = 200.0f + Random.FRand() * 200.0f;
			Leaf.Turn = Random.FRand() * UE_TWO_PI;
			Leaf.Spin = FVector(Random.FRand(), Random.FRand(), Random.FRand()) * 5.0f;
		}
	}
	Fx->Start();
	return Fx;
}

void AEchoLeafFx::Start()
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, EchoLeafMesh, nullptr, LOAD_NoWarn);
	Leaves->SetStaticMesh(Mesh ? Mesh : LoadObject<UStaticMesh>(nullptr, EchoAssets::Sphere));
	if (!Mesh)
	{
		UE_LOG(Logthat, Warning, TEXT("Leaf effect: %s is missing; run Scripts/ue/art_props.py."), EchoLeafMesh);
	}
	Transforms.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Items.Num());
	Leaves->AddInstances(Transforms, false, true);
}

void AEchoLeafFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	bool bAlive = false;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		FLeaf& Leaf = Items[Index];
		Leaf.Age += DeltaSeconds;
		float Size = 0.0f;
		if (Leaf.Age < Leaf.Life)
		{
			bAlive = true;
		}
		if (Leaf.Age >= 0.0f && Leaf.Age < Leaf.Life)
		{
			const float Alpha = Leaf.Age / Leaf.Life;
			if (!Leaf.bGather)
			{
				// Thrown out of the crown, then drifting down and sideways.
				Leaf.Velocity.Z -= 150.0f * DeltaSeconds;
				Leaf.Velocity *= 1.0f - FMath::Min(DeltaSeconds * 1.4f, 1.0f);
				Leaf.Position += Leaf.Velocity * DeltaSeconds;
				Leaf.Position.X += FMath::Sin(Leaf.Age * 3.0f + Leaf.Phase) * 30.0f * DeltaSeconds;
				Size = 1.0f - FMath::SmoothStep(0.7f, 1.0f, Alpha);
			}
			else
			{
				// Rise, swirl in towards the echo point, then fade into it.
				const float T = FMath::Min(Leaf.Age / (Leaf.Life * 0.85f), 1.0f);
				const float E = T * T * (3.0f - 2.0f * T);
				FVector Mid = FMath::Lerp(Leaf.From, Target, 0.4f);
				Mid.Z = FMath::Max(Leaf.From.Z, Target.Z) + Leaf.Lift;
				Leaf.Position = FMath::Lerp(FMath::Lerp(Leaf.From, Mid, E), FMath::Lerp(Mid, Target, E), E);
				const float Swirl = (1.0f - E) * 120.0f;
				const float Angle = Leaf.Turn + Leaf.Age * 2.4f;
				Leaf.Position += FVector(FMath::Cos(Angle) * Swirl, FMath::Sin(Angle) * Swirl, 0.0f);
				Size = 1.0f - FMath::SmoothStep(0.8f, 1.0f, Alpha);
			}
		}
		const FRotator Turn = FRotator::MakeFromEuler(FMath::RadiansToDegrees(Leaf.Spin * FMath::Max(Leaf.Age, 0.0f)));
		Transforms[Index] = FTransform(Turn.Quaternion(), Leaf.Position, FVector(FMath::Max(Size, 0.001f)));
	}
	Leaves->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
	if (!bAlive)
	{
		Destroy();
	}
}

UEchoFlowComponent::UEchoFlowComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetMobility(EComponentMobility::Movable);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
}

FVector UEchoFlowComponent::FSegment::Sample(float Distance) const
{
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		if (Distance <= Distances[Index])
		{
			const float Span = FMath::Max(Distances[Index] - Distances[Index - 1], 1.0f);
			return FMath::Lerp(Points[Index - 1], Points[Index], (Distance - Distances[Index - 1]) / Span);
		}
	}
	return Points.Num() > 0 ? Points.Last() : FVector::ZeroVector;
}

void UEchoFlowComponent::SetSegments(const TArray<FEchoPolyline>& InSegments, const FLinearColor& Color)
{
	const FEchoArtPart& Bead = UEchoArtSettings::Get().FlowBead;
	SetStaticMesh(Bead.Mesh ? Bead.Mesh.Get() : LoadObject<UStaticMesh>(nullptr, EchoAssets::Sphere));
	if (UMaterialInstanceDynamic* Dynamic = EchoVisual::MakeGlow(this, Bead.Material, Color, 4.0f, 1.0f))
	{
		SetMaterial(0, Dynamic);
	}

	Segments.Reset();
	int32 TotalBeads = 0;
	for (const FEchoPolyline& Line : InSegments)
	{
		FSegment& Segment = Segments.AddDefaulted_GetRef();
		Segment.Points = Line.Points;
		for (int32 Index = 0; Index < Segment.Points.Num(); ++Index)
		{
			Segment.Length += Index > 0 ? FVector::Dist(Segment.Points[Index - 1], Segment.Points[Index]) : 0.0f;
			Segment.Distances.Add(Segment.Length);
		}
		Segment.FirstBead = TotalBeads;
		Segment.BeadCount = FMath::CeilToInt(Segment.Length / FMath::Max(BeadSpacing, 10.0f));
		TotalBeads += Segment.BeadCount;
	}

	ClearInstances();
	BeadTransforms.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), TotalBeads);
	AddInstances(BeadTransforms, false, true);
}

void UEchoFlowComponent::SetSegmentVisible(int32 Index, bool bShow)
{
	if (Segments.IsValidIndex(Index) && Segments[Index].bVisible != bShow)
	{
		Segments[Index].bVisible = bShow;
		Segments[Index].Revealed = 0.0f;
	}
}

void UEchoFlowComponent::SetVisibleCount(int32 Count)
{
	for (int32 Index = 0; Index < Segments.Num(); ++Index)
	{
		SetSegmentVisible(Index, Index < Count);
	}
}

void UEchoFlowComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (BeadTransforms.Num() == 0)
	{
		return;
	}
	const float Spacing = FMath::Max(BeadSpacing, 10.0f);
	Phase = FMath::Fmod(Phase + DeltaTime * BeadSpeed, Spacing);
	const FVector BeadScale(BeadSize / 100.0f); // engine sphere is 100 cm across
	for (FSegment& Segment : Segments)
	{
		Segment.Revealed = Segment.bVisible ? FMath::Min(Segment.Revealed + GrowSpeed * DeltaTime, Segment.Length) : 0.0f;
		for (int32 Bead = 0; Bead < Segment.BeadCount; ++Bead)
		{
			const float Distance = Bead * Spacing + Phase;
			const bool bShown = Segment.bVisible && Distance <= Segment.Revealed;
			BeadTransforms[Segment.FirstBead + Bead] = FTransform(FQuat::Identity, Segment.Sample(Distance), bShown ? BeadScale : FVector::ZeroVector);
		}
	}
	BatchUpdateInstancesTransforms(0, BeadTransforms, true, true, true);
}
