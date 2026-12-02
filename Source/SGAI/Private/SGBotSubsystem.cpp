#include "SGBotSubsystem.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "SGBlockoutSubsystem.h"
#include "SGBotController.h"
#include "SGCharacter.h"
#include "SGGameMode.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogSGBots);

namespace SGBotsCVars
{
	static int32 Count = 0;
	static FAutoConsoleVariableRef CVarCount(TEXT("sg.Bots.Count"), Count,
		TEXT("Server: bots to add when a map starts (set early, e.g. -dpcvars=sg.Bots.Count=4)."));
	static int32 Teams = 1;
	static FAutoConsoleVariableRef CVarTeams(TEXT("sg.Bots.Teams"), Teams,
		TEXT("Server: split the starting bots over this many teams (1: all against the players; 2: bots also fight each other; 0: free-for-all)."));
	static FString Profile = TEXT("Regular");
	static FAutoConsoleVariableRef CVarProfile(TEXT("sg.Bots.Profile"), Profile,
		TEXT("Server: skill profile for new bots, a file under Content/Data/Tuning/Bots (Recruit, Regular, Veteran). For the starting bots, a list split with / gives each team its own: Recruit/Veteran is team 1 Recruits against team 2 Veterans."));

	/** The profile for the Index-th team of starting bots (0-based): sg.Bots.Profile, or its Index-th entry when it is a list. */
	static FString ProfileForTeam(int32 Index)
	{
		TArray<FString> Names;
		Profile.ParseIntoArray(Names, TEXT("/"));
		return Names.Num() > 0 ? Names[Index % Names.Num()].TrimStartAndEnd() : Profile;
	}
	static int32 Debug = 0;
	static FAutoConsoleVariableRef CVarDebug(TEXT("sg.Bots.Debug"), Debug,
		TEXT("Listen host or standalone: draw each bot's state, route, cover and where it believes its enemies are."));
	static int32 Log = 1;
	static FAutoConsoleVariableRef CVarLog(TEXT("sg.Bots.Log"), Log,
		TEXT("Server: 1 logs every bot state change (BOT lines); 2 also logs every burst (BOTAIM lines: shots, recoil climb, how far off the aim ended)."));
	static int32 IgnoreHumans = 0;
	static FAutoConsoleVariableRef CVarIgnoreHumans(TEXT("sg.Bots.IgnoreHumans"), IgnoreHumans,
		TEXT("Server: bots treat human players as friends, for watching bots fight each other."));
	static float StatsInterval = 0.f;
	static FAutoConsoleVariableRef CVarStatsInterval(TEXT("sg.Bots.StatsInterval"), StatsInterval,
		TEXT("Server: log BOTSTATS lines every N seconds (0 = off). For unattended test runs."));

	USGBotSubsystem* Get(UWorld* World)
	{
		return World && World->GetNetMode() != NM_Client ? World->GetSubsystem<USGBotSubsystem>() : nullptr;
	}

	static FAutoConsoleCommandWithWorldAndArgs CmdAdd(TEXT("sg.Bots.Add"),
		TEXT("Server: add bots. Args: [count=1] [profile=sg.Bots.Profile] [team=1] (team 255 = free-for-all)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGBotSubsystem* Bots = Get(World))
			{
				const int32 Number = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
				const FString Name = Args.Num() > 1 ? Args[1] : ProfileForTeam(0);
				const int32 Team = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 1;
				Bots->AddBots(Number, Name, uint8(FMath::Clamp(Team, 0, 255)));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdRemove(TEXT("sg.Bots.Remove"),
		TEXT("Server: remove the newest bots. Args: [count=1 | all]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGBotSubsystem* Bots = Get(World))
			{
				const bool bAll = Args.Num() > 0 && Args[0].Equals(TEXT("all"), ESearchCase::IgnoreCase);
				Bots->RemoveBots(bAll ? -1 : (Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdStats(TEXT("sg.Bots.Stats"),
		TEXT("Server: log one BOTSTATS line per bot."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGBotSubsystem* Bots = Get(World))
			{
				Bots->LogStats();
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdWatch(TEXT("sg.Bots.Watch"),
		TEXT("Listen host or standalone: follow a bot with a chase camera. Args: [index=0 | off]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGBotSubsystem* Bots = Get(World))
			{
				const bool bOff = Args.Num() > 0 && Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase);
				Bots->Watch(bOff ? -1 : (Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0));
			}
		}));
}

bool USGBotSubsystem::IsDebugEnabled() { return SGBotsCVars::Debug != 0; }
bool USGBotSubsystem::IsLogEnabled() { return SGBotsCVars::Log != 0; }
bool USGBotSubsystem::IsBurstLogEnabled() { return SGBotsCVars::Log >= 2; }
bool USGBotSubsystem::IgnoresHumans() { return SGBotsCVars::IgnoreHumans != 0; }

bool USGBotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

TStatId USGBotSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USGBotSubsystem, STATGROUP_Tickables);
}

void USGBotSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (ASGGameMode* GameMode = InWorld.GetAuthGameMode<ASGGameMode>())
	{
		GameMode->OnPawnKilled.AddUObject(this, &USGBotSubsystem::HandlePawnKilled);
	}
	if (InWorld.GetNetMode() != NM_DedicatedServer && InWorld.GetNetMode() != NM_Client)
	{
		HudHandle = AHUD::OnHUDPostRender.AddUObject(this, &USGBotSubsystem::DrawLabels);
	}
	if (InWorld.GetNetMode() != NM_Client && SGBotsCVars::Count > 0)
	{
		// A moment later, so the map's own begin-play work (the blockout and its starts) is done
		// whichever subsystem the engine happened to start first.
		InWorld.GetTimerManager().SetTimer(StartupTimer, FTimerDelegate::CreateUObject(this, &USGBotSubsystem::AddStartupBots), 0.5f, false);
	}
}

void USGBotSubsystem::Deinitialize()
{
	AHUD::OnHUDPostRender.Remove(HudHandle);
	Super::Deinitialize();
}

void USGBotSubsystem::DrawLabels(AHUD* HUD, UCanvas* DebugCanvas)
{
#if !UE_BUILD_SHIPPING
	// On the HUD's main canvas (its own DrawText and Project), not the debug canvas this delegate
	// hands over: debug text is composited with the UI, so it is missing from frames captured without it.
	if (!IsDebugEnabled() || !HUD || HUD->GetWorld() != GetWorld())
	{
		return;
	}
	for (const TObjectPtr<ASGBotController>& Bot : Bots)
	{
		const ASGCharacter* Pawn = IsValid(Bot) ? Cast<ASGCharacter>(Bot->GetPawn()) : nullptr;
		// Not the dead: a bot stops thinking when it dies, so its label would show its last thought.
		if (!Pawn || Pawn->IsDead())
		{
			continue;
		}
		const FVector Screen = HUD->Project(Pawn->GetActorLocation() + FVector(0, 0, 120.f), false);
		if (Screen.Z > 0.f)
		{
			const FString Label = Bot->Describe();
			HUD->DrawText(Label, FLinearColor(Bot->GetDebugColor()), float(Screen.X) - 3.2f * Label.Len(), float(Screen.Y), nullptr, 1.2f);
		}
	}
#endif
}

void USGBotSubsystem::AddStartupBots()
{
	const int32 Total = SGBotsCVars::Count;
	const int32 Teams = SGBotsCVars::Teams;
	if (Teams <= 0)
	{
		AddBots(Total, SGBotsCVars::ProfileForTeam(0), SGBotMath::NoTeam);
		return;
	}
	// Team 1 first, so with one team they all oppose the players (team 0).
	for (int32 Team = 1; Team <= Teams; ++Team)
	{
		const int32 Share = Total / Teams + (Team <= Total % Teams ? 1 : 0);
		AddBots(Share, SGBotsCVars::ProfileForTeam(Team - 1), uint8(FMath::Min(Team, 254)));
	}
}

void USGBotSubsystem::HandlePawnKilled(AActor* Victim, AController* Killer)
{
	// A kill scores when the victim was an enemy: not the bot itself, and not a stray round into its own side.
	ASGBotController* Bot = Cast<ASGBotController>(Killer);
	const APawn* VictimPawn = Cast<APawn>(Victim);
	if (Bot)
	{
		// Whoever did it knows this one is dead; nobody else is told.
		Bot->NoteKilled(Cast<ASGCharacter>(Victim));
	}
	if (Bot && VictimPawn && VictimPawn->GetController() != Killer
		&& SGBotMath::AreHostile(Bot->GetTeam(), ASGBotController::GetTeamOf(VictimPawn->GetController())))
	{
		Bot->AddKill();
	}
}

int32 USGBotSubsystem::AddBots(int32 Count, const FString& Profile, uint8 Team)
{
	UWorld* World = GetWorld();
	AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
	if (!GameMode || Count <= 0)
	{
		return 0;
	}
	// Bots are what the navmesh is for; without one (a map with no navigation bounds) they still
	// fight, but only from where they stand.
	USGBlockoutSubsystem* Blockout = World->GetSubsystem<USGBlockoutSubsystem>();
	const bool bNavigation = Blockout && Blockout->EnsureNavigation();
	if (!bNavigation && !bWarnedNoNavigation)
	{
		bWarnedNoNavigation = true;
		UE_LOG(LogSGBots, Warning, TEXT("This map has no navigation bounds: bots will fight from where they spawn but not move around."));
	}

	int32 Added = 0;
	// Keep the total sane: every bot is a full player to simulate and replicate.
	const int32 Asked = Count;
	Count = FMath::Min(Count, 32 - GetBotCount());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASGBotController* Bot = World->SpawnActor<ASGBotController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (!Bot)
		{
			continue;
		}
		Bot->Configure(Profile, Team);
		Bots.Add(Bot);
		ChooseStart(Bot);
		GameMode->RestartPlayer(Bot);
		++Added;
		UE_LOG(LogSGBots, Log, TEXT("BOT added %s as %s on team %d at %s"), *GetNameSafe(Bot->GetPawn()), *Profile, int32(Team),
			Bot->GetPawn() ? *Bot->GetPawn()->GetActorLocation().ToCompactString() : TEXT("nowhere (no pawn)"));
	}
	if (Added < Asked)
	{
		UE_LOG(LogSGBots, Warning, TEXT("BOT added %d of the %d asked for: %d is the most a server runs."), Added, Asked, 32);
	}
	return Added;
}

void USGBotSubsystem::RemoveBots(int32 Count)
{
	const ASGBotController* Watched = Bots.IsValidIndex(WatchIndex) ? Bots[WatchIndex].Get() : nullptr;
	Bots.RemoveAll([](const TObjectPtr<ASGBotController>& Bot) { return !IsValid(Bot); });
	int32 Left = Count < 0 ? Bots.Num() : FMath::Min(Count, Bots.Num());
	while (Left-- > 0)
	{
		ASGBotController* Bot = Bots.Pop();
		if (Bot == Watched)
		{
			// The bot the chase camera was following is going: give the player their view back.
			Watch(-1);
			Watched = nullptr;
		}
		UE_LOG(LogSGBots, Log, TEXT("BOT removed %s"), *GetNameSafe(Bot->GetPawn()));
		if (APawn* Pawn = Bot->GetPawn())
		{
			Bot->UnPossess();
			Pawn->Destroy();
		}
		Bot->Destroy();
	}
	if (Watched)
	{
		WatchIndex = Bots.IndexOfByKey(Watched);
	}
}

int32 USGBotSubsystem::GetBotCount() const
{
	int32 Count = 0;
	for (const TObjectPtr<ASGBotController>& Bot : Bots)
	{
		Count += IsValid(Bot) ? 1 : 0;
	}
	return Count;
}

void USGBotSubsystem::LogStats() const
{
	for (const TObjectPtr<ASGBotController>& Bot : Bots)
	{
		if (IsValid(Bot))
		{
			const FSGBotScore Score = Bot->GetScore();
			UE_LOG(LogSGBots, Log, TEXT("BOTSTATS bot=%s kills=%d deaths=%d shots=%d hits=%d friendlyHits=%d at=%s %s"), *Bot->GetName(), Score.Kills, Score.Deaths, Score.Shots, Score.Hits, Score.FriendlyHits,
				Bot->GetPawn() ? *Bot->GetPawn()->GetActorLocation().ToCompactString() : TEXT("none"), *Bot->Describe());
		}
	}
}

void USGBotSubsystem::GetRoamPoints(TArray<FVector>& OutPoints) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (NamedPoints.IsEmpty())
	{
		if (const USGBlockoutSubsystem* Blockout = World->GetSubsystem<USGBlockoutSubsystem>())
		{
			Blockout->GetNamedPoints(NamedPoints);
		}
	}
	OutPoints.Append(NamedPoints);
	if (OutPoints.IsEmpty())
	{
		// A map without named places: somewhere on the navmesh, wherever that is.
		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			for (int32 Index = 0; Index < 8; ++Index)
			{
				FNavLocation Point;
				if (NavSys->GetRandomPoint(Point))
				{
					OutPoints.Add(Point.Location);
				}
			}
		}
	}
}

void USGBotSubsystem::ChooseStart(ASGBotController* Bot) const
{
	UWorld* World = GetWorld();
	if (!World || !Bot)
	{
		return;
	}
	// The same ordering the game mode uses: tagged starts sorted by tag, so index parity is the side.
	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		if (!It->PlayerStartTag.IsNone())
		{
			Starts.Add(*It);
		}
	}
	if (Starts.IsEmpty())
	{
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			Starts.Add(*It);
		}
	}
	if (Starts.IsEmpty())
	{
		return;
	}
	Starts.Sort([](const APlayerStart& A, const APlayerStart& B) { return A.PlayerStartTag.LexicalLess(B.PlayerStartTag); });

	const uint8 Team = Bot->GetTeam();
	APlayerStart* Best = nullptr;
	double BestScore = -1.0;
	for (int32 Index = 0; Index < Starts.Num(); ++Index)
	{
		if (Team != SGBotMath::NoTeam && Starts.Num() > 1 && Index % 2 != Team % 2)
		{
			continue;
		}
		// As far from enemies as this side allows, and not on top of anyone.
		const FVector Location = Starts[Index]->GetActorLocation();
		double Nearest = 1e9;
		bool bOccupied = false;
		for (TActorIterator<ASGCharacter> It(World); It; ++It)
		{
			if (It->IsDead() || *It == Bot->GetPawn())
			{
				continue;
			}
			const double Distance = FVector::Dist(It->GetActorLocation(), Location);
			bOccupied |= Distance < 150.0;
			if (SGBotMath::AreHostile(Team, ASGBotController::GetTeamOf(It->GetController())))
			{
				Nearest = FMath::Min(Nearest, Distance);
			}
		}
		// A little randomness, so a team does not file out of one door every time.
		const double StartScore = (bOccupied ? 0.0 : 1e6) + Nearest * FMath::FRandRange(0.8, 1.0);
		if (StartScore > BestScore)
		{
			BestScore = StartScore;
			Best = Starts[Index];
		}
	}
	if (Best)
	{
		Bot->StartSpot = Best;
	}
}

void USGBotSubsystem::MoveClearOfOthers(ASGCharacter* Pawn) const
{
	UWorld* World = GetWorld();
	if (!World || !Pawn)
	{
		return;
	}
	const auto IsCrowded = [World, Pawn](const FVector& At)
	{
		for (TActorIterator<ASGCharacter> It(World); It; ++It)
		{
			const FVector Apart = It->GetActorLocation() - At;
			if (*It != Pawn && !It->IsDead() && Apart.Size2D() < 100.0 && FMath::Abs(Apart.Z) < 200.0)
			{
				return true;
			}
		}
		return false;
	};
	const FVector Here = Pawn->GetActorLocation();
	if (!IsCrowded(Here))
	{
		return;
	}
	const float Radius = Pawn->GetSimpleCollisionRadius();
	const float HalfHeight = Pawn->GetSimpleCollisionHalfHeight();
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(SGBotSpawn), false, Pawn);
	for (const float Ring : { 140.f, 280.f, 420.f })
	{
		for (int32 Spoke = 0; Spoke < 8; ++Spoke)
		{
			const float Angle = UE_TWO_PI * Spoke / 8;
			const FVector At = Here + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Ring;
			// Nobody there, room to stand, nothing between here and there, and floor underneath.
			if (IsCrowded(At)
				|| World->OverlapAnyTestByObjectType(At + FVector(0, 0, 15.f), FQuat::Identity, Objects, FCollisionShape::MakeCapsule(Radius, HalfHeight - 10.f), Params)
				|| World->LineTraceTestByObjectType(Here, At, Objects, Params)
				|| !World->LineTraceTestByObjectType(At, At - FVector(0, 0, HalfHeight + 60.f), Objects, Params))
			{
				continue;
			}
			Pawn->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
			UE_LOG(LogSGBots, Log, TEXT("BOT %s moved %.0f cm off a start someone was standing on"), *GetNameSafe(Pawn), Ring);
			return;
		}
	}
}

void USGBotSubsystem::Watch(int32 Index)
{
	UWorld* World = GetWorld();
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player || !Player->IsLocalController())
	{
		UE_LOG(LogSGBots, Warning, TEXT("sg.Bots.Watch needs a local player (listen host or standalone)."));
		return;
	}
	// Any index from 0 is kept, even one no bot has yet: the starting bots arrive half a second after
	// a command line's -ExecCmds run, and TickWatch waits for the bot to exist.
	if (Index < 0)
	{
		WatchIndex = INDEX_NONE;
		Player->SetViewTarget(Player->GetPawn() ? static_cast<AActor*>(Player->GetPawn()) : Player);
		return;
	}
	WatchIndex = Index;
	WatchSince = World->GetTimeSeconds();
	bWarnedNoWatchedBot = false;
	if (!WatchCamera)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		WatchCamera = World->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (WatchCamera)
		{
			WatchCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
			WatchCamera->GetCameraComponent()->SetFieldOfView(80.f);
		}
	}
	TickWatch();
}

void USGBotSubsystem::TickWatch()
{
	UWorld* World = GetWorld();
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	const ASGBotController* Bot = Bots.IsValidIndex(WatchIndex) ? Bots[WatchIndex].Get() : nullptr;
	const APawn* Pawn = IsValid(Bot) ? Bot->GetPawn() : nullptr;
	if (World && !IsValid(Bot) && !bWarnedNoWatchedBot && World->GetTimeSeconds() - WatchSince > 3.0)
	{
		// Waiting is right for bots that are about to be added, but not for ever without a word.
		bWarnedNoWatchedBot = true;
		UE_LOG(LogSGBots, Warning, TEXT("sg.Bots.Watch %d: there is no bot %d yet (%d bots). Still waiting for one; sg.Bots.Watch off gives the view back."), WatchIndex, WatchIndex, Bots.Num());
	}
	if (!Player || !WatchCamera || !Pawn)
	{
		return;
	}
	// Over the right shoulder, pulled in when a wall is behind the bot.
	const FRotator View = Bot->GetControlRotation();
	const FVector Eye = Pawn->GetPawnViewLocation();
	const FVector Wanted = Eye - View.Vector() * 300.f + FRotationMatrix(View).GetUnitAxis(EAxis::Y) * 60.f + FVector(0, 0, 45.f);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByObjectType(Hit, Eye, Wanted, Objects, FCollisionQueryParams(SCENE_QUERY_STAT(SGBotWatch), false, Pawn));
	const FVector Location = bBlocked ? Hit.ImpactPoint + (Eye - Wanted).GetSafeNormal() * 20.f : Wanted;
	WatchCamera->SetActorLocationAndRotation(Location, View);
	if (Player->GetViewTarget() != WatchCamera)
	{
		Player->SetViewTarget(WatchCamera);
	}
}

void USGBotSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Drop bots that are gone (a controller destroyed by anything but sg.Bots.Remove), keeping the
	// chase camera on the bot it was following.
	if (Bots.ContainsByPredicate([](const TObjectPtr<ASGBotController>& Bot) { return !IsValid(Bot); }))
	{
		const bool bWatching = Bots.IsValidIndex(WatchIndex);
		const ASGBotController* Watched = bWatching ? Bots[WatchIndex].Get() : nullptr;
		Bots.RemoveAll([](const TObjectPtr<ASGBotController>& Bot) { return !IsValid(Bot); });
		if (bWatching)
		{
			if (IsValid(Watched))
			{
				WatchIndex = Bots.IndexOfByKey(Watched);
			}
			else
			{
				Watch(-1);
			}
		}
	}
	if (WatchIndex != INDEX_NONE)
	{
		TickWatch();
	}
	const UWorld* World = GetWorld();
	if (World && SGBotsCVars::StatsInterval > 0.f && GetBotCount() > 0 && World->GetTimeSeconds() >= NextStatsTime)
	{
		NextStatsTime = World->GetTimeSeconds() + SGBotsCVars::StatsInterval;
		LogStats();
	}
}
