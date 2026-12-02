#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SGHUD.generated.h"

class SSGMenu;
class SWidget;
enum class ESGMenuScreen : uint8;

/**
 * Graybox HUD drawn on the canvas (crosshair, hit marker, health, ammo, latency warning and net
 * stats), and the owner of the menu: the main menu on the front end, the pause and settings menu
 * in a game (Escape, or Start on a gamepad). See docs/MENUS.md.
 */
UCLASS()
class SGUI_API ASGHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	bool IsMenuOpen() const { return Menu.IsValid(); }
	void OpenMenu(ESGMenuScreen Screen);
	void CloseMenu();
	void ToggleMenu();

	/** Test only (sg.UI.Tour): shows each menu screen in turn and saves a screenshot of each to Saved/Demo. */
	void StartTour(bool bQuitWhenDone);

private:
	bool IsFrontEnd() const { return bFrontEnd; }
	void TourStep();

	TSharedPtr<SSGMenu> Menu;
	FDelegateHandle MenuRequestedHandle;
	FTimerHandle TourTimer;
	int32 TourIndex = 0;
	bool bTourQuits = false;
	/** Decided once in BeginPlay: while a join is pending the world already reports itself as a client. */
	bool bFrontEnd = false;
};
