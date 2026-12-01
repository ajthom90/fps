#include "SGHitboxComponent.h"

#include "Engine/World.h"
#include "SGHitboxMath.h"
#include "SGLagCompensationSubsystem.h"

USGHitboxComponent::USGHitboxComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
	// Deactivated hitboxes (e.g. on a dead player) are skipped by every trace.
	bAutoActivate = true;
}

bool USGHitboxComponent::RayTestAt(const FTransform& WorldTransform, const FVector& Origin, const FVector& Direction, double MaxDistance, double& OutDistance) const
{
	const double Scale = WorldTransform.GetMaximumAxisScale();
	const double WorldRadius = Radius * Scale;
	const FVector Center = WorldTransform.GetLocation();

	if (Shape == ESGHitboxShape::Sphere)
	{
		return SGHitboxMath::RaySphere(Origin, Direction, MaxDistance, Center, WorldRadius, OutDistance);
	}

	const double SegmentHalf = FMath::Max(0.0, HalfHeight * Scale - WorldRadius);
	const FVector Axis = WorldTransform.GetUnitAxis(EAxis::Z);
	return SGHitboxMath::RayCapsule(Origin, Direction, MaxDistance, Center - Axis * SegmentHalf, Center + Axis * SegmentHalf, WorldRadius, OutDistance);
}

void USGHitboxComponent::BeginPlay()
{
	Super::BeginPlay();
	if (USGLagCompensationSubsystem* LagComp = UWorld::GetSubsystem<USGLagCompensationSubsystem>(GetWorld()))
	{
		LagComp->RegisterHitbox(this);
	}
}

void USGHitboxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USGLagCompensationSubsystem* LagComp = UWorld::GetSubsystem<USGLagCompensationSubsystem>(GetWorld()))
	{
		LagComp->UnregisterHitbox(this);
	}
	Super::EndPlay(EndPlayReason);
}
