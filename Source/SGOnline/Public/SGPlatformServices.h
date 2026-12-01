#pragma once

#include "CoreMinimal.h"

/**
 * Everything gameplay code may ask of a platform or store. One implementation per storefront
 * (Steam, Apple App Store); gameplay code never includes platform headers directly.
 */
class SGONLINE_API ISGPlatformServices
{
public:
	virtual ~ISGPlatformServices() = default;

	/** Short identifier such as "Steam" or "AppStore". */
	virtual FName GetPlatformName() const = 0;

	/** Unlock an achievement by its cross-platform id. */
	virtual void UnlockAchievement(FName AchievementId) = 0;

	/** True if the signed-in user owns the given entitlement (e.g. a cosmetic season pass). */
	virtual bool HasEntitlement(FName EntitlementId) const = 0;

	/** Returns the registered implementation, or a null one when no store is present. */
	static ISGPlatformServices& Get();

	/**
	 * Called by a store module (e.g. SGOnlineSteam, SGOnlineApple, each limited to its platforms)
	 * at startup. Pass nullptr on shutdown. SGOnline itself never includes platform headers.
	 */
	static void Register(ISGPlatformServices* Implementation);
};
