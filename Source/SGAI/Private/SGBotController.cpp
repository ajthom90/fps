#include "SGBotController.h"

#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "SGBotSubsystem.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGHealthComponent.h"
#include "SGHitscanWeaponComponent.h"
#include "SGNoiseSubsystem.h"
#include "SGTuning.h"
#include "TimerManager.h"

namespace
{
	// The character's capsule is 88 cm half-height, its eyes 64 cm above the centre (SGCharacter.cpp).
	constexpr float CapsuleHalfHeight = 88.f;
	constexpr float EyeAboveCentre = 64.f;
	constexpr float HeadAboveCentre = 72.f;
	constexpr float ChestAboveCentre = 25.f;
	constexpr float SenseInterval = 0.1f;

	const TCHAR* BotStateName(ESGBotState State)
	{
		switch (State)
		{
		case ESGBotState::Patrol: return TEXT("Patrol");
		case ESGBotState::Investigate: return TEXT("Investigate");
		case ESGBotState::Engage: return TEXT("Engage");
		case ESGBotState::Cover: return TEXT("Cover");
		case ESGBotState::Hunt: return TEXT("Hunt");
		case ESGBotState::Search: return TEXT("Search");
		}
		return TEXT("?");
	}
}

ASGBotController::ASGBotController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = false;
	SetGenericTeamId(FGenericTeamId(1));
}

void ASGBotController::Configure(const FString& InProfile, uint8 InTeam)
{
	Profile = InProfile;
	SetGenericTeamId(FGenericTeamId(InTeam));
	Tuning = FSGBotTuning();
	SGTuning::Load(FString::Printf(TEXT("Bots/%s.json"), *Profile), Tuning);
}

uint8 ASGBotController::GetTeamOf(const AController* Controller)
{
	if (const AAIController* AI = Cast<AAIController>(Controller))
	{
		return AI->GetGenericTeamId().GetId();
	}
	return SGBotMath::PlayerTeam;
}

void ASGBotController::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(FMath::Rand());
	NoisePhase = FVector2D(Random.FRandRange(0.f, UE_TWO_PI), Random.FRandRange(0.f, UE_TWO_PI));
	// Bots take turns sensing rather than all on the same frame.
	NextSenseTime = GetWorld()->GetTimeSeconds() + Random.FRandRange(0.f, SenseInterval);
	if (USGNoiseSubsystem* Noise = GetWorld()->GetSubsystem<USGNoiseSubsystem>())
	{
		NoiseHandle = Noise->OnShot.AddUObject(this, &ASGBotController::HandleShotNoise);
	}
}

void ASGBotController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USGNoiseSubsystem* Noise = GetWorld() ? GetWorld()->GetSubsystem<USGNoiseSubsystem>() : nullptr)
	{
		Noise->OnShot.Remove(NoiseHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ASGBotController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	Bot = Cast<ASGCharacter>(InPawn);
	if (!Bot)
	{
		return;
	}
	DamagedHandle = Bot->GetHealth()->OnDamaged.AddUObject(this, &ASGBotController::HandleDamaged);
	DeathHandle = Bot->GetHealth()->OnDeath.AddUObject(this, &ASGBotController::HandleDeath);

	// A new life starts knowing nothing.
	Known.Reset();
	TargetId = 0;
	Friends.Reset();
	Others.Reset();
	bHasSound = false;
	LastUnderFireTime = LastDamageTime = LastCombatTime = LastCoverTime = -1e9;
	StopMove();
	SearchPoints.Reset();
	State = ESGBotState::Patrol;
	StateTime = GetWorld()->GetTimeSeconds();
	// The first sense of a life measures time from now, not from the last life.
	LastSenseTime = StateTime;
	WaitUntil = NextRepathTime = NextGoalChangeTime = NextCoverSearchTime = FaceUntil = 0.0;
	RecoilDebt = FVector2D::ZeroVector;
	bHasLastSetView = false;
	AimSeenShots = 0;
	LastShotSeenTime = -1e9;
	LookSoundUntil = AfterBurstUntil = 0.0;
	GetWorldTimerManager().ClearTimer(LostPawnTimer);
	bFiring = false;
	NextBurstTime = 0.0;
	OffTargetSince = -1.0;
	Flinch = 0.f;
	AimErrorScale = 1.f;
	BaseYaw = InPawn->GetActorRotation().Yaw;
	SetControlRotation(InPawn->GetActorRotation());
	if (const USGBotSubsystem* Bots = GetWorld()->GetSubsystem<USGBotSubsystem>())
	{
		// More bots than starts on this side: do not begin the life inside a teammate.
		Bots->MoveClearOfOthers(Bot);
	}
}

void ASGBotController::PawnPendingDestroy(APawn* InPawn)
{
	// The engine destroys a controller that has no PlayerState along with its pawn. A bot is a
	// player: it lets go of the pawn and stays.
	if (InPawn != GetPawn())
	{
		return;
	}
	const bool bWasDead = IsValid(Bot) && Bot->IsDead();
	const FString PawnName = GetNameSafe(InPawn);
	UnPossess();
	UWorld* World = GetWorld();
	if (bWasDead || !World || World->bIsTearingDown || IsActorBeingDestroyed())
	{
		// Dead already: the game mode's respawn is on its way and finds this controller still here.
		return;
	}
	++Score.Deaths;
	UE_LOG(LogSGBots, Log, TEXT("BOT %s lost its pawn (destroyed, not killed); restarting"), *PawnName);
	World->GetTimerManager().SetTimer(LostPawnTimer, this, &ASGBotController::RestartAfterLostPawn, 1.f, false);
}

void ASGBotController::RestartAfterLostPawn()
{
	UWorld* World = GetWorld();
	AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
	if (!GameMode || GetPawn())
	{
		return;
	}
	if (const USGBotSubsystem* Bots = World->GetSubsystem<USGBotSubsystem>())
	{
		Bots->ChooseStart(this);
	}
	GameMode->RestartPlayer(this);
}

void ASGBotController::OnUnPossess()
{
	if (Bot)
	{
		const FSGWeaponClientStats& Stats = Bot->GetWeapon()->GetClientStats();
		Score.Shots += Stats.ShotsFired;
		Score.Hits += Stats.ConfirmedHits;
		Bot->GetWeapon()->StopFire();
		Bot->GetHealth()->OnDamaged.Remove(DamagedHandle);
		Bot->GetHealth()->OnDeath.Remove(DeathHandle);
		Bot = nullptr;
	}
	Super::OnUnPossess();
}

FSGBotScore ASGBotController::GetScore() const
{
	FSGBotScore Total = Score;
	if (Bot)
	{
		const FSGWeaponClientStats& Stats = Bot->GetWeapon()->GetClientStats();
		Total.Shots += Stats.ShotsFired;
		Total.Hits += Stats.ConfirmedHits;
	}
	return Total;
}

FString ASGBotController::Describe() const
{
	const FKnown* Enemy = FindTarget();
	const TCHAR* Phase = TEXT("");
	if (State == ESGBotState::Cover)
	{
		switch (CoverPhase)
		{
		case ECoverPhase::Moving: Phase = TEXT(":moving"); break;
		case ECoverPhase::Holding: Phase = TEXT(":holding"); break;
		case ECoverPhase::PeekOut: Phase = TEXT(":peek-out"); break;
		case ECoverPhase::Peeking: Phase = TEXT(":peeking"); break;
		case ECoverPhase::PeekBack: Phase = TEXT(":peek-back"); break;
		}
	}
	return FString::Printf(TEXT("%s [%s t%d] %s%s hp %.0f ammo %d target %s%s"),
		*GetNameSafe(Bot), *Profile, int32(GetTeam()), BotStateName(State), Phase,
		Bot ? Bot->GetHealth()->GetHealth() : 0.f, Bot ? Bot->GetWeapon()->GetDisplayedAmmo() : 0,
		Enemy ? *Enemy->Name : TEXT("none"), Enemy ? (Enemy->bVisible ? TEXT(" (in sight)") : TEXT(" (out of sight)")) : TEXT(""));
}

void ASGBotController::Tick(float DeltaSeconds)
{
	if (HasAuthority() && IsValid(Bot))
	{
		if (Bot->IsDead())
		{
			if (bFiring)
			{
				Bot->GetWeapon()->StopFire();
				bFiring = false;
			}
		}
		else
		{
			const double Now = GetWorld()->GetTimeSeconds();
			if (Now >= NextSenseTime)
			{
				NextSenseTime = Now + SenseInterval;
				TickSenses();
			}
			RefreshVisible();
			bHasLookPoint = false;
			TickState(DeltaSeconds);
			TickMove(DeltaSeconds);
			TickAim(DeltaSeconds);
			TickTrigger();
#if !UE_BUILD_SHIPPING
			if (USGBotSubsystem::IsDebugEnabled())
			{
				DrawDebug();
			}
#endif
		}
	}
	Super::Tick(DeltaSeconds);
}

void ASGBotController::UpdateControlRotation(float DeltaTime, bool bUpdatePawn)
{
	if (APawn* MyPawn = GetPawn(); MyPawn && bUpdatePawn)
	{
		MyPawn->FaceRotation(GetControlRotation(), DeltaTime);
	}
}

FVector ASGBotController::GetFeet() const
{
	return Bot ? Bot->GetActorLocation() - FVector(0, 0, Bot->GetSimpleCollisionHalfHeight()) : FVector::ZeroVector;
}

// ---------------------------------------------------------------------------
// Senses

bool ASGBotController::IsHostile(const ASGCharacter* Other) const
{
	if (!Other || Other == Bot || Other->IsDead())
	{
		return false;
	}
	if (USGBotSubsystem::IgnoresHumans() && Other->IsPlayerControlled())
	{
		return false;
	}
	return SGBotMath::AreHostile(GetTeam(), GetTeamOf(Other->GetController()));
}

bool ASGBotController::HasLineOfSight(const FVector& From, const FVector& To) const
{
	// World geometry only, the same test the weapon uses: other players never block sight.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(SGBotSight), /*bTraceComplex*/ false, Bot);
	return !GetWorld()->LineTraceTestByObjectType(From, To, Objects, Params);
}

ASGBotController::FKnown* ASGBotController::FindKnown(const ASGCharacter* Who)
{
	return Who ? Known.FindByPredicate([Who](const FKnown& K) { return K.Who.Get() == Who; }) : nullptr;
}

ASGBotController::FKnown& ASGBotController::Know(ASGCharacter* Who)
{
	if (FKnown* Existing = FindKnown(Who))
	{
		return *Existing;
	}
	FKnown& Added = Known.AddDefaulted_GetRef();
	Added.Who = Who;
	Added.Id = NextKnownId++;
	Added.Name = Who->GetName();
	// Not where they are: the bot does not know that yet. Sight, a sound or a hit fills it in.
	Added.Location = Bot ? Bot->GetActorLocation() : FVector::ZeroVector;
	return Added;
}

ASGBotController::FKnown* ASGBotController::FindTarget()
{
	return TargetId != 0 ? Known.FindByPredicate([this](const FKnown& K) { return K.Id == TargetId; }) : nullptr;
}

const ASGBotController::FKnown* ASGBotController::FindTarget() const
{
	return TargetId != 0 ? Known.FindByPredicate([this](const FKnown& K) { return K.Id == TargetId; }) : nullptr;
}

void ASGBotController::NoteKilled(const ASGCharacter* Victim)
{
	if (FKnown* K = FindKnown(Victim))
	{
		K->bKnownDead = true;
	}
}

void ASGBotController::RefreshVisible()
{
	// Line of sight is tested ten times a second; between tests an enemy in sight is followed where
	// it goes, or the aim would chase a position up to a tenth of a second old.
	for (FKnown& K : Known)
	{
		const ASGCharacter* Who = K.bVisible ? K.Who.Get() : nullptr;
		if (Who && !Who->IsDead())
		{
			K.Location = Who->GetActorLocation();
			K.Velocity = Who->GetVelocity();
		}
	}
}

FVector ASGBotController::EstimateOnNav(const FVector& Centre, double ErrorCm) const
{
	const FVector Guess = Centre + FVector(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f), 0.f) * ErrorCm;
	// A guess can land inside a wall or over the water; somewhere a person could stand is both more
	// believable and somewhere the bot can route to. Reach as far as the guess may be wrong.
	const float Reach = FMath::Max(150.f, float(ErrorCm));
	FVector Floor;
	if (ProjectToNav(Guess, Floor, FVector(Reach, Reach, 250.f)))
	{
		return Floor + FVector(0, 0, CapsuleHalfHeight);
	}
	return Guess;
}

void ASGBotController::TickSenses()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const float DeltaTime = float(FMath::Clamp(Now - LastSenseTime, 0.0, 0.5));
	LastSenseTime = Now;

	// Forget anyone not seen or heard for too long, and the dead and gone the bot knows about: those
	// it saw fall or killed itself. An enemy killed out of its sight by someone else is still
	// believed to be where it was, until the memory runs out or the bot goes there and finds nobody.
	// "Saw it happen" is bVisible still being true here: the loop below skips the dead, so an enemy
	// that was in sight when it died keeps bVisible from its last living sense tick until this runs.
	Known.RemoveAll([this, Now](const FKnown& K)
	{
		const ASGCharacter* Who = K.Who.Get();
		return SGBotMath::ShouldForget(!Who || Who->IsDead(), K.bVisible || K.bKnownDead, K.bNoticed, K.bVisible, Now - K.LastInfoTime, Tuning.MemorySeconds,
			K.Awareness, Now - FMath::Max(K.LastFiredTime, K.LastStepHeardTime));
	});

	const FVector Eye = Bot->GetPawnViewLocation();
	const FVector ViewDirection = GetControlRotation().Vector();
	const bool bAlert = State != ESGBotState::Patrol;
	const float WalkSpeed = Bot->GetSGMovement() ? Bot->GetSGMovement()->GetTuning().WalkSpeed : 450.f;

	Friends.Reset();
	Others.Reset();
	for (TActorIterator<ASGCharacter> It(GetWorld()); It; ++It)
	{
		ASGCharacter* Other = *It;
		if (Other == Bot || Other->IsDead())
		{
			continue;
		}
		Others.Add(Other);
		if (!IsHostile(Other))
		{
			Friends.Add(Other);
			if (FKnown* Was = FindKnown(Other))
			{
				// No longer an enemy (sg.Bots.IgnoreHumans switched on mid-fight): stop watching and
				// let the entry lapse, or it would stay "in sight" and be followed for ever.
				Was->bVisible = false;
				Was->bNoticed = false;
				Was->Awareness = 0.f;
			}
			continue;
		}

		const FVector Centre = Other->GetActorLocation();
		const float Distance = float(FVector::Dist(Eye, Centre));
		const float Speed = float(Other->GetVelocity().Size2D());
		const FKnown* Before = FindKnown(Other);

		// Sight: inside the view cone (or very close), with a clear line to the head or the chest.
		bool bHead = false, bChest = false;
		float Rate = 0.f;
		if (Distance <= FMath::Max(Tuning.SightRangeCm, Tuning.CloseSenseCm))
		{
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(ViewDirection, (Centre - Eye).GetSafeNormal())), -1.f, 1.f)));
			const bool bTargetFiring = Before && Now - Before->LastFiredTime < 0.5;
			Rate = SGBotMath::NoticeRate(Tuning, Distance, Angle, Speed > 100.f, bTargetFiring, bAlert);
			if (Rate > 0.f)
			{
				bHead = HasLineOfSight(Eye, Centre + FVector(0, 0, HeadAboveCentre));
				bChest = HasLineOfSight(Eye, Centre + FVector(0, 0, ChestAboveCentre));
			}
		}

		const bool bInView = bHead || bChest;
		if (bInView)
		{
			FKnown& K = Know(Other);
			// Half-hidden behind cover, a person takes longer to pick out.
			K.Awareness = FMath::Min(1.f, K.Awareness + Rate * DeltaTime * (bHead && bChest ? 1.f : 0.6f));
			if (!K.bNoticed && K.Awareness >= 1.f)
			{
				K.bNoticed = true;
				K.NoticedTime = Now;
			}
		}
		if (FKnown* K = FindKnown(Other))
		{
			if (!bInView && !K->bNoticed)
			{
				K->Awareness = FMath::Max(0.f, K->Awareness - 0.4f * DeltaTime);
			}
			K->bVisible = bInView && K->bNoticed;
			K->bHeadVisible = bHead;
			K->bChestVisible = bChest;
			if (K->bVisible)
			{
				K->LastSeenTime = K->LastInfoTime = Now;
				K->Location = Centre;
				K->Velocity = Other->GetVelocity();
			}
		}

		// Hearing: footsteps of anyone the bot is not already watching. A step is noticed about once
		// a second per walker, so the bot gets an idea of where someone is, not a track of them.
		const FKnown* After = FindKnown(Other);
		if (!(After && After->bVisible) && SGBotMath::MayFixPosition(Now - (After ? After->LastStepHeardTime : -1e9), SGBotMath::FootstepFixSeconds)
			&& Other->GetCharacterMovement() && Other->GetCharacterMovement()->IsMovingOnGround()
			&& Distance < SGBotMath::FootstepRadius(Tuning, Speed, WalkSpeed))
		{
			// A wall in between halves how far steps carry.
			const bool bOccluded = !bInView && !HasLineOfSight(Eye, Centre);
			if (Distance < SGBotMath::FootstepRadius(Tuning, Speed, WalkSpeed, bOccluded))
			{
				FKnown& Heard = Know(Other);
				Heard.LastStepHeardTime = Now;
				// Footsteps give a direction and a rough distance, not a position.
				const FVector Where = EstimateOnNav(Centre, Distance * 0.3);
				if (Heard.bNoticed)
				{
					// Someone the bot is already after: the steps say they are still about, and
					// roughly where they have got to, unless the bot saw them a moment ago and
					// still knows better than its ears do.
					Heard.LastInfoTime = Now;
					if (SGBotMath::MayStepsReplaceSighting(Now - Heard.LastSeenTime, Tuning.LostSeconds))
					{
						Heard.Location = Where;
					}
				}
				else
				{
					NoteSound(Where);
				}
			}
		}
	}
}

ASGBotController::FKnown* ASGBotController::SelectTarget()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Here = Bot->GetActorLocation();
	FKnown* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	for (FKnown& K : Known)
	{
		// Noticing is not yet acting: the reaction time passes first.
		if (!K.bNoticed || Now - K.NoticedTime < Tuning.ReactionSeconds)
		{
			continue;
		}
		// Nearest first; someone in sight beats someone remembered; stick with the current target
		// unless another is clearly the better choice; whoever is hurting the bot right now comes first.
		const double KnownScore = SGBotMath::TargetScore(FVector::Dist(Here, K.Location), K.bVisible, Now - K.LastInfoTime, K.Id == TargetId, Now - K.LastHurtMeTime < 1.5);
		if (KnownScore < BestScore)
		{
			BestScore = KnownScore;
			Best = &K;
		}
	}
	const int32 NewTargetId = Best ? Best->Id : 0;
	if (NewTargetId != TargetId)
	{
		TargetId = NewTargetId;
		// A new target: the aim has to find it before it settles.
		AimErrorScale = FMath::Max(1.f, Tuning.AimErrorFirstScale);
	}
	return Best;
}

void ASGBotController::HandleShotNoise(const FSGShotNoise& Noise)
{
	ASGCharacter* Shooter = Cast<ASGCharacter>(Noise.Shooter.Get());
	if (!IsValid(Bot) || Bot->IsDead() || !Shooter || !IsHostile(Shooter))
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Here = Bot->GetActorLocation();
	const double Distance = FVector::Dist(Here, Noise.Origin);
	// A round passing close says someone is shooting at the bot, and from which way.
	double Along = 0.0;
	const bool bNearMiss = SGBotMath::DistanceToSegment(Here, Noise.Origin, Noise.End, &Along) < Tuning.NearMissCm && Along > 150.0;
	if (!bNearMiss && Distance > Tuning.GunshotHearingCm)
	{
		// Too far to hear: the bot learns nothing from it.
		return;
	}
	Know(Shooter).LastFiredTime = Now;
	const FVector ShooterCentre = Noise.Origin - FVector(0, 0, EyeAboveCentre);
	if (bNearMiss)
	{
		NoteUnderFire(Shooter, ShooterCentre);
		return;
	}

	FKnown* K = FindKnown(Shooter);
	if (K && K->bVisible)
	{
		return;
	}
	// A report gives a direction and a rough distance.
	if (K && K->bNoticed)
	{
		// Someone the bot is already after: each report says they are still about, but it only
		// re-places them now and then, or a firing enemy would be tracked through walls.
		K->LastInfoTime = Now;
		if (SGBotMath::MayFixPosition(Now - K->LastShotFixTime, SGBotMath::ShotFixSeconds))
		{
			K->LastShotFixTime = Now;
			K->Location = EstimateOnNav(ShooterCentre, Distance * 0.12);
		}
	}
	else
	{
		// Someone not yet noticed: a sound to look into, placed afresh at most as often (every shot
		// of a burst would otherwise cost a navmesh query in every bot that hears it).
		FKnown& Heard = Know(Shooter);
		if (SGBotMath::MayFixPosition(Now - Heard.LastShotFixTime, SGBotMath::ShotFixSeconds))
		{
			Heard.LastShotFixTime = Now;
			NoteSound(EstimateOnNav(ShooterCentre, Distance * 0.12));
		}
	}
}

void ASGBotController::HandleDamaged(AActor* Victim, float Amount, AController* DamageInstigator)
{
	if (!IsValid(Bot) || Victim != Bot)
	{
		return;
	}
	LastDamageTime = GetWorld()->GetTimeSeconds();
	Flinch = Tuning.FlinchDeg;
	if (ASGBotController* Other = Cast<ASGBotController>(DamageInstigator); Other && Other != this && !SGBotMath::AreHostile(GetTeam(), Other->GetTeam()))
	{
		// A teammate's stray round: it counts among their hits, but not as shooting well.
		Other->AddFriendlyHit();
	}
	ASGCharacter* Shooter = DamageInstigator ? Cast<ASGCharacter>(DamageInstigator->GetPawn()) : nullptr;
	if (Shooter && IsHostile(Shooter))
	{
		NoteUnderFire(Shooter, Shooter->GetActorLocation());
		Know(Shooter).LastHurtMeTime = LastDamageTime;
	}
}

void ASGBotController::HandleDeath(AActor* Victim, AController* Killer)
{
	++Score.Deaths;
	UE_LOG(LogSGBots, Log, TEXT("BOT %s died in %s, killed by %s team=%d killerTeam=%d"), *GetNameSafe(Victim), BotStateName(State),
		Killer ? *GetNameSafe(Killer->GetPawn()) : TEXT("nobody"), int32(GetTeam()), Killer ? int32(GetTeamOf(Killer)) : -1);
	// The start for the next life is chosen when the game mode respawns the bot (ISGBotProvider::PrepareRespawn),
	// from where everyone is then, not from where they are now.
}

void ASGBotController::NoteUnderFire(ASGCharacter* Shooter, const FVector& From)
{
	const double Now = GetWorld()->GetTimeSeconds();
	LastUnderFireTime = Now;
	FKnown& K = Know(Shooter);
	if (!K.bVisible)
	{
		// Being shot at gives the direction well and the distance roughly. Each round says the
		// shooter is still there; like any other sound it re-places them only now and then, or a
		// burst would track an unseen shooter round by round.
		K.LastInfoTime = Now;
		// The round that makes the bot notice its shooter always places them: until then the entry
		// has no position worth the name (their reports were only sounds to look into).
		if (!K.bNoticed || SGBotMath::MayFixPosition(Now - K.LastShotFixTime, SGBotMath::ShotFixSeconds))
		{
			K.LastShotFixTime = Now;
			K.Location = EstimateOnNav(From, FVector::Dist(Bot->GetActorLocation(), From) * 0.08);
		}
	}
	if (!K.bNoticed)
	{
		K.bNoticed = true;
		K.Awareness = 1.f;
		K.NoticedTime = Now;
	}
}

void ASGBotController::NoteSound(const FVector& Where)
{
	bHasSound = true;
	SoundLocation = Where;
	SoundTime = GetWorld()->GetTimeSeconds();
}

// ---------------------------------------------------------------------------
// Decisions

void ASGBotController::SetState(ESGBotState NewState, const TCHAR* Why)
{
	if (USGBotSubsystem::IsLogEnabled())
	{
		UE_LOG(LogSGBots, Log, TEXT("BOT %s %s -> %s (%s)"), *GetNameSafe(Bot), BotStateName(State), BotStateName(NewState), Why);
	}
	State = NewState;
	StateTime = GetWorld()->GetTimeSeconds();
	StopMove();
	NextRepathTime = 0.0;
	NextGoalChangeTime = 0.0;
	WaitUntil = 0.0;
	StrafeDirection = 0.f;
	NextStrafeChangeTime = 0.0;
}

void ASGBotController::EnterCombat(FKnown& Enemy)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bFreshFight = Now - LastCombatTime > 5.0;
	if (bFreshFight)
	{
		bGoForHead = Random.FRand() < Tuning.HeadshotChance;
	}
	// Where the fight is, for whichever state comes next (Hunt goes there, a failed hunt searches there).
	GoalLocation = Enemy.Location;
	// Shot at by someone it cannot see: get out of the line of fire first.
	if (!Enemy.bVisible && Now - LastUnderFireTime < 1.0 && TryEnterCover(TEXT("shot at from out of sight"), Tuning.CoverSearchRadiusCm))
	{
		return;
	}
	if (!Enemy.bVisible)
	{
		SetState(ESGBotState::Hunt, TEXT("enemy known, out of sight"));
		return;
	}
	// Only cover that is a step away: running for it with the enemy already looking gets a bot shot in the back.
	if (bFreshFight && Random.FRand() < Tuning.CoverSeeking && TryEnterCover(TEXT("fight started"), Tuning.FightCoverRadiusCm))
	{
		return;
	}
	SetState(ESGBotState::Engage, TEXT("enemy in sight"));
}

void ASGBotController::TickState(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	FKnown* Enemy = SelectTarget();
	// A sound not acted on goes stale. One the bot is already on its way to stays until it gets there
	// (TickInvestigate has its own time limit).
	if (bHasSound && State != ESGBotState::Investigate && Now - SoundTime > 8.0)
	{
		bHasSound = false;
	}

	switch (State)
	{
	case ESGBotState::Patrol:
		if (Enemy)
		{
			EnterCombat(*Enemy);
		}
		else if (bHasSound && Now - SoundTime >= Tuning.ReactionSeconds)
		{
			SetState(ESGBotState::Investigate, TEXT("heard something"));
		}
		else
		{
			TickPatrol();
		}
		break;

	case ESGBotState::Investigate:
		if (Enemy)
		{
			EnterCombat(*Enemy);
		}
		else
		{
			TickInvestigate();
		}
		break;

	case ESGBotState::Engage:
		TickEngage(DeltaSeconds);
		break;

	case ESGBotState::Cover:
		TickCover();
		break;

	case ESGBotState::Hunt:
		TickHunt();
		break;

	case ESGBotState::Search:
		if (Enemy)
		{
			EnterCombat(*Enemy);
		}
		else if (bHasSound && Now - SoundTime >= Tuning.ReactionSeconds && FVector::Dist(SoundLocation, SearchAround) > 800.f)
		{
			SetState(ESGBotState::Investigate, TEXT("heard something"));
		}
		else
		{
			if (bHasSound && Now - SoundTime >= Tuning.ReactionSeconds)
			{
				// More noise from the place it is already searching: look that way and carry on,
				// not walk to it all over again.
				LookSound = SoundLocation;
				LookSoundUntil = Now + 1.0;
				bHasSound = false;
			}
			TickSearch();
		}
		break;
	}

	if (Enemy)
	{
		LastCombatTime = Now;
	}
}

void ASGBotController::TickPatrol()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsMoving())
	{
		return;
	}
	if (bMoveArrived)
	{
		// Stop and look around before moving on.
		bMoveArrived = false;
		WaitUntil = Now + Random.FRandRange(1.f, 3.f);
		NextGlanceTime = Now + 0.3;
	}
	if (Now < WaitUntil || Now < NextRepathTime)
	{
		return;
	}
	// Not every tick: on a map whose navmesh is still building, every attempt fails.
	NextRepathTime = Now + 1.0;

	TArray<FVector> Places;
	if (const USGBotSubsystem* Bots = GetWorld()->GetSubsystem<USGBotSubsystem>())
	{
		Bots->GetRoamPoints(Places);
	}
	const FVector Feet = GetFeet();
	for (int32 Try = 0; Try < 4 && Places.Num() > 0; ++Try)
	{
		const FVector Place = Places[Random.RandRange(0, Places.Num() - 1)];
		if (FVector::Dist2D(Place, Feet) < 1500.f)
		{
			continue;
		}
		if (MoveToPoint(Place, Random.FRand() < Tuning.PatrolSprintChance))
		{
			return;
		}
	}
}

void ASGBotController::TickInvestigate()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Here = Bot->GetActorLocation();
	if (!bHasSound)
	{
		BeginSearch(GoalLocation);
		return;
	}
	if (Now - StateTime < 0.5)
	{
		// First turn to face it; then go.
		LookAt(SoundLocation + FVector(0, 0, 40.f));
		return;
	}
	// A new sound moves the goal, but not more than twice a second: each change is a new route.
	const bool bNewGoal = FVector::Dist(SoundLocation, GoalLocation) > 300.f && Now >= NextGoalChangeTime;
	const bool bRetry = !IsMoving() && !bMoveArrived && Now >= NextRepathTime;
	if (bNewGoal || bRetry)
	{
		GoalLocation = SoundLocation;
		NextRepathTime = Now + 1.0;
		NextGoalChangeTime = Now + 0.5;
		// A long way off, it is someone else's fight to join; close by, come carefully.
		if (!MoveToPoint(GoalLocation, FVector::Dist(Here, GoalLocation) > 2500.f, /*bAllowPartial*/ true))
		{
			bHasSound = false;
			GiveUpRoute(GoalLocation);
			return;
		}
	}
	if (!IsMoving() || FVector::Dist(Here, GoalLocation) < 1500.f)
	{
		LookAt(GoalLocation + FVector(0, 0, 40.f));
	}
	if (bMoveArrived || FVector::Dist2D(Here, GoalLocation) < 250.f || Now - StateTime > 20.0)
	{
		bHasSound = false;
		BeginSearch(GoalLocation);
	}
}

void ASGBotController::TickEngage(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	FKnown* Enemy = FindTarget();
	if (!Enemy)
	{
		SetState(ESGBotState::Patrol, TEXT("no enemy left"));
		return;
	}
	if (!Enemy->bVisible && Now - Enemy->LastSeenTime > Tuning.LostSeconds)
	{
		SetState(ESGBotState::Hunt, TEXT("lost sight"));
		return;
	}
	if (WantsCover() && TryEnterCover(TEXT("reloading or hurt"), Tuning.CoverSearchRadiusCm))
	{
		return;
	}

	const FVector Here = Bot->GetActorLocation();
	const float Distance = float(FVector::Dist(Here, Enemy->Location));
	if (Enemy->bVisible && Distance > Tuning.PushRangeCm)
	{
		// Too far to trade shots: close in, firing on the move. A new route once a second, and only
		// then: where the route ends at once (the enemy is across a gap, and the nearest the bot can
		// get is where it stands) it used to ask for a route every frame and stand still.
		if (Now >= NextRepathTime)
		{
			NextRepathTime = Now + 1.0;
			MoveToPoint(Enemy->Location, false, /*bAllowPartial*/ true);
		}
		if (IsMoving())
		{
			return;
		}
		// Nowhere nearer to go: fight from here like any other fight.
		bMoveArrived = false;
	}
	else if (IsMoving())
	{
		StopMove();
	}

	// Strafe in short runs, standing still more often at range where a steady aim matters more.
	if (Now >= NextStrafeChangeTime)
	{
		NextStrafeChangeTime = Now + Random.FRandRange(0.5f, 1.4f);
		const float StillChance = Distance > 2000.f ? 0.6f : 0.2f;
		StrafeDirection = Random.FRand() < StillChance ? 0.f : (Random.FRand() < 0.5f ? -1.f : 1.f);
	}
	if (StrafeDirection != 0.f)
	{
		const FVector ToEnemy = (Enemy->Location - Here).GetSafeNormal2D();
		const FVector Direction = FVector::CrossProduct(FVector::UpVector, ToEnemy) * StrafeDirection;
		if (Now >= NextStrafeCheckTime)
		{
			// Only onto floor the navmesh knows: not off a deck, and not into a wall.
			NextStrafeCheckTime = Now + 0.15;
			FVector Ahead;
			if (!ProjectToNav(GetFeet() + Direction * 90.f, Ahead, FVector(30.f, 30.f, 60.f)))
			{
				StrafeDirection = 0.f;
			}
		}
		if (StrafeDirection != 0.f)
		{
			Bot->AddMovementInput(Direction, 1.f);
		}
	}
	Bot->SetSprinting(false);
}

bool ASGBotController::WantsCover() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (State == ESGBotState::Cover || Now < NextCoverSearchTime)
	{
		return false;
	}
	const USGHitscanWeaponComponent* Weapon = Bot->GetWeapon();
	if (Weapon->IsReloading() || Weapon->GetDisplayedAmmo() <= 0)
	{
		return true;
	}
	const USGHealthComponent* Health = Bot->GetHealth();
	return Health->GetHealth() < Health->GetMaxHealth() * Tuning.CoverHealthFraction && Now - LastDamageTime < 1.5 && Now - LastCoverTime > 6.0;
}

bool ASGBotController::TryEnterCover(const TCHAR* Why, float MaxRadiusCm)
{
	const double Now = GetWorld()->GetTimeSeconds();
	NextCoverSearchTime = Now + 1.5;
	const FKnown* Enemy = FindTarget();
	if (!Enemy)
	{
		return false;
	}
	const bool bEnemyVisible = Enemy->bVisible;
	FVector Cover, Peek;
	bool bPeek = false;
	if (!FindCover(Enemy->Location + FVector(0, 0, EyeAboveCentre), MaxRadiusCm, Cover, Peek, bPeek))
	{
		return false;
	}
	SetState(ESGBotState::Cover, Why);
	CoverPoint = Cover;
	PeekPoint = Peek;
	bHasPeek = bPeek;
	SetCoverPhase(ECoverPhase::Moving);
	BlindPeeks = 0;
	// Run for it when it is far; close by, back into it facing the enemy.
	if (!MoveToPoint(Cover, FVector::Dist2D(GetFeet(), Cover) > 500.f))
	{
		SetState(bEnemyVisible ? ESGBotState::Engage : ESGBotState::Hunt, TEXT("cover unreachable"));
		return false;
	}
	LastCoverTime = Now;
	return true;
}

void ASGBotController::SetCoverPhase(ECoverPhase NewPhase)
{
	CoverPhase = NewPhase;
	if (USGBotSubsystem::IsLogEnabled())
	{
		UE_LOG(LogSGBots, Log, TEXT("BOT %s cover%s"), *GetNameSafe(Bot), NewPhase == ECoverPhase::Moving ? TEXT(":moving") : NewPhase == ECoverPhase::Holding ? TEXT(":holding")
			: NewPhase == ECoverPhase::PeekOut ? TEXT(":peek-out") : NewPhase == ECoverPhase::Peeking ? TEXT(":peeking") : TEXT(":peek-back"));
	}
}

bool ASGBotController::FindCover(const FVector& ThreatEye, float MaxRadiusCm, FVector& OutCover, FVector& OutPeek, bool& bOutHasPeek) const
{
	// Sample the floor around the bot for places the enemy cannot see a standing person, and prefer
	// near ones with a step to the side from which the enemy can be seen: somewhere to fight from,
	// not only somewhere to hide.
	struct FCandidate
	{
		FVector Point;
		FVector Peek;
		bool bHasPeek;
		float Score;
	};
	TArray<FCandidate> Candidates;

	const FVector Feet = GetFeet();
	const float ThreatDistance = float(FVector::Dist2D(Feet, ThreatEye));
	const float StartAngle = Random.FRandRange(0.f, UE_TWO_PI);
	static const float Radii[] = { 250.f, 500.f, 800.f, 1150.f, 1500.f };
	constexpr int32 Spokes = 12;
	for (const float Radius : Radii)
	{
		if (Radius > FMath::Min(MaxRadiusCm, Tuning.CoverSearchRadiusCm))
		{
			break;
		}
		for (int32 Spoke = 0; Spoke < Spokes; ++Spoke)
		{
			const float Angle = StartAngle + UE_TWO_PI * Spoke / Spokes;
			FVector Floor;
			if (!ProjectToNav(Feet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius + FVector(0, 0, 50.f), Floor, FVector(60.f, 60.f, 200.f)))
			{
				continue;
			}
			const float FromThreat = float(FVector::Dist2D(Floor, ThreatEye));
			if (FromThreat < 500.f)
			{
				continue;
			}
			const FVector Centre = Floor + FVector(0, 0, CapsuleHalfHeight);
			if (HasLineOfSight(ThreatEye, Centre + FVector(0, 0, HeadAboveCentre)) || HasLineOfSight(ThreatEye, Centre + FVector(0, 0, ChestAboveCentre))
				|| HasLineOfSight(ThreatEye, Centre - FVector(0, 0, 45.f)))
			{
				continue;
			}

			FCandidate Candidate;
			Candidate.Point = Floor;
			Candidate.Peek = Floor;
			Candidate.bHasPeek = false;
			const FVector Away = (Floor - ThreatEye).GetSafeNormal2D();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Away);
			for (const float Step : { 110.f, -110.f, 190.f, -190.f })
			{
				FVector PeekFloor;
				if (!ProjectToNav(Floor + Side * Step + FVector(0, 0, 50.f), PeekFloor, FVector(40.f, 40.f, 120.f)) || FMath::Abs(PeekFloor.Z - Floor.Z) > 80.f)
				{
					continue;
				}
				const FVector PeekCentre = PeekFloor + FVector(0, 0, CapsuleHalfHeight);
				// Seen from there, and nothing in the way of the sidestep itself.
				if (HasLineOfSight(ThreatEye, PeekCentre + FVector(0, 0, EyeAboveCentre)) && HasLineOfSight(Centre, PeekCentre))
				{
					Candidate.Peek = PeekFloor;
					Candidate.bHasPeek = true;
					break;
				}
			}
			// Near is good; a peek is worth 6 m of running; running at the enemy to hide is not.
			Candidate.Score = float(FVector::Dist2D(Feet, Floor)) + (Candidate.bHasPeek ? 0.f : 600.f) + (FromThreat < ThreatDistance - 300.f ? 500.f : 0.f);
			Candidates.Add(Candidate);
		}
	}

	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Score < B.Score; });
	// The best few by straight-line distance, checked for a real route that is not a long way round.
	for (int32 Index = 0; Index < FMath::Min(3, Candidates.Num()); ++Index)
	{
		const FCandidate& Candidate = Candidates[Index];
		TArray<FVector> Route;
		bool bPartial = false;
		if (!FindPath(Bot->GetActorLocation(), Candidate.Point, Route, bPartial) || bPartial)
		{
			continue;
		}
		float Length = 0.f;
		for (int32 Point = 1; Point < Route.Num(); ++Point)
		{
			Length += float(FVector::Dist(Route[Point - 1], Route[Point]));
		}
		if (Length > FVector::Dist2D(Feet, Candidate.Point) * 2.f + 300.f)
		{
			continue;
		}
		OutCover = Candidate.Point;
		OutPeek = Candidate.Peek;
		bOutHasPeek = Candidate.bHasPeek;
		return true;
	}
	return false;
}

void ASGBotController::TickCover()
{
	const double Now = GetWorld()->GetTimeSeconds();
	FKnown* Enemy = FindTarget();
	if (!Enemy)
	{
		SetState(ESGBotState::Patrol, TEXT("no enemy left"));
		return;
	}
	USGHitscanWeaponComponent* Weapon = Bot->GetWeapon();
	const bool bReloading = Weapon->IsReloading();
	const int32 Ammo = Weapon->GetDisplayedAmmo();

	switch (CoverPhase)
	{
	case ECoverPhase::Moving:
		if (bMoveArrived)
		{
			SetCoverPhase(ECoverPhase::Holding);
			CoverPhaseUntil = Now + Random.FRandRange(Tuning.HoldSecondsMin, Tuning.HoldSecondsMax);
		}
		else if (!IsMoving())
		{
			SetState(Enemy->bVisible ? ESGBotState::Engage : ESGBotState::Hunt, TEXT("could not reach cover"));
		}
		break;

	case ECoverPhase::Holding:
		if (Enemy->bVisible && !bReloading && Ammo > 0 && Now - StateTime > 0.5)
		{
			// The enemy has moved to where this no longer covers.
			SetState(ESGBotState::Engage, TEXT("seen in cover"));
			return;
		}
		if (!bReloading && Ammo < Weapon->GetMagazineSize() && !Enemy->bVisible)
		{
			Weapon->RequestReload();
		}
		if (Now >= CoverPhaseUntil && !bReloading)
		{
			if (bHasPeek && BlindPeeks < 2 && MoveToPoint(PeekPoint, false))
			{
				SetCoverPhase(ECoverPhase::PeekOut);
				bSawTargetThisPeek = false;
			}
			else
			{
				// Nothing to shoot at from here: go and find them.
				SetState(ESGBotState::Hunt, TEXT("leaving cover"));
			}
		}
		break;

	case ECoverPhase::PeekOut:
		if (bMoveArrived || Enemy->bVisible)
		{
			StopMove();
			SetCoverPhase(ECoverPhase::Peeking);
			CoverPhaseUntil = Now + Random.FRandRange(Tuning.PeekSecondsMin, Tuning.PeekSecondsMax);
		}
		else if (!IsMoving())
		{
			bHasPeek = false;
			SetCoverPhase(ECoverPhase::Holding);
			CoverPhaseUntil = Now + 0.5;
		}
		break;

	case ECoverPhase::Peeking:
	{
		bSawTargetThisPeek |= Enemy->bVisible;
		const bool bHit = Now - LastDamageTime < 0.25;
		if (Now >= CoverPhaseUntil || bHit || bReloading || Ammo <= 0)
		{
			BlindPeeks = bSawTargetThisPeek ? 0 : BlindPeeks + 1;
			SetCoverPhase(ECoverPhase::PeekBack);
			if (!MoveToPoint(CoverPoint, false))
			{
				SetCoverPhase(ECoverPhase::Holding);
				CoverPhaseUntil = Now + Random.FRandRange(Tuning.HoldSecondsMin, Tuning.HoldSecondsMax);
			}
		}
		break;
	}

	case ECoverPhase::PeekBack:
		if (bMoveArrived || !IsMoving())
		{
			StopMove();
			SetCoverPhase(ECoverPhase::Holding);
			CoverPhaseUntil = Now + Random.FRandRange(Tuning.HoldSecondsMin, Tuning.HoldSecondsMax);
		}
		break;
	}
}

void ASGBotController::TickHunt()
{
	const double Now = GetWorld()->GetTimeSeconds();
	FKnown* Enemy = FindTarget();
	if (!Enemy)
	{
		BeginSearch(GoalLocation);
		return;
	}
	if (Enemy->bVisible)
	{
		SetState(ESGBotState::Engage, TEXT("found them"));
		return;
	}
	if (WantsCover() && TryEnterCover(TEXT("reloading or hurt"), Tuning.CoverSearchRadiusCm))
	{
		return;
	}

	const FVector Here = Bot->GetActorLocation();
	// New word of the enemy moves the goal, but not more than twice a second: each change is a new route.
	const bool bNewGoal = FVector::Dist(Enemy->Location, GoalLocation) > 250.f && Now >= NextGoalChangeTime;
	const bool bRetry = !IsMoving() && !bMoveArrived && Now >= NextRepathTime;
	if (bNewGoal || bRetry)
	{
		GoalLocation = Enemy->Location;
		NextRepathTime = Now + 1.0;
		NextGoalChangeTime = Now + 0.5;
		if (!MoveToPoint(GoalLocation, FVector::Dist(Here, GoalLocation) > 2000.f, /*bAllowPartial*/ true))
		{
			// Nowhere it can walk to. Stop treating the memory as a target and look around instead.
			Enemy->bNoticed = false;
			Enemy->Awareness = 0.5f;
			TargetId = 0;
			GiveUpRoute(GoalLocation);
			return;
		}
	}
	if (FVector::Dist(Here, GoalLocation) < 900.f)
	{
		// Coming up on where they were: weapon on the spot.
		LookAt(GoalLocation + FVector(0, 0, ChestAboveCentre));
	}
	if (bMoveArrived || FVector::Dist2D(Here, GoalLocation) < 150.f || Now - StateTime > 25.0)
	{
		// Nobody here. Stop treating the memory as a target; seeing them again re-notices quickly.
		Enemy->bNoticed = false;
		Enemy->Awareness = 0.5f;
		TargetId = 0;
		BeginSearch(GoalLocation);
	}
}

void ASGBotController::BeginSearch(const FVector& Around)
{
	SetState(ESGBotState::Search, TEXT("nothing here"));
	SearchAround = Around;
	SearchPoints.Reset();
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FNavLocation Point;
			if (NavSys->GetRandomReachablePointInRadius(Around, 1200.f, Point))
			{
				SearchPoints.Add(Point.Location);
			}
		}
	}
}

void ASGBotController::GiveUpRoute(const FVector& Goal)
{
	FVector Around;
	if (!ProjectToNav(Goal, Around, FVector(800.f, 800.f, 400.f)))
	{
		Around = Bot->GetActorLocation();
	}
	if (USGBotSubsystem::IsLogEnabled())
	{
		UE_LOG(LogSGBots, Log, TEXT("BOT %s no route to %s from %s in %s: searching near %s"), *GetNameSafe(Bot), *Goal.ToCompactString(), *Bot->GetActorLocation().ToCompactString(), BotStateName(State), *Around.ToCompactString());
	}
	BeginSearch(Around);
	FacePoint = Goal;
	FaceUntil = GetWorld()->GetTimeSeconds() + 1.2;
}

void ASGBotController::TickSearch()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < FaceUntil)
	{
		// Could not get to where it wanted to look: look from here first.
		LookAt(FacePoint);
		return;
	}
	if (Now < LookSoundUntil)
	{
		LookAt(LookSound + FVector(0, 0, 40.f));
	}
	if (IsMoving())
	{
		return;
	}
	if (bMoveArrived)
	{
		bMoveArrived = false;
		WaitUntil = Now + Random.FRandRange(0.8f, 1.6f);
		NextGlanceTime = Now;
		return;
	}
	if (Now < WaitUntil)
	{
		return;
	}
	if (SearchPoints.IsEmpty())
	{
		SetState(ESGBotState::Patrol, TEXT("search over"));
		return;
	}
	MoveToPoint(SearchPoints.Pop(), false, /*bAllowPartial*/ true);
}

// ---------------------------------------------------------------------------
// Movement

bool ASGBotController::ProjectToNav(const FVector& Point, FVector& OutPoint, const FVector& Extent) const
{
	const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Location;
	if (!NavSys || !NavSys->ProjectPointToNavigation(Point, Location, Extent))
	{
		return false;
	}
	OutPoint = Location.Location;
	return true;
}

bool ASGBotController::FindPath(const FVector& From, const FVector& To, TArray<FVector>& OutPoints, bool& bOutPartial) const
{
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = NavSys ? NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	if (!NavData)
	{
		return false;
	}
	// Both ends may be given at floor or capsule-centre height. The floor the point stands on is
	// looked for first, within reach of a capsule's height; only then further up and down, or a
	// point under a low roof could be taken for a point on top of it.
	const auto Project = [NavSys](const FVector& Point, FNavLocation& Out)
	{
		return NavSys->ProjectPointToNavigation(Point, Out, FVector(120.f, 120.f, 110.f)) || NavSys->ProjectPointToNavigation(Point, Out, FVector(120.f, 120.f, 250.f));
	};
	FNavLocation Start, End;
	if (!Project(From, Start) || !Project(To, End))
	{
		return false;
	}
	FPathFindingQuery Query(this, *NavData, Start.Location, End.Location);
	Query.SetAllowPartialPaths(true);
	const FPathFindingResult Result = NavSys->FindPathSync(Query);
	if (!Result.IsSuccessful() || !Result.Path.IsValid())
	{
		return false;
	}
	bOutPartial = Result.IsPartial();
	OutPoints.Reset();
	for (const FNavPathPoint& Point : Result.Path->GetPathPoints())
	{
		OutPoints.Add(Point.Location);
	}
	return OutPoints.Num() > 0;
}

bool ASGBotController::MoveToPoint(const FVector& Goal, bool bSprint, bool bAllowPartial)
{
	// A new route to much the same place is the same trip: keep counting how long the bot has been
	// stuck, or a goal that keeps shifting (sounds arriving) would never let it reach the stuck handling.
	const bool bSameTrip = bMoveActive && FVector::Dist(Goal, MoveGoal) < 600.f;
	const int32 KeptStuckCount = StuckCount;
	const FVector KeptStuckLocation = StuckCheckLocation;
	const double KeptStuckTime = NextStuckCheckTime;
	StopMove();
	TArray<FVector> Points;
	bool bPartial = false;
	if (!FindPath(Bot->GetActorLocation(), Goal, Points, bPartial) || (bPartial && !bAllowPartial))
	{
		return false;
	}
	PathPoints = MoveTemp(Points);
	// The first point is where the bot stands.
	PathIndex = PathPoints.Num() > 1 ? 1 : 0;
	MoveGoal = Goal;
	bMoveActive = true;
	bMoveSprint = bSprint;
	StuckCheckLocation = bSameTrip ? KeptStuckLocation : Bot->GetActorLocation();
	NextStuckCheckTime = bSameTrip ? KeptStuckTime : GetWorld()->GetTimeSeconds() + 0.6;
	StuckCount = bSameTrip ? KeptStuckCount : 0;
	return true;
}

void ASGBotController::StopMove()
{
	bMoveActive = false;
	bMoveArrived = false;
	PathPoints.Reset();
	PathIndex = 0;
	if (Bot)
	{
		Bot->SetSprinting(false);
	}
}

void ASGBotController::TickMove(float DeltaSeconds)
{
	if (!bMoveActive)
	{
		return;
	}
	const FVector Feet = GetFeet();
	while (PathIndex < PathPoints.Num())
	{
		const FVector& Point = PathPoints[PathIndex];
		const bool bLast = PathIndex == PathPoints.Num() - 1;
		if (FVector::Dist2D(Feet, Point) < (bLast ? 40.f : 55.f) && FMath::Abs(Feet.Z - Point.Z) < 130.f)
		{
			++PathIndex;
		}
		else
		{
			break;
		}
	}
	if (PathIndex >= PathPoints.Num())
	{
		bMoveActive = false;
		bMoveArrived = true;
		Bot->SetSprinting(false);
		return;
	}

	// The same input a player's keys give: a direction. Character Movement does the rest, so
	// acceleration, sprint rules, wading and stairs are the players'.
	FVector Direction = (PathPoints[PathIndex] - Feet).GetSafeNormal2D();
	const FVector Here = Bot->GetActorLocation();
	for (const TWeakObjectPtr<ASGCharacter>& Other : Others)
	{
		if (const ASGCharacter* Character = Other.Get())
		{
			// Shoulder past anyone in the way rather than pushing into them.
			const FVector Apart = Here - Character->GetActorLocation();
			if (Apart.Size2D() < 110.f && FMath::Abs(Apart.Z) < 150.f)
			{
				Direction += Apart.GetSafeNormal2D() * 0.7f;
			}
		}
	}
	Bot->AddMovementInput(Direction.GetSafeNormal2D(), 1.f);
	Bot->SetSprinting(bMoveSprint);

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextStuckCheckTime)
	{
		NextStuckCheckTime = Now + 0.6;
		if (FVector::Dist2D(Here, StuckCheckLocation) < 30.f)
		{
			++StuckCount;
			if (USGBotSubsystem::IsLogEnabled() && StuckCount >= 2)
			{
				UE_LOG(LogSGBots, Log, TEXT("BOT %s stuck %d in %s at %s going to %s, next point %d of %d %s: %s"), *GetNameSafe(Bot), StuckCount, BotStateName(State), *Here.ToCompactString(), *MoveGoal.ToCompactString(),
					PathIndex, PathPoints.Num(), PathPoints.IsValidIndex(PathIndex) ? *PathPoints[PathIndex].ToCompactString() : TEXT("none"),
					StuckCount == 2 ? TEXT("hop") : StuckCount >= 6 ? TEXT("giving up the move") : TEXT("routing again"));
			}
			if (StuckCount == 2)
			{
				Bot->Jump();
			}
			else if (StuckCount >= 3)
			{
				// A door shut by the Shift, or a corner cut too fine: route again from here.
				const int32 Count = StuckCount;
				const FVector Goal = MoveGoal;
				const bool bSprint = bMoveSprint;
				if (Count >= 6 || !MoveToPoint(Goal, bSprint, /*bAllowPartial*/ true))
				{
					StopMove();
					return;
				}
				StuckCount = Count;
			}
		}
		else
		{
			StuckCount = 0;
		}
		StuckCheckLocation = Here;
	}
}

// ---------------------------------------------------------------------------
// Aim and trigger

void ASGBotController::TickAim(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Eye = Bot->GetPawnViewLocation();
	FRotator View = GetControlRotation();
	View.Pitch = FRotator::NormalizeAxis(View.Pitch);
	View.Yaw = FRotator::NormalizeAxis(View.Yaw);

	// Whatever moved the view since this controller last set it was the weapon: its kick, or its
	// recovery after a burst handing some of that back. The bot does not cancel a kick the instant it
	// happens. It owes it ("debt") and pulls it back over a time its RecoilControl sets, so sustained
	// fire climbs, and climbs more for a worse shot. Without the debt is where the bot means to point.
	//
	// Only movement soon after a shot is a kick. Later the weapon is settling: that cancels what is
	// still owed and is otherwise undone at once, as it would never have happened to a player whose
	// pull the weapon had seen (it only sees net movement, so a bot steering up while paying down is
	// not credited, and without this its view sagged under the target after every burst).
	const USGHitscanWeaponComponent* AimWeapon = Bot->GetWeapon();
	if (const int32 ShotsNow = AimWeapon->GetClientStats().ShotsFired; ShotsNow != AimSeenShots)
	{
		AimSeenShots = ShotsNow;
		LastShotSeenTime = Now;
	}
	const bool bFromShot = Now - LastShotSeenTime < AimWeapon->GetStats().RecoilRecoveryDelay;
	const FVector2D Moved = bHasLastSetView ? FVector2D(FRotator::NormalizeAxis(View.Pitch - LastSetView.Pitch), FRotator::NormalizeAxis(View.Yaw - LastSetView.Yaw)) : FVector2D::ZeroVector;
	// Where the bot was steering is untouched by anything the weapon did.
	FRotator Steered(View.Pitch - (RecoilDebt.X + Moved.X), FRotator::NormalizeAxis(View.Yaw - (RecoilDebt.Y + Moved.Y)), 0.f);
	RecoilDebt.X = SGBotMath::StepRecoilDebt(float(RecoilDebt.X), float(Moved.X), DeltaSeconds, Tuning.RecoilControl, bFromShot);
	RecoilDebt.Y = SGBotMath::StepRecoilDebt(float(RecoilDebt.Y), float(Moved.Y), DeltaSeconds, Tuning.RecoilControl, bFromShot);
	BurstPeakClimb = FMath::Max(BurstPeakClimb, float(RecoilDebt.X));

	AimErrorScale = FMath::FInterpConstantTo(AimErrorScale, 1.f, DeltaSeconds, FMath::Max(0.f, Tuning.AimErrorFirstScale - 1.f) / FMath::Max(0.05f, Tuning.AimSettleSeconds));
	Flinch = FMath::FInterpTo(Flinch, 0.f, DeltaSeconds, 4.f);

	const FKnown* Enemy = FindTarget();
	const bool bRunning = bMoveActive && bMoveSprint;
	bAimingAtTarget = false;
	bool bOnEnemy = false;
	bool bWantsAds = false;
	// How fast the aim point is turning past, for the view to keep up with a target that moves.
	float YawRate = 0.f, PitchRate = 0.f;
	FRotator Desired(0.f, BaseYaw, 0.f);

	if (Enemy && !bRunning && (Enemy->bVisible || State == ESGBotState::Engage || State == ESGBotState::Cover))
	{
		// The enemy as the bot believes it to be: where it is when in sight, where it was when not.
		float Height = ChestAboveCentre;
		AimDistance = float(FVector::Dist(Eye, Enemy->Location));
		if (Enemy->bVisible)
		{
			if (!Enemy->bChestVisible)
			{
				Height = HeadAboveCentre;
			}
			else if (Enemy->bHeadVisible && bGoForHead && AimDistance < Tuning.HeadshotRangeCm)
			{
				Height = HeadAboveCentre - 2.f;
			}
		}
		const FVector ToAimPoint = Enemy->Location + FVector(0, 0, Height) - Eye;
		Desired = ToAimPoint.Rotation();
		bOnEnemy = true;
		bAimingAtTarget = Enemy->bVisible || Now - Enemy->LastSeenTime < 0.3;
		// Sights slow a walk to a creep: not while closing the distance, and not on the way to cover.
		const bool bCoveringGround = (State == ESGBotState::Engage && bMoveActive) || (State == ESGBotState::Cover && CoverPhase == ECoverPhase::Moving);
		bWantsAds = AimDistance > Tuning.AdsRangeCm && !bCoveringGround;
		if (Enemy->bVisible)
		{
			// Only someone in sight can be followed; a remembered position does not move.
			SGBotMath::AngularRates(ToAimPoint, Enemy->Velocity - Bot->GetVelocity(), YawRate, PitchRate);
		}

		// The error wanders rather than jitters: two slow waves per axis, out of step with each other
		// and different for every bot. It grows with the target's sideways speed, the bot's own
		// movement, a fresh target and being hit.
		const FVector Line = (Enemy->Location - Eye).GetSafeNormal();
		const float Sideways = Enemy->bVisible ? float((Enemy->Velocity - Line * FVector::DotProduct(Enemy->Velocity, Line)).Size()) : 0.f;
		float Error = Tuning.AimErrorDeg * AimErrorScale * (1.f + Tuning.AimErrorPerTargetSpeed * Sideways / 100.f);
		Error *= Bot->GetVelocity().Size2D() > 100.f ? Tuning.AimErrorMovingScale : 1.f;
		Error += Flinch;
		const float Time = float(Now);
		Desired.Yaw += Error * (FMath::Sin(Time * 1.7f + NoisePhase.X) + 0.5f * FMath::Sin(Time * 4.3f + NoisePhase.Y)) / 1.5f;
		Desired.Pitch += Error * 0.6f * (FMath::Sin(Time * 1.3f + NoisePhase.Y) + 0.5f * FMath::Sin(Time * 3.7f + NoisePhase.X)) / 1.5f;
	}
	else if (bHasLookPoint)
	{
		Desired = (LookPoint - Eye).Rotation();
	}
	else if (bMoveActive && PathPoints.IsValidIndex(PathIndex))
	{
		// Look where the route goes, a few metres ahead, at eye height.
		FVector Ahead = PathPoints[PathIndex];
		float Remaining = 400.f - float(FVector::Dist2D(GetFeet(), Ahead));
		for (int32 Index = PathIndex + 1; Index < PathPoints.Num() && Remaining > 0.f; ++Index)
		{
			Remaining -= float(FVector::Dist(Ahead, PathPoints[Index]));
			Ahead = PathPoints[Index];
		}
		const FVector Offset = Ahead + FVector(0, 0, CapsuleHalfHeight + EyeAboveCentre) - Eye;
		if (Offset.SizeSquared2D() > FMath::Square(60.f))
		{
			Desired = Offset.Rotation();
			// Level on stairs rather than staring at the treads.
			Desired.Pitch = FMath::Clamp(Desired.Pitch, -25.f, 25.f);
		}
	}

	if (!bOnEnemy)
	{
		BaseYaw = Desired.Yaw;
		// Every few seconds, a look to one side: at a walk or standing, never mid-sprint.
		if (!bRunning)
		{
			if (Now >= NextGlanceTime)
			{
				NextGlanceTime = Now + Random.FRandRange(2.5f, 6.f);
				GlanceUntil = Now + Random.FRandRange(0.5f, 1.f);
				GlanceYaw = Random.FRandRange(35.f, 80.f) * (Random.FRand() < 0.5f ? -1.f : 1.f);
			}
			if (Now < GlanceUntil)
			{
				Desired.Yaw += GlanceYaw;
			}
		}
	}
	else
	{
		BaseYaw = View.Yaw;
	}

	DesiredAim = Desired;
	// Snapping onto an enemy is quick; looking around is unhurried.
	const float Smoothing = bOnEnemy ? Tuning.AimSmoothingSeconds : 0.22f;
	const float TopSpeed = bOnEnemy ? Tuning.TurnSpeedDegPerSec : Tuning.TurnSpeedDegPerSec * 0.6f;
	Steered.Yaw = SGBotMath::TrackAngle(Steered.Yaw, Desired.Yaw, YawRate, DeltaSeconds, Smoothing, TopSpeed, Tuning.TrackingLead);
	Steered.Pitch = SGBotMath::TrackAngle(Steered.Pitch, FRotator::NormalizeAxis(Desired.Pitch), PitchRate, DeltaSeconds, Smoothing, TopSpeed, Tuning.TrackingLead);
	// The view is where the bot steers plus the kick it still owes.
	View.Yaw = FRotator::NormalizeAxis(Steered.Yaw + RecoilDebt.Y);
	View.Pitch = FMath::Clamp(Steered.Pitch + RecoilDebt.X, -80.f, 80.f);
	View.Roll = 0.f;
	SetControlRotation(View);
	LastSetView = GetControlRotation();
	bHasLastSetView = true;

	if (AfterBurstUntil > 0.0)
	{
		AfterBurstMinDebt = FMath::Min(AfterBurstMinDebt, float(RecoilDebt.X));
		AfterBurstMinPitchOff = FMath::Min(AfterBurstMinPitchOff, FRotator::NormalizeAxis(float(View.Pitch) - float(Desired.Pitch)));
		if (Now >= AfterBurstUntil)
		{
			LogAfterBurst();
		}
	}

	Bot->SetAiming(bWantsAds);
}

void ASGBotController::LogAfterBurst()
{
	// minPitchOff is the lowest the view got relative to where the bot meant to point, in the second
	// after a burst (or until the next one): well below zero would mean the weapon's recovery dragged it under.
	if (AfterBurstUntil > 0.0 && USGBotSubsystem::IsBurstLogEnabled())
	{
		UE_LOG(LogSGBots, Log, TEXT("BOTAIM %s %s after burst shots=%d minClimb=%.2f minPitchOff=%.2f"), *GetNameSafe(Bot), *Profile, AfterBurstShots, AfterBurstMinDebt, AfterBurstMinPitchOff);
	}
	AfterBurstUntil = 0.0;
}

bool ASGBotController::IsFriendInLineOfFire(const FVector& From, const FVector& To) const
{
	for (const TWeakObjectPtr<ASGCharacter>& Friend : Friends)
	{
		const ASGCharacter* Character = Friend.Get();
		if (!Character || Character->IsDead())
		{
			continue;
		}
		double Along = 0.0;
		if (SGBotMath::DistanceToSegment(Character->GetActorLocation(), From, To, &Along) < 70.0 && Along > 50.0)
		{
			return true;
		}
	}
	return false;
}

void ASGBotController::TickTrigger()
{
	USGHitscanWeaponComponent* Weapon = Bot->GetWeapon();
	const double Now = GetWorld()->GetTimeSeconds();
	const FKnown* Enemy = FindTarget();
	const int32 Ammo = Weapon->GetDisplayedAmmo();
	const bool bReloading = Weapon->IsReloading();

	// Fire when the bot believes it is on target: its view within a body's width of where it means
	// to hit. Its aim error and the weapon's cone and recoil decide whether the round lands.
	bool bCanShoot = false;
	if (Enemy && bAimingAtTarget && !bReloading && Ammo > 0 && !(bMoveActive && bMoveSprint))
	{
		const FVector Eye = Bot->GetPawnViewLocation();
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(GetControlRotation().Vector(), DesiredAim.Vector())), -1.f, 1.f)));
		// Twice as loose mid-burst, or the weapon's own kick would end every burst after a round or two.
		bCanShoot = Off < SGBotMath::FireConeDeg(AimDistance) * (bFiring ? 2.f : 1.f) && !IsFriendInLineOfFire(Eye, Enemy->Location);
	}
	if (bCanShoot)
	{
		OffTargetSince = -1.0;
	}
	else if (OffTargetSince < 0.0)
	{
		OffTargetSince = Now;
	}

	if (bFiring)
	{
		const int32 Fired = Weapon->GetClientStats().ShotsFired - BurstStartShots;
		if (Fired >= BurstShotsLeft || bReloading || Ammo <= 0 || (!bCanShoot && Now - OffTargetSince > 0.12))
		{
			Weapon->StopFire();
			bFiring = false;
			if (USGBotSubsystem::IsBurstLogEnabled())
			{
				const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(GetControlRotation().Vector(), DesiredAim.Vector())), -1.f, 1.f)));
				UE_LOG(LogSGBots, Log, TEXT("BOTAIM %s %s burst shots=%d of %d hits=%d range=%.0f climb=%.2f peakClimb=%.2f yawDebt=%.2f offAim=%.2f why=%s"), *GetNameSafe(Bot), *Profile, Fired, BurstShotsLeft, Weapon->GetClientStats().ConfirmedHits - BurstStartHits, AimDistance,
					RecoilDebt.X, BurstPeakClimb, RecoilDebt.Y, Off, Fired >= BurstShotsLeft ? TEXT("done") : bReloading || Ammo <= 0 ? TEXT("empty") : TEXT("off target"));
			}
			if (Enemy && Enemy->bVisible)
			{
				// Watch the view through the weapon's recovery, while there is still a target to measure against.
				AfterBurstUntil = Now + 1.0;
				AfterBurstShots = Fired;
				AfterBurstMinDebt = float(RecoilDebt.X);
				AfterBurstMinPitchOff = 0.f;
			}
			const float Range = FMath::Clamp(AimDistance / 4000.f, 0.f, 1.f);
			NextBurstTime = Now + FMath::Lerp(Tuning.BurstPauseNear, Tuning.BurstPauseFar, Range) * Random.FRandRange(0.7f, 1.4f);
		}
	}
	else if (bCanShoot && Now >= NextBurstTime)
	{
		int32 Min = 1, Max = 3;
		SGBotMath::BurstShots(AimDistance, Min, Max);
		BurstShotsLeft = Random.RandRange(Min, Max);
		BurstStartShots = Weapon->GetClientStats().ShotsFired;
		BurstStartHits = Weapon->GetClientStats().ConfirmedHits;
		BurstPeakClimb = float(RecoilDebt.X);
		LogAfterBurst();
		Weapon->StartFire();
		bFiring = true;
	}

	if (!bFiring && !bReloading)
	{
		// Empty: reload now. Half empty with nobody about: reload while it is quiet.
		if (Ammo <= 0 || (!Enemy && Ammo < Weapon->GetMagazineSize() / 2 && Now - LastCombatTime > 3.0))
		{
			Weapon->RequestReload();
		}
	}
}

// ---------------------------------------------------------------------------
// Debug

FColor ASGBotController::GetDebugColor() const
{
	return State == ESGBotState::Engage ? FColor::Red : State == ESGBotState::Cover ? FColor::Cyan
		: State == ESGBotState::Hunt ? FColor::Orange : State == ESGBotState::Patrol ? FColor::Green : FColor::Yellow;
}

void ASGBotController::DrawDebug() const
{
#if !UE_BUILD_SHIPPING
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !Bot)
	{
		return;
	}
	const FVector Here = Bot->GetActorLocation();
	// The label over the bot's head (Describe) is drawn by USGBotSubsystem on the HUD's own canvas.
	const FColor Color = GetDebugColor();
	if (bMoveActive)
	{
		FVector Last = GetFeet();
		for (int32 Index = PathIndex; Index < PathPoints.Num(); ++Index)
		{
			DrawDebugLine(World, Last + FVector(0, 0, 10.f), PathPoints[Index] + FVector(0, 0, 10.f), Color, false, -1.f, 0, 3.f);
			Last = PathPoints[Index];
		}
	}
	for (const FKnown& K : Known)
	{
		if (K.bNoticed)
		{
			// Where the bot believes each enemy is.
			DrawDebugSphere(World, K.Location, 30.f, 8, K.bVisible ? FColor::Red : FColor::Orange, false, -1.f, 0, 1.5f);
			DrawDebugLine(World, Here, K.Location, K.bVisible ? FColor::Red : FColor::Orange, false, -1.f, 0, 1.f);
		}
	}
	if (State == ESGBotState::Cover)
	{
		DrawDebugBox(World, CoverPoint + FVector(0, 0, 90.f), FVector(30.f, 30.f, 90.f), FColor::Cyan, false, -1.f, 0, 2.f);
		if (bHasPeek)
		{
			DrawDebugBox(World, PeekPoint + FVector(0, 0, 90.f), FVector(20.f, 20.f, 90.f), FColor::Blue, false, -1.f, 0, 1.5f);
		}
	}
	if (bHasSound)
	{
		DrawDebugSphere(World, SoundLocation, 40.f, 6, FColor::Yellow, false, -1.f, 0, 1.f);
	}
#endif
}
