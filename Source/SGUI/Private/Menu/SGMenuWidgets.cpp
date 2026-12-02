#include "SGMenuWidgets.h"

#include "Rendering/DrawElements.h"
#include "SGMenuStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SGMenu"

namespace
{
	constexpr float ThumbWidth = 8.f;
	constexpr float ThumbHeight = 20.f;
	constexpr float TrackHeight = 3.f;
	constexpr float RowHeight = 44.f;
	constexpr float ControlWidth = 340.f;
	constexpr float ValueWidth = 76.f;
}

// --- SSGSlider ---------------------------------------------------------------------------------

void SSGSlider::Construct(const FArguments& InArgs)
{
	Value = InArgs._Value;
	KeyStep = InArgs._KeyStep;
	OnValueChanged = InArgs._OnValueChanged;
	OnCommitted = InArgs._OnCommitted;
}

FVector2D SSGSlider::ComputeDesiredSize(float) const
{
	return FVector2D(200.f, ThumbHeight + 4.f);
}

int32 SSGSlider::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const float T = FMath::Clamp(Value.Get(), 0.f, 1.f);
	const float Travel = FMath::Max(0.f, Size.X - ThumbWidth);
	const float ThumbX = Travel * T;
	const float MidY = Size.Y * 0.5f;
	const bool bActive = IsHovered() || HasMouseCapture() || HasKeyboardFocus();
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();

	auto Box = [&](int32 Layer, const FVector2f& Position, const FVector2f& BoxSize, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Position)),
			&Style.White, ESlateDrawEffect::None, Color * Tint);
	};
	Box(LayerId, FVector2f(0.f, MidY - TrackHeight * 0.5f), FVector2f(Size.X, TrackHeight), Style.Line);
	Box(LayerId + 1, FVector2f(0.f, MidY - TrackHeight * 0.5f), FVector2f(ThumbX + ThumbWidth * 0.5f, TrackHeight), Style.Accent);
	Box(LayerId + 2, FVector2f(ThumbX, MidY - ThumbHeight * 0.5f), FVector2f(ThumbWidth, ThumbHeight), bActive ? FLinearColor::White : Style.Text);
	return LayerId + 2;
}

void SSGSlider::SetFromPointer(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const FVector2f Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const float Travel = FMath::Max(1.f, MyGeometry.GetLocalSize().X - ThumbWidth);
	OnValueChanged.ExecuteIfBound(FMath::Clamp((Local.X - ThumbWidth * 0.5f) / Travel, 0.f, 1.f));
}

FReply SSGSlider::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	SetFromPointer(MyGeometry, MouseEvent);
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SSGSlider::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	SetFromPointer(MyGeometry, MouseEvent);
	return FReply::Handled();
}

FReply SSGSlider::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	OnCommitted.ExecuteIfBound();
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SSGSlider::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	const FKey Pressed = KeyEvent.GetKey();
	const float Direction = (Pressed == EKeys::Right || Pressed == EKeys::Gamepad_DPad_Right) ? 1.f
		: (Pressed == EKeys::Left || Pressed == EKeys::Gamepad_DPad_Left) ? -1.f : 0.f;
	if (Direction == 0.f)
	{
		return FReply::Unhandled();
	}
	OnValueChanged.ExecuteIfBound(FMath::Clamp(Value.Get() + Direction * KeyStep, 0.f, 1.f));
	OnCommitted.ExecuteIfBound();
	return FReply::Handled();
}

// --- SSGKeyButton ------------------------------------------------------------------------------

void SSGKeyButton::Construct(const FArguments& InArgs)
{
	Key = InArgs._Key;
	CanChooseKey = InArgs._CanChooseKey;
	OnKeyChosen = InArgs._OnKeyChosen;
	const FSGMenuStyle& Style = FSGMenuStyle::Get();

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage_Lambda([this, &Style]() -> const FSlateBrush* { return (bListening || IsHovered()) ? &Style.FieldHoverBrush : &Style.FieldBrush; })
		.Padding(FMargin(14.f, 7.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Font(Style.ValueFont)
			.TransformPolicy(ETextTransformPolicy::ToUpper)
			.ColorAndOpacity_Lambda([this, &Style]() { return FSlateColor(bListening ? Style.Accent : Style.Text); })
			.Text_Lambda([this]() { return bListening ? LOCTEXT("PressAKey", "Press a key") : Key.Get().GetDisplayName(false); })
		]
	];
}

FReply SSGKeyButton::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bListening)
	{
		// A left click anywhere else is a change of mind, not a wish to bind the left button.
		const bool bOnButton = MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition());
		return (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && !bOnButton) ? StopListening() : Choose(MouseEvent.GetEffectingButton());
	}
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	bListening = true;
	// Capture, so the next click binds that mouse button wherever the pointer is.
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SSGKeyButton::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	if (!bListening)
	{
		return FReply::Unhandled();
	}
	return KeyEvent.GetKey() == EKeys::Escape ? StopListening() : Choose(KeyEvent.GetKey());
}

void SSGKeyButton::OnFocusLost(const FFocusEvent& FocusEvent)
{
	bListening = false;
}

void SSGKeyButton::OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	bListening = false;
}

FReply SSGKeyButton::Choose(const FKey& NewKey)
{
	// A key that cannot be bound is ignored and the button keeps listening.
	if (CanChooseKey.IsBound() && !CanChooseKey.Execute(NewKey))
	{
		return FReply::Handled();
	}
	OnKeyChosen.ExecuteIfBound(NewKey);
	return StopListening();
}

FReply SSGKeyButton::StopListening()
{
	bListening = false;
	return FReply::Handled().ReleaseMouseCapture();
}

// --- SSGStepper --------------------------------------------------------------------------------

void SSGStepper::Construct(const FArguments& InArgs)
{
	OnStep = InArgs._OnStep;
	const FSGMenuStyle& Style = FSGMenuStyle::Get();

	auto MakeArrow = [this, &Style](const FText& Glyph, int32 Direction)
	{
		TSharedRef<SButton> Button = SNew(SButton)
			.ButtonStyle(&Style.BareButton)
			.ContentPadding(FMargin(12.f, 6.f))
			.IsFocusable(false)
			.OnClicked_Lambda([this, Direction]() { OnStep.ExecuteIfBound(Direction); return FReply::Handled(); });
		TWeakPtr<SButton> Weak = Button;
		Button->SetContent(
			SNew(STextBlock)
			.Font(Style.ValueFont)
			.Text(Glyph)
			.ColorAndOpacity_Lambda([Weak, &Style]() { return FSlateColor(Weak.IsValid() && Weak.Pin()->IsHovered() ? Style.Accent : Style.TextDim); }));
		return Button;
	};

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage_Lambda([this, &Style]() -> const FSlateBrush* { return IsHovered() ? &Style.FieldHoverBrush : &Style.FieldBrush; })
		.Padding(0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				MakeArrow(INVTEXT("<"), -1)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Fill)
			[
				SNew(SButton)
				.ButtonStyle(&Style.BareButton)
				.IsFocusable(false)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnClicked_Lambda([this]() { OnStep.ExecuteIfBound(1); return FReply::Handled(); })
				[
					SNew(STextBlock)
					.Font(Style.ValueFont)
					.TransformPolicy(ETextTransformPolicy::ToUpper)
					.ColorAndOpacity(Style.Text)
					.Text(InArgs._Text)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				MakeArrow(INVTEXT(">"), 1)
			]
		]
	];
}

// --- Builders ----------------------------------------------------------------------------------

TSharedRef<SWidget> SGMenuWidgets::MakeListButton(const FText& Label, FSimpleDelegate OnClicked)
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&Style.BareButton)
		.OnClicked_Lambda([OnClicked]() { OnClicked.ExecuteIfBound(); return FReply::Handled(); });
	TWeakPtr<SButton> Weak = Button;
	auto IsLit = [Weak]() { return Weak.IsValid() && (Weak.Pin()->IsHovered() || Weak.Pin()->HasKeyboardFocus()); };
	Button->SetContent(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill).Padding(0.f, 6.f, 14.f, 6.f)
		[
			SNew(SBox).WidthOverride(3.f)
			[
				SNew(SImage)
				.Image(&Style.White)
				.ColorAndOpacity_Lambda([IsLit, &Style]() { return FSlateColor(IsLit() ? Style.Accent : FLinearColor::Transparent); })
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 9.f)
		[
			SNew(STextBlock)
			.Font(Style.ButtonFont)
			.TransformPolicy(ETextTransformPolicy::ToUpper)
			.Text(Label)
			.ColorAndOpacity_Lambda([IsLit, &Style]() { return FSlateColor(IsLit() ? FLinearColor::White : Style.Text); })
		]);
	return Button;
}

TSharedRef<SButton> SGMenuWidgets::MakeBoxButton(const TAttribute<FText>& Label, FSimpleDelegate OnClicked)
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	return SNew(SButton)
		.ButtonStyle(&Style.BoxButton)
		.ContentPadding(FMargin(8.f, 4.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnClicked_Lambda([OnClicked]() { OnClicked.ExecuteIfBound(); return FReply::Handled(); })
		[
			SNew(STextBlock)
			.Font(Style.ValueFont)
			.TransformPolicy(ETextTransformPolicy::ToUpper)
			.ColorAndOpacity(Style.Text)
			.Text(Label)
		];
}

TSharedRef<SWidget> SGMenuWidgets::MakeLine()
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	return SNew(SBox).HeightOverride(1.f)
		[
			SNew(SImage).Image(&Style.White).ColorAndOpacity(Style.Line)
		];
}

TSharedRef<SWidget> SGMenuWidgets::MakeHeading(const FText& Label)
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 8.f)
		[
			SNew(STextBlock)
			.Font(Style.HeadingFont)
			.TransformPolicy(ETextTransformPolicy::ToUpper)
			.ColorAndOpacity(Style.Accent)
			.Text(Label)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeLine()
		];
}

TSharedRef<SWidget> SGMenuWidgets::MakeRow(const FText& Label, const TSharedRef<SWidget>& Control, const TAttribute<FText>& ValueText)
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(RowHeight)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Style.LabelFont).ColorAndOpacity(Style.Text).Text(Label)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(ControlWidth)
					[
						Control
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(ValueWidth).HAlign(HAlign_Right)
					[
						SNew(STextBlock).Font(Style.ValueFont).ColorAndOpacity(Style.TextDim).Text(ValueText)
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeLine()
		];
}

#undef LOCTEXT_NAMESPACE
