#pragma once

#include "CoreMinimal.h"

/**
 * Analytic ray tests used for both client hit prediction and server lag compensation.
 * Rewound hitboxes are never moved in the physics scene; shots are tested against stored shapes.
 */
namespace SGHitboxMath
{
	/**
	 * Ray against a sphere. Direction must be normalised. Returns the entry distance along the ray
	 * (0 when the origin is inside), or false if the ray misses within MaxDistance.
	 */
	SGNET_API bool RaySphere(const FVector& Origin, const FVector& Direction, double MaxDistance,
		const FVector& Center, double Radius, double& OutDistance);

	/**
	 * Ray against a capsule whose axis runs from SegmentA to SegmentB (the centres of the end caps).
	 * Direction must be normalised.
	 */
	SGNET_API bool RayCapsule(const FVector& Origin, const FVector& Direction, double MaxDistance,
		const FVector& SegmentA, const FVector& SegmentB, double Radius, double& OutDistance);
}
