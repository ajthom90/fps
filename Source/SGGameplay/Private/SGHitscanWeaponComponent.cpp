#include "SGHitscanWeaponComponent.h"

#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "Math/RandomStream.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGGameMode.h"
#include "SGHealthComponent.h"
#include "SGHitboxComponent.h"
#include "SGLagCompensationSubsystem.h"
#include "SGNetTimeline.h"
#include "SGNoiseSubsystem.h"
#include "SGTuning.h"
#include "SGWeaponViewComponent.h"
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

double USGHitscanWeaponComponent::TraceWorld(const FVector& Origin, const FVector& Direction, double MaxDistance, FHitResult* OutHit) const
{
	// World geometry only. Players are tested through hitboxes, never through physics bodies.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SGHitscanWorld), /*bTraceComplex*/ false, GetOwner());

	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Origin + Direction * MaxDistance, Objects, Params);
	if (OutHit)
	{
		*OutHit = Hit;
	}
	return bHit ? Hit.Distance : MaxDistance;
}

float USGHitscanWeaponComponent::GetCurrentSpreadDeg() const
{
	const ASGCharacter* Character = Cast<ASGCharacter>(GetOwner());
	const USGCharacterMovementComponent* Movement = Character ? Character->GetSGMovement() : nullptr;
	if (!Movement || !bSpreadEnabled)
	{
		return 0.f;
	}
	const float SpeedFraction = FMath::Clamp(Movement->Velocity.Size2D() / FMath::Max(1.f, Movement->GetTuning().WalkSpeed), 0.f, 1.5f);
	const float Air = Movement->IsFalling() ? Stats.AirSpreadDeg : 0.f;
	const float Hip = Stats.HipSpreadDeg + Stats.MoveSpreadDeg * SpeedFraction + Air + Bloom;
	const float Aimed = Stats.AdsSpreadDeg + Stats.AdsMoveSpreadDeg * SpeedFraction + Air + Bloom * 0.3f;
	return FMath::Lerp(Hip, Aimed, AdsAlpha);
}

void USGHitscanWeaponComponent::AddRecoilForShot()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastShotTime > Stats.RecoilResetSeconds)
	{
		BurstShotIndex = 0;
	}
	auto PatternAt = [this](const TArray<float>& Pattern, int32 Index, float Default)
	{
		if (Pattern.IsEmpty())
		{
			return Default;
		}
		if (Index >= Pattern.Num())
		{
			const int32 LoopStart = FMath::Clamp(Stats.RecoilLoopStart, 0, Pattern.Num() - 1);
			Index = LoopStart + (Index - Pattern.Num()) % (Pattern.Num() - LoopStart);
		}
		return Pattern[Index];
	};
	const float Scale = FMath::Lerp(1.f, Stats.AdsRecoilScale, AdsAlpha);
	RecoilPending += FVector2D(PatternAt(Stats.RecoilPitchPattern, BurstShotIndex, 0.6f), PatternAt(Stats.RecoilYawPattern, BurstShotIndex, 0.f)) * double(Scale);
	Bloom = FMath::Min(Stats.BloomMaxDeg, Bloom + Stats.BloomPerShotDeg);
	++BurstShotIndex;
	LastShotTime = Now;
}

void USGHitscanWeaponComponent::UpdateHandling(float DeltaTime)
{
	ASGCharacter* Character = Cast<ASGCharacter>(GetOwner());
	USGCharacterMovementComponent* Movement = Character ? Character->GetSGMovement() : nullptr;
	AController* Controller = Character ? Character->GetController() : nullptr;
	if (!Movement || !Controller)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();

	// Aiming and firing both end a sprint. Aim and sprint are predicted moves, so the server slows
	// the player on the same tick the client does.
	// Working a crew station takes both hands: no aiming or sprinting, and the weapon comes back up
	// afterwards as it does out of a sprint.
	const bool bHandsBusy = Character->IsUsingStation();
	const bool bAiming = bAimHeld && !bLocalReloading && !Character->IsDead() && !bHandsBusy;
	Movement->SetWantsToAim(bAiming);
	Movement->SetWantsToSprint(Character->IsSprintHeld() && !bAiming && !bWantsToFire && !bHandsBusy);
	if (Movement->IsSprinting() || bHandsBusy)
	{
		LastSprintTime = Now;
	}
	const bool bRaised = bAiming && Now - LastSprintTime >= Stats.SprintOutSeconds;
	AdsAlpha = FMath::FInterpConstantTo(AdsAlpha, bRaised ? 1.f : 0.f, DeltaTime, 1.f / FMath::Max(0.01f, Stats.AdsSeconds));
	Bloom = FMath::Max(0.f, Bloom - Stats.BloomDecayDegPerSec * DeltaTime);

	// Recoil moves the real view, so the next shot goes where the weapon now points and the player
	// controls it by pulling against it. Whatever the player pulls back is theirs to keep: only the
	// kick they did not counter settles back after the burst.
	FRotator Rotation = Controller->GetControlRotation();
	if (bHasLastControlRotation)
	{
		const float PlayerPitch = FRotator::NormalizeAxis(Rotation.Pitch - LastControlRotation.Pitch);
		const float PlayerYaw = FRotator::NormalizeAxis(Rotation.Yaw - LastControlRotation.Yaw);
		if (RecoilApplied.X > 0.f && PlayerPitch < 0.f)
		{
			RecoilApplied.X = FMath::Max(0.0, RecoilApplied.X + double(PlayerPitch));
		}
		if (RecoilApplied.Y * PlayerYaw < 0.f)
		{
			RecoilApplied.Y = FMath::Sign(RecoilApplied.Y) * FMath::Max(0.0, FMath::Abs(RecoilApplied.Y) - double(FMath::Abs(PlayerYaw)));
		}
	}

	FVector2D Step = FVector2D::ZeroVector;
	const bool bKicking = !RecoilPending.IsNearlyZero(1e-4);
	if (bKicking)
	{
		Step = RecoilPending * double(FMath::Min(1.f, DeltaTime * 3.f / FMath::Max(0.005f, Stats.RecoilKickSeconds)));
		if ((RecoilPending - Step).IsNearlyZero(1e-3))
		{
			Step = RecoilPending;
		}
		RecoilPending -= Step;
		RecoilApplied += Step;
	}
	else if (Now - LastShotTime > Stats.RecoilRecoveryDelay && !RecoilApplied.IsNearlyZero(1e-4)
		&& !(bWantsToFire && !bLocalReloading && LocalAmmo > 0))
	{
		// Never mid-burst: a long frame between two shots must not let the view drop back.
		// Faster at first, easing in as it nears the original aim.
		const double Remaining = RecoilApplied.Size();
		const double Move = FMath::Min(Remaining, double(Stats.RecoilRecoveryDegPerSec) * (0.4 + Remaining) * double(DeltaTime));
		Step = -RecoilApplied / Remaining * Move;
		RecoilApplied += Step;
	}
	if (!Step.IsZero())
	{
		// The view stops at the camera's pitch limits. Kick the limit threw away was never applied,
		// so it must not be recovered later (the view would dive after firing straight up).
		double MinPitch = -89.9, MaxPitch = 89.9;
		if (const APlayerController* Player = Cast<APlayerController>(Controller); Player && Player->PlayerCameraManager)
		{
			MinPitch = Player->PlayerCameraManager->ViewPitchMin;
			MaxPitch = Player->PlayerCameraManager->ViewPitchMax;
		}
		const double OldPitch = FRotator::NormalizeAxis(Rotation.Pitch);
		const double NewPitch = FMath::Clamp(OldPitch + Step.X, FMath::Min(MinPitch, OldPitch), FMath::Max(MaxPitch, OldPitch));
		const double Lost = Step.X - (NewPitch - OldPitch);
		if (!FMath::IsNearlyZero(Lost, 1e-6))
		{
			// Kicking: forget the part that did not happen. Recovering: there is nothing left to give back.
			RecoilApplied.X = bKicking ? RecoilApplied.X - Lost : 0.0;
		}
		Rotation.Pitch = NewPitch;
		Rotation.Yaw += Step.Y;
		Controller->SetControlRotation(Rotation);
	}
	LastControlRotation = Controller->GetControlRotation();
	bHasLastControlRotation = true;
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
	if (const ASGCharacter* Character = Cast<ASGCharacter>(GetOwner()); Character && Character->IsUsingStation())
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
		bAimHeld = false;
		UpdateHandling(DeltaTime);
		return;
	}
	UpdateHandling(DeltaTime);

	const double Now = GetWorld()->GetTimeSeconds();
	// Coming out of a sprint takes a moment before the first shot.
	if (Now - LastSprintTime < Stats.SprintOutSeconds)
	{
		NextShotTime = FMath::Max(NextShotTime, LastSprintTime + Stats.SprintOutSeconds);
	}
	const double Interval = 60.0 / Stats.RoundsPerMinute;
	const ASGCharacter* OwnerCharacter = Cast<ASGCharacter>(GetOwner());
	if (!bWantsToFire || bLocalReloading || (OwnerCharacter && OwnerCharacter->IsUsingStation()))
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
	FSGShotRequest Shot;
	Shot.ShotId = NextShotId++;

	// Spread: a point in the current cone, picked from the shot's id. The sequence of offsets is
	// the same every life; the cone's size is what the player controls.
	FVector Direction = Rotation.Vector();
	if (const float SpreadDeg = GetCurrentSpreadDeg(); SpreadDeg > KINDA_SMALL_NUMBER)
	{
		FRandomStream Random(Shot.ShotId * 7919 + 17);
		const float Off = FMath::Tan(FMath::DegreesToRadians(SpreadDeg)) * FMath::Sqrt(Random.FRand());
		const float Around = Random.FRand() * UE_TWO_PI;
		Direction = Rotation.RotateVector(FVector(1.f, Off * FMath::Cos(Around), Off * FMath::Sin(Around))).GetSafeNormal();
	}
	FHitResult WorldHit;
	const double WorldDistance = TraceWorld(Origin, Direction, Stats.RangeCm, &WorldHit);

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
	if (USGWeaponViewComponent* View = GetOwner()->FindComponentByClass<USGWeaponViewComponent>())
	{
		// A shot that stops on the world leaves a mark; one that stops on a player does not.
		const bool bWorldImpact = !bPredictedHit && WorldHit.bBlockingHit;
		View->OnLocalShot();
		View->PlayShotFx(View->GetMuzzleLocation(), Origin + Direction * EndDistance, bWorldImpact, WorldHit.ImpactNormal, true, WorldHit.GetComponent());
	}
	AddRecoilForShot();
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
	if (const ASGCharacter* Character = Cast<ASGCharacter>(Pawn); Character && Character->IsUsingStation())
	{
		// Both hands are on a crew station's chain.
		LogRejectedShot(Shot, TEXT("RejectedUsingStation"));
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

	// What the shot sounded like to anything listening on the server (bots): the report at the muzzle
	// and the round passing along its path.
	if (USGNoiseSubsystem* Noise = World->GetSubsystem<USGNoiseSubsystem>())
	{
		Noise->ReportShot(Pawn, Origin, Origin + Direction * (Hit.IsSet() ? Hit->Distance : WorldDistance));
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
	if (const ASGCharacter* Character = Cast<ASGCharacter>(GetOwner()); Character && Character->IsUsingStation())
	{
		return;
	}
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
	if (USGWeaponViewComponent* View = GetOwner()->FindComponentByClass<USGWeaponViewComponent>())
	{
		// Find the surface again locally for the mark's normal: the server only sends the two ends.
		const FVector Direction = (FVector(End) - FVector(Origin)).GetSafeNormal();
		FHitResult Hit;
		TraceWorld(FVector(End) - Direction * 30.f, Direction, 60.0, &Hit);
		View->PlayShotFx(Origin, End, !bHitPlayer && Hit.bBlockingHit, Hit.ImpactNormal, false, Hit.GetComponent());
	}
	OnShotFx.Broadcast(this, Origin, End, bHitPlayer);
}
