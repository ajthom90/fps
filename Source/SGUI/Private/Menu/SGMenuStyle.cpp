#include "SGMenuStyle.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"

namespace
{
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float Alpha = 1.f)
	{
		FLinearColor Color(FColor(R, G, B));
		Color.A = Alpha;
		return Color;
	}

	FSlateFontInfo Font(const TCHAR* Typeface, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Info.LetterSpacing = LetterSpacing;
		return Info;
	}
}

const FSGMenuStyle& FSGMenuStyle::Get()
{
	static const FSGMenuStyle Style;
	return Style;
}

FSGMenuStyle::FSGMenuStyle()
	: Backdrop(Srgb(9, 12, 15))
	, Scrim(Srgb(6, 9, 12, 0.72f))
	, Panel(Srgb(14, 18, 22, 0.88f))
	, Line(Srgb(255, 255, 255, 0.14f))
	, Text(Srgb(226, 230, 232))
	, TextDim(Srgb(132, 144, 152))
	, Accent(Srgb(255, 170, 60))
	, Warning(Srgb(255, 110, 80))
	, TitleFont(Font(TEXT("Light"), 54.f, 420))
	, HeadingFont(Font(TEXT("Bold"), 11.f, 260))
	, ButtonFont(Font(TEXT("Regular"), 17.f, 160))
	, LabelFont(Font(TEXT("Regular"), 14.f))
	, ValueFont(Font(TEXT("Bold"), 13.f, 60))
	, SmallFont(Font(TEXT("Regular"), 11.f, 40))
	, White(FLinearColor::White)
	, FieldBrush(Srgb(255, 255, 255, 0.06f))
	, FieldHoverBrush(Srgb(255, 255, 255, 0.12f))
{
	const FSlateBrush None = FSlateNoResource();
	BareButton = FButtonStyle()
		.SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None)
		.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));

	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);
	BoxButton = FButtonStyle()
		.SetNormal(FSlateRoundedBoxBrush(Srgb(255, 255, 255, 0.05f), 2.f, Line, 1.f))
		.SetHovered(FSlateRoundedBoxBrush(Srgb(255, 255, 255, 0.12f), 2.f, Accent, 1.f))
		.SetPressed(FSlateRoundedBoxBrush(Srgb(255, 170, 60, 0.30f), 2.f, Accent, 1.f))
		.SetDisabled(FSlateRoundedBoxBrush(Clear, 2.f, Srgb(255, 255, 255, 0.06f), 1.f))
		.SetNormalPadding(FMargin(14.f, 6.f)).SetPressedPadding(FMargin(14.f, 6.f));

	TextBox = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	TextBox.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Srgb(255, 255, 255, 0.05f), 2.f, Line, 1.f));
	TextBox.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Srgb(255, 255, 255, 0.09f), 2.f, Line, 1.f));
	TextBox.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Srgb(255, 255, 255, 0.09f), 2.f, Accent, 1.f));
	TextBox.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(Clear, 2.f, Line, 1.f));
	TextBox.SetForegroundColor(Text);
	TextBox.SetFocusedForegroundColor(Text);
	TextBox.SetBackgroundColor(FLinearColor::White);
	TextBox.SetFont(LabelFont);
	TextBox.SetPadding(FMargin(12.f, 9.f));
}
