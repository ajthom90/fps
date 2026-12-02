#include "SSGMenu.h"

#include "Engine/Console.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SGMenuStyle.h"
#include "SGMenuWidgets.h"
#include "SGUserSettings.h"
#include "SSGSettingsPanel.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SGMenu"

namespace
{
	const TCHAR* LastAddressKey = TEXT("LastServerAddress");
	const TCHAR* TidewallMap = TEXT("/Game/Maps/Tidewall");
	const TCHAR* RangeMap = TEXT("/Engine/Maps/Entry");
}

void SSGMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	bFrontEnd = InArgs._FrontEnd;
	OnResume = InArgs._OnResume;
	TakeNotice = InArgs._TakeNotice;
	const FSGMenuStyle& Style = FSGMenuStyle::Get();

	// Behind everything: a solid backdrop on the front end, the game blurred and dimmed in a match.
	TSharedRef<SWidget> Background = bFrontEnd
		? StaticCastSharedRef<SWidget>(SNew(SImage).Image(&Style.White).ColorAndOpacity(Style.Backdrop))
		: StaticCastSharedRef<SWidget>(
			SNew(SBackgroundBlur)
			.BlurStrength(14.f)
			// The default is 2, which leaves a bright undimmed rim around the screen.
			.Padding(0.f)
			[
				SNew(SImage).Image(&Style.White).ColorAndOpacity(Style.Scrim)
			]);

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			Background
		]
		// A panel down the left for the lists; the settings screen is wider.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
		[
			SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(bShowingSettings ? 980.f : 740.f); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage).Image(&Style.White).ColorAndOpacity(Style.Panel)
				]
				+ SOverlay::Slot().HAlign(HAlign_Right)
				[
					SNew(SBox).WidthOverride(1.f)
					[
						SNew(SImage).Image(&Style.White).ColorAndOpacity(Style.Line)
					]
				]
				+ SOverlay::Slot().Padding(FMargin(96.f, 110.f, 72.f, 64.f))
				[
					SAssignNew(Screens, SWidgetSwitcher)
					+ SWidgetSwitcher::Slot()
					[
						MakeHome()
					]
					+ SWidgetSwitcher::Slot()
					[
						SAssignNew(Settings, SSGSettingsPanel)
						.OnBack(FSimpleDelegate::CreateLambda([this]() { ShowScreen(ESGMenuScreen::Home); }))
					]
				]
			]
		]
	];
}

TSharedRef<SWidget> SSGMenu::MakeHome()
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Font(Style.TitleFont)
		.ColorAndOpacity(Style.Text)
		.Text(bFrontEnd ? LOCTEXT("Title", "STORMGLASS") : LOCTEXT("Paused", "MENU"))
	];
	Box->AddSlot().AutoHeight().Padding(4.f, 10.f, 0.f, 0.f)
	[
		SNew(STextBlock)
		.Font(Style.HeadingFont)
		.TransformPolicy(ETextTransformPolicy::ToUpper)
		.ColorAndOpacity(Style.Accent)
		.Text(bFrontEnd ? LOCTEXT("Subtitle", "Playtest build") : LOCTEXT("PausedSubtitle", "The game carries on while this is open"))
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 56.f, 0.f, 0.f);

	if (bFrontEnd)
	{
		Box->AddSlot().AutoHeight()
		[
			SGMenuWidgets::MakeHeading(LOCTEXT("JoinHeading", "Join a server"))
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SAssignNew(AddressBox, SEditableTextBox)
				.Style(&Style.TextBox)
				.HintText(LOCTEXT("AddressHint", "IP address, e.g. 192.168.0.20:7777"))
				.Text(FText::FromString(SGUserSettings::GetString(LastAddressKey)))
				.ClearKeyboardFocusOnCommit(false)
				.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Type)
				{
					if (Type == ETextCommit::OnEnter)
					{
						Join();
					}
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f).VAlign(VAlign_Fill)
			[
				SNew(SBox).MinDesiredWidth(120.f)
				[
					SGMenuWidgets::MakeBoxButton(LOCTEXT("Connect", "Connect"), FSimpleDelegate::CreateSP(this, &SSGMenu::Join))
				]
			]
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			SNew(SBox).MinDesiredHeight(34.f)
			[
				SNew(STextBlock)
				.Font(Style.SmallFont)
				.AutoWrapText(true)
				.ColorAndOpacity_Lambda([this, &Style]() { return FSlateColor(bStatusIsProblem ? Style.Warning : Style.TextDim); })
				.Text_Lambda([this]() { return Status; })
			]
		];
		Box->AddSlot().AutoHeight()
		[
			SGMenuWidgets::MakeHeading(LOCTEXT("PlayHeading", "Play alone"))
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SGMenuWidgets::MakeListButton(LOCTEXT("PlayTidewall", "Tidewall"), FSimpleDelegate::CreateSP(this, &SSGMenu::OpenMap, TidewallMap))
		];
		Box->AddSlot().AutoHeight()
		[
			SGMenuWidgets::MakeListButton(LOCTEXT("PlayRange", "Firing range"), FSimpleDelegate::CreateSP(this, &SSGMenu::OpenMap, RangeMap))
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 8.f)
		[
			SGMenuWidgets::MakeLine()
		];
	}
	else
	{
		Box->AddSlot().AutoHeight()
		[
			SGMenuWidgets::MakeListButton(LOCTEXT("Resume", "Resume"), FSimpleDelegate::CreateLambda([this]() { OnResume.ExecuteIfBound(); }))
		];
	}

	Box->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeListButton(LOCTEXT("OpenSettings", "Settings"), FSimpleDelegate::CreateSP(this, &SSGMenu::ShowScreen, ESGMenuScreen::SettingsControls))
	];
	if (!bFrontEnd)
	{
		Box->AddSlot().AutoHeight()
		[
			SGMenuWidgets::MakeListButton(LOCTEXT("Leave", "Leave game"), FSimpleDelegate::CreateSP(this, &SSGMenu::LeaveGame))
		];
	}
	Box->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeListButton(bFrontEnd ? LOCTEXT("Quit", "Quit") : LOCTEXT("QuitToDesktop", "Quit to desktop"), FSimpleDelegate::CreateSP(this, &SSGMenu::Quit))
	];

	return Box;
}

void SSGMenu::ShowScreen(ESGMenuScreen Screen)
{
	bShowingSettings = Screen != ESGMenuScreen::Home;
	Screens->SetActiveWidgetIndex(bShowingSettings ? 1 : 0);
	if (bShowingSettings)
	{
		Settings->ShowTab(static_cast<int32>(Screen) - static_cast<int32>(ESGMenuScreen::SettingsControls));
	}
	FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::SetDirectly);
}

FReply SSGMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	// A held key backs out one level only: its repeats are swallowed.
	if (KeyEvent.IsRepeat())
	{
		return FReply::Handled();
	}
	const FKey Pressed = KeyEvent.GetKey();
	if (Pressed == EKeys::Escape || Pressed == EKeys::Gamepad_FaceButton_Right || Pressed == EKeys::Gamepad_Special_Right)
	{
		// Back one level: settings to the list, the pause list to the game. The main menu is the bottom.
		if (bShowingSettings)
		{
			ShowScreen(ESGMenuScreen::Home);
		}
		else if (!bFrontEnd)
		{
			OnResume.ExecuteIfBound();
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SSGMenu::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// A click on empty space keeps the keyboard with the menu, so Escape still works.
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}

void SSGMenu::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (bFrontEnd && TakeNotice.IsBound())
	{
		const FString Notice = TakeNotice.Execute();
		if (!Notice.IsEmpty())
		{
			Status = FText::FromString(Notice);
			bStatusIsProblem = true;
		}
	}
	// Keys must reach the menu or Escape stops working: take the keyboard back when it has drifted to
	// the game viewport or to nothing (a text box giving it up, the console closing).
	const ULocalPlayer* LocalPlayer = Player.IsValid() ? Player->GetLocalPlayer() : nullptr;
	const UConsole* Console = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->ViewportConsole : nullptr;
	const bool bConsoleOpen = Console && Console->ConsoleActive();
	// Only from there: another window or an editor panel that has the keyboard keeps it.
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
	const TSharedPtr<SWidget> GameViewport = GEngine && GEngine->GameViewport ? StaticCastSharedPtr<SWidget>(GEngine->GameViewport->GetGameViewportWidget()) : nullptr;
	if (FSlateApplication::Get().IsActive() && !bConsoleOpen && (!Focused.IsValid() || Focused == GameViewport))
	{
		FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::SetDirectly);
	}
}

void SSGMenu::Join()
{
	FString Address = AddressBox.IsValid() ? AddressBox->GetText().ToString().TrimStartAndEnd() : FString();
	// The engine reads a bare name as a map, so this box takes an IP address or a dotted host name, with an
	// optional port. Anything else (a map path, URL options) is not for this box.
	if (Address.StartsWith(TEXT("localhost"), ESearchCase::IgnoreCase))
	{
		Address = TEXT("127.0.0.1") + Address.RightChop(9);
	}
	const bool bLooksLikeAddress = (Address.Contains(TEXT(".")) || Address.StartsWith(TEXT("[")))
		&& !Address.Contains(TEXT("/")) && !Address.Contains(TEXT("?")) && !Address.Contains(TEXT(" "));
	if (!bLooksLikeAddress || !Player.IsValid())
	{
		Status = LOCTEXT("BadAddress", "Enter the server's IP address, like 192.168.0.20 or 192.168.0.20:7777.");
		bStatusIsProblem = true;
		return;
	}
	SGUserSettings::SetString(LastAddressKey, Address);
	Status = FText::Format(LOCTEXT("Connecting", "Connecting to {0}. If the server does not answer, the game gives up after about 20 seconds."), FText::FromString(Address));
	bStatusIsProblem = false;
	Player->ClientTravel(Address, TRAVEL_Absolute);
}

void SSGMenu::OpenMap(const TCHAR* Map)
{
	if (Player.IsValid())
	{
		UGameplayStatics::OpenLevel(Player.Get(), FName(Map), /*bAbsolute*/ true);
	}
}

void SSGMenu::LeaveGame()
{
	// The engine's own way out: closes the connection and loads the default map, which is the front end.
	if (UGameInstance* GameInstance = Player.IsValid() ? Player->GetGameInstance() : nullptr)
	{
		GameInstance->ReturnToMainMenu();
	}
}

void SSGMenu::Quit()
{
	if (Player.IsValid())
	{
		UKismetSystemLibrary::QuitGame(Player.Get(), Player.Get(), EQuitPreference::Quit, false);
	}
}

#undef LOCTEXT_NAMESPACE
