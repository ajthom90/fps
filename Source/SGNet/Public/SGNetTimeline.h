#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/WeakObjectPtr.h"
#include "SGNetTimeline.generated.h"

class UNetConnection;

/**
 * Snapshot numbering shared by server and clients (DESIGN.md 3.3).
 *
 * Server: every world tick is one numbered frame (60 Hz). Before each network flush it notes, per client
 * connection, which outgoing packet id frame N's state starts at. When a client later acks a packet,
 * the server knows the newest frame that client had received, from its own ack data and not from
 * anything the client claims.
 *
 * Client: tracks the newest frame stamp it has received and derives the render frame used to
 * interpolate remote players, a fixed number of snapshots behind.
 */
UCLASS()
class SGNET_API USGNetTimeline : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Simulation rate the frame numbers advance at. */
	static double GetTickRate();

	/** How many frames behind the newest received frame clients render remote players. */
	static double GetInterpolationFrames();

	// ---- Server ----

	/** Frame currently being simulated. Stamps written during replication carry this value. */
	int32 GetCurrentFrame() const { return CurrentFrame; }

	/** Newest frame whose simulation and network flush have finished. */
	int32 GetLastCompletedFrame() const { return CurrentFrame - 1; }

	/**
	 * Newest frame the client on this connection has acknowledged receiving, derived from the
	 * connection's packet acks. Unset if the connection is unknown or has acked nothing recent.
	 */
	TOptional<int32> GetAckedFrame(const UNetConnection* Connection) const;

	// ---- Client ----

	/** Call when a replicated frame stamp arrives. */
	void NoteReceivedFrame(int32 Frame);

	/** Newest frame stamp received, or INDEX_NONE. */
	int32 GetLatestReceivedFrame() const { return LatestReceivedFrame; }

	/**
	 * Frame (fractional) at which remote players are drawn this frame. Monotonic and always within
	 * [Latest - Interp, Latest + 1 - Interp], so the server can check it against acked frames.
	 */
	double GetRenderFrame() const;

private:
	void HandleWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);
	void HandleWorldPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);
	bool IsServerWorld() const;

	struct FPacketMark
	{
		int32 Frame = 0;
		int32 FirstPacketId = 0;
	};

	static constexpr int32 MaxPacketMarks = 128;

	int32 CurrentFrame = 0;
	TMap<TWeakObjectPtr<const UNetConnection>, TArray<FPacketMark>> PacketMarks;

	int32 LatestReceivedFrame = INDEX_NONE;
	double LatestReceivedRealTime = 0.0;
	mutable double CachedRenderFrame = -1.0;
	mutable uint64 CachedRenderFrameCounter = MAX_uint64;

	FDelegateHandle TickStartHandle;
	FDelegateHandle PostActorTickHandle;
};
