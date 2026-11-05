// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

static const float EchoLineFadeSeconds = 0.8f;

TSharedRef<SWidget> UEchoHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		Lines.Add(EEchoLine::Title).Block = MakeBlock(Root, TEXT("Title"), 0.42f, 56, FLinearColor(1.0f, 0.93f, 0.75f));
		Lines.Add(EEchoLine::Center).Block = MakeBlock(Root, TEXT("Center"), 0.32f, 30, FLinearColor(0.96f, 0.96f, 0.92f));
		Lines.Add(EEchoLine::Bottom).Block = MakeBlock(Root, TEXT("Bottom"), 0.84f, 24, FLinearColor(0.85f, 0.9f, 0.95f));
		Lines.Add(EEchoLine::Toast).Block = MakeBlock(Root, TEXT("Toast"), 0.72f, 22, FLinearColor(1.0f, 0.85f, 0.7f));
		PromptBlock = MakeBlock(Root, TEXT("Prompt"), 0.62f, 22, FLinearColor::White);
		PromptBlock->SetRenderOpacity(1.0f);

		DebugBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Debug"));
		FSlateFontInfo DebugFont = DebugBlock->GetFont();
		DebugFont.Size = 13;
		DebugBlock->SetFont(DebugFont);
		DebugBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* DebugSlot = Root->AddChildToCanvas(DebugBlock);
		DebugSlot->SetAutoSize(true);
		DebugSlot->SetPosition(FVector2D(24.0f, 24.0f));
	}
	return Super::RebuildWidget();
}

UTextBlock* UEchoHudWidget::MakeBlock(UCanvasPanel* Root, const TCHAR* Name, float AnchorY, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(1.0f, 1.0f));
	Block->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
	Block->SetJustification(ETextJustify::Center);
	Block->SetAutoWrapText(true);
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	Block->SetRenderOpacity(0.0f);

	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Block);
	CanvasSlot->SetAnchors(FAnchors(0.12f, AnchorY, 0.88f, AnchorY));
	CanvasSlot->SetAlignment(FVector2D(0.0f, 0.5f));
	CanvasSlot->SetOffsets(FMargin(0.0f));
	CanvasSlot->SetAutoSize(true);

	Blocks.Add(Block);
	return Block;
}

void UEchoHudWidget::ShowLine(EEchoLine Line, const FText& Text, float Seconds)
{
	if (FTimedLine* Timed = Lines.Find(Line))
	{
		Timed->Block->SetText(Text);
		Timed->Remaining = Seconds;
		Timed->Block->SetRenderOpacity(1.0f);
	}
}

void UEchoHudWidget::SetPrompt(const FText& Text)
{
	if (PromptBlock)
	{
		PromptBlock->SetText(Text);
	}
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
			Timed.Block->SetRenderOpacity(FMath::Clamp(1.0f + Timed.Remaining / EchoLineFadeSeconds, 0.0f, 1.0f));
		}
	}
}
