// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Fonts/SlateFontInfo.h"
#include "InputCoreTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EchoUIStyle.generated.h"

class SEchoGlyph;
class UImage;
class UTextBlock;
class UWidgetTree;

/** Line drawings of the final UI, taken from the 样张 SVGs, plus the rings and key-cap marks built from circles. */
UENUM()
enum class EEchoGlyph : uint8
{
	None,
	/** Circle outline across the whole box; Fill paints the inside. */
	Ring,
	/** Filled circle with a soft outer ring, the focus mark of menu buttons. */
	FocusRing,
	/** Four dots in a diamond with one lit: a brand-free picture of a gamepad face button. */
	PadBottom,
	PadRight,
	PadLeft,
	PadTop,
	Listen,
	Turn,
	Take,
	Give,
	Wind,
	Wood,
	Water
};

/** Draws one glyph with Slate lines, so it stays sharp at any size and takes any colour. */
UCLASS()
class THAT_API UEchoGlyph : public UWidget
{
	GENERATED_BODY()

public:
	void SetGlyph(EEchoGlyph InGlyph);
	void SetColor(const FLinearColor& InColor);
	void SetFill(const FLinearColor& InFill);
	/** Line width: pixels for rings, 48-unit viewBox units for the drawings (the 样张 uses 1.6). */
	void SetStroke(float InStroke);
	void SetSize(float InSize);

	EEchoGlyph GetGlyph() const { return Glyph; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void SynchronizeProperties() override;

private:
	EEchoGlyph Glyph = EEchoGlyph::None;
	FLinearColor Color = FLinearColor::White;
	FLinearColor Fill = FLinearColor::Transparent;
	float Stroke = 1.6f;
	float Size = 38.0f;

	TSharedPtr<SEchoGlyph> Slate;
};

/** Tools for Scripts/ue/ui_assets.py. */
UCLASS()
class THAT_API UEchoUITools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Editor only: makes or refills a font face asset from a font file. The normal import path flushes the Slate
	 * font cache, which crashes the pythonscript commandlet, so the script calls this and saves the result itself.
	 */
	UFUNCTION(BlueprintCallable, Category="Echo|Editor")
	static UObject* CreateFontFaceFromFile(const FString& FontFile, const FString& PackagePath);
};

/**
 * The final UI's look in one place (样张 Version 3, 定稿): in-scene words in Noto Sans SC Light on a soft dark wash,
 * the ending and the menus in the 声纹环 style. Lengths are pixels on the 1920 x 1080 design canvas, which is
 * one Slate unit at the default DPI curve.
 */
namespace EchoUI
{
	/** Anchors on screen height from the art sign-off. */
	inline constexpr float TitleY = 0.42f;
	inline constexpr float CenterY = 0.27f;
	inline constexpr float PromptY = 0.75f;
	inline constexpr float BottomY = 0.88f;
	inline constexpr float TopY = 0.11f;

	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float Alpha = 1.0f);
	const FLinearColor& Teal();
	const FLinearColor& Ink();
	const FLinearColor& Navy();
	const FLinearColor& Warm();
	const FLinearColor& KeyDark();

	bool IsEnglish();

	/** Darkness of the wash under in-scene words; the art sign-off is 20%. Console: Echo.UIWashDepth. */
	float WashDepth();

	/** Noto Sans SC Light at a size in design pixels; LetterSpacing is in 1/1000 em. */
	FSlateFontInfo Font(float Pixels, int32 LetterSpacing = 0);

	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Text, float Pixels, const FLinearColor& Color, int32 LetterSpacing = 0);

	/** The shared text shadow that keeps words readable on a 20% wash: rgba(12,16,32,.55). */
	void ApplyShadow(UTextBlock* Text);

	/** A soft texture stretched over its slot and tinted. */
	UImage* MakeSoftImage(UWidgetTree* Tree, const TCHAR* TexturePath, const FLinearColor& Tint);

	/**
	 * Puts Content on the soft dark wash: padding 12 by 48, wash inset 4 by 14, fully round ends, noisy blurred edge.
	 * LineHeight is the height of one line of the content, which sets how far the soft edge spills.
	 * WashOut receives the wash image so its depth can follow the console variable.
	 */
	UWidget* MakeWashed(UWidgetTree* Tree, UWidget* Content, float LineHeight, UImage** WashOut = nullptr);
	void SetWashDepth(UImage* Wash, float Depth);

	/** Round key caps for the given keys; keyboard letters share one pill, as WASD. */
	UWidget* MakeKeyCaps(UWidgetTree* Tree, const TArray<FKey>& Keys, const UObject* Context, bool bPressed);

	/** Short name of a key in the current language, such as 空格 or 左摇杆. */
	FText KeyLabel(const FKey& Key, const UObject* Context);

	/** The lit dot for a gamepad face button, or None for any other key. */
	EEchoGlyph PadGlyph(const FKey& Key);

	/** Drawing that goes with an interaction prompt text key. */
	EEchoGlyph PromptGlyph(FName PromptKey);

	/** Symbol of a court: wind, wood or water. */
	EEchoGlyph RegionGlyph(FName RegionId);
}
