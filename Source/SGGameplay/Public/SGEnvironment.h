#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class FJsonValue;
class UWorld;

/**
 * Sky, sun, clouds, fog, post-processing and light fittings for runtime-built maps, driven by the
 * "environment" block of the map's JSON (Tools/tidewall/blockout.py) so the look can be tuned
 * without recompiling. Client and standalone only: a dedicated server never calls these.
 *
 * Everything here is cosmetic. Gameplay never reads it, and no fog or cloud is dense enough to
 * hide a player inside the map's sightline cap (docs/maps/TIDEWALL.md 8).
 */
namespace SGEnvironment
{
	/** Spawns the outdoor lighting. Missing fields fall back to the defaults in the .cpp. */
	SGGAMEPLAY_API void SpawnSky(UWorld& World, const TSharedPtr<FJsonObject>& Environment);

	/** Spawns the falling rain (ASGRainActor) when the environment's "rain" block enables it. Boxes: the map's pieces, so rain stops under roofs. */
	SGGAMEPLAY_API void SpawnRain(UWorld& World, const TSharedPtr<FJsonObject>& Environment, const TArray<TSharedPtr<FJsonValue>>& Boxes);

	/** Spawns one interior light with a visible, glowing fitting. Radius in cm. */
	SGGAMEPLAY_API void SpawnFitting(UWorld& World, const TSharedPtr<FJsonObject>& Environment, const FVector& Location, float RadiusCm);
}
