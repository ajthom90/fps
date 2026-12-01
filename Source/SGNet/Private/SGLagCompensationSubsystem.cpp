#include "SGLagCompensationSubsystem.h"

#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "SGHitboxComponent.h"
#include "SGNetTimeline.h"

namespace SGLagCompCVars
{
	static int32 Enabled = 1;
	static FAutoConsoleVariableRef CVarEnabled(TEXT("sg.LagComp.Enabled"), Enabled,
		TEXT("1: rewind hitboxes to the shooter's view time. 0: test shots against the latest server frame (for A/B tests)."));
}

const TCHAR* LexToString(ESGViewTimeVerdict Verdict)
{
	switch (Verdict)
	{
	case ESGViewTimeVerdict::Accepted: return TEXT("Accepted");
	case ESGViewTimeVerdict::AcceptedClamped: return TEXT("AcceptedClamped");
	case ESGViewTimeVerdict::RejectedFutureFrame: return TEXT("RejectedFutureFrame");
	case ESGViewTimeVerdict::RejectedAckMismatch: return TEXT("RejectedAckMismatch");
	case ESGViewTimeVerdict::RejectedRenderMismatch: return TEXT("RejectedRenderMismatch");
	}
	return TEXT("Unknown");
}

bool USGLagCompensationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void USGLagCompensationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<USGNetTimeline>();
	Super::Initialize(Collection);
	History.SetNum(HistoryFrames);
	PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &USGLagCompensationSubsystem::HandleWorldPostActorTick);
}

void USGLagCompensationSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	Super::Deinitialize();
}

bool USGLagCompensationSubsystem::IsRewindEnabled()
{
	return SGLagCompCVars::Enabled != 0;
}

void USGLagCompensationSubsystem::RegisterHitbox(USGHitboxComponent* Hitbox)
{
	// Registered everywhere: clients use the list for hit prediction, the server also records history.
	if (Hitbox)
	{
		Hitboxes.AddUnique(Hitbox);
	}
}

void USGLagCompensationSubsystem::UnregisterHitbox(USGHitboxComponent* Hitbox)
{
	Hitboxes.Remove(Hitbox);
}

void USGLagCompensationSubsystem::HandleWorldPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	if (InWorld != GetWorld() || InWorld->GetNetMode() == NM_Client)
	{
		return;
	}
	const USGNetTimeline* Timeline = InWorld->GetSubsystem<USGNetTimeline>();
	if (!Timeline)
	{
		return;
	}

	Hitboxes.RemoveAll([](const TWeakObjectPtr<USGHitboxComponent>& Hitbox) { return !Hitbox.IsValid(); });

	NewestIndex = (NewestIndex + 1) % HistoryFrames;
	FFrameRecord& Record = History[NewestIndex];
	Record.Frame = Timeline->GetCurrentFrame();
	Record.Poses.Reset(Hitboxes.Num());
	for (const TWeakObjectPtr<USGHitboxComponent>& Hitbox : Hitboxes)
	{
		Record.Poses.Add({ Hitbox, Hitbox->GetComponentTransform() });
	}
}

bool USGLagCompensationSubsystem::GetRecordedRange(int32& OutOldest, int32& OutNewest) const
{
	if (NewestIndex == INDEX_NONE)
	{
		return false;
	}
	OutNewest = History[NewestIndex].Frame;
	OutOldest = OutNewest;
	for (const FFrameRecord& Record : History)
	{
		if (Record.Frame != INDEX_NONE)
		{
			OutOldest = FMath::Min(OutOldest, Record.Frame);
		}
	}
	return true;
}

bool USGLagCompensationSubsystem::FindPose(int32 Frame, const USGHitboxComponent* Hitbox, FTransform& OutTransform) const
{
	if (NewestIndex == INDEX_NONE)
	{
		return false;
	}
	const int32 Age = History[NewestIndex].Frame - Frame;
	if (Age < 0 || Age >= HistoryFrames)
	{
		return false;
	}
	const FFrameRecord& Record = History[(NewestIndex - Age + HistoryFrames) % HistoryFrames];
	if (Record.Frame != Frame)
	{
		return false;
	}
	for (const FPose& Pose : Record.Poses)
	{
		if (Pose.Hitbox.Get() == Hitbox)
		{
			OutTransform = Pose.Transform;
			return true;
		}
	}
	return false;
}

bool USGLagCompensationSubsystem::GetHitboxTransformAt(const USGHitboxComponent* Hitbox, double Frame, FTransform& OutTransform) const
{
	int32 Oldest = 0, Newest = 0;
	if (!Hitbox || !GetRecordedRange(Oldest, Newest))
	{
		return false;
	}
	Frame = FMath::Clamp(Frame, double(Oldest), double(Newest));

	const int32 Lower = FMath::FloorToInt32(Frame);
	const double Alpha = Frame - Lower;

	FTransform A, B;
	const bool bHasA = FindPose(Lower, Hitbox, A);
	const bool bHasB = Alpha > 0.0 && FindPose(Lower + 1, Hitbox, B);
	if (bHasA && bHasB)
	{
		OutTransform.Blend(A, B, Alpha);
		return true;
	}
	if (bHasA || bHasB)
	{
		// Spawned or despawned between the two frames: use the one we have.
		OutTransform = bHasA ? A : B;
		return true;
	}
	return false;
}

TOptional<FSGRewindHit> USGLagCompensationSubsystem::TraceCurrentHitboxes(const FVector& Origin, const FVector& Direction, double MaxDistance, const AActor* IgnoreActor) const
{
	TOptional<FSGRewindHit> Best;
	double BestDistance = MaxDistance;
	for (const TWeakObjectPtr<USGHitboxComponent>& WeakHitbox : Hitboxes)
	{
		const USGHitboxComponent* Hitbox = WeakHitbox.Get();
		// Hidden actors (e.g. not yet visible after spawning) cannot be hit on the client.
		if (!Hitbox || Hitbox->GetOwner() == IgnoreActor || !Hitbox->IsActive() || Hitbox->GetOwner()->IsHidden())
		{
			continue;
		}
		double Distance = 0.0;
		if (Hitbox->RayTest(Origin, Direction, BestDistance, Distance) && Distance <= BestDistance)
		{
			BestDistance = Distance;
			FSGRewindHit Hit;
			Hit.Hitbox = WeakHitbox;
			Hit.Distance = Distance;
			Hit.Location = Origin + Direction * Distance;
			Hit.HitboxTransform = Hitbox->GetComponentTransform();
			Best = Hit;
		}
	}
	return Best;
}

TOptional<FSGRewindHit> USGLagCompensationSubsystem::TraceHitboxes(double Frame, const FVector& Origin, const FVector& Direction, double MaxDistance, const AActor* IgnoreActor) const
{
	TOptional<FSGRewindHit> Best;
	double BestDistance = MaxDistance;

	for (const TWeakObjectPtr<USGHitboxComponent>& WeakHitbox : Hitboxes)
	{
		const USGHitboxComponent* Hitbox = WeakHitbox.Get();
		if (!Hitbox || Hitbox->GetOwner() == IgnoreActor || !Hitbox->IsActive())
		{
			continue;
		}

		FTransform Transform;
		if (!GetHitboxTransformAt(Hitbox, Frame, Transform))
		{
			continue;
		}

		double Distance = 0.0;
		if (Hitbox->RayTestAt(Transform, Origin, Direction, BestDistance, Distance) && Distance <= BestDistance)
		{
			BestDistance = Distance;
			FSGRewindHit Hit;
			Hit.Hitbox = WeakHitbox;
			Hit.Distance = Distance;
			Hit.Location = Origin + Direction * Distance;
			Hit.HitboxTransform = Transform;
			Best = Hit;
		}
	}
	return Best;
}

FSGViewTimeResult USGLagCompensationSubsystem::ResolveViewTime(const FSGViewTimeInput& Input)
{
	FSGViewTimeResult Result;

	double ServerAck = 0.0;
	double Tolerance = Input.ToleranceFrames;
	if (Input.AckedFrame.IsSet())
	{
		ServerAck = *Input.AckedFrame;
	}
	else
	{
		// No packet-ack data (e.g. right after connecting): estimate from the measured round trip,
		// which jitters, so allow a little more slack.
		Result.bUsedRoundTripFallback = true;
		ServerAck = Input.LastCompletedFrame - Input.RoundTripSeconds * Input.TickRate;
		Tolerance += 2.0;
	}

	Result.ExpectedRenderFrame = ServerAck - Input.InterpolationFrames;
	constexpr double Epsilon = 1e-3;

	if (Input.ClaimedAckFrame > Input.LastCompletedFrame || Input.ClaimedRenderFrame > Input.LastCompletedFrame)
	{
		Result.Verdict = ESGViewTimeVerdict::RejectedFutureFrame;
		return Result;
	}
	if (FMath::Abs(Input.ClaimedAckFrame - ServerAck) > Tolerance + Epsilon)
	{
		Result.Verdict = ESGViewTimeVerdict::RejectedAckMismatch;
		return Result;
	}
	if (FMath::Abs(Input.ClaimedRenderFrame - Result.ExpectedRenderFrame) > Tolerance + Epsilon)
	{
		Result.Verdict = ESGViewTimeVerdict::RejectedRenderMismatch;
		return Result;
	}

	Result.Verdict = ESGViewTimeVerdict::Accepted;
	Result.RewindFrame = Input.ClaimedRenderFrame;
	Result.RewindSeconds = (Input.LastCompletedFrame - Result.RewindFrame) / Input.TickRate;

	// Total rewind (latency + interpolation) is capped; beyond it the shooter must lead the target.
	if (Result.RewindSeconds > Input.MaxRewindSeconds)
	{
		Result.Verdict = ESGViewTimeVerdict::AcceptedClamped;
		Result.RewindSeconds = Input.MaxRewindSeconds;
		Result.RewindFrame = Input.LastCompletedFrame - Input.MaxRewindSeconds * Input.TickRate;
	}
	return Result;
}

FSGViewTimeResult USGLagCompensationSubsystem::ResolveShotViewTime(const UNetConnection* Connection, int32 ClaimedAckFrame, double ClaimedRenderFrame, double MaxRewindSeconds) const
{
	const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>();
	check(Timeline);

	FSGViewTimeInput Input;
	Input.LastCompletedFrame = Timeline->GetLastCompletedFrame();
	Input.AckedFrame = Timeline->GetAckedFrame(Connection);
	Input.RoundTripSeconds = Connection ? Connection->AvgLag : 0.0;
	Input.ClaimedAckFrame = ClaimedAckFrame;
	Input.ClaimedRenderFrame = ClaimedRenderFrame;
	Input.InterpolationFrames = USGNetTimeline::GetInterpolationFrames();
	Input.TickRate = USGNetTimeline::GetTickRate();
	Input.MaxRewindSeconds = MaxRewindSeconds;

	if (!Connection)
	{
		// Local player on a listen server or standalone: no latency, evaluate at the latest frame.
		FSGViewTimeResult Result;
		Result.Verdict = ESGViewTimeVerdict::Accepted;
		Result.RewindFrame = Input.LastCompletedFrame;
		Result.ExpectedRenderFrame = Input.LastCompletedFrame;
		return Result;
	}
	return ResolveViewTime(Input);
}
