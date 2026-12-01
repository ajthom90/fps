#include "SGShiftDirector.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGShift, Log, All);

namespace SGShiftCVars
{
	static float AutoStartSeconds = 240.f;
	static FAutoConsoleVariableRef CVarAutoStart(TEXT("sg.Shift.AutoStartSeconds"), AutoStartSeconds,
		TEXT("Respawn-mode stand-in until match rules exist: the server starts the Shift warning this many seconds after the map begins play (0 = never). Read at BeginPlay."));

	static FAutoConsoleCommandWithWorldAndArgs CmdStart(TEXT("sg.Shift.Start"),
		TEXT("Server: start the Shift warning now. Optional arg: warning seconds (default 20)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ASGShiftDirector* Director = ASGShiftDirector::Find(World);
			if (!Director || !Director->HasAuthority())
			{
				UE_LOG(LogSGShift, Warning, TEXT("sg.Shift.Start: no Shift director with authority in this world."));
				return;
			}
			Director->StartShift(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 20.f);
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdSet(TEXT("sg.Shift.Set"),
		TEXT("Server: put the map in a state immediately. Arg: calm | surge."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ASGShiftDirector* Director = ASGShiftDirector::Find(World);
			if (!Director || !Director->HasAuthority() || Args.Num() < 1)
			{
				UE_LOG(LogSGShift, Warning, TEXT("sg.Shift.Set calm|surge: needs a Shift director with authority."));
				return;
			}
			Director->SetStateImmediate(Args[0].Equals(TEXT("surge"), ESearchCase::IgnoreCase));
		}));
}

ASGShiftDirector::ASGShiftDirector()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(10.f);
	PrimaryActorTick.bCanEverTick = false;
}

ASGShiftDirector* ASGShiftDirector::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	TActorIterator<ASGShiftDirector> It(const_cast<UWorld*>(World));
	return It ? *It : nullptr;
}

void ASGShiftDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASGShiftDirector, bShiftScheduled);
	DOREPLIFETIME(ASGShiftDirector, ShiftTime);
	DOREPLIFETIME(ASGShiftDirector, WarningSeconds);
}

void ASGShiftDirector::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && SGShiftCVars::AutoStartSeconds > 0.f)
	{
		GetWorldTimerManager().SetTimer(AutoStartTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			StartShift(20.f);
		}), SGShiftCVars::AutoStartSeconds, false);
		UE_LOG(LogSGShift, Log, TEXT("Shift warning will start in %.0f s (sg.Shift.AutoStartSeconds)."), SGShiftCVars::AutoStartSeconds);
	}
}

double ASGShiftDirector::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void ASGShiftDirector::StartShift(float InWarningSeconds)
{
	if (!HasAuthority() || bShiftScheduled)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(AutoStartTimer);
	WarningSeconds = FMath::Max(0.f, InWarningSeconds);
	ShiftTime = GetServerTime() + WarningSeconds;
	bShiftScheduled = true;
	ForceNetUpdate();
	UE_LOG(LogSGShift, Log, TEXT("SHIFT warning started; T0 in %.1f s (server time %.2f)."), WarningSeconds, ShiftTime);
}

void ASGShiftDirector::SetStateImmediate(bool bSurge)
{
	if (!HasAuthority())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(AutoStartTimer);
	bShiftScheduled = bSurge;
	// Far enough in the past that every step of the sequence has finished.
	ShiftTime = bSurge ? GetServerTime() - 1000.0 : 0.0;
	ForceNetUpdate();
	UE_LOG(LogSGShift, Log, TEXT("SHIFT state set to %s."), bSurge ? TEXT("Surge") : TEXT("Calm"));
}

void ASGShiftDirector::OnRep_Shift()
{
	const TOptional<double> Since = GetSecondsSinceShift();
	UE_LOG(LogSGShift, Log, TEXT("SHIFT replicated: %s"), Since.IsSet()
		? *FString::Printf(TEXT("T0 %+.1f s from now"), -Since.GetValue()) : TEXT("Calm"));
}

TOptional<double> ASGShiftDirector::GetSecondsSinceShift() const
{
	if (!bShiftScheduled)
	{
		return {};
	}
	return GetServerTime() - ShiftTime;
}

float ASGShiftDirector::GetStepAlpha(float StepStart, float Duration) const
{
	const TOptional<double> Since = GetSecondsSinceShift();
	if (!Since.IsSet())
	{
		return 0.f;
	}
	const double Into = Since.GetValue() - StepStart;
	if (Duration <= 0.f)
	{
		return Into >= 0.0 ? 1.f : 0.f;
	}
	return static_cast<float>(FMath::Clamp(Into / Duration, 0.0, 1.0));
}
