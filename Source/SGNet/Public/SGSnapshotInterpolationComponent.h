#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SGSnapshotInterpolationComponent.generated.h"

/**
 * Draws a remote (simulated proxy) actor at the timeline's render frame by interpolating between
 * received snapshots, each tagged with the server frame it was taken on (DESIGN.md 3.3: clients
 * interpolate 2 snapshots behind). Because the delay is a fixed number of frames, the server knows
 * exactly what the shooter saw and can rewind to it.
 *
 * The owner feeds snapshots with AddSnapshot and must stop any other movement of simulated proxies
 * (for a Character: skip Super::PostNetReceiveLocationAndRotation and disable movement ticking).
 */
UCLASS(ClassGroup = (Stormglass), meta = (BlueprintSpawnableComponent))
class SGNET_API USGSnapshotInterpolationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USGSnapshotInterpolationComponent();

	/** Whether simulated proxies should use snapshot interpolation (sg.Net.SnapshotInterpolation). */
	static bool IsEnabled();

	void AddSnapshot(int32 Frame, const FVector& Location, const FRotator& Rotation);

	/** Render frame used on the last update, or -1. */
	double GetLastRenderFrame() const { return LastRenderFrame; }

	/** Number of frames the actor was held at its newest snapshot because newer data was late. */
	int32 GetStarvedFrames() const { return StarvedFrames; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FSnapshot
	{
		int32 Frame = 0;
		FVector Location = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
	};

	static constexpr int32 MaxSnapshots = 32;
	TArray<FSnapshot> Snapshots;
	double LastRenderFrame = -1.0;
	int32 StarvedFrames = 0;
};
