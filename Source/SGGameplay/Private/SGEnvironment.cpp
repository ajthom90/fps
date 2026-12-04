#include "SGEnvironment.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SGRainActor.h"
#include "SGVideoDefaults.h"
#include "ShaderPipelineCache.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGEnvironment, Log, All);

namespace
{
	const TCHAR* EnvCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* EnvEmissiveMaterialPath = TEXT("/Game/Materials/M_SG_Emissive.M_SG_Emissive");

	float Num(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float Default)
	{
		double Value = Default;
		return Obj.IsValid() && Obj->TryGetNumberField(Field, Value) ? static_cast<float>(Value) : Default;
	}

	FLinearColor Color(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, const FLinearColor& Default)
	{
		FString Hex;
		return Obj.IsValid() && Obj->TryGetStringField(Field, Hex) ? FLinearColor(FColor::FromHex(Hex)) : Default;
	}

	TSharedPtr<FJsonObject> Child(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		const TSharedPtr<FJsonObject>* Out = nullptr;
		return Obj.IsValid() && Obj->TryGetObjectField(Field, Out) ? *Out : nullptr;
	}

	bool Has(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		return Obj.IsValid() && Obj->HasField(Field);
	}

	FActorSpawnParameters AlwaysSpawn()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return Params;
	}

	// ---- Graphics-quality switches for what SpawnSky makes (docs/PERFORMANCE.md) ----
	//
	// The engine's quality groups cannot reach component properties, so these console variables do.
	// Config/DefaultScalability.ini sets them per quality level; the console can set them too. A
	// negative value means "what the map's JSON says". SpawnSky remembers what it spawned and the
	// JSON's values; ApplyGfx puts the two together whenever a variable changes.

	bool bGfxDirty = false;
	void MarkGfxDirty(IConsoleVariable*) { bGfxDirty = true; }

#define SG_GFX_CVAR(Type, Name, Var, Default, Help) \
	Type Var = Default; \
	FAutoConsoleVariableRef CVar##Var(TEXT(Name), Var, TEXT(Help), FConsoleVariableDelegate::CreateStatic(&MarkGfxDirty), ECVF_Scalability)

	SG_GFX_CVAR(int32, "sg.Gfx.CloudShadows", GfxCloudShadows, 1, "1: clouds shadow the ground and the air (the sun's cloud shadow map). 0: no cloud shadow map; the sun is dimmed by the map's sun.noCloudShadowScale so sunlit ground keeps its average brightness.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudShadowExtentKm", GfxCloudShadowExtentKm, -1.f, "Radius the cloud shadow map covers around the camera, km. Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudShadowResolutionScale", GfxCloudShadowResolutionScale, -1.f, "Cloud shadow map resolution, in units of 512 pixels a side. Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudShadowSampleScale", GfxCloudShadowSampleScale, -1.f, "Scale on the ray samples per cloud shadow map pixel. Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.NoCloudShadowSunScale", GfxNoCloudShadowSunScale, -1.f, "Sun intensity multiplier while sg.Gfx.CloudShadows is 0. Negative: the map's sun.noCloudShadowScale.");
	SG_GFX_CVAR(int32, "sg.Gfx.ShadowsOnClouds", GfxShadowsOnClouds, -1, "1/0: opaque shadows fall on the clouds (the sun's bCastShadowsOnClouds). Negative: the map's value.");
	SG_GFX_CVAR(int32, "sg.Gfx.ShadowsOnAtmosphere", GfxShadowsOnAtmosphere, -1, "1/0: shadows fall on the atmosphere (the sun's bCastShadowsOnAtmosphere). Negative: the map's value.");
	SG_GFX_CVAR(int32, "sg.Gfx.Clouds", GfxClouds, 1, "1: volumetric clouds. 0: no cloud layer; the sky, sky light and sun take the map's clouds.off values so the sky still reads as overcast.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudViewSampleScale", GfxCloudViewSampleScale, -1.f, "Scale on the ray samples per pixel when the clouds are drawn (1 = 96 samples). Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudShadowViewSampleScale", GfxCloudShadowViewSampleScale, -1.f, "Scale on the samples each cloud sample traces towards the sun (1 = 10 samples). Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudReflectionSampleScale", GfxCloudReflectionSampleScale, -1.f, "Scale on the ray samples per pixel for clouds in the sky light capture. Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudShadowTracingKm", GfxCloudShadowTracingKm, -1.f, "How far each cloud sample traces towards the sun, km. Negative: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.CloudTracingMaxKm", GfxCloudTracingMaxKm, -1.f, "How far a view ray is traced through the cloud layer, km. Negative: the map's value.");
	SG_GFX_CVAR(int32, "sg.Gfx.SkyCaptureResolution", GfxSkyCaptureResolution, 0, "Sky light cubemap size in pixels a side (a power of two). 0: the map's value.");
	SG_GFX_CVAR(float, "sg.Gfx.SkyCaptureHold", GfxSkyCaptureHold, 5.f, "On a map whose sky does not move: capture the sky light for this many seconds after the level starts or a sky setting changes, then hold the result (r.SkyLight.RealTimeReflectionCapture 0). 0: capture all the time.");
	SG_GFX_CVAR(float, "sg.Gfx.LumenQuality", GfxLumenQuality, -1.f, "Overrides the post volume's four Lumen quality values at once. Negative: the map's values.");
#undef SG_GFX_CVAR

	struct FGfxState
	{
		TWeakObjectPtr<UDirectionalLightComponent> Sun;
		TWeakObjectPtr<UVolumetricCloudComponent> Cloud;
		TWeakObjectPtr<USkyLightComponent> SkyLight;
		TWeakObjectPtr<USkyAtmosphereComponent> Atmosphere;
		TWeakObjectPtr<APostProcessVolume> Post;

		// What the map's JSON asked for.
		float SunLux = 9.f;
		float NoCloudShadowSunScale = 1.f;
		float CloudShadowExtentKm = 150.f;
		float CloudShadowResolutionScale = 1.f;
		float CloudShadowSampleScale = 1.f;
		bool bShadowsOnClouds = true;
		bool bShadowsOnAtmosphere = true;
		float CloudViewSampleScale = 1.f;
		float CloudShadowViewSampleScale = 1.f;
		float CloudReflectionSampleScale = 1.f;
		float CloudShadowTracingKm = 15.f;
		float CloudTracingMaxKm = 50.f;
		float SkyLightIntensity = 1.f;
		int32 SkyCaptureResolution = 128;
		bool bStaticSky = false;
		bool bHasSkyLuminance = false;
		FLinearColor SkyLuminance = FLinearColor::White;
		// The look with the cloud layer off (clouds.off in the JSON).
		float OffSunScale = 1.f;
		float OffSkyLightScale = 1.f;
		bool bHasOffSkyLuminance = false;
		FLinearColor OffSkyLuminance = FLinearColor::White;
		float Lumen[4] = { 1.f, 1.f, 1.f, 1.f };

		// Sky light capture window: real time while Now < CaptureUntil or too few frames have gone by.
		double CaptureUntil = 0.0;
		int32 CaptureFrames = 0;
		bool bHolding = false;
		// The last frame that took far longer than its neighbours, and a running average to judge that by.
		double LastHitch = 0.0;
		float SmoothedDelta = 0.f;
		FTSTicker::FDelegateHandle Ticker;
	};
	FGfxState Gfx;

	// A full time-sliced capture takes 16 frames; wait for several so a slow first frame cannot leave a half-made sky light.
	constexpr int32 MinCaptureFrames = 96;

	float Pick(float CVarValue, float MapValue) { return CVarValue >= 0.f ? CVarValue : MapValue; }
	bool Pick(int32 CVarValue, bool bMapValue) { return CVarValue >= 0 ? CVarValue > 0 : bMapValue; }

	void SetSkyCaptureLive(bool bLive)
	{
		static IConsoleVariable* Capture = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SkyLight.RealTimeReflectionCapture"));
		if (Capture && (Capture->GetInt() != 0) != bLive)
		{
			// At code priority: a value typed in the console still wins.
			Capture->Set(bLive ? 1 : 0, ECVF_SetByCode);
		}
		Gfx.bHolding = !bLive;
	}

	void OpenSkyCaptureWindow()
	{
		Gfx.CaptureUntil = FPlatformTime::Seconds() + FMath::Max(0.f, GfxSkyCaptureHold);
		Gfx.CaptureFrames = 0;
		SetSkyCaptureLive(true);
	}

	void ApplyGfx()
	{
		bGfxDirty = false;
		const bool bClouds = GfxClouds > 0;
		const bool bCloudShadows = bClouds && GfxCloudShadows > 0;

		if (UDirectionalLightComponent* Sun = Gfx.Sun.Get())
		{
			float Lux = Gfx.SunLux;
			if (!bClouds)
			{
				Lux *= Gfx.OffSunScale;
			}
			else if (!bCloudShadows)
			{
				Lux *= Pick(GfxNoCloudShadowSunScale, Gfx.NoCloudShadowSunScale);
			}
			Sun->SetIntensity(Lux);
			Sun->bCastCloudShadows = bCloudShadows;
			// Not under 10 km: the map's light sits two extents up-sun, and has to stay above the cloud layer with the sun this low.
			Sun->CloudShadowExtent = FMath::Max(10.f, Pick(GfxCloudShadowExtentKm, Gfx.CloudShadowExtentKm));
			Sun->CloudShadowMapResolutionScale = FMath::Clamp(Pick(GfxCloudShadowResolutionScale, Gfx.CloudShadowResolutionScale), 0.0625f, 8.f);
			Sun->CloudShadowRaySampleCountScale = FMath::Clamp(Pick(GfxCloudShadowSampleScale, Gfx.CloudShadowSampleScale), 0.25f, 8.f);
			Sun->bCastShadowsOnClouds = Pick(GfxShadowsOnClouds, Gfx.bShadowsOnClouds);
			Sun->bCastShadowsOnAtmosphere = Pick(GfxShadowsOnAtmosphere, Gfx.bShadowsOnAtmosphere);
			Sun->MarkRenderStateDirty();
		}
		if (UVolumetricCloudComponent* Cloud = Gfx.Cloud.Get())
		{
			Cloud->SetVisibility(bClouds);
			Cloud->SetViewSampleCountScale(Pick(GfxCloudViewSampleScale, Gfx.CloudViewSampleScale));
			Cloud->SetShadowViewSampleCountScale(Pick(GfxCloudShadowViewSampleScale, Gfx.CloudShadowViewSampleScale));
			Cloud->SetReflectionViewSampleCountScale(Pick(GfxCloudReflectionSampleScale, Gfx.CloudReflectionSampleScale));
			Cloud->SetShadowTracingDistance(Pick(GfxCloudShadowTracingKm, Gfx.CloudShadowTracingKm));
			Cloud->SetTracingMaxDistance(Pick(GfxCloudTracingMaxKm, Gfx.CloudTracingMaxKm));
		}
		if (USkyAtmosphereComponent* Atmosphere = Gfx.Atmosphere.Get())
		{
			if (!bClouds && Gfx.bHasOffSkyLuminance)
			{
				Atmosphere->SetSkyLuminanceFactor(Gfx.OffSkyLuminance);
			}
			else if (Gfx.bHasSkyLuminance || Gfx.bHasOffSkyLuminance)
			{
				Atmosphere->SetSkyLuminanceFactor(Gfx.bHasSkyLuminance ? Gfx.SkyLuminance : FLinearColor::White);
			}
		}
		if (USkyLightComponent* SkyLight = Gfx.SkyLight.Get())
		{
			SkyLight->SetIntensity(Gfx.SkyLightIntensity * (bClouds ? 1.f : Gfx.OffSkyLightScale));
			const int32 Resolution = FMath::Clamp<int32>(FMath::RoundUpToPowerOfTwo(GfxSkyCaptureResolution > 0 ? GfxSkyCaptureResolution : Gfx.SkyCaptureResolution), 16, 1024);
			if (SkyLight->CubemapResolution != Resolution)
			{
				SkyLight->CubemapResolution = Resolution;
				SkyLight->MarkRenderStateDirty();
			}
		}
		if (APostProcessVolume* Post = Gfx.Post.Get())
		{
			FPostProcessSettings& S = Post->Settings;
			S.LumenSceneLightingQuality = Pick(GfxLumenQuality, Gfx.Lumen[0]);
			S.LumenSceneDetail = Pick(GfxLumenQuality, Gfx.Lumen[1]);
			S.LumenFinalGatherQuality = Pick(GfxLumenQuality, Gfx.Lumen[2]);
			S.LumenReflectionQuality = Pick(GfxLumenQuality, Gfx.Lumen[3]);
		}
		// Whatever changed, the held sky light is out of date: capture again for a while.
		OpenSkyCaptureWindow();
		UE_LOG(LogSGEnvironment, Log, TEXT("Gfx: clouds %d, cloud shadows %d (extent %.0f km, resolution x%.2f, samples x%.2f), cloud view samples x%.2f, sky capture %d px, hold after %.1f s%s"),
			bClouds ? 1 : 0, bCloudShadows ? 1 : 0, Pick(GfxCloudShadowExtentKm, Gfx.CloudShadowExtentKm), Pick(GfxCloudShadowResolutionScale, Gfx.CloudShadowResolutionScale),
			Pick(GfxCloudShadowSampleScale, Gfx.CloudShadowSampleScale), Pick(GfxCloudViewSampleScale, Gfx.CloudViewSampleScale),
			GfxSkyCaptureResolution > 0 ? GfxSkyCaptureResolution : Gfx.SkyCaptureResolution, GfxSkyCaptureHold, Gfx.bStaticSky ? TEXT("") : TEXT(" (sky moves: never held)"));
	}

	bool TickGfx(float DeltaSeconds)
	{
		if (!Gfx.SkyLight.IsValid())
		{
			// The level is gone. Leave the engine's capture switch as we found it.
			if (Gfx.bHolding)
			{
				SetSkyCaptureLive(true);
			}
			return true;
		}
		if (bGfxDirty)
		{
			ApplyGfx();
		}
		++Gfx.CaptureFrames;
		const double Now = FPlatformTime::Seconds();
		// On a first launch the cloud material's shaders and pipelines may still be compiling when the
		// window is over, and a capture taken then has no clouds in it. Frames hitch while that goes
		// on, so the hold waits for three quiet seconds (or a minute, whichever comes first).
		if (Gfx.SmoothedDelta > 0.f && DeltaSeconds > 0.05f && DeltaSeconds > 2.5f * Gfx.SmoothedDelta)
		{
			Gfx.LastHitch = Now;
		}
		Gfx.SmoothedDelta = Gfx.SmoothedDelta > 0.f ? FMath::Lerp(Gfx.SmoothedDelta, DeltaSeconds, 0.05f) : DeltaSeconds;
		const bool bQuiet = (Now - Gfx.LastHitch >= 3.0 && FShaderPipelineCache::NumPrecompilesRemaining() == 0) || Now >= Gfx.CaptureUntil + 60.0;
		const bool bWanted = Gfx.bStaticSky && GfxSkyCaptureHold > 0.f;
		// Once held it stays held until something reopens the window: switching the capture is itself a
		// hitch (the renderer rebuilds its mesh draw commands), and must not count as a reason to capture again.
		const bool bHold = bWanted && (Gfx.bHolding || (Now >= Gfx.CaptureUntil && Gfx.CaptureFrames >= MinCaptureFrames && bQuiet));
		if (bHold != Gfx.bHolding)
		{
			SetSkyCaptureLive(!bHold);
		}
		return true;
	}
}

void SGEnvironment::SpawnSky(UWorld& World, const TSharedPtr<FJsonObject>& Environment)
{
	const FActorSpawnParameters Params = AlwaysSpawn();

	// Sun: low, raking along the wall. How strong, warm and wide it is comes from the JSON.
	const TSharedPtr<FJsonObject> SunCfg = Child(Environment, TEXT("sun"));
	const FRotator SunRotation(Num(SunCfg, TEXT("pitch"), -20.f), Num(SunCfg, TEXT("yaw"), -35.f), 0.f);
	if (ADirectionalLight* Sun = World.SpawnActor<ADirectionalLight>(FVector::ZeroVector, SunRotation, Params))
	{
		UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		Light->SetMobility(EComponentMobility::Movable);
		Gfx.SunLux = Num(SunCfg, TEXT("lux"), 9.f);
		Light->SetIntensity(Gfx.SunLux);
		Light->SetUseTemperature(true);
		Light->SetTemperature(Num(SunCfg, TEXT("kelvin"), 5200.f));
		Light->SetLightSourceAngle(Num(SunCfg, TEXT("sourceAngle"), 0.8f));
		Light->SetAtmosphereSunLight(true);
		Light->SetVolumetricScatteringIntensity(Num(SunCfg, TEXT("shaftIntensity"), 1.5f));
		// Clouds shadow the ground and the air, which is what breaks the light into patches. The map
		// covers cloudShadowExtentKm around the camera with 512 x cloudShadowResolutionScale pixels a
		// side, each tracing 16 x cloudShadowSampleScale samples (more with the sun near the horizon).
		// ApplyGfx sets these, and the switches, from the values kept here.
		Light->CloudShadowStrength = Num(SunCfg, TEXT("cloudShadowStrength"), 0.8f);
		Gfx.Sun = Light;
		Gfx.NoCloudShadowSunScale = Num(SunCfg, TEXT("noCloudShadowScale"), 1.f);
		Gfx.CloudShadowExtentKm = Num(SunCfg, TEXT("cloudShadowExtentKm"), 150.f);
		Gfx.CloudShadowResolutionScale = Num(SunCfg, TEXT("cloudShadowResolutionScale"), 1.f);
		Gfx.CloudShadowSampleScale = Num(SunCfg, TEXT("cloudShadowSampleScale"), 1.f);
		Gfx.bShadowsOnClouds = Num(SunCfg, TEXT("shadowsOnClouds"), 1.f) > 0.f;
		Gfx.bShadowsOnAtmosphere = Num(SunCfg, TEXT("shadowsOnAtmosphere"), 1.f) > 0.f;
	}

	const TSharedPtr<FJsonObject> AtmosphereCfg = Child(Environment, TEXT("atmosphere"));
	if (ASkyAtmosphere* Atmosphere = World.SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		USkyAtmosphereComponent* Sky = Atmosphere->GetComponent();
		Gfx.Atmosphere = Sky;
		// Sea haze: more Mie scattering than a clear day.
		Sky->SetMieScatteringScale(Num(AtmosphereCfg, TEXT("mieScale"), 0.012f));
		Sky->SetMieAnisotropy(Num(AtmosphereCfg, TEXT("mieAnisotropy"), 0.8f));
		Sky->SetAerialPespectiveViewDistanceScale(Num(AtmosphereCfg, TEXT("aerialPerspective"), 1.5f));
		// Less Rayleigh scattering takes the blue out of the sky; skyLuminance tints what is left.
		if (Has(AtmosphereCfg, TEXT("rayleighScale")))
		{
			Sky->SetRayleighScatteringScale(Num(AtmosphereCfg, TEXT("rayleighScale"), 0.0331f));
		}
		if (Has(AtmosphereCfg, TEXT("otherAbsorptionScale")))
		{
			// Ozone. With little Rayleigh scattering left, its absorption turns the sky violet.
			Sky->SetOtherAbsorptionScale(Num(AtmosphereCfg, TEXT("otherAbsorptionScale"), 0.001881f));
		}
		Gfx.bHasSkyLuminance = Has(AtmosphereCfg, TEXT("skyLuminance"));
		Gfx.SkyLuminance = Color(AtmosphereCfg, TEXT("skyLuminance"), FLinearColor::White);
		if (Gfx.bHasSkyLuminance)
		{
			Sky->SetSkyLuminanceFactor(Gfx.SkyLuminance);
		}
	}

	const TSharedPtr<FJsonObject> CloudCfg = Child(Environment, TEXT("clouds"));
	// How the sky is dressed when the cloud layer is switched off (sg.Gfx.Clouds 0), so it still reads as overcast.
	const TSharedPtr<FJsonObject> CloudOffCfg = Child(CloudCfg, TEXT("off"));
	Gfx.OffSunScale = Num(CloudOffCfg, TEXT("sunScale"), 1.f);
	Gfx.OffSkyLightScale = Num(CloudOffCfg, TEXT("skyLightScale"), 1.f);
	Gfx.bHasOffSkyLuminance = Has(CloudOffCfg, TEXT("skyLuminance"));
	Gfx.OffSkyLuminance = Color(CloudOffCfg, TEXT("skyLuminance"), FLinearColor::White);
	// The sky holds still when the cloud material's wind is zero, which is what lets the sky light be captured once and held.
	Gfx.bStaticSky = Num(CloudCfg, TEXT("staticSky"), 0.f) > 0.f;
	Gfx.Cloud = nullptr;
	if (Num(CloudCfg, TEXT("enabled"), 1.f) > 0.f)
	{
		if (AVolumetricCloud* Clouds = World.SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			UVolumetricCloudComponent* Cloud = Clouds->FindComponentByClass<UVolumetricCloudComponent>();
			Cloud->SetLayerBottomAltitude(Num(CloudCfg, TEXT("bottomKm"), 1.2f));
			Cloud->SetLayerHeight(Num(CloudCfg, TEXT("heightKm"), 6.f));
			Gfx.Cloud = Cloud;
			Gfx.CloudViewSampleScale = Num(CloudCfg, TEXT("viewSampleScale"), Cloud->ViewSampleCountScale);
			Gfx.CloudShadowViewSampleScale = Num(CloudCfg, TEXT("shadowViewSampleScale"), Cloud->ShadowViewSampleCountScale);
			Gfx.CloudReflectionSampleScale = Num(CloudCfg, TEXT("reflectionSampleScale"), Cloud->ReflectionViewSampleCountScaleValue);
			Gfx.CloudShadowTracingKm = Num(CloudCfg, TEXT("shadowTracingKm"), Cloud->ShadowTracingDistance);
			Gfx.CloudTracingMaxKm = Num(CloudCfg, TEXT("tracingMaxKm"), Cloud->TracingMaxDistance);
			// The engine's stock cloud material; its scalar parameters are set by name from the JSON.
			const TSharedPtr<FJsonObject> ParamsCfg = Child(CloudCfg, TEXT("params"));
			if (UMaterialInterface* Base = Cloud->GetMaterial())
			{
				UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Cloud);
				if (ParamsCfg.IsValid())
				{
					// A number sets a scalar parameter; an array of 3 or 4 numbers sets a vector (RGB[A]).
					for (const auto& Pair : ParamsCfg->Values)
					{
						const FName ParamName(*FString(Pair.Key));
						double Value = 0.0;
						const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
						if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(Value))
						{
							Material->SetScalarParameterValue(ParamName, static_cast<float>(Value));
						}
						else if (Pair.Value.IsValid() && Pair.Value->TryGetArray(Array) && Array->Num() >= 3)
						{
							FLinearColor Vector(1.f, 1.f, 1.f, 1.f);
							Vector.R = static_cast<float>((*Array)[0]->AsNumber());
							Vector.G = static_cast<float>((*Array)[1]->AsNumber());
							Vector.B = static_cast<float>((*Array)[2]->AsNumber());
							if (Array->Num() > 3)
							{
								Vector.A = static_cast<float>((*Array)[3]->AsNumber());
							}
							Material->SetVectorParameterValue(ParamName, Vector);
						}
					}
				}
				Cloud->SetMaterial(Material);
			}
			else
			{
				UE_LOG(LogSGEnvironment, Warning, TEXT("No cloud material; is /Engine/EngineSky cooked?"));
			}
		}
	}

	const TSharedPtr<FJsonObject> SkyLightCfg = Child(Environment, TEXT("skyLight"));
	if (ASkyLight* Sky = World.SpawnActor<ASkyLight>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		USkyLightComponent* Light = Sky->GetLightComponent();
		Light->SetMobility(EComponentMobility::Movable);
		Gfx.SkyLight = Light;
		Gfx.SkyLightIntensity = Num(SkyLightCfg, TEXT("intensity"), 1.f);
		Gfx.SkyCaptureResolution = FMath::RoundToInt(Num(SkyLightCfg, TEXT("resolution"), static_cast<float>(Light->CubemapResolution)));
		Light->SetIntensity(Gfx.SkyLightIntensity);
		if (Has(SkyLightCfg, TEXT("color")))
		{
			Light->SetLightColor(Color(SkyLightCfg, TEXT("color"), FLinearColor::White));
		}
		// Through the setter, so the render proxy is rebuilt as a real-time capture. Setting the
		// flag alone left the proxy with an empty capture: the sky light added nothing at all.
		Light->SetRealTimeCaptureEnabled(true);
	}

	const TSharedPtr<FJsonObject> FogCfg = Child(Environment, TEXT("fog"));
	const FVector FogLocation(0, 0, Num(FogCfg, TEXT("baseZ"), -6.f) * 100.f);
	if (AExponentialHeightFog* FogActor = World.SpawnActor<AExponentialHeightFog>(FogLocation, FRotator::ZeroRotator, Params))
	{
		UExponentialHeightFogComponent* Fog = FogActor->GetComponent();
		Fog->SetFogDensity(Num(FogCfg, TEXT("density"), 0.012f));
		Fog->SetFogHeightFalloff(Num(FogCfg, TEXT("heightFalloff"), 0.08f));
		Fog->SetStartDistance(Num(FogCfg, TEXT("startM"), 15.f) * 100.f);
		Fog->SetFogMaxOpacity(Num(FogCfg, TEXT("maxOpacity"), 0.9f));
		Fog->SetVolumetricFog(Num(FogCfg, TEXT("volumetric"), 1.f) > 0.f);
		Fog->SetVolumetricFogScatteringDistribution(Num(FogCfg, TEXT("scatteringDistribution"), 0.6f));
		Fog->SetVolumetricFogExtinctionScale(Num(FogCfg, TEXT("extinctionScale"), 1.f));
		Fog->SetVolumetricFogDistance(Num(FogCfg, TEXT("volumetricDistanceM"), 120.f) * 100.f);
	}

	// One unbound volume for the whole map: a camera-like exposure range so interiors stay dark
	// next to the sky without going black, and a restrained film look.
	const TSharedPtr<FJsonObject> PostCfg = Child(Environment, TEXT("post"));
	if (APostProcessVolume* Volume = World.SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		Volume->bUnbound = true;
		Gfx.Post = Volume;
		FPostProcessSettings& S = Volume->Settings;
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = AEM_Histogram;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = Num(PostCfg, TEXT("exposureMinEV"), -1.f);
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = Num(PostCfg, TEXT("exposureMaxEV"), 3.f);
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = Num(PostCfg, TEXT("exposureBias"), 0.f);
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = Num(PostCfg, TEXT("exposureSpeedUp"), 3.f);
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = Num(PostCfg, TEXT("exposureSpeedDown"), 1.5f);
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = Num(PostCfg, TEXT("bloom"), 0.5f);
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = Num(PostCfg, TEXT("vignette"), 0.3f);
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = Num(PostCfg, TEXT("grain"), 0.15f);
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = Num(PostCfg, TEXT("fringe"), 0.f);
		S.bOverride_LensFlareIntensity = true;
		S.LensFlareIntensity = Num(PostCfg, TEXT("lensFlare"), 0.f);
		S.bOverride_MotionBlurAmount = true;
		S.MotionBlurAmount = 0.f;
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(1, 1, 1, Num(PostCfg, TEXT("saturation"), 0.92f));
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(1, 1, 1, Num(PostCfg, TEXT("contrast"), 1.06f));
		S.bOverride_FilmToe = true;
		S.FilmToe = Num(PostCfg, TEXT("filmToe"), 0.55f);
		S.bOverride_WhiteTemp = true;
		S.WhiteTemp = Num(PostCfg, TEXT("whiteTemp"), 6500.f);
		S.bOverride_LumenSceneLightingQuality = true;
		S.LumenSceneLightingQuality = Gfx.Lumen[0] = Num(PostCfg, TEXT("lumenSceneQuality"), 1.f);
		S.bOverride_LumenSceneDetail = true;
		S.LumenSceneDetail = Gfx.Lumen[1] = Num(PostCfg, TEXT("lumenSceneDetail"), 1.f);
		S.bOverride_LumenFinalGatherQuality = true;
		S.LumenFinalGatherQuality = Gfx.Lumen[2] = Num(PostCfg, TEXT("lumenFinalGatherQuality"), 1.f);
		S.bOverride_LumenReflectionQuality = true;
		S.LumenReflectionQuality = Gfx.Lumen[3] = Num(PostCfg, TEXT("lumenReflectionQuality"), 1.f);
		// Optional: only overridden when the JSON names them.
		if (Has(PostCfg, TEXT("lumenSkylightLeaking")))
		{
			// A floor of sky light inside closed rooms, so shade never goes to pure black.
			S.bOverride_LumenSkylightLeaking = true;
			S.LumenSkylightLeaking = Num(PostCfg, TEXT("lumenSkylightLeaking"), 0.f);
		}
	}

	// Quality switches on top of the map's values, now and whenever one changes.
	ApplyGfx();
	// A level is on screen: the first one on a machine is where its video preset is calibrated.
	SGVideoDefaults::NotifyLevelReady(&World);
	if (!Gfx.Ticker.IsValid())
	{
		Gfx.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickGfx));
	}
}

void SGEnvironment::SpawnRain(UWorld& World, const TSharedPtr<FJsonObject>& Environment, const TArray<TSharedPtr<FJsonValue>>& Boxes)
{
	// Rain is only ever drawn; a dedicated server has nobody to draw it for.
	if (World.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const TSharedPtr<FJsonObject> RainCfg = Child(Environment, TEXT("rain"));
	if (!RainCfg.IsValid() || Num(RainCfg, TEXT("enabled"), 0.f) <= 0.f || Num(RainCfg, TEXT("intensity"), 1.f) <= 0.f)
	{
		return;
	}
	if (ASGRainActor* Rain = World.SpawnActor<ASGRainActor>(FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawn()))
	{
		Rain->Configure(RainCfg, Boxes);
	}
}

void SGEnvironment::SpawnFitting(UWorld& World, const TSharedPtr<FJsonObject>& Environment, const FVector& Location, float RadiusCm)
{
	const TSharedPtr<FJsonObject> Cfg = Child(Environment, TEXT("fittings"));
	const FActorSpawnParameters Params = AlwaysSpawn();
	const float Kelvin = Num(Cfg, TEXT("kelvin"), 4300.f);
	const FLinearColor Tint = FLinearColor::MakeFromColorTemperature(Kelvin);

	// The glowing tube. Lumen lights the room from it too, so the fitting and its light agree.
	const FVector TubeSize(Num(Cfg, TEXT("lengthM"), 1.2f) * 100.f, 14.f, 5.f);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, EnvCubePath);
	UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, EnvEmissiveMaterialPath);
	if (Cube && Emissive)
	{
		AStaticMeshActor* Tube = World.SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator, Params);
		UStaticMeshComponent* Mesh = Tube->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Cube);
		Mesh->SetWorldScale3D(TubeSize / 100.f);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Emissive, Mesh);
		Material->SetVectorParameterValue(TEXT("Color"), Tint);
		Material->SetScalarParameterValue(TEXT("Intensity"), Num(Cfg, TEXT("emissive"), 30.f));
		Mesh->SetMaterial(0, Material);
	}

	if (APointLight* Light = World.SpawnActor<APointLight>(Location - FVector(0, 0, Num(Cfg, TEXT("dropM"), 0.2f) * 100.f), FRotator::ZeroRotator, Params))
	{
		UPointLightComponent* Comp = Cast<UPointLightComponent>(Light->GetLightComponent());
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetIntensityUnits(ELightUnits::Lumens);
		Comp->SetIntensity(Num(Cfg, TEXT("lumens"), 900.f));
		Comp->SetUseTemperature(true);
		Comp->SetTemperature(Kelvin);
		Comp->SetAttenuationRadius(RadiusCm);
		Comp->SetSourceLength(TubeSize.X);
		Comp->SetSourceRadius(4.f);
		Comp->SetSoftSourceRadius(10.f);
		Comp->SetCastShadows(Num(Cfg, TEXT("shadows"), 0.f) > 0.f);
		Comp->SetVolumetricScatteringIntensity(Num(Cfg, TEXT("shaftIntensity"), 0.5f));
		// Above 1, each fitting bounces more light than it should. The graybox has far fewer fittings
		// than a real station, so this stands in for the ones that are missing and keeps faces
		// turned away from the nearest fitting out of the black.
		Comp->SetIndirectLightingIntensity(Num(Cfg, TEXT("indirect"), 1.f));
	}
}
