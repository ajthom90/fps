#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SGServerFrameStats.generated.h"

/**
 * Server tick-rate diagnostics. On a dedicated server, logs one SERVERFRAMES line every
 * sg.Server.FrameStatsInterval seconds: achieved tick rate, frame time, the frame limiter's wait
 * (FSGServerTickPacer's, or the engine limiter's FApp idle time) and the remaining work time, so a
 * run's tick rate can be read from its log.
 */
UCLASS()
class SGNET_API USGServerFrameStats : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void HandleWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);
	void Reset(double Now);

	FDelegateHandle TickStartHandle;
	double WindowStart = 0.0;
	int32 Frames = 0;
	double SumDelta = 0.0;
	double MaxDelta = 0.0;
	double SumIdle = 0.0;
	double SumWork = 0.0;
	double MaxWork = 0.0;
	int32 SlowFrames = 0;
};
