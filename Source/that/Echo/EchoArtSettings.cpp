// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoArtSettings.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

static const TCHAR* const EchoArtSettingsPath = TEXT("/Game/LEVEL/Echo/DA_EchoArt.DA_EchoArt");

UEchoArtSettings::UEchoArtSettings()
{
	SlotWind.Scale = SlotWood.Scale = SlotWater.Scale = FVector(1.2f, 1.2f, 0.8f);
	SlotWind.Offset = SlotWood.Offset = SlotWater.Offset = FVector(0.0f, 0.0f, 40.0f);
	Pillar.Scale = FVector(0.9f, 0.9f, 5.0f);
	Pillar.Offset = FVector(0.0f, 0.0f, 250.0f);
	EchoOrb.Scale = FVector(0.45f);
	CarriedOrb.Scale = FVector(0.16f);
	TutorialMarker.Scale = FVector(0.3f);
}

const UEchoArtSettings& UEchoArtSettings::Get()
{
	static TWeakObjectPtr<const UEchoArtSettings> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UEchoArtSettings>(nullptr, EchoArtSettingsPath, nullptr, LOAD_NoWarn);
	}
	return Cached.IsValid() ? *Cached.Get() : *GetDefault<UEchoArtSettings>();
}

void UEchoArtSettings::Apply(UStaticMeshComponent* Component, const FEchoArtPart& Part, bool bPlace)
{
	if (!Component)
	{
		return;
	}
	if (Part.Mesh)
	{
		Component->SetStaticMesh(Part.Mesh);
	}
	if (Part.Material)
	{
		for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)
		{
			Component->SetMaterial(Index, Part.Material);
		}
	}
	if (bPlace)
	{
		Component->SetRelativeScale3D(Part.Scale);
		Component->SetRelativeLocation(Part.Offset);
	}
}
