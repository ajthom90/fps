#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SGShiftDirector.generated.h"

/**
 * Server-driven Shift clock (DESIGN.md "Maps that shift", docs/maps/TIDEWALL.md 6.1).
 *
 * The server sets one replicated time, T 0, on the synced server clock. Every machine derives the
 * whole sequence from it (doors, shutters, bridge, water and the HUD warning), so all clients see
 * the same events at the same moments without replicating each moving part.
 *
 * Respawn modes: StartShift() begins the warning and T 0 follows WarningSeconds later.
 * Round modes: SetStateImmediate() puts the map in Calm or Surge before the round starts.
 */
UCLASS(NotBlueprintable)
class SGGAMEPLAY_API ASGShiftDirector : public AActor
{
	GENERATED_BODY()

public:
	ASGShiftDirector();

	static ASGShiftDirector* Find(const UWorld* World);

	// ---- Server ----

	/** Start the warning now; the Shift (T 0) follows after WarningSeconds. Ignored once scheduled. */
	void StartShift(float InWarningSeconds);

	/** Jump straight to Calm (no Shift) or to the finished Surge state. */
	void SetStateImmediate(bool bSurge);

	// ---- Everywhere ----

	/** Seconds since T 0 on the synced server clock (negative during the warning); unset in Calm. */
	TOptional<double> GetSecondsSinceShift() const;

	/** 0..1 progress of a step that starts at T0 + StepStart and lasts Duration seconds. */
	float GetStepAlpha(float StepStart, float Duration) const;

	bool IsShifted() const { const TOptional<double> T = GetSecondsSinceShift(); return T.IsSet() && T.GetValue() >= 0.0; }
	float GetWarningSeconds() const { return WarningSeconds; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	double GetServerTime() const;

	UPROPERTY(ReplicatedUsing = OnRep_Shift)
	bool bShiftScheduled = false;

	/** Server world time of T 0. */
	UPROPERTY(ReplicatedUsing = OnRep_Shift)
	double ShiftTime = 0.0;

	UFUNCTION()
	void OnRep_Shift();

	UPROPERTY(Replicated)
	float WarningSeconds = 20.f;

	FTimerHandle AutoStartTimer;
};
