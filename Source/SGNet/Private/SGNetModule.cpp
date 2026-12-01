#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "SGServerTickPacer.h"

#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSGNet, Log, All);

class FSGNetModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FSGServerTickPacer::Get().Register();

#if PLATFORM_MAC
		// The engine's frame limiter sleeps between server ticks. With two clients running on the
		// same Mac, a 16 ms sleep came back after 50 to 140 ms, so the server ran at about 20 Hz
		// with under 1 ms of work per frame (docs/NETCODE.md). The engine's own activity
		// (NSActivityUserInitiated) did not prevent it; a latency-critical activity, which asks
		// macOS for precise timers, does. Which policy throttled the sleeps is not pinned down.
		if (IsRunningDedicatedServer() && !FParse::Param(FCommandLine::Get(), TEXT("NoLatencyCriticalTimers")))
		{
			LatencyActivity = [[NSProcessInfo processInfo]
				beginActivityWithOptions:(NSActivityUserInitiated | NSActivityLatencyCritical)
				reason:@"Dedicated server fixed-rate tick"];
			[LatencyActivity retain];
			UE_LOG(LogSGNet, Log, TEXT("Requested latency-critical timers for the dedicated server tick."));
		}
#endif
	}

	virtual void ShutdownModule() override
	{
		FSGServerTickPacer::Get().Unregister();

#if PLATFORM_MAC
		if (LatencyActivity)
		{
			[[NSProcessInfo processInfo] endActivity:LatencyActivity];
			[LatencyActivity release];
			LatencyActivity = nil;
		}
#endif
	}

private:
#if PLATFORM_MAC
	id<NSObject> LatencyActivity = nil;
#endif
};

IMPLEMENT_GAME_MODULE(FSGNetModule, SGNet);
