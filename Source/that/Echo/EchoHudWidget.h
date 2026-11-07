// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EchoTypes.h"
#include "EchoUIStyle.h"
#include "EchoHudWidget.generated.h"

class UCanvasPanel;
class UHorizontalBox;
class UImage;
class UTextBlock;
class UVerticalBox;

/** What the interaction prompt shows: key caps for the device in use, a drawing, an optional 长按 and the verb. */
struct FEchoPromptView
{
	TArray<FKey> Keys;
	EEchoGlyph Icon = EEchoGlyph::None;
	bool bHold = false;
	bool bPressed = false;
	FText Verb;

	bool IsEmpty() const { return Verb.IsEmpty(); }

	bool SameLayout(const FEchoPromptView& Other) const
	{
		return Keys == Other.Keys && Icon == Other.Icon && bHold == Other.bHold && bPressed == Other.bPressed && Verb.EqualTo(Other.Verb);
	}
};

/**
 * The in-scene HUD, built entirely in code (需求表 SPEC-07): subtitles, whispers, toasts, the court name plate,
 * the title card, the interaction prompt and a debug block. Words sit on a soft dark wash (样张 定稿, 留白);
 * the title card uses the 声纹环 rings.
 */
UCLASS()
class THAT_API UEchoHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowLine(EEchoLine Line, const FText& Text, float Seconds);
	void SetPrompt(const FEchoPromptView& View);
	void SetDebugText(const FString& Text);

	/** Fades the timed lines. Called by the player component. */
	void UpdateLines(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	struct FTimedLine
	{
		UWidget* Box = nullptr;
		UTextBlock* Text = nullptr;
		float Pixels = 30.0f;
		float EnglishPixels = 28.0f;
		int32 LetterSpacing = 0;
		float Remaining = -1.0f;
	};

	UFUNCTION()
	void HandleEchoEvent(FName Event, FName Region);

	/** One washed line of text placed in Parent (the canvas when Anchor is set, otherwise the top stack). */
	FTimedLine& AddLine(EEchoLine Line, float Pixels, float EnglishPixels, float WrapWidth, const FLinearColor& Color, int32 LetterSpacing, UWidget* Above = nullptr);
	void PlaceOnCanvas(UWidget* Widget, float AnchorY);
	void AddTitleCard();
	void RebuildPrompt();

	TMap<EEchoLine, FTimedLine> Lines;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TopStack;

	UPROPERTY(Transient)
	TObjectPtr<UEchoGlyph> CenterSymbol;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> PromptBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> PromptRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DebugBlock;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Washes;

	FEchoPromptView Prompt;
	FName PendingSymbol;
	float AppliedDepth = -1.0f;
};
