#include "SSGSettingsPanel.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SGKeyBindings.h"
#include "SGMenuStyle.h"
#include "SGMenuWidgets.h"
#include "SGUserSettings.h"
#include "SGVideoDefaults.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SGMenu"

namespace
{
	UGameUserSettings* Video()
	{
		return GEngine ? GEngine->GetGameUserSettings() : nullptr;
	}

	/** Applies and saves everything except the window mode and resolution. */
	void ApplyVideo()
	{
		if (UGameUserSettings* Settings = Video())
		{
			Settings->ApplyNonResolutionSettings();
			Settings->SaveSettings();
		}
	}

	float ToSlider(ESGSetting Setting)
	{
		const SGUserSettings::FRange Range = SGUserSettings::GetRange(Setting);
		return (SGUserSettings::Get(Setting) - Range.Min) / (Range.Max - Range.Min);
	}

	float FromSlider(ESGSetting Setting, float T)
	{
		const SGUserSettings::FRange Range = SGUserSettings::GetRange(Setting);
		return FMath::Lerp(Range.Min, Range.Max, T);
	}

	/** A slider over a setting's whole range, saved when the drag ends. Step rounds the value (0 = no rounding). */
	TSharedRef<SWidget> MakeSettingSlider(ESGSetting Setting, float Step)
	{
		return SNew(SSGSlider)
			.Value_Lambda([Setting]() { return ToSlider(Setting); })
			.KeyStep(Step > 0.f ? Step / (SGUserSettings::GetRange(Setting).Max - SGUserSettings::GetRange(Setting).Min) : 0.05f)
			.OnValueChanged_Lambda([Setting, Step](float T)
			{
				const float Value = FromSlider(Setting, T);
				SGUserSettings::Set(Setting, Step > 0.f ? FMath::RoundToFloat(Value / Step) * Step : Value, /*bFlush*/ false);
			})
			.OnCommitted_Lambda([]() { SGUserSettings::Flush(); });
	}

	TSharedRef<SWidget> MakeToggle(ESGSetting Setting)
	{
		return SNew(SSGStepper)
			.Text_Lambda([Setting]() { return SGUserSettings::IsOn(Setting) ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); })
			.OnStep_Lambda([Setting](int32) { SGUserSettings::Set(Setting, SGUserSettings::IsOn(Setting) ? 0.f : 1.f); });
	}

	TSharedRef<SWidget> MakeVolumeRow(const FText& Label, ESGSetting Setting)
	{
		return SGMenuWidgets::MakeRow(Label, MakeSettingSlider(Setting, 0.01f),
			TAttribute<FText>::CreateLambda([Setting]() { return FText::AsNumber(FMath::RoundToInt(SGUserSettings::Get(Setting) * 100.f)); }));
	}

	// Mouse sensitivity is felt in ratios, so its slider is logarithmic: each step along it multiplies the speed.
	float SensitivityToSlider()
	{
		const SGUserSettings::FRange Range = SGUserSettings::GetRange(ESGSetting::MouseSensitivity);
		return FMath::Loge(SGUserSettings::Get(ESGSetting::MouseSensitivity) / Range.Min) / FMath::Loge(Range.Max / Range.Min);
	}

	float SensitivityFromSlider(float T)
	{
		const SGUserSettings::FRange Range = SGUserSettings::GetRange(ESGSetting::MouseSensitivity);
		const float Value = Range.Min * FMath::Pow(Range.Max / Range.Min, T);
		return FMath::RoundToFloat(Value * 100.f) / 100.f;
	}

	const int32 FrameLimits[] = { 30, 60, 90, 120, 144, 165, 240, 0 };

	FText WindowModeText(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen: return LOCTEXT("Fullscreen", "Fullscreen");
		case EWindowMode::WindowedFullscreen: return LOCTEXT("Borderless", "Borderless window");
		default: return LOCTEXT("Windowed", "Windowed");
		}
	}

	// The engine's own answer (GetOverallScalabilityLevel) is "custom" unless the render scale is exactly
	// the preset's, and a fresh install has it at 0 (the project default). The render scale has its own
	// row here, so the preset is whatever level every other group agrees on.
	int32 OverallQuality(const UGameUserSettings* Settings)
	{
		if (!Settings)
		{
			return -1;
		}
		const int32 Level = Settings->GetViewDistanceQuality();
		const bool bSame = Level == Settings->GetAntiAliasingQuality() && Level == Settings->GetShadowQuality()
			&& Level == Settings->GetGlobalIlluminationQuality() && Level == Settings->GetReflectionQuality()
			&& Level == Settings->GetPostProcessingQuality() && Level == Settings->GetTextureQuality()
			&& Level == Settings->GetVisualEffectQuality() && Level == Settings->GetFoliageQuality()
			&& Level == Settings->GetShadingQuality() && Level == Settings->GetLandscapeQuality();
		return bSame ? Level : -1;
	}

	FText QualityText(int32 Level)
	{
		switch (Level)
		{
		case 0: return LOCTEXT("QualityLow", "Low");
		case 1: return LOCTEXT("QualityMedium", "Medium");
		case 2: return LOCTEXT("QualityHigh", "High");
		case 3: return LOCTEXT("QualityEpic", "Epic");
		case 4: return LOCTEXT("QualityCinematic", "Cinematic");
		default: return LOCTEXT("QualityCustom", "Custom");
		}
	}
}

void SSGSettingsPanel::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	SGUserSettings::Load();
	ReadDisplayState();
	const FSGMenuStyle& Style = FSGMenuStyle::Get();

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Font(Style.TitleFont)
			.ColorAndOpacity(Style.Text)
			.Text(LOCTEXT("Settings", "SETTINGS"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ MakeTabButton(LOCTEXT("TabControls", "Controls"), 0) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeTabButton(LOCTEXT("TabVideo", "Video"), 1) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeTabButton(LOCTEXT("TabAudio", "Audio"), 2) ]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SGMenuWidgets::MakeLine()
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SAssignNew(Tabs, SWidgetSwitcher)
			+ SWidgetSwitcher::Slot()[ MakeControlsTab() ]
			+ SWidgetSwitcher::Slot()[ MakeVideoTab() ]
			+ SWidgetSwitcher::Slot()[ MakeAudioTab() ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).MinDesiredWidth(150.f)
				[
					SGMenuWidgets::MakeBoxButton(LOCTEXT("Back", "Back"), FSimpleDelegate::CreateLambda([this]() { OnBack.ExecuteIfBound(); }))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).MinDesiredWidth(220.f)
				[
					SGMenuWidgets::MakeBoxButton(LOCTEXT("ResetTab", "Reset this tab"), FSimpleDelegate::CreateSP(this, &SSGSettingsPanel::ResetCurrentTab))
				]
			]
		]
	];
}

void SSGSettingsPanel::ShowTab(int32 Index)
{
	CurrentTab = FMath::Clamp(Index, 0, 2);
	Tabs->SetActiveWidgetIndex(CurrentTab);
	if (CurrentTab == 1)
	{
		// Leaving and coming back drops an unapplied window mode or resolution.
		ReadDisplayState();
	}
}

TSharedRef<SWidget> SSGSettingsPanel::MakeTabButton(const FText& Label, int32 Index)
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&Style.BareButton)
		.ContentPadding(FMargin(0.f, 0.f, 34.f, 0.f))
		.OnClicked_Lambda([this, Index]() { ShowTab(Index); return FReply::Handled(); });
	TWeakPtr<SButton> Weak = Button;
	Button->SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
		[
			SNew(STextBlock)
			.Font(Style.ButtonFont)
			.TransformPolicy(ETextTransformPolicy::ToUpper)
			.Text(Label)
			.ColorAndOpacity_Lambda([this, Index, Weak, &Style]()
			{
				const bool bHovered = Weak.IsValid() && Weak.Pin()->IsHovered();
				return FSlateColor(CurrentTab == Index ? Style.Accent : bHovered ? FLinearColor::White : Style.TextDim);
			})
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(2.f)
			[
				SNew(SImage)
				.Image(&Style.White)
				.ColorAndOpacity_Lambda([this, Index, &Style]() { return FSlateColor(CurrentTab == Index ? Style.Accent : FLinearColor::Transparent); })
			]
		]);
	return Button;
}

TSharedRef<SWidget> SSGSettingsPanel::MakeControlsTab()
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeHeading(LOCTEXT("HeadingLook", "Look")) ];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("MouseSensitivity", "Mouse sensitivity"),
			SNew(SSGSlider)
			.Value_Lambda([]() { return SensitivityToSlider(); })
			.KeyStep(0.02f)
			.OnValueChanged_Lambda([](float T)
			{
				// Near the bottom one key step is less than the 0.01 the value rounds to: move at least that much.
				const float Current = SGUserSettings::Get(ESGSetting::MouseSensitivity);
				const float Before = SensitivityToSlider();
				float Value = SensitivityFromSlider(T);
				if (Value == Current && !FMath::IsNearlyEqual(T, Before, 1.e-4f))
				{
					Value = Current + (T > Before ? 0.01f : -0.01f);
				}
				SGUserSettings::Set(ESGSetting::MouseSensitivity, Value, /*bFlush*/ false);
			})
			.OnCommitted_Lambda([]() { SGUserSettings::Flush(); }),
			TAttribute<FText>::CreateLambda([]() { return FText::FromString(FString::Printf(TEXT("%.2f"), SGUserSettings::Get(ESGSetting::MouseSensitivity))); }))
	];
	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeRow(LOCTEXT("InvertY", "Invert vertical look"), MakeToggle(ESGSetting::InvertY)) ];

	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeHeading(LOCTEXT("HeadingKeys", "Keyboard and mouse")) ];
	for (int32 Index = 0; Index < static_cast<int32>(ESGBindableAction::Count); ++Index)
	{
		const ESGBindableAction Action = static_cast<ESGBindableAction>(Index);
		Rows->AddSlot().AutoHeight()
		[
			SGMenuWidgets::MakeRow(SGKeyBindings::GetLabel(Action),
				SNew(SSGKeyButton)
				.Key_Lambda([Action]() { return SGKeyBindings::GetKey(Action); })
				.CanChooseKey_Lambda([](const FKey& Key) { return SGKeyBindings::IsBindable(Key); })
				.OnKeyChosen_Lambda([Action](FKey Key) { SGKeyBindings::SetKey(Action, Key); }))
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
	[
		SNew(STextBlock)
		.Font(FSGMenuStyle::Get().SmallFont)
		.ColorAndOpacity(FSGMenuStyle::Get().TextDim)
		.AutoWrapText(true)
		.Text(LOCTEXT("KeysHint", "Click a key, then press the key or mouse button to use instead. Escape or a click elsewhere cancels. A key already in use swaps with the one it replaces. Gamepad buttons are fixed for now."))
	];
	return SNew(SScrollBox) + SScrollBox::Slot()[ Rows ];
}

void SSGSettingsPanel::ReadDisplayState()
{
	Resolutions.Reset();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	const UGameUserSettings* Settings = Video();
	const FIntPoint Current = Settings ? Settings->GetScreenResolution() : FIntPoint(1920, 1080);
	const FIntPoint Desktop = Settings ? Settings->GetDesktopResolution() : Current;
	if (Resolutions.IsEmpty())
	{
		// Some platforms report no list: offer the common sizes that fit the desktop.
		for (const FIntPoint& Common : { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160) })
		{
			if (Common.X <= Desktop.X && Common.Y <= Desktop.Y)
			{
				Resolutions.Add(Common);
			}
		}
		Resolutions.AddUnique(Desktop);
	}
	Resolutions.AddUnique(Current);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	PendingResolution = FMath::Max(0, Resolutions.IndexOfByKey(Current));
	PendingWindowMode = Settings ? Settings->GetFullscreenMode() : EWindowMode::WindowedFullscreen;
}

bool SSGSettingsPanel::HasPendingDisplayChange() const
{
	const UGameUserSettings* Settings = Video();
	return Settings && Resolutions.IsValidIndex(PendingResolution)
		&& (Settings->GetFullscreenMode() != PendingWindowMode || Settings->GetScreenResolution() != Resolutions[PendingResolution]);
}

void SSGSettingsPanel::ApplyDisplay()
{
	UGameUserSettings* Settings = Video();
	if (!Settings || !Resolutions.IsValidIndex(PendingResolution))
	{
		return;
	}
	Settings->SetFullscreenMode(PendingWindowMode);
	Settings->SetScreenResolution(Resolutions[PendingResolution]);
	// After the new size is set: a trial preset that is dropped takes the render scale for that size.
	SGVideoDefaults::NotePlayerChange(SGVideoDefaults::EPlayerChange::Display);
	Settings->ApplyResolutionSettings(false);
	Settings->ConfirmVideoMode();
	Settings->SaveSettings();
}

TSharedRef<SWidget> SSGSettingsPanel::MakeVideoTab()
{
	const FSGMenuStyle& Style = FSGMenuStyle::Get();
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);

	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeHeading(LOCTEXT("HeadingView", "View")) ];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("Fov", "Field of view"), MakeSettingSlider(ESGSetting::FieldOfView, 1.f),
			TAttribute<FText>::CreateLambda([]() { return FText::AsNumber(FMath::RoundToInt(SGUserSettings::Get(ESGSetting::FieldOfView))); }))
	];

	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeHeading(LOCTEXT("HeadingDisplay", "Display")) ];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("WindowMode", "Window mode"),
			SNew(SSGStepper)
			.Text_Lambda([this]() { return WindowModeText(PendingWindowMode); })
			.OnStep_Lambda([this](int32 Direction)
			{
				// Fullscreen, borderless, windowed: the first three window modes, in order.
				PendingWindowMode = EWindowMode::ConvertIntToWindowMode((static_cast<int32>(PendingWindowMode) + Direction + 3) % 3);
			}))
	];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("Resolution", "Resolution"),
			SNew(SSGStepper)
			.Text_Lambda([this]()
			{
				return Resolutions.IsValidIndex(PendingResolution)
					? FText::FromString(FString::Printf(TEXT("%d x %d"), Resolutions[PendingResolution].X, Resolutions[PendingResolution].Y)) : FText::GetEmpty();
			})
			.OnStep_Lambda([this](int32 Direction)
			{
				if (Resolutions.Num() > 0)
				{
					PendingResolution = (PendingResolution + Direction + Resolutions.Num()) % Resolutions.Num();
				}
			}))
	];
	{
		TSharedRef<SButton> Apply = SGMenuWidgets::MakeBoxButton(LOCTEXT("ApplyDisplay", "Apply display"), FSimpleDelegate::CreateSP(this, &SSGSettingsPanel::ApplyDisplay));
		Apply->SetEnabled(TAttribute<bool>::CreateSP(this, &SSGSettingsPanel::HasPendingDisplayChange));
		Rows->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Font(Style.SmallFont)
				.ColorAndOpacity(Style.TextDim)
				.Text_Lambda([this]()
				{
					return PendingWindowMode == EWindowMode::WindowedFullscreen ? LOCTEXT("DisplayBorderless", "A borderless window always uses the desktop resolution.")
						: HasPendingDisplayChange() ? LOCTEXT("DisplayPending", "Window mode and resolution change when you press Apply.") : FText::GetEmpty();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).MinDesiredWidth(200.f)[ Apply ]
			]
		];
	}

	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeHeading(LOCTEXT("HeadingQuality", "Quality")) ];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("QualityPreset", "Graphics quality"),
			SNew(SSGStepper)
			.Text_Lambda([]() { return QualityText(OverallQuality(Video())); })
			.OnStep_Lambda([](int32 Direction)
			{
				if (UGameUserSettings* Settings = Video())
				{
					// From a custom mix, step to the nearest end of the list.
					const int32 Current = OverallQuality(Settings);
					// The preset brings its render scale with it: the one that keeps this resolution inside the preset's pixel budget.
					SGVideoDefaults::NotePlayerChange(SGVideoDefaults::EPlayerChange::Preset);
					SGVideoDefaults::SetPreset(*Settings, Current < 0 ? (Direction > 0 ? 3 : 0) : FMath::Clamp(Current + Direction, 0, 3));
					ApplyVideo();
				}
			}))
	];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("ResolutionScale", "Render scale"),
			SNew(SSGSlider)
			.KeyStep(0.1f)
			.Value_Lambda([]()
			{
				float Normalized = 1.f, Value = 100.f, Min = 0.f, Max = 100.f;
				if (const UGameUserSettings* Settings = Video())
				{
					Settings->GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
				}
				// 0 is the engine's "project default", which is full resolution here.
				return Value <= 0.f ? 1.f : FMath::Clamp((Value - 40.f) / 60.f, 0.f, 1.f);
			})
			.OnValueChanged_Lambda([](float T)
			{
				if (UGameUserSettings* Settings = Video())
				{
					Settings->SetResolutionScaleValueEx(FMath::RoundToFloat(FMath::Lerp(40.f, 100.f, T)));
					// Already while dragging: a calibration step must not replace the value under the pointer.
					SGVideoDefaults::NotePlayerChange(SGVideoDefaults::EPlayerChange::RenderScale);
					Settings->ApplyNonResolutionSettings();
				}
			})
			.OnCommitted_Lambda([]() { SGVideoDefaults::NotePlayerChange(SGVideoDefaults::EPlayerChange::RenderScale); ApplyVideo(); }),
			TAttribute<FText>::CreateLambda([]()
			{
				float Normalized = 1.f, Value = 100.f, Min = 0.f, Max = 100.f;
				if (const UGameUserSettings* Settings = Video())
				{
					Settings->GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
				}
				return FText::FromString(FString::Printf(TEXT("%d%%"), Value <= 0.f ? 100 : FMath::RoundToInt(Value)));
			}))
	];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("VSync", "Vertical sync"),
			SNew(SSGStepper)
			.Text_Lambda([]() { return Video() && Video()->IsVSyncEnabled() ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); })
			.OnStep_Lambda([](int32)
			{
				if (UGameUserSettings* Settings = Video())
				{
					Settings->SetVSyncEnabled(!Settings->IsVSyncEnabled());
					ApplyVideo();
				}
			}))
	];
	Rows->AddSlot().AutoHeight()
	[
		SGMenuWidgets::MakeRow(LOCTEXT("FrameLimit", "Frame rate limit"),
			SNew(SSGStepper)
			.Text_Lambda([]()
			{
				const int32 Limit = Video() ? FMath::RoundToInt(Video()->GetFrameRateLimit()) : 0;
				return Limit > 0 ? FText::Format(LOCTEXT("FrameLimitValue", "{0} fps"), FText::AsNumber(Limit)) : LOCTEXT("Unlimited", "Unlimited");
			})
			.OnStep_Lambda([](int32 Direction)
			{
				if (UGameUserSettings* Settings = Video())
				{
					// The list runs 30 up to 240, then unlimited (0). From a limit that is not listed, go to
					// the next listed one in that direction.
					const int32 Current = FMath::RoundToInt(Settings->GetFrameRateLimit());
					const int32 Count = UE_ARRAY_COUNT(FrameLimits);
					int32 Next = Count - 1;
					if (Current <= 0)
					{
						Next = Direction > 0 ? 0 : Count - 2;
					}
					else if (Direction > 0)
					{
						for (int32 Index = 0; Index < Count - 1; ++Index)
						{
							if (FrameLimits[Index] > Current)
							{
								Next = Index;
								break;
							}
						}
					}
					else
					{
						for (int32 Index = Count - 2; Index >= 0; --Index)
						{
							if (FrameLimits[Index] < Current)
							{
								Next = Index;
								break;
							}
						}
					}
					Settings->SetFrameRateLimit(static_cast<float>(FrameLimits[Next]));
					ApplyVideo();
				}
			}))
	];
	return SNew(SScrollBox) + SScrollBox::Slot()[ Rows ];
}

TSharedRef<SWidget> SSGSettingsPanel::MakeAudioTab()
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight()[ SGMenuWidgets::MakeHeading(LOCTEXT("HeadingVolume", "Volume")) ];
	Rows->AddSlot().AutoHeight()[ MakeVolumeRow(LOCTEXT("MasterVolume", "Master"), ESGSetting::MasterVolume) ];
	Rows->AddSlot().AutoHeight()[ MakeVolumeRow(LOCTEXT("EffectsVolume", "Effects"), ESGSetting::EffectsVolume) ];
	Rows->AddSlot().AutoHeight()[ MakeVolumeRow(LOCTEXT("AmbienceVolume", "Ambience"), ESGSetting::AmbienceVolume) ];
	Rows->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
	[
		SNew(STextBlock)
		.Font(FSGMenuStyle::Get().SmallFont)
		.ColorAndOpacity(FSGMenuStyle::Get().TextDim)
		.AutoWrapText(true)
		.Text(LOCTEXT("AudioHint", "Effects are weapons, footsteps, impacts, the siren and moving doors. Ambience is weather, the sea and background machinery."))
	];
	return SNew(SScrollBox) + SScrollBox::Slot()[ Rows ];
}

void SSGSettingsPanel::ResetCurrentTab()
{
	auto ResetSetting = [](ESGSetting Setting) { SGUserSettings::Set(Setting, SGUserSettings::GetRange(Setting).Default); };
	if (CurrentTab == 0)
	{
		ResetSetting(ESGSetting::MouseSensitivity);
		ResetSetting(ESGSetting::InvertY);
		SGKeyBindings::ResetToDefaults();
	}
	else if (CurrentTab == 1)
	{
		// The window mode and resolution stay as they are: resetting those could leave a window the player cannot see.
		ResetSetting(ESGSetting::FieldOfView);
		if (UGameUserSettings* Settings = Video())
		{
			// The preset and render scale detected for this machine, not the top preset at full resolution.
			SGVideoDefaults::ResetQuality(*Settings);
			Settings->SetVSyncEnabled(false);
			Settings->SetFrameRateLimit(0.f);
			ApplyVideo();
		}
	}
	else
	{
		ResetSetting(ESGSetting::MasterVolume);
		ResetSetting(ESGSetting::EffectsVolume);
		ResetSetting(ESGSetting::AmbienceVolume);
	}
}

#undef LOCTEXT_NAMESPACE
