#include "SGServerTickPacer.h"

#include "Features/IModularFeatures.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreMisc.h"
#include "Stats/ThreadIdleStats.h"

namespace SGServerTickPacerCVars
{
	// Default on for Mac, where it was measured (docs/NETCODE.md). Other server platforms keep the
	// engine limiter until measured.
	static int32 Mode = -1;
	static FAutoConsoleVariableRef CVarMode(TEXT("sg.Server.TickPacer"), Mode,
		TEXT("Dedicated server frame limiter. -1: default (on for Mac servers, off elsewhere). 0: engine limiter. 1: deadline pacer."));

	static float MinMarginMs = 0.5f;
	static FAutoConsoleVariableRef CVarMinMargin(TEXT("sg.Server.TickPacerMinMarginMs"), MinMarginMs,
		TEXT("Smallest time before a deadline at which the pacer stops sleeping and yields instead."));
}

FSGServerTickPacer& FSGServerTickPacer::Get()
{
	static FSGServerTickPacer Pacer;
	return Pacer;
}

bool FSGServerTickPacer::IsActive()
{
	if (!IsRunningDedicatedServer())
	{
		return false;
	}
	const int32 Mode = SGServerTickPacerCVars::Mode;
	return Mode < 0 ? PLATFORM_MAC != 0 : Mode != 0;
}

void FSGServerTickPacer::Register()
{
	if (!bRegistered)
	{
		IModularFeatures::Get().RegisterModularFeature(GetModularFeatureName(), this);
		bRegistered = true;
	}
}

void FSGServerTickPacer::Unregister()
{
	if (bRegistered)
	{
		IModularFeatures::Get().UnregisterModularFeature(GetModularFeatureName(), this);
		bRegistered = false;
	}
}

bool FSGServerTickPacer::HandleMaxTickRate(float DesiredMaxTickRate)
{
	if (!bEnabled || DesiredMaxTickRate <= 0.f || !IsActive())
	{
		NextDeadline = 0.0;
		LastWaitSeconds = 0.0;
		bHandledLastFrame = false;
		return false;
	}

	const double Period = 1.0 / DesiredMaxTickRate;
	const double Start = FPlatformTime::Seconds();
	if (DesiredMaxTickRate != LastRate || NextDeadline == 0.0)
	{
		// Start a schedule whose first deadline is now: the engine may not refresh its clock after a
		// wait it did not ask for (its own wait time can be 0 on this frame).
		LastRate = DesiredMaxTickRate;
		NextDeadline = Start - Period;
	}

	NextDeadline += Period;
	if (NextDeadline < Start - Period)
	{
		// More than a period behind (a long frame or a stall): start a new schedule rather than
		// running several short frames back to back. Up to a period behind, the schedule is kept,
		// so the next frame starts at once and is short.
		NextDeadline = Start;
	}

	// Count the wait as game-thread idle time, as the engine's own limiter does.
	UE::Stats::FThreadIdleStats::FScopeIdle IdleScope;

	constexpr double MaxMargin = 0.004;
	const double Margin = FMath::Clamp(OversleepEstimate * 1.5 + 0.0002,
		SGServerTickPacerCVars::MinMarginMs / 1000.0, MaxMargin);
	double Now = Start;
	const double SleepFor = NextDeadline - Now - Margin;
	if (SleepFor > 0.0)
	{
		FPlatformProcess::SleepNoStats(static_cast<float>(SleepFor));
		Now = FPlatformTime::Seconds();
		// Clamped so one long stall (a debugger, a suspended process) can't pin the margin, and with
		// it the yield loop, at the cap for many frames.
		const double Oversleep = FMath::Clamp((Now - Start) - SleepFor, 0.0, MaxMargin);
		OversleepEstimate = FMath::Lerp(OversleepEstimate, Oversleep, Oversleep > OversleepEstimate ? 0.25 : 0.05);
	}
	while (Now < NextDeadline)
	{
		FPlatformProcess::SleepNoStats(0.f);
		Now = FPlatformTime::Seconds();
	}

	LastWaitSeconds = Now - Start;
	bHandledLastFrame = true;
	return true;
}
