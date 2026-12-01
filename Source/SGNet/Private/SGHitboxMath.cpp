#include "SGHitboxMath.h"

bool SGHitboxMath::RaySphere(const FVector& Origin, const FVector& Direction, double MaxDistance,
	const FVector& Center, double Radius, double& OutDistance)
{
	const FVector M = Origin - Center;
	const double B = FVector::DotProduct(M, Direction);
	const double C = M.SizeSquared() - Radius * Radius;

	// Origin outside and pointing away.
	if (C > 0.0 && B > 0.0)
	{
		return false;
	}

	const double Discriminant = B * B - C;
	if (Discriminant < 0.0)
	{
		return false;
	}

	const double T = FMath::Max(0.0, -B - FMath::Sqrt(Discriminant));
	if (T > MaxDistance)
	{
		return false;
	}
	OutDistance = T;
	return true;
}

bool SGHitboxMath::RayCapsule(const FVector& Origin, const FVector& Direction, double MaxDistance,
	const FVector& SegmentA, const FVector& SegmentB, double Radius, double& OutDistance)
{
	bool bHit = false;
	double Best = MaxDistance;

	// Cylinder body: solve |(P - A) x AB|^2 = r^2 |AB|^2 for P = O + tD, restricted to the segment.
	const FVector AB = SegmentB - SegmentA;
	const FVector AO = Origin - SegmentA;
	const double ABdotAB = AB.SizeSquared();
	if (ABdotAB > UE_KINDA_SMALL_NUMBER)
	{
		const double ABdotD = FVector::DotProduct(AB, Direction);
		const double ABdotAO = FVector::DotProduct(AB, AO);
		const double A = ABdotAB - ABdotD * ABdotD;
		const double B = ABdotAB * FVector::DotProduct(AO, Direction) - ABdotAO * ABdotD;
		const double C = ABdotAB * AO.SizeSquared() - ABdotAO * ABdotAO - Radius * Radius * ABdotAB;

		if (C <= 0.0 && ABdotAO >= 0.0 && ABdotAO <= ABdotAB)
		{
			// Origin is inside the cylinder body.
			OutDistance = 0.0;
			return true;
		}

		if (A > UE_KINDA_SMALL_NUMBER)
		{
			const double Discriminant = B * B - A * C;
			if (Discriminant >= 0.0)
			{
				const double T = (-B - FMath::Sqrt(Discriminant)) / A;
				const double Along = ABdotAO + T * ABdotD;
				if (T >= 0.0 && T <= Best && Along >= 0.0 && Along <= ABdotAB)
				{
					Best = T;
					bHit = true;
				}
			}
		}
	}

	// End caps.
	double CapDistance = 0.0;
	if (RaySphere(Origin, Direction, Best, SegmentA, Radius, CapDistance) && CapDistance <= Best)
	{
		Best = CapDistance;
		bHit = true;
	}
	if (RaySphere(Origin, Direction, Best, SegmentB, Radius, CapDistance) && CapDistance <= Best)
	{
		Best = CapDistance;
		bHit = true;
	}

	if (bHit)
	{
		OutDistance = Best;
	}
	return bHit;
}
