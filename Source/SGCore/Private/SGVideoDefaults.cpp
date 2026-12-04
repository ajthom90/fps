#include "SGVideoDefaults.h"

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "RenderTimer.h"
#include "RHI.h"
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
		TEXT("0: never pick or calibrate video settings automatically (benchmarks set it at launch with -dpcvars so the settings under test stay put)."));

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

	// ---- Frame-time calibration ----

	struct FCalibration
	{
		bool bActive = false;
		int32 Preset = 0;
		bool bWentUp = false;
		bool bCameDown = false;
		double StepStart = 0.0;
		TArray<float> FrameMs;
		FTSTicker::FDelegateHandle Ticker;
	};
	static FCalibration Calibration;

	static void ApplyChoice(UGameUserSettings& Settings, const FChoice& Choice, bool bResolutionToo)
	{
		Settings.SetOverallScalabilityLevel(Choice.Preset);
		Settings.SetResolutionScaleValueEx(Choice.RenderScale);
		if (bResolutionToo)
		{
			Settings.SetFullscreenMode(Choice.WindowMode);
			Settings.SetScreenResolution(Choice.Resolution);
			// A window size or mode forced on the command line (-ResX, -windowed) still wins for this run.
			Settings.ApplySettings(/*bCheckForCommandLineOverrides*/ true);
			Settings.ConfirmVideoMode();
		}
		else
		{
			Settings.ApplyNonResolutionSettings();
		}
		Settings.SaveSettings();
	}

	static FChoice ChoiceForPreset(UGameUserSettings& Settings, const FConfig& Config, int32 Preset);

	static void FinishCalibration(UGameUserSettings& Settings, const FConfig& Config, int32 Preset, float MedianMs, const TCHAR* Why)
	{
		Calibration.bActive = false;
		SGUserSettings::SetString(CalibratedKey, FString::FromInt(Preset));
		SGUserSettings::RemoveString(PendingKey);
		const FChoice Choice = ChoiceForPreset(Settings, Config, Preset);
		ApplyChoice(Settings, Choice, /*bResolutionToo*/ true);
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration finished: preset %d (0 Low to 3 Epic), %dx%d %s, render scale %.0f%%. Last median frame %.1f ms against a target of %.1f ms (%s)"),
			Preset, Choice.Resolution.X, Choice.Resolution.Y, Choice.WindowMode == EWindowMode::Fullscreen ? TEXT("fullscreen") : TEXT("borderless window"),
			Choice.RenderScale, MedianMs, Config.TargetFrameMs, Why);
	}

	static void StartStep(UGameUserSettings& Settings, const FConfig& Config, int32 Preset)
	{
		Calibration.Preset = Preset;
		Calibration.StepStart = FPlatformTime::Seconds();
		Calibration.FrameMs.Reset();
		ApplyChoice(Settings, ChoiceForPreset(Settings, Config, Preset), /*bResolutionToo*/ true);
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
		const FConfig Config = ReadConfig();
		const double Elapsed = FPlatformTime::Seconds() - Calibration.StepStart;
		if (Elapsed < Config.SettleSeconds)
		{
			return true;
		}
		// What the frame costs, not how often one is shown: the GPU's own time for the frame or the
		// game thread's, whichever is longer. A frame-rate limit, vertical sync or a window the
		// system is throttling stretch the time between frames without the machine being any slower.
		float FrameMs = DeltaSeconds * 1000.f;
		if (const uint32 GpuCycles = RHIGetGPUFrameCycles())
		{
			FrameMs = FMath::Max(FPlatformTime::ToMilliseconds(GpuCycles), FPlatformTime::ToMilliseconds(GGameThreadTime));
		}
		Calibration.FrameMs.Add(FrameMs);
		if (Elapsed < Config.SettleSeconds + Config.MeasureSeconds || Calibration.FrameMs.Num() < 30)
		{
			return true;
		}
		// The median, so a hitch or two inside the window does not count.
		Calibration.FrameMs.Sort();
		const float MedianMs = Calibration.FrameMs[Calibration.FrameMs.Num() / 2];
		const int32 Preset = Calibration.Preset;
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration: preset %d holds a median frame of %.1f ms over %d frames (target %.1f ms)"), Preset, MedianMs, Calibration.FrameMs.Num(), Config.TargetFrameMs);
		if (MedianMs <= Config.TargetFrameMs)
		{
			if (Preset < 3 && !Calibration.bCameDown)
			{
				Calibration.bWentUp = true;
				StartStep(*Settings, Config, Preset + 1);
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
				StartStep(*Settings, Config, Preset - 1);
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
	ApplyChoice(*Settings, Choice, /*bResolutionToo*/ true);
	SGUserSettings::SetString(MarkerKey, FString::FromInt(Config.Version));
	SGUserSettings::SetString(PendingKey, TEXT("1"));
	UE_LOG(LogSGVideo, Log, TEXT("Video settings: first run on this machine. CPU index %.1f, GPU index %.1f (%s) -> first guess preset %d (0 Low to 3 Epic), %dx%d %s, render scale %.0f%% (desktop %dx%d). The first level drawn calibrates it."),
		Choice.CpuIndex, Choice.GpuIndex, Choice.GpuIndex > Config.MaxTrustedGpuIndex ? TEXT("not trusted") : TEXT("trusted"), Choice.Preset, Choice.Resolution.X, Choice.Resolution.Y,
		Choice.WindowMode == EWindowMode::Fullscreen ? TEXT("fullscreen") : TEXT("borderless window"), Choice.RenderScale,
		Settings->GetDesktopResolution().X, Settings->GetDesktopResolution().Y);
}

void SGVideoDefaults::NotifyLevelReady()
{
	if (GAutoDetect == 0 || IsRunningDedicatedServer() || GIsEditor || !FApp::CanEverRender() || !GEngine)
	{
		return;
	}
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	// The level's sky spawns before the local player starts, so the first guess may not be in yet.
	EnsureFirstRun();
	if (SGUserSettings::GetString(PendingKey) != TEXT("1"))
	{
		return;
	}
	const FConfig Config = ReadConfig();
	if (!Calibration.bActive)
	{
		Calibration.bActive = true;
		Calibration.bWentUp = Calibration.bCameDown = false;
		Calibration.Preset = Settings->GetOverallScalabilityLevel() >= 0 ? FMath::Clamp(Settings->GetOverallScalabilityLevel(), 0, 3) : Detect(*Settings).Preset;
		if (!Calibration.Ticker.IsValid())
		{
			Calibration.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickCalibration));
		}
		UE_LOG(LogSGVideo, Log, TEXT("Video calibration started at preset %d: target median frame %.1f ms, %.0f s to settle and %.0f s timed per preset"),
			Calibration.Preset, Config.TargetFrameMs, Config.SettleSeconds, Config.MeasureSeconds);
	}
	// A new level: whatever was being timed starts over.
	Calibration.StepStart = FPlatformTime::Seconds();
	Calibration.FrameMs.Reset();
}

void SGVideoDefaults::NoteStartup()
{
	bHadSavedVideoSettings = GConfig && !GGameUserSettingsIni.IsEmpty() && GConfig->DoesSectionExist(TEXT("/Script/Engine.GameUserSettings"), GGameUserSettingsIni);
}
