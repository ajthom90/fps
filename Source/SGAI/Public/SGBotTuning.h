#pragma once

#include "CoreMinimal.h"
#include "SGBotTuning.generated.h"

/**
 * How good one bot is, loaded from Content/Data/Tuning/Bots/<Profile>.json (docs/BOTS.md). A bot
 * plays by the players' rules: same weapon, spread, recoil and health, and it only knows what it
 * has seen or heard. Difficulty comes from these numbers, never from extra damage or health.
 * Distances are cm, angles degrees, times seconds.
 */
USTRUCT()
struct FSGBotTuning
{
	GENERATED_BODY()

	// ---- Senses ----

	UPROPERTY() float SightRangeCm = 9000.f;
	/** Half of the field of view the bot can notice things in. */
	UPROPERTY() float SightHalfAngleDeg = 60.f;
	/** Anyone this close is noticed whichever way the bot faces, if nothing is between them. */
	UPROPERTY() float CloseSenseCm = 220.f;
	/** Time to notice someone standing in plain view, close and straight ahead. */
	UPROPERTY() float NoticeSeconds = 0.3f;
	/** Noticing takes this many times longer at the edge of vision, and at the limit of sight range. */
	UPROPERTY() float NoticeEdgeScale = 3.f;
	UPROPERTY() float NoticeFarScale = 2.5f;
	/** After noticing (or hearing) something, the delay before the bot acts on it. */
	UPROPERTY() float ReactionSeconds = 0.28f;
	/** How long someone out of sight is remembered. */
	UPROPERTY() float MemorySeconds = 12.f;

	UPROPERTY() float GunshotHearingCm = 7000.f;
	UPROPERTY() float FootstepHearingCm = 1300.f;
	UPROPERTY() float SprintHearingCm = 2200.f;
	/** A round passing this close tells the bot it is being shot at, and roughly from where. */
	UPROPERTY() float NearMissCm = 250.f;

	// ---- Aim ----

	/** The view closes on its target with this time constant, and never turns faster than the cap. */
	UPROPERTY() float AimSmoothingSeconds = 0.11f;
	UPROPERTY() float TurnSpeedDegPerSec = 400.f;
	/**
	 * Share of a visible target's angular speed the view anticipates (0 chases it with the whole lag,
	 * 1 follows it exactly). The view trails a crossing target by about
	 * (1 - TrackingLead) x its speed x AimSmoothingSeconds.
	 */
	UPROPERTY() float TrackingLead = 0.7f;
	/** Size of the wandering aim error once settled on a still target. */
	UPROPERTY() float AimErrorDeg = 1.1f;
	/** The error starts this many times larger on a new target and settles over AimSettleSeconds. */
	UPROPERTY() float AimErrorFirstScale = 2.5f;
	UPROPERTY() float AimSettleSeconds = 0.7f;
	/** Extra error per 100 cm/s of the target's sideways speed, and while the bot itself moves. */
	UPROPERTY() float AimErrorPerTargetSpeed = 0.12f;
	UPROPERTY() float AimErrorMovingScale = 1.4f;
	/** Being hit throws the aim off by this much, decaying over about half a second. */
	UPROPERTY() float FlinchDeg = 2.f;
	/**
	 * How quickly the bot pulls the weapon's kick back out of its view: the kick it has not yet
	 * countered decays with a time constant of 0.12 / RecoilControl seconds, so sustained fire
	 * climbs by about the weapon's kick per second times that.
	 */
	UPROPERTY() float RecoilControl = 0.5f;
	/** Chance of going for the head, decided per fight, when the target is within HeadshotRangeCm. */
	UPROPERTY() float HeadshotChance = 0.15f;
	UPROPERTY() float HeadshotRangeCm = 1800.f;

	// ---- Shooting ----

	/** Pause between bursts, at point-blank and at long range. */
	UPROPERTY() float BurstPauseNear = 0.15f;
	UPROPERTY() float BurstPauseFar = 0.6f;
	/** Beyond this the bot aims down sights. */
	UPROPERTY() float AdsRangeCm = 1200.f;
	/** Beyond this the bot closes in rather than trading shots. */
	UPROPERTY() float PushRangeCm = 4000.f;

	// ---- Tactics ----

	/** Chance of going to cover when a fight starts (0 stands and trades, 1 always looks for cover). */
	UPROPERTY() float CoverSeeking = 0.5f;
	/** Below this share of health, being hit sends the bot to cover. */
	UPROPERTY() float CoverHealthFraction = 0.5f;
	UPROPERTY() float CoverSearchRadiusCm = 1500.f;
	/** At the start of a fight the bot only takes cover this close (the search rings inside it are at 2.5 m and 5 m): a step aside, not a run with its back turned. */
	UPROPERTY() float FightCoverRadiusCm = 600.f;
	/** Time behind cover between peeks, and time out of cover per peek (min, max). */
	UPROPERTY() float HoldSecondsMin = 0.8f;
	UPROPERTY() float HoldSecondsMax = 2.2f;
	UPROPERTY() float PeekSecondsMin = 1.0f;
	UPROPERTY() float PeekSecondsMax = 2.4f;
	/** With the target out of sight this long, the bot goes to where it last was. */
	UPROPERTY() float LostSeconds = 1.6f;
	/** Share of long patrol legs the bot sprints. */
	UPROPERTY() float PatrolSprintChance = 0.5f;
};

/** Pure rules of bot behaviour, kept apart from the controller so tests can pin them down. */
namespace SGBotMath
{
	/** No team: hostile to everyone, teammates of no one. */
	inline constexpr uint8 NoTeam = 255;

	/** Team of human players until game modes assign teams. */
	inline constexpr uint8 PlayerTeam = 0;

	inline bool AreHostile(uint8 TeamA, uint8 TeamB)
	{
		return TeamA == NoTeam || TeamB == NoTeam || TeamA != TeamB;
	}

	/**
	 * One frame of turning one view axis toward a desired angle: an exponential approach with the
	 * given time constant, capped at a top speed. Angles in degrees; takes the short way round.
	 */
	SGAI_API float StepAngle(float Current, float Desired, float DeltaTime, float SmoothingSeconds, float MaxDegPerSec);

	/**
	 * StepAngle for a target that is itself turning past at DesiredDegPerSec: the same approach plus
	 * Lead (0 to 1) of the target's own angular speed, the whole step still capped at the top speed.
	 * Against a steady crossing target the view settles (1 - Lead) x DesiredDegPerSec x SmoothingSeconds behind.
	 */
	SGAI_API float TrackAngle(float Current, float Desired, float DesiredDegPerSec, float DeltaTime, float SmoothingSeconds, float MaxDegPerSec, float Lead);

	/**
	 * How fast the direction to a point turns, in degrees per second, seen from the origin: Offset is
	 * the point relative to the viewer and RelativeVelocity its velocity relative to the viewer.
	 * Yaw and pitch as FRotator measures them (pitch up positive).
	 */
	SGAI_API void AngularRates(const FVector& Offset, const FVector& RelativeVelocity, float& OutYawDegPerSec, float& OutPitchDegPerSec);

	/** Seconds over which a bot pulls back the weapon's kick: 0.12 / RecoilControl. */
	SGAI_API float RecoilDebtSeconds(float RecoilControl);

	/**
	 * The recoil a bot has not yet countered ("debt", degrees on one view axis) after one frame:
	 * Kick is how far the weapon moved the view since the last frame, and the rest decays over
	 * RecoilDebtSeconds. bFromShot says the movement is a shot's kick; when it is not (the weapon
	 * settling back after a burst), it can cancel debt but never becomes debt the other way, or the
	 * view would sag under the target after every burst.
	 */
	SGAI_API float StepRecoilDebt(float Debt, float Kick, float DeltaTime, float RecoilControl, bool bFromShot = true);

	/**
	 * Lower is the better target. Nearest first; someone in sight beats someone remembered, more so
	 * the older the memory; the current target is kept unless another is clearly better; and whoever
	 * has just hurt the bot comes first unless something else is much closer.
	 */
	SGAI_API double TargetScore(double DistanceCm, bool bVisible, double SecondsSinceInfo, bool bCurrentTarget, bool bJustHurtMe);

	/**
	 * Awareness gained per second (1 = noticed) for a target in view. Slower toward the edge of
	 * vision and with distance; faster when the target moves or fires, or the bot is already alert.
	 * Zero outside the view cone or sight range, unless within CloseSenseCm.
	 */
	SGAI_API float NoticeRate(const FSGBotTuning& Tuning, float DistanceCm, float AngleDeg, bool bTargetMoving, bool bTargetFiring, bool bAlert);

	/** Rounds per burst by range: long bursts up close, taps at distance. */
	SGAI_API void BurstShots(float DistanceCm, int32& OutMin, int32& OutMax);

	/** The bot only pulls the trigger when its view is within this angle of where it means to hit. */
	SGAI_API float FireConeDeg(float DistanceCm);

	/** An unseen enemy is re-placed from its gunfire (reports, near misses, hits) at most this often, and from its footsteps this often. */
	inline constexpr double ShotFixSeconds = 0.5;
	inline constexpr double FootstepFixSeconds = 1.0;

	/**
	 * Whether a sound may move where the bot believes an unseen enemy is: only when the last one that
	 * did is at least MinSeconds old. Without the limit a firing or running enemy is tracked through walls.
	 */
	inline bool MayFixPosition(double SecondsSinceLastFix, double MinSeconds)
	{
		return SecondsSinceLastFix >= MinSeconds;
	}

	/**
	 * Whether a heard footstep may move where the bot believes a noticed enemy is. Not while the
	 * sighting is fresh: for LostSeconds after losing sight the bot is still fighting the place it
	 * last saw them, exactly, and a guess that is off by up to 30% of the distance must not replace that.
	 */
	inline bool MayStepsReplaceSighting(double SecondsSinceSeen, double LostSeconds)
	{
		return SecondsSinceSeen > LostSeconds;
	}

	/**
	 * Whether a bot drops what it knows about one enemy.
	 *   bOutOfReach   the enemy is dead or gone from the world, so nothing more can be sensed of it
	 *   bWitnessed    the bot saw that happen, or did it itself
	 * A bot that did not witness it goes on believing what it last knew until the memory runs out or
	 * it goes to look: it is not told. Someone noticed is remembered for MemorySeconds after the last
	 * word of them; someone only half-noticed is dropped once the awareness has faded and they have
	 * been quiet for three seconds.
	 */
	SGAI_API bool ShouldForget(bool bOutOfReach, bool bWitnessed, bool bNoticed, bool bVisible, double SecondsSinceInfo, double MemorySeconds, float Awareness, double SecondsSinceHeard);

	/** How far away a character moving at Speed can be heard (0 = silent). Half as far with a wall in between. */
	SGAI_API float FootstepRadius(const FSGBotTuning& Tuning, float Speed, float WalkSpeed, bool bOccluded = false);

	/** Distance from Point to the segment A-B. OutAlong (optional) is how far along the segment the nearest point is. */
	SGAI_API double DistanceToSegment(const FVector& Point, const FVector& A, const FVector& B, double* OutAlong = nullptr);
}
