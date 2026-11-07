// Copyright Epic Games, Inc. All Rights Reserved.

#include "EchoUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Echo/EchoGardenSubsystem.h"
#include "Echo/EchoTypes.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

static TAutoConsoleVariable<float> CVarEchoUIWashDepth(TEXT("Echo.UIWashDepth"), 0.2f, TEXT("Darkness of the wash under in-scene words, 0 to 1. The art sign-off is 0.2."));

// ---------------------------------------------------------------- Glyph drawings

namespace
{
	struct FGlyphCircle
	{
		float X;
		float Y;
		float R;
		bool bFill;
	};

	struct FGlyphSpec
	{
		TArray<const TCHAR*> Paths;
		TArray<FGlyphCircle> Circles;
	};

	/** The drawings of the 样张, in its 48-unit viewBox. */
	const FGlyphSpec* FindSpec(EEchoGlyph Glyph)
	{
		static const TMap<EEchoGlyph, FGlyphSpec> Specs = {
			{EEchoGlyph::Listen, {{TEXT("M19.7 18.3A8 8 0 0 1 19.7 29.7M23.9 14.1A14 14 0 0 1 23.9 33.9M28.1 9.9A20 20 0 0 1 28.1 38.1")}, {{14.0f, 24.0f, 3.0f, true}}}},
			{EEchoGlyph::Turn, {{TEXT("M35.5 14.4A15 15 0 1 0 39 24"), TEXT("M36.5 6V15H27.5")}, {}}},
			{EEchoGlyph::Take, {{TEXT("M7 27C10 37 17 41 24 41S38 37 41 27")}, {{24.0f, 14.0f, 6.0f, false}}}},
			{EEchoGlyph::Give, {{TEXT("M24 3V17M19 12.5L24 17.5L29 12.5")}, {{24.0f, 29.0f, 15.0f, false}, {24.0f, 29.0f, 4.0f, true}}}},
			{EEchoGlyph::Wind, {{TEXT("M5 18H28A6 6 0 1 0 22 12"), TEXT("M5 27H36A5.5 5.5 0 1 1 30.5 32.5"), TEXT("M5 36H17A3.5 3.5 0 1 1 13.5 39.5")}, {}}},
			{EEchoGlyph::Wood, {{TEXT("M24 5C11 14 9 31 24 43C39 31 37 14 24 5Z"), TEXT("M24 15V43M24 25L31 18.5M24 33L16.5 26.5")}, {}}},
			{EEchoGlyph::Water, {{TEXT("M24 5C17 15 12 21 12 28.5A12 12 0 0 0 36 28.5C36 21 31 15 24 5Z"), TEXT("M18 30A6 6 0 0 0 24 36")}, {}}},
		};
		return Specs.Find(Glyph);
	}

	float VectorAngle(const FVector2f& U, const FVector2f& V)
	{
		return FMath::Atan2(U.X * V.Y - U.Y * V.X, U.X * V.X + U.Y * V.Y);
	}

	/** SVG elliptical arc with no rotation, converted from endpoints to centre form and sampled. */
	void SampleArc(TArray<FVector2f>& Line, const FVector2f& From, float Rx, float Ry, bool bLarge, bool bSweep, const FVector2f& To)
	{
		Rx = FMath::Abs(Rx);
		Ry = FMath::Abs(Ry);
		if (Rx < KINDA_SMALL_NUMBER || Ry < KINDA_SMALL_NUMBER)
		{
			Line.Add(To);
			return;
		}
		const FVector2f Half = (From - To) * 0.5f;
		const float Lambda = FMath::Square(Half.X / Rx) + FMath::Square(Half.Y / Ry);
		if (Lambda > 1.0f)
		{
			Rx *= FMath::Sqrt(Lambda);
			Ry *= FMath::Sqrt(Lambda);
		}
		const float Num = FMath::Square(Rx * Ry) - FMath::Square(Rx * Half.Y) - FMath::Square(Ry * Half.X);
		const float Den = FMath::Square(Rx * Half.Y) + FMath::Square(Ry * Half.X);
		const float Coef = (bLarge == bSweep ? -1.0f : 1.0f) * FMath::Sqrt(FMath::Max(0.0f, Num / FMath::Max(Den, KINDA_SMALL_NUMBER)));
		const FVector2f CenterPrime(Coef * Rx * Half.Y / Ry, -Coef * Ry * Half.X / Rx);
		const FVector2f Center = CenterPrime + (From + To) * 0.5f;
		const FVector2f U((Half.X - CenterPrime.X) / Rx, (Half.Y - CenterPrime.Y) / Ry);
		const FVector2f V((-Half.X - CenterPrime.X) / Rx, (-Half.Y - CenterPrime.Y) / Ry);
		const float Start = VectorAngle(FVector2f(1.0f, 0.0f), U);
		float Delta = VectorAngle(U, V);
		if (!bSweep && Delta > 0.0f)
		{
			Delta -= 2.0f * PI;
		}
		else if (bSweep && Delta < 0.0f)
		{
			Delta += 2.0f * PI;
		}
		const int32 Steps = FMath::Max(4, FMath::CeilToInt(FMath::Abs(Delta) / (PI / 24.0f)));
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const float Angle = Start + Delta * Step / Steps;
			Line.Add(Center + FVector2f(Rx * FMath::Cos(Angle), Ry * FMath::Sin(Angle)));
		}
	}

	void SampleCubic(TArray<FVector2f>& Line, const FVector2f& P0, const FVector2f& P1, const FVector2f& P2, const FVector2f& P3)
	{
		for (int32 Step = 1; Step <= 16; ++Step)
		{
			const float T = Step / 16.0f;
			const float U = 1.0f - T;
			Line.Add(P0 * (U * U * U) + P1 * (3.0f * U * U * T) + P2 * (3.0f * U * T * T) + P3 * (T * T * T));
		}
	}

	/** Reads the absolute commands the 样张 uses (M L H V C S A Z) into polylines. */
	void ParsePath(const TCHAR* Path, TArray<TArray<FVector2f>>& Out)
	{
		const TCHAR* P = Path;
		TCHAR Command = 0;
		FVector2f Current(0.0f), Start(0.0f), LastControl(0.0f);
		bool bHasControl = false;

		const auto SkipSeparators = [&P]()
		{
			while (*P == TEXT(' ') || *P == TEXT(','))
			{
				++P;
			}
		};
		const auto Number = [&P, &SkipSeparators]()
		{
			SkipSeparators();
			const TCHAR* Begin = P;
			if (*P == TEXT('-') || *P == TEXT('+'))
			{
				++P;
			}
			bool bDot = false;
			while (FChar::IsDigit(*P) || (*P == TEXT('.') && !bDot))
			{
				bDot |= *P == TEXT('.');
				++P;
			}
			if (P == Begin)
			{
				++P;
				return 0.0f;
			}
			return FCString::Atof(*FString::ConstructFromPtrSize(Begin, UE_PTRDIFF_TO_INT32(P - Begin)));
		};
		const auto Point = [&Number]()
		{
			const float X = Number();
			const float Y = Number();
			return FVector2f(X, Y);
		};

		while (true)
		{
			SkipSeparators();
			if (*P == 0)
			{
				break;
			}
			if (FChar::IsAlpha(*P))
			{
				Command = *P++;
			}
			else if (Command == TEXT('M'))
			{
				Command = TEXT('L');
			}
			if (Out.Num() == 0 && Command != TEXT('M'))
			{
				Out.AddDefaulted_GetRef().Add(Current);
			}
			const bool bCurve = Command == TEXT('C') || Command == TEXT('S');
			switch (Command)
			{
			case TEXT('M'):
				Current = Start = Point();
				Out.AddDefaulted_GetRef().Add(Current);
				break;
			case TEXT('L'):
				Current = Point();
				Out.Last().Add(Current);
				break;
			case TEXT('H'):
				Current.X = Number();
				Out.Last().Add(Current);
				break;
			case TEXT('V'):
				Current.Y = Number();
				Out.Last().Add(Current);
				break;
			case TEXT('C'):
			{
				const FVector2f C1 = Point();
				const FVector2f C2 = Point();
				const FVector2f End = Point();
				SampleCubic(Out.Last(), Current, C1, C2, End);
				LastControl = C2;
				Current = End;
				break;
			}
			case TEXT('S'):
			{
				const FVector2f C1 = bHasControl ? Current * 2.0f - LastControl : Current;
				const FVector2f C2 = Point();
				const FVector2f End = Point();
				SampleCubic(Out.Last(), Current, C1, C2, End);
				LastControl = C2;
				Current = End;
				break;
			}
			case TEXT('A'):
			{
				const float Rx = Number();
				const float Ry = Number();
				Number(); // rotation; the 样张 arcs are all unrotated
				const bool bLarge = Number() != 0.0f;
				const bool bSweep = Number() != 0.0f;
				const FVector2f End = Point();
				SampleArc(Out.Last(), Current, Rx, Ry, bLarge, bSweep, End);
				Current = End;
				break;
			}
			case TEXT('Z'):
				Out.Last().Add(Start);
				Current = Start;
				break;
			default:
				return;
			}
			bHasControl = bCurve;
		}
	}

	const TArray<TArray<FVector2f>>& GetLines(EEchoGlyph Glyph)
	{
		static TMap<EEchoGlyph, TArray<TArray<FVector2f>>> Cache;
		if (const TArray<TArray<FVector2f>>* Found = Cache.Find(Glyph))
		{
			return *Found;
		}
		TArray<TArray<FVector2f>>& Lines = Cache.Add(Glyph);
		if (const FGlyphSpec* Spec = FindSpec(Glyph))
		{
			for (const TCHAR* Path : Spec->Paths)
			{
				ParsePath(Path, Lines);
			}
		}
		return Lines;
	}

	TArray<FVector2f> CirclePoints(const FVector2f& Center, float Radius)
	{
		TArray<FVector2f> Points;
		const int32 Steps = 48;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Angle = 2.0f * PI * Step / Steps;
			Points.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
		return Points;
	}
}

class SEchoGlyph : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEchoGlyph) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs) {}

	EEchoGlyph Glyph = EEchoGlyph::None;
	FLinearColor Color = FLinearColor::White;
	FLinearColor Fill = FLinearColor::Transparent;
	float Stroke = 1.6f;
	float Size = 38.0f;

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(Size, Size);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		static const FSlateRoundedBoxBrush DiscBrush(FLinearColor::White, FLinearColor::Transparent, 0.0f);
		const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
		const FVector2f Box = Geometry.GetLocalSize();
		const float Extent = FMath::Min(Box.X, Box.Y);
		const FVector2f Offset = (Box - FVector2f(Extent)) * 0.5f;

		const auto Disc = [&](const FVector2f& Center, float Radius, const FLinearColor& DiscColor)
		{
			if (DiscColor.A <= 0.0f)
			{
				return;
			}
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, Geometry.ToPaintGeometry(FVector2f(Radius * 2.0f), FSlateLayoutTransform(Center - FVector2f(Radius))), &DiscBrush, ESlateDrawEffect::None, DiscColor * Tint);
		};
		const auto Lines = [&](TArray<FVector2f> Points, float Thickness, const FLinearColor& LineColor)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, LineColor * Tint, true, Thickness);
		};

		const FVector2f Middle = Offset + FVector2f(Extent * 0.5f);
		switch (Glyph)
		{
		case EEchoGlyph::None:
			break;
		case EEchoGlyph::Ring:
			Disc(Middle, Extent * 0.5f, Fill);
			Lines(CirclePoints(Middle, Extent * 0.5f - Stroke * 0.5f), Stroke, Color);
			break;
		case EEchoGlyph::FocusRing:
			// 样张: the filled dot plus a 7 px ring of the same colour at a quarter strength.
			Disc(Middle, Extent * 0.5f + 7.0f, Color.CopyWithNewOpacity(Color.A * 0.25f));
			Disc(Middle, Extent * 0.5f, Color);
			break;
		case EEchoGlyph::PadBottom:
		case EEchoGlyph::PadRight:
		case EEchoGlyph::PadLeft:
		case EEchoGlyph::PadTop:
		{
			const float Unit = Extent / 48.0f;
			const FVector2f Dots[] = {FVector2f(24.0f, 37.0f), FVector2f(37.0f, 24.0f), FVector2f(11.0f, 24.0f), FVector2f(24.0f, 11.0f)};
			const int32 Lit = static_cast<int32>(Glyph) - static_cast<int32>(EEchoGlyph::PadBottom);
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const FVector2f Center = Offset + Dots[Index] * Unit;
				if (Index == Lit)
				{
					Disc(Center, 6.0f * Unit, Color);
				}
				else
				{
					Lines(CirclePoints(Center, 5.0f * Unit), FMath::Max(1.0f, 1.6f * Unit), Color.CopyWithNewOpacity(Color.A * 0.7f));
				}
			}
			break;
		}
		default:
		{
			const float Unit = Extent / 48.0f;
			const float Thickness = FMath::Max(1.0f, Stroke * Unit);
			for (const TArray<FVector2f>& Line : GetLines(Glyph))
			{
				TArray<FVector2f> Points;
				for (const FVector2f& Point : Line)
				{
					Points.Add(Offset + Point * Unit);
				}
				Lines(MoveTemp(Points), Thickness, Color);
			}
			if (const FGlyphSpec* Spec = FindSpec(Glyph))
			{
				for (const FGlyphCircle& Circle : Spec->Circles)
				{
					const FVector2f Center = Offset + FVector2f(Circle.X, Circle.Y) * Unit;
					if (Circle.bFill)
					{
						Disc(Center, Circle.R * Unit, Color);
					}
					else
					{
						Lines(CirclePoints(Center, Circle.R * Unit), Thickness, Color);
					}
				}
			}
			break;
		}
		}
		return LayerId + 1;
	}
};

TSharedRef<SWidget> UEchoGlyph::RebuildWidget()
{
	Slate = SNew(SEchoGlyph);
	SynchronizeProperties();
	return Slate.ToSharedRef();
}

void UEchoGlyph::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

void UEchoGlyph::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (Slate)
	{
		Slate->Glyph = Glyph;
		Slate->Color = Color;
		Slate->Fill = Fill;
		Slate->Stroke = Stroke;
		Slate->Size = Size;
		Slate->Invalidate(EInvalidateWidgetReason::LayoutAndVolatility);
	}
}

void UEchoGlyph::SetGlyph(EEchoGlyph InGlyph)
{
	Glyph = InGlyph;
	SynchronizeProperties();
}

void UEchoGlyph::SetColor(const FLinearColor& InColor)
{
	Color = InColor;
	SynchronizeProperties();
}

void UEchoGlyph::SetFill(const FLinearColor& InFill)
{
	Fill = InFill;
	SynchronizeProperties();
}

void UEchoGlyph::SetStroke(float InStroke)
{
	Stroke = InStroke;
	SynchronizeProperties();
}

void UEchoGlyph::SetSize(float InSize)
{
	Size = InSize;
	SynchronizeProperties();
}

// ---------------------------------------------------------------- Tools

UObject* UEchoUITools::CreateFontFaceFromFile(const FString& FontFile, const FString& PackagePath)
{
#if WITH_EDITORONLY_DATA
	TArray<uint8> Data;
	if (!FFileHelper::LoadFileToArray(Data, *FontFile))
	{
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackagePath);
	const FString Name = FPackageName::GetLongPackageAssetName(PackagePath);
	UFontFace* Face = FindObject<UFontFace>(Package, *Name);
	if (!Face)
	{
		Face = NewObject<UFontFace>(Package, *Name, RF_Public | RF_Standalone);
	}
	// Only the file name is kept: the source sits in a temporary folder, and OFL.txt beside the asset names it.
	Face->InitializeFromBulkData(FPaths::GetCleanFilename(FontFile), EFontHinting::Default, Data.GetData(), Data.Num());
	Face->LoadingPolicy = EFontLoadingPolicy::Inline;
	Face->CacheSubFaces();
	Face->MarkPackageDirty();
	return Face;
#else
	return nullptr;
#endif
}

// ---------------------------------------------------------------- Style

namespace EchoUI
{
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float Alpha)
	{
		FLinearColor Color = FLinearColor::FromSRGBColor(FColor(R, G, B));
		Color.A = Alpha;
		return Color;
	}

	const FLinearColor& Teal()
	{
		static const FLinearColor Color = Srgb(159, 240, 226);
		return Color;
	}

	const FLinearColor& Ink()
	{
		static const FLinearColor Color = Srgb(12, 16, 32);
		return Color;
	}

	const FLinearColor& Navy()
	{
		static const FLinearColor Color = Srgb(24, 34, 68);
		return Color;
	}

	const FLinearColor& Warm()
	{
		static const FLinearColor Color = Srgb(255, 233, 212);
		return Color;
	}

	const FLinearColor& KeyDark()
	{
		static const FLinearColor Color = Srgb(29, 39, 68);
		return Color;
	}

	bool IsEnglish()
	{
		static IConsoleVariable* Language = IConsoleManager::Get().FindConsoleVariable(TEXT("Echo.Language"));
		return Language && Language->GetString() == TEXT("en");
	}

	float WashDepth()
	{
		return FMath::Clamp(CVarEchoUIWashDepth.GetValueOnGameThread(), 0.0f, 1.0f);
	}

	FSlateFontInfo Font(float Pixels, int32 LetterSpacing)
	{
		static TSharedPtr<FStandaloneCompositeFont> Composite;
		static bool bTried = false;
		if (!bTried)
		{
			bTried = true;
			if (const UFontFace* Face = LoadObject<UFontFace>(nullptr, EchoAssets::UIFontFace, nullptr, LOAD_NoWarn))
			{
				Composite = MakeShared<FStandaloneCompositeFont>();
				FTypefaceEntry& Entry = Composite->DefaultTypeface.Fonts.Emplace_GetRef(TEXT("Light"));
				Entry.Font = FFontData(Face);
				// The font keeps its face alive through the GC; drop it before the object system goes away.
				FCoreDelegates::OnEnginePreExit.AddLambda([]() { Composite.Reset(); });
			}
		}
		// Slate font sizes are points at 96 DPI, so one design pixel is 0.75 of a point.
		const float Size = Pixels * 0.75f;
		FSlateFontInfo Info = Composite ? FSlateFontInfo(Composite, Size, TEXT("Light")) : FCoreStyle::GetDefaultFontStyle(TEXT("Light"), FMath::RoundToInt(Size));
		Info.LetterSpacing = LetterSpacing;
		return Info;
	}

	void ApplyShadow(UTextBlock* Text)
	{
		Text->SetShadowOffset(FVector2D(1.0f, 1.0f));
		Text->SetShadowColorAndOpacity(Ink().CopyWithNewOpacity(0.55f));
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Text, float Pixels, const FLinearColor& Color, int32 LetterSpacing)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>();
		Block->SetFont(Font(Pixels, LetterSpacing));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetText(Text);
		ApplyShadow(Block);
		return Block;
	}

	UImage* MakeSoftImage(UWidgetTree* Tree, const TCHAR* TexturePath, const FLinearColor& Tint)
	{
		UImage* Image = Tree->ConstructWidget<UImage>();
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TexturePath, nullptr, LOAD_NoWarn))
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(Texture);
			Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
			Brush.TintColor = FSlateColor(Tint);
			Image->SetBrush(Brush);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Image->SetVisibility(ESlateVisibility::Collapsed);
		}
		return Image;
	}

	UWidget* MakeWashed(UWidgetTree* Tree, UWidget* Content, float LineHeight, UImage** WashOut)
	{
		UOverlay* Box = Tree->ConstructWidget<UOverlay>();
		Box->SetVisibility(ESlateVisibility::HitTestInvisible);

		// The wash shape is the box minus the inset; the texture holds a 128 px shape with 64 px of soft spill
		// around it, so the brush is scaled by the shape height and the spill reaches past the box.
		static const FMargin Padding(48.0f, 12.0f);
		static const FVector2D Inset(14.0f, 4.0f);
		const float ShapeHeight = LineHeight + Padding.Top * 2.0f - Inset.Y * 2.0f;
		const float Spill = ShapeHeight * 0.5f;

		UImage* Wash = Tree->ConstructWidget<UImage>();
		Wash->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, EchoAssets::UIInkWash, nullptr, LOAD_NoWarn))
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(Texture);
			Brush.DrawAs = ESlateBrushDrawType::Box;
			Brush.Margin = FMargin(0.25f);
			Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY()) * (ShapeHeight / 128.0f);
			Brush.TintColor = FSlateColor(Ink().CopyWithNewOpacity(WashDepth()));
			Wash->SetBrush(Brush);
		}
		else
		{
			Wash->SetVisibility(ESlateVisibility::Collapsed);
		}
		// A 1 px size box keeps the wash out of the layout: the words alone decide the size, the wash fills it.
		USizeBox* WashHolder = Tree->ConstructWidget<USizeBox>();
		WashHolder->SetWidthOverride(1.0f);
		WashHolder->SetHeightOverride(1.0f);
		WashHolder->SetContent(Wash);
		UOverlaySlot* WashSlot = Box->AddChildToOverlay(WashHolder);
		WashSlot->SetHorizontalAlignment(HAlign_Fill);
		WashSlot->SetVerticalAlignment(VAlign_Fill);
		WashSlot->SetPadding(FMargin(-(Spill - Inset.X), -(Spill - Inset.Y)));

		UOverlaySlot* ContentSlot = Box->AddChildToOverlay(Content);
		ContentSlot->SetHorizontalAlignment(HAlign_Center);
		ContentSlot->SetVerticalAlignment(VAlign_Center);
		ContentSlot->SetPadding(Padding);

		if (WashOut)
		{
			*WashOut = Wash;
		}
		return Box;
	}

	void SetWashDepth(UImage* Wash, float Depth)
	{
		if (Wash)
		{
			FSlateBrush Brush = Wash->GetBrush();
			Brush.TintColor = FSlateColor(Ink().CopyWithNewOpacity(Depth));
			Wash->SetBrush(Brush);
		}
	}

	FText KeyLabel(const FKey& Key, const UObject* Context)
	{
		const UEchoGardenSubsystem* Garden = UEchoGardenSubsystem::Get(Context);
		const auto Table = [Garden](const TCHAR* TextKey) { return Garden ? Garden->GetText(TextKey) : FText::FromString(TextKey); };
		if (Key == EKeys::SpaceBar)
		{
			return Table(TEXT("UI_KEY_SPACE"));
		}
		if (Key == EKeys::Mouse2D || Key == EKeys::MouseX || Key == EKeys::MouseY)
		{
			return Table(TEXT("UI_KEY_MOUSE"));
		}
		if (Key == EKeys::Gamepad_Left2D || Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY)
		{
			return Table(TEXT("UI_KEY_LSTICK"));
		}
		if (Key == EKeys::Gamepad_Right2D || Key == EKeys::Gamepad_RightX || Key == EKeys::Gamepad_RightY)
		{
			return Table(TEXT("UI_KEY_RSTICK"));
		}
		if (Key == EKeys::Gamepad_Special_Right)
		{
			return Table(TEXT("UI_KEY_START"));
		}
		if (Key == EKeys::Escape)
		{
			return FText::FromString(TEXT("Esc"));
		}
		return Key.GetDisplayName(false);
	}

	EEchoGlyph PadGlyph(const FKey& Key)
	{
		if (Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			return EEchoGlyph::PadBottom;
		}
		if (Key == EKeys::Gamepad_FaceButton_Right)
		{
			return EEchoGlyph::PadRight;
		}
		if (Key == EKeys::Gamepad_FaceButton_Left)
		{
			return EEchoGlyph::PadLeft;
		}
		if (Key == EKeys::Gamepad_FaceButton_Top)
		{
			return EEchoGlyph::PadTop;
		}
		return EEchoGlyph::None;
	}

	UWidget* MakeKeyCaps(UWidgetTree* Tree, const TArray<FKey>& Keys, const UObject* Context, bool bPressed)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Row->SetVisibility(ESlateVisibility::HitTestInvisible);

		const auto AddCap = [Tree, Row, bPressed](UWidget* Inner)
		{
			// 样张 定稿 key: a 52 px round cap, 2 px white edge, a faint dark fill; pressed turns white with dark text.
			UBorder* Cap = Tree->ConstructWidget<UBorder>();
			Cap->SetBrush(FSlateRoundedBoxBrush(bPressed ? FLinearColor::White : Ink().CopyWithNewOpacity(0.28f), FLinearColor::White, 2.0f));
			Cap->SetPadding(FMargin(12.0f, 0.0f));
			Cap->SetHorizontalAlignment(HAlign_Center);
			Cap->SetVerticalAlignment(VAlign_Center);
			Cap->SetContent(Inner);
			USizeBox* Size = Tree->ConstructWidget<USizeBox>();
			Size->SetMinDesiredWidth(52.0f);
			Size->SetHeightOverride(52.0f);
			Size->SetContent(Cap);
			if (bPressed)
			{
				Size->SetRenderScale(FVector2D(0.92f, 0.92f));
			}
			UHorizontalBoxSlot* CapSlot = Row->AddChildToHorizontalBox(Size);
			CapSlot->SetVerticalAlignment(VAlign_Center);
			CapSlot->SetPadding(FMargin(Row->GetChildrenCount() > 1 ? 8.0f : 0.0f, 0.0f, 0.0f, 0.0f));
		};
		const FLinearColor TextColor = bPressed ? KeyDark() : FLinearColor::White;

		FString Letters;
		TSet<FString> Seen;
		TArray<FKey> Others;
		for (const FKey& Key : Keys)
		{
			const FString Label = KeyLabel(Key, Context).ToString();
			if (Seen.Contains(Label))
			{
				continue;
			}
			Seen.Add(Label);
			if (!Key.IsGamepadKey() && !Key.IsMouseButton() && Label.Len() == 1 && FChar::IsAlpha(Label[0]))
			{
				Letters += Label;
			}
			else
			{
				Others.Add(Key);
			}
		}
		if (!Letters.IsEmpty())
		{
			UTextBlock* Text = MakeText(Tree, FText::FromString(Letters), 26.0f, TextColor, Letters.Len() > 1 ? 120 : 0);
			Text->SetShadowColorAndOpacity(FLinearColor::Transparent);
			AddCap(Text);
		}
		for (const FKey& Key : Others)
		{
			const EEchoGlyph Pad = PadGlyph(Key);
			if (Pad != EEchoGlyph::None)
			{
				UEchoGlyph* Glyph = Tree->ConstructWidget<UEchoGlyph>();
				Glyph->SetGlyph(Pad);
				Glyph->SetSize(34.0f);
				Glyph->SetColor(TextColor);
				AddCap(Glyph);
			}
			else
			{
				UTextBlock* Text = MakeText(Tree, KeyLabel(Key, Context), 24.0f, TextColor);
				Text->SetShadowColorAndOpacity(FLinearColor::Transparent);
				AddCap(Text);
			}
		}
		return Row;
	}

	EEchoGlyph PromptGlyph(FName PromptKey)
	{
		static const TMap<FName, EEchoGlyph> Glyphs = {
			{TEXT("UI_HINT_LISTEN"), EEchoGlyph::Listen},
			{TEXT("UI_HINT_USE"), EEchoGlyph::Turn},
			{TEXT("UI_HINT_COLLECT"), EEchoGlyph::Take},
			{TEXT("UI_HINT_DEPOSIT"), EEchoGlyph::Give},
		};
		const EEchoGlyph* Found = Glyphs.Find(PromptKey);
		return Found ? *Found : EEchoGlyph::None;
	}

	EEchoGlyph RegionGlyph(FName RegionId)
	{
		if (RegionId == TEXT("Wind"))
		{
			return EEchoGlyph::Wind;
		}
		if (RegionId == TEXT("Wood"))
		{
			return EEchoGlyph::Wood;
		}
		if (RegionId == TEXT("Water"))
		{
			return EEchoGlyph::Water;
		}
		return EEchoGlyph::None;
	}
}
