#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SGWeaponViewComponent.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

/** How the weapon looks and moves in first person. Loaded from the same flat tuning JSON as the weapon's stats. */
USTRUCT()
struct FSGWeaponViewTuning
{
	GENERATED_BODY()

	UPROPERTY() float BaseFov = 95.f;
	/** Weapon position relative to the camera (cm: forward, right, up), at the hip and aimed. */
	UPROPERTY() FVector HipOffset = FVector(34.f, 13.f, -15.f);
	UPROPERTY() FVector AimOffset = FVector(36.f, 0.f, -5.45f);
	/** Muzzle relative to the weapon's origin. */
	UPROPERTY() FVector MuzzleOffset = FVector(44.f, 0.f, 0.6f);

	/** Walk bob: half-width of the figure of eight in cm, and the stride it follows. */
	UPROPERTY() float BobCm = 0.9f;
	UPROPERTY() float AimBobScale = 0.12f;
	UPROPERTY() float StrideCm = 170.f;
	/** The weapon trails the view when turning: degrees of lag per degree-per-second, and its cap. */
	UPROPERTY() float SwayPerDegPerSec = 0.012f;
	UPROPERTY() float SwayMaxDeg = 3.f;

	/** Per shot: the weapon is thrown back (cm/s) and its muzzle up (deg/s), then springs home. */
	UPROPERTY() float KickBackCmPerSec = 120.f;
	UPROPERTY() float KickPitchDegPerSec = 70.f;
	UPROPERTY() float KickRollDegPerSec = 40.f;
	UPROPERTY() float KickStiffness = 320.f;
	UPROPERTY() float KickDamping = 26.f;
	UPROPERTY() float AimKickScale = 0.55f;
	/** Per shot: the view rolls a little and the lens pushes out (degrees), then settles. */
	UPROPERTY() float ViewRollDegPerSec = 14.f;
	UPROPERTY() float ViewFovPunch = 0.5f;

	/** Muzzle flash: peak lumens and how long it lasts. */
	UPROPERTY() float FlashLumens = 400.f;
	UPROPERTY() float FlashSeconds = 0.03f;
	/** Tracers: every Nth shot (1 = all, 0 = none), drawn as a streak this long moving this fast. */
	UPROPERTY() int32 TracerEvery = 1;
	UPROPERTY() float TracerLengthCm = 350.f;
	UPROPERTY() float TracerSpeedCmPerSec = 45000.f;
	UPROPERTY() float TracerWidthCm = 1.4f;
	/** Bullet marks: size in cm and how long they stay. */
	UPROPERTY() float MarkSizeCm = 5.f;
	UPROPERTY() float MarkSeconds = 20.f;
};

/**
 * Everything cosmetic about firing: the first-person weapon's motion (aim, sway, bob, kick, sprint
 * and reload poses), the camera's field of view and small reactions, muzzle flash, tracers and
 * bullet marks. Nothing here feeds back into where shots go: USGHitscanWeaponComponent owns that.
 * Never runs on a dedicated server.
 */
UCLASS(ClassGroup = (Stormglass))
class SGGAMEPLAY_API USGWeaponViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USGWeaponViewComponent();

	/** The owning character's camera and first-person weapon mesh. */
	void Setup(UCameraComponent* InCamera, UStaticMeshComponent* InGun);

	/** Owning client: a shot was just fired. */
	void OnLocalShot();

	/**
	 * Tracer and impact for one shot, local or remote. HitComponent: what the shot's world trace stopped on, if anything;
	 * it picks the mark (a piece tagged SGMark.steel takes a dent in metal, anything else a chip in masonry), and a
	 * hidden one is a collision-only piece (a stair's ramp), whose mark reaches further to land on the drawn step.
	 */
	void PlayShotFx(const FVector& Start, const FVector& End, bool bWorldImpact, const FVector& ImpactNormal, bool bLocal, const UPrimitiveComponent* HitComponent = nullptr);

	/** World position of the first-person muzzle (the eye, for anyone but the owning client). */
	FVector GetMuzzleLocation() const;

	/** Look input multiplier, so the same hand movement covers the same distance on screen when zoomed. */
	float GetLookScale() const;

	/** Field of view at the hip: the player's setting. */
	float GetHipFov() const;
	/** Field of view when aimed, keeping the zoom the weapon was tuned for at any hip field of view. */
	float GetAimFov(float TunedAimFov) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FSpring
	{
		FVector Value = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		void Tick(float DeltaTime, float Stiffness, float Damping);
	};

	struct FTracer
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Start = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		float Distance = 0.f;
		float Travelled = 0.f;
		bool bActive = false;
	};

	bool IsLocallyControlled() const;
	void TickViewModel(float DeltaTime);
	void TickTracers(float DeltaTime);
	UStaticMeshComponent* MakeFxMesh(const TCHAR* MeshPath, const FLinearColor& Color, float Intensity);

	FSGWeaponViewTuning Tuning;

	UPROPERTY(Transient) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Gun;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> FlashLight;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FlashMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> TracerMeshes;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> EmissiveMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> MarkMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> SteelMarkMaterial;

	TArray<FTracer> Tracers;
	FVector GunScale = FVector::OneVector;
	int32 ShotCount = 0;

	// View-model state (owning client).
	FSpring KickLocation;   // cm: forward, right, up
	FSpring KickRotation;   // degrees: X pitch, Y yaw, Z roll
	FSpring Landing;        // cm, Z only
	FSpring ViewRoll;       // degrees, X only
	FVector2D Sway = FVector2D::ZeroVector;
	FRotator LastViewRotation = FRotator::ZeroRotator;
	bool bHasLastViewRotation = false;
	float BobPhase = 0.f;
	float BobAmount = 0.f;
	float SprintAlpha = 0.f;
	float ReloadAlpha = 0.f;
	/** 0..1: the rifle is lowered while both hands work a crew station. */
	float StationAlpha = 0.f;
	float FlashTimeLeft = 0.f;
	float FovPunch = 0.f;
	bool bWasFalling = false;
	float LastFallSpeed = 0.f;
};
