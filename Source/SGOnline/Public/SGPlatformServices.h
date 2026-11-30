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

	/** Returns the active implementation. A null implementation is used when no store is present. */
	static ISGPlatformServices& Get();
};
