#pragma once

#include "CoreMinimal.h"
#include "SGAudioMapData.h"
#include "Subsystems/WorldSubsystem.h"
#include "SGAudioSubsystem.generated.h"

class ASGCharacter;
class ASGShiftDirector;
class UAudioComponent;
class UReverbEffect;
class USGHitscanWeaponComponent;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;

USTRUCT()
struct FSGAudioMap
{
	GENERATED_BODY()

	/** Long package name, e.g. /Game/Maps/Tidewall. */
	UPROPERTY(Config)
	FString Map;

	/** JSON under Content/Data/Audio, e.g. Tidewall.json. */
	UPROPERTY(Config)
	FString File;
};

/** Variations of one sound (Step_Steel_01, _02, ...), played at random without immediate repeats. */
USTRUCT()
struct FSGSoundGroup
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Sounds;

	int32 LastIndex = INDEX_NONE;
};

/** What the subsystem has played, for tests and the sg.Audio.Demo summary. */
struct FSGAudioCounters
{
	int32 LocalShots = 0;
	int32 RemoteShots = 0;
	int32 DistantLayers = 0;
	int32 Cracks = 0;
	int32 Impacts[4] = {};
	int32 Steps[4] = {};
	int32 Landings = 0;
	int32 ReloadParts = 0;
	int32 SirenStarts = 0;
	int32 MoverStops = 0;
	int32 StationHauls = 0;
	int32 StationStops = 0;
	int32 Thunder = 0;
	int32 MissingSounds = 0;
};

/**
 * All game audio on clients (DESIGN.md 2, "high-quality audio"). It listens to gameplay instead of
 * being called by it, so the server never builds or runs any of this:
 *
 * - Gunshots: USGHitscanWeaponComponent::OnShotFx. A shot is a close layer, a tail chosen by how
 *   enclosed the shooter is (room or open air), and a distant layer that takes over with range.
 *   Remote shots arrive late by the speed of sound; a near miss cracks at once, before its report.
 * - Footsteps and landings: every drawn character's motion, with the surface from the map's audio
 *   data (concrete, steel) and the blockout's water depth (splash, wade).
 * - Reload: the local weapon's reload state.
 * - Ambience: wind, rain (open sky or on the roof, by how enclosed the listener is), sea, channel
 *   water, turbines, distant thunder.
 * - The Shift: siren, door and bridge drives, the flood and turbine spin-up, all derived from the
 *   Shift director's clock, so every client hears the same sequence and a late joiner hears the
 *   right part of it.
 *
 * Sounds are every USoundWave under /Game/Audio, grouped by name (Tools/audio/synth.py makes them,
 * Tools/audio/import_audio.py imports them). Console: sg.Audio.Volume, sg.Audio.Debug,
 * sg.Audio.TestShot, sg.Audio.Record, sg.Audio.Demo.
 */
UCLASS(Config = Game)
class SGAUDIO_API USGAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bStarted; }

	/** 0 under open sky to 1 fully roofed in, from a fan of upward traces. */
	float MeasureEnclosure(const FVector& Location) const;

	/** Plays a shot as heard by the listener. bLocal: fired by this machine's player. */
	void ProcessShot(const FVector& Origin, const FVector& End, bool bLocal, bool bHitPlayer, float RangeCm);

	/**
	 * Fake incoming fire that passes just beside the listener (sg.Audio.TestShot): from ahead, or from
	 * the nearest direction with a clear line to the listener when ahead is walled off.
	 */
	void FireTestShots(float DistanceM, int32 Count);

	/** Records the game's audio output to Saved/AudioCaptures/<Name>.wav (sg.Audio.Record). */
	void StartRecording(float Seconds, const FString& Name);

	/** Scripted run that exercises every sound, records it and logs an AUDIODEMO summary (sg.Audio.Demo). */
	void RunDemo(bool bQuitWhenDone);

	const FSGAudioCounters& GetCounters() const { return Counters; }
	const FSGAudioMapData& GetMapData() const { return MapData; }

protected:
	UPROPERTY(Config)
	TArray<FSGAudioMap> MapAudio;

private:
	struct FStepState
	{
		FVector LastLocation = FVector::ZeroVector;
		bool bHasLast = false;
		bool bGrounded = true;
		float AirTime = 0.f;
		float FallSpeed = 0.f;
		float Travelled = 0.f;
		float Speed = 0.f;
		float StillTime = 0.f;
		double LastStepTime = 0.0;
	};

	void LoadSounds();
	void MakeSettings();
	void HandleShotFx(const USGHitscanWeaponComponent* Weapon, const FVector& Origin, const FVector& End, bool bHitPlayer);
	void PlayReport(const FVector& Origin, bool bLocal, float SourceEnclosure, double DistanceCm);
	void PlayImpact(const FVector& Origin, const FVector& End);

	void UpdateListener(float DeltaTime);
	void TickFootsteps(float DeltaTime);
	void TickCharacterSteps(ASGCharacter& Character, FStepState& State, float DeltaTime);
	void TickReload();
	void TickAmbience(float DeltaTime);
	void TickShift();
	void TickStations();
	void StopRecording();
	void LogDemoSummary() const;

	USoundBase* Pick(FName Group);
	void PlayAt(FName Group, const FVector& Location, float Volume, float Pitch, USoundAttenuation* Attenuation, USoundConcurrency* Concurrency = nullptr);
	void Play2D(FName Group, float Volume, float Pitch, USoundConcurrency* Concurrency = nullptr);
	UAudioComponent* StartLoop(FName Group, const FVector* Location, USoundAttenuation* Attenuation);
	/** Keeps a loop running at the given level; starts it on first use. */
	void DriveLoop(TObjectPtr<UAudioComponent>& Loop, FName Group, float Volume, float Pitch = 1.f, const FVector* Location = nullptr, USoundAttenuation* Attenuation = nullptr);
	ASGShiftDirector* GetDirector();
	ASGCharacter* GetLocalCharacter() const;

	UPROPERTY(Transient)
	TMap<FName, FSGSoundGroup> Groups;

	// Distance behaviour per kind of sound, built at startup.
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> GunCloseAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> GunFarAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> CrackAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> ImpactAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> StepAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> SplashAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> WaterAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> SeaAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> SirenAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> MachineAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> StationAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> PanOnlyAttenuation;

	UPROPERTY(Transient) TObjectPtr<USoundConcurrency> ShotConcurrency;
	UPROPERTY(Transient) TObjectPtr<USoundConcurrency> TailConcurrency;
	UPROPERTY(Transient) TObjectPtr<USoundConcurrency> DistantConcurrency;
	UPROPERTY(Transient) TObjectPtr<USoundConcurrency> CrackConcurrency;
	UPROPERTY(Transient) TObjectPtr<USoundConcurrency> StepConcurrency;
	UPROPERTY(Transient) TObjectPtr<USoundConcurrency> ImpactConcurrency;

	UPROPERTY(Transient) TObjectPtr<UReverbEffect> IndoorReverb;

	// Loops.
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> WindLoop;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RainLoop;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RainRoofLoop;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> SeaLoop;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> WaterLapLoop;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> WaterSurgeLoop;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> TurbineLoops;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> SirenLoops;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> MoverLoops;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> StationChainLoops;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> StationDoorLoops;

	FSGAudioMapData MapData;
	FSGAudioCounters Counters;
	bool bStarted = false;

	FVector ListenerLocation = FVector::ZeroVector;
	FVector ListenerFront = FVector::ForwardVector;
	FVector ListenerRight = FVector::RightVector;
	bool bHasListener = false;
	float ListenerEnclosure = 0.f;
	float EnclosureTarget = 0.f;
	double NextEnclosureTime = 0.0;
	bool bReverbActive = false;

	TMap<TWeakObjectPtr<ASGCharacter>, FStepState> StepStates;
	TArray<bool> MoverWasMoving;
	TArray<bool> MoverSeated;
	TArray<bool> StationWasMoving;
	TArray<double> StationStoppedFor;
	TSet<int32> StationWasHeld;

	bool bWasReloading = false;
	TArray<FTimerHandle> ReloadTimers;

	double NextThunderTime = 0.0;
	TWeakObjectPtr<ASGShiftDirector> CachedDirector;
	FDelegateHandle ShotFxHandle;

	bool bRecording = false;
	FString RecordingName;
	FTimerHandle RecordingTimer;
	TArray<FTimerHandle> DemoTimers;
};
