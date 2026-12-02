#include "SGGameState.h"

#include "Engine/World.h"

void ASGGameState::OnRep_ReplicatedWorldTimeSecondsDouble()
{
	// The engine averages up to 250 samples (25 s at its 0.1 s update rate). A client hitch loses
	// world time (each frame counts at most MaxUndilatedFrameTime), so the true offset jumps up and
	// the average then trails it by seconds: replicated doors snapped shut and animated again 2 s
	// late. A sample can only come out low by arriving late (it is stale), never high, so a high
	// sample restarts the average at once; low ones must agree for half a second (five samples).
	if (const UWorld* World = GetWorld(); World && NumServerWorldTimeSecondsDeltas > 0)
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
