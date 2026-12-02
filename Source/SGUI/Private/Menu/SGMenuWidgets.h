#pragma once

#include "CoreMinimal.h"
#include "Framework/SlateDelegates.h"
#include "InputCoreTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class SButton;

/** A thin track with a filled part and a block for a thumb. Value runs 0 to 1. */
class SSGSlider : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSGSlider) : _Value(0.f), _KeyStep(0.05f) {}
		SLATE_ATTRIBUTE(float, Value)
		/** How far the arrow keys move it. */
		SLATE_ARGUMENT(float, KeyStep)
		SLATE_EVENT(FOnFloatValueChanged, OnValueChanged)
		/** The drag ended or a key moved it: the moment to save. */
		SLATE_EVENT(FSimpleDelegate, OnCommitted)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;

private:
	void SetFromPointer(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent);

	TAttribute<float> Value;
	float KeyStep = 0.05f;
	FOnFloatValueChanged OnValueChanged;
	FSimpleDelegate OnCommitted;
};

DECLARE_DELEGATE_OneParam(FSGOnKeyChosen, FKey);
DECLARE_DELEGATE_RetVal_OneParam(bool, FSGCanChooseKey, const FKey&);

/** Shows a key. Click it, then press the key or mouse button to use instead. Escape cancels. */
class SSGKeyButton : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSGKeyButton) {}
		SLATE_ATTRIBUTE(FKey, Key)
		SLATE_EVENT(FSGCanChooseKey, CanChooseKey)
		SLATE_EVENT(FSGOnKeyChosen, OnKeyChosen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;
	virtual void OnFocusLost(const FFocusEvent& FocusEvent) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

private:
	FReply Choose(const FKey& NewKey);
	FReply StopListening();

	TAttribute<FKey> Key;
	FSGCanChooseKey CanChooseKey;
	FSGOnKeyChosen OnKeyChosen;
	bool bListening = false;
};

DECLARE_DELEGATE_OneParam(FSGOnStep, int32);

/** One choice from a short list: arrows either side step through it, and clicking the value steps forward. */
class SSGStepper : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSGStepper) {}
		SLATE_ATTRIBUTE(FText, Text)
		/** -1 or +1. */
		SLATE_EVENT(FSGOnStep, OnStep)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FSGOnStep OnStep;
};

namespace SGMenuWidgets
{
	/** A line of the main or pause menu: text only, with an amber bar and brighter text under the pointer. */
	TSharedRef<SWidget> MakeListButton(const FText& Label, FSimpleDelegate OnClicked);

	/** A boxed button for use inside a row or a footer. */
	TSharedRef<SButton> MakeBoxButton(const TAttribute<FText>& Label, FSimpleDelegate OnClicked);

	/** A small all-caps section heading with a hairline under it. */
	TSharedRef<SWidget> MakeHeading(const FText& Label);

	/** A settings row: label on the left, the control, then an optional read-out of the value. */
	TSharedRef<SWidget> MakeRow(const FText& Label, const TSharedRef<SWidget>& Control, const TAttribute<FText>& ValueText = TAttribute<FText>());

	TSharedRef<SWidget> MakeLine();
}
