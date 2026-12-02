#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "SGHitscanWeaponComponent.generated.h"

class USGHitboxComponent;

/** Weapon tuning, loaded from Content/Data/Tuning/Weapons/<TuningName>.json. */
USTRUCT()
struct FSGHitscanWeaponStats
{
	GENERATED_BODY()

	UPROPERTY() float Damage = 24.f;
	UPROPERTY() float RoundsPerMinute = 720.f;
	UPROPERTY() int32 MagazineSize = 30;
	UPROPERTY() float ReloadSeconds = 2.0f;
	UPROPERTY() float RangeCm = 10000.f;
	/** Shots the server accepts back to back after a network stall (token bucket size). */
	UPROPERTY() float BurstAllowance = 1.5f;
	/** How far the claimed muzzle origin may be from the server's eye position. */
	UPROPERTY() float MaxOriginErrorCm = 50.f;
};

/** One shot as the client sends it. The server checks every field. */
USTRUCT()
struct FSGShotRequest
{
	GENERATED_BODY()

	UPROPERTY() int32 ShotId = 0;
	UPROPERTY() FVector_NetQuantize10 Origin;
	UPROPERTY() FVector_NetQuantizeNormal Direction;

	/** Newest server frame the client had received when it fired. */
	UPROPERTY() int32 ClaimedAckFrame = 0;
	/** Render frame minus ClaimedAckFrame (about -2 at a 60 Hz snapshot rate). */
	UPROPERTY() float RenderFrameOffset = 0.f;

	/** Diagnostics only, never trusted: which hitbox the client predicted it hit, and where it drew it. */
	UPROPERTY() TObjectPtr<USGHitboxComponent> PredictedHitbox = nullptr;
	UPROPERTY() FVector_NetQuantize10 PredictedHitboxLocation;
};

/** Client-side counters for the HUD and test logs. */
struct FSGWeaponClientStats
{
	int32 ShotsFired = 0;
	int32 PredictedHits = 0;
	int32 ConfirmedHits = 0;
	int32 ConfirmedKills = 0;
	double LastConfirmedHitTime = -1.0;
	bool bLastConfirmedHeadshot = false;
};

/**
 * Hitscan weapon (DESIGN.md 3.3, "Shooting"). The client fires on its own clock, draws tracers and
 * impacts immediately, and sends each shot with its view-time claim. The server validates fire rate,
 * ammo, origin and view time, rewinds hitboxes to what the shooter saw (capped), applies damage and
 * confirms hits back to the shooter.
 */
UCLASS(ClassGroup = (Stormglass), meta = (BlueprintSpawnableComponent))
class SGGAMEPLAY_API USGHitscanWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USGHitscanWeaponComponent();

	/**
	 * Fires on each client that draws a shot: the shooter's own machine when it predicts the shot,
	 * every other machine when the server's multicast arrives. End is where the shot stopped and
	 * bHitPlayer whether a player stopped it (predicted for the shooter's own shots, the server's
	 * result for everyone else). For client-only modules that add to the shot (SGAudio), which
	 * gameplay must not depend on.
	 */
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnShotFx, const USGHitscanWeaponComponent* /*Weapon*/, const FVector& /*Origin*/, const FVector& /*End*/, bool /*bHitPlayer*/);
	static FOnShotFx OnShotFx;

	// ---- Owning client ----
	void StartFire();
	void StopFire();
	void RequestReload();

	int32 GetDisplayedAmmo() const { return LocalAmmo; }
	int32 GetMagazineSize() const { return Stats.MagazineSize; }
	bool IsReloading() const { return bLocalReloading; }
	const FSGWeaponClientStats& GetClientStats() const { return ClientStats; }
	const FSGHitscanWeaponStats& GetStats() const { return Stats; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	/** File under Content/Data/Tuning/Weapons, without extension. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FString TuningName = TEXT("Carbine");

	/**
	 * Unreliable on purpose: a resent shot would arrive with newer acks and fail the view-time
	 * check anyway, and reliable traffic at 12 shots/s backs up behind any loss. A lost shot is lost.
	 */
	UFUNCTION(Server, Unreliable)
	void ServerFire(const FSGShotRequest& Shot);

	UFUNCTION(Server, Reliable)
	void ServerReload();

	UFUNCTION(Client, Reliable)
	void ClientConfirmHit(int32 ShotId, float Damage, bool bHeadshot, bool bKilled);

	/** Tracer for everyone except the shooter, who already drew theirs. End is on the player hit, if any. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotFx(FVector_NetQuantize Origin, FVector_NetQuantize End, bool bHitPlayer);

	UFUNCTION()
	void OnRep_Ammo();

private:
	bool IsLocallyControlled() const;
	void FireLocalShot();
	void LogRejectedShot(const FSGShotRequest& Shot, const TCHAR* Verdict) const;
	void FinishLocalReload();
	void FinishServerReload();
	bool GetEyes(FVector& OutLocation, FRotator& OutRotation) const;
	double TraceWorld(const FVector& Origin, const FVector& Direction, double MaxDistance) const;
	void DrawShot(const FVector& Origin, const FVector& End, bool bPredictedHit) const;

	FSGHitscanWeaponStats Stats;

	// Server state
	UPROPERTY(ReplicatedUsing = OnRep_Ammo)
	int32 Ammo = 0;

	UPROPERTY(Replicated)
	bool bReloading = false;

	double ServerReloadEndTime = 0.0;
	double FireTokens = 0.0;
	double LastTokenTime = 0.0;
	FTimerHandle ServerReloadTimer;

	// Owning-client state
	bool bWantsToFire = false;
	bool bLocalReloading = false;
	int32 LocalAmmo = 0;
	double NextShotTime = 0.0;
	int32 NextShotId = 1;
	FTimerHandle LocalReloadTimer;
	FSGWeaponClientStats ClientStats;
};
