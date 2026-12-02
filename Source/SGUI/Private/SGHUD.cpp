#include "SGHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGCrewStation.h"
#include "SGHealthComponent.h"
#include "SGHitscanWeaponComponent.h"
#include "SGNetTimeline.h"
#include "SGShiftDirector.h"
#include "SGTypes.h"

void ASGHUD::DrawHUD()
{
	Super::DrawHUD();

	const ASGCharacter* Character = PlayerOwner ? PlayerOwner->GetPawn<ASGCharacter>() : nullptr;
	if (!Canvas || !Character)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Scale = H / 1080.f;
	const FVector2D Center(W * 0.5f, H * 0.5f);
	UFont* Font = GEngine->GetMediumFont();

	// Shift warning banner (docs/maps/TIDEWALL.md 6.1), from the replicated Shift clock.
	if (const ASGShiftDirector* Shift = ASGShiftDirector::Find(GetWorld()))
	{
		const TOptional<double> Since = Shift->GetSecondsSinceShift();
		if (Since.IsSet() && Since.GetValue() < 0.0)
		{
			const FString Banner = FString::Printf(TEXT("TURBINE SURGE IN %d"), FMath::CeilToInt(-Since.GetValue()));
			DrawText(Banner, FLinearColor(1.f, 0.65f, 0.15f), Center.X - 170.f * Scale, 120.f * Scale, Font, 1.8f * Scale);
		}
	}

	// Crosshair: its gap is the cone the next shot falls in, at the current field of view. It fades
	// out as the sights come up, leaving a dot until the weapon has real sights.
	const USGHitscanWeaponComponent* Weapon = Character->GetWeapon();
	const float Fov = PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetFOVAngle() : 90.f;
	const float PixelsPerTan = (W * 0.5f) / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f));
	const float Gap = FMath::Max(3.f * Scale, FMath::Tan(FMath::DegreesToRadians(Weapon->GetCurrentSpreadDeg())) * PixelsPerTan);
	const float Len = 9.f * Scale;
	const float Aim = Weapon->GetAdsAlpha();
	const FLinearColor Cross(1.f, 1.f, 1.f, 0.9f * (1.f - Aim));
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.9f * Aim), Center.X - 1.f * Scale, Center.Y - 1.f * Scale, 2.f * Scale, 2.f * Scale);
	DrawLine(Center.X - Gap - Len, Center.Y, Center.X - Gap, Center.Y, Cross, 2.f);
	DrawLine(Center.X + Gap, Center.Y, Center.X + Gap + Len, Center.Y, Cross, 2.f);
	DrawLine(Center.X, Center.Y - Gap - Len, Center.X, Center.Y - Gap, Cross, 2.f);
	DrawLine(Center.X, Center.Y + Gap, Center.X, Center.Y + Gap + Len, Cross, 2.f);

	// Hit marker on server confirmation only, so it never lies.
	const FSGWeaponClientStats& Stats = Weapon->GetClientStats();
	const double SinceHit = GetWorld()->GetTimeSeconds() - Stats.LastConfirmedHitTime;
	if (Stats.LastConfirmedHitTime >= 0.0 && SinceHit < 0.25)
	{
		const FLinearColor Marker = Stats.bLastConfirmedHeadshot ? FLinearColor(1.f, 0.25f, 0.1f) : FLinearColor::White;
		const float A = 10.f * Scale, B = 20.f * Scale;
		DrawLine(Center.X - B, Center.Y - B, Center.X - A, Center.Y - A, Marker, 3.f);
		DrawLine(Center.X + A, Center.Y - A, Center.X + B, Center.Y - B, Marker, 3.f);
		DrawLine(Center.X - B, Center.Y + B, Center.X - A, Center.Y + A, Marker, 3.f);
		DrawLine(Center.X + A, Center.Y + A, Center.X + B, Center.Y + B, Marker, 3.f);
	}

	// Health and ammo.
	const USGHealthComponent* Health = Character->GetHealth();
	DrawText(FString::Printf(TEXT("HEALTH  %.0f"), Health->GetHealth()), FLinearColor::White, 40.f * Scale, H - 80.f * Scale, Font, 1.6f * Scale);
	const FString AmmoText = Weapon->IsReloading() ? TEXT("RELOADING") : FString::Printf(TEXT("%d / %d"), Weapon->GetDisplayedAmmo(), Weapon->GetMagazineSize());
	DrawText(AmmoText, FLinearColor::White, W - 260.f * Scale, H - 80.f * Scale, Font, 1.6f * Scale);
	// Crew stations (docs/maps/TIDEWALL.md 11.2). Every station's state is always on screen for both
	// teams, standing in for the map screen until there is one; who worked it is never shown.
	int32 StationRow = 0;
	for (TActorIterator<ASGCrewStation> It(GetWorld()); It; ++It)
	{
		if (!It->IsConfigured())
		{
			continue;
		}
		const bool bShut = It->IsShut();
		const TCHAR* StateText = It->IsMoving() ? (bShut ? TEXT("SHUTTING") : TEXT("OPENING")) : (bShut ? TEXT("SHUT") : TEXT("OPEN"));
		DrawText(FString::Printf(TEXT("%s  %s"), *It->GetConfig().Label.ToUpper(), StateText),
			bShut ? FLinearColor(1.f, 0.45f, 0.3f) : FLinearColor(0.55f, 0.95f, 0.6f), W - 330.f * Scale, (30.f + 26.f * StationRow++) * Scale, Font, 1.2f * Scale);
	}
	if (const ASGCrewStation* Station = Character->IsDead() ? nullptr : ASGCrewStation::FindInReach(Character))
	{
		const FString Label = Station->GetConfig().Label;
		const TCHAR* Verb = Station->IsShut() ? TEXT("open") : TEXT("shut");
		const float PromptY = Center.Y + 110.f * Scale;
		if (Station->GetHolder() == Character)
		{
			// The hold, as the server counts it.
			const float BarW = 260.f * Scale, BarH = 10.f * Scale;
			DrawText(FString::Printf(TEXT("Hauling the chain to %s the %s"), Verb, *Label), FLinearColor::White, Center.X - 170.f * Scale, PromptY, Font, 1.2f * Scale);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), Center.X - BarW * 0.5f, PromptY + 30.f * Scale, BarW, BarH);
			DrawRect(FLinearColor(1.f, 0.75f, 0.2f), Center.X - BarW * 0.5f, PromptY + 30.f * Scale, BarW * Station->GetHoldAlpha(), BarH);
		}
		else if (Station->GetBlock() == ESGStationBlock::InUse)
		{
			DrawText(FString::Printf(TEXT("%s chain in use"), *Label), FLinearColor(0.8f, 0.8f, 0.8f), Center.X - 110.f * Scale, PromptY, Font, 1.2f * Scale);
		}
		else if (Station->GetBlock() == ESGStationBlock::LockedOut || Station->GetServerTime() < Character->GetStationRetryTime())
		{
			DrawText(FString::Printf(TEXT("%s: wait"), *Label), FLinearColor(0.8f, 0.8f, 0.8f), Center.X - 80.f * Scale, PromptY, Font, 1.2f * Scale);
		}
		else
		{
			DrawText(FString::Printf(TEXT("Hold [F] to %s the %s"), Verb, *Label), FLinearColor::White, Center.X - 140.f * Scale, PromptY, Font, 1.2f * Scale);
		}
	}

	if (Character->IsDead())
	{
		DrawText(TEXT("ELIMINATED - respawning"), FLinearColor(1.f, 0.3f, 0.2f), Center.X - 160.f * Scale, Center.Y + 60.f * Scale, Font, 1.6f * Scale);
	}

	// Network panel: what the netcode is doing right now.
	const APlayerState* PS = PlayerOwner->PlayerState;
	const float PingMs = PS ? PS->GetPingInMilliseconds() : 0.f;
	const double InterpMs = USGNetTimeline::GetInterpolationFrames() * 1000.0 / USGNetTimeline::GetTickRate();
	const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>();
	const FString Net = FString::Printf(TEXT("ping %.0f ms  interp %.0f ms  frame %d  corrections %d  hits %d/%d (predicted %d)"),
		PingMs, InterpMs, Timeline ? Timeline->GetLatestReceivedFrame() : -1, Character->GetSGMovement()->GetCorrectionCount(),
		Stats.ConfirmedHits, Stats.ShotsFired, Stats.PredictedHits);
	DrawText(Net, FLinearColor(0.8f, 0.9f, 1.f, 0.85f), 40.f * Scale, 30.f * Scale, Font, 1.0f * Scale);

	// Beyond the rewind cap shooters must lead targets (DESIGN.md 3.3). The client cannot read the
	// server's game mode, so it warns against the casual cap.
	if (PingMs + InterpMs > SGCore::MaxLagCompensationSeconds * 1000.0)
	{
		DrawText(TEXT("HIGH LATENCY - lead your targets"), FLinearColor(1.f, 0.75f, 0.1f), Center.X - 190.f * Scale, 70.f * Scale, Font, 1.3f * Scale);
	}
}
