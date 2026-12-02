#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SGRainActor.generated.h"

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
 * material how high the roof is over each point, and streaks are only drawn above it.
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

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shells;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	/** Highest solid thing over each 25 cm cell of the map, as a texture the rain material reads. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CoverMap;

	TArray<float> LayerOpacity;
	float Intensity = 1.f;
	float AppliedScale = -1.f;
};
