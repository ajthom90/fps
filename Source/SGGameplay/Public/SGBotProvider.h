#pragma once

#include "CoreMinimal.h"

class UWorld;

/**
 * How gameplay asks for bots without depending on the module that implements them. Bots live in
 * SGAI, which sits above SGGameplay (docs/CAMPAIGN.md 7.2), so a game mode that wants to fill empty
 * slots calls this interface and SGAI registers the implementation when it loads: the pattern
 * ISGPlatformServices uses for stores. Server only.
 */
class SGGAMEPLAY_API ISGBotProvider
{
public:
	virtual ~ISGBotProvider() = default;

	/** Adds bots with a skill profile (Content/Data/Tuning/Bots/<Profile>.json) on a team. Returns how many were added. */
	virtual int32 AddBots(UWorld* World, int32 Count, const FString& Profile, uint8 Team) = 0;

	/** Removes the newest Count bots; all of them when Count is negative. */
	virtual void RemoveBots(UWorld* World, int32 Count) = 0;

	virtual int32 GetBotCount(const UWorld* World) const = 0;

	/** The registered implementation, or null in a build without SGAI. */
	static ISGBotProvider* Get();

	/** Called by SGAI at startup; pass nullptr on shutdown. */
	static void Register(ISGBotProvider* Implementation);
};
