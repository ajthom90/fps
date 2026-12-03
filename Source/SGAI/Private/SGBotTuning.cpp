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

float SGBotMath::TrackAngle(float Current, float Desired, float DesiredDegPerSec, float DeltaTime, float SmoothingSeconds, float MaxDegPerSec, float Lead)
{
	const float Delta = FRotator::NormalizeAxis(Desired - Current);
	if (DeltaTime <= 0.f)
	{
		return Current;
	}
	const float Share = SmoothingSeconds > KINDA_SMALL_NUMBER ? 1.f - FMath::Exp(-DeltaTime / SmoothingSeconds) : 1.f;
	const float MaxStep = FMath::Max(0.f, MaxDegPerSec) * DeltaTime;
	// The view is carried along with the target by Lead of the target's own turn this frame, and
	// the approach closes what is left. With Lead 1 a view that is on a steadily crossing target stays on it.
	const float Carried = FMath::Clamp(Lead, 0.f, 1.f) * DesiredDegPerSec * DeltaTime;
	return Current + FMath::Clamp(Carried + (Delta - Carried) * Share, -MaxStep, MaxStep);
}

void SGBotMath::AngularRates(const FVector& Offset, const FVector& RelativeVelocity, float& OutYawDegPerSec, float& OutPitchDegPerSec)
{
	OutYawDegPerSec = 0.f;
	OutPitchDegPerSec = 0.f;
	const double FlatSq = Offset.X * Offset.X + Offset.Y * Offset.Y;
	const double DistSq = FlatSq + Offset.Z * Offset.Z;
	// Too close to have a direction worth leading (and straight above or below has no yaw).
	if (FlatSq < 1.0 || DistSq < 100.0)
	{
		return;
	}
	const double Flat = FMath::Sqrt(FlatSq);
	const double FlatRate = (Offset.X * RelativeVelocity.X + Offset.Y * RelativeVelocity.Y) / Flat;
	OutYawDegPerSec = float(FMath::RadiansToDegrees((Offset.X * RelativeVelocity.Y - Offset.Y * RelativeVelocity.X) / FlatSq));
	OutPitchDegPerSec = float(FMath::RadiansToDegrees((RelativeVelocity.Z * Flat - Offset.Z * FlatRate) / DistSq));
}

float SGBotMath::RecoilDebtSeconds(float RecoilControl)
{
	return 0.12f / FMath::Clamp(RecoilControl, 0.05f, 1.f);
}

bool SGBotMath::ShouldForget(bool bOutOfReach, bool bWitnessed, bool bNoticed, bool bVisible, double SecondsSinceInfo, double MemorySeconds, float Awareness, double SecondsSinceHeard)
{
	if (bOutOfReach && bWitnessed)
	{
		return true;
	}
	if (bNoticed)
	{
		return (!bVisible || bOutOfReach) && SecondsSinceInfo > MemorySeconds;
	}
	return bOutOfReach || (Awareness <= 0.f && SecondsSinceHeard > 3.0);
}

float SGBotMath::StepRecoilDebt(float Debt, float Kick, float DeltaTime, float RecoilControl, bool bFromShot)
{
	// How much of the movement becomes debt.
	float Added = 0.f;
	if (bFromShot)
	{
		Added = Kick;
	}
	else if (Debt * Kick < 0.f)
	{
		// The weapon handing kick back cancels debt, down to nothing and no further.
		Added = FMath::Abs(Kick) < FMath::Abs(Debt) ? Kick : -Debt;
	}
	// Otherwise the weapon is settling by more than the bot still owes: that is not a kick, and not
	// the bot's to pay back.
	if (DeltaTime > 0.f)
	{
		// The movement happened somewhere in the frame, so it has decayed for half of it on average.
		// Decaying it for the whole frame made the climb depend on the frame rate (about 6% less at
		// 30 frames a second than at 120).
		const float Decay = FMath::Exp(-DeltaTime / RecoilDebtSeconds(RecoilControl));
		const float Next = Debt * Decay + Added * FMath::Sqrt(Decay);
		// Cancelling never carries the debt through zero.
		return !bFromShot && Debt * Next < 0.f ? 0.f : Next;
	}
	return Debt + Added;
}

double SGBotMath::TargetScore(double DistanceCm, bool bVisible, double SecondsSinceInfo, bool bCurrentTarget, bool bJustHurtMe)
{
	double Score = DistanceCm + (bVisible ? 0.0 : 2500.0 + 300.0 * FMath::Max(0.0, SecondsSinceInfo));
	Score *= bCurrentTarget ? 0.75 : 1.0;
	Score *= bJustHurtMe ? 0.25 : 1.0;
	return Score;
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

float SGBotMath::FootstepRadius(const FSGBotTuning& Tuning, float Speed, float WalkSpeed, bool bOccluded)
{
	// Slower than three quarters of a walk (aiming, creeping) makes no sound that carries.
	if (Speed < WalkSpeed * 0.75f)
	{
		return 0.f;
	}
	return (Speed > WalkSpeed * 1.15f ? Tuning.SprintHearingCm : Tuning.FootstepHearingCm) * (bOccluded ? 0.5f : 1.f);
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
