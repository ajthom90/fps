#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateTypes.h"

/**
 * The look of the menus, in one place: near-black panels, off-white text, hairlines and one
 * amber accent (the same amber as the HUD's Shift warning). Built in code; there are no UI assets yet.
 */
struct FSGMenuStyle
{
	static const FSGMenuStyle& Get();

	FLinearColor Backdrop;      // opaque, behind the main menu
	FLinearColor Scrim;         // over the blurred game, behind the pause menu
	FLinearColor Panel;
	FLinearColor Line;
	FLinearColor Text;
	FLinearColor TextDim;
	FLinearColor Accent;
	FLinearColor Warning;

	FSlateFontInfo TitleFont;
	FSlateFontInfo HeadingFont;
	FSlateFontInfo ButtonFont;
	FSlateFontInfo LabelFont;
	FSlateFontInfo ValueFont;
	FSlateFontInfo SmallFont;

	/** Plain white, tinted where it is drawn. */
	FSlateColorBrush White;
	FSlateColorBrush FieldBrush;
	FSlateColorBrush FieldHoverBrush;

	/** No chrome at all: the content draws its own hover state. */
	FButtonStyle BareButton;
	/** A filled box with an outline, for controls that sit in a row. */
	FButtonStyle BoxButton;
	FEditableTextBoxStyle TextBox;

private:
	FSGMenuStyle();
};
