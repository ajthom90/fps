#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/WeakObjectPtr.h"
#include "SGLagCompensationSubsystem.generated.h"

class UNetConnection;
class USGHitboxComponent;

/** What the server knows and what the client claims about the moment a shot was fired. */
struct FSGViewTimeInput
{
	/** Newest frame the server has finished and sent. */
	int32 LastCompletedFrame = 0;

	/** Newest frame the shooter has acked, from the server's packet-ack bookkeeping. */
	TOptional<int32> AckedFrame;

	/** Server-measured round trip, used only when AckedFrame is unavailable. */
	double RoundTripSeconds = 0.0;

	/** Newest frame the client says it had received. */
	int32 ClaimedAckFrame = 0;

	/** Frame (fractional) the client says it was drawing remote players at. */
	double ClaimedRenderFrame = 0.0;

	double InterpolationFrames = 2.0;
	double TickRate = 60.0;
	double MaxRewindSeconds = 0.2;

	/** A claim further than this from the server's estimate is rejected (DESIGN.md 3.3: one tick). */
	double ToleranceFrames = 1.0;
};

enum class ESGViewTimeVerdict : uint8
{
	Accepted,
	/** Accepted, but the rewind was limited to the cap; the shooter had to lead the target. */
	AcceptedClamped,
	RejectedFutureFrame,
	RejectedAckMismatch,
	RejectedRenderMismatch,
};

struct FSGViewTimeResult
{
	ESGViewTimeVerdict Verdict = ESGViewTimeVerdict::RejectedAckMismatch;
	/** Frame to rewind hitboxes to. */
	double RewindFrame = 0.0;
	double RewindSeconds = 0.0;
	/** Render frame the server expected, for logging. */
	double ExpectedRenderFrame = 0.0;
	/** True when AckedFrame was missing and the estimate came from round-trip time. */
	bool bUsedRoundTripFallback = false;

	bool IsAccepted() const { return Verdict == ESGViewTimeVerdict::Accepted || Verdict == ESGViewTimeVerdict::AcceptedClamped; }
};

SGNET_API const TCHAR* LexToString(ESGViewTimeVerdict Verdict);

struct FSGRewindHit
{
	TWeakObjectPtr<USGHitboxComponent> Hitbox;
	double Distance = 0.0;
	FVector Location = FVector::ZeroVector;
	/** Where the struck hitbox was at the rewind time. */
	FTransform HitboxTransform;
};

/**
 * Hitbox registry (server and client) and server-side history and rewind queries (DESIGN.md 3.3).
 * Every server frame, after actors tick, it records the transform of every registered hitbox.
 * Shots are tested against the recorded shapes at the shooter's view time; nothing in the world moves.
 */
UCLASS()
class SGNET_API USGLagCompensationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void RegisterHitbox(USGHitboxComponent* Hitbox);
	void UnregisterHitbox(USGHitboxComponent* Hitbox);

	/** Pure rule: decide which frame a shot is evaluated at, or reject the claim. */
	static FSGViewTimeResult ResolveViewTime(const FSGViewTimeInput& Input);

	/** Gathers the server-side facts for this connection and calls ResolveViewTime. */
	FSGViewTimeResult ResolveShotViewTime(const UNetConnection* Connection, int32 ClaimedAckFrame, double ClaimedRenderFrame, double MaxRewindSeconds) const;

	/** Whether rewinding is on (sg.LagComp.Enabled). When off, shots test the latest frame. */
	static bool IsRewindEnabled();

	/**
	 * Nearest hitbox struck by the ray at the given (fractional) frame, ignoring hitboxes owned by
	 * IgnoreActor. World geometry is not considered: pass the distance to the first world blocker.
	 */
	TOptional<FSGRewindHit> TraceHitboxes(double Frame, const FVector& Origin, const FVector& Direction, double MaxDistance, const AActor* IgnoreActor) const;

	/** Same test against hitboxes where they are now. Clients use this to predict hits on what they draw. */
	TOptional<FSGRewindHit> TraceCurrentHitboxes(const FVector& Origin, const FVector& Direction, double MaxDistance, const AActor* IgnoreActor) const;

	/** Transform of one hitbox at a (fractional) frame, interpolated between recorded frames. */
	bool GetHitboxTransformAt(const USGHitboxComponent* Hitbox, double Frame, FTransform& OutTransform) const;

	/** Oldest and newest recorded frames, or false if nothing is recorded. */
	bool GetRecordedRange(int32& OutOldest, int32& OutNewest) const;

private:
	void HandleWorldPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);
	bool FindPose(int32 Frame, const USGHitboxComponent* Hitbox, FTransform& OutTransform) const;

	struct FPose
	{
		TWeakObjectPtr<USGHitboxComponent> Hitbox;
		FTransform Transform;
	};

	struct FFrameRecord
	{
		int32 Frame = INDEX_NONE;
		TArray<FPose> Poses;
	};

	/** About one second of history at 60 Hz; the rewind cap is 200 ms. */
	static constexpr int32 HistoryFrames = 64;

	TArray<TWeakObjectPtr<USGHitboxComponent>> Hitboxes;
	TArray<FFrameRecord> History;
	int32 NewestIndex = INDEX_NONE;

	FDelegateHandle PostActorTickHandle;
};
