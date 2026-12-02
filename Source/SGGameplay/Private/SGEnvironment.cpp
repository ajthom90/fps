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
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SGRainActor.h"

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
		Light->SetIntensity(Num(SunCfg, TEXT("lux"), 9.f));
		Light->SetUseTemperature(true);
		Light->SetTemperature(Num(SunCfg, TEXT("kelvin"), 5200.f));
		Light->SetLightSourceAngle(Num(SunCfg, TEXT("sourceAngle"), 0.8f));
		Light->SetAtmosphereSunLight(true);
		Light->SetVolumetricScatteringIntensity(Num(SunCfg, TEXT("shaftIntensity"), 1.5f));
		// Clouds shadow the ground and the air, which is what breaks the light into patches.
		Light->bCastCloudShadows = true;
		Light->CloudShadowStrength = Num(SunCfg, TEXT("cloudShadowStrength"), 0.8f);
		Light->CloudShadowExtent = 150.f;
		Light->bCastShadowsOnClouds = true;
		Light->bCastShadowsOnAtmosphere = true;
		Light->MarkRenderStateDirty();
	}

	const TSharedPtr<FJsonObject> AtmosphereCfg = Child(Environment, TEXT("atmosphere"));
	if (ASkyAtmosphere* Atmosphere = World.SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		USkyAtmosphereComponent* Sky = Atmosphere->GetComponent();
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
		if (Has(AtmosphereCfg, TEXT("skyLuminance")))
		{
			Sky->SetSkyLuminanceFactor(Color(AtmosphereCfg, TEXT("skyLuminance"), FLinearColor::White));
		}
	}

	const TSharedPtr<FJsonObject> CloudCfg = Child(Environment, TEXT("clouds"));
	if (Num(CloudCfg, TEXT("enabled"), 1.f) > 0.f)
	{
		if (AVolumetricCloud* Clouds = World.SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			UVolumetricCloudComponent* Cloud = Clouds->FindComponentByClass<UVolumetricCloudComponent>();
			Cloud->SetLayerBottomAltitude(Num(CloudCfg, TEXT("bottomKm"), 1.2f));
			Cloud->SetLayerHeight(Num(CloudCfg, TEXT("heightKm"), 6.f));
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
		Light->SetIntensity(Num(SkyLightCfg, TEXT("intensity"), 1.f));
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
		S.LumenSceneLightingQuality = Num(PostCfg, TEXT("lumenSceneQuality"), 2.f);
		S.bOverride_LumenSceneDetail = true;
		S.LumenSceneDetail = Num(PostCfg, TEXT("lumenSceneDetail"), 2.f);
		S.bOverride_LumenFinalGatherQuality = true;
		S.LumenFinalGatherQuality = Num(PostCfg, TEXT("lumenFinalGatherQuality"), 2.f);
		S.bOverride_LumenReflectionQuality = true;
		S.LumenReflectionQuality = Num(PostCfg, TEXT("lumenReflectionQuality"), 2.f);
		// Optional: only overridden when the JSON names them.
		if (Has(PostCfg, TEXT("lumenSkylightLeaking")))
		{
			// A floor of sky light inside closed rooms, so shade never goes to pure black.
			S.bOverride_LumenSkylightLeaking = true;
			S.LumenSkylightLeaking = Num(PostCfg, TEXT("lumenSkylightLeaking"), 0.f);
		}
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
