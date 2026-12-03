#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SGNoiseSubsystem.generated.h"

class AActor;

/** One shot as something on the server could hear it. */
struct FSGShotNoise
{
	TWeakObjectPtr<AActor> Shooter;
	/** Where the report came from. */
	FVector Origin = FVector::ZeroVector;
	/** Where the round stopped; it passes everything between the two. */
	FVector End = FVector::ZeroVector;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FSGOnShotNoise, const FSGShotNoise& /*Noise*/);

/**
 * Server-side sounds for things that listen on the server: bots today, campaign enemies later
 * (docs/BOTS.md). It carries no audio. What players hear is SGAudio's business on each client; this
 * is the gameplay fact that a sound happened, so AI reacts to the same events players hear.
 * Footsteps are not reported here: listeners read them from how fast a character is moving.
 */
UCLASS()
class SGGAMEPLAY_API USGNoiseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	/** Server: a weapon fired. Does nothing when nobody is listening. */
	void ReportShot(AActor* Shooter, const FVector& Origin, const FVector& End);

	FSGOnShotNoise OnShot;
};
