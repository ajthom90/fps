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
	/** Rounds that hit anyone. */
	int32 Hits = 0;
	/** Of those, rounds that hit a bot on its own team (there is no friendly-fire rule yet). */
	int32 FriendlyHits = 0;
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
class SGAI_API ASGBotController : public AAIController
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
	/** The bot killed an enemy (USGBotSubsystem counts them; kills of its own side do not score). */
	void AddKill() { ++Score.Kills; }
	void AddFriendlyHit() { ++Score.FriendlyHits; }
	/** The bot killed Victim: it knows that one is dead. */
	void NoteKilled(const ASGCharacter* Victim);
	/** The colour the debug overlay uses for the bot's current state. */
	FColor GetDebugColor() const;

	virtual void Tick(float DeltaSeconds) override;
	/** A bot outlives a pawn that is destroyed under it (out of the world, say) and asks for a new one. */
	virtual void PawnPendingDestroy(APawn* InPawn) override;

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
		/**
		 * What the bot calls this entry. The entry can outlive the character (killed out of the bot's
		 * sight, it is still believed to be where it was), so the target is kept by Id, not by pointer.
		 */
		int32 Id = 0;
		FString Name;
		/** The bot killed this one itself, so it knows without having seen it. */
		bool bKnownDead = false;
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
		/** When this enemy last took health off the bot: whoever is hurting it comes first. */
		double LastHurtMeTime = -1e9;
		/** Footsteps and reports place an unseen enemy only now and then, not continuously. */
		double LastStepHeardTime = -1e9;
		double LastShotFixTime = -1e9;
	};

	enum class ECoverPhase : uint8 { Moving, Holding, PeekOut, Peeking, PeekBack };

	// ---- Senses ----
	void TickSenses();
	/** Every frame: an enemy in sight is where it is now, not where the last sense tick left it. */
	void RefreshVisible();
	/**
	 * A guess at where someone is from a sound or a hit: their capsule centre, off by up to ErrorCm
	 * each way, moved onto the nearest floor the navmesh knows so the bot can go and look.
	 */
	FVector EstimateOnNav(const FVector& Centre, double ErrorCm) const;
	bool IsHostile(const ASGCharacter* Other) const;
	bool HasLineOfSight(const FVector& From, const FVector& To) const;
	FKnown& Know(ASGCharacter* Who);
	FKnown* FindKnown(const ASGCharacter* Who);
	/** What the bot believes about its current target, or null. */
	FKnown* FindTarget();
	const FKnown* FindTarget() const;
	FKnown* SelectTarget();
	void HandleShotNoise(const FSGShotNoise& Noise);
	void HandleDamaged(AActor* Victim, float Amount, AController* DamageInstigator);
	void HandleDeath(AActor* Victim, AController* Killer);
	/** The bot is being shot at by someone whose capsule centre is at about this place. */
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
	void SetCoverPhase(ECoverPhase NewPhase);
	bool WantsCover() const;
	/** Finds cover from the current target, no further away than MaxRadiusCm, and starts moving to it. */
	bool TryEnterCover(const TCHAR* Why, float MaxRadiusCm);
	bool FindCover(const FVector& ThreatEye, float MaxRadiusCm, FVector& OutCover, FVector& OutPeek, bool& bOutHasPeek) const;
	void BeginSearch(const FVector& Around);
	/** No route to Goal: look at it, then search around the nearest place the bot can get to. */
	void GiveUpRoute(const FVector& Goal);
	void RestartAfterLostPawn();

	// ---- Movement ----
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& OutPoints, bool& bOutPartial) const;
	bool ProjectToNav(const FVector& Point, FVector& OutPoint, const FVector& Extent) const;
	/** Starts following a navmesh path to Goal (a floor or capsule-centre point). False when there is no path. */
	bool MoveToPoint(const FVector& Goal, bool bSprint, bool bAllowPartial = false);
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
	int32 TargetId = 0;
	int32 NextKnownId = 1;
	double NextSenseTime = 0.0;
	double LastSenseTime = 0.0;
	TArray<TWeakObjectPtr<ASGCharacter>> Friends;
	TArray<TWeakObjectPtr<ASGCharacter>> Others;
	bool bHasSound = false;
	FVector SoundLocation = FVector::ZeroVector;
	double SoundTime = 0.0;
	double LastUnderFireTime = -1e9;
	double LastDamageTime = -1e9;

	// Decisions
	ESGBotState State = ESGBotState::Patrol;
	double StateTime = 0.0;
	double LastCombatTime = -1e9;
	double NextRepathTime = 0.0;
	/** Investigate and Hunt change where they are going at most twice a second. */
	double NextGoalChangeTime = 0.0;
	double WaitUntil = 0.0;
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
	/** Somewhere the bot could not get to: it looks that way before searching. */
	FVector FacePoint = FVector::ZeroVector;
	double FaceUntil = 0.0;
	/** Where the search is centred. A sound from about there is looked at, not walked to again. */
	FVector SearchAround = FVector::ZeroVector;
	FVector LookSound = FVector::ZeroVector;
	double LookSoundUntil = 0.0;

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
	/**
	 * The weapon's kick the bot has not pulled back yet, degrees (X pitch, Y yaw). The aim loop steers
	 * the view without it, so recoil shows as climb that the bot's RecoilControl works off over time.
	 */
	FVector2D RecoilDebt = FVector2D::ZeroVector;
	/** The view as this controller last set it; what it has moved by since is the weapon's doing. */
	FRotator LastSetView = FRotator::ZeroRotator;
	bool bHasLastSetView = false;
	/** The weapon's shot count when the aim last looked, and when it last went up: view movement soon after a shot is its kick. */
	int32 AimSeenShots = 0;
	double LastShotSeenTime = -1e9;

	// Trigger
	bool bFiring = false;
	int32 BurstShotsLeft = 0;
	int32 BurstStartShots = 0;
	int32 BurstStartHits = 0;
	double NextBurstTime = 0.0;
	double OffTargetSince = -1.0;
	/** Highest climb during the current burst, for the burst log. */
	float BurstPeakClimb = 0.f;
	/** For the burst log: the second after a burst, in which the weapon's recovery must not pull the view under the target. */
	double AfterBurstUntil = 0.0;
	int32 AfterBurstShots = 0;
	float AfterBurstMinDebt = 0.f;
	float AfterBurstMinPitchOff = 0.f;
	void LogAfterBurst();
	FTimerHandle LostPawnTimer;

	// Shots and hits from finished lives (the current life's are read from the weapon), kills and deaths in all.
	FSGBotScore Score;
};
