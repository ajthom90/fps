#include "SGServerTickPacer.h"

#include "Features/IModularFeatures.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreMisc.h"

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
		return false;
	}

	const double Period = 1.0 / DesiredMaxTickRate;
	const double Start = FPlatformTime::Seconds();
	if (DesiredMaxTickRate != LastRate || NextDeadline == 0.0)
	{
		LastRate = DesiredMaxTickRate;
		NextDeadline = Start;
	}

	NextDeadline += Period;
	if (NextDeadline < Start - Period)
	{
		// More than a period behind (a long frame or a stall): start a new schedule rather than
		// running several short frames back to back.
		NextDeadline = Start;
	}

	const double Margin = FMath::Clamp(OversleepEstimate * 1.5 + 0.0002,
		SGServerTickPacerCVars::MinMarginMs / 1000.0, 0.004);
	double Now = Start;
	const double SleepFor = NextDeadline - Now - Margin;
	if (SleepFor > 0.0)
	{
		FPlatformProcess::SleepNoStats(static_cast<float>(SleepFor));
		Now = FPlatformTime::Seconds();
		const double Oversleep = FMath::Max(0.0, (Now - Start) - SleepFor);
		OversleepEstimate = FMath::Lerp(OversleepEstimate, Oversleep, Oversleep > OversleepEstimate ? 0.25 : 0.05);
	}
	while (Now < NextDeadline)
	{
		FPlatformProcess::SleepNoStats(0.f);
		Now = FPlatformTime::Seconds();
	}

	LastWaitSeconds = Now - Start;
	return true;
}
