#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** Keyboard and mouse actions the player can rebind. Gamepad buttons are fixed for now. */
enum class ESGBindableAction : uint8
{
	MoveForward,
	MoveBack,
	MoveLeft,
	MoveRight,
	Jump,
	Sprint,
	Fire,
	Aim,
	Reload,
	Interact,
	Count
};

/**
 * The player's keyboard and mouse bindings, saved per machine with the other settings
 * (SGUserSettings). The player controller builds its input mappings from these and rebuilds
 * them when OnChanged fires.
 */
namespace SGKeyBindings
{
	SGGAMEPLAY_API FText GetLabel(ESGBindableAction Action);
	SGGAMEPLAY_API FKey GetKey(ESGBindableAction Action);
	SGGAMEPLAY_API FKey GetDefaultKey(ESGBindableAction Action);

	/** Keyboard keys and mouse buttons, except the ones the menu and the console need. */
	SGGAMEPLAY_API bool IsBindable(const FKey& Key);

	/** Binds a key. An action that already used it takes this action's old key, so nothing is left unbound. */
	SGGAMEPLAY_API void SetKey(ESGBindableAction Action, const FKey& Key);
	SGGAMEPLAY_API void ResetToDefaults();

	/** True when some action uses this key. */
	SGGAMEPLAY_API bool IsKeyInUse(const FKey& Key);

	SGGAMEPLAY_API FSimpleMulticastDelegate& OnChanged();
}
