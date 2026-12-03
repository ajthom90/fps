#include "SGHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Menu/SSGMenu.h"
#include "Misc/Paths.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGCrewStation.h"
#include "SGGameMode.h"
#include "SGHealthComponent.h"
#include "SGHitscanWeaponComponent.h"
#include "SGKeyBindings.h"
#include "SGNetTimeline.h"
#include "SGPlayerController.h"
#include "SGShiftDirector.h"
#include "SGTypes.h"
#include "SGUserSettings.h"
#include "TimerManager.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGMenu, Log, All);

namespace
{
	// Why the last connection ended, kept across the map change back to the front end, where the main menu takes it.
	FString PendingNotice;

	void ListenForConnectionProblems()
	{
		static bool bListening = false;
		if (bListening || !GEngine)
		{
			return;
		}
		bListening = true;
		GEngine->OnNetworkFailure().AddLambda([](UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error)
		{
			// A host hears about every client that drops; only this machine's own connection is news here.
			if (World && World->GetNetMode() != NM_Client && World->GetNetMode() != NM_Standalone)
			{
				return;
			}
			// A join that never got an answer ends as a timeout of the pending connection, not as a pending connection failure.
			const bool bNeverConnected = Driver && Driver->NetDriverName == NAME_PendingNetDriver;
			switch (Type)
			{
			case ENetworkFailure::ConnectionLost:
			case ENetworkFailure::ConnectionTimeout:
				PendingNotice = bNeverConnected ? TEXT("Could not reach a server at that address.") : TEXT("The server stopped answering.");
				break;
			case ENetworkFailure::OutdatedClient:
			case ENetworkFailure::OutdatedServer:
				PendingNotice = TEXT("The server runs a different version of the game.");
				break;
			case ENetworkFailure::PendingConnectionFailure:
				PendingNotice = TEXT("Could not reach a server at that address.");
				break;
			default:
				PendingNotice = TEXT("The connection to the server failed.");
				break;
			}
			UE_LOG(LogSGMenu, Warning, TEXT("Network failure %s: %s"), ENetworkFailure::ToString(Type), *Error);
		});
		GEngine->OnTravelFailure().AddLambda([](UWorld*, ETravelFailure::Type Type, const FString& Error)
		{
			PendingNotice = TEXT("Could not load the game.");
			UE_LOG(LogSGMenu, Warning, TEXT("Travel failure %s: %s"), ETravelFailure::ToString(Type), *Error);
		});
	}

#if !UE_BUILD_SHIPPING
	int32 Tour = 0;
	FAutoConsoleVariableRef CVarTour(TEXT("sg.UI.Tour"), Tour,
		TEXT("Test only, set at launch with -dpcvars: show each menu screen in turn and save a screenshot of each to Saved/Demo (2 = quit afterwards)."));

	FAutoConsoleCommandWithWorldAndArgs CmdMenu(TEXT("sg.UI.Menu"),
		TEXT("Open or close the menu. Arg: home, controls, video, audio or close (default: toggle)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			ASGHUD* Hud = PC ? Cast<ASGHUD>(PC->GetHUD()) : nullptr;
			if (!Hud)
			{
				return;
			}
			const FString Arg = Args.Num() > 0 ? Args[0].ToLower() : FString();
			if (Arg == TEXT("close")) { Hud->CloseMenu(); }
			else if (Arg == TEXT("home")) { Hud->OpenMenu(ESGMenuScreen::Home); }
			else if (Arg == TEXT("controls")) { Hud->OpenMenu(ESGMenuScreen::SettingsControls); }
			else if (Arg == TEXT("video")) { Hud->OpenMenu(ESGMenuScreen::SettingsVideo); }
			else if (Arg == TEXT("audio")) { Hud->OpenMenu(ESGMenuScreen::SettingsAudio); }
			else { Hud->ToggleMenu(); }
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdKey(TEXT("sg.UI.Key"),
		TEXT("Test only, from -ExecCmds or a script: send a key press (1) or release (0) through Slate as the keyboard would, e.g. sg.UI.Key W 1. A press stays held until its release."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FKey Key(Args.Num() > 0 ? *Args[0] : TEXT(""));
			// Only in a running game: in the editor the key would go to whichever panel has the keyboard.
			if (!Key.IsValid() || !FSlateApplication::IsInitialized() || !World || !World->IsGameWorld())
			{
				return;
			}
			const uint32* KeyCode = nullptr;
			const uint32* CharCode = nullptr;
			FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
			const FKeyEvent Event(Key, FModifierKeysState(), 0, false, CharCode ? *CharCode : 0, KeyCode ? *KeyCode : 0);
			if (Args.Num() > 1 && Args[1] == TEXT("0"))
			{
				FSlateApplication::Get().ProcessKeyUpEvent(Event);
			}
			else
			{
				FSlateApplication::Get().ProcessKeyDownEvent(Event);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdState(TEXT("sg.UI.State"),
		TEXT("Test only: log who has the input (menu or game), the cursor and the keyboard focus."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			const ASGHUD* Hud = PC ? Cast<ASGHUD>(PC->GetHUD()) : nullptr;
			const UGameViewportClient* Viewport = GEngine ? GEngine->GameViewport : nullptr;
			const TSharedPtr<SWidget> Focused = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetKeyboardFocusedWidget() : nullptr;
			UE_LOG(LogSGMenu, Log, TEXT("UISTATE map=%s menu=%d cursor=%d viewportIgnoresInput=%d captureMode=%d focus=%s pawn=%s"),
				World ? *World->GetMapName() : TEXT("none"), Hud && Hud->IsMenuOpen() ? 1 : 0, PC && PC->ShouldShowMouseCursor() ? 1 : 0,
				Viewport && const_cast<UGameViewportClient*>(Viewport)->IgnoreInput() ? 1 : 0, Viewport ? static_cast<int32>(Viewport->GetMouseCaptureMode()) : -1,
				Focused.IsValid() ? *Focused->GetTypeAsString() : TEXT("none"), PC ? *GetNameSafe(PC->GetPawn()) : TEXT("none"));
		}));
#endif
}

void ASGHUD::BeginPlay()
{
	Super::BeginPlay();
	// Config/DefaultEngine.ini adds ?frontend to the default map (ASGGameMode::InitGame has the details).
	const UWorld* World = GetWorld();
	bFrontEnd = World && World->GetNetMode() == NM_Standalone && World->URL.HasOption(TEXT("frontend")) && ASGGameMode::IsDefaultMap(World);
	SGUserSettings::Load();
	ListenForConnectionProblems();
	if (ASGPlayerController* PC = Cast<ASGPlayerController>(PlayerOwner))
	{
		MenuRequestedHandle = PC->OnMenuRequested.AddUObject(this, &ASGHUD::ToggleMenu);
	}
	if (IsFrontEnd())
	{
		OpenMenu(ESGMenuScreen::Home);
	}
	else
	{
		// Joined or started a game: an old problem is no longer news.
		PendingNotice.Reset();
		// The input mode lives on the viewport and outlasts the map: a game reached from the main menu
		// would otherwise start with the keyboard and mouse still given to a menu that is gone.
		if (PlayerOwner && PlayerOwner->IsLocalController())
		{
			PlayerOwner->SetInputMode(FInputModeGameOnly());
			PlayerOwner->SetShowMouseCursor(false);
		}
	}
#if !UE_BUILD_SHIPPING
	if (Tour > 0)
	{
		StartTour(Tour >= 2);
	}
#endif
}

void ASGHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ASGPlayerController* PC = Cast<ASGPlayerController>(PlayerOwner))
	{
		PC->OnMenuRequested.Remove(MenuRequestedHandle);
	}
	// The widget lives in the viewport, not the world: without this it would outlast the map.
	if (Menu.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
		}
		// This HUD can go while its player stays (the server sets a new HUD): hand the input back.
		if (PlayerOwner && !PlayerOwner->IsActorBeingDestroyed() && PlayerOwner->IsLocalController())
		{
			PlayerOwner->SetInputMode(FInputModeGameOnly());
			PlayerOwner->SetShowMouseCursor(false);
		}
	}
	Menu.Reset();
	Super::EndPlay(EndPlayReason);
}

void ASGHUD::OpenMenu(ESGMenuScreen Screen)
{
	if (!PlayerOwner || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	if (!Menu.IsValid())
	{
		Menu = SNew(SSGMenu)
			.Player(PlayerOwner)
			.FrontEnd(bFrontEnd)
			.TakeNotice_Lambda([]()
			{
				FString Notice = MoveTemp(PendingNotice);
				PendingNotice.Reset();
				return Notice;
			})
			.OnResume(FSimpleDelegate::CreateUObject(this, &ASGHUD::CloseMenu));
		GEngine->GameViewport->AddViewportWidgetContent(Menu.ToSharedRef(), 100);

		// Input goes to the menu alone, so let go of whatever the player was holding.
		if (ASGPlayerController* PC = Cast<ASGPlayerController>(PlayerOwner))
		{
			PC->ReleaseHeldInput();
		}
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Menu);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerOwner->SetInputMode(Mode);
		PlayerOwner->SetShowMouseCursor(true);
	}
	Menu->ShowScreen(Screen);
	UE_LOG(LogSGMenu, Log, TEXT("Menu open: %s, screen %d"), IsFrontEnd() ? TEXT("main") : TEXT("pause"), static_cast<int32>(Screen));
}

void ASGHUD::CloseMenu()
{
	// The front end has nothing behind the menu to go back to.
	if (!Menu.IsValid() || IsFrontEnd())
	{
		return;
	}
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	}
	Menu.Reset();
	UE_LOG(LogSGMenu, Log, TEXT("Menu closed"));
	SGUserSettings::Flush();
	if (PlayerOwner)
	{
		PlayerOwner->SetInputMode(FInputModeGameOnly());
		PlayerOwner->SetShowMouseCursor(false);
	}
}

void ASGHUD::ToggleMenu()
{
	if (IsMenuOpen())
	{
		CloseMenu();
	}
	else
	{
		OpenMenu(ESGMenuScreen::Home);
	}
}

void ASGHUD::StartTour(bool bQuitWhenDone)
{
	TourIndex = 0;
	bTourQuits = bQuitWhenDone;
	// Long enough for a runtime-built map to appear behind the pause menu.
	GetWorldTimerManager().SetTimer(TourTimer, this, &ASGHUD::TourStep, 1.5f, true, IsFrontEnd() ? 3.f : 8.f);
}

void ASGHUD::TourStep()
{
	static const TCHAR* const Names[] = { TEXT("home"), TEXT("controls"), TEXT("video"), TEXT("audio") };
	static const ESGMenuScreen ScreensToShow[] = { ESGMenuScreen::Home, ESGMenuScreen::SettingsControls, ESGMenuScreen::SettingsVideo, ESGMenuScreen::SettingsAudio };
	// Odd steps photograph what the even step before them put up, once it has had a few frames to draw.
	const int32 Screen = TourIndex / 2;
	if (Screen >= UE_ARRAY_COUNT(Names))
	{
		GetWorldTimerManager().ClearTimer(TourTimer);
		CloseMenu();
		if (bTourQuits)
		{
			UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
		}
		return;
	}
	if (TourIndex % 2 == 0)
	{
		OpenMenu(ScreensToShow[Screen]);
	}
	else
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Demo") / FString::Printf(TEXT("menu_%s_%s.png"), IsFrontEnd() ? TEXT("main") : TEXT("pause"), Names[Screen]);
		FScreenshotRequest::RequestScreenshot(File, /*bShowUI*/ true, /*bAddFilenameSuffix*/ false);
		UE_LOG(LogSGMenu, Log, TEXT("MENUTOUR screenshot %s"), *File);
	}
	++TourIndex;
}

void ASGHUD::DrawHUD()
{
	Super::DrawHUD();

	// The menu covers the screen; the HUD would only show through the blur.
	const ASGCharacter* Character = PlayerOwner ? PlayerOwner->GetPawn<ASGCharacter>() : nullptr;
	if (!Canvas || !Character || IsMenuOpen())
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Scale = H / 1080.f;
	const FVector2D Center(W * 0.5f, H * 0.5f);
	UFont* Font = GEngine->GetMediumFont();

	// Shift warning banner (docs/maps/TIDEWALL.md 6.1), from the replicated Shift clock.
	if (const ASGShiftDirector* Shift = ASGShiftDirector::Find(GetWorld()))
	{
		const TOptional<double> Since = Shift->GetSecondsSinceShift();
		if (Since.IsSet() && Since.GetValue() < 0.0)
		{
			const FString Banner = FString::Printf(TEXT("TURBINE SURGE IN %d"), FMath::CeilToInt(-Since.GetValue()));
			DrawText(Banner, FLinearColor(1.f, 0.65f, 0.15f), Center.X - 170.f * Scale, 120.f * Scale, Font, 1.8f * Scale);
		}
	}

	// Looking through something else (the bot chase camera, sg.Bots.Watch): the player's own health,
	// ammo and crosshair do not belong on that view. The Shift warning above is the map's, and stays.
	if (PlayerOwner->GetViewTarget() != Character)
	{
		return;
	}

	// Crosshair: its gap is the cone the next shot falls in, at the current field of view. It fades
	// out as the sights come up, leaving a dot until the weapon has real sights.
	const USGHitscanWeaponComponent* Weapon = Character->GetWeapon();
	const float Fov = PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetFOVAngle() : 90.f;
	const float PixelsPerTan = (W * 0.5f) / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f));
	const float Gap = FMath::Max(3.f * Scale, FMath::Tan(FMath::DegreesToRadians(Weapon->GetCurrentSpreadDeg())) * PixelsPerTan);
	const float Len = 9.f * Scale;
	const float Aim = Weapon->GetAdsAlpha();
	const FLinearColor Cross(1.f, 1.f, 1.f, 0.9f * (1.f - Aim));
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.9f * Aim), Center.X - 1.f * Scale, Center.Y - 1.f * Scale, 2.f * Scale, 2.f * Scale);
	DrawLine(Center.X - Gap - Len, Center.Y, Center.X - Gap, Center.Y, Cross, 2.f);
	DrawLine(Center.X + Gap, Center.Y, Center.X + Gap + Len, Center.Y, Cross, 2.f);
	DrawLine(Center.X, Center.Y - Gap - Len, Center.X, Center.Y - Gap, Cross, 2.f);
	DrawLine(Center.X, Center.Y + Gap, Center.X, Center.Y + Gap + Len, Cross, 2.f);

	// Hit marker on server confirmation only, so it never lies.
	const FSGWeaponClientStats& Stats = Weapon->GetClientStats();
	const double SinceHit = GetWorld()->GetTimeSeconds() - Stats.LastConfirmedHitTime;
	if (Stats.LastConfirmedHitTime >= 0.0 && SinceHit < 0.25)
	{
		const FLinearColor Marker = Stats.bLastConfirmedHeadshot ? FLinearColor(1.f, 0.25f, 0.1f) : FLinearColor::White;
		const float A = 10.f * Scale, B = 20.f * Scale;
		DrawLine(Center.X - B, Center.Y - B, Center.X - A, Center.Y - A, Marker, 3.f);
		DrawLine(Center.X + A, Center.Y - A, Center.X + B, Center.Y - B, Marker, 3.f);
		DrawLine(Center.X - B, Center.Y + B, Center.X - A, Center.Y + A, Marker, 3.f);
		DrawLine(Center.X + A, Center.Y + A, Center.X + B, Center.Y + B, Marker, 3.f);
	}

	// Health and ammo.
	const USGHealthComponent* Health = Character->GetHealth();
	DrawText(FString::Printf(TEXT("HEALTH  %.0f"), Health->GetHealth()), FLinearColor::White, 40.f * Scale, H - 80.f * Scale, Font, 1.6f * Scale);
	const FString AmmoText = Weapon->IsReloading() ? TEXT("RELOADING") : FString::Printf(TEXT("%d / %d"), Weapon->GetDisplayedAmmo(), Weapon->GetMagazineSize());
	DrawText(AmmoText, FLinearColor::White, W - 260.f * Scale, H - 80.f * Scale, Font, 1.6f * Scale);
	// Crew stations (docs/maps/TIDEWALL.md 11.2). Every station's state is always on screen for both
	// teams, standing in for the map screen until there is one; who worked it is never shown.
	int32 StationRow = 0;
	for (TActorIterator<ASGCrewStation> It(GetWorld()); It; ++It)
	{
		if (!It->IsConfigured())
		{
			continue;
		}
		const bool bShut = It->IsShut();
		const TCHAR* StateText = It->IsMoving() ? (bShut ? TEXT("SHUTTING") : TEXT("OPENING")) : (bShut ? TEXT("SHUT") : TEXT("OPEN"));
		DrawText(FString::Printf(TEXT("%s  %s"), *It->GetConfig().Label.ToUpper(), StateText),
			bShut ? FLinearColor(1.f, 0.45f, 0.3f) : FLinearColor(0.55f, 0.95f, 0.6f), W - 330.f * Scale, (30.f + 26.f * StationRow++) * Scale, Font, 1.2f * Scale);
	}
	if (const ASGCrewStation* Station = Character->IsDead() ? nullptr : ASGCrewStation::FindInReach(Character))
	{
		const FString Label = Station->GetConfig().Label;
		const TCHAR* Verb = Station->IsShut() ? TEXT("open") : TEXT("shut");
		const float PromptY = Center.Y + 110.f * Scale;
		if (Station->GetHolder() == Character)
		{
			// The hold, as the server counts it.
			const float BarW = 260.f * Scale, BarH = 10.f * Scale;
			DrawText(FString::Printf(TEXT("Hauling the chain to %s the %s"), Verb, *Label), FLinearColor::White, Center.X - 170.f * Scale, PromptY, Font, 1.2f * Scale);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), Center.X - BarW * 0.5f, PromptY + 30.f * Scale, BarW, BarH);
			DrawRect(FLinearColor(1.f, 0.75f, 0.2f), Center.X - BarW * 0.5f, PromptY + 30.f * Scale, BarW * Station->GetHoldAlpha(), BarH);
		}
		else if (Character->IsUsingStation() && !Station->GetHolder() && Station->GetBlock() == ESGStationBlock::None)
		{
			// Pressed, rifle already coming down, the server's confirmation still on its way.
			DrawText(FString::Printf(TEXT("Hauling the chain to %s the %s"), Verb, *Label), FLinearColor::White, Center.X - 170.f * Scale, PromptY, Font, 1.2f * Scale);
		}
		else if (Station->GetBlock() == ESGStationBlock::InUse)
		{
			DrawText(FString::Printf(TEXT("%s chain in use"), *Label), FLinearColor(0.8f, 0.8f, 0.8f), Center.X - 110.f * Scale, PromptY, Font, 1.2f * Scale);
		}
		else if (Station->GetBlock() == ESGStationBlock::LockedOut || Station->GetServerTime() < Character->GetStationRetryTime())
		{
			DrawText(FString::Printf(TEXT("%s: wait"), *Label), FLinearColor(0.8f, 0.8f, 0.8f), Center.X - 80.f * Scale, PromptY, Font, 1.2f * Scale);
		}
		else
		{
			DrawText(FString::Printf(TEXT("Hold [%s] to %s the %s"), *SGKeyBindings::GetKey(ESGBindableAction::Interact).GetDisplayName(false).ToString().ToUpper(), Verb, *Label), FLinearColor::White, Center.X - 140.f * Scale, PromptY, Font, 1.2f * Scale);
		}
	}

	if (Character->IsDead())
	{
		DrawText(TEXT("ELIMINATED - respawning"), FLinearColor(1.f, 0.3f, 0.2f), Center.X - 160.f * Scale, Center.Y + 60.f * Scale, Font, 1.6f * Scale);
	}

	// Network panel: what the netcode is doing right now.
	const APlayerState* PS = PlayerOwner->PlayerState;
	const float PingMs = PS ? PS->GetPingInMilliseconds() : 0.f;
	const double InterpMs = USGNetTimeline::GetInterpolationFrames() * 1000.0 / USGNetTimeline::GetTickRate();
	const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>();
	const FString Net = FString::Printf(TEXT("ping %.0f ms  interp %.0f ms  frame %d  corrections %d  hits %d/%d (predicted %d)"),
		PingMs, InterpMs, Timeline ? Timeline->GetLatestReceivedFrame() : -1, Character->GetSGMovement()->GetCorrectionCount(),
		Stats.ConfirmedHits, Stats.ShotsFired, Stats.PredictedHits);
	DrawText(Net, FLinearColor(0.8f, 0.9f, 1.f, 0.85f), 40.f * Scale, 30.f * Scale, Font, 1.0f * Scale);

	// Beyond the rewind cap shooters must lead targets (DESIGN.md 3.3). The client cannot read the
	// server's game mode, so it warns against the casual cap.
	if (PingMs + InterpMs > SGCore::MaxLagCompensationSeconds * 1000.0)
	{
		DrawText(TEXT("HIGH LATENCY - lead your targets"), FLinearColor(1.f, 0.75f, 0.1f), Center.X - 190.f * Scale, 70.f * Scale, Font, 1.3f * Scale);
	}
}
