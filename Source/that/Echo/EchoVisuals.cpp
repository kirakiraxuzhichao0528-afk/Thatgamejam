// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Echo/EchoArtSettings.h"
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
