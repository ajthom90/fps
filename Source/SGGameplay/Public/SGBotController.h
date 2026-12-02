#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "SGBotTuning.h"
#include "SGBotController.generated.h"

class ASGCharacter;
struct FSGShotNoise;

UENUM()
enum class ESGBotState : uint8
{
	/** Nothing known: walking between the map's named places, looking around. */
	Patrol,
	/** Heard something: going to look. */
	Investigate,
	/** An enemy is in sight (or was a moment ago): fighting in the open. */
	Engage,
	/** Going to, holding, or peeking from a spot the enemy cannot see. */
	Cover,
	/** The enemy is out of sight: going to where it was last seen or heard. */
	Hunt,
	/** Arrived and found nothing: checking nearby before giving up. */
	Search,
};

/** Running totals for one bot across its lives. */
struct FSGBotScore
{
	int32 Kills = 0;
	int32 Deaths = 0;
	int32 Shots = 0;
	int32 Hits = 0;
};

/**
 * A bot: a server-side controller that plays an ASGCharacter the way a player does (docs/BOTS.md).
 * It moves with the same movement input, aims by turning the same view the weapon's recoil kicks,
 * and fires through the weapon's ordinary client path, so spread, recoil, fire rate, reloads, lag
 * compensation records and damage are exactly the players'. It knows only what it has seen (a view
 * cone and line of sight, with a time to notice), heard (gunshots, footsteps, rounds passing) or
 * felt (being hit), and it aims at where it last knew an enemy to be, not at where the enemy is.
 *
 * Built for two uses: filling a multiplayer match (solo playtests, backfill) and, with a team and a
 * profile per enemy type, the campaign's human enemies (docs/CAMPAIGN.md).
 */
UCLASS()
class SGGAMEPLAY_API ASGBotController : public AAIController
{
	GENERATED_BODY()

public:
	ASGBotController();

	/** Skill profile (Content/Data/Tuning/Bots/<Profile>.json) and team. Call before the bot spawns. */
	void Configure(const FString& InProfile, uint8 InTeam);

	/** A controller's team: a bot's own, SGBotMath::PlayerTeam for humans. */
	static uint8 GetTeamOf(const AController* Controller);

	ESGBotState GetState() const { return State; }
	const FString& GetProfile() const { return Profile; }
	uint8 GetTeam() const { return GetGenericTeamId().GetId(); }
	/** Totals including the current life. */
	FSGBotScore GetScore() const;
	/** One line for logs and the debug overlay. */
	FString Describe() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	/** The engine's focus-driven turning is replaced by TickAim; this only turns the pawn to the view. */
	virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;

private:
	/** What the bot believes about one enemy. */
	struct FKnown
	{
		TWeakObjectPtr<ASGCharacter> Who;
		/** 0 to 1; at 1 the bot has noticed the enemy. */
		float Awareness = 0.f;
		bool bNoticed = false;
		double NoticedTime = 0.0;
		bool bVisible = false;
		bool bHeadVisible = false;
		bool bChestVisible = false;
		double LastSeenTime = -1e9;
		/** When the bot last learned where the enemy was, by sight, sound or being shot. */
		double LastInfoTime = -1e9;
		/** Where the bot believes the enemy is (capsule centre), and how it was moving when seen. */
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		/** When the bot last heard this enemy fire; a firing enemy is noticed sooner. */
		double LastFiredTime = -1e9;
	};

	enum class ECoverPhase : uint8 { Moving, Holding, PeekOut, Peeking, PeekBack };

	// ---- Senses ----
	void TickSenses();
	bool IsHostile(const ASGCharacter* Other) const;
	bool HasLineOfSight(const FVector& From, const FVector& To) const;
	FKnown& Know(ASGCharacter* Who);
	FKnown* FindKnown(const ASGCharacter* Who);
	FKnown* SelectTarget();
	void HandleShotNoise(const FSGShotNoise& Noise);
	void HandleDamaged(AActor* Victim, float Amount, AController* DamageInstigator);
	void HandleDeath(AActor* Victim, AController* Killer);
	/** The bot is being shot at by someone at about this place. */
	void NoteUnderFire(ASGCharacter* Shooter, const FVector& From);
	/** A sound worth looking into. */
	void NoteSound(const FVector& Where);

	// ---- Decisions ----
	void TickState(float DeltaSeconds);
	void SetState(ESGBotState NewState, const TCHAR* Why);
	void EnterCombat(FKnown& Enemy);
	void TickPatrol();
	void TickInvestigate();
	void TickEngage(float DeltaSeconds);
	void TickCover();
	void TickHunt();
	void TickSearch();
	bool WantsCover() const;
	/** Finds cover from the current target and starts moving to it. */
	bool TryEnterCover(const TCHAR* Why);
	bool FindCover(const FVector& ThreatEye, FVector& OutCover, FVector& OutPeek, bool& bOutHasPeek) const;
	void BeginSearch(const FVector& Around);

	// ---- Movement ----
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& OutPoints, bool& bOutPartial) const;
	bool ProjectToNav(const FVector& Point, FVector& OutPoint, const FVector& Extent) const;
	/** Starts following a navmesh path to Goal (a floor or capsule-centre point). False when there is no path. */
	bool MoveTo(const FVector& Goal, bool bSprint, bool bAllowPartial = false);
	void StopMove();
	void TickMove(float DeltaSeconds);
	bool IsMoving() const { return bMoveActive; }
	FVector GetFeet() const;

	// ---- Aim and trigger ----
	void TickAim(float DeltaSeconds);
	void TickTrigger();
	bool IsFriendInLineOfFire(const FVector& From, const FVector& To) const;
	void LookAt(const FVector& Point) { LookPoint = Point; bHasLookPoint = true; }

	void DrawDebug() const;

	FString Profile = TEXT("Regular");
	FSGBotTuning Tuning;
	FRandomStream Random;

	UPROPERTY(Transient)
	TObjectPtr<ASGCharacter> Bot;

	FDelegateHandle NoiseHandle;
	FDelegateHandle DamagedHandle;
	FDelegateHandle DeathHandle;

	// Senses
	TArray<FKnown> Known;
	TWeakObjectPtr<ASGCharacter> Target;
	double NextSenseTime = 0.0;
	double LastSenseTime = 0.0;
	TArray<TWeakObjectPtr<ASGCharacter>> Friends;
	TArray<TWeakObjectPtr<ASGCharacter>> Others;
	bool bHasSound = false;
	FVector SoundLocation = FVector::ZeroVector;
	double SoundTime = 0.0;
	double LastUnderFireTime = -1e9;
	double LastDamageTime = -1e9;
	double LastShotHeardTime = -1e9;

	// Decisions
	ESGBotState State = ESGBotState::Patrol;
	double StateTime = 0.0;
	double LastCombatTime = -1e9;
	double NextRepathTime = 0.0;
	double WaitUntil = 0.0;
	bool bPatrolSprint = false;
	FVector GoalLocation = FVector::ZeroVector;
	bool bGoForHead = false;

	// Cover
	ECoverPhase CoverPhase = ECoverPhase::Moving;
	FVector CoverPoint = FVector::ZeroVector;
	FVector PeekPoint = FVector::ZeroVector;
	bool bHasPeek = false;
	double CoverPhaseUntil = 0.0;
	double NextCoverSearchTime = 0.0;
	double LastCoverTime = -1e9;
	int32 BlindPeeks = 0;
	bool bSawTargetThisPeek = false;

	// Search
	TArray<FVector> SearchPoints;

	// Engage movement
	float StrafeDirection = 0.f;
	double NextStrafeChangeTime = 0.0;
	double NextStrafeCheckTime = 0.0;

	// Movement
	TArray<FVector> PathPoints;
	int32 PathIndex = 0;
	bool bMoveActive = false;
	bool bMoveSprint = false;
	bool bMoveArrived = false;
	bool bMoveFailed = false;
	FVector MoveGoal = FVector::ZeroVector;
	FVector StuckCheckLocation = FVector::ZeroVector;
	double NextStuckCheckTime = 0.0;
	int32 StuckCount = 0;

	// Aim
	bool bHasLookPoint = false;
	FVector LookPoint = FVector::ZeroVector;
	bool bAimingAtTarget = false;
	float AimErrorScale = 1.f;
	float Flinch = 0.f;
	FVector2D NoisePhase = FVector2D::ZeroVector;
	double GlanceUntil = 0.0;
	double NextGlanceTime = 0.0;
	float GlanceYaw = 0.f;
	/** Heading the bot keeps when it has nothing to look at. */
	float BaseYaw = 0.f;
	/** Where the bot is trying to point this frame (error included), and how far away that is. */
	FRotator DesiredAim = FRotator::ZeroRotator;
	float AimDistance = 0.f;

	// Trigger
	bool bFiring = false;
	int32 BurstShotsLeft = 0;
	int32 BurstStartShots = 0;
	double NextBurstTime = 0.0;
	double OffTargetSince = -1.0;
	double LastTriggerTime = -1e9;

	// Score from finished lives; the current life's shots and hits are read from the weapon.
	FSGBotScore Score;
	int32 CountedKills = 0;
};
