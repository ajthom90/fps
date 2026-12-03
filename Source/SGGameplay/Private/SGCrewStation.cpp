#include "SGCrewStation.h"

#include "Components/CapsuleComponent.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "SGCharacter.h"
#include "SGHitscanWeaponComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGStation, Log, All);

namespace SGStationCVars
{
	static FAutoConsoleCommandWithWorldAndArgs CmdSet(TEXT("sg.Station.Set"),
		TEXT("Server: put a crew station in a state at once. Args: <id> open|shut (e.g. sg.Station.Set south_door shut)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ASGCrewStation* Station = Args.Num() >= 2 ? ASGCrewStation::FindById(World, FName(*Args[0])) : nullptr;
			if (!Station || !Station->HasAuthority())
			{
				UE_LOG(LogSGStation, Warning, TEXT("sg.Station.Set <id> open|shut: needs a crew station with that id and authority."));
				return;
			}
			Station->SetStateImmediate(Args[1].Equals(TEXT("shut"), ESearchCase::IgnoreCase));
		}));

	/** A hold ends if the player moves this far from where it started ("takes a step away"). */
	static const float StepAwayCm = 50.f;
	/** A chain must be within this of the view direction, horizontally (cosine: 60 degrees). */
	static const float FacingCos = 0.5f;
	/** Chains hang at hand height; a player a floor above or below is not in reach. */
	static const float ReachHeightCm = 150.f;
	/**
	 * A holder whose client has sent nothing for this long has let go: a crashed or cut-off client
	 * stays connected until the network timeout (about a minute), with its use input still down. A
	 * live client frozen this long mid-hold also lets go (and must press again); the stalls seen
	 * during holds in testing were up to about 1.2 s.
	 */
	static const double SilentHolderSeconds = 2.0;
	/** The most the push out of the doorway leads a moving player's position for their latency. */
	static const double MaxPushLeadSeconds = 0.2;

	static bool IsSilent(const ASGCharacter* Character)
	{
		const APlayerController* Controller = Cast<APlayerController>(Character->GetController());
		const UNetConnection* Connection = Controller ? Controller->GetNetConnection() : nullptr;
		return Connection && FPlatformTime::Seconds() - Connection->LastReceiveRealtime > SilentHolderSeconds;
	}
}

ASGCrewStation::ASGCrewStation()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(20.f);
	PrimaryActorTick.bCanEverTick = true;
}

ASGCrewStation* ASGCrewStation::FindById(const UWorld* World, FName Id)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ASGCrewStation> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (It->Config.Id == Id)
		{
			return *It;
		}
	}
	return nullptr;
}

ASGCrewStation* ASGCrewStation::FindInReach(const ASGCharacter* Character)
{
	if (!Character || !Character->GetWorld())
	{
		return nullptr;
	}
	// A holder (or a player whose press the server has not confirmed yet) keeps their station while
	// they look around, so the HUD keeps showing the hold.
	for (TActorIterator<ASGCrewStation> It(Character->GetWorld()); It; ++It)
	{
		if ((It->GetHolder() == Character || (Character->IsUsingStation() && !It->GetHolder())) && It->IsInReach(Character, false))
		{
			return *It;
		}
	}
	for (TActorIterator<ASGCrewStation> It(Character->GetWorld()); It; ++It)
	{
		if (It->IsInReach(Character))
		{
			return *It;
		}
	}
	return nullptr;
}

void ASGCrewStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ASGCrewStation, Config, COND_InitialOnly);
	DOREPLIFETIME(ASGCrewStation, bShut);
	DOREPLIFETIME(ASGCrewStation, MoveStartTime);
	DOREPLIFETIME(ASGCrewStation, Holder);
	DOREPLIFETIME(ASGCrewStation, HoldStartTime);
	DOREPLIFETIME(ASGCrewStation, LockedUntil);
}

void ASGCrewStation::Configure(const FSGCrewStationConfig& InConfig)
{
	if (HasAuthority())
	{
		Config = InConfig;
		UE_LOG(LogSGStation, Log, TEXT("STATION %s configured: %d chains, hold %.1f s, travel %.1f s, lockout %.1f s."),
			*Config.Id.ToString(), Config.Chains.Num(), Config.HoldSeconds, Config.TravelSeconds, Config.LockoutSeconds);
	}
}

double ASGCrewStation::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

float ASGCrewStation::GetShutAlpha() const
{
	const double Into = GetServerTime() - MoveStartTime;
	// A client's clock trails the server by about the one-way latency, so a move that has just
	// arrived can start a few milliseconds in its future: that is the start of the travel. A start
	// time well in its future means a clock that has not synced yet: draw the door settled rather
	// than back where it came from.
	const float Moved = Config.TravelSeconds <= 0.f || Into < -0.25 ? 1.f : static_cast<float>(FMath::Clamp(Into / Config.TravelSeconds, 0.0, 1.0));
	return bShut ? Moved : 1.f - Moved;
}

bool ASGCrewStation::IsMoving() const
{
	const double Into = GetServerTime() - MoveStartTime;
	return Into >= 0.0 && Into < Config.TravelSeconds;
}

float ASGCrewStation::GetHoldAlpha() const
{
	if (!Holder || Config.HoldSeconds <= 0.f)
	{
		return 0.f;
	}
	return static_cast<float>(FMath::Clamp((GetServerTime() - HoldStartTime) / Config.HoldSeconds, 0.0, 1.0));
}

FVector ASGCrewStation::GetNearestChain(const FVector& Location) const
{
	FVector Best = GetDoorwayCenter();
	double BestDistance = TNumericLimits<double>::Max();
	for (const FVector& Chain : Config.Chains)
	{
		const double Distance = FVector::DistSquared(Chain, Location);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Chain;
		}
	}
	return Best;
}

bool ASGCrewStation::IsInReach(const ASGCharacter* Character, bool bCheckFacing) const
{
	if (!Character || Character->IsDead())
	{
		return false;
	}
	const FVector Location = Character->GetActorLocation();
	const FVector View = Character->GetBaseAimRotation().Vector().GetSafeNormal2D();
	for (const FVector& Chain : Config.Chains)
	{
		const FVector To = Chain - Location;
		if (FMath::Abs(To.Z) > SGStationCVars::ReachHeightCm || To.SizeSquared2D() > FMath::Square(Config.ReachCm))
		{
			continue;
		}
		// Standing right on the chain counts as facing it.
		if (!bCheckFacing || To.SizeSquared2D() < FMath::Square(30.f) || FVector::DotProduct(To.GetSafeNormal2D(), View) >= SGStationCVars::FacingCos)
		{
			return true;
		}
	}
	return false;
}

ESGStationBlock ASGCrewStation::GetBlock() const
{
	if (Holder)
	{
		return ESGStationBlock::InUse;
	}
	return GetServerTime() < LockedUntil ? ESGStationBlock::LockedOut : ESGStationBlock::None;
}

bool ASGCrewStation::TryBeginHold(ASGCharacter* Character)
{
	if (!HasAuthority() || !Character || GetBlock() != ESGStationBlock::None || !IsInReach(Character))
	{
		return false;
	}
	const double Now = GetServerTime();
	// Not while they wait out a hold they let go of, and not with a magazine half in.
	if (Now < Character->GetStationRetryTime() || Character->GetWeapon()->IsServerReloading())
	{
		return false;
	}
	Holder = Character;
	HoldStartTime = Now;
	HoldStartLocation = Character->GetActorLocation();
	Character->SetUsingStation(true);
	ForceNetUpdate();
	UE_LOG(LogSGStation, Log, TEXT("STATION %s hold started by %s (to %s)."), *Config.Id.ToString(), *GetNameSafe(Character), bShut ? TEXT("open") : TEXT("shut"));
	return true;
}

void ASGCrewStation::EndHold(bool bCompleted)
{
	ASGCharacter* Character = Holder;
	const double Now = GetServerTime();
	if (IsValid(Character))
	{
		Character->SetUsingStation(false);
	}
	Holder = nullptr;
	if (bCompleted)
	{
		bShut = !bShut;
		MoveStartTime = Now;
		LockedUntil = Now + Config.TravelSeconds + Config.LockoutSeconds;
		// The door passes through players while it comes down (the blockout turns its player
		// collision on only once it is seated); whoever is in the doorway then is moved out.
		bPushWhenSeated = bShut;
		UE_LOG(LogSGStation, Log, TEXT("STATION %s %s by %s."), *Config.Id.ToString(), bShut ? TEXT("shut") : TEXT("opened"), *GetNameSafe(Character));
	}
	else
	{
		// The player who let go waits; everyone else may take the chain at once.
		if (IsValid(Character))
		{
			Character->SetStationRetryTime(Now + Config.AbortLockoutSeconds);
		}
		UE_LOG(LogSGStation, Log, TEXT("STATION %s hold aborted by %s."), *Config.Id.ToString(), *GetNameSafe(Character));
	}
	ForceNetUpdate();
}

void ASGCrewStation::SetStateImmediate(bool bInShut)
{
	if (!HasAuthority())
	{
		return;
	}
	if (IsValid(Holder))
	{
		Holder->SetUsingStation(false);
	}
	Holder = nullptr;
	bShut = bInShut;
	// Far enough in the past that the travel has finished.
	MoveStartTime = GetServerTime() - 1000.0;
	LockedUntil = 0.0;
	bPushWhenSeated = false;
	if (bShut)
	{
		PushCharactersOut();
	}
	ForceNetUpdate();
	UE_LOG(LogSGStation, Log, TEXT("STATION %s set to %s."), *Config.Id.ToString(), bShut ? TEXT("shut") : TEXT("open"));
}

void ASGCrewStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	if (Holder)
	{
		// They may look around (TIDEWALL.md 11.2), so facing is not checked here.
		const bool bSilent = IsValid(Holder) && SGStationCVars::IsSilent(Holder);
		const bool bStillHolding = IsValid(Holder) && !Holder->IsDead() && Holder->IsInteractHeld() && !bSilent && IsInReach(Holder, false)
			&& FVector::DistSquared2D(Holder->GetActorLocation(), HoldStartLocation) <= FMath::Square(SGStationCVars::StepAwayCm);
		if (!bStillHolding)
		{
			if (bSilent)
			{
				UE_LOG(LogSGStation, Log, TEXT("STATION %s holder %s has sent nothing for %.0f s."), *Config.Id.ToString(), *GetNameSafe(Holder), SGStationCVars::SilentHolderSeconds);
			}
			EndHold(false);
		}
		else if (GetServerTime() - HoldStartTime >= Config.HoldSeconds)
		{
			EndHold(true);
		}
	}
	else if (GetBlock() == ESGStationBlock::None)
	{
		// The first player found with the input down at a chain takes it.
		for (TActorIterator<ASGCharacter> It(GetWorld()); It; ++It)
		{
			if (It->WantsStation() && TryBeginHold(*It))
			{
				break;
			}
		}
	}
	// Anyone standing in the doorway when the door seats is moved out.
	if (bPushWhenSeated && !IsMoving())
	{
		bPushWhenSeated = false;
		PushCharactersOut();
	}
}

void ASGCrewStation::PushCharactersOut() const
{
	// The door never crushes or kills: a player in the doorway goes to the side where most of
	// their capsule is (TIDEWALL.md 11.2, the Main Door rule).
	const FVector Size = Config.DoorwayMax - Config.DoorwayMin;
	const int32 Axis = Size.X < Size.Y ? 0 : 1;
	const FVector Center = GetDoorwayCenter();
	for (TActorIterator<ASGCharacter> It(GetWorld()); It; ++It)
	{
		ASGCharacter* Character = *It;
		if (Character->IsDead())
		{
			continue;
		}
		const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
		const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Location = Character->GetActorLocation();
		const FBox Blocked(Config.DoorwayMin - FVector(Radius, Radius, HalfHeight), Config.DoorwayMax + FVector(Radius, Radius, HalfHeight));
		// Where they are as they see it. A moving player's own screen is ahead of the server by about
		// their round trip by the time the push reaches them, so the server leads their position by
		// that much (0.2 s at most, so a slow connection buys little): without it a player walking
		// through at high latency was put back on the side they had already left, or was not moved at
		// all and then corrected back through the shut door.
		const APlayerState* PlayerState = Character->GetPlayerState();
		const double Lead = PlayerState ? FMath::Clamp(PlayerState->GetPingInMilliseconds() / 1000.0, 0.0, SGStationCVars::MaxPushLeadSeconds) : 0.0;
		const double Seen = Location[Axis] + Character->GetVelocity()[Axis] * Lead;
		// In the doorway now, or passing through it within the lead.
		FVector Across = Location;
		Across[Axis] = FMath::Clamp(Center[Axis], FMath::Min(Location[Axis], Seen), FMath::Max(Location[Axis], Seen));
		FVector Ahead = Location;
		Ahead[Axis] = Seen;
		if (!Blocked.IsInsideOrOn(Location) && !Blocked.IsInsideOrOn(Ahead) && !Blocked.IsInsideOrOn(Across))
		{
			continue;
		}
		const double Side = Seen >= Center[Axis] ? 1.0 : -1.0;
		const auto TargetOn = [&](double OnSide)
		{
			FVector Target = Location;
			Target[Axis] = (OnSide > 0.0 ? Config.DoorwayMax[Axis] : Config.DoorwayMin[Axis]) + OnSide * (Radius + 5.0);
			return Target;
		};
		// The side they were heading for if there is room there (the check nudges them to a free spot);
		// otherwise the other side, wherever that puts them: never left inside the door.
		if (!Character->TeleportTo(TargetOn(Side), Character->GetActorRotation(), false, false))
		{
			Character->TeleportTo(TargetOn(-Side), Character->GetActorRotation(), false, true);
		}
		UE_LOG(LogSGStation, Log, TEXT("STATION %s pushed %s out of the doorway."), *Config.Id.ToString(), *GetNameSafe(Character));
	}
}
