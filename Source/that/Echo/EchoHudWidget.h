// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EchoTypes.h"
#include "EchoHudWidget.generated.h"

class UCanvasPanel;
class UTextBlock;

/** Text-only HUD built entirely in code: subtitles, whispers, toasts, the title card, the interaction prompt and a debug block. */
UCLASS()
class THAT_API UEchoHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowLine(EEchoLine Line, const FText& Text, float Seconds);
	void SetPrompt(const FText& Text);
	void SetDebugText(const FString& Text);

	/** Fades the timed lines. Called by the player component. */
	void UpdateLines(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	struct FTimedLine
	{
		UTextBlock* Block = nullptr;
		float Remaining = 0.0f;
	};

	UTextBlock* MakeBlock(UCanvasPanel* Root, const TCHAR* Name, float AnchorY, int32 FontSize, const FLinearColor& Color);

	TMap<EEchoLine, FTimedLine> Lines;

	/** Keeps the timed blocks alive; they are also owned by the widget tree. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Blocks;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DebugBlock;
};
