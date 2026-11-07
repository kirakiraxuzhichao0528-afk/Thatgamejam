// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoPlayerComponent.h"
#include "Echo/EchoShell.h"
#include "Echo/EchoTypes.h"
#include "Echo/EchoUIStyle.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
	constexpr float ButtonPixels = 32.0f;
	constexpr float HeadingPixels = 44.0f;
	constexpr int32 HeadingSpacing = 300;
	constexpr int32 LanguageRow = 4;

	FLinearColor PressedText()
	{
		return EchoUI::Srgb(207, 214, 230);
	}
}

void UEchoMenuButton::HandleClicked()
{
	if (OnActivate)
	{
		OnActivate();
	}
}

void UEchoMenuButton::HandleSlider(float InValue)
{
	if (OnSlide)
	{
		OnSlide(InValue);
	}
}

TSharedRef<SWidget> UEchoMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		SetIsFocusable(true);
	}
	return Super::RebuildWidget();
}

void UEchoMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
	{
		LanguageHandle = Shell->OnLanguageChanged.AddUObject(this, &UEchoMenuWidget::HandleLanguageChanged);
	}
}

void UEchoMenuWidget::NativeDestruct()
{
	if (UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
	{
		Shell->OnLanguageChanged.Remove(LanguageHandle);
	}
	Super::NativeDestruct();
}

FText UEchoMenuWidget::Text(FName Key) const
{
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	return Garden ? Garden->GetText(Key) : FText::FromName(Key);
}

void UEchoMenuWidget::ShowPage(EEchoMenuPage Page)
{
	if (Page == EEchoMenuPage::Main || Page == EEchoMenuPage::Pause || Page == EEchoMenuPage::Credits)
	{
		Stack.Reset();
	}
	Stack.Push(Page);
	Build();
	FocusDefault();
}

EEchoMenuPage UEchoMenuWidget::GetPage() const
{
	return Stack.Num() > 0 ? Stack.Last() : EEchoMenuPage::Main;
}

bool UEchoMenuWidget::Back()
{
	if (Stack.Num() <= 1)
	{
		return false;
	}
	if (Stack.Last() == EEchoMenuPage::Settings)
	{
		if (UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
		{
			Shell->SaveSettings();
		}
	}
	const EEchoMenuPage Left = Stack.Pop();
	Build();
	// Land back on the entry that opened the page.
	const FName Opener = Left == EEchoMenuPage::Settings ? FName(TEXT("UI_MENU_SETTINGS")) : Left == EEchoMenuPage::Help ? FName(TEXT("UI_PAUSE_HELP")) : FName(TEXT("UI_MENU_NEW"));
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		if (Buttons[Index]->TextKey == Opener)
		{
			DefaultFocus = Index;
		}
	}
	FocusDefault();
	return true;
}

void UEchoMenuWidget::FocusDefault()
{
	if (Buttons.IsValidIndex(DefaultFocus))
	{
		Buttons[DefaultFocus]->SetUserFocus(GetOwningPlayer());
		Buttons[DefaultFocus]->SetKeyboardFocus();
	}
}

void UEchoMenuWidget::HandleLanguageChanged()
{
	UEchoMenuButton* Focused = GetFocusedButton();
	const int32 Index = Focused ? Buttons.IndexOfByKey(Focused) : 0;
	Build();
	DefaultFocus = FMath::Clamp(Index, 0, FMath::Max(Buttons.Num() - 1, 0));
	FocusDefault();
}

UEchoMenuButton* UEchoMenuWidget::GetFocusedButton() const
{
	for (UEchoMenuButton* Button : Buttons)
	{
		if (Button->HasUserFocus(GetOwningPlayer()) || Button->HasKeyboardFocus())
		{
			return Button;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------- Pages

void UEchoMenuWidget::Build()
{
	if (!Root)
	{
		TakeWidget();
	}
	Root->ClearChildren();
	Buttons.Reset();
	DefaultFocus = 0;

	const UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	const EEchoMenuPage Page = GetPage();
	const bool bPaused = Shell && Shell->GetState() == EEchoShellState::Paused;
	float Dim = 0.0f;
	if (Page == EEchoMenuPage::Credits)
	{
		Dim = 0.4f;
	}
	else if (bPaused || Page == EEchoMenuPage::Confirm)
	{
		Dim = 0.35f;
	}
	if (Dim > 0.0f)
	{
		UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
		Shade->SetBrushColor(EchoUI::Ink().CopyWithNewOpacity(Dim));
		Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* ShadeSlot = Root->AddChildToCanvas(Shade);
		ShadeSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		ShadeSlot->SetOffsets(FMargin(0.0f));
	}

	switch (Page)
	{
	case EEchoMenuPage::Main: BuildMain(); break;
	case EEchoMenuPage::Pause: BuildPause(); break;
	case EEchoMenuPage::Settings: BuildSettings(); break;
	case EEchoMenuPage::Help: BuildHelp(); break;
	case EEchoMenuPage::Confirm: BuildConfirm(); break;
	case EEchoMenuPage::Credits: BuildCredits(); break;
	}
}

void UEchoMenuWidget::AddTitle(const FVector2D& Anchor, const FText& TitleText, float Pixels, int32 LetterSpacing)
{
	// 声纹环 title: a soft dark halo with three thin teal rings around the word.
	const float Scale = Pixels / 130.0f;
	UOverlay* Group = WidgetTree->ConstructWidget<UOverlay>();
	Group->SetVisibility(ESlateVisibility::HitTestInvisible);

	USizeBox* HaloBox = WidgetTree->ConstructWidget<USizeBox>();
	HaloBox->SetWidthOverride(760.0f * Scale);
	HaloBox->SetHeightOverride(760.0f * Scale);
	HaloBox->SetContent(EchoUI::MakeSoftImage(WidgetTree, EchoAssets::UIHalo, EchoUI::Navy().CopyWithNewOpacity(0.55f)));
	UOverlaySlot* HaloSlot = Group->AddChildToOverlay(HaloBox);
	HaloSlot->SetHorizontalAlignment(HAlign_Center);
	HaloSlot->SetVerticalAlignment(VAlign_Center);

	for (const float Diameter : {300.0f, 480.0f, 660.0f})
	{
		UEchoGlyph* Ring = WidgetTree->ConstructWidget<UEchoGlyph>();
		Ring->SetGlyph(EEchoGlyph::Ring);
		Ring->SetSize(Diameter * Scale);
		Ring->SetStroke(2.0f);
		Ring->SetColor(EchoUI::Teal().CopyWithNewOpacity(0.6f));
		UOverlaySlot* RingSlot = Group->AddChildToOverlay(Ring);
		RingSlot->SetHorizontalAlignment(HAlign_Center);
		RingSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* Word = EchoUI::MakeText(WidgetTree, TitleText, Pixels, FLinearColor::White, LetterSpacing);
	Word->SetJustification(ETextJustify::Center);
	UOverlaySlot* WordSlot = Group->AddChildToOverlay(Word);
	WordSlot->SetHorizontalAlignment(HAlign_Center);
	WordSlot->SetVerticalAlignment(VAlign_Center);

	UCanvasPanelSlot* GroupSlot = Root->AddChildToCanvas(Group);
	GroupSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	GroupSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	GroupSlot->SetAutoSize(true);
}

UVerticalBox* UEchoMenuWidget::AddList(const FVector2D& Anchor, const FVector2D& Alignment, FName HeadingKey)
{
	// No boxes: the whole list sits on one soft wash, as in the 样张 (inset -110 -190 -110 -170).
	UOverlay* Group = WidgetTree->ConstructWidget<UOverlay>();
	UImage* Wash = EchoUI::MakeSoftImage(WidgetTree, EchoAssets::UIMenuWash, EchoUI::Navy().CopyWithNewOpacity(0.62f));
	UOverlaySlot* WashSlot = Group->AddChildToOverlay(Wash);
	WashSlot->SetHorizontalAlignment(HAlign_Fill);
	WashSlot->SetVerticalAlignment(VAlign_Fill);
	WashSlot->SetPadding(FMargin(-170.0f, -110.0f, -190.0f, -110.0f));

	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>();
	Group->AddChildToOverlay(List);
	if (!HeadingKey.IsNone())
	{
		UTextBlock* Heading = EchoUI::MakeText(WidgetTree, Text(HeadingKey), HeadingPixels, FLinearColor::White, HeadingSpacing);
		UVerticalBoxSlot* HeadingSlot = List->AddChildToVerticalBox(Heading);
		HeadingSlot->SetPadding(FMargin(18.0f, 0.0f, 0.0f, 24.0f));
	}

	UCanvasPanelSlot* GroupSlot = Root->AddChildToCanvas(Group);
	GroupSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	GroupSlot->SetAlignment(Alignment);
	GroupSlot->SetAutoSize(true);
	return List;
}

UEchoMenuButton* UEchoMenuWidget::AddButton(UVerticalBox* List, FName TextKey, TFunction<void()> Action)
{
	UEchoMenuButton* Button = WidgetTree->ConstructWidget<UEchoMenuButton>(UEchoMenuButton::StaticClass());
	Button->TextKey = TextKey;
	FButtonStyle Style;
	Style.SetNormal(FSlateNoResource());
	Style.SetHovered(FSlateNoResource());
	Style.SetPressed(FSlateNoResource());
	Style.SetDisabled(FSlateNoResource());
	Style.SetNormalPadding(FMargin(0.0f));
	Style.SetPressedPadding(FMargin(0.0f));
	Button->SetStyle(Style);

	// 样张 button: a 26 px ring 18 px in, the word at 70 px, 14 px above and below, 34 px on the right.
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UEchoGlyph* Ring = WidgetTree->ConstructWidget<UEchoGlyph>();
	Ring->SetGlyph(EEchoGlyph::Ring);
	Ring->SetSize(26.0f);
	Ring->SetStroke(2.0f);
	UHorizontalBoxSlot* RingSlot = Row->AddChildToHorizontalBox(Ring);
	RingSlot->SetVerticalAlignment(VAlign_Center);
	RingSlot->SetPadding(FMargin(18.0f, 0.0f, 26.0f, 0.0f));

	UTextBlock* Label = EchoUI::MakeText(WidgetTree, Text(TextKey), ButtonPixels, FLinearColor::White);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Label);
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetMinDesiredWidth(300.0f);
	Size->SetContent(Row);
	if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Button->SetContent(Size)))
	{
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Center);
		ContentSlot->SetPadding(FMargin(0.0f, 14.0f, 34.0f, 14.0f));
	}

	Button->Ring = Ring;
	Button->Label = Label;
	Button->Visual = Row;
	// Run the action on the next tick, so a page can rebuild without pulling the button out from under its own click.
	TWeakObjectPtr<UEchoMenuWidget> WeakThis(this);
	Button->OnActivate = [WeakThis, Action = MoveTemp(Action)]()
	{
		if (UEchoMenuWidget* Self = WeakThis.Get())
		{
			Self->Pending = Action;
		}
	};
	Button->OnClicked.AddDynamic(Button, &UEchoMenuButton::HandleClicked);

	UVerticalBoxSlot* ButtonSlot = List->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	Buttons.Add(Button);
	return Button;
}

UEchoMenuButton* UEchoMenuWidget::AddSettingRow(UVerticalBox* List, FName TextKey, int32 Setting)
{
	UEchoMenuButton* Row = AddButton(List, TextKey, nullptr);
	UHorizontalBox* Line = Cast<UHorizontalBox>(Row->Visual);

	// Labels share one column, so every control starts at the same place.
	if (UHorizontalBoxSlot* LabelSlot = Cast<UHorizontalBoxSlot>(Row->Label->Slot))
	{
		Line->RemoveChild(Row->Label);
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>();
		LabelBox->SetWidthOverride(EchoUI::IsEnglish() ? 340.0f : 260.0f);
		LabelBox->SetContent(Row->Label);
		UHorizontalBoxSlot* BoxSlot = Line->AddChildToHorizontalBox(LabelBox);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (Setting != LanguageRow)
	{
		const EEchoSetting Kind = static_cast<EEchoSetting>(Setting);
		USlider* Slider = WidgetTree->ConstructWidget<USlider>();
		Slider->IsFocusable = false;
		Slider->SetMinValue(Kind == EEchoSetting::Camera ? 0.25f : 0.0f);
		Slider->SetMaxValue(Kind == EEchoSetting::Camera ? 2.0f : 1.0f);
		Slider->SetStepSize(0.05f);
		FSliderStyle Style;
		const FSlateRoundedBoxBrush Bar(FLinearColor(1.0f, 1.0f, 1.0f, 0.35f), 1.0f, FVector2f(8.0f, 2.0f));
		const FSlateRoundedBoxBrush Thumb(FLinearColor::White, 9.0f, FVector2f(18.0f, 18.0f));
		Style.SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetDisabledBarImage(Bar);
		Style.SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetDisabledThumbImage(Thumb);
		Style.SetBarThickness(2.0f);
		Slider->SetWidgetStyle(Style);
		Slider->OnValueChanged.AddDynamic(Row, &UEchoMenuButton::HandleSlider);
		USizeBox* SliderBox = WidgetTree->ConstructWidget<USizeBox>();
		SliderBox->SetWidthOverride(320.0f);
		SliderBox->SetHeightOverride(32.0f);
		SliderBox->SetContent(Slider);
		UHorizontalBoxSlot* SliderSlot = Line->AddChildToHorizontalBox(SliderBox);
		SliderSlot->SetVerticalAlignment(VAlign_Center);
		Row->Slider = Slider;

		TWeakObjectPtr<UEchoMenuWidget> WeakThis(this);
		TWeakObjectPtr<UEchoMenuButton> WeakRow(Row);
		Row->OnSlide = [WeakThis, WeakRow, Kind, Setting](float InValue)
		{
			UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(WeakThis.Get());
			if (!Shell || !WeakRow.IsValid())
			{
				return;
			}
			Shell->SetSetting(Kind, InValue);
			WeakThis->RefreshSettingRow(WeakRow.Get(), Setting);
			if (Kind == EEchoSetting::Master || Kind == EEchoSetting::Sfx)
			{
				Shell->PlayPreviewSound();
			}
		};
	}

	UTextBlock* Value = EchoUI::MakeText(WidgetTree, FText::GetEmpty(), 28.0f, FLinearColor::White);
	USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>();
	ValueBox->SetWidthOverride(Setting == LanguageRow ? 240.0f : 110.0f);
	ValueBox->SetContent(Value);
	UHorizontalBoxSlot* ValueSlot = Line->AddChildToHorizontalBox(ValueBox);
	ValueSlot->SetVerticalAlignment(VAlign_Center);
	ValueSlot->SetPadding(FMargin(Setting == LanguageRow ? 0.0f : 24.0f, 0.0f, 0.0f, 0.0f));
	Row->Value = Value;

	TWeakObjectPtr<UEchoMenuWidget> WeakThis(this);
	TWeakObjectPtr<UEchoMenuButton> WeakRow(Row);
	Row->OnAdjust = [WeakThis, WeakRow, Setting](int32 Direction)
	{
		if (WeakThis.IsValid() && WeakRow.IsValid())
		{
			WeakThis->AdjustSetting(Setting, Direction, WeakRow.Get());
		}
	};
	if (Setting == LanguageRow)
	{
		Row->OnActivate = [WeakThis, WeakRow]()
		{
			if (WeakThis.IsValid() && WeakRow.IsValid())
			{
				WeakThis->Pending = [WeakThis, WeakRow]()
				{
					if (WeakThis.IsValid() && WeakRow.IsValid())
					{
						WeakThis->AdjustSetting(LanguageRow, 1, WeakRow.Get());
					}
				};
			}
		};
	}
	RefreshSettingRow(Row, Setting);
	return Row;
}

void UEchoMenuWidget::RefreshSettingRow(UEchoMenuButton* Row, int32 Setting)
{
	const UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	if (!Shell || !Row || !Row->Value)
	{
		return;
	}
	if (Setting == LanguageRow)
	{
		// Language names are shown in their own script, whatever the current language.
		Row->Value->SetText(FText::FromString(Shell->GetLanguage() == TEXT("en") ? TEXT("‹  English  ›") : TEXT("‹  中文  ›")));
		return;
	}
	const float Current = Shell->GetSetting(static_cast<EEchoSetting>(Setting));
	Row->Value->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Current * 100.0f))));
	if (Row->Slider)
	{
		Row->Slider->SetValue(Current);
	}
}

void UEchoMenuWidget::AdjustSetting(int32 Setting, int32 Direction, UEchoMenuButton* Row)
{
	UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	if (!Shell)
	{
		return;
	}
	if (Setting == LanguageRow)
	{
		// Two languages, so either direction switches; the page rebuilds itself through OnLanguageChanged.
		Shell->SetLanguage(Shell->GetLanguage() == TEXT("en") ? TEXT("zh") : TEXT("en"));
		return;
	}
	const EEchoSetting Kind = static_cast<EEchoSetting>(Setting);
	Shell->SetSetting(Kind, Shell->GetSetting(Kind) + 0.05f * Direction);
	RefreshSettingRow(Row, Setting);
	if (Kind == EEchoSetting::Master || Kind == EEchoSetting::Sfx)
	{
		Shell->PlayPreviewSound();
	}
}

void UEchoMenuWidget::BuildMain()
{
	UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
	AddTitle(FVector2D(0.5f, 0.28f), Text(TEXT("UI_GAME_TITLE")), 130.0f, 300);
	UVerticalBox* List = AddList(FVector2D(0.08f, 0.52f), FVector2D(0.0f, 0.0f), NAME_None);
	if (Garden && Garden->HasProgress())
	{
		AddButton(List, TEXT("UI_MENU_CONTINUE"), [Shell]() { Shell->ContinueGame(); });
	}
	AddButton(List, TEXT("UI_MENU_NEW"), [Shell]() { Shell->NewGame(false); });
	AddButton(List, TEXT("UI_MENU_SETTINGS"), [this]() { ShowPage(EEchoMenuPage::Settings); });
	AddButton(List, TEXT("UI_MENU_QUIT"), [Shell]() { Shell->QuitGame(); });
}

void UEchoMenuWidget::BuildPause()
{
	UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	UVerticalBox* List = AddList(FVector2D(0.08f, 0.5f), FVector2D(0.0f, 0.5f), TEXT("UI_PAUSE_HEADING"));
	AddButton(List, TEXT("UI_PAUSE_RESUME"), [Shell]() { Shell->TogglePause(); });
	AddButton(List, TEXT("UI_PAUSE_HELP"), [this]() { ShowPage(EEchoMenuPage::Help); });
	AddButton(List, TEXT("UI_MENU_SETTINGS"), [this]() { ShowPage(EEchoMenuPage::Settings); });
	AddButton(List, TEXT("UI_PAUSE_TITLE"), [Shell]() { Shell->ReturnToMainMenu(); });
	AddButton(List, TEXT("UI_MENU_QUIT"), [Shell]() { Shell->QuitGame(); });
}

void UEchoMenuWidget::BuildSettings()
{
	UVerticalBox* List = AddList(FVector2D(0.08f, 0.5f), FVector2D(0.0f, 0.5f), TEXT("UI_MENU_SETTINGS"));
	AddSettingRow(List, TEXT("UI_SET_LANGUAGE"), LanguageRow);
	AddSettingRow(List, TEXT("UI_SET_MASTER"), static_cast<int32>(EEchoSetting::Master));
	AddSettingRow(List, TEXT("UI_SET_MUSIC"), static_cast<int32>(EEchoSetting::Music));
	AddSettingRow(List, TEXT("UI_SET_SFX"), static_cast<int32>(EEchoSetting::Sfx));
	AddSettingRow(List, TEXT("UI_SET_CAMERA"), static_cast<int32>(EEchoSetting::Camera));
	AddButton(List, TEXT("UI_BACK"), [this]() { Back(); });
}

void UEchoMenuWidget::BuildHelp()
{
	const UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	const UEchoPlayerComponent* Player = Shell ? Shell->GetPlayer() : nullptr;
	UVerticalBox* List = AddList(FVector2D(0.08f, 0.5f), FVector2D(0.0f, 0.5f), TEXT("UI_PAUSE_HELP"));

	const auto AddRow = [this, List](UWidget* Name, UWidget* Keyboard, UWidget* Gamepad)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		const float Widths[] = {EchoUI::IsEnglish() ? 300.0f : 240.0f, 360.0f, 300.0f};
		UWidget* Cells[] = {Name, Keyboard, Gamepad};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			USizeBox* Cell = WidgetTree->ConstructWidget<USizeBox>();
			Cell->SetWidthOverride(Widths[Index]);
			if (Cells[Index])
			{
				Cell->SetContent(Cells[Index]);
			}
			UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(Cell);
			CellSlot->SetVerticalAlignment(VAlign_Center);
		}
		UVerticalBoxSlot* RowSlot = List->AddChildToVerticalBox(Row);
		RowSlot->SetPadding(FMargin(18.0f, 0.0f, 0.0f, 16.0f));
	};

	const FLinearColor Dim(1.0f, 1.0f, 1.0f, 0.7f);
	AddRow(nullptr, EchoUI::MakeText(WidgetTree, Text(TEXT("UI_HELP_KEYBOARD")), 24.0f, Dim), EchoUI::MakeText(WidgetTree, Text(TEXT("UI_HELP_GAMEPAD")), 24.0f, Dim));
	const TPair<FName, EEchoInputAction> Rows[] = {
		{TEXT("UI_HELP_MOVE"), EEchoInputAction::Move},
		{TEXT("UI_HELP_LOOK"), EEchoInputAction::Look},
		{TEXT("UI_HELP_JUMP"), EEchoInputAction::Jump},
		{TEXT("UI_HELP_INTERACT"), EEchoInputAction::Interact},
		{TEXT("UI_HELP_PAUSE"), EEchoInputAction::Pause},
	};
	for (const TPair<FName, EEchoInputAction>& Entry : Rows)
	{
		UWidget* Keyboard = Player ? EchoUI::MakeKeyCaps(WidgetTree, Player->GetActionKeys(Entry.Value, false), this, false) : nullptr;
		UWidget* Gamepad = Player ? EchoUI::MakeKeyCaps(WidgetTree, Player->GetActionKeys(Entry.Value, true), this, false) : nullptr;
		AddRow(EchoUI::MakeText(WidgetTree, Text(Entry.Key), 30.0f, FLinearColor::White), Keyboard, Gamepad);
	}
	AddButton(List, TEXT("UI_BACK"), [this]() { Back(); });
}

void UEchoMenuWidget::BuildConfirm()
{
	UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	UVerticalBox* List = AddList(FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), NAME_None);
	UTextBlock* Message = EchoUI::MakeText(WidgetTree, Text(TEXT("UI_CONFIRM_NEW_GAME")), 32.0f, FLinearColor::White);
	Message->SetAutoWrapText(true);
	Message->SetWrapTextAt(760.0f);
	UVerticalBoxSlot* MessageSlot = List->AddChildToVerticalBox(Message);
	MessageSlot->SetPadding(FMargin(18.0f, 0.0f, 18.0f, 30.0f));
	AddButton(List, TEXT("UI_CONFIRM_YES"), [Shell]() { Shell->NewGame(true); });
	AddButton(List, TEXT("UI_CONFIRM_NO"), [this]() { Back(); });
	// Default to the harmless answer.
	DefaultFocus = 1;
}

void UEchoMenuWidget::BuildCredits()
{
	UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this);
	AddTitle(FVector2D(0.5f, 0.26f), Text(TEXT("CREDITS_HEADING")), 64.0f, 300);

	FString Body = Text(TEXT("CREDITS_BODY")).ToString();
	Body.ReplaceInline(TEXT("\\n"), TEXT("\n"));
	UTextBlock* Lines = EchoUI::MakeText(WidgetTree, FText::FromString(Body), 30.0f, FLinearColor::White);
	Lines->SetJustification(ETextJustify::Center);
	Lines->SetAutoWrapText(true);
	Lines->SetWrapTextAt(1100.0f);
	UCanvasPanelSlot* LinesSlot = Root->AddChildToCanvas(Lines);
	LinesSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	LinesSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	LinesSlot->SetAutoSize(true);

	UVerticalBox* List = AddList(FVector2D(0.5f, 0.78f), FVector2D(0.5f, 0.5f), NAME_None);
	AddButton(List, TEXT("UI_PAUSE_TITLE"), [Shell]() { Shell->ReturnToMainMenu(); });
	AddButton(List, TEXT("UI_MENU_QUIT"), [Shell]() { Shell->QuitGame(); });
}

// ---------------------------------------------------------------- Input and looks

FReply UEchoMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		if (!Back() && GetPage() == EEchoMenuPage::Pause)
		{
			if (UEchoShellSubsystem* Shell = UEchoShellSubsystem::Get(this))
			{
				Pending = [Shell]() { Shell->TogglePause(); };
			}
		}
		return FReply::Handled();
	}
	const bool bLeft = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
	const bool bRight = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
	if (bLeft || bRight)
	{
		UEchoMenuButton* Focused = GetFocusedButton();
		if (Focused && Focused->OnAdjust)
		{
			Focused->OnAdjust(bRight ? 1 : -1);
			return FReply::Handled();
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UEchoMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (Pending)
	{
		TFunction<void()> Action = MoveTemp(Pending);
		Pending = nullptr;
		Action();
		if (!IsValid(this) || !IsInViewport())
		{
			return;
		}
	}

	const FVector2D CursorNow = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCursorPos() : FVector2D::ZeroVector;
	const bool bMouseMoved = !CursorNow.Equals(LastCursor, 0.5);
	LastCursor = CursorNow;
	APlayerController* Owner = GetOwningPlayer();
	UEchoMenuButton* Focused = GetFocusedButton();
	for (UEchoMenuButton* Button : Buttons)
	{
		// The mouse moves the focus too, so only one entry is ever lit.
		if (bMouseMoved && Button->IsHovered() && Button != Focused)
		{
			Button->SetUserFocus(Owner);
			Button->SetKeyboardFocus();
			Focused = Button;
		}
	}
	for (UEchoMenuButton* Button : Buttons)
	{
		const bool bFocus = Button == Focused;
		const bool bPressed = Button->IsPressed();
		if (bFocus)
		{
			Button->Ring->SetGlyph(EEchoGlyph::FocusRing);
			Button->Ring->SetColor(EchoUI::Teal());
		}
		else
		{
			Button->Ring->SetGlyph(EEchoGlyph::Ring);
			Button->Ring->SetColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.7f));
			Button->Ring->SetFill(FLinearColor::Transparent);
		}
		Button->Label->SetColorAndOpacity(FSlateColor(bPressed ? PressedText() : bFocus ? EchoUI::Teal() : FLinearColor::White));
		Button->Visual->SetRenderTranslation(FVector2D(bPressed ? 4.0f : 0.0f, 0.0f));
		Button->SetRenderOpacity(Button->GetIsEnabled() ? 1.0f : 0.42f);
		if (Button->Slider)
		{
			Button->Slider->SetSliderHandleColor(bFocus ? EchoUI::Teal() : FLinearColor::White);
		}
	}
}
