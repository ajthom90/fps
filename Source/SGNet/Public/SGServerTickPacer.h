#pragma once

#include "CoreMinimal.h"
#include "Performance/MaxTickRateHandlerModule.h"

/**
 * Frame limiter for the dedicated server (DESIGN.md 3.3: fixed 60 Hz).
 *
 * The engine's own limiter sleeps for (period - last frame time) and re-bases on the wake time, so
 * every late wake-up is lost for good: on macOS each 16 ms sleep came back 1 to 2 ms late and the
 * server settled at 54 to 57 Hz. This pacer waits for absolute deadlines spaced exactly one period
 * apart: it sleeps until shortly before the deadline (the margin adapts to the oversleep it
 * measures), then yields until the deadline. A server that falls more than a period behind
 * resyncs instead of bursting to catch up.
 *
 * Registered with the engine as a MaxTickRateHandler. Active only on dedicated servers; see
 * sg.Server.TickPacer.
 */
class SGNET_API FSGServerTickPacer : public IMaxTickRateHandlerModule
{
public:
	static FSGServerTickPacer& Get();

	void Register();
	void Unregister();

	/** Whether the pacer is handling the server's frame limiting. */
	static bool IsActive();

	/** Seconds the pacer waited before the current frame started. */
	double GetLastWaitSeconds() const { return LastWaitSeconds; }

	// IMaxTickRateHandlerModule
	virtual void Initialize() override {}
	virtual void SetEnabled(bool bInEnabled) override { bEnabled = bInEnabled; }
	virtual bool GetEnabled() override { return bEnabled; }
	virtual bool GetAvailable() override { return true; }
	virtual void SetFlags(uint32 InFlags) override { Flags = InFlags; }
	virtual uint32 GetFlags() override { return Flags; }
	virtual bool HandleMaxTickRate(float DesiredMaxTickRate) override;

private:
	bool bRegistered = false;
	bool bEnabled = true;
	uint32 Flags = 0;
	float LastRate = 0.f;
	double NextDeadline = 0.0;
	double OversleepEstimate = 0.001;
	double LastWaitSeconds = 0.0;
};
