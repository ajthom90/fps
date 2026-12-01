#include "SGServerFrameStats.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "SGServerTickPacer.h"
#include "SGTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGServerFrames, Log, All);

namespace SGServerFrameStatsCVars
{
	static float Interval = 5.f;
	static FAutoConsoleVariableRef CVarInterval(TEXT("sg.Server.FrameStatsInterval"), Interval,
		TEXT("Seconds between SERVERFRAMES log lines on a dedicated server (0 turns them off)."));
}

bool USGServerFrameStats::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void USGServerFrameStats::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &USGServerFrameStats::HandleWorldTickStart);
	Reset(0.0);
}

void USGServerFrameStats::Deinitialize()
{
	FWorldDelegates::OnWorldTickStart.Remove(TickStartHandle);
	Super::Deinitialize();
}

void USGServerFrameStats::Reset(double Now)
{
	WindowStart = Now;
	Frames = 0;
	SumDelta = MaxDelta = SumIdle = SumWork = MaxWork = 0.0;
	SlowFrames = 0;
}

void USGServerFrameStats::HandleWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	if (InWorld != GetWorld() || InWorld->GetNetMode() != NM_DedicatedServer || SGServerFrameStatsCVars::Interval <= 0.f)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (WindowStart == 0.0)
	{
		// The first window starts at the first tick, not at world load.
		Reset(Now);
		return;
	}

	// FApp's delta is the real time since the previous frame started. The wait is how long the frame
	// limiter (the pacer, or the engine's own, whose wait FApp reports as idle time) waited before
	// this frame started.
	const bool bPacer = FSGServerTickPacer::Get().HandledLastFrame();
	const double Delta = FApp::GetDeltaTime();
	const double Idle = bPacer ? FSGServerTickPacer::Get().GetLastWaitSeconds() : FApp::GetIdleTime();
	const double Work = FMath::Max(Delta - Idle, 0.0);
	++Frames;
	SumDelta += Delta;
	MaxDelta = FMath::Max(MaxDelta, Delta);
	SumIdle += Idle;
	SumWork += Work;
	MaxWork = FMath::Max(MaxWork, Work);
	const float LimitRate = GEngine ? GEngine->GetMaxTickRate(0.f, false) : 0.f;
	if (Delta > 1.5 / (LimitRate > 0.f ? LimitRate : SGCore::ServerTickRate))
	{
		++SlowFrames;
	}

	const double Elapsed = Now - WindowStart;
	if (Elapsed >= SGServerFrameStatsCVars::Interval && Frames > 0)
	{
		UE_LOG(LogSGServerFrames, Log,
			TEXT("SERVERFRAMES hz=%.1f target=%d maxTickRate=%.0f limiter=%s frameMs mean=%.2f max=%.2f waitMs mean=%.2f workMs mean=%.2f max=%.2f slowFrames=%d/%d"),
			Frames / Elapsed, SGCore::ServerTickRate, LimitRate, bPacer ? TEXT("pacer") : TEXT("engine"), 1000.0 * SumDelta / Frames, 1000.0 * MaxDelta,
			1000.0 * SumIdle / Frames, 1000.0 * SumWork / Frames, 1000.0 * MaxWork, SlowFrames, Frames);
		Reset(Now);
	}
}
