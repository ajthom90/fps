#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

class UGameUserSettings;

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
		/** Percent of the output resolution that is rendered, 50 to 100. */
		float RenderScale = 100.f;
		float CpuIndex = -1.f;
		float GpuIndex = -1.f;
	};

	/** Called when SGCore loads, before the engine writes its own settings file: notes whether video settings were already saved. */
	SGCORE_API void NoteStartup();

	/**
	 * Once per machine (until the saved settings are deleted): measures the hardware, applies the
	 * detected preset, resolution and render scale, and saves them. Call from the local player's
	 * start; does nothing on a server, in the editor, once the settings carry the marker, or when
	 * video settings saved by an earlier build were found (those are the player's, and stay).
	 */
	SGCORE_API void EnsureFirstRun();

	/**
	 * A level is on screen (called when a runtime-built map has spawned its sky). Starts or restarts
	 * the frame-time calibration if this machine has not finished one. It times what a frame costs
	 * the GPU and the game thread, so vertical sync or a frame rate limit does not get in its way.
	 */
	SGCORE_API void NotifyLevelReady();

	/** The choice for this machine: the calibrated preset if there is one, else the first guess. Runs the hardware benchmark if no result is saved yet (a hitch of a second or two). */
	SGCORE_API FChoice Detect(UGameUserSettings& Settings);

	/** Render scale (percent) that keeps Output inside Preset's pixel budget, never below the configured floor. */
	SGCORE_API float RenderScaleFor(int32 Preset, FIntPoint Output);

	/** Sets every quality group to Preset and the render scale that goes with it at the current resolution. The caller applies and saves. */
	SGCORE_API void SetPreset(UGameUserSettings& Settings, int32 Preset);

	/** Back to the detected preset and render scale; the window mode and resolution stay. The caller applies and saves. */
	SGCORE_API void ResetQuality(UGameUserSettings& Settings);
}
