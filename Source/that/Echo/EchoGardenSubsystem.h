// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EchoTypes.h"
#include "EchoGardenSubsystem.generated.h"

class UDataTable;
class UEchoHudWidget;
class USoundBase;

UCLASS()
class THAT_API UEchoSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TMap<FName, EEchoRegionState> RegionStates;

	UPROPERTY()
	TArray<bool> UnlockedVoices;

	UPROPERTY()
	FName CarriedRegion;

	UPROPERTY()
	bool bFirstListenDone = false;

	/** The opening move, look and jump hints have been completed. */
	UPROPERTY()
	bool bBasicsDone = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FEchoRegionChanged, FName /*RegionId*/, EEchoRegionState /*State*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FEchoVoiceChanged, int32 /*VoiceIndex*/, bool /*bUnlocked*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FEchoCarriedChanged, FName /*RegionId*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEchoEventSignature, FName, Event, FName, Region);

/**
 * The one place that stores garden progress, text, sounds and events: region states,
 * the voice table and the echo being carried. Puzzle actors and the tower only read
 * and write through here. Lives on the game instance, so progress survives level changes.
 */
UCLASS()
class THAT_API UEchoGardenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UEchoGardenSubsystem* Get(const UObject* WorldContext);

	EEchoRegionState GetRegionState(FName RegionId) const;

	/** Moves a region forward. Going backwards is ignored; use ResetRegion. */
	void SetRegionState(FName RegionId, EEchoRegionState State);

	/** Test tool: clears a region, its carried echo and its voice. */
	void ResetRegion(FName RegionId);

	FName GetCarriedRegion() const { return CarriedRegion; }
	bool IsCarrying() const { return !CarriedRegion.IsNone(); }
	void SetCarried(FName RegionId);

	/** Hands the carried echo to the tower. Returns the voice it unlocked, or INDEX_NONE if the delivery is not valid. */
	int32 DeliverCarried();

	const TArray<FEchoVoice>& GetVoices() const { return Voices; }
	int32 FindVoice(FName RegionId) const;

	/** True once the echoes of all three courts are in the tower. */
	bool AreAllDelivered() const;
	void SetVoiceUnlocked(int32 VoiceIndex, bool bUnlocked);

	bool IsFirstListenDone() const { return bFirstListenDone; }
	void SetFirstListenDone();

	bool AreBasicsDone() const { return bBasicsDone; }
	void SetBasicsDone();

	/** True when anything has moved past the first state, so the main menu offers 继续. */
	bool HasProgress() const;

	/** New game: forgets every region, voice and carried echo and deletes the save. The level must be reloaded after. */
	void ResetProgress();

	/** True after the ending, when the save has already been deleted. */
	bool IsEndingReached() const { return bEndingReached; }

	/** Seconds from the event until its last table row has finished showing, so the credits can wait for the epilogue. */
	float GetEventEndSeconds(FName Event) const;

	/** Text in the current language; shows the key itself if the row is missing. */
	FText GetText(FName Key) const;

	void SetHud(UEchoHudWidget* InHud);
	void Say(EEchoLine Line, FName Key, float Seconds = 5.0f);
	void SayText(EEchoLine Line, const FText& Text, float Seconds = 5.0f);

	/** Sound from the audio table, or null while that row has no asset. */
	USoundBase* GetSound(FName Key) const;
	void PlaySound2D(FName Key) const;

	/**
	 * Sends a generic event: Blueprint listeners get it through OnEchoEvent,
	 * and every matching row of the event table plays its line and sound.
	 */
	UFUNCTION(BlueprintCallable, Category="Echo")
	void FireEvent(FName Event, FName Region = NAME_None);

	UPROPERTY(BlueprintAssignable, Category="Echo")
	FEchoEventSignature OnEchoEvent;

	FEchoRegionChanged OnRegionChanged;
	FEchoVoiceChanged OnVoiceChanged;
	FEchoCarriedChanged OnCarriedChanged;

	/** The player is put back on safe ground when falling below this height. The region in the level sets it. */
	float ResetBelowZ = -5000.0f;

private:
	void PlayEventRow(const FEchoEventRow& Row);
	void SaveProgress() const;
	void LoadProgress();

	UPROPERTY()
	TMap<FName, EEchoRegionState> RegionStates;

	UPROPERTY()
	TArray<FEchoVoice> Voices;

	UPROPERTY()
	FName CarriedRegion;

	UPROPERTY()
	TObjectPtr<UDataTable> TextTable;

	UPROPERTY()
	TObjectPtr<UDataTable> EventTable;

	UPROPERTY()
	TObjectPtr<UDataTable> AudioTable;

	TWeakObjectPtr<UEchoHudWidget> Hud;
	bool bFirstListenDone = false;
	bool bBasicsDone = false;

	/** After the ending the save is gone, so the next launch starts a new game. */
	bool bEndingReached = false;
};
