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
	UPROPERTY() float SightHalfAngleDeg = 85.f;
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
	/** Size of the wandering aim error once settled on a still target. */
	UPROPERTY() float AimErrorDeg = 0.8f;
	/** The error starts this many times larger on a new target and settles over AimSettleSeconds. */
	UPROPERTY() float AimErrorFirstScale = 2.5f;
	UPROPERTY() float AimSettleSeconds = 0.7f;
	/** Extra error per 100 cm/s of the target's sideways speed, and while the bot itself moves. */
	UPROPERTY() float AimErrorPerTargetSpeed = 0.12f;
	UPROPERTY() float AimErrorMovingScale = 1.4f;
	/** Being hit throws the aim off by this much, decaying over about half a second. */
	UPROPERTY() float FlinchDeg = 2.f;
	/** Share of the weapon's climb the bot anticipates during a burst (the rest shows as drift). */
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
	SGGAMEPLAY_API float StepAngle(float Current, float Desired, float DeltaTime, float SmoothingSeconds, float MaxDegPerSec);

	/**
	 * Awareness gained per second (1 = noticed) for a target in view. Slower toward the edge of
	 * vision and with distance; faster when the target moves or fires, or the bot is already alert.
	 * Zero outside the view cone or sight range, unless within CloseSenseCm.
	 */
	SGGAMEPLAY_API float NoticeRate(const FSGBotTuning& Tuning, float DistanceCm, float AngleDeg, bool bTargetMoving, bool bTargetFiring, bool bAlert);

	/** Rounds per burst by range: long bursts up close, taps at distance. */
	SGGAMEPLAY_API void BurstShots(float DistanceCm, int32& OutMin, int32& OutMax);

	/** The bot only pulls the trigger when its view is within this angle of where it means to hit. */
	SGGAMEPLAY_API float FireConeDeg(float DistanceCm);

	/** How far away a character moving at Speed can be heard (0 = silent). */
	SGGAMEPLAY_API float FootstepRadius(const FSGBotTuning& Tuning, float Speed, float WalkSpeed);

	/** Distance from Point to the segment A-B. OutAlong (optional) is how far along the segment the nearest point is. */
	SGGAMEPLAY_API double DistanceToSegment(const FVector& Point, const FVector& A, const FVector& B, double* OutAlong = nullptr);
}
