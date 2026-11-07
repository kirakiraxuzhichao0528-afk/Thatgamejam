// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "EchoMenuWidget.generated.h"

class UCanvasPanel;
class UEchoGlyph;
class USlider;
class UTextBlock;
class UVerticalBox;

enum class EEchoMenuPage : uint8
{
	Main,
	Pause,
	Settings,
	Help,
	Confirm,
	Credits
};

/** A menu entry: a ring and a word on no box at all (样张 声纹环). Settings rows add a value on the right. */
UCLASS()
class THAT_API UEchoMenuButton : public UButton
{
	GENERATED_BODY()

public:
	TFunction<void()> OnActivate;
	TFunction<void(int32)> OnAdjust;
	TFunction<void(float)> OnSlide;

	/** Text table row of the label; also tells Back which entry opened a page. */
	FName TextKey;

	UPROPERTY(Transient)
	TObjectPtr<UEchoGlyph> Ring;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Visual;

	UPROPERTY(Transient)
	TObjectPtr<USlider> Slider;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Value;

	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleSlider(float InValue);
};

/**
 * Main menu, pause, settings, controls, the new-game question and the credits, all built in code like the HUD
 * (需求表 SPEC-07). The 声纹环 look: no boxes, one soft wash under the whole list, a ring that fills for focus.
 */
UCLASS()
class THAT_API UEchoMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Opens a page; settings and controls remember where they came from for Back. */
	void ShowPage(EEchoMenuPage Page);
	EEchoMenuPage GetPage() const;

	/** Goes back one page. Returns false when there is nowhere to go back to. */
	bool Back();

	void FocusDefault();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Build();
	void BuildMain();
	void BuildPause();
	void BuildSettings();
	void BuildHelp();
	void BuildConfirm();
	void BuildCredits();

	/** The ring-and-word list on its soft wash, anchored at a point of the screen. */
	UVerticalBox* AddList(const FVector2D& Anchor, const FVector2D& Alignment, FName HeadingKey);
	UEchoMenuButton* AddButton(UVerticalBox* List, FName TextKey, TFunction<void()> Action);
	UEchoMenuButton* AddSettingRow(UVerticalBox* List, FName TextKey, int32 Setting);
	void AddTitle(const FVector2D& Anchor, const FText& Text, float Pixels, int32 LetterSpacing);
	void RefreshSettingRow(UEchoMenuButton* Row, int32 Setting);
	void AdjustSetting(int32 Setting, int32 Direction, UEchoMenuButton* Row);
	UEchoMenuButton* GetFocusedButton() const;
	FText Text(FName Key) const;
	void HandleLanguageChanged();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEchoMenuButton>> Buttons;

	TArray<EEchoMenuPage> Stack;
	int32 DefaultFocus = 0;

	/** A button's action, run on the next tick so a page can rebuild outside its own click. */
	TFunction<void()> Pending;

	/** Hover moves the focus only when the mouse really moves, so arrow keys are not undone by a resting cursor. */
	FVector2D LastCursor = FVector2D::ZeroVector;
	FDelegateHandle LanguageHandle;
};
