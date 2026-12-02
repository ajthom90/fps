#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;
class SEditableTextBox;
class SSGSettingsPanel;
class SWidgetSwitcher;

DECLARE_DELEGATE_RetVal(FString, FSGTakeNotice);

enum class ESGMenuScreen : uint8
{
	/** The main menu on the front end, the pause menu in a game. */
	Home,
	SettingsControls,
	SettingsVideo,
	SettingsAudio,
};

/**
 * The whole menu, full screen: the main menu on the front end (join by address, practice maps,
 * settings, quit) or the pause menu over a running game (resume, settings, leave, quit), plus the
 * settings screen both lead to. The game keeps running underneath: this is a multiplayer game.
 */
class SSGMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSGMenu) : _FrontEnd(false) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
		SLATE_ARGUMENT(bool, FrontEnd)
		/** Asked every frame on the main menu: news to show (why the last connection ended), or empty. */
		SLATE_EVENT(FSGTakeNotice, TakeNotice)
		/** Resume was chosen, or Escape pressed on the pause menu. */
		SLATE_EVENT(FSimpleDelegate, OnResume)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void ShowScreen(ESGMenuScreen Screen);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TSharedRef<SWidget> MakeHome();
	void Join();
	void OpenMap(const TCHAR* Map);
	void LeaveGame();
	void Quit();

	TWeakObjectPtr<APlayerController> Player;
	bool bFrontEnd = false;
	FSimpleDelegate OnResume;
	FSGTakeNotice TakeNotice;
	FText Status;
	bool bStatusIsProblem = false;
	bool bShowingSettings = false;
	TSharedPtr<SWidgetSwitcher> Screens;
	TSharedPtr<SSGSettingsPanel> Settings;
	TSharedPtr<SEditableTextBox> AddressBox;
};
