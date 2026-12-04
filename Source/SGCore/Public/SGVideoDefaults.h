#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

class UGameUserSettings;
class UWorld;

/**
 * The video settings this machine starts with, and goes back to on "Reset this tab"
 * (docs/PERFORMANCE.md). Two steps, both once per machine:
 *
 * 1. At the first start, a first guess: the engine's hardware benchmark picks a preset where its
 *    GPU index can be trusted (it cannot on Metal, where every GPU test reports the same time), and
 *    the preset's pixel budget picks the resolution and render scale.
 * 2. In the first level that is drawn, the game times its own frames and steps the preset down
 *    until the frame time is inside the target, or up while there is room. That result is saved
 *    as this machine's detected preset.
 *
 * The thresholds, budgets and target are in Config/DefaultGame.ini, [Stormglass.VideoDefaults].
 */
namespace SGVideoDefaults
{
	struct FChoice
	{
		/** 0 Low, 1 Medium, 2 High, 3 Epic. */
		int32 Preset = 3;
		EWindowMode::Type WindowMode = EWindowMode::WindowedFullscreen;
		FIntPoint Resolution = FIntPoint(1920, 1080);
		/** Percent of the output resolution that is rendered, from the configured floor (45) to 100. */
		float RenderScale = 100.f;
		float CpuIndex = -1.f;
		float GpuIndex = -1.f;
	};

	/** Called when SGCore loads, before the engine writes its own settings file: notes whether video settings were already saved. */
	SGCORE_API void NoteStartup();

	/**
	 * Once per machine (until the saved settings are deleted): measures the hardware, applies the
	 * detected preset, render scale, window mode and resolution, and saves them. Runs by itself when
	 * the engine has come up, before the first map and its menu; this is the only time the window
	 * mode or resolution is set for the player. Does nothing on a server, in the editor, once the
	 * settings carry the marker, or when video settings saved by an earlier build were found
	 * (those are the player's, and stay).
	 */
	SGCORE_API void EnsureFirstRun();

	/**
	 * A level is on screen (called when a runtime-built map has spawned its sky). Starts the
	 * frame-time calibration if this machine owes one. It changes the quality preset and the render
	 * scale only, and times what a frame costs the GPU and the game thread, so vertical sync or a
	 * frame rate limit does not get in its way. It stops when World goes away (and starts again in
	 * the next level), skips frames while the game is not the focused application, throws away a
	 * window in which frames hitch, and keeps the first guess where the driver reports no GPU time.
	 */
	SGCORE_API void NotifyLevelReady(UWorld* World);

	/** The player changed quality or display settings by hand: a calibration that is owed or running is cancelled, so nothing changes their choice afterwards. */
	enum class EPlayerChange : uint8 { Preset, RenderScale, Display };
	/**
	 * The player changed quality or display settings by hand: a calibration that is owed or running is cancelled, so nothing changes their choice afterwards.
	 * Unless the preset is what they changed, a preset the calibration had only put on trial goes back to the last one it timed inside the target.
	 */
	SGCORE_API void NotePlayerChange(EPlayerChange What);

	/** The choice for this machine: the calibrated preset if there is one, else the first guess. Runs the hardware benchmark if no result is saved yet (a hitch of a second or two). */
	SGCORE_API FChoice Detect(UGameUserSettings& Settings);

	/** Render scale (percent) that keeps Output inside Preset's pixel budget, never below the configured floor. */
	SGCORE_API float RenderScaleFor(int32 Preset, FIntPoint Output);

	/** Sets every quality group to Preset and the render scale that goes with it at the current resolution. The caller applies and saves. */
	SGCORE_API void SetPreset(UGameUserSettings& Settings, int32 Preset);

	/** Back to the detected preset and render scale; the window mode and resolution stay. On a machine that never finished a calibration, the next level runs one (preset and render scale only). The caller applies and saves. */
	SGCORE_API void ResetQuality(UGameUserSettings& Settings);
}
