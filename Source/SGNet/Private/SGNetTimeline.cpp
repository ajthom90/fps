#include "SGNetTimeline.h"

#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "SGTypes.h"

namespace SGNetTimelineCVars
{
	static int32 SnapshotRate = SGCore::ServerTickRate;
	static FAutoConsoleVariableRef CVarSnapshotRate(TEXT("sg.Net.SnapshotRate"), SnapshotRate,
		TEXT("Snapshot send rate clients assume when sizing the interpolation delay (Hz)."));
}

bool USGNetTimeline::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void USGNetTimeline::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &USGNetTimeline::HandleWorldTickStart);
	PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &USGNetTimeline::HandleWorldPostActorTick);
}

void USGNetTimeline::Deinitialize()
{
	FWorldDelegates::OnWorldTickStart.Remove(TickStartHandle);
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	Super::Deinitialize();
}

double USGNetTimeline::GetTickRate()
{
	return SGCore::ServerTickRate;
}

double USGNetTimeline::GetInterpolationFrames()
{
	const double SnapshotRate = FMath::Clamp(SGNetTimelineCVars::SnapshotRate, 10, SGCore::ServerTickRate);
	return SGCore::InterpolationSnapshots * (GetTickRate() / SnapshotRate);
}

bool USGNetTimeline::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void USGNetTimeline::HandleWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	// The frame number advances before incoming packets are processed, so RPCs handled this tick see
	// GetLastCompletedFrame() == the last frame whose state was sent.
	if (InWorld == GetWorld() && IsServerWorld())
	{
		++CurrentFrame;
	}
}

void USGNetTimeline::HandleWorldPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	if (InWorld != GetWorld() || !IsServerWorld())
	{
		return;
	}

	const UNetDriver* NetDriver = InWorld->GetNetDriver();
	if (!NetDriver)
	{
		return;
	}

	// Runs just before this frame's network flush: every packet with an id >= OutPacketId carries
	// state from this frame or later.
	for (UNetConnection* Connection : NetDriver->ClientConnections)
	{
		if (!Connection)
		{
			continue;
		}
		TArray<FPacketMark>& Marks = PacketMarks.FindOrAdd(Connection);
		Marks.Add({ CurrentFrame, Connection->OutPacketId });
		if (Marks.Num() > MaxPacketMarks)
		{
			Marks.RemoveAt(0, Marks.Num() - MaxPacketMarks, EAllowShrinking::No);
		}
	}

	// Drop closed connections now and then.
	if ((CurrentFrame % 600) == 0)
	{
		for (auto It = PacketMarks.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}
}

TOptional<int32> USGNetTimeline::GetAckedFrame(const UNetConnection* Connection) const
{
	const TArray<FPacketMark>* Marks = Connection ? PacketMarks.Find(Connection) : nullptr;
	if (!Marks || Marks->IsEmpty())
	{
		return {};
	}

	// Newest frame whose first packet id is at or below the newest acked packet id.
	const int32 AckId = Connection->OutAckPacketId;
	for (int32 Index = Marks->Num() - 1; Index >= 0; --Index)
	{
		const FPacketMark& Mark = (*Marks)[Index];
		if (Mark.FirstPacketId <= AckId)
		{
			// The packet range for this frame may hold nothing for this client if the flush sent
			// nothing; the next mark's start bounds it either way.
			return Mark.Frame;
		}
	}
	return {};
}

void USGNetTimeline::NoteReceivedFrame(int32 Frame)
{
	if (Frame > LatestReceivedFrame)
	{
		LatestReceivedFrame = Frame;
		LatestReceivedRealTime = FPlatformTime::Seconds();
	}
}

double USGNetTimeline::GetRenderFrame() const
{
	if (CachedRenderFrameCounter == GFrameCounter)
	{
		return CachedRenderFrame;
	}
	CachedRenderFrameCounter = GFrameCounter;

	if (LatestReceivedFrame == INDEX_NONE)
	{
		CachedRenderFrame = -1.0;
		return CachedRenderFrame;
	}

	// Advance smoothly between packets but never more than one frame past the newest stamp, so the
	// claim a shot carries stays within one tick of what the server knows was acked.
	const double SinceReceived = (FPlatformTime::Seconds() - LatestReceivedRealTime) * GetTickRate();
	const double Candidate = LatestReceivedFrame + FMath::Clamp(SinceReceived, 0.0, 1.0) - GetInterpolationFrames();
	CachedRenderFrame = FMath::Max(CachedRenderFrame, Candidate);
	return CachedRenderFrame;
}
