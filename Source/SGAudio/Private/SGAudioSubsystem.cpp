#include "SGAudioSubsystem.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "SGBlockoutSubsystem.h"
#include "SGCrewStation.h"
#include "SGCharacter.h"
#include "SGHitscanWeaponComponent.h"
#include "SGShiftDirector.h"
#include "SGUserSettings.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGAudio, Log, All);

namespace SGAudioCVars
{
	/**
	 * The player's volume for a sound group (SGUserSettings: sg.Audio.Volume times sg.Audio.EffectsVolume
	 * or sg.Audio.AmbienceVolume). Ambience is the weather and the background: wind, rain, sea, turbines,
	 * channel water and thunder. Weapons, footsteps, impacts, the siren and moving doors are effects.
	 */
	static float VolumeFor(FName Group)
	{
		const FString Name = Group.ToString();
		const bool bAmbience = Name.StartsWith(TEXT("Amb_")) || Name == TEXT("Thunder");
		return SGUserSettings::Get(ESGSetting::MasterVolume) * SGUserSettings::Get(bAmbience ? ESGSetting::AmbienceVolume : ESGSetting::EffectsVolume);
	}

	static int32 Debug = 0;
	static FAutoConsoleVariableRef CVarDebug(TEXT("sg.Audio.Debug"), Debug,
		TEXT("1: log every sound the audio subsystem plays."));

	static USGAudioSubsystem* Get(UWorld* World)
	{
		return World ? World->GetSubsystem<USGAudioSubsystem>() : nullptr;
	}

	static FAutoConsoleCommandWithWorldAndArgs CmdTestShot(TEXT("sg.Audio.TestShot"),
		TEXT("Fake incoming fire from ahead, aimed just beside you. Args: distance in metres (default 60), shots (default 4)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGAudioSubsystem* Audio = Get(World))
			{
				Audio->FireTestShots(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 60.f, Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 4);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdRecord(TEXT("sg.Audio.Record"),
		TEXT("Record the game's audio output to Saved/AudioCaptures. Args: seconds (default 30), file name (default capture)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGAudioSubsystem* Audio = Get(World))
			{
				Audio->StartRecording(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 30.f, Args.Num() > 1 ? Args[1] : TEXT("capture"));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdDemo(TEXT("sg.Audio.Demo"),
		TEXT("Standalone: walk, sprint, fire, reload, take incoming fire and run the Shift, recording it all to Saved/AudioCaptures/demo.wav. Arg 'quit' exits afterwards."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGAudioSubsystem* Audio = Get(World))
			{
				Audio->RunDemo(Args.Contains(TEXT("quit")));
			}
		}));
}

namespace
{
	const FName AudioRoot(TEXT("/Game/Audio"));

	constexpr double SpeedOfSoundCm = 34300.0;
	/** A loop that drops to exactly zero can be stopped by the engine; this is inaudible. */
	constexpr float SilentVolume = 0.0005f;

	// A bullet passing within this of the listener's head cracks.
	constexpr float CrackRadius = 450.f;
	// ...but not when the muzzle itself is this close: the report covers it.
	constexpr float CrackMinRange = 1200.f;

	// Siren: seconds to reach full speed and to run down after T 0.
	constexpr float SirenSpinUp = 3.f;
	constexpr float SirenSpinDown = 6.f;

	const TCHAR* SurfaceName(ESGAudioSurface Surface)
	{
		switch (Surface)
		{
		case ESGAudioSurface::Steel: return TEXT("Steel");
		case ESGAudioSurface::Water: return TEXT("Water");
		case ESGAudioSurface::DeepWater: return TEXT("Wade");
		default: return TEXT("Concrete");
		}
	}

	float SmoothStep(float A, float B, float X)
	{
		return FMath::SmoothStep(A, B, X);
	}

	bool TraceBlocked(const UWorld& World, const FVector& From, const FVector& To, const AActor* Ignore = nullptr)
	{
		// The same world geometry bullets hit (USGHitscanWeaponComponent::TraceWorld).
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SGAudioTrace), /*bTraceComplex*/ false, Ignore);
		return World.LineTraceTestByObjectType(From, To, Objects, Params);
	}

	USoundAttenuation* MakeAttenuation(UObject* Outer, float InnerCm, float FalloffCm, float AtMaxDb, float LowPassAtMaxHz, bool bOcclusion)
	{
		USoundAttenuation* Asset = NewObject<USoundAttenuation>(Outer);
		FSoundAttenuationSettings& S = Asset->Attenuation;
		S.bAttenuate = true;
		S.bSpatialize = true;
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		S.dBAttenuationAtMax = AtMaxDb;
		S.AttenuationShape = EAttenuationShape::Sphere;
		S.AttenuationShapeExtents = FVector(InnerCm, 0.f, 0.f);
		S.FalloffDistance = FalloffCm;
		// Air soaks up highs with distance.
		S.bAttenuateWithLPF = true;
		S.LPFRadiusMin = InnerCm;
		S.LPFRadiusMax = InnerCm + FalloffCm;
		S.LPFFrequencyAtMin = 20000.f;
		S.LPFFrequencyAtMax = LowPassAtMaxHz;
		// Behind a wall: quieter and duller.
		S.bEnableOcclusion = bOcclusion;
		S.OcclusionTraceChannel = ECC_Visibility;
		S.OcclusionLowPassFilterFrequency = 1400.f;
		// A linear multiplier, not dB: about -9 dB.
		S.OcclusionVolumeAttenuation = 0.35f;
		S.OcclusionInterpolationTime = 0.12f;
		// The listener's room (IndoorReverb) answers more to nearer sounds.
		S.bEnableReverbSend = true;
		S.ReverbSendMethod = EReverbSendMethod::Linear;
		S.ReverbWetLevelMin = 0.5f;
		S.ReverbWetLevelMax = 0.15f;
		S.ReverbDistanceMin = InnerCm;
		S.ReverbDistanceMax = InnerCm + FalloffCm;
		return Asset;
	}

	USoundConcurrency* MakeConcurrency(UObject* Outer, int32 MaxCount)
	{
		USoundConcurrency* Asset = NewObject<USoundConcurrency>(Outer);
		Asset->Concurrency.MaxCount = MaxCount;
		Asset->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
		Asset->Concurrency.VoiceStealReleaseTime = 0.06f;
		return Asset;
	}
}

bool USGAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

TStatId USGAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USGAudioSubsystem, STATGROUP_Tickables);
}

void USGAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	SGUserSettings::Load();

	LoadSounds();
	MakeSettings();

	const FString MapName = UWorld::RemovePIEPrefix(InWorld.GetOutermost()->GetName());
	if (const FSGAudioMap* Entry = MapAudio.FindByPredicate([&MapName](const FSGAudioMap& M) { return M.Map == MapName; }))
	{
		MapData.Load(Entry->File);
	}
	MoverWasMoving.Init(false, MapData.Movers.Num());
	MoverSeated.Init(false, MapData.Movers.Num());
	MoverLoops.SetNum(MapData.Movers.Num());
	SirenLoops.SetNum(MapData.Sirens.Num());
	TurbineLoops.SetNum(MapData.Turbines.Num());
	if (MapData.ThunderMaxSeconds > 0.f)
	{
		NextThunderTime = InWorld.GetTimeSeconds() + FMath::FRandRange(MapData.ThunderMinSeconds, MapData.ThunderMaxSeconds) * 0.5;
	}

	ShotFxHandle = USGHitscanWeaponComponent::OnShotFx.AddUObject(this, &USGAudioSubsystem::HandleShotFx);
	bStarted = true;
}

void USGAudioSubsystem::Deinitialize()
{
	USGHitscanWeaponComponent::OnShotFx.Remove(ShotFxHandle);
	if (bRecording)
	{
		StopRecording();
	}
	if (bReverbActive && GetWorld())
	{
		UGameplayStatics::DeactivateReverbEffect(GetWorld(), TEXT("SGIndoor"));
	}
	bStarted = false;
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// Sounds and settings

void USGAudioSubsystem::LoadSounds()
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	// Uncooked runs scan in the background; make sure this folder is in before asking.
	Registry.ScanPathsSynchronous({ AudioRoot.ToString() });

	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(AudioRoot, Assets, /*bRecursive*/ true);
	int32 Count = 0;
	for (const FAssetData& Asset : Assets)
	{
		USoundWave* Wave = Cast<USoundWave>(Asset.GetAsset());
		if (!Wave)
		{
			continue;
		}
		// "Step_Steel_03" is variation 3 of group "Step_Steel"; a name with no number is a loop.
		FString Name = Asset.AssetName.ToString();
		int32 Underscore = INDEX_NONE;
		const bool bNumbered = Name.FindLastChar(TEXT('_'), Underscore) && Underscore + 1 < Name.Len() && Name.Mid(Underscore + 1).IsNumeric();
		if (bNumbered)
		{
			Name.LeftInline(Underscore);
		}
		else
		{
			Wave->bLooping = true;
			// Loops are faded to silence and back; they must keep their place while silent.
			Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
		}
		Groups.FindOrAdd(*Name).Sounds.Add(Wave);
		++Count;
	}
	if (Count == 0)
	{
		UE_LOG(LogSGAudio, Error, TEXT("No sounds under %s: the game will be silent. Is /Game/Audio cooked (DefaultGame.ini), or were the LFS files not pulled?"), *AudioRoot.ToString());
	}
	else
	{
		UE_LOG(LogSGAudio, Log, TEXT("Loaded %d sounds in %d groups from %s."), Count, Groups.Num(), *AudioRoot.ToString());
	}
}

void USGAudioSubsystem::MakeSettings()
{
	// Inner radius, falloff distance, level at the far end, low-pass at the far end, occlusion.
	GunCloseAttenuation = MakeAttenuation(this, 300.f, 14000.f, -46.f, 2200.f, true);
	// Sized to the maps (Tidewall is 140 m long, the carbine reaches 100 m): the distant layer must
	// never make a far shot louder than a nearer one.
	GunFarAttenuation = MakeAttenuation(this, 4000.f, 30000.f, -30.f, 900.f, false);
	CrackAttenuation = MakeAttenuation(this, 150.f, 3000.f, -40.f, 8000.f, false);
	ImpactAttenuation = MakeAttenuation(this, 200.f, 5000.f, -50.f, 3000.f, true);
	// Steps must read over the weather out to a useful range, so their falloff is gentle.
	StepAttenuation = MakeAttenuation(this, 150.f, 3200.f, -32.f, 3500.f, true);
	// Water steps carry to 30 m (docs/maps/TIDEWALL.md 6.3).
	SplashAttenuation = MakeAttenuation(this, 200.f, 3500.f, -26.f, 4000.f, true);
	WaterAttenuation = MakeAttenuation(this, 500.f, 5500.f, -50.f, 2500.f, false);
	SeaAttenuation = MakeAttenuation(this, 1500.f, 14000.f, -40.f, 1500.f, false);
	SirenAttenuation = MakeAttenuation(this, 2500.f, 15000.f, -30.f, 1800.f, false);
	MachineAttenuation = MakeAttenuation(this, 300.f, 4500.f, -50.f, 2000.f, false);

	// Direction only, no distance: for far-off events with a made-up position (thunder).
	PanOnlyAttenuation = NewObject<USoundAttenuation>(this);
	PanOnlyAttenuation->Attenuation.bAttenuate = false;
	PanOnlyAttenuation->Attenuation.bSpatialize = true;

	// Separate budgets, so one kind of sound never steals another's voices: a burst must not cut
	// off the tail of the burst before it, nor far-off fire the tail of your own.
	ShotConcurrency = MakeConcurrency(this, 16);
	TailConcurrency = MakeConcurrency(this, 16);
	DistantConcurrency = MakeConcurrency(this, 8);
	CrackConcurrency = MakeConcurrency(this, 6);
	StepConcurrency = MakeConcurrency(this, 12);
	ImpactConcurrency = MakeConcurrency(this, 8);

	// A big concrete-and-steel machine hall.
	IndoorReverb = NewObject<UReverbEffect>(this);
	IndoorReverb->Density = 0.9f;
	IndoorReverb->Diffusion = 0.85f;
	IndoorReverb->Gain = 0.3f;
	IndoorReverb->GainHF = 0.55f;
	IndoorReverb->DecayTime = 1.6f;
	IndoorReverb->DecayHFRatio = 0.6f;
	IndoorReverb->ReflectionsGain = 0.35f;
	IndoorReverb->ReflectionsDelay = 0.012f;
	IndoorReverb->LateGain = 1.0f;
	IndoorReverb->LateDelay = 0.02f;
	IndoorReverb->AirAbsorptionGainHF = 0.99f;
}

USoundBase* USGAudioSubsystem::Pick(FName Group)
{
	FSGSoundGroup* Found = Groups.Find(Group);
	if (!Found || Found->Sounds.IsEmpty())
	{
		if (Counters.MissingSounds++ < 20)
		{
			UE_LOG(LogSGAudio, Warning, TEXT("No sound named %s under %s."), *Group.ToString(), *AudioRoot.ToString());
		}
		return nullptr;
	}
	int32 Index = FMath::RandHelper(Found->Sounds.Num());
	if (Found->Sounds.Num() > 1 && Index == Found->LastIndex)
	{
		Index = (Index + 1 + FMath::RandHelper(Found->Sounds.Num() - 1)) % Found->Sounds.Num();
	}
	Found->LastIndex = Index;
	return Found->Sounds[Index];
}

void USGAudioSubsystem::PlayAt(FName Group, const FVector& Location, float Volume, float Pitch, USoundAttenuation* Attenuation, USoundConcurrency* Concurrency)
{
	Volume *= SGAudioCVars::VolumeFor(Group);
	if (Volume < 0.01f)
	{
		return;
	}
	if (USoundBase* Sound = Pick(Group))
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Attenuation, Concurrency);
		UE_CLOG(SGAudioCVars::Debug, LogSGAudio, Log, TEXT("PLAY %s vol=%.2f pitch=%.2f at=%s dist=%.0fm"), *Group.ToString(), Volume, Pitch, *Location.ToCompactString(), FVector::Dist(Location, ListenerLocation) / 100.0);
	}
}

void USGAudioSubsystem::Play2D(FName Group, float Volume, float Pitch, USoundConcurrency* Concurrency)
{
	Volume *= SGAudioCVars::VolumeFor(Group);
	if (Volume < 0.01f)
	{
		return;
	}
	if (USoundBase* Sound = Pick(Group))
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, Volume, Pitch, 0.f, Concurrency);
		UE_CLOG(SGAudioCVars::Debug, LogSGAudio, Log, TEXT("PLAY %s vol=%.2f pitch=%.2f 2D"), *Group.ToString(), Volume, Pitch);
	}
}

UAudioComponent* USGAudioSubsystem::StartLoop(FName Group, const FVector* Location, USoundAttenuation* Attenuation)
{
	USoundBase* Sound = Pick(Group);
	if (!Sound)
	{
		return nullptr;
	}
	// Start somewhere inside the loop so the layers never line up the same way twice.
	// (USoundWave::Duration, not GetDuration(), which reports a looping sound as endless.)
	const USoundWave* Wave = Cast<USoundWave>(Sound);
	const float StartTime = Wave ? FMath::FRand() * FMath::Max(0.f, Wave->Duration - 0.1f) : 0.f;
	UAudioComponent* Loop = Location
		? UGameplayStatics::SpawnSoundAtLocation(GetWorld(), Sound, *Location, FRotator::ZeroRotator, SilentVolume, 1.f, StartTime, Attenuation, nullptr, /*bAutoDestroy*/ false)
		: UGameplayStatics::SpawnSound2D(GetWorld(), Sound, SilentVolume, 1.f, StartTime, nullptr, /*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ false);
	UE_CLOG(SGAudioCVars::Debug && Loop, LogSGAudio, Log, TEXT("LOOP %s started"), *Group.ToString());
	return Loop;
}

void USGAudioSubsystem::DriveLoop(TObjectPtr<UAudioComponent>& Loop, FName Group, float Volume, float Pitch, const FVector* Location, USoundAttenuation* Attenuation)
{
	Volume *= SGAudioCVars::VolumeFor(Group);
	if (Volume <= SilentVolume)
	{
		// A silent loop still costs a voice; give it back until it is wanted again.
		if (Loop)
		{
			Loop->Stop();
			Loop = nullptr;
		}
		return;
	}
	if (!Loop)
	{
		Loop = StartLoop(Group, Location, Attenuation);
		if (!Loop)
		{
			return;
		}
	}
	if (Location)
	{
		Loop->SetWorldLocation(*Location);
	}
	Loop->SetVolumeMultiplier(Volume);
	Loop->SetPitchMultiplier(Pitch);
	if (!Loop->IsPlaying())
	{
		// Stopped behind our back (voice culled, output device changed): pick it up again.
		Loop->Play();
	}
}

ASGShiftDirector* USGAudioSubsystem::GetDirector()
{
	if (!CachedDirector.IsValid())
	{
		CachedDirector = ASGShiftDirector::Find(GetWorld());
	}
	return CachedDirector.Get();
}

ASGCharacter* USGAudioSubsystem::GetLocalCharacter() const
{
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return Controller && Controller->IsLocalController() ? Cast<ASGCharacter>(Controller->GetPawn()) : nullptr;
}

float USGAudioSubsystem::MeasureEnclosure(const FVector& Location) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	// Straight up and four ways at 40 degrees off vertical: a roof blocks all five, a doorway or
	// the foot of a wall only some.
	static const FVector Directions[] = {
		FVector(0, 0, 1), FVector(0.64f, 0, 0.77f), FVector(-0.64f, 0, 0.77f), FVector(0, 0.64f, 0.77f), FVector(0, -0.64f, 0.77f),
	};
	int32 Blocked = 0;
	for (const FVector& Direction : Directions)
	{
		Blocked += TraceBlocked(*World, Location, Location + Direction * 3000.f) ? 1 : 0;
	}
	return Blocked / float(UE_ARRAY_COUNT(Directions));
}

// ---------------------------------------------------------------------------
// Gunshots

void USGAudioSubsystem::HandleShotFx(const USGHitscanWeaponComponent* Weapon, const FVector& Origin, const FVector& End, bool bHitPlayer)
{
	// The event is static: with several worlds in one process (PIE), take only this world's shots.
	if (!bStarted || !Weapon || Weapon->GetWorld() != GetWorld())
	{
		return;
	}
	const APawn* Shooter = Cast<APawn>(Weapon->GetOwner());
	// Player-controlled as well: a bot run by this machine is not "my gun".
	ProcessShot(Origin, End, Shooter && Shooter->IsPlayerControlled() && Shooter->IsLocallyControlled(), bHitPlayer, Weapon->GetStats().RangeCm);
}

void USGAudioSubsystem::ProcessShot(const FVector& Origin, const FVector& End, bool bLocal, bool bHitPlayer, float RangeCm)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float SourceEnclosure = MeasureEnclosure(Origin);
	const double Distance = bLocal || !bHasListener ? 0.0 : FVector::Dist(Origin, ListenerLocation);
	const double Length = FVector::Dist(Origin, End);

	if (!bHitPlayer && Length < RangeCm - 5.0)
	{
		PlayImpact(Origin, End);
	}

	// Near miss: the bullet outruns its own report, so the crack comes first, from where it passed.
	// Not for the round that hit the listener: that one did not pass.
	const bool bHitListener = bHitPlayer && bHasListener && FVector::Dist(End, ListenerLocation) < 150.0;
	if (!bLocal && bHasListener && !bHitListener && Length > CrackMinRange)
	{
		const FVector Closest = FMath::ClosestPointOnSegment(ListenerLocation, Origin, End);
		const double Miss = FVector::Dist(Closest, ListenerLocation);
		if (Miss < CrackRadius && FVector::Dist(Closest, Origin) > CrackMinRange)
		{
			PlayAt(TEXT("Bullet_Crack"), Closest, FMath::GetMappedRangeValueClamped(FVector2D(50.0, CrackRadius), FVector2D(0.8, 0.35), Miss),
				FMath::FRandRange(0.94f, 1.06f), CrackAttenuation, CrackConcurrency);
			++Counters.Cracks;
		}
	}

	++(bLocal ? Counters.LocalShots : Counters.RemoteShots);
	const double Delay = Distance / SpeedOfSoundCm;
	if (Delay < 0.02)
	{
		PlayReport(Origin, bLocal, SourceEnclosure, Distance);
	}
	else
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Origin, SourceEnclosure, Distance]()
		{
			PlayReport(Origin, false, SourceEnclosure, Distance);
		}), Delay, false);
	}
}

void USGAudioSubsystem::PlayReport(const FVector& Origin, bool bLocal, float SourceEnclosure, double DistanceCm)
{
	const float Pitch = FMath::FRandRange(0.97f, 1.03f);
	const float Level = FMath::FRandRange(0.9f, 1.f);
	// The tail belongs to the space the shot was fired in: a room rings, open air rolls.
	const float Outdoor = 1.f - SourceEnclosure;

	// Levels leave headroom: at 720 rpm the close layers and tails of a burst overlap, and the mix
	// still has to carry weather, the siren and other people's fire without clipping.
	if (bLocal)
	{
		Play2D(TEXT("Carbine_Close"), 0.45f * Level, Pitch, ShotConcurrency);
		Play2D(TEXT("Carbine_Mech"), 0.18f, FMath::FRandRange(0.96f, 1.04f));
		Play2D(TEXT("Carbine_TailOutdoor"), 0.26f * Level * Outdoor, Pitch, TailConcurrency);
		Play2D(TEXT("Carbine_TailIndoor"), 0.32f * Level * SourceEnclosure, Pitch, TailConcurrency);
		return;
	}

	PlayAt(TEXT("Carbine_Close"), Origin, 0.55f * Level, Pitch, GunCloseAttenuation, ShotConcurrency);
	if (DistanceCm < 1500.0)
	{
		PlayAt(TEXT("Carbine_Mech"), Origin, 0.18f, Pitch, StepAttenuation);
	}
	PlayAt(TEXT("Carbine_TailOutdoor"), Origin, 0.32f * Level * Outdoor, Pitch, GunCloseAttenuation, TailConcurrency);
	PlayAt(TEXT("Carbine_TailIndoor"), Origin, 0.38f * Level * SourceEnclosure, Pitch, GunCloseAttenuation, TailConcurrency);

	// With range the crack fades and the low, smeared report takes over. Its level is set so the
	// sum of the layers keeps falling with distance (ranging by ear must work).
	const float Far = SmoothStep(4000.f, 11000.f, static_cast<float>(DistanceCm));
	if (Far > 0.01f)
	{
		PlayAt(TEXT("Carbine_Distant"), Origin, 0.13f * Level * Far, Pitch, GunFarAttenuation, DistantConcurrency);
		++Counters.DistantLayers;
	}
}

void USGAudioSubsystem::PlayImpact(const FVector& Origin, const FVector& End)
{
	FVector Point = End;
	ESGAudioSurface Surface = ESGAudioSurface::Concrete;
	if (MapData.bLoaded)
	{
		ASGShiftDirector* Director = GetDirector();
		const float WaterTop = MapData.GetWaterTopZ(Director ? Director->GetStepAlpha(MapData.WaterStart, MapData.WaterDuration) : 0.f);
		Surface = MapData.GetSurfaceAtImpact(Point, WaterTop);
	}
	// Off the surface a little, back toward the shooter, so the wall it hit does not occlude it.
	Point -= (End - Origin).GetSafeNormal() * 15.f;

	const FName Group = Surface == ESGAudioSurface::Steel ? TEXT("Impact_Steel") : Surface == ESGAudioSurface::Concrete ? TEXT("Impact_Concrete") : TEXT("Impact_Water");
	PlayAt(Group, Point, FMath::FRandRange(0.4f, 0.5f), FMath::FRandRange(0.92f, 1.08f), ImpactAttenuation, ImpactConcurrency);
	++Counters.Impacts[static_cast<int32>(Surface)];
}

void USGAudioSubsystem::FireTestShots(float DistanceM, int32 Count)
{
	UWorld* World = GetWorld();
	if (!World || !bHasListener)
	{
		return;
	}
	// The shooter stands ahead, half-left, if it can see the listener from there; otherwise the volley
	// comes from the nearest direction (turning 30 degrees at a time) that has a clear line, so the
	// rounds really pass the listener instead of all stopping in a wall near the shooter.
	const float DistanceCm = FMath::Max(1.f, DistanceM) * 100.f;
	// Each round passes about 40 cm below head height whatever the range, so it clears the floor the
	// listener stands on (a fixed drop at the aim point put long-range rounds into it).
	const float AimDrop = 40.f * (DistanceCm + 1200.f) / DistanceCm;
	// Level directions: with the view's pitch a far shooter would stand in the sky or under the floor.
	const FVector LevelFront = ListenerFront.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : ListenerFront.GetSafeNormal2D();
	const FVector LevelRight = FVector::CrossProduct(FVector::UpVector, LevelFront);
	FVector Front = LevelFront;
	FVector Right = LevelRight;
	bool bClear = false;
	for (const float Yaw : { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 120.f, -120.f, 150.f, -150.f, 180.f })
	{
		const FVector TryFront = LevelFront.RotateAngleAxis(Yaw, FVector::UpVector);
		const FVector TryRight = LevelRight.RotateAngleAxis(Yaw, FVector::UpVector);
		// Along a typical round's path (aimed as below) to where it passes the listener.
		const FVector TryOrigin = ListenerLocation + (TryFront - TryRight * 0.2f).GetSafeNormal() * DistanceCm;
		const FVector TryAim = ListenerLocation + TryRight * 175.f - TryFront * 1200.f - FVector(0, 0, AimDrop);
		if (!TraceBlocked(*World, TryOrigin, FMath::ClosestPointOnSegment(ListenerLocation, TryOrigin, TryAim)))
		{
			Front = TryFront;
			Right = TryRight;
			bClear = true;
			break;
		}
	}
	UE_CLOG(!bClear, LogSGAudio, Log, TEXT("Test shots: no clear line to the listener from %.0f m in any direction; firing from ahead."), DistanceCm / 100.f);
	for (int32 Index = 0; Index < FMath::Clamp(Count, 1, 60); ++Index)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, DistanceCm, AimDrop, Front, Right]()
		{
			// Aimed 1 to 2.5 m to the right of the head, a little low, and on past it. Like a real
			// shot it stops at the first thing it hits, which may be before it reaches you.
			const FVector Origin = ListenerLocation + (Front - Right * 0.2f).GetSafeNormal() * DistanceCm;
			const FVector Aim = ListenerLocation + Right * FMath::FRandRange(100.f, 250.f) - Front * 1200.f - FVector(0, 0, AimDrop);
			const float Range = 10000.f;
			const FVector Direction = (Aim - Origin).GetSafeNormal();
			FCollisionObjectQueryParams Objects;
			Objects.AddObjectTypesToQuery(ECC_WorldStatic);
			Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Origin + Direction * Range, Objects);
			ProcessShot(Origin, bHit ? Hit.ImpactPoint : Origin + Direction * Range, false, false, Range);
		}), 0.01f + Index / 12.f, false);
	}
}

// ---------------------------------------------------------------------------
// Tick

void USGAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bStarted || DeltaTime <= 0.f)
	{
		return;
	}
	UpdateListener(DeltaTime);
	TickFootsteps(DeltaTime);
	TickReload();
	if (MapData.bLoaded)
	{
		TickAmbience(DeltaTime);
		TickShift();
	}
	TickStations();
}

void USGAudioSubsystem::UpdateListener(float DeltaTime)
{
	UWorld* World = GetWorld();
	APlayerController* Controller = World->GetFirstPlayerController();
	bHasListener = Controller && Controller->IsLocalController();
	if (!bHasListener)
	{
		return;
	}
	Controller->GetAudioListenerPosition(ListenerLocation, ListenerFront, ListenerRight);

	const double Now = World->GetTimeSeconds();
	if (Now >= NextEnclosureTime)
	{
		NextEnclosureTime = Now + 0.1;
		EnclosureTarget = MeasureEnclosure(ListenerLocation);
	}
	ListenerEnclosure = FMath::FInterpTo(ListenerEnclosure, EnclosureTarget, DeltaTime, 3.f);

	// Room reverb for everything heard indoors. The bar is high (four of five rays blocked) so that
	// standing under an open-air catwalk does not count, with hysteresis so a doorway does not flutter.
	if (!bReverbActive && ListenerEnclosure > 0.75f)
	{
		UGameplayStatics::ActivateReverbEffect(World, IndoorReverb, TEXT("SGIndoor"), 1.f, 1.f, 0.6f);
		bReverbActive = true;
	}
	else if (bReverbActive && ListenerEnclosure < 0.55f)
	{
		UGameplayStatics::DeactivateReverbEffect(World, TEXT("SGIndoor"));
		bReverbActive = false;
	}
}

void USGAudioSubsystem::TickFootsteps(float DeltaTime)
{
	for (TActorIterator<ASGCharacter> It(GetWorld()); It; ++It)
	{
		TickCharacterSteps(**It, StepStates.FindOrAdd(*It), DeltaTime);
	}
	for (auto It = StepStates.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void USGAudioSubsystem::TickCharacterSteps(ASGCharacter& Character, FStepState& State, float DeltaTime)
{
	// Works from drawn positions only, so it is the same code for the local player (predicted) and
	// remote players (snapshot interpolation, whose movement component does not tick).
	const FVector Location = Character.GetActorLocation();
	const float HalfHeight = Character.GetSimpleCollisionHalfHeight();
	const FVector Feet = Location - FVector(0, 0, HalfHeight);
	const FVector Delta = Location - State.LastLocation;
	const bool bJumped = !State.bHasLast || Delta.SizeSquared() > FMath::Square(300.f);
	State.LastLocation = Location;
	State.bHasLast = true;
	if (bJumped || Character.IsDead())
	{
		// Spawn, respawn or teleport: nothing to hear.
		State.Travelled = 0.f;
		State.AirTime = 0.f;
		State.Speed = 0.f;
		State.bGrounded = true;
		return;
	}

	// Grounded: a sphere nearly as wide as the capsule, so standing on an edge counts as standing.
	// (Remote players' movement components do not tick, so their movement mode cannot be asked.)
	const float ProbeRadius = Character.GetSimpleCollisionRadius() * 0.85f;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const bool bGrounded = GetWorld()->SweepTestByObjectType(Location, Feet + FVector(0, 0, ProbeRadius - 14.f), FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(ProbeRadius), FCollisionQueryParams(SCENE_QUERY_STAT(SGAudioGround), false, &Character));
	// Averaged over about a tenth of a second: positions arrive unevenly (network updates, corrections).
	const float RawSpeed = Delta.Size2D() / DeltaTime;
	State.Speed = FMath::Lerp(State.Speed, RawSpeed, FMath::Clamp(DeltaTime / 0.1f, 0.f, 1.f));
	const float Speed = State.Speed;
	const bool bLocal = Character.IsLocallyControlled();
	const double Now = GetWorld()->GetTimeSeconds();

	float WaterDepth = 0.f;
	if (const USGBlockoutSubsystem* Blockout = GetWorld()->GetSubsystem<USGBlockoutSubsystem>())
	{
		WaterDepth = Blockout->GetWaterDepthAt(Feet);
	}
	const ESGAudioSurface Surface = MapData.GetSurfaceAtFeet(Feet, WaterDepth);
	const bool bWet = Surface == ESGAudioSurface::Water || Surface == ESGAudioSurface::DeepWater;
	USoundAttenuation* Attenuation = bWet ? SplashAttenuation : StepAttenuation;
	// A little above the floor, or the floor itself would occlude the sound.
	const FVector SoundAt = Feet + FVector(0, 0, 12.f);
	// Your own steps are quieter than other people's and stay with you (2D); theirs are in the world.
	auto PlayStep = [this, bLocal, &SoundAt, Attenuation](FName Group, float Volume)
	{
		const float Pitch = FMath::FRandRange(0.93f, 1.07f);
		if (bLocal)
		{
			Play2D(Group, Volume * 0.6f, Pitch, StepConcurrency);
		}
		else
		{
			PlayAt(Group, SoundAt, Volume, Pitch, Attenuation, StepConcurrency);
		}
	};

	if (!bGrounded)
	{
		State.AirTime += DeltaTime;
		State.FallSpeed = -Delta.Z / DeltaTime;
		State.bGrounded = false;
		return;
	}
	if (!State.bGrounded)
	{
		State.bGrounded = true;
		if (State.AirTime > 0.2f)
		{
			const FName Group = bWet ? TEXT("Land_Water") : Surface == ESGAudioSurface::Steel ? TEXT("Land_Steel") : TEXT("Land_Concrete");
			PlayStep(Group, FMath::GetMappedRangeValueClamped(FVector2D(250.f, 1100.f), FVector2D(0.35f, 0.9f), State.FallSpeed));
			++Counters.Landings;
			State.Travelled = 0.f;
			State.LastStepTime = Now;
		}
		State.AirTime = 0.f;
	}

	// Cadence rises with speed (about 1.9 steps/s at a walk to 3.5 at a sprint), so stride length
	// does too. Wading is slow, heavy steps.
	const float Cadence = Surface == ESGAudioSurface::DeepWater ? 1.7f : FMath::GetMappedRangeValueClamped(FVector2D(150.f, 680.f), FVector2D(1.9f, 3.5f), Speed);
	const float Stride = FMath::Clamp(Speed / Cadence, 70.f, 220.f);

	if (Speed < 100.f)
	{
		// Only after really standing still does the next step come early (half a stride after
		// setting off). A brief dip (a strafe reversal, a held-back stick, a stalled network
		// update) changes nothing, or steps would stutter.
		State.StillTime += DeltaTime;
		if (State.StillTime > 0.3f)
		{
			State.Travelled = FMath::Max(State.Travelled, 0.5f * Stride);
		}
		return;
	}
	State.StillTime = 0.f;
	State.Travelled += Delta.Size2D();
	// Nobody takes more than about five steps a second.
	if (State.Travelled < Stride || Now - State.LastStepTime < 0.19)
	{
		return;
	}
	State.Travelled = 0.f;
	State.LastStepTime = Now;

	static const FName StepGroups[] = { TEXT("Step_Concrete"), TEXT("Step_Steel"), TEXT("Step_Water"), TEXT("Step_Wade") };
	float Volume = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 680.f), FVector2D(0.28f, 0.6f), Speed);
	if (bWet)
	{
		Volume = FMath::Max(Volume, Surface == ESGAudioSurface::DeepWater ? 0.6f : 0.45f);
	}
	if (Character.bIsCrouched)
	{
		Volume *= 0.4f;
	}
	PlayStep(StepGroups[static_cast<int32>(Surface)], Volume);
	++Counters.Steps[static_cast<int32>(Surface)];
}

void USGAudioSubsystem::TickReload()
{
	UWorld* World = GetWorld();
	const ASGCharacter* Character = GetLocalCharacter();
	const USGHitscanWeaponComponent* Weapon = Character && !Character->IsDead() ? Character->GetWeapon() : nullptr;
	const bool bReloading = Weapon && Weapon->IsReloading();
	if (bReloading == bWasReloading)
	{
		return;
	}
	bWasReloading = bReloading;
	for (FTimerHandle& Handle : ReloadTimers)
	{
		World->GetTimerManager().ClearTimer(Handle);
	}
	ReloadTimers.Reset();
	if (!bReloading)
	{
		// Finished (every part has played) or cut short by death: the timers above are gone.
		return;
	}

	// Magazine out, magazine in, bolt home, spread over the weapon's reload time.
	struct FPart
	{
		const TCHAR* Group;
		float When;
	};
	static const FPart Parts[] = { { TEXT("Reload_MagOut"), 0.10f }, { TEXT("Reload_MagIn"), 0.52f }, { TEXT("Reload_Bolt"), 0.82f } };
	for (const FPart& Part : Parts)
	{
		const FName Group = Part.Group;
		FTimerHandle& Handle = ReloadTimers.AddDefaulted_GetRef();
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Group]()
		{
			Play2D(Group, 0.55f, FMath::FRandRange(0.97f, 1.03f));
			++Counters.ReloadParts;
		}), FMath::Max(0.01f, Part.When * Weapon->GetStats().ReloadSeconds), false);
	}
}

void USGAudioSubsystem::TickAmbience(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!bHasListener)
	{
		return;
	}
	const float Inside = ListenerEnclosure;
	const float Outside = 1.f - Inside;

	// Weather: under open sky you hear wind and rain; inside, the wind is a dull moan and the rain
	// is on the roof.
	if (MapData.Wind > 0.f)
	{
		DriveLoop(WindLoop, TEXT("Amb_Wind"), 0.5f * MapData.Wind * FMath::Lerp(1.f, 0.3f, Inside));
		if (WindLoop)
		{
			WindLoop->SetLowPassFilterEnabled(true);
			WindLoop->SetLowPassFilterFrequency(FMath::Lerp(20000.f, 700.f, FMath::Sqrt(Inside)));
		}
	}
	if (MapData.Rain > 0.f)
	{
		DriveLoop(RainLoop, TEXT("Amb_Rain"), 0.45f * MapData.Rain * FMath::Pow(Outside, 1.5f));
		DriveLoop(RainRoofLoop, TEXT("Amb_RainRoof"), 0.5f * MapData.Rain * Inside);
	}
	if (MapData.ThunderMaxSeconds > 0.f && World->GetTimeSeconds() >= NextThunderTime)
	{
		NextThunderTime = World->GetTimeSeconds() + FMath::FRandRange(MapData.ThunderMinSeconds, MapData.ThunderMaxSeconds);
		const FVector Direction = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
		PlayAt(TEXT("Thunder"), ListenerLocation + Direction * 5000.f + FVector(0, 0, 2000.f),
			FMath::FRandRange(0.35f, 0.75f) * FMath::Lerp(1.f, 0.55f, Inside), FMath::FRandRange(0.9f, 1.05f), PanOnlyAttenuation);
		++Counters.Thunder;
	}

	// The sea is a line, not a point: its emitter slides along the shore to stay abreast of the listener.
	if (MapData.bHasSea)
	{
		const FVector Shore = FMath::ClosestPointOnSegment(ListenerLocation, MapData.SeaFrom, MapData.SeaTo);
		DriveLoop(SeaLoop, TEXT("Amb_Sea"), 0.6f * FMath::Lerp(1.f, 0.35f, Inside), 1.f, &Shore, SeaAttenuation);
	}

	// Turbine drums idle in Calm and run up after T 0.
	ASGShiftDirector* Director = GetDirector();
	const TOptional<double> Since = Director ? Director->GetSecondsSinceShift() : TOptional<double>();
	const float Spin = Since.IsSet() ? static_cast<float>(FMath::Clamp(Since.GetValue() / MapData.TurbineSpinUpSeconds, 0.0, 1.0)) : 0.f;
	for (int32 Index = 0; Index < MapData.Turbines.Num(); ++Index)
	{
		// Each drum runs a touch off the others, so four of them beat instead of sounding like one.
		const float Detune = 1.f + 0.012f * (Index - 1.5f);
		DriveLoop(TurbineLoops[Index], TEXT("Amb_Turbine"), FMath::Lerp(0.2f, 0.5f, Spin), FMath::Lerp(0.7f, 1.f, Spin) * Detune, &MapData.Turbines[Index], MachineAttenuation);
	}

	// Channel and basin water: lapping in Calm; a trickle from T-10, the roar of the flood while it
	// rises, then deep moving water.
	if (!MapData.WaterRects.IsEmpty())
	{
		const float Rise = Director ? Director->GetStepAlpha(MapData.WaterStart, MapData.WaterDuration) : 0.f;
		const float Trickle = Since.IsSet() ? 0.15f * static_cast<float>(FMath::Clamp((Since.GetValue() + 10.0) / 10.0, 0.0, 1.0)) : 0.f;
		const float Settled = Since.IsSet() ? static_cast<float>(FMath::Clamp((Since.GetValue() - MapData.WaterStart - MapData.WaterDuration) / 10.0, 0.0, 1.0)) : 0.f;
		const FVector Nearest = MapData.GetClosestWaterPoint(ListenerLocation, MapData.GetWaterTopZ(Rise));
		DriveLoop(WaterLapLoop, TEXT("Amb_WaterLap"), 0.4f * (1.f - Rise) + 0.3f * Settled, 1.f, &Nearest, WaterAttenuation);
		DriveLoop(WaterSurgeLoop, TEXT("Amb_WaterSurge"), 0.9f * FMath::Max(Trickle, Rise) * FMath::Lerp(1.f, 0.5f, Settled), 1.f, &Nearest, WaterAttenuation);
	}
}

void USGAudioSubsystem::TickShift()
{
	ASGShiftDirector* Director = GetDirector();
	const TOptional<double> Since = Director ? Director->GetSecondsSinceShift() : TOptional<double>();
	const float Warning = Director ? Director->GetWarningSeconds() : 0.f;

	// Siren (docs/maps/TIDEWALL.md 6.1): from the warning to T 0, then it runs down. A rotor siren's
	// pitch is its speed, so spin-up and run-down are the loop pitched. Each horn is heard late by
	// its distance, which gives the staggered echo of a real site.
	for (int32 Index = 0; Index < MapData.Sirens.Num(); ++Index)
	{
		float Volume = 0.f;
		float Pitch = 1.f;
		if (Since.IsSet() && bHasListener)
		{
			const double Heard = Since.GetValue() - FVector::Dist(MapData.Sirens[Index], ListenerLocation) / SpeedOfSoundCm;
			const double Into = Heard + Warning;
			if (Into >= 0.0 && Heard <= 0.0)
			{
				Pitch = FMath::Lerp(0.3f, 1.f, FMath::Pow(static_cast<float>(FMath::Clamp(Into / SirenSpinUp, 0.0, 1.0)), 0.7f));
				// Full for the first seconds to get attention, then held lower so the fight stays audible.
				Volume = static_cast<float>(FMath::Clamp(Into / 1.0, 0.0, 1.0)) * FMath::Lerp(1.f, 0.5f, SmoothStep(4.f, 7.f, static_cast<float>(Into)));
			}
			else if (Heard > 0.0 && Heard < SirenSpinDown)
			{
				const float Down = static_cast<float>(Heard / SirenSpinDown);
				Pitch = FMath::Lerp(1.f, 0.25f, Down);
				Volume = FMath::Lerp(1.f, 0.5f, SmoothStep(4.f, 7.f, Warning)) * (1.f - Down * Down);
			}
		}
		TObjectPtr<UAudioComponent>& Loop = SirenLoops[Index];
		const bool bWasOn = Loop != nullptr;
		DriveLoop(Loop, TEXT("Siren_Loop"), 0.6f * Volume, Pitch, &MapData.Sirens[Index], SirenAttenuation);
		Counters.SirenStarts += !bWasOn && Loop ? 1 : 0;
	}

	// Doors, shutters and the bridge: a drive running while each moves, and a slam when it seats.
	for (int32 Index = 0; Index < MapData.Movers.Num(); ++Index)
	{
		const FSGAudioMapData::FMover& Mover = MapData.Movers[Index];
		const double Into = Since.IsSet() ? Since.GetValue() - Mover.Start : -1.0;
		const bool bMoving = Into >= 0.0 && Into < Mover.Duration;
		const FVector Location = Mover.CalmLocation + Mover.Offset * static_cast<float>(FMath::Clamp(Into / Mover.Duration, 0.0, 1.0));
		// Fade in and out over a quarter second so the drive does not click on.
		const float Edge = static_cast<float>(FMath::Min(Into, Mover.Duration - Into));
		DriveLoop(MoverLoops[Index], TEXT("Mover_Loop"), bMoving ? 0.6f * FMath::Clamp(Edge / 0.25f, 0.05f, 1.f) : 0.f, 1.f, &Location, MachineAttenuation);

		// One slam per Shift, and only when it was heard moving: a map set straight to Surge has
		// nothing to slam. The latch matters because the synced clock can step back a few ms.
		if (Into < 0.0)
		{
			MoverSeated[Index] = false;
		}
		else if (MoverWasMoving[Index] && !bMoving && Into >= Mover.Duration && !MoverSeated[Index])
		{
			MoverSeated[Index] = true;
			PlayAt(TEXT("Mover_Stop"), Location, 0.8f, FMath::FRandRange(0.92f, 1.06f), MachineAttenuation);
			++Counters.MoverStops;
		}
		MoverWasMoving[Index] = bMoving;
	}
}

void USGAudioSubsystem::TickStations()
{
	// Crew stations (docs/maps/TIDEWALL.md 11.2): the chain rattles for as long as someone hauls on
	// it, then the door runs and slams. All of it is read from the station's replicated state.
	int32 Index = 0;
	for (TActorIterator<ASGCrewStation> It(GetWorld()); It; ++It, ++Index)
	{
		const ASGCrewStation* Station = *It;
		if (StationChainLoops.Num() <= Index)
		{
			StationChainLoops.SetNum(Index + 1);
			StationDoorLoops.SetNum(Index + 1);
			StationWasMoving.SetNum(Index + 1);
			StationStoppedFor.SetNum(Index + 1);
		}
		if (!Station->IsConfigured())
		{
			continue;
		}
		if (!StationAttenuation)
		{
			// Heard as far as the station says (30 m, docs/maps/TIDEWALL.md 11.2), duller through a wall.
			StationAttenuation = MakeAttenuation(this, 200.f, FMath::Max(Station->GetConfig().AudibleCm - 200.f, 500.f), -40.f, 3000.f, true);
		}
		const ASGCharacter* Holder = Station->GetHolder();
		const FVector Chain = Holder ? Station->GetNearestChain(Holder->GetActorLocation()) : FVector::ZeroVector;
		// The haul speeds up a little as the hold nears its end, so a listener can tell how far it is.
		DriveLoop(StationChainLoops[Index], TEXT("Station_Chain"), Holder ? 0.7f : 0.f, FMath::Lerp(0.92f, 1.08f, Station->GetHoldAlpha()), &Chain, StationAttenuation);

		const bool bMoving = Station->IsMoving();
		const FVector Door = Station->GetDoorwayCenter();
		DriveLoop(StationDoorLoops[Index], TEXT("Mover_Loop"), bMoving ? 0.6f : 0.f, 1.2f, &Door, StationAttenuation);
		// One stop per movement: the synced clock can step back across the end of the travel.
		if (StationWasMoving[Index] && !bMoving && StationStoppedFor[Index] != Station->GetMoveStartTime())
		{
			StationStoppedFor[Index] = Station->GetMoveStartTime();
			// Shut, it slams into the sill; open, it clangs lighter against its stop.
			PlayAt(TEXT("Mover_Stop"), Door, Station->IsShut() ? 0.8f : 0.6f, Station->IsShut() ? FMath::FRandRange(1.0f, 1.08f) : FMath::FRandRange(1.3f, 1.4f), StationAttenuation);
			++Counters.StationStops;
		}
		Counters.StationHauls += Holder && !StationWasHeld.Contains(Index) ? 1 : 0;
		if (Holder)
		{
			StationWasHeld.Add(Index);
		}
		else
		{
			StationWasHeld.Remove(Index);
		}
		StationWasMoving[Index] = bMoving;
	}
}

// ---------------------------------------------------------------------------
// Recording and the demo run

void USGAudioSubsystem::StartRecording(float Seconds, const FString& Name)
{
	UWorld* World = GetWorld();
	if (!World || bRecording)
	{
		return;
	}
	bRecording = true;
	RecordingName = FPaths::MakeValidFileName(Name.IsEmpty() ? TEXT("capture") : Name);
	UAudioMixerBlueprintLibrary::StartRecordingOutput(World, Seconds);
	World->GetTimerManager().SetTimer(RecordingTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { StopRecording(); }), FMath::Max(0.5f, Seconds), false);
	UE_LOG(LogSGAudio, Log, TEXT("Recording %.0f s of audio output."), Seconds);
}

void USGAudioSubsystem::StopRecording()
{
	UWorld* World = GetWorld();
	if (!World || !bRecording)
	{
		return;
	}
	bRecording = false;
	World->GetTimerManager().ClearTimer(RecordingTimer);
	const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AudioCaptures"));
	UAudioMixerBlueprintLibrary::StopRecordingOutput(World, EAudioRecordingExportType::WavFile, RecordingName, Directory);
	UE_LOG(LogSGAudio, Log, TEXT("Audio capture saved to %s/%s.wav"), *Directory, *RecordingName);
}

void USGAudioSubsystem::RunDemo(bool bQuitWhenDone)
{
	UWorld* World = GetWorld();
	if (!World || !DemoTimers.IsEmpty())
	{
		return;
	}
	auto At = [this, World](float Time, TFunction<void()> Step)
	{
		FTimerHandle& Handle = DemoTimers.AddDefaulted_GetRef();
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Step)), Time, false);
	};
	auto Exec = [World](const TCHAR* Command)
	{
		GEngine->Exec(World, Command);
	};
	auto Fire = [this](bool bFire)
	{
		if (const ASGCharacter* Character = GetLocalCharacter())
		{
			bFire ? Character->GetWeapon()->StartFire() : Character->GetWeapon()->StopFire();
		}
	};
	// Standalone only (needs authority): puts the player on a surface the walk-around cannot reach.
	auto Teleport = [this](const TOptional<FVector>& Floor)
	{
		ASGCharacter* Character = GetLocalCharacter();
		if (Character && Character->HasAuthority() && Floor.IsSet())
		{
			Character->SetActorLocation(Floor.GetValue() + FVector(0, 0, Character->GetSimpleCollisionHalfHeight() + 10.f));
		}
	};

	UE_LOG(LogSGAudio, Log, TEXT("AUDIODEMO start"));
	StartRecording(50.f, TEXT("demo"));
	// Indoors on concrete.
	At(1.0f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 1")); });             // walk
	At(4.0f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 2")); });             // sprint
	At(7.0f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 0")); });
	At(7.5f, [Fire]() { Fire(true); });                                // single shot
	At(7.57f, [Fire]() { Fire(false); });
	At(8.8f, [Fire]() { Fire(true); });                                // burst
	At(9.5f, [Fire]() { Fire(false); });
	At(10.0f, [this]()
	{
		if (const ASGCharacter* Character = GetLocalCharacter())
		{
			Character->GetWeapon()->RequestReload();
		}
	});
	// Ankle-deep in the Calm basin, then outdoors on steel.
	At(12.3f, [this, Teleport]() { Teleport(MapData.DemoWater); });
	At(12.5f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 1")); });
	At(14.5f, [this, Teleport]() { Teleport(MapData.DemoSteel); });
	At(15.5f, [this]()
	{
		if (ASGCharacter* Character = GetLocalCharacter())
		{
			Character->Jump();
		}
	});
	At(16.0f, [this]() { FireTestShots(40.f, 5); });                   // incoming, close
	At(18.0f, [this]() { FireTestShots(70.f, 5); });                   // incoming, mid: crack, then report
	At(20.0f, [this]() { FireTestShots(95.f, 4); });                   // incoming from the carbine's full range
	At(21.4f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 0")); });
	At(21.6f, [Fire]() { Fire(true); });                               // burst in the open
	At(22.2f, [Fire]() { Fire(false); });
	// The Shift, with a short 10 s warning (matches use 20 s): T 0 at 32.5 s, flood complete at 40.5 s.
	At(22.5f, [Exec]() { Exec(TEXT("sg.Shift.Start 10")); });
	At(41.0f, [this, Teleport]() { Teleport(MapData.DemoWater); });    // into the flooded basin
	At(41.5f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 1")); });
	At(47.0f, [Exec]() { Exec(TEXT("sg.Bot.Strafe 0")); });
	At(51.0f, [this, bQuitWhenDone]()
	{
		LogDemoSummary();
		DemoTimers.Reset();
		if (bQuitWhenDone)
		{
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr, EQuitPreference::Quit, false);
		}
	});
}

void USGAudioSubsystem::LogDemoSummary() const
{
	const FSGAudioCounters& C = Counters;
	UE_LOG(LogSGAudio, Log, TEXT("AUDIODEMO groups=%d localShots=%d remoteShots=%d distantLayers=%d cracks=%d impactsConcrete=%d impactsSteel=%d impactsWater=%d stepsConcrete=%d stepsSteel=%d stepsWater=%d stepsWade=%d landings=%d reloadParts=%d sirenStarts=%d moverStops=%d thunder=%d missingSounds=%d enclosure=%.2f"),
		Groups.Num(), C.LocalShots, C.RemoteShots, C.DistantLayers, C.Cracks, C.Impacts[0], C.Impacts[1], C.Impacts[2],
		C.Steps[0], C.Steps[1], C.Steps[2], C.Steps[3], C.Landings, C.ReloadParts, C.SirenStarts, C.MoverStops, C.Thunder, C.MissingSounds, ListenerEnclosure);
}
