#include "SGGameState.h"

#include "Engine/World.h"

void ASGGameState::OnRep_ReplicatedWorldTimeSecondsDouble()
{
	// The engine averages up to 250 samples (25 s at its 0.1 s update rate). A client hitch loses
	// world time (each frame counts at most MaxUndilatedFrameTime), so the true offset jumps and the
	// average then trails it by seconds: replicated doors snapped shut and animated again 2 s late.
	// Start the average again when a sample disagrees with it by more than a quarter second.
	if (const UWorld* World = GetWorld(); World && NumServerWorldTimeSecondsDeltas > 0)
	{
		const double Sample = ReplicatedWorldTimeSecondsDouble - World->GetTimeSeconds();
		if (FMath::Abs(Sample - ServerWorldTimeSecondsDelta) > 0.25)
		{
			SumServerWorldTimeSecondsDelta = 0.0;
			NumServerWorldTimeSecondsDeltas = 0;
			ServerWorldTimeSecondsDelta = 0.f;
		}
	}
	Super::OnRep_ReplicatedWorldTimeSecondsDouble();
}
