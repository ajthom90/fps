#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SGCrewStation.generated.h"

class ASGCharacter;

/** A crew station's tuning, read from the map's blockout JSON on the server and replicated once. */
USTRUCT()
struct FSGCrewStationConfig
{
	GENERATED_BODY()

	/** Matches the "station" id on the blockout pieces this station moves. */
	UPROPERTY()
	FName Id;

	/** Shown on the HUD, e.g. "South Door". */
	UPROPERTY()
	FString Label;

	/** Where a player stands to work it: the hand chains (cm, world space, at hand height). */
	UPROPERTY()
	TArray<FVector> Chains;

	/** The opening the door fills when shut (cm). Players inside it are pushed out as it shuts. */
	UPROPERTY()
	FVector DoorwayMin = FVector::ZeroVector;

	UPROPERTY()
	FVector DoorwayMax = FVector::ZeroVector;

	/** How long the interact input must be held (docs/maps/TIDEWALL.md 11.2). */
	UPROPERTY()
	float HoldSeconds = 4.f;

	/** The door moves only after the hold completes, and takes this long. */
	UPROPERTY()
	float TravelSeconds = 1.f;

	/** After the door stops moving, nobody can start a hold for this long. */
	UPROPERTY()
	float LockoutSeconds = 6.f;

	/** After an aborted hold, that player cannot start another for this long. */
	UPROPERTY()
	float AbortLockoutSeconds = 3.f;

	/** Horizontal reach from a chain. */
	UPROPERTY()
	float ReachCm = 160.f;

	/** How far the chain and the door are heard (clients; the audio subsystem reads it). */
	UPROPERTY()
	float AudibleCm = 3000.f;
};

/** Why a player in reach of a chain cannot start a hold right now. */
enum class ESGStationBlock : uint8
{
	None,
	/** Someone else is on a chain: one hold at a time, the first wins. */
	InUse,
	/** The door is moving or has just moved. */
	LockedOut,
};

/**
 * A crew station (DESIGN.md 4.2 pillar 5): a piece of the map's machinery that any player can work
 * by hand. This one class covers a two-state station worked by holding the interact input at one of
 * its chains, which is what Tidewall's South Door needs (docs/maps/TIDEWALL.md 11).
 *
 * The server owns everything: who is holding, the hold timer, the lockouts and the state. It
 * replicates the state and the server time the door started moving, and every machine derives the
 * door's position from that clock, the way the Shift's parts follow ASGShiftDirector. The blockout
 * subsystem moves the pieces tagged with this station's id; the HUD and the audio subsystem read
 * the replicated state. A station never touches anything the Shift moves.
 */
UCLASS(NotBlueprintable)
class SGGAMEPLAY_API ASGCrewStation : public AActor
{
	GENERATED_BODY()

public:
	ASGCrewStation();

	static ASGCrewStation* FindById(const UWorld* World, FName Id);

	/** The station this character is holding, else one with a chain it is close to and facing, if any (any machine). */
	static ASGCrewStation* FindInReach(const ASGCharacter* Character);

	// ---- Server ----

	void Configure(const FSGCrewStationConfig& InConfig);

	/** Start a hold for this character if it is in reach and nothing blocks it. */
	bool TryBeginHold(ASGCharacter* Character);

	/** Put the station in a state at once, with no hold, travel or lockout (tests, route measurement). */
	void SetStateImmediate(bool bInShut);

	// ---- Everywhere ----

	const FSGCrewStationConfig& GetConfig() const { return Config; }
	bool IsConfigured() const { return !Config.Id.IsNone(); }

	/** The state the station is in or moving to. */
	bool IsShut() const { return bShut; }

	/** 0 = fully open, 1 = fully shut, from the synced server clock. */
	float GetShutAlpha() const;

	bool IsMoving() const;

	ASGCharacter* GetHolder() const { return Holder; }

	/** 0..1 through the current hold; 0 when nobody is holding. */
	float GetHoldAlpha() const;

	/** Close enough to a chain; with bCheckFacing, also looking towards it (needed to start a hold, not to keep one). */
	bool IsInReach(const ASGCharacter* Character, bool bCheckFacing = true) const;

	/** What stops a hold now for everyone, ignoring reach. A player's own wait after letting go is on their character. */
	ESGStationBlock GetBlock() const;

	/** The chain nearest to a point, for sound and for the HUD marker. */
	FVector GetNearestChain(const FVector& Location) const;

	FVector GetDoorwayCenter() const { return (Config.DoorwayMin + Config.DoorwayMax) * 0.5; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The synced server clock every station time is on. */
	double GetServerTime() const;

	/** Server world time the door last started moving (identifies one movement). */
	double GetMoveStartTime() const { return MoveStartTime; }

private:
	void EndHold(bool bCompleted);
	void PushCharactersOut() const;

	UPROPERTY(Replicated)
	FSGCrewStationConfig Config;

	UPROPERTY(Replicated)
	bool bShut = false;

	/** Server world time the door last started moving towards bShut. */
	UPROPERTY(Replicated)
	double MoveStartTime = -1.0e6;

	UPROPERTY(Replicated)
	TObjectPtr<ASGCharacter> Holder;

	/** Server world time the current hold began. */
	UPROPERTY(Replicated)
	double HoldStartTime = 0.0;

	/** Server world time until which no hold can start. */
	UPROPERTY(Replicated)
	double LockedUntil = 0.0;

	// Server only.
	FVector HoldStartLocation = FVector::ZeroVector;
	bool bPushWhenSeated = false;
};
