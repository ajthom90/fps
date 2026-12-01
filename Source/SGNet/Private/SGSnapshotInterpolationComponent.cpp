#include "SGSnapshotInterpolationComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "SGNetTimeline.h"

namespace SGInterpCVars
{
	static int32 Enabled = 1;
	static FAutoConsoleVariableRef CVarEnabled(TEXT("sg.Net.SnapshotInterpolation"), Enabled,
		TEXT("1: draw remote players by fixed-delay snapshot interpolation. 0: engine default smoothing. Read when a player spawns."));
}

USGSnapshotInterpolationComponent::USGSnapshotInterpolationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// Place the actor before anything that reads its position this frame (hit prediction, camera).
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(false);
}

bool USGSnapshotInterpolationComponent::IsEnabled()
{
	return SGInterpCVars::Enabled != 0;
}

void USGSnapshotInterpolationComponent::AddSnapshot(int32 Frame, const FVector& Location, const FRotator& Rotation)
{
	if (!Snapshots.IsEmpty() && Frame <= Snapshots.Last().Frame)
	{
		return;
	}
	Snapshots.Add({ Frame, Location, Rotation.Quaternion() });
	if (Snapshots.Num() > MaxSnapshots)
	{
		Snapshots.RemoveAt(0, Snapshots.Num() - MaxSnapshots, EAllowShrinking::No);
	}
	if (!IsComponentTickEnabled())
	{
		SetComponentTickEnabled(true);
	}
}

void USGSnapshotInterpolationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>();
	AActor* Owner = GetOwner();
	if (!Timeline || !Owner || Snapshots.IsEmpty())
	{
		return;
	}

	const double RenderFrame = Timeline->GetRenderFrame();
	LastRenderFrame = RenderFrame;

	FVector Location;
	FQuat Rotation;
	if (RenderFrame >= Snapshots.Last().Frame)
	{
		// No newer data yet: hold rather than extrapolate, so what is drawn is always a real server state.
		Location = Snapshots.Last().Location;
		Rotation = Snapshots.Last().Rotation;
		if (RenderFrame > Snapshots.Last().Frame)
		{
			++StarvedFrames;
		}
	}
	else if (RenderFrame < Snapshots[0].Frame)
	{
		// The actor did not exist yet at the render frame (just spawned or respawned). Keep it hidden
		// until then; drawing it early would let players shoot at a spot the server never had it.
		Owner->SetActorHiddenInGame(true);
		return;
	}
	else
	{
		int32 Upper = 1;
		while (Snapshots[Upper].Frame < RenderFrame)
		{
			++Upper;
		}
		const FSnapshot& A = Snapshots[Upper - 1];
		const FSnapshot& B = Snapshots[Upper];
		const double Alpha = (RenderFrame - A.Frame) / double(B.Frame - A.Frame);
		Location = FMath::Lerp(A.Location, B.Location, Alpha);
		Rotation = FQuat::Slerp(A.Rotation, B.Rotation, Alpha);
	}

	Owner->SetActorHiddenInGame(false);
	Owner->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
}
