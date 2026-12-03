#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SGRainActor.generated.h"

class ASGShiftDirector;
class FJsonObject;
class FJsonValue;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;

/**
 * Falling rain, drawn around the local camera: a few nested cylinders that follow the view, each
 * showing streaks from M_SG_Rain. Cosmetic and local: SGEnvironment spawns one per client from the
 * map's "environment.rain" block and never on a dedicated server, so nothing here is replicated and
 * gameplay never reads it. Every client gets the same settings from the same file.
 *
 * Rain stops under cover: a top-down height map of the map's boxes (built here, once) tells the
 * material how high the roof is over each point, and streaks are only drawn above it. The same map
 * is kept here, and a layer whose whole footprint is roofed over above the camera is not drawn at
 * all. The one open-air deck the Shift moves (the bridge) is in a second channel of the map, with
 * the distance it has dropped given to the material each frame it changes.
 */
UCLASS(NotPlaceable, Transient)
class ASGRainActor : public AActor
{
	GENERATED_BODY()

public:
	ASGRainActor();

	/** Rain: the "environment.rain" block. Boxes: the map's pieces, for the cover height map. */
	void Configure(const TSharedPtr<FJsonObject>& Rain, const TArray<TSharedPtr<FJsonValue>>& Boxes);

	virtual void Tick(float DeltaSeconds) override;

private:
	void BuildCoverMap(const TArray<TSharedPtr<FJsonValue>>& Boxes, FLinearColor& OutRect, FLinearColor& OutZ);
	/** Whether every cell within RadiusCm of the camera has fixed cover above the camera: nothing of a layer that size can be seen. */
	bool IsUnderCover(const FVector& Camera, float RadiusCm) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shells;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	/** Highest solid thing over each 25 cm cell of the map, as a texture the rain material reads. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CoverMap;

	TArray<float> LayerOpacity;
	TArray<float> LayerRadiusCm;
	TArray<bool> LayerCovered;

	/** The fixed pieces' channel of the cover map, kept for IsUnderCover: one level per cell, row by row from CoverOrigin. */
	TArray<uint8> CoverCells;
	int32 CoverWidth = 0;
	int32 CoverHeight = 0;
	FVector2D CoverOrigin = FVector2D::ZeroVector;
	/** The cell and height step the camera was in when the layers were last tested. */
	FIntVector LastCoverCell = FIntVector(MAX_int32);

	/** The moving deck (the Shift's "Bridge" group): how far it travels (cm, negative is down) and when, on the Shift's clock. */
	bool bMovingCover = false;
	float MovingOffsetCm = 0.f;
	float MovingStart = 0.f;
	float MovingDuration = 0.f;
	float AppliedMovingCm = 0.f;
	float DirectorRetrySeconds = 0.f;
	TWeakObjectPtr<ASGShiftDirector> Director;
	float Intensity = 1.f;
	float AppliedScale = -1.f;
};
