// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoGardenSubsystem.h"

#include "Echo/EchoArtSettings.h"
#include "Echo/EchoHudWidget.h"
#include "Echo/EchoRegion.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "that.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Echo/EchoPlayerComponent.h"

static const TCHAR* const EchoSaveSlot = TEXT("EchoGarden");

static TAutoConsoleVariable<FString> CVarEchoLanguage(TEXT("Echo.Language"), TEXT("zh"), TEXT("Echo Garden text language: zh or en."));

void UEchoGardenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TextTable = LoadObject<UDataTable>(nullptr, EchoAssets::TextTable);
	EventTable = LoadObject<UDataTable>(nullptr, EchoAssets::EventTable);
	AudioTable = LoadObject<UDataTable>(nullptr, EchoAssets::AudioTable);

	const auto AddVoice = [this](const TCHAR* Region, const TCHAR* Stem, const FLinearColor& Color)
	{
		FEchoVoice& Voice = Voices.AddDefaulted_GetRef();
		Voice.RegionId = Region;
		Voice.StemKey = Stem;
		Voice.Color = Color;
	};
	const UEchoArtSettings& Art = UEchoArtSettings::Get();
	AddVoice(TEXT("Base"), TEXT("Stem_Base"), Art.VoiceBase);
	AddVoice(TEXT("Wind"), TEXT("Stem_Wind"), Art.VoiceWind);
	AddVoice(TEXT("Wood"), TEXT("Stem_Wood"), Art.VoiceWood);
	AddVoice(TEXT("Water"), TEXT("Stem_Water"), Art.VoiceWater);

	LoadProgress();
	// The base voice plays from the first moment and is not tied to any court.
	Voices[0].bUnlocked = true;
}

UEchoGardenSubsystem* UEchoGardenSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UEchoGardenSubsystem>() : nullptr;
}

EEchoRegionState UEchoGardenSubsystem::GetRegionState(FName RegionId) const
{
	const EEchoRegionState* State = RegionStates.Find(RegionId);
	return State ? *State : EEchoRegionState::NotListened;
}

void UEchoGardenSubsystem::SetRegionState(FName RegionId, EEchoRegionState State)
{
	if (static_cast<uint8>(State) <= static_cast<uint8>(GetRegionState(RegionId)))
	{
		return;
	}
	RegionStates.Add(RegionId, State);
	SaveProgress();
	OnRegionChanged.Broadcast(RegionId, State);
}

void UEchoGardenSubsystem::ResetRegion(FName RegionId)
{
	RegionStates.Remove(RegionId);
	if (CarriedRegion == RegionId)
	{
		SetCarried(NAME_None);
	}
	const int32 VoiceIndex = FindVoice(RegionId);
	if (VoiceIndex != INDEX_NONE)
	{
		SetVoiceUnlocked(VoiceIndex, false);
	}
	SaveProgress();
	OnRegionChanged.Broadcast(RegionId, EEchoRegionState::NotListened);
}

void UEchoGardenSubsystem::SetCarried(FName RegionId)
{
	if (CarriedRegion != RegionId)
	{
		CarriedRegion = RegionId;
		SaveProgress();
		OnCarriedChanged.Broadcast(RegionId);
	}
}

int32 UEchoGardenSubsystem::DeliverCarried()
{
	const int32 VoiceIndex = FindVoice(CarriedRegion);
	if (VoiceIndex == INDEX_NONE || Voices[VoiceIndex].bUnlocked)
	{
		return INDEX_NONE;
	}
	const FName Region = CarriedRegion;
	SetCarried(NAME_None);
	SetRegionState(Region, EEchoRegionState::Delivered);
	SetVoiceUnlocked(VoiceIndex, true);
	FireEvent(EchoEvents::EchoDelivered, Region);
	if (AreAllDelivered())
	{
		FireEvent(EchoEvents::AllDelivered);
		bEndingReached = true;
		if (!GIsEditor)
		{
			UGameplayStatics::DeleteGameInSlot(EchoSaveSlot, 0);
		}
	}
	return VoiceIndex;
}

int32 UEchoGardenSubsystem::FindVoice(FName RegionId) const
{
	if (RegionId.IsNone())
	{
		return INDEX_NONE;
	}
	return Voices.IndexOfByPredicate([RegionId](const FEchoVoice& Voice) { return Voice.RegionId == RegionId; });
}

bool UEchoGardenSubsystem::AreAllDelivered() const
{
	return Voices.Num() > 0 && !Voices.ContainsByPredicate([](const FEchoVoice& Voice) { return !Voice.bUnlocked; });
}

void UEchoGardenSubsystem::SetVoiceUnlocked(int32 VoiceIndex, bool bUnlocked)
{
	if (Voices.IsValidIndex(VoiceIndex) && Voices[VoiceIndex].bUnlocked != bUnlocked)
	{
		Voices[VoiceIndex].bUnlocked = bUnlocked;
		SaveProgress();
		OnVoiceChanged.Broadcast(VoiceIndex, bUnlocked);
	}
}

void UEchoGardenSubsystem::SetFirstListenDone()
{
	bFirstListenDone = true;
	SaveProgress();
}

void UEchoGardenSubsystem::SetBasicsDone()
{
	bBasicsDone = true;
	SaveProgress();
}

bool UEchoGardenSubsystem::HasProgress() const
{
	if (RegionStates.Num() > 0 || IsCarrying() || bFirstListenDone)
	{
		return true;
	}
	// The base voice is always on; any other open voice means an echo was delivered.
	for (int32 Index = 1; Index < Voices.Num(); ++Index)
	{
		if (Voices[Index].bUnlocked)
		{
			return true;
		}
	}
	return false;
}

void UEchoGardenSubsystem::ResetProgress()
{
	RegionStates.Empty();
	CarriedRegion = NAME_None;
	for (int32 Index = 1; Index < Voices.Num(); ++Index)
	{
		Voices[Index].bUnlocked = false;
	}
	bFirstListenDone = false;
	bBasicsDone = false;
	bEndingReached = false;
	UGameplayStatics::DeleteGameInSlot(EchoSaveSlot, 0);
}

float UEchoGardenSubsystem::GetEventEndSeconds(FName Event) const
{
	float End = 0.0f;
	if (EventTable)
	{
		TArray<FEchoEventRow*> Rows;
		EventTable->GetAllRows(TEXT("EchoEvents"), Rows);
		for (const FEchoEventRow* Row : Rows)
		{
			if (Row->Event == Event)
			{
				End = FMath::Max(End, Row->Delay + Row->Seconds);
			}
		}
	}
	return End;
}

USoundBase* UEchoGardenSubsystem::GetSound(FName Key) const
{
	const FEchoAudioRow* Row = AudioTable && !Key.IsNone() ? AudioTable->FindRow<FEchoAudioRow>(Key, TEXT("EchoAudio"), false) : nullptr;
	return Row ? Row->Sound.Get() : nullptr;
}

void UEchoGardenSubsystem::PlaySound2D(FName Key) const
{
	if (USoundBase* Sound = GetSound(Key))
	{
		UE_LOG(Logthat, Log, TEXT("Echo sound: %s"), *Key.ToString());
		UGameplayStatics::PlaySound2D(GetGameInstance()->GetWorld(), Sound);
	}
}

void UEchoGardenSubsystem::FireEvent(FName Event, FName Region)
{
	UE_LOG(Logthat, Display, TEXT("Echo event: %s %s"), *Event.ToString(), *Region.ToString());
	OnEchoEvent.Broadcast(Event, Region);
	if (!EventTable)
	{
		return;
	}
	TArray<FEchoEventRow*> Rows;
	EventTable->GetAllRows(TEXT("EchoEvents"), Rows);
	UWorld* World = GetGameInstance()->GetWorld();
	for (const FEchoEventRow* Row : Rows)
	{
		if (Row->Event != Event || (!Row->Region.IsNone() && Row->Region != Region))
		{
			continue;
		}
		if (Row->Delay <= 0.0f || !World)
		{
			PlayEventRow(*Row);
			continue;
		}
		FTimerHandle Timer;
		World->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, Copy = *Row]() { PlayEventRow(Copy); }), Row->Delay, false);
	}
}

void UEchoGardenSubsystem::PlayEventRow(const FEchoEventRow& Row)
{
	if (!Row.TextKey.IsNone())
	{
		Say(Row.Line, Row.TextKey, Row.Seconds);
	}
	PlaySound2D(Row.SoundKey);
}

FText UEchoGardenSubsystem::GetText(FName Key) const
{
	const FEchoTextRow* Row = TextTable ? TextTable->FindRow<FEchoTextRow>(Key, TEXT("EchoText"), false) : nullptr;
	if (!Row)
	{
		return FText::FromName(Key);
	}
	return FText::FromString(CVarEchoLanguage.GetValueOnGameThread() == TEXT("en") ? Row->En : Row->Zh);
}

void UEchoGardenSubsystem::SetHud(UEchoHudWidget* InHud)
{
	Hud = InHud;
}

void UEchoGardenSubsystem::Say(EEchoLine Line, FName Key, float Seconds)
{
	SayText(Line, GetText(Key), Seconds);
}

void UEchoGardenSubsystem::SayText(EEchoLine Line, const FText& Text, float Seconds)
{
	if (UEchoHudWidget* Widget = Hud.Get())
	{
		Widget->ShowLine(Line, Text, Seconds);
	}
}

void UEchoGardenSubsystem::SaveProgress() const
{
	// Play In Editor always starts clean so each test run begins from the first state.
	if (GIsEditor || bEndingReached)
	{
		return;
	}
	UEchoSaveGame* Save = Cast<UEchoSaveGame>(UGameplayStatics::CreateSaveGameObject(UEchoSaveGame::StaticClass()));
	Save->RegionStates = RegionStates;
	Save->CarriedRegion = CarriedRegion;
	Save->bFirstListenDone = bFirstListenDone;
	Save->bBasicsDone = bBasicsDone;
	for (const FEchoVoice& Voice : Voices)
	{
		Save->UnlockedVoices.Add(Voice.bUnlocked);
	}
	UGameplayStatics::SaveGameToSlot(Save, EchoSaveSlot, 0);
}

void UEchoGardenSubsystem::LoadProgress()
{
	if (GIsEditor || !UGameplayStatics::DoesSaveGameExist(EchoSaveSlot, 0))
	{
		return;
	}
	if (const UEchoSaveGame* Save = Cast<UEchoSaveGame>(UGameplayStatics::LoadGameFromSlot(EchoSaveSlot, 0)))
	{
		RegionStates = Save->RegionStates;
		CarriedRegion = Save->CarriedRegion;
		bFirstListenDone = Save->bFirstListenDone;
		bBasicsDone = Save->bBasicsDone;
		for (int32 Index = 0; Index < Voices.Num() && Index < Save->UnlockedVoices.Num(); ++Index)
		{
			Voices[Index].bUnlocked = Save->UnlockedVoices[Index];
		}
	}
}

// ---------------------------------------------------------------- Test tools

static AEchoRegion* FindRegion(UWorld* World, FName RegionId)
{
	for (TActorIterator<AEchoRegion> It(World); It; ++It)
	{
		if (It->RegionId == RegionId)
		{
			return *It;
		}
	}
	return nullptr;
}

static FAutoConsoleCommandWithWorldAndArgs EchoStatusCommand(TEXT("Echo.Status"), TEXT("Prints garden progress."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(World);
		if (!Garden)
		{
			return;
		}
		for (const FEchoVoice& Voice : Garden->GetVoices())
		{
			UE_LOG(Logthat, Display, TEXT("Echo voice %s: unlocked=%d state=%d"), *Voice.RegionId.ToString(), Voice.bUnlocked, static_cast<int32>(Garden->GetRegionState(Voice.RegionId)));
		}
		UE_LOG(Logthat, Display, TEXT("Echo carried: %s"), *Garden->GetCarriedRegion().ToString());
	}));

static FAutoConsoleCommandWithWorldAndArgs EchoResetCommand(TEXT("Echo.Reset"), TEXT("Echo.Reset <Wind|Wood|Water>: resets one region for testing."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() == 0)
		{
			return;
		}
		const FName RegionId(*Args[0]);
		if (AEchoRegion* Region = FindRegion(World, RegionId))
		{
			Region->ResetPuzzle();
		}
		else if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(World))
		{
			Garden->ResetRegion(RegionId);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs EchoSolveCommand(TEXT("Echo.Solve"), TEXT("Echo.Solve <Wind|Wood|Water>: solves the region in this level."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEchoRegion* Region = Args.Num() > 0 ? FindRegion(World, FName(*Args[0])) : nullptr)
		{
			Region->DebugSolve();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs EchoInteractCommand(TEXT("Echo.Interact"), TEXT("Presses interact for the player, including holds."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (UEchoPlayerComponent* Player = Pawn ? Pawn->FindComponentByClass<UEchoPlayerComponent>() : nullptr)
		{
			Player->DebugInteract();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs EchoGiveCommand(TEXT("Echo.Give"), TEXT("Echo.Give <Wind|Wood|Water>: gives that echo to the player, to test the tower directly."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(World);
		if (Garden && Args.Num() > 0)
		{
			const FName RegionId(*Args[0]);
			Garden->SetRegionState(RegionId, EEchoRegionState::Collected);
			Garden->SetCarried(RegionId);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs EchoEventCommand(TEXT("Echo.Event"), TEXT("Echo.Event <Name> [Region]: fires a garden event."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(World);
		if (Garden && Args.Num() > 0)
		{
			Garden->FireEvent(FName(*Args[0]), Args.Num() > 1 ? FName(*Args[1]) : FName());
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs EchoVoiceCommand(TEXT("Echo.Voice"), TEXT("Echo.Voice <index> <0|1>: switches any voice on or off."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(World);
		if (Garden && Args.Num() >= 2)
		{
			Garden->SetVoiceUnlocked(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1]) != 0);
		}
	}));
