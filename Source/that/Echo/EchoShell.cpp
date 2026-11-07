// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoShell.h"

#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoHudWidget.h"
#include "Echo/EchoMenuWidget.h"
#include "Echo/EchoPlayerComponent.h"
#include "Echo/EchoTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "TimerManager.h"
#include "that.h"

static const TCHAR* const EchoSettingsSlot = TEXT("EchoSettings");

static TAutoConsoleVariable<int32> CVarEchoSkipMenu(TEXT("Echo.SkipMenu"), 0, TEXT("1 starts play straight away instead of showing the main menu."));

/** Remembers whether the last input came from a gamepad, so prompts can show the right keys. */
class FEchoInputDeviceProcessor : public IInputProcessor
{
public:
	TFunction<void()> OnChanged;
	bool bGamepad = false;

	void Set(bool bInGamepad)
	{
		if (bInGamepad != bGamepad)
		{
			bGamepad = bInGamepad;
			if (OnChanged)
			{
				OnChanged();
			}
		}
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Set(InKeyEvent.GetKey().IsGamepadKey());
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		// A dead zone, so a drifting stick does not flip the prompts back and forth.
		if (InAnalogInputEvent.GetKey().IsGamepadKey() && FMath::Abs(InAnalogInputEvent.GetAnalogValue()) > 0.35f)
		{
			Set(true);
		}
		return false;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (MouseEvent.GetCursorDelta().SizeSquared() > 4.0f)
		{
			Set(false);
		}
		return false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		Set(false);
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("EchoInputDevice"); }
};

void UEchoShellSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UEchoGardenSubsystem* Garden = Collection.InitializeDependency<UEchoGardenSubsystem>();
	if (Garden)
	{
		Garden->OnEchoEvent.AddDynamic(this, &UEchoShellSubsystem::HandleEchoEvent);
	}

	if (UGameplayStatics::DoesSaveGameExist(EchoSettingsSlot, 0))
	{
		Settings = Cast<UEchoSettingsSave>(UGameplayStatics::LoadGameFromSlot(EchoSettingsSlot, 0));
	}
	if (!Settings)
	{
		Settings = Cast<UEchoSettingsSave>(UGameplayStatics::CreateSaveGameObject(UEchoSettingsSave::StaticClass()));
	}
	ApplyLanguage();

	VolumeMix = LoadObject<USoundMix>(nullptr, EchoAssets::VolumeMix, nullptr, LOAD_NoWarn);
	MusicClass = LoadObject<USoundClass>(nullptr, EchoAssets::MusicClass, nullptr, LOAD_NoWarn);
	SfxClass = LoadObject<USoundClass>(nullptr, EchoAssets::SfxClass, nullptr, LOAD_NoWarn);

	if (FSlateApplication::IsInitialized())
	{
		DeviceProcessor = MakeShared<FEchoInputDeviceProcessor>();
		TWeakObjectPtr<UEchoShellSubsystem> WeakThis(this);
		DeviceProcessor->OnChanged = [WeakThis]()
		{
			if (UEchoShellSubsystem* Shell = WeakThis.Get())
			{
				Shell->HandleDeviceChanged();
			}
		};
		FSlateApplication::Get().RegisterInputPreProcessor(DeviceProcessor);
	}
}

void UEchoShellSubsystem::Deinitialize()
{
	if (DeviceProcessor && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(DeviceProcessor);
	}
	DeviceProcessor.Reset();
	Super::Deinitialize();
}

UEchoShellSubsystem* UEchoShellSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UEchoShellSubsystem>() : nullptr;
}

bool UEchoShellSubsystem::IsUsingGamepad() const
{
	return DeviceProcessor && DeviceProcessor->bGamepad;
}

void UEchoShellSubsystem::OnPlayerReady(UEchoPlayerComponent* InPlayer)
{
	Player = InPlayer;
	Menu = nullptr;
	ApplyAudio();
	if (bSkipMenuOnce || CVarEchoSkipMenu.GetValueOnGameThread() != 0)
	{
		bSkipMenuOnce = false;
		StartPlaying();
		return;
	}
	State = EEchoShellState::MainMenu;
	ShowMenu(EEchoMenuPage::Main);
}

void UEchoShellSubsystem::ShowMenu(EEchoMenuPage Page)
{
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	APlayerController* Controller = PlayerComponent ? PlayerComponent->GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller)
	{
		return;
	}
	if (!Menu)
	{
		Menu = CreateWidget<UEchoMenuWidget>(Controller, UEchoMenuWidget::StaticClass());
		Menu->AddToViewport(50);
	}
	Menu->ShowPage(Page);
	if (UEchoHudWidget* Hud = PlayerComponent->GetHud())
	{
		// The menu and the credits stand alone; pause keeps the HUD dimmed underneath.
		Hud->SetVisibility(Page == EEchoMenuPage::Pause ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Menu->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Controller->SetInputMode(InputMode);
	ApplyCursor();
	Menu->FocusDefault();
}

void UEchoShellSubsystem::CloseMenu()
{
	SaveSettings();
	if (Menu)
	{
		Menu->RemoveFromParent();
		Menu = nullptr;
	}
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	if (!PlayerComponent)
	{
		return;
	}
	if (UEchoHudWidget* Hud = PlayerComponent->GetHud())
	{
		Hud->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (APlayerController* Controller = PlayerComponent->GetWorld()->GetFirstPlayerController())
	{
		Controller->SetInputMode(FInputModeGameOnly());
		Controller->SetShowMouseCursor(false);
	}
}

void UEchoShellSubsystem::StartPlaying()
{
	CloseMenu();
	State = EEchoShellState::Playing;
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(PlayerComponent))
	{
		// Sent here rather than at spawn, so the opening lines and camera wait for the player to leave the menu.
		Garden->FireEvent(EchoEvents::PlayerSpawned);
	}
	if (PlayerComponent)
	{
		PlayerComponent->StartBasics();
	}
}

void UEchoShellSubsystem::NewGame(bool bConfirmed)
{
	UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(Player.Get());
	if (!Garden || !Garden->HasProgress())
	{
		StartPlaying();
		return;
	}
	if (!bConfirmed)
	{
		ShowMenu(EEchoMenuPage::Confirm);
		return;
	}
	Garden->ResetProgress();
	bSkipMenuOnce = true;
	ReloadLevel();
}

void UEchoShellSubsystem::ContinueGame()
{
	StartPlaying();
}

void UEchoShellSubsystem::TogglePause()
{
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	if (!PlayerComponent)
	{
		return;
	}
	if (State == EEchoShellState::Playing)
	{
		State = EEchoShellState::Paused;
		UGameplayStatics::SetGamePaused(PlayerComponent, true);
		ShowMenu(EEchoMenuPage::Pause);
	}
	else if (State == EEchoShellState::Paused)
	{
		CloseMenu();
		UGameplayStatics::SetGamePaused(PlayerComponent, false);
		State = EEchoShellState::Playing;
	}
}

void UEchoShellSubsystem::ReturnToMainMenu()
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(Player.Get()))
	{
		// After the ending the save is already gone; the menu then offers only a new game on a fresh garden.
		if (Garden->IsEndingReached())
		{
			Garden->ResetProgress();
		}
	}
	bSkipMenuOnce = false;
	ReloadLevel();
}

void UEchoShellSubsystem::ReloadLevel()
{
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	UWorld* World = PlayerComponent ? PlayerComponent->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	SaveSettings();
	if (Menu)
	{
		Menu->RemoveFromParent();
		Menu = nullptr;
	}
	UGameplayStatics::SetGamePaused(World, false);
	State = EEchoShellState::Boot;
	UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, true)));
}

void UEchoShellSubsystem::QuitGame()
{
	SaveSettings();
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	UWorld* World = PlayerComponent ? PlayerComponent->GetWorld() : nullptr;
	UKismetSystemLibrary::QuitGame(World, World ? World->GetFirstPlayerController() : nullptr, EQuitPreference::Quit, false);
}

void UEchoShellSubsystem::HandleEchoEvent(FName Event, FName Region)
{
	if (Event != EchoEvents::AllDelivered)
	{
		return;
	}
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(PlayerComponent);
	if (!PlayerComponent || !Garden)
	{
		return;
	}
	// The credits wait for the last ending row of the event table plus the 0.8 s fade, so writers can
	// retime the epilogue without touching code. The player can keep walking until then.
	const float Delay = Garden->GetEventEndSeconds(EchoEvents::AllDelivered) + 1.2f;
	UE_LOG(Logthat, Display, TEXT("Echo credits in %.1f s"), Delay);
	FTimerHandle Timer;
	PlayerComponent->GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]() { ShowCredits(); }), FMath::Max(Delay, 0.1f), false);
}

void UEchoShellSubsystem::ShowCredits()
{
	if (State == EEchoShellState::Paused && Player.IsValid())
	{
		UGameplayStatics::SetGamePaused(Player.Get(), false);
	}
	State = EEchoShellState::Credits;
	ShowMenu(EEchoMenuPage::Credits);
}

void UEchoShellSubsystem::HandleDeviceChanged()
{
	ApplyCursor();
	OnDeviceChanged.Broadcast();
}

void UEchoShellSubsystem::ApplyCursor()
{
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	APlayerController* Controller = PlayerComponent ? PlayerComponent->GetWorld()->GetFirstPlayerController() : nullptr;
	if (Controller && Menu)
	{
		Controller->SetShowMouseCursor(!IsUsingGamepad());
	}
}

// ---------------------------------------------------------------- Settings

float UEchoShellSubsystem::GetSetting(EEchoSetting Setting) const
{
	switch (Setting)
	{
	case EEchoSetting::Master: return Settings->MasterVolume;
	case EEchoSetting::Music: return Settings->MusicVolume;
	case EEchoSetting::Sfx: return Settings->SfxVolume;
	case EEchoSetting::Camera: return Settings->CameraSensitivity;
	}
	return 1.0f;
}

void UEchoShellSubsystem::SetSetting(EEchoSetting Setting, float Value)
{
	switch (Setting)
	{
	case EEchoSetting::Master: Settings->MasterVolume = FMath::Clamp(Value, 0.0f, 1.0f); break;
	case EEchoSetting::Music: Settings->MusicVolume = FMath::Clamp(Value, 0.0f, 1.0f); break;
	case EEchoSetting::Sfx: Settings->SfxVolume = FMath::Clamp(Value, 0.0f, 1.0f); break;
	case EEchoSetting::Camera: Settings->CameraSensitivity = FMath::Clamp(Value, 0.25f, 2.0f); break;
	}
	ApplyAudio();
}

FString UEchoShellSubsystem::GetLanguage() const
{
	return Settings->Language;
}

void UEchoShellSubsystem::SetLanguage(const FString& Language)
{
	Settings->Language = Language == TEXT("en") ? TEXT("en") : TEXT("zh");
	ApplyLanguage();
	OnLanguageChanged.Broadcast();
}

float UEchoShellSubsystem::GetCameraSensitivity() const
{
	return Settings ? Settings->CameraSensitivity : 1.0f;
}

void UEchoShellSubsystem::SaveSettings()
{
	if (Settings)
	{
		UGameplayStatics::SaveGameToSlot(Settings, EchoSettingsSlot, 0);
	}
}

void UEchoShellSubsystem::ApplyLanguage()
{
	if (IConsoleVariable* Language = IConsoleManager::Get().FindConsoleVariable(TEXT("Echo.Language")))
	{
		Language->Set(*Settings->Language, ECVF_SetByCode);
	}
}

void UEchoShellSubsystem::ApplyAudio()
{
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	UWorld* World = PlayerComponent ? PlayerComponent->GetWorld() : nullptr;
	if (!World || !VolumeMix)
	{
		return;
	}
	if (MixWorld.Get() != World)
	{
		MixWorld = World;
		UGameplayStatics::PushSoundMixModifier(World, VolumeMix);
	}
	// The master slider scales both groups directly, so the classes need no parent.
	if (MusicClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(World, VolumeMix, MusicClass, Settings->MasterVolume * Settings->MusicVolume, 1.0f, 0.0f, false);
	}
	if (SfxClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(World, VolumeMix, SfxClass, Settings->MasterVolume * Settings->SfxVolume, 1.0f, 0.0f, false);
	}
}

void UEchoShellSubsystem::PlayPreviewSound()
{
	UEchoPlayerComponent* PlayerComponent = Player.Get();
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(PlayerComponent);
	if (!Garden)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPreviewTime < 0.25)
	{
		return;
	}
	LastPreviewTime = Now;
	if (USoundBase* Sound = Garden->GetSound(TEXT("Sfx_Interact")))
	{
		UGameplayStatics::PlaySound2D(PlayerComponent, Sound, 1.0f, 1.0f, 0.0f, nullptr, nullptr, true);
	}
}
