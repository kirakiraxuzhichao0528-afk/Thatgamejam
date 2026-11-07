// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Echo/EchoGardenSubsystem.h"

static const float EchoLineFadeSeconds = 0.8f;

TSharedRef<SWidget> UEchoHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		// Sizes are the 样张 pixels at 1080p; English runs one step smaller because its lines are longer.
		const FLinearColor White = FLinearColor::White;
		CenterSymbol = WidgetTree->ConstructWidget<UEchoGlyph>();
		CenterSymbol->SetSize(64.0f);
		CenterSymbol->SetVisibility(ESlateVisibility::Collapsed);
		PlaceOnCanvas(AddLine(EEchoLine::Center, 42.0f, 36.0f, 1200.0f, White, 0, CenterSymbol).Box, EchoUI::CenterY);
		PlaceOnCanvas(AddLine(EEchoLine::Bottom, 30.0f, 28.0f, 1360.0f, White, 0).Box, EchoUI::BottomY);

		// The court name and toasts share the top of the screen; when both show, the name sits above.
		TopStack = WidgetTree->ConstructWidget<UVerticalBox>();
		TopStack->SetVisibility(ESlateVisibility::HitTestInvisible);
		for (const EEchoLine Line : {EEchoLine::Plate, EEchoLine::Toast})
		{
			const bool bPlate = Line == EEchoLine::Plate;
			FTimedLine& Timed = AddLine(Line, bPlate ? 44.0f : 27.0f, bPlate ? 40.0f : 25.0f, bPlate ? 1200.0f : 1000.0f, bPlate ? White : EchoUI::Warm(), bPlate ? 300 : 0);
			UVerticalBoxSlot* StackSlot = TopStack->AddChildToVerticalBox(Timed.Box);
			StackSlot->SetHorizontalAlignment(HAlign_Center);
			StackSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, bPlate ? 18.0f : 0.0f));
		}
		PlaceOnCanvas(TopStack, EchoUI::TopY);

		AddTitleCard();

		PromptRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		UImage* PromptWash = nullptr;
		PromptBox = EchoUI::MakeWashed(WidgetTree, PromptRow, 52.0f, &PromptWash);
		Washes.Add(PromptWash);
		PromptBox->SetVisibility(ESlateVisibility::Collapsed);
		PlaceOnCanvas(PromptBox, EchoUI::PromptY);

		DebugBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Debug"));
		FSlateFontInfo DebugFont = DebugBlock->GetFont();
		DebugFont.Size = 13;
		DebugBlock->SetFont(DebugFont);
		DebugBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* DebugSlot = Root->AddChildToCanvas(DebugBlock);
		DebugSlot->SetAutoSize(true);
		DebugSlot->SetPosition(FVector2D(24.0f, 24.0f));
		AppliedDepth = EchoUI::WashDepth();
	}
	return Super::RebuildWidget();
}

void UEchoHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->OnEchoEvent.AddUniqueDynamic(this, &UEchoHudWidget::HandleEchoEvent);
	}
}

void UEchoHudWidget::NativeDestruct()
{
	if (UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this))
	{
		Garden->OnEchoEvent.RemoveDynamic(this, &UEchoHudWidget::HandleEchoEvent);
	}
	Super::NativeDestruct();
}

UEchoHudWidget::FTimedLine& UEchoHudWidget::AddLine(EEchoLine Line, float Pixels, float EnglishPixels, float WrapWidth, const FLinearColor& Color, int32 LetterSpacing, UWidget* Above)
{
	UTextBlock* Text = EchoUI::MakeText(WidgetTree, FText::GetEmpty(), Pixels, Color, LetterSpacing);
	Text->SetJustification(ETextJustify::Center);
	Text->SetAutoWrapText(false);
	// The wash adds 48 px on each side, so the words wrap inside the 样张 text width.
	Text->SetWrapTextAt(WrapWidth - 96.0f);
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);

	UWidget* Content = Text;
	if (Above)
	{
		UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
		UVerticalBoxSlot* AboveSlot = Stack->AddChildToVerticalBox(Above);
		AboveSlot->SetHorizontalAlignment(HAlign_Center);
		AboveSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
		UVerticalBoxSlot* TextSlot = Stack->AddChildToVerticalBox(Text);
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		Content = Stack;
	}

	UImage* Wash = nullptr;
	UWidget* Box = EchoUI::MakeWashed(WidgetTree, Content, Pixels * 1.5f, &Wash);
	Washes.Add(Wash);
	Box->SetRenderOpacity(0.0f);
	Box->SetVisibility(ESlateVisibility::Collapsed);

	FTimedLine& Timed = Lines.Add(Line);
	Timed.Box = Box;
	Timed.Text = Text;
	Timed.Pixels = Pixels;
	Timed.EnglishPixels = EnglishPixels;
	Timed.LetterSpacing = LetterSpacing;
	return Timed;
}

void UEchoHudWidget::PlaceOnCanvas(UWidget* Widget, float AnchorY)
{
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
	CanvasSlot->SetAnchors(FAnchors(0.5f, AnchorY));
	CanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	CanvasSlot->SetOffsets(FMargin(0.0f));
	CanvasSlot->SetAutoSize(true);
}

void UEchoHudWidget::AddTitleCard()
{
	// 声纹环 ending title: soft dark halo, three thin teal rings (300, 480, 660 px) and the word at 130 px.
	UOverlay* Group = WidgetTree->ConstructWidget<UOverlay>();
	Group->SetVisibility(ESlateVisibility::Collapsed);
	Group->SetRenderOpacity(0.0f);

	USizeBox* HaloBox = WidgetTree->ConstructWidget<USizeBox>();
	HaloBox->SetWidthOverride(760.0f);
	HaloBox->SetHeightOverride(760.0f);
	HaloBox->SetContent(EchoUI::MakeSoftImage(WidgetTree, EchoAssets::UIHalo, EchoUI::Navy().CopyWithNewOpacity(0.55f)));
	UOverlaySlot* HaloSlot = Group->AddChildToOverlay(HaloBox);
	HaloSlot->SetHorizontalAlignment(HAlign_Center);
	HaloSlot->SetVerticalAlignment(VAlign_Center);
	for (const float Diameter : {300.0f, 480.0f, 660.0f})
	{
		UEchoGlyph* Ring = WidgetTree->ConstructWidget<UEchoGlyph>();
		Ring->SetGlyph(EEchoGlyph::Ring);
		Ring->SetSize(Diameter);
		Ring->SetStroke(2.0f);
		Ring->SetColor(EchoUI::Teal().CopyWithNewOpacity(0.6f));
		UOverlaySlot* RingSlot = Group->AddChildToOverlay(Ring);
		RingSlot->SetHorizontalAlignment(HAlign_Center);
		RingSlot->SetVerticalAlignment(VAlign_Center);
	}
	UTextBlock* Word = EchoUI::MakeText(WidgetTree, FText::GetEmpty(), 130.0f, FLinearColor::White, 300);
	Word->SetJustification(ETextJustify::Center);
	UOverlaySlot* WordSlot = Group->AddChildToOverlay(Word);
	WordSlot->SetHorizontalAlignment(HAlign_Center);
	WordSlot->SetVerticalAlignment(VAlign_Center);
	PlaceOnCanvas(Group, EchoUI::TitleY);

	FTimedLine& Timed = Lines.Add(EEchoLine::Title);
	Timed.Box = Group;
	Timed.Text = Word;
	Timed.Pixels = 130.0f;
	Timed.EnglishPixels = 104.0f;
	Timed.LetterSpacing = 300;
}

void UEchoHudWidget::HandleEchoEvent(FName Event, FName Region)
{
	// The echo's name line that follows carries the court's symbol above it (UI-13).
	if (Event == EchoEvents::EchoCollected)
	{
		PendingSymbol = Region;
	}
}

void UEchoHudWidget::ShowLine(EEchoLine Line, const FText& Text, float Seconds)
{
	FTimedLine* Timed = Lines.Find(Line);
	if (!Timed)
	{
		return;
	}
	Timed->Text->SetFont(EchoUI::Font(EchoUI::IsEnglish() ? Timed->EnglishPixels : Timed->Pixels, Timed->LetterSpacing));
	Timed->Text->SetText(Text);
	Timed->Remaining = Seconds;
	Timed->Box->SetRenderOpacity(1.0f);
	Timed->Box->SetVisibility(ESlateVisibility::HitTestInvisible);

	if (Line == EEchoLine::Center && CenterSymbol)
	{
		const EEchoGlyph Symbol = EchoUI::RegionGlyph(PendingSymbol);
		const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
		const int32 Voice = Garden ? Garden->FindVoice(PendingSymbol) : INDEX_NONE;
		CenterSymbol->SetGlyph(Symbol);
		CenterSymbol->SetColor(Voice != INDEX_NONE ? Garden->GetVoices()[Voice].Color : FLinearColor::White);
		CenterSymbol->SetVisibility(Symbol != EEchoGlyph::None ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		PendingSymbol = NAME_None;
	}
}

void UEchoHudWidget::SetPrompt(const FEchoPromptView& View)
{
	if (View.SameLayout(Prompt))
	{
		return;
	}
	Prompt = View;
	RebuildPrompt();
}

void UEchoHudWidget::RebuildPrompt()
{
	if (!PromptRow)
	{
		return;
	}
	PromptRow->ClearChildren();
	if (Prompt.IsEmpty())
	{
		PromptBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	PromptBox->SetVisibility(ESlateVisibility::HitTestInvisible);

	const auto Add = [this](UWidget* Widget)
	{
		UHorizontalBoxSlot* RowSlot = PromptRow->AddChildToHorizontalBox(Widget);
		RowSlot->SetVerticalAlignment(VAlign_Center);
		RowSlot->SetPadding(FMargin(PromptRow->GetChildrenCount() > 1 ? 14.0f : 0.0f, 0.0f, 0.0f, 0.0f));
	};
	if (Prompt.Keys.Num() > 0)
	{
		Add(EchoUI::MakeKeyCaps(WidgetTree, Prompt.Keys, this, Prompt.bPressed));
	}
	if (Prompt.Icon != EEchoGlyph::None)
	{
		UEchoGlyph* Icon = WidgetTree->ConstructWidget<UEchoGlyph>();
		Icon->SetGlyph(Prompt.Icon);
		Icon->SetSize(38.0f);
		Icon->SetStroke(1.6f);
		Add(Icon);
	}
	const bool bEnglish = EchoUI::IsEnglish();
	if (Prompt.bHold)
	{
		const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(this);
		Add(EchoUI::MakeText(WidgetTree, Garden ? Garden->GetText(TEXT("UI_HINT_HOLD")) : FText::GetEmpty(), bEnglish ? 24.0f : 26.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.8f)));
	}
	Add(EchoUI::MakeText(WidgetTree, Prompt.Verb, bEnglish ? 28.0f : 30.0f, FLinearColor::White));
}

void UEchoHudWidget::SetDebugText(const FString& Text)
{
	if (DebugBlock)
	{
		DebugBlock->SetText(FText::FromString(Text));
	}
}

void UEchoHudWidget::UpdateLines(float DeltaSeconds)
{
	for (TPair<EEchoLine, FTimedLine>& Pair : Lines)
	{
		FTimedLine& Timed = Pair.Value;
		if (Timed.Remaining > -EchoLineFadeSeconds)
		{
			Timed.Remaining -= DeltaSeconds;
			const float Opacity = FMath::Clamp(1.0f + Timed.Remaining / EchoLineFadeSeconds, 0.0f, 1.0f);
			Timed.Box->SetRenderOpacity(Opacity);
			if (Opacity <= 0.0f)
			{
				Timed.Box->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}

	// Lets the wash depth be tuned live from the console.
	const float Depth = EchoUI::WashDepth();
	if (!FMath::IsNearlyEqual(Depth, AppliedDepth))
	{
		AppliedDepth = Depth;
		for (UImage* Wash : Washes)
		{
			EchoUI::SetWashDepth(Wash, Depth);
		}
	}
}
