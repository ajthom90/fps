#pragma once

#include "CoreMinimal.h"

enum class ESGAudioSurface : uint8
{
	Concrete,
	Steel,
	Water,
	DeepWater,
};

/**
 * What audio needs to know about a map: which floors are steel, where the water is, and where the
 * fixed emitters (sirens, sea, turbines, the Shift's moving parts) stand. Read from
 * Content/Data/Audio/<Map>.json plus the blockout JSON it names. All distances here are cm.
 */
struct SGAUDIO_API FSGAudioMapData
{
	struct FSteelPiece
	{
		/** The solid itself. */
		FBox Bounds = FBox(ForceInit);
		/** Height of the walk surface at the low and high end (equal for a flat floor). */
		float WalkMinZ = 0.f;
		float WalkMaxZ = 0.f;
		/** Ramps: the axis the surface rises along (0 = X, 1 = Y) and whether it rises toward +axis. */
		bool bRamp = false;
		int32 RiseAxis = 0;
		bool bRisesPositive = true;
		/** Steel that nobody walks on (doors, shutters): bullet impacts only. */
		bool bImpactOnly = false;

		/** Height of the walk surface above or below a point. */
		float GetSurfaceZ(const FVector& Point) const;
	};

	/** Moving parts that share a drive (same group, close together) make one sound. */
	struct FMover
	{
		FVector CalmLocation = FVector::ZeroVector;
		FVector Offset = FVector::ZeroVector;
		float Start = 0.f;
		float Duration = 0.f;
	};

	bool bLoaded = false;

	TArray<FSteelPiece> Steel;

	TArray<FBox2D> WaterRects;
	float WaterFloorZ = 0.f;
	float WaterCalmTop = 0.f;
	float WaterSurgeTop = 0.f;
	float WaterStart = 0.f;
	float WaterDuration = 0.f;

	TArray<FMover> Movers;

	float Wind = 0.f;
	float Rain = 0.f;
	float ThunderMinSeconds = 0.f;
	float ThunderMaxSeconds = 0.f;

	bool bHasSea = false;
	FVector SeaFrom = FVector::ZeroVector;
	FVector SeaTo = FVector::ZeroVector;

	TArray<FVector> Sirens;
	TArray<FVector> Turbines;
	float TurbineSpinUpSeconds = 8.f;

	/** Floor points the sg.Audio.Demo run visits to hear a steel floor and the flooded basin. */
	TOptional<FVector> DemoSteel;
	TOptional<FVector> DemoWater;

	/** Loads Content/Data/Audio/<File>. Returns false (and logs) if it or its blockout is missing. */
	bool Load(const FString& File);

	/** Water surface height for a Shift water alpha of 0 (Calm) to 1 (Surge). */
	float GetWaterTopZ(float WaterAlpha) const { return FMath::Lerp(WaterCalmTop, WaterSurgeTop, WaterAlpha); }

	bool IsOverWater(const FVector& Point) const;

	/** Surface under a standing character's feet. WaterDepth is the wading depth there (0 when dry). */
	ESGAudioSurface GetSurfaceAtFeet(const FVector& Feet, float WaterDepth) const;

	/** Surface a bullet hit; moves the point up to the water surface if it went in. */
	ESGAudioSurface GetSurfaceAtImpact(FVector& InOutPoint, float WaterTopZ) const;

	/** Nearest point on the water surface to a listener, for the water emitters. */
	FVector GetClosestWaterPoint(const FVector& To, float WaterTopZ) const;
};
