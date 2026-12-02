#include "SGUserSettings.h"

#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGSettings, Log, All);

namespace SGUserSettings
{
	static const TCHAR* ConfigSection = TEXT("Stormglass.UserSettings");
	// Where the mouse sensitivity was saved before the other settings existed.
	static const TCHAR* LegacyInputSection = TEXT("/Script/SGGameplay.SGInputSettings");

	static constexpr int32 NumSettings = static_cast<int32>(ESGSetting::Count);

	struct FEntry
	{
		const TCHAR* Key;
		FRange Range;
	};

	// Mouse sensitivity multiplies the engine's Mouse2D sensitivity (0.07) and yaw/pitch scale (2.5):
	// 1.0 turns 0.175 degrees per mouse count. Windows (raw input) and macOS (GCMouse) both pass the
	// device's counts through without OS acceleration (a Windows precision touchpad sends OS-made
	// deltas), so the feel depends on the device: a high-resolution mouse turns much faster than a
	// laptop touchpad at the same value. That is why it is a per-machine setting.
	static const FEntry Entries[NumSettings] = {
		{ TEXT("MouseSensitivity"), { 0.05f, 5.f, 1.f } },
		{ TEXT("InvertY"), { 0.f, 1.f, 0.f } },
		{ TEXT("FieldOfView"), { 70.f, 110.f, 95.f } },
		{ TEXT("MasterVolume"), { 0.f, 1.f, 1.f } },
		{ TEXT("EffectsVolume"), { 0.f, 1.f, 1.f } },
		{ TEXT("AmbienceVolume"), { 0.f, 1.f, 1.f } },
	};

	// Written only through the cvars (FConsoleVariableRef keeps its own copy); clamped where read.
	static float Raw[NumSettings] = { 1.f, 0.f, 95.f, 1.f, 1.f, 1.f };
	static bool bLoaded = false;
	static bool bHoldFlush = false;
	static bool bDirty = false;

	static void OnCVarChanged(IConsoleVariable* Changed);

	static FAutoConsoleVariableRef CVarMouseSensitivity(TEXT("sg.Input.MouseSensitivity"), Raw[static_cast<int32>(ESGSetting::MouseSensitivity)],
		TEXT("Mouse look multiplier, 0.05 to 5 (1.0 = 0.175 degrees per mouse count). Saved per machine. Keys - and = step it in game."),
		FConsoleVariableDelegate::CreateStatic(&OnCVarChanged));
	static FAutoConsoleVariableRef CVarInvertY(TEXT("sg.Input.InvertY"), Raw[static_cast<int32>(ESGSetting::InvertY)],
		TEXT("1: pushing the mouse or stick forward looks down. Saved per machine."),
		FConsoleVariableDelegate::CreateStatic(&OnCVarChanged));
	static FAutoConsoleVariableRef CVarFov(TEXT("sg.View.Fov"), Raw[static_cast<int32>(ESGSetting::FieldOfView)],
		TEXT("Horizontal field of view at the hip in degrees, 70 to 110. Aiming zooms in proportion. Saved per machine."),
		FConsoleVariableDelegate::CreateStatic(&OnCVarChanged));
	static FAutoConsoleVariableRef CVarMasterVolume(TEXT("sg.Audio.Volume"), Raw[static_cast<int32>(ESGSetting::MasterVolume)],
		TEXT("Master volume for game audio, 0 to 1. Saved per machine."),
		FConsoleVariableDelegate::CreateStatic(&OnCVarChanged));
	static FAutoConsoleVariableRef CVarEffectsVolume(TEXT("sg.Audio.EffectsVolume"), Raw[static_cast<int32>(ESGSetting::EffectsVolume)],
		TEXT("Volume of weapons, footsteps, impacts and machinery, 0 to 1. Saved per machine."),
		FConsoleVariableDelegate::CreateStatic(&OnCVarChanged));
	static FAutoConsoleVariableRef CVarAmbienceVolume(TEXT("sg.Audio.AmbienceVolume"), Raw[static_cast<int32>(ESGSetting::AmbienceVolume)],
		TEXT("Volume of weather, sea and background machinery, 0 to 1. Saved per machine."),
		FConsoleVariableDelegate::CreateStatic(&OnCVarChanged));

	static IConsoleVariable* GetCVar(int32 Index)
	{
		static FAutoConsoleVariableRef* const CVars[NumSettings] = {
			&CVarMouseSensitivity, &CVarInvertY, &CVarFov, &CVarMasterVolume, &CVarEffectsVolume, &CVarAmbienceVolume,
		};
		return CVars[Index]->AsVariable();
	}

	static float Clamped(int32 Index)
	{
		return FMath::Clamp(Raw[Index], Entries[Index].Range.Min, Entries[Index].Range.Max);
	}

	static bool CanSave()
	{
		return GConfig && !GGameUserSettingsIni.IsEmpty();
	}

	static void Store(int32 Index)
	{
		if (CanSave())
		{
			GConfig->SetFloat(ConfigSection, Entries[Index].Key, Clamped(Index), GGameUserSettingsIni);
			bDirty = true;
		}
	}

	static void OnCVarChanged(IConsoleVariable* Changed)
	{
		// Changes after the saved values are loaded (menu, console, keys, -ExecCmds) are the player's choice: keep them.
		if (!bLoaded)
		{
			return;
		}
		for (int32 Index = 0; Index < NumSettings; ++Index)
		{
			if (GetCVar(Index) == Changed)
			{
				Store(Index);
				if (!bHoldFlush)
				{
					UE_LOG(LogSGSettings, Log, TEXT("%s = %.3f"), Entries[Index].Key, Clamped(Index));
				}
			}
		}
		if (!bHoldFlush)
		{
			Flush();
		}
	}
}

void SGUserSettings::Load()
{
	if (bLoaded)
	{
		return;
	}
	bool bSaveBack = false;
	for (int32 Index = 0; Index < NumSettings; ++Index)
	{
		IConsoleVariable* CVar = GetCVar(Index);
		// The saved value goes in at game-setting priority, so a value set earlier at a higher priority
		// (-dpcvars, an ini override) wins; that value is then saved as the player's choice.
		float Saved = 0.f;
		bool bFound = CanSave() && GConfig->GetFloat(ConfigSection, Entries[Index].Key, Saved, GGameUserSettingsIni);
		if (!bFound && Index == static_cast<int32>(ESGSetting::MouseSensitivity) && CanSave())
		{
			bFound = GConfig->GetFloat(LegacyInputSection, Entries[Index].Key, Saved, GGameUserSettingsIni);
			bSaveBack |= bFound;
		}
		if (bFound)
		{
			CVar->Set(Saved, ECVF_SetByGameSetting);
		}
		const uint32 SetBy = static_cast<uint32>(CVar->GetFlags()) & static_cast<uint32>(ECVF_SetByMask);
		if (SetBy > static_cast<uint32>(ECVF_SetByGameSetting))
		{
			bSaveBack = true;
		}
	}
	bLoaded = true;
	if (bSaveBack)
	{
		for (int32 Index = 0; Index < NumSettings; ++Index)
		{
			Store(Index);
		}
		Flush();
	}
	UE_LOG(LogSGSettings, Log, TEXT("Settings: mouse sensitivity %.2f (%.4f degrees per count), invert Y %d, field of view %.0f, volume %.2f / effects %.2f / ambience %.2f"),
		Get(ESGSetting::MouseSensitivity), Get(ESGSetting::MouseSensitivity) * 0.07f * 2.5f, IsOn(ESGSetting::InvertY) ? 1 : 0, Get(ESGSetting::FieldOfView),
		Get(ESGSetting::MasterVolume), Get(ESGSetting::EffectsVolume), Get(ESGSetting::AmbienceVolume));
}

float SGUserSettings::Get(ESGSetting Setting)
{
	return Clamped(static_cast<int32>(Setting));
}

bool SGUserSettings::IsOn(ESGSetting Setting)
{
	return Get(Setting) >= 0.5f;
}

SGUserSettings::FRange SGUserSettings::GetRange(ESGSetting Setting)
{
	return Entries[static_cast<int32>(Setting)].Range;
}

void SGUserSettings::Set(ESGSetting Setting, float Value, bool bFlush)
{
	Load();
	const int32 Index = static_cast<int32>(Setting);
	const FRange& Range = Entries[Index].Range;
	// Through the cvar, at the highest priority, so the value, the save and the log stay in one place.
	TGuardValue<bool> Hold(bHoldFlush, !bFlush);
	GetCVar(Index)->Set(FMath::Clamp(Value, Range.Min, Range.Max), ECVF_SetByConsole);
}

void SGUserSettings::Flush()
{
	if (bDirty && CanSave())
	{
		GConfig->Flush(false, GGameUserSettingsIni);
		bDirty = false;
	}
}

FString SGUserSettings::GetString(const TCHAR* Key, const FString& Default)
{
	FString Value;
	return CanSave() && GConfig->GetString(ConfigSection, Key, Value, GGameUserSettingsIni) ? Value : Default;
}

void SGUserSettings::SetString(const TCHAR* Key, const FString& Value)
{
	if (CanSave())
	{
		GConfig->SetString(ConfigSection, Key, *Value, GGameUserSettingsIni);
		bDirty = true;
		Flush();
	}
}

void SGUserSettings::RemoveString(const TCHAR* Key)
{
	if (CanSave())
	{
		GConfig->RemoveKey(ConfigSection, Key, GGameUserSettingsIni);
		bDirty = true;
		Flush();
	}
}
