// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EchoShell.generated.h"

class FEchoInputDeviceProcessor;
class UEchoMenuWidget;
class UEchoPlayerComponent;
class USoundClass;
class USoundMix;
enum class EEchoMenuPage : uint8;

/** Player settings. Kept in their own slot, so starting a new game never resets them. */
UCLASS()
class THAT_API UEchoSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString Language = TEXT("zh");

	UPROPERTY()
	float MasterVolume = 1.0f;

	UPROPERTY()
	float MusicVolume = 1.0f;

	UPROPERTY()
	float SfxVolume = 1.0f;

	UPROPERTY()
	float CameraSensitivity = 1.0f;
};

enum class EEchoSetting : uint8
{
	Master,
	Music,
	Sfx,
	Camera
};

enum class EEchoShellState : uint8
{
	Boot,
	MainMenu,
	Playing,
	Paused,
	Credits
};

/**
 * The game around the garden: the main menu laid over the start of the long bridge, pause, settings,
 * and the credits after the ending. The level is never swapped; starting over reloads the same map.
 */
UCLASS()
class THAT_API UEchoShellSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UEchoShellSubsystem* Get(const UObject* WorldContext);

	/** The player component calls this once its HUD exists; the shell then shows the main menu or starts play. */
	void OnPlayerReady(UEchoPlayerComponent* InPlayer);

	/** New game: asks first when there is progress to lose, then clears it and reloads the level. */
	void NewGame(bool bConfirmed);
	void ContinueGame();
	void TogglePause();
	void ReturnToMainMenu();
	void QuitGame();

	EEchoShellState GetState() const { return State; }
	bool IsUsingGamepad() const;
	UEchoPlayerComponent* GetPlayer() const { return Player.Get(); }

	float GetSetting(EEchoSetting Setting) const;
	void SetSetting(EEchoSetting Setting, float Value);
	FString GetLanguage() const;
	void SetLanguage(const FString& Language);
	void SaveSettings();
	float GetCameraSensitivity() const;

	/** Sound class for the music stems; everything without a class falls into the effects class. */
	USoundClass* GetMusicClass() const { return MusicClass; }

	/** Plays a short effect for the volume sliders, also while paused. */
	void PlayPreviewSound();

	FSimpleMulticastDelegate OnLanguageChanged;
	FSimpleMulticastDelegate OnDeviceChanged;

private:
	void ShowMenu(EEchoMenuPage Page);
	void CloseMenu();
	void StartPlaying();
	void ReloadLevel();
	void ShowCredits();
	void ApplyAudio();
	void ApplyLanguage();
	void ApplyCursor();
	void HandleDeviceChanged();

	UFUNCTION()
	void HandleEchoEvent(FName Event, FName Region);

	UPROPERTY()
	TObjectPtr<UEchoSettingsSave> Settings;

	UPROPERTY()
	TObjectPtr<UEchoMenuWidget> Menu;

	UPROPERTY()
	TObjectPtr<USoundMix> VolumeMix;

	UPROPERTY()
	TObjectPtr<USoundClass> MusicClass;

	UPROPERTY()
	TObjectPtr<USoundClass> SfxClass;

	TWeakObjectPtr<UEchoPlayerComponent> Player;
	TWeakObjectPtr<UWorld> MixWorld;
	TSharedPtr<FEchoInputDeviceProcessor> DeviceProcessor;
	EEchoShellState State = EEchoShellState::Boot;
	bool bSkipMenuOnce = false;
	double LastPreviewTime = -1.0;
};
