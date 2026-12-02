#include "SGHitscanWeaponComponent.h"

#include "DrawDebugHelpers.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "SGGameMode.h"
#include "SGHealthComponent.h"
#include "SGHitboxComponent.h"
#include "SGLagCompensationSubsystem.h"
#include "SGNetTimeline.h"
#include "SGTuning.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGWeapon, Log, All);

namespace SGWeaponCVars
{
	static int32 LogShots = 1;
	static FAutoConsoleVariableRef CVarLogShots(TEXT("sg.Weapon.LogShots"), LogShots,
		TEXT("Server: log every shot with its view-time verdict, rewind and hit result."));
}

USGHitscanWeaponComponent::FOnShotFx USGHitscanWeaponComponent::OnShotFx;

USGHitscanWeaponComponent::USGHitscanWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After remote players have been placed at the render frame (TG_PrePhysics), so shots test what was drawn.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);
}

void USGHitscanWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(USGHitscanWeaponComponent, Ammo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(USGHitscanWeaponComponent, bReloading, COND_OwnerOnly);
}

void USGHitscanWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	SGTuning::Load(FString::Printf(TEXT("Weapons/%s.json"), *TuningName), Stats);
	Stats.MagazineSize = FMath::Max(1, Stats.MagazineSize);
	Stats.RoundsPerMinute = FMath::Max(1.f, Stats.RoundsPerMinute);

	LocalAmmo = Stats.MagazineSize;
	if (GetOwner()->HasAuthority())
	{
		Ammo = Stats.MagazineSize;
		FireTokens = Stats.BurstAllowance;
		LastTokenTime = GetWorld()->GetTimeSeconds();
	}
}

bool USGHitscanWeaponComponent::IsLocallyControlled() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled();
}

bool USGHitscanWeaponComponent::GetEyes(FVector& OutLocation, FRotator& OutRotation) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return false;
	}
	OutLocation = Pawn->GetPawnViewLocation();
	OutRotation = Pawn->GetViewRotation();
	return true;
}

double USGHitscanWeaponComponent::TraceWorld(const FVector& Origin, const FVector& Direction, double MaxDistance) const
{
	// World geometry only. Players are tested through hitboxes, never through physics bodies.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SGHitscanWorld), /*bTraceComplex*/ false, GetOwner());

	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Origin + Direction * MaxDistance, Objects, Params))
	{
		return Hit.Distance;
	}
	return MaxDistance;
}

void USGHitscanWeaponComponent::DrawShot(const FVector& Origin, const FVector& End, bool bPredictedHit) const
{
#if ENABLE_DRAW_DEBUG
	// Graybox stand-ins for tracer and impact VFX. The shooter's own tracer starts at the gun, not the eye.
	FVector Start = Origin;
	FVector Eyes;
	FRotator View;
	if (IsLocallyControlled() && GetEyes(Eyes, View))
	{
		Start = Eyes + View.RotateVector(FVector(80.f, 16.f, -17.f));
	}
	DrawDebugLine(GetWorld(), Start, End, bPredictedHit ? FColor(255, 80, 40) : FColor(255, 220, 120), false, 0.08f, 0, 0.f);
	DrawDebugPoint(GetWorld(), End, bPredictedHit ? 14.f : 7.f, bPredictedHit ? FColor::Red : FColor::White, false, 0.4f);
#endif
}

void USGHitscanWeaponComponent::StartFire()
{
	if (!bWantsToFire)
	{
		// A fresh trigger pull fires now, not a backlog of shots since the last one.
		NextShotTime = FMath::Max(NextShotTime, GetWorld()->GetTimeSeconds());
	}
	bWantsToFire = true;
}

void USGHitscanWeaponComponent::StopFire()
{
	bWantsToFire = false;
}

void USGHitscanWeaponComponent::RequestReload()
{
	if (bLocalReloading || LocalAmmo >= Stats.MagazineSize || !IsLocallyControlled())
	{
		return;
	}
	bLocalReloading = true;
	GetWorld()->GetTimerManager().SetTimer(LocalReloadTimer, this, &USGHitscanWeaponComponent::FinishLocalReload, Stats.ReloadSeconds, false);
	ServerReload();
}

void USGHitscanWeaponComponent::FinishLocalReload()
{
	bLocalReloading = false;
	LocalAmmo = Stats.MagazineSize;
}

void USGHitscanWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsLocallyControlled())
	{
		return;
	}
	if (const USGHealthComponent* Health = GetOwner()->FindComponentByClass<USGHealthComponent>(); Health && Health->IsDead())
	{
		bWantsToFire = false;
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const double Interval = 60.0 / Stats.RoundsPerMinute;
	if (!bWantsToFire || bLocalReloading)
	{
		NextShotTime = FMath::Max(NextShotTime, Now);
		return;
	}

	// At most one shot per frame, and no catch-up burst after a hitch: the server's fire-rate bucket
	// holds one and a half shots, so bunched shots would be rejected.
	if (Now >= NextShotTime)
	{
		if (LocalAmmo <= 0)
		{
			RequestReload();
			return;
		}
		FireLocalShot();
		NextShotTime = FMath::Max(NextShotTime + Interval, Now + Interval - 1.0 / 60.0);
	}
}

void USGHitscanWeaponComponent::FireLocalShot()
{
	FVector Origin;
	FRotator Rotation;
	if (!GetEyes(Origin, Rotation))
	{
		return;
	}
	const FVector Direction = Rotation.Vector();
	const double WorldDistance = TraceWorld(Origin, Direction, Stats.RangeCm);

	FSGShotRequest Shot;
	Shot.ShotId = NextShotId++;
	Shot.Origin = Origin;
	Shot.Direction = Direction;

	const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>();
	if (Timeline && Timeline->GetLatestReceivedFrame() != INDEX_NONE)
	{
		Shot.ClaimedAckFrame = Timeline->GetLatestReceivedFrame();
		Shot.RenderFrameOffset = float(Timeline->GetRenderFrame() - Shot.ClaimedAckFrame);
	}

	// Predict against remote players exactly where they are drawn this frame.
	double EndDistance = WorldDistance;
	bool bPredictedHit = false;
	if (const USGLagCompensationSubsystem* LagComp = GetWorld()->GetSubsystem<USGLagCompensationSubsystem>())
	{
		if (const TOptional<FSGRewindHit> Hit = LagComp->TraceCurrentHitboxes(Origin, Direction, WorldDistance, GetOwner()))
		{
			bPredictedHit = true;
			EndDistance = Hit->Distance;
			Shot.PredictedHitbox = Hit->Hitbox.Get();
			Shot.PredictedHitboxLocation = Hit->HitboxTransform.GetLocation();
		}
	}

	--LocalAmmo;
	++ClientStats.ShotsFired;
	ClientStats.PredictedHits += bPredictedHit ? 1 : 0;
	DrawShot(Origin, Origin + Direction * EndDistance, bPredictedHit);
	OnShotFx.Broadcast(this, Origin, Origin + Direction * EndDistance, bPredictedHit);

	ServerFire(Shot);
}

void USGHitscanWeaponComponent::ServerFire_Implementation(const FSGShotRequest& Shot)
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	UWorld* World = GetWorld();
	if (!Pawn || !World)
	{
		return;
	}
	const USGHealthComponent* OwnHealth = Pawn->FindComponentByClass<USGHealthComponent>();
	if (OwnHealth && OwnHealth->IsDead())
	{
		return;
	}

	// Fire rate: token bucket, refilled at the weapon's rate, so bunched packets are fine but a
	// sustained rate above the weapon's is not.
	const double Now = World->GetTimeSeconds();

	// Client and server reload timers run independently; a shot arriving within two ticks of the
	// server's reload end is the client's first shot after its own reload finished.
	if (bReloading && ServerReloadEndTime - Now <= 2.0 / 60.0)
	{
		World->GetTimerManager().ClearTimer(ServerReloadTimer);
		FinishServerReload();
	}

	FireTokens = FMath::Min<double>(Stats.BurstAllowance, FireTokens + (Now - LastTokenTime) * Stats.RoundsPerMinute / 60.0);
	LastTokenTime = Now;
	// A quarter-shot of slack absorbs arrival jitter; the debt is repaid by the refill, so the
	// sustained rate still cannot exceed the weapon's.
	if (FireTokens < 0.75 || bReloading || Ammo <= 0)
	{
		UE_LOG(LogSGWeapon, Warning, TEXT("Shot %d from %s rejected: tokens %.2f, reloading %d, ammo %d"), Shot.ShotId, *GetNameSafe(Pawn), FireTokens, bReloading, Ammo);
		LogRejectedShot(Shot, TEXT("RejectedFireRateOrAmmo"));
		return;
	}
	FireTokens -= 1.0;
	--Ammo;

	// Origin must be near where the server has the shooter's eyes.
	FVector ServerEyes;
	FRotator ServerRotation;
	GetEyes(ServerEyes, ServerRotation);
	const FVector Origin = Shot.Origin;
	if (FVector::Dist(Origin, ServerEyes) > Stats.MaxOriginErrorCm)
	{
		UE_LOG(LogSGWeapon, Warning, TEXT("Shot %d from %s rejected: origin %.0f cm from server eyes"), Shot.ShotId, *GetNameSafe(Pawn), FVector::Dist(Origin, ServerEyes));
		LogRejectedShot(Shot, TEXT("RejectedOrigin"));
		return;
	}
	// The claimed origin must also be reachable from the server's eyes without passing through
	// geometry, or a client could fire from the far side of a thin wall.
	if (TraceWorld(ServerEyes, (Origin - ServerEyes).GetSafeNormal(), FVector::Dist(Origin, ServerEyes)) < FVector::Dist(Origin, ServerEyes) - 1.0)
	{
		UE_LOG(LogSGWeapon, Warning, TEXT("Shot %d from %s rejected: origin behind geometry"), Shot.ShotId, *GetNameSafe(Pawn));
		LogRejectedShot(Shot, TEXT("RejectedOriginBlocked"));
		return;
	}
	const FVector Direction = FVector(Shot.Direction).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	// View time from the server's own ack bookkeeping; the client's claim only refines it within a tick.
	USGLagCompensationSubsystem* LagComp = World->GetSubsystem<USGLagCompensationSubsystem>();
	const USGNetTimeline* Timeline = World->GetSubsystem<USGNetTimeline>();
	if (!LagComp || !Timeline)
	{
		return;
	}
	const ASGGameMode* GameMode = World->GetAuthGameMode<ASGGameMode>();
	const float MaxRewind = GameMode ? GameMode->GetMaxRewindSeconds() : 0.2f;
	const UNetConnection* Connection = Pawn->GetNetConnection();
	if (!FMath::IsFinite(Shot.RenderFrameOffset) || FMath::Abs(Shot.RenderFrameOffset) > 60.f)
	{
		LogRejectedShot(Shot, TEXT("RejectedBadClaim"));
		return;
	}
	const double ClaimedRender = Shot.ClaimedAckFrame + double(Shot.RenderFrameOffset);
	const FSGViewTimeResult View = LagComp->ResolveShotViewTime(Connection, Shot.ClaimedAckFrame, ClaimedRender, MaxRewind);

	if (!View.IsAccepted())
	{
		MulticastShotFx(Origin, Origin + Direction * TraceWorld(Origin, Direction, Stats.RangeCm), false);
		UE_LOG(LogSGWeapon, Warning, TEXT("Shot %d from %s view time %s: claimed ack %d render %.2f, expected render %.2f, last frame %d"),
			Shot.ShotId, *GetNameSafe(Pawn), LexToString(View.Verdict), Shot.ClaimedAckFrame, ClaimedRender, View.ExpectedRenderFrame, Timeline->GetLastCompletedFrame());
		LogRejectedShot(Shot, LexToString(View.Verdict));
		return;
	}

	const double LatestFrame = Timeline->GetLastCompletedFrame();
	const double EvalFrame = USGLagCompensationSubsystem::IsRewindEnabled() ? View.RewindFrame : LatestFrame;
	const double WorldDistance = TraceWorld(Origin, Direction, Stats.RangeCm);
	const TOptional<FSGRewindHit> Hit = LagComp->TraceHitboxes(EvalFrame, Origin, Direction, WorldDistance, Pawn);
	// Everyone else draws (and hears) the shot stopping where it really stopped.
	MulticastShotFx(Origin, Origin + Direction * (Hit.IsSet() ? Hit->Distance : WorldDistance), Hit.IsSet());
	// For the log: the same shot against the latest frame, taken before damage can kill the target.
	const bool bWouldHitUnrewound = SGWeaponCVars::LogShots && LagComp->TraceHitboxes(LatestFrame, Origin, Direction, WorldDistance, Pawn).IsSet();

	float Damage = 0.f;
	bool bKilled = false;
	bool bHeadshot = false;
	if (Hit.IsSet() && Hit->Hitbox.IsValid())
	{
		USGHitboxComponent* Hitbox = Hit->Hitbox.Get();
		bHeadshot = Hitbox->DamageMultiplier > 1.f;
		if (USGHealthComponent* VictimHealth = Hitbox->GetOwner()->FindComponentByClass<USGHealthComponent>())
		{
			Damage = VictimHealth->ApplyDamage(Stats.Damage * Hitbox->DamageMultiplier, Pawn->GetController());
			bKilled = VictimHealth->IsDead();
		}
		ClientConfirmHit(Shot.ShotId, Damage, bHeadshot, bKilled);
	}

	if (SGWeaponCVars::LogShots)
	{
		// Same shot against the unrewound world, and how far the rewound hitbox is from where the
		// client drew it: the two numbers that show whether lag compensation is doing its job.
		FString SeenError = TEXT("n/a");
		bool bPredictedTargetDead = false;
		if (const USGHitboxComponent* Predicted = Shot.PredictedHitbox.Get())
		{
			const USGHealthComponent* TargetHealth = Predicted->GetOwner()->FindComponentByClass<USGHealthComponent>();
			bPredictedTargetDead = TargetHealth && TargetHealth->IsDead();
			FTransform Rewound;
			if (LagComp->GetHitboxTransformAt(Predicted, View.RewindFrame, Rewound))
			{
				SeenError = FString::Printf(TEXT("%.1f"), FVector::Dist(Rewound.GetLocation(), FVector(Shot.PredictedHitboxLocation)));
			}
		}
		UE_LOG(LogSGWeapon, Log, TEXT("SHOT shooter=%s id=%d verdict=%s rewindMs=%.1f rtt=%.0f claimedRender=%.2f expectedRender=%.2f ackFallback=%d lagComp=%d predicted=%d hit=%d unrewoundHit=%d seenErrCm=%s targetDead=%d dmg=%.0f head=%d kill=%d"),
			*GetNameSafe(Pawn), Shot.ShotId, LexToString(View.Verdict), View.RewindSeconds * 1000.0, Connection ? Connection->AvgLag * 1000.0 : 0.0,
			ClaimedRender, View.ExpectedRenderFrame, View.bUsedRoundTripFallback, USGLagCompensationSubsystem::IsRewindEnabled(),
			Shot.PredictedHitbox != nullptr, Hit.IsSet(), bWouldHitUnrewound, *SeenError, bPredictedTargetDead, Damage, bHeadshot, bKilled);
	}
}

void USGHitscanWeaponComponent::LogRejectedShot(const FSGShotRequest& Shot, const TCHAR* Verdict) const
{
	if (SGWeaponCVars::LogShots)
	{
		UE_LOG(LogSGWeapon, Log, TEXT("SHOT shooter=%s id=%d verdict=%s predicted=%d hit=0"), *GetNameSafe(GetOwner()), Shot.ShotId, Verdict, Shot.PredictedHitbox != nullptr);
	}
}

void USGHitscanWeaponComponent::ServerReload_Implementation()
{
	if (bReloading || Ammo >= Stats.MagazineSize)
	{
		return;
	}
	bReloading = true;
	ServerReloadEndTime = GetWorld()->GetTimeSeconds() + Stats.ReloadSeconds;
	GetWorld()->GetTimerManager().SetTimer(ServerReloadTimer, this, &USGHitscanWeaponComponent::FinishServerReload, Stats.ReloadSeconds, false);
}

void USGHitscanWeaponComponent::FinishServerReload()
{
	bReloading = false;
	Ammo = Stats.MagazineSize;
}

void USGHitscanWeaponComponent::OnRep_Ammo()
{
	// Adopt the server's count only when no shots of ours can still be in flight.
	if (!bWantsToFire && !bLocalReloading && GetWorld()->GetTimeSeconds() - NextShotTime > 0.5)
	{
		LocalAmmo = Ammo;
	}
}

void USGHitscanWeaponComponent::ClientConfirmHit_Implementation(int32 ShotId, float Damage, bool bHeadshot, bool bKilled)
{
	++ClientStats.ConfirmedHits;
	ClientStats.ConfirmedKills += bKilled ? 1 : 0;
	ClientStats.LastConfirmedHitTime = GetWorld()->GetTimeSeconds();
	ClientStats.bLastConfirmedHeadshot = bHeadshot;
}

void USGHitscanWeaponComponent::MulticastShotFx_Implementation(FVector_NetQuantize Origin, FVector_NetQuantize End, bool bHitPlayer)
{
	if (GetNetMode() == NM_DedicatedServer || IsLocallyControlled())
	{
		return;
	}
	DrawShot(Origin, End, false);
	OnShotFx.Broadcast(this, Origin, End, bHitPlayer);
}
