#pragma once

#include "CoreMinimal.h"

/** A player setting that is a single number. Toggles are 0 or 1. */
enum class ESGSetting : uint8
{
	MouseSensitivity,
	InvertY,
	FieldOfView,
	MasterVolume,
	EffectsVolume,
	AmbienceVolume,
	Count
};

/**
 * The player's own settings: per machine, saved in GameUserSettings.ini, never replicated.
 *
 * Each number is also a console variable (sg.Input.MouseSensitivity, sg.Input.InvertY, sg.View.Fov,
 * sg.Audio.Volume, sg.Audio.EffectsVolume, sg.Audio.AmbienceVolume), so the menu, the console and
 * -dpcvars at launch all change the same value, and every change after loading is saved.
 * Display and graphics-quality settings are the engine's own (UGameUserSettings), not these.
 */
namespace SGUserSettings
{
	struct FRange
	{
		float Min = 0.f;
		float Max = 1.f;
		float Default = 0.f;
	};

	/** Applies the saved values, once per process. Safe to call from anywhere that is about to read one. */
	SGCORE_API void Load();

	/** Current value, clamped to its range. */
	SGCORE_API float Get(ESGSetting Setting);
	SGCORE_API bool IsOn(ESGSetting Setting);
	SGCORE_API FRange GetRange(ESGSetting Setting);

	/**
	 * Sets and saves a value. bFlush false keeps the write in memory (a slider being dragged);
	 * call Flush when the drag ends.
	 */
	SGCORE_API void Set(ESGSetting Setting, float Value, bool bFlush = true);
	SGCORE_API void Flush();

	/** Free-form values kept beside the numbers (key bindings, the last server address). */
	SGCORE_API FString GetString(const TCHAR* Key, const FString& Default = FString());
	SGCORE_API void SetString(const TCHAR* Key, const FString& Value);
	SGCORE_API void RemoveString(const TCHAR* Key);
}
