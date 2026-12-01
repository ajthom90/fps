#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SGTestRangeSubsystem.generated.h"

/**
 * Builds a graybox test range at runtime on configured maps, identically on the server and every
 * client, so netcode can be tested before any map content exists (no binary assets in the repo).
 * The server also gets the player starts; clients also get lighting.
 */
UCLASS(Config = Game)
class SGGAMEPLAY_API USGTestRangeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Sun, sky and fog for runtime-built graybox maps (clients and standalone only). */
	static void SpawnGrayboxLighting(UWorld& World);

protected:
	/** Long package names of maps that get the test range, e.g. /Engine/Maps/Entry. */
	UPROPERTY(Config)
	TArray<FString> TestRangeMaps;

private:
	void SpawnBlock(UWorld& World, const FVector& Center, const FVector& SizeCm, const FRotator& Rotation = FRotator::ZeroRotator);
	void SpawnPlayerStarts(UWorld& World);

	int32 NextBlockIndex = 0;
};
