#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SWidgetSwitcher;

/**
 * The settings screen: Controls, Video and Audio tabs. Everything applies as it changes and is
 * saved per machine, except the window mode and resolution, which wait for Apply.
 */
class SSGSettingsPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSGSettingsPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** 0 Controls, 1 Video, 2 Audio. */
	void ShowTab(int32 Index);

private:
	TSharedRef<SWidget> MakeTabButton(const FText& Label, int32 Index);
	TSharedRef<SWidget> MakeControlsTab();
	TSharedRef<SWidget> MakeVideoTab();
	TSharedRef<SWidget> MakeAudioTab();

	void ResetCurrentTab();
	void ReadDisplayState();
	void ApplyDisplay();
	bool HasPendingDisplayChange() const;

	FSimpleDelegate OnBack;
	TSharedPtr<SWidgetSwitcher> Tabs;
	int32 CurrentTab = 0;

	// Window mode and resolution as chosen in the menu, not yet applied.
	TArray<FIntPoint> Resolutions;
	int32 PendingResolution = 0;
	EWindowMode::Type PendingWindowMode = EWindowMode::WindowedFullscreen;
};
