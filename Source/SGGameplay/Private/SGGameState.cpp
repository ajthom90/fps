#include "SGGameState.h"

#include "Engine/World.h"
#include "Misc/App.h"

void ASGGameState::OnRep_ReplicatedWorldTimeSecondsDouble()
{
	// The engine averages up to 250 samples (25 s at its 0.1 s update rate). A client hitch loses
	// world time (each frame counts at most MaxUndilatedFrameTime), so the true offset jumps up and
	// the average then trails it by seconds: replicated doors snapped shut and animated again 2 s
	// late. Taken in an ordinary frame, a sample comes out low by arriving late (it is stale) but
	// not high, so a high sample restarts the average at once; low ones must agree for half a
	// second (five samples).
	// Packets are handled before this frame's time is added to the world clock, so a sample taken in
	// a long frame reads high by the frame's length: it must not restart the average (it still goes
	// into it, as in the stock code, so a client that is slow all the time keeps its clock).
	const bool bLongFrame = FApp::GetDeltaTime() > 0.1;
	if (const UWorld* World = GetWorld(); World && NumServerWorldTimeSecondsDeltas > 0 && !bLongFrame)
	{
		const double Error = ReplicatedWorldTimeSecondsDouble - World->GetTimeSeconds() - ServerWorldTimeSecondsDelta;
		LowSamples = Error < -0.1 ? LowSamples + 1 : 0;
		if (Error > 0.1 || LowSamples >= 5)
		{
			SumServerWorldTimeSecondsDelta = 0.0;
			NumServerWorldTimeSecondsDeltas = 0;
			ServerWorldTimeSecondsDelta = 0.f;
			LowSamples = 0;
		}
	}
	Super::OnRep_ReplicatedWorldTimeSecondsDouble();
}
