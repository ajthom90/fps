#include "SGVideoDefaults.h"

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "Misc/CoreDelegates.h"
#include "ShaderPipelineCache.h"
#include "SGUserSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGVideo, Log, All);

namespace SGVideoDefaults
{
	static const TCHAR* ConfigSection = TEXT("Stormglass.VideoDefaults");
	// Saved beside the player's other settings once the detected defaults have been applied. Raise
	// Version in DefaultGame.ini to make every machine detect again (after the presets change a lot).
	static const TCHAR* MarkerKey = TEXT("VideoDefaultsVersion");
	// The preset the frame-time calibration settled on (0 to 3); absent until one has finished.
	static const TCHAR* CalibratedKey = TEXT("VideoCalibratedPreset");
	// "1" while a calibration is owed: after the first start, and after "Reset this tab" on a machine that never had one.
	static const TCHAR* PendingKey = TEXT("VideoCalibrationPending");
	// Whether the engine's video settings were already on disk when the game started. The engine
	// writes them during its own start-up, so this has to be read before that (NoteStartup).
	static bool bHadSavedVideoSettings = false;

	static int32 GAutoDetect = 1;
	static FAutoConsoleVariableRef CVarAutoDetect(TEXT("sg.Video.AutoDetect"), GAutoDetect,
		TEXT("0: never pick or calibrate video settings automatically (benchmarks set it at launch with -dpcvars so the settings under test stay put). 2: as 1, and the calibration also times frames while the game is not the focused application (an unattended benchmark of the first-run defaults)."));

	static int32 GTestPreset = -1;
	static FAutoConsoleVariableRef CVarTestPreset(TEXT("sg.Video.TestDetectedPreset"), GTestPreset,
		TEXT("Development: pretend the hardware benchmark picked this preset (0 to 3). -1: use the benchmark."));

	struct FConfig
	{
		int32 Version = 1;
		// Benchmark index a machine needs for Medium, High and Epic. Below the first it gets Low.
		float GpuIndex[3] = { 40.f, 80.f, 160.f };
		float CpuIndex[3] = { 30.f, 50.f, 70.f };
		// Rendered megapixels each preset is tuned for, Low to Epic.
		float Megapixels[4] = { 1.6f, 1.6f, 1.3f, 2.1f };
		float MinRenderScale = 45.f;
		// Whether a display too big for a preset's pixels may get a lower fullscreen resolution
		// instead of the render scale floor at the desktop's.
		bool bAllowLowerFullscreen = false;
		// A GPU index above this is not a measurement (Metal reports about 350,000 on every Mac).
		float MaxTrustedGpuIndex = 2000.f;
		// The preset to start from where the GPU index cannot be trusted.
		int32 UntrustedPreset = 2;
		// Calibration: the median frame time a preset has to hold with the player standing still,
		// how long to let a new preset settle, and how long to time it.
		float TargetFrameMs = 12.5f;
		float SettleSeconds = 7.f;
		float MeasureSeconds = 3.f;
	};

	static void ReadFloats(const TCHAR* Key, float* Out, int32 Count)
	{
		FString Line;
		TArray<FString> Parts;
		if (GConfig && GConfig->GetString(ConfigSection, Key, Line, GGameIni) && Line.ParseIntoArray(Parts, TEXT(","), true) == Count)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Out[Index] = FCString::Atof(*Parts[Index].TrimStartAndEnd());
			}
		}
	}

	static FConfig ReadConfig()
	{
		FConfig Config;
		if (GConfig)
		{
			GConfig->GetInt(ConfigSection, TEXT("Version"), Config.Version, GGameIni);
			GConfig->GetFloat(ConfigSection, TEXT("MinRenderScale"), Config.MinRenderScale, GGameIni);
			GConfig->GetBool(ConfigSection, TEXT("AllowLowerFullscreen"), Config.bAllowLowerFullscreen, GGameIni);
			GConfig->GetFloat(ConfigSection, TEXT("MaxTrustedGpuIndex"), Config.MaxTrustedGpuIndex, GGameIni);
			GConfig->GetInt(ConfigSection, TEXT("UntrustedPreset"), Config.UntrustedPreset, GGameIni);
			GConfig->GetFloat(ConfigSection, TEXT("TargetFrameMs"), Config.TargetFrameMs, GGameIni);
			GConfig->GetFloat(ConfigSection, TEXT("SettleSeconds"), Config.SettleSeconds, GGameIni);
			GConfig->GetFloat(ConfigSection, TEXT("MeasureSeconds"), Config.MeasureSeconds, GGameIni);
		}
		ReadFloats(TEXT("GpuIndex"), Config.GpuIndex, 3);
		ReadFloats(TEXT("CpuIndex"), Config.CpuIndex, 3);
		ReadFloats(TEXT("RenderMegapixels"), Config.Megapixels, 4);
		Config.MinRenderScale = FMath::Clamp(Config.MinRenderScale, 25.f, 100.f);
		return Config;
	}

	static float ScaleFor(const FConfig& Config, int32 Preset, FIntPoint Output)
	{
		const double Pixels = FMath::Max(1.0, static_cast<double>(Output.X) * Output.Y);
		const double Budget = Config.Megapixels[FMath::Clamp(Preset, 0, 3)] * 1.0e6;
		return static_cast<float>(100.0 * FMath::Sqrt(Budget / Pixels));
	}

	static int32 PresetFor(const FConfig& Config, float Cpu, float Gpu)
	{
		const bool bGpuTrusted = Gpu > 0.f && Gpu <= Config.MaxTrustedGpuIndex;
		int32 Preset = 0;
		for (int32 Level = 0; Level < 3; ++Level)
		{
			if ((!bGpuTrusted || Gpu >= Config.GpuIndex[Level]) && Cpu >= Config.CpuIndex[Level])
			{
				Preset = Level + 1;
			}
		}
		return bGpuTrusted ? Preset : FMath::Min(Preset, FMath::Clamp(Config.UntrustedPreset, 0, 3));
	}

	static int32 SavedCalibratedPreset()
	{
		const FString Saved = SGUserSettings::GetString(CalibratedKey);
		return Saved.IsEmpty() ? -1 : FMath::Clamp(FCString::Atoi(*Saved), 0, 3);
	}

	static FChoice ChoiceForPreset(UGameUserSettings& Settings, const FConfig& Config, int32 Preset);

	// ---- Frame-time calibration ----

	struct FCalibration
	{
		bool bActive = false;
		int32 Preset = 0;
		bool bWentUp = false;
		bool bCameDown = false;
		// Windows thrown away at the current preset because frames were hitching (shaders or pipelines still compiling, assets streaming in).
		int32 Rejected = 0;
		// The highest preset this calibration has timed inside the target; -1 before one has passed.
		int32 LastPassed = -1;
		// Why the timing is on hold (0 not, 1 no focus, 2 pipelines compiling), so the log says so once.
		int32 Waiting = 0;
		double StepStart = 0.0;
		// The level the timing belongs to. Frames of any other world (the menu map, a loading screen) say nothing about it.
		TWeakObjectPtr<UWorld> World;
		// Per frame: what it cost (GPU or game thread, whichever is longer), and the time since the frame before.
		TArray<float> CostMs;
		TArray<float> WallMs;
		int32 FramesWithoutGpuTime = 0;
		FTSTicker::FDelegateHandle Ticker;
	};
	static FCalibration Calibration;

	static void RestartWindow()
	{
		Calibration.StepStart = FPlatformTime::Seconds();
		Calibration.CostMs.Reset();
		Calibration.WallMs.Reset();
		Calibration.FramesWithoutGpuTime = 0;
	}

	/** Stops timing. The calibration stays owed (the pending mark is kept), so the next level starts it again. */
	static void StopCalibration(const TCHAR* Why)
	{
		if (Calibration.bActive)
		{
			Calibration.bActive = false;
			UE_LOG(LogSGVideo, Log, TEXT("Video calibration stopped at preset %d: %s. It starts again in the next level."), Calibration.Preset, Why);
		}
	}

	/** First start only: the preset, render scale, window mode and resolution, before any menu is on screen. */
	static void ApplyFirstChoice(UGameUserSettings& Settings, const FChoice& Choice)
	{
		Settings.SetOverallScalabilityLevel(Choice.Preset);
		Settings.SetResolutionScaleValueEx(Choice.RenderScale);
		Settings.SetFullscreenMode(Choice.WindowMode);
		Settings.SetScreenResolution(Choice.Resolution);
		// A window size or mode forced on the command line (-ResX, -windowed) still wins for this run.
		Settings.ApplySettings(/*bCheckForCommandLineOverrides*/ true);
		Settings.ConfirmVideoMode();
		Settings.SaveSettings();
	}

	/** A calibration step: the preset and the render scale that goes with it at the resolution in use. Never the window mode or resolution: those are the player's once the game is up. */
	static void ApplyPreset(UGameUserSettings& Settings, int32 Preset)
	{
		SetPreset(Settings, Preset);
		Settings.ApplyNonResolutionSettings();
		Settings.SaveSettings();
	}

	static float CurrentRenderScale(const UGameUserSettings& Settings)
	{
		float Normalized = 1.f, Scale = 100.f, Min = 0.f, Max = 100.f;
		Settings.GetResolutionScaleInformationEx(Normalized, Scale, Min, Max);
		return Scale;
	}

	static void FinishCalibration(UGameUserSettings& Settings, const FConfig& Config, int32 Preset, float MedianMs, const TCHAR* Why)
	{
		Calibration.bActive = false;
		SGUserSettings::SetString(CalibratedKey, FString::FromInt(Preset));
		SGUserSettings::RemoveString(PendingKey);
		ApplyPreset(Settings, Preset);
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration finished: preset %d (0 Low to 3 Epic), render scale %.0f%%. Last median frame cost %.1f ms against a target of %.1f ms (%s)"),
			Preset, CurrentRenderScale(Settings), MedianMs, Config.TargetFrameMs, Why);
	}

	static void StartStep(UGameUserSettings& Settings, int32 Preset)
	{
		Calibration.Preset = Preset;
		Calibration.Rejected = 0;
		RestartWindow();
		ApplyPreset(Settings, Preset);
	}

	/** The timing cannot run for now. Logged once per reason, so a calibration that never ran can be told from one that did. */
	static void Wait(int32 Reason)
	{
		if (Calibration.Waiting != Reason)
		{
			Calibration.Waiting = Reason;
			UE_LOG(LogSGVideo, Log, TEXT("Video calibration waiting at preset %d: %s. Its settle and timing window starts over when it can."), Calibration.Preset,
				Reason == 1 ? TEXT("the game is not the focused application") : TEXT("the pipeline cache is still compiling"));
		}
		RestartWindow();
	}

	/** A preset on trial that never passed must not be what stays: back to the last one that did. */
	static void DropUnprovenStep(UGameUserSettings& Settings, bool bKeepRenderScale)
	{
		if (!Calibration.bActive || !Calibration.bWentUp || Calibration.LastPassed < 0 || Calibration.LastPassed >= Calibration.Preset)
		{
			return;
		}
		const float PlayerScale = CurrentRenderScale(Settings);
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration: preset %d was on trial and never timed; back to preset %d, which held."), Calibration.Preset, Calibration.LastPassed);
		Calibration.Preset = Calibration.LastPassed;
		SetPreset(Settings, Calibration.Preset);
		if (bKeepRenderScale)
		{
			Settings.SetResolutionScaleValueEx(PlayerScale);
		}
		Settings.ApplyNonResolutionSettings();
		Settings.SaveSettings();
	}

	static bool TickCalibration(float DeltaSeconds)
	{
		if (!Calibration.bActive)
		{
			return true;
		}
		UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		if (!Settings)
		{
			return true;
		}
		const UWorld* World = Calibration.World.Get();
		if (!World || World->bIsTearingDown)
		{
			// A step up that was still on trial is not kept into the menu or the next level.
			DropUnprovenStep(*Settings, /*bKeepRenderScale*/ false);
			StopCalibration(TEXT("the level it was timing is gone"));
			return true;
		}
		// A game in the background is throttled by the system and may not be drawn at all.
		if (GAutoDetect != 2 && !FApp::HasFocus())
		{
			Wait(1);
			return true;
		}
		// Pipelines still being compiled from the bundled cache: frames now are slower than they will be.
		if (FShaderPipelineCache::NumPrecompilesRemaining() > 0)
		{
			Wait(2);
			return true;
		}
		if (Calibration.Waiting != 0)
		{
			Calibration.Waiting = 0;
			UE_LOG(LogSGVideo, Log, TEXT("Video calibration resumed at preset %d"), Calibration.Preset);
		}
		const FConfig Config = ReadConfig();
		const double Elapsed = FPlatformTime::Seconds() - Calibration.StepStart;
		if (Elapsed < Config.SettleSeconds)
		{
			return true;
		}
		// What the frame costs, not how often one is shown: the GPU's own time for the frame or the
		// game thread's, whichever is longer. A frame-rate limit, vertical sync or a window the
		// system is throttling stretch the time between frames without the machine being any slower.
		const uint32 GpuCycles = RHIGetGPUFrameCycles();
		if (GpuCycles == 0)
		{
			++Calibration.FramesWithoutGpuTime;
		}
		else
		{
			Calibration.CostMs.Add(FMath::Max(FPlatformTime::ToMilliseconds(GpuCycles), FPlatformTime::ToMilliseconds(GGameThreadTime)));
		}
		Calibration.WallMs.Add(DeltaSeconds * 1000.f);
		if (Elapsed < Config.SettleSeconds + Config.MeasureSeconds || Calibration.WallMs.Num() < 30)
		{
			return true;
		}
		const int32 Preset = Calibration.Preset;
		if (Calibration.CostMs.Num() < Calibration.WallMs.Num() / 2)
		{
			// No GPU timing on this driver. The time between frames cannot stand in for it (with vertical
			// sync at 60 Hz every machine would look too slow for every preset), so the first guess stands.
			Calibration.bActive = false;
			SGUserSettings::SetString(CalibratedKey, FString::FromInt(Preset));
			SGUserSettings::RemoveString(PendingKey);
			UE_LOG(LogSGVideo, Log, TEXT("Video calibration skipped: this driver reports no GPU frame time (%d of %d frames). Preset %d from the first guess is kept."),
				Calibration.FramesWithoutGpuTime, Calibration.WallMs.Num(), Preset);
			return true;
		}
		// Frames that hitch (shaders or pipelines compiling on a first launch, assets streaming in) make
		// the window useless either way: a slow preset can hide behind them and a fast one look slow.
		TArray<float> Wall = Calibration.WallMs;
		Wall.Sort();
		const float WallMedian = Wall[Wall.Num() / 2];
		int32 Hitches = 0;
		for (const float Ms : Calibration.WallMs)
		{
			Hitches += (Ms > 25.f && Ms > 2.5f * WallMedian) ? 1 : 0;
		}
		if (Hitches * 50 > Calibration.WallMs.Num())
		{
			++Calibration.Rejected;
			UE_LOG(LogSGVideo, Log, TEXT("Video calibration: preset %d window thrown away, %d of %d frames hitched (median %.1f ms between frames). Try %d of 6."),
				Preset, Hitches, Calibration.WallMs.Num(), WallMedian, Calibration.Rejected);
			if (Calibration.Rejected >= 6)
			{
				DropUnprovenStep(*Settings, /*bKeepRenderScale*/ false);
				StopCalibration(TEXT("frames kept hitching"));
				return true;
			}
			RestartWindow();
			return true;
		}
		// The median, so a slow frame or two inside the window does not count.
		Calibration.CostMs.Sort();
		const float MedianMs = Calibration.CostMs[Calibration.CostMs.Num() / 2];
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration: preset %d at render scale %.0f%% costs a median %.1f ms a frame over %d frames (target %.1f ms)"),
			Preset, CurrentRenderScale(*Settings), MedianMs, Calibration.CostMs.Num(), Config.TargetFrameMs);
		if (MedianMs <= Config.TargetFrameMs)
		{
			Calibration.LastPassed = Preset;
			if (Preset < 3 && !Calibration.bCameDown)
			{
				Calibration.bWentUp = true;
				StartStep(*Settings, Preset + 1);
			}
			else
			{
				FinishCalibration(*Settings, Config, Preset, MedianMs, TEXT("inside the target"));
			}
		}
		else if (Preset > 0)
		{
			if (Calibration.bWentUp)
			{
				// The preset below was timed a moment ago and held.
				FinishCalibration(*Settings, Config, Preset - 1, MedianMs, TEXT("the preset above was too slow"));
			}
			else
			{
				Calibration.bCameDown = true;
				StartStep(*Settings, Preset - 1);
			}
		}
		else
		{
			FinishCalibration(*Settings, Config, 0, MedianMs, TEXT("the lowest preset; still over the target"));
		}
		return true;
	}
}

float SGVideoDefaults::RenderScaleFor(int32 Preset, FIntPoint Output)
{
	const FConfig Config = ReadConfig();
	return FMath::Clamp(FMath::RoundToFloat(ScaleFor(Config, Preset, Output)), Config.MinRenderScale, 100.f);
}

SGVideoDefaults::FChoice SGVideoDefaults::ChoiceForPreset(UGameUserSettings& Settings, const FConfig& Config, int32 Preset)
{
	FChoice Choice;
	Choice.Preset = FMath::Clamp(Preset, 0, 3);
	Choice.CpuIndex = Settings.GetLastCPUBenchmarkResult();
	Choice.GpuIndex = Settings.GetLastGPUBenchmarkResult();
	// Resolution. A borderless window at the desktop size is the default, with the render scale no
	// lower than the floor. With AllowLowerFullscreen, a display too big for the preset's pixels at
	// that floor (a 5K panel on a small GPU) gets the largest fullscreen resolution of the same
	// shape that fits them instead.
	const FIntPoint Desktop = Settings.GetDesktopResolution();
	Choice.Resolution = Desktop;
	Choice.WindowMode = EWindowMode::WindowedFullscreen;
	if (Config.bAllowLowerFullscreen && ScaleFor(Config, Choice.Preset, Desktop) < Config.MinRenderScale && Desktop.X > 0 && Desktop.Y > 0)
	{
		TArray<FIntPoint> Supported;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
		for (const FIntPoint& Common : { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440) })
		{
			// Some platforms report no list, or only the desktop size.
			Supported.AddUnique(Common);
		}
		const double Aspect = static_cast<double>(Desktop.X) / Desktop.Y;
		FIntPoint Best = FIntPoint::ZeroValue;
		for (const FIntPoint& Size : Supported)
		{
			const bool bSameShape = Size.Y > 0 && FMath::Abs(static_cast<double>(Size.X) / Size.Y - Aspect) < 0.02;
			const bool bFits = Size.X <= Desktop.X && Size.Y <= Desktop.Y && Size.Y >= 720;
			if (bSameShape && bFits && ScaleFor(Config, Choice.Preset, Size) >= Config.MinRenderScale && Size.X > Best.X)
			{
				Best = Size;
			}
		}
		if (Best.X > 0 && Best != Desktop)
		{
			Choice.Resolution = Best;
			Choice.WindowMode = EWindowMode::Fullscreen;
		}
	}
	Choice.RenderScale = FMath::Clamp(FMath::RoundToFloat(ScaleFor(Config, Choice.Preset, Choice.Resolution)), Config.MinRenderScale, 100.f);
	return Choice;
}

SGVideoDefaults::FChoice SGVideoDefaults::Detect(UGameUserSettings& Settings)
{
	const FConfig Config = ReadConfig();
	FChoice Choice;
	float Cpu = Settings.GetLastCPUBenchmarkResult();
	float Gpu = Settings.GetLastGPUBenchmarkResult();
	if (Cpu <= 0.f || Gpu <= 0.f)
	{
		const double Start = FPlatformTime::Seconds();
		// Keep what the player has: the benchmark writes its own per-group pick into the settings object.
		const int32 Kept[] = { Settings.GetViewDistanceQuality(), Settings.GetAntiAliasingQuality(), Settings.GetShadowQuality(), Settings.GetGlobalIlluminationQuality(),
			Settings.GetReflectionQuality(), Settings.GetPostProcessingQuality(), Settings.GetTextureQuality(), Settings.GetVisualEffectQuality(),
			Settings.GetFoliageQuality(), Settings.GetShadingQuality() };
		float KeptNormalized = 1.f, KeptScale = 100.f, Min = 0.f, Max = 100.f;
		Settings.GetResolutionScaleInformationEx(KeptNormalized, KeptScale, Min, Max);
		Settings.RunHardwareBenchmark(10, 1.f, 1.f);
		Cpu = Settings.GetLastCPUBenchmarkResult();
		Gpu = Settings.GetLastGPUBenchmarkResult();
		Settings.SetViewDistanceQuality(Kept[0]);
		Settings.SetAntiAliasingQuality(Kept[1]);
		Settings.SetShadowQuality(Kept[2]);
		Settings.SetGlobalIlluminationQuality(Kept[3]);
		Settings.SetReflectionQuality(Kept[4]);
		Settings.SetPostProcessingQuality(Kept[5]);
		Settings.SetTextureQuality(Kept[6]);
		Settings.SetVisualEffectQuality(Kept[7]);
		Settings.SetFoliageQuality(Kept[8]);
		Settings.SetShadingQuality(Kept[9]);
		Settings.SetResolutionScaleValueEx(KeptScale);
		UE_LOG(LogSGVideo, Log, TEXT("Hardware benchmark: CPU index %.1f, GPU index %.1f (%.2f s)"), Cpu, Gpu, FPlatformTime::Seconds() - Start);
	}
	Choice.CpuIndex = Cpu;
	Choice.GpuIndex = Gpu;
	const int32 Calibrated = SavedCalibratedPreset();
	Choice.Preset = Calibrated >= 0 ? Calibrated : PresetFor(Config, Cpu, Gpu);

	if (GTestPreset >= 0)
	{
		Choice.Preset = FMath::Clamp(GTestPreset, 0, 3);
	}
	const FChoice Sized = ChoiceForPreset(Settings, Config, Choice.Preset);
	Choice.WindowMode = Sized.WindowMode;
	Choice.Resolution = Sized.Resolution;
	Choice.RenderScale = Sized.RenderScale;
	return Choice;
}

void SGVideoDefaults::SetPreset(UGameUserSettings& Settings, int32 Preset)
{
	Preset = FMath::Clamp(Preset, 0, 3);
	Settings.SetOverallScalabilityLevel(Preset);
	const FIntPoint Output = Settings.GetFullscreenMode() == EWindowMode::WindowedFullscreen ? Settings.GetDesktopResolution() : Settings.GetScreenResolution();
	Settings.SetResolutionScaleValueEx(RenderScaleFor(Preset, Output));
}

void SGVideoDefaults::ResetQuality(UGameUserSettings& Settings)
{
	// A calibration in the middle of its steps would carry on from a preset this just replaced.
	Calibration.bActive = false;
	const FChoice Choice = Detect(Settings);
	SetPreset(Settings, Choice.Preset);
	const bool bCalibrated = SavedCalibratedPreset() >= 0;
	if (!bCalibrated)
	{
		// Never calibrated here (settings from an earlier build): this is the first guess, and the next level drawn times it.
		SGUserSettings::SetString(PendingKey, TEXT("1"));
	}
	UE_LOG(LogSGVideo, Log, TEXT("Video reset to the detected defaults: preset %d (%s; CPU index %.1f, GPU index %.1f)"), Choice.Preset,
		bCalibrated ? TEXT("calibrated on this machine") : TEXT("first guess, calibration owed"), Choice.CpuIndex, Choice.GpuIndex);
}

void SGVideoDefaults::EnsureFirstRun()
{
	static bool bChecked = false;
	if (bChecked || GAutoDetect == 0)
	{
		return;
	}
	bChecked = true;
	if (GAutoDetect == 0 || IsRunningDedicatedServer() || GIsEditor || !FApp::CanEverRender() || !GEngine)
	{
		return;
	}
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	const FConfig Config = ReadConfig();
	const int32 Saved = FCString::Atoi(*SGUserSettings::GetString(MarkerKey, TEXT("0")));
	if (Saved >= Config.Version)
	{
		float Normalized = 1.f, Scale = 100.f, Min = 0.f, Max = 100.f;
		Settings->GetResolutionScaleInformationEx(Normalized, Scale, Min, Max);
		UE_LOG(LogSGVideo, Log, TEXT("Video settings: saved (defaults version %d). Quality %d, render scale %.0f%%, %dx%d, window mode %d. Benchmark on file: CPU %.1f, GPU %.1f"),
			Saved, Settings->GetOverallScalabilityLevel(), Scale, Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y,
			static_cast<int32>(Settings->GetFullscreenMode()), Settings->GetLastCPUBenchmarkResult(), Settings->GetLastGPUBenchmarkResult());
		return;
	}

	if (Saved == 0 && bHadSavedVideoSettings)
	{
		// Settings saved by a build from before these defaults existed are the player's: leave them.
		// "Reset this tab" still gets this machine the detected defaults.
		SGUserSettings::SetString(MarkerKey, FString::FromInt(Config.Version));
		UE_LOG(LogSGVideo, Log, TEXT("Video settings: saved by an earlier build; kept as they are (quality %d, %dx%d). Reset this tab on the Video settings detects this machine's defaults."),
			Settings->GetOverallScalabilityLevel(), Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y);
		return;
	}
	// A new defaults version means calibrating again, so forget the old result before choosing.
	SGUserSettings::RemoveString(CalibratedKey);
	const FChoice Choice = Detect(*Settings);
	SGUserSettings::SetString(MarkerKey, FString::FromInt(Config.Version));
	SGUserSettings::SetString(PendingKey, TEXT("1"));
	if (Saved > 0)
	{
		// Not a first start: the window mode and resolution are the player's. Only the preset (and the
		// render scale that goes with it at their resolution) starts over.
		ApplyPreset(*Settings, Choice.Preset);
		UE_LOG(LogSGVideo, Log, TEXT("Video settings: defaults version %d replaces %d. First guess preset %d (0 Low to 3 Epic), render scale %.0f%%; window mode and resolution kept (%dx%d, mode %d). The first level drawn calibrates the preset."),
			Config.Version, Saved, Choice.Preset, CurrentRenderScale(*Settings), Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y, static_cast<int32>(Settings->GetFullscreenMode()));
		return;
	}
	ApplyFirstChoice(*Settings, Choice);
	UE_LOG(LogSGVideo, Log, TEXT("Video settings: first run on this machine. CPU index %.1f, GPU index %.1f (%s) -> first guess preset %d (0 Low to 3 Epic), %dx%d %s, render scale %.0f%% (desktop %dx%d). The first level drawn calibrates the preset."),
		Choice.CpuIndex, Choice.GpuIndex, Choice.GpuIndex > Config.MaxTrustedGpuIndex ? TEXT("not trusted") : TEXT("trusted"), Choice.Preset, Choice.Resolution.X, Choice.Resolution.Y,
		Choice.WindowMode == EWindowMode::Fullscreen ? TEXT("fullscreen") : TEXT("borderless window"), Choice.RenderScale,
		Settings->GetDesktopResolution().X, Settings->GetDesktopResolution().Y);
}

void SGVideoDefaults::NotifyLevelReady(UWorld* World)
{
	if (GAutoDetect == 0 || IsRunningDedicatedServer() || GIsEditor || !FApp::CanEverRender() || !GEngine || !World)
	{
		return;
	}
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	// Normally done long before (when the engine came up); this covers a start that skipped it.
	EnsureFirstRun();
	if (SGUserSettings::GetString(PendingKey) != TEXT("1"))
	{
		return;
	}
	const FConfig Config = ReadConfig();
	if (Calibration.bActive)
	{
		// Travel straight from one level to the next: the old run never ticked without its world, so a
		// preset it had on trial is still applied. It was never timed, and must not become the baseline.
		DropUnprovenStep(*Settings, /*bKeepRenderScale*/ false);
	}
	Calibration.bActive = true;
	Calibration.bWentUp = Calibration.bCameDown = false;
	Calibration.Rejected = 0;
	Calibration.LastPassed = -1;
	Calibration.Waiting = 0;
	Calibration.World = World;
	Calibration.Preset = FMath::Clamp(Settings->GetOverallScalabilityLevel() >= 0 ? Settings->GetOverallScalabilityLevel() : Detect(*Settings).Preset, 0, 3);
	RestartWindow();
	if (!Calibration.Ticker.IsValid())
	{
		Calibration.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickCalibration));
	}
	UE_LOG(LogSGVideo, Log, TEXT("Video calibration started at preset %d: target median frame cost %.1f ms, %.0f s to settle and %.0f s timed per preset"),
		Calibration.Preset, Config.TargetFrameMs, Config.SettleSeconds, Config.MeasureSeconds);
}

void SGVideoDefaults::NotePlayerChange(EPlayerChange What)
{
	// The player has chosen for themselves: nothing automatic may change it under them.
	const bool bWasOwed = SGUserSettings::GetString(PendingKey) == TEXT("1");
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (Settings && What != EPlayerChange::Preset)
	{
		// They did not choose the preset, so one that was only on trial does not become theirs.
		DropUnprovenStep(*Settings, /*bKeepRenderScale*/ What == EPlayerChange::RenderScale);
	}
	Calibration.bActive = false;
	if (bWasOwed)
	{
		SGUserSettings::RemoveString(PendingKey);
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration cancelled: the player changed the video settings. Reset this tab on the Video settings asks for it again."));
	}
}

void SGVideoDefaults::NoteStartup()
{
	// The first guess is made as soon as the engine is up, before the first map and its menu.
	FCoreDelegates::OnPostEngineInit.AddStatic(&SGVideoDefaults::EnsureFirstRun);
	bHadSavedVideoSettings = GConfig && !GGameUserSettingsIni.IsEmpty() && GConfig->DoesSectionExist(TEXT("/Script/Engine.GameUserSettings"), GGameUserSettingsIni);
}
