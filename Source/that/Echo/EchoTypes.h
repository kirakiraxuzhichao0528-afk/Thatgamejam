// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "EchoTypes.generated.h"

/** Puzzle region progress from 关卡设计 V0.2 §4.4. A region only moves forward, except through the test reset. */
UENUM(BlueprintType)
enum class EEchoRegionState : uint8
{
	NotListened,
	Solving,
	Completed,
	Collected,
	Delivered
};

/** Feedback states from 关卡设计 V0.2 §4.2. Colour only supports sound and animation. */
UENUM(BlueprintType)
enum class EEchoFeedback : uint8
{
	Off,
	Inactive,
	Available,
	Selected,
	Correct,
	Error,
	Echo
};

/** Where a text line appears on screen. */
UENUM(BlueprintType)
enum class EEchoLine : uint8
{
	Center,
	Bottom,
	Toast,
	Title
};

/** One row of the 回响园 text table (Content/LEVEL/Echo/DT_EchoText). The row name is the text ID. */
USTRUCT(BlueprintType)
struct THAT_API FEchoTextRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FString Zh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FString En;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FString Type;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FString Context;
};

/** A line that flow beads travel along. Points are relative to the region and can be dragged in the viewport. */
USTRUCT(BlueprintType)
struct FEchoPolyline
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(MakeEditWidget))
	TArray<FVector> Points;
};

USTRUCT(BlueprintType)
struct FEchoActorGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<TObjectPtr<AActor>> Actors;
};

/** Scene meshes that recover a colour when the region is solved. */
USTRUCT(BlueprintType)
struct FEchoRestoreGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	TArray<TObjectPtr<AActor>> Actors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FLinearColor Color = FLinearColor::White;
};

/** One of the four synchronised voices. The base voice is always on; the others open when their echo is delivered. */
USTRUCT(BlueprintType)
struct FEchoVoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName RegionId;

	/** Row of the audio table holding this voice's music stem. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FName StemKey;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category="Echo")
	bool bUnlocked = false;
};

/**
 * What happens when a garden event fires (Content/LEVEL/Echo/DT_EchoEvents). Several rows may answer one
 * event, so writers can add lines and sounds without code. An empty Region answers every region.
 */
USTRUCT(BlueprintType)
struct THAT_API FEchoEventRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	FName Event;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	FName Region;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	EEchoLine Line = EEchoLine::Center;

	/** Row of the text table; empty shows no text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	FName TextKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event", meta=(Units="s"))
	float Seconds = 5.0f;

	/** Wait after the event before this row plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event", meta=(Units="s"))
	float Delay = 0.0f;

	/** Row of the audio table; empty plays no sound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	FName SoundKey;
};

/** One sound the game asks for by name (Content/LEVEL/Echo/DT_EchoAudio). Replace Sound to swap in final audio. */
USTRUCT(BlueprintType)
struct THAT_API FEchoAudioRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio")
	TObjectPtr<class USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio")
	FString Usage;
};

/** Generic event names sent to the event table and to OnEchoEvent. Performances and subtitles hook in here. */
namespace EchoEvents
{
	inline const FName PlayerSpawned(TEXT("PlayerSpawned"));
	inline const FName TutorialEnter(TEXT("TutorialEnter"));
	inline const FName FirstListenStart(TEXT("FirstListenStart"));
	inline const FName FirstListenDone(TEXT("FirstListenDone"));
	inline const FName RegionEnter(TEXT("RegionEnter"));
	inline const FName ListenStart(TEXT("ListenStart"));
	inline const FName PillarActivated(TEXT("PillarActivated"));
	inline const FName PuzzleDone(TEXT("PuzzleDone"));
	inline const FName EchoSpawned(TEXT("EchoSpawned"));
	inline const FName EchoCollected(TEXT("EchoCollected"));
	inline const FName EchoDelivered(TEXT("EchoDelivered"));
	inline const FName AllDelivered(TEXT("AllDelivered"));
	inline const FName FinalePlayed(TEXT("FinalePlayed"));
}

namespace EchoAssets
{
	/** Opaque material with BaseColor, Roughness, EmissiveColor and EmissiveStrength parameters. */
	inline const TCHAR* const SurfaceMaterial = TEXT("/Game/LEVEL/Echo/Materials/M_EchoSurface.M_EchoSurface");
	inline const TCHAR* const GlowMaterial = TEXT("/Game/LEVEL/Tower1/Materials/M_TowerParticle.M_TowerParticle");
	inline const TCHAR* const TextTable = TEXT("/Game/LEVEL/Echo/DT_EchoText.DT_EchoText");
	inline const TCHAR* const EventTable = TEXT("/Game/LEVEL/Echo/DT_EchoEvents.DT_EchoEvents");
	inline const TCHAR* const AudioTable = TEXT("/Game/LEVEL/Echo/DT_EchoAudio.DT_EchoAudio");
	inline const TCHAR* const TowerMesh = TEXT("/Game/LEVEL/Echo/Meshes/SM_BellTower.SM_BellTower");
	inline const TCHAR* const RingMesh = TEXT("/Game/LEVEL/Echo/Meshes/SM_EchoRing.SM_EchoRing");
	inline const TCHAR* const Sphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	inline const TCHAR* const Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	inline const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
}
