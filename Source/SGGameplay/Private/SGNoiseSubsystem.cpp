#include "SGNoiseSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

bool USGNoiseSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void USGNoiseSubsystem::ReportShot(AActor* Shooter, const FVector& Origin, const FVector& End)
{
	if (!OnShot.IsBound())
	{
		return;
	}
	FSGShotNoise Noise;
	Noise.Shooter = Shooter;
	Noise.Origin = Origin;
	Noise.End = End;
	OnShot.Broadcast(Noise);
}
