#include "SGBotTuning.h"

float SGBotMath::StepAngle(float Current, float Desired, float DeltaTime, float SmoothingSeconds, float MaxDegPerSec)
{
	const float Delta = FRotator::NormalizeAxis(Desired - Current);
	if (DeltaTime <= 0.f)
	{
		return Current;
	}
	const float Share = SmoothingSeconds > KINDA_SMALL_NUMBER ? 1.f - FMath::Exp(-DeltaTime / SmoothingSeconds) : 1.f;
	const float MaxStep = FMath::Max(0.f, MaxDegPerSec) * DeltaTime;
	return Current + FMath::Clamp(Delta * Share, -MaxStep, MaxStep);
}

float SGBotMath::NoticeRate(const FSGBotTuning& Tuning, float DistanceCm, float AngleDeg, bool bTargetMoving, bool bTargetFiring, bool bAlert)
{
	const bool bClose = DistanceCm <= Tuning.CloseSenseCm;
	if (!bClose && (DistanceCm > Tuning.SightRangeCm || AngleDeg > Tuning.SightHalfAngleDeg))
	{
		return 0.f;
	}
	const float Edge = bClose ? 0.f : FMath::Clamp(AngleDeg / FMath::Max(1.f, Tuning.SightHalfAngleDeg), 0.f, 1.f);
	const float Far = FMath::Clamp(DistanceCm / FMath::Max(1.f, Tuning.SightRangeCm), 0.f, 1.f);
	// Squared: the middle of the view is all much the same, the edge falls off quickly.
	const float Slowdown = FMath::Lerp(1.f, FMath::Max(1.f, Tuning.NoticeEdgeScale), Edge * Edge) * FMath::Lerp(1.f, FMath::Max(1.f, Tuning.NoticeFarScale), Far);
	float Rate = 1.f / (FMath::Max(0.02f, Tuning.NoticeSeconds) * Slowdown);
	Rate *= bTargetMoving ? 1.3f : 1.f;
	Rate *= bTargetFiring ? 3.f : 1.f;
	Rate *= bAlert ? 2.f : 1.f;
	return Rate;
}

void SGBotMath::BurstShots(float DistanceCm, int32& OutMin, int32& OutMax)
{
	if (DistanceCm < 800.f)
	{
		OutMin = 8; OutMax = 14;
	}
	else if (DistanceCm < 2000.f)
	{
		OutMin = 4; OutMax = 8;
	}
	else if (DistanceCm < 4000.f)
	{
		OutMin = 3; OutMax = 5;
	}
	else
	{
		OutMin = 1; OutMax = 3;
	}
}

float SGBotMath::FireConeDeg(float DistanceCm)
{
	// About a body and a half wide at the target's range, never tighter than a degree: the bot
	// fires when it believes it is on target, and its aim error and the weapon's cone do the rest.
	const float BodyDeg = FMath::RadiansToDegrees(FMath::Atan2(45.f, FMath::Max(1.f, DistanceCm)));
	return FMath::Clamp(BodyDeg, 1.f, 8.f);
}

float SGBotMath::FootstepRadius(const FSGBotTuning& Tuning, float Speed, float WalkSpeed)
{
	// Slower than three quarters of a walk (aiming, creeping) makes no sound that carries.
	if (Speed < WalkSpeed * 0.75f)
	{
		return 0.f;
	}
	return Speed > WalkSpeed * 1.15f ? Tuning.SprintHearingCm : Tuning.FootstepHearingCm;
}

double SGBotMath::DistanceToSegment(const FVector& Point, const FVector& A, const FVector& B, double* OutAlong)
{
	const FVector AB = B - A;
	const double LengthSq = AB.SizeSquared();
	const double T = LengthSq > UE_SMALL_NUMBER ? FMath::Clamp(FVector::DotProduct(Point - A, AB) / LengthSq, 0.0, 1.0) : 0.0;
	if (OutAlong)
	{
		*OutAlong = T * FMath::Sqrt(LengthSq);
	}
	return FVector::Dist(Point, A + AB * T);
}
