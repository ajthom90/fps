#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "SGTypes.generated.h"

/** Matchmaking pool, decided by the player's input device rather than platform (DESIGN.md 3.3). */
UENUM(BlueprintType)
enum class ESGInputPool : uint8
{
	KeyboardMouse UMETA(DisplayName = "Mouse & Keyboard"),
	Controller    UMETA(DisplayName = "Controller"),
	Touch         UMETA(DisplayName = "Touch")
};

/** Rendering scalability tier (DESIGN.md 3.4). Gameplay geometry is identical across tiers. */
UENUM(BlueprintType)
enum class ESGScalabilityTier : uint8
{
	Epic,
	High,
	Handheld,
	Mobile,
	TV
};

namespace SGCore
{
	/** Fixed server simulation rate in Hz. */
	inline constexpr int32 ServerTickRate = 60;

	/** Upper bound on how far back the server rewinds hitboxes for lag compensation, in seconds (casual). */
	inline constexpr float MaxLagCompensationSeconds = 0.2f;

	/** Rewind cap for ranked playlists, in seconds (DESIGN.md 3.3). */
	inline constexpr float RankedMaxLagCompensationSeconds = 0.15f;

	/** Clients render remote players this many snapshots behind the newest one they received. */
	inline constexpr int32 InterpolationSnapshots = 2;
}
