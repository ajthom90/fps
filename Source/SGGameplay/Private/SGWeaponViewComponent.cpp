#include "SGWeaponViewComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SGBlockoutSubsystem.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGHitscanWeaponComponent.h"
#include "SGTuning.h"
#include "SGUserSettings.h"
#include "UObject/Package.h"

namespace
{
	const TCHAR* ViewSpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* ViewCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* ViewEmissiveMaterialPath = TEXT("/Game/Materials/M_SG_Emissive.M_SG_Emissive");
	const TCHAR* MarkMaterialPath = TEXT("/Game/Materials/M_SG_BulletMark.M_SG_BulletMark");
	const TCHAR* SteelMarkMaterialPath = TEXT("/Game/Materials/M_SG_BulletMarkSteel.M_SG_BulletMarkSteel");
	// USGBlockoutSubsystem tags each piece with its surface's mark.
	const FName SteelMarkTag(TEXT("SGMark.steel"));
	// The same mark as a detail piece's surface names it (USGBlockoutSubsystem::FindDetailOnPath).
	const FName SteelMarkName(TEXT("steel"));
	// Trim this close to where the shot stopped is standing on that surface: it takes the shot's one mark.
	constexpr float TrimMarkReachCm = 12.f;
	const FLinearColor TracerColor(1.f, 0.62f, 0.25f);
	constexpr int32 TracerPool = 12;

	// Bullet marks alive in one world, oldest first. Twelve players firing would otherwise pile up
	// thousands of decals before their lifetimes ran out.
	constexpr int32 MaxMarks = 256;
	struct FMarkRing
	{
		TArray<TWeakObjectPtr<UDecalComponent>> Marks;
		int32 Next = 0;
	};
	// One ring per world: several worlds share a process when the editor plays more than one client.
	TMap<TWeakObjectPtr<UWorld>, FMarkRing> MarkRings;

	void RememberMark(UWorld* World, UDecalComponent* Decal)
	{
		FMarkRing* Found = MarkRings.Find(World);
		if (!Found)
		{
			for (auto It = MarkRings.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}
			Found = &MarkRings.Add(World);
			Found->Marks.SetNum(MaxMarks);
		}
		FMarkRing& MarkRing = *Found;
		TWeakObjectPtr<UDecalComponent>& Slot = MarkRing.Marks[MarkRing.Next];
		if (UDecalComponent* Old = Slot.Get())
		{
			Old->DestroyComponent();
		}
		Slot = Decal;
		MarkRing.Next = (MarkRing.Next + 1) % MaxMarks;
	}
}

void USGWeaponViewComponent::FSpring::Tick(float DeltaTime, float Stiffness, float Damping)
{
	// Fixed small steps keep a stiff spring stable at low frame rates.
	for (float Left = FMath::Min(DeltaTime, 0.1f); Left > 0.f; Left -= 1.f / 240.f)
	{
		const float Step = FMath::Min(Left, 1.f / 240.f);
		Velocity += (-Stiffness * Value - Damping * Velocity) * Step;
		Value += Velocity * Step;
	}
}

USGWeaponViewComponent::USGWeaponViewComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the weapon has applied recoil to the view for this frame.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void USGWeaponViewComponent::Setup(UCameraComponent* InCamera, UStaticMeshComponent* InGun)
{
	Camera = InCamera;
	Gun = InGun;
}

bool USGWeaponViewComponent::IsLocallyControlled() const
{
	// The local human only: a bot is locally controlled on its server, but has no first-person view.
	// Asked of the controller, not IsPlayerControlled(): that needs the PlayerState, which can reach a
	// client after its controller does.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	return Player && Player->IsLocalController();
}

void USGWeaponViewComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}

	const USGHitscanWeaponComponent* Weapon = GetOwner()->FindComponentByClass<USGHitscanWeaponComponent>();
	SGTuning::Load(FString::Printf(TEXT("Weapons/%s.json"), Weapon ? *Weapon->GetTuningName() : TEXT("Carbine")), Tuning);
	if (Gun)
	{
		GunScale = Gun->GetRelativeScale3D();
	}
	// Looked up once per run, not per character: a missing asset (a build without /Game/Materials)
	// then costs one log line, not one for every spawn.
	static TWeakObjectPtr<UMaterialInterface> SharedEmissive, SharedMark, SharedSteelMark;
	static bool bLookedUp = false;
	if (!bLookedUp || SharedEmissive.IsStale() || SharedMark.IsStale() || SharedSteelMark.IsStale())
	{
		bLookedUp = true;
		SharedEmissive = LoadObject<UMaterialInterface>(nullptr, ViewEmissiveMaterialPath);
		SharedMark = LoadObject<UMaterialInterface>(nullptr, MarkMaterialPath);
		SharedSteelMark = LoadObject<UMaterialInterface>(nullptr, SteelMarkMaterialPath);
	}
	EmissiveMaterial = SharedEmissive.Get();
	MarkMaterial = SharedMark.Get();
	// Without the steel mark (an older content build), steel takes the masonry one.
	SteelMarkMaterial = SharedSteelMark.IsValid() ? SharedSteelMark.Get() : SharedMark.Get();

	Tracers.SetNum(TracerPool);
	for (FTracer& Tracer : Tracers)
	{
		UStaticMeshComponent* Mesh = MakeFxMesh(ViewCylinderPath, TracerColor, 80.f);
		TracerMeshes.Add(Mesh);
		Tracer.Mesh = Mesh;
	}

	if (Gun && Camera)
	{
		FlashLight = NewObject<UPointLightComponent>(GetOwner(), TEXT("MuzzleFlashLight"));
		FlashLight->SetupAttachment(Camera);
		FlashLight->SetMobility(EComponentMobility::Movable);
		FlashLight->SetIntensityUnits(ELightUnits::Lumens);
		FlashLight->SetIntensity(0.f);
		FlashLight->SetLightColor(FLinearColor(1.f, 0.72f, 0.4f));
		FlashLight->SetAttenuationRadius(900.f);
		FlashLight->SetCastShadows(false);
		// The flash lights surfaces, not the air: lit fog would white out the whole view for a frame.
		FlashLight->SetVolumetricScatteringIntensity(0.f);
		FlashLight->SetVisibility(false);
		FlashLight->RegisterComponent();

		FlashMesh = MakeFxMesh(ViewSpherePath, FLinearColor(1.f, 0.8f, 0.5f), 400.f);
	}
}

UStaticMeshComponent* USGWeaponViewComponent::MakeFxMesh(const TCHAR* MeshPath, const FLinearColor& Color, float Intensity)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->SetupAttachment(GetOwner()->GetRootComponent());
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	Mesh->SetVisibility(false);
	if (EmissiveMaterial)
	{
		// One instance per look, shared by every character's tracers and flashes so they batch.
		// The meshes using it keep it alive; the cache itself holds nothing.
		static TMap<FString, TWeakObjectPtr<UMaterialInstanceDynamic>> Shared;
		TWeakObjectPtr<UMaterialInstanceDynamic>& Entry = Shared.FindOrAdd(FString::Printf(TEXT("%s|%.0f"), *Color.ToString(), Intensity));
		UMaterialInstanceDynamic* Material = Entry.Get();
		if (!Material)
		{
			Material = UMaterialInstanceDynamic::Create(EmissiveMaterial, GetTransientPackage());
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Material->SetScalarParameterValue(TEXT("Intensity"), Intensity);
			Entry = Material;
		}
		Mesh->SetMaterial(0, Material);
	}
	Mesh->RegisterComponent();
	return Mesh;
}

FVector USGWeaponViewComponent::GetMuzzleLocation() const
{
	if (Gun && IsLocallyControlled())
	{
		// MuzzleOffset is in cm; the gun's own transform carries its graybox scale, so apply only its rotation.
		return Gun->GetComponentLocation() + Gun->GetComponentQuat().RotateVector(Tuning.MuzzleOffset);
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Pawn->GetPawnViewLocation() : GetOwner()->GetActorLocation();
}

float USGWeaponViewComponent::GetHipFov() const
{
	// The player's choice (sg.View.Fov); the tuned BaseFov is the value the weapon was laid out at.
	return SGUserSettings::Get(ESGSetting::FieldOfView);
}

float USGWeaponViewComponent::GetAimFov(float TunedAimFov) const
{
	// Aiming keeps the weapon's zoom factor at any field of view, so a wider view does not weaken the sights.
	const float TunedHip = FMath::Tan(FMath::DegreesToRadians(Tuning.BaseFov * 0.5f));
	const float Zoom = FMath::Tan(FMath::DegreesToRadians(TunedAimFov * 0.5f)) / FMath::Max(TunedHip, KINDA_SMALL_NUMBER);
	return 2.f * FMath::RadiansToDegrees(FMath::Atan(Zoom * FMath::Tan(FMath::DegreesToRadians(GetHipFov() * 0.5f))));
}

float USGWeaponViewComponent::GetLookScale() const
{
	// From the aim blend alone. The camera's live field of view also widens in a sprint and
	// punches on every shot, and sensitivity must not wobble with those.
	const USGHitscanWeaponComponent* Weapon = GetOwner()->FindComponentByClass<USGHitscanWeaponComponent>();
	if (!Camera || !Weapon)
	{
		return 1.f;
	}
	const float Aim = FMath::SmoothStep(0.f, 1.f, Weapon->GetAdsAlpha());
	const float HipFov = GetHipFov();
	const float Fov = FMath::Lerp(HipFov, GetAimFov(Weapon->GetStats().AdsFov), Aim);
	const float Base = FMath::Tan(FMath::DegreesToRadians(HipFov * 0.5f));
	return FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f)) / FMath::Max(Base, KINDA_SMALL_NUMBER);
}

void USGWeaponViewComponent::OnLocalShot()
{
	const USGHitscanWeaponComponent* Weapon = GetOwner()->FindComponentByClass<USGHitscanWeaponComponent>();
	const float Aim = Weapon ? Weapon->GetAdsAlpha() : 0.f;
	const float Scale = FMath::Lerp(1.f, Tuning.AimKickScale, Aim);
	// Alternate the roll so a burst rattles rather than winds up one way.
	const float Side = (ShotCount % 2 == 0) ? 1.f : -1.f;
	KickLocation.Velocity.X -= Tuning.KickBackCmPerSec * Scale;
	KickRotation.Velocity.X += Tuning.KickPitchDegPerSec * Scale;
	KickRotation.Velocity.Z += Tuning.KickRollDegPerSec * Scale * Side;
	ViewRoll.Velocity.X += Tuning.ViewRollDegPerSec * Scale * Side;
	FovPunch = Tuning.ViewFovPunch * Scale;
	FlashTimeLeft = Tuning.FlashSeconds;
}

void USGWeaponViewComponent::PlayShotFx(const FVector& Start, const FVector& End, bool bWorldImpact, const FVector& ImpactNormal, bool bLocal, const UPrimitiveComponent* HitComponent)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	++ShotCount;

	const FVector Delta = End - Start;
	const float Distance = Delta.Size();
	if (Tuning.TracerEvery > 0 && ShotCount % Tuning.TracerEvery == 0 && Distance > Tuning.TracerLengthCm * 0.5f)
	{
		for (FTracer& Tracer : Tracers)
		{
			if (!Tracer.bActive && Tracer.Mesh.IsValid())
			{
				Tracer.bActive = true;
				Tracer.Start = Start;
				Tracer.Direction = Delta / Distance;
				Tracer.Distance = Distance;
				// The owner's tracer starts a little way out, so it does not flash across the sights.
				Tracer.Travelled = bLocal && IsLocallyControlled() ? 120.f : 0.f;
				break;
			}
		}
	}

	const float MarkSize = Tuning.MarkSizeCm;
	const float MarkSeconds = Tuning.MarkSeconds;
	auto LeaveMark = [World, MarkSize, MarkSeconds](UMaterialInterface* Mark, const FVector& At, const FVector& Normal, float Depth)
	{
		if (!Mark)
		{
			return;
		}
		const float Size = MarkSize * FMath::FRandRange(0.8f, 1.25f);
		// A decal projects along its X axis; a random roll stops rows of identical marks.
		FRotator Rotation = (-Normal).Rotation();
		Rotation.Roll = FMath::FRandRange(0.f, 360.f);
		if (UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(World, Mark, FVector(Depth, Size, Size), At, Rotation, MarkSeconds))
		{
			RememberMark(World, Decal);
			Decal->SetFadeScreenSize(0.0005f);
			// The component's life span removes it; it is owned by the world, which must not be destroyed with it.
			Decal->SetFadeOut(FMath::Max(0.f, MarkSeconds - 3.f), 3.f, false);
		}
	};

	// Drawn-only trim (door frames, beams, pipes, rails, stair treads) has no collision, so the shot's
	// trace never stops on it. Ask the map which drawn piece the shot's path met first, and mark that
	// piece on the face it was hit on, with the mark its surface takes. The shot itself carries on.
	FVector TrimPoint = FVector::ZeroVector, TrimNormal = FVector::UpVector;
	FName TrimMark;
	const USGBlockoutSubsystem* Blockout = World->GetSubsystem<USGBlockoutSubsystem>();
	const bool bTrim = Blockout && Blockout->FindDetailOnPath(Start, End, TrimPoint, TrimNormal, TrimMark);
	if (bTrim)
	{
		// Shallow: the mark belongs to this face, not to the wall a few centimetres behind it.
		LeaveMark(TrimMark == SteelMarkName ? SteelMarkMaterial : MarkMaterial, TrimPoint, TrimNormal, 2.5f);
	}

	if (bWorldImpact)
	{
		const bool bSteel = HitComponent && HitComponent->ComponentHasTag(SteelMarkTag);
		const bool bOnHiddenSurface = HitComponent && HitComponent->GetOwner() && HitComponent->GetOwner()->IsHidden();
		// One strike, one mark: trim standing on the surface the shot stopped on (a door frame on its
		// wall, a tread over its stair's hidden ramp) already has it. Trim further out (a beam, a pipe,
		// a handrail) was shot through, and the surface behind takes a mark of its own.
		const bool bTrimTookIt = bTrim && FVector::DistSquared(TrimPoint, End) < FMath::Square(bOnHiddenSurface ? FMath::Max(TrimMarkReachCm, 25.f) : TrimMarkReachCm);
		if (!bTrimTookIt)
		{
			// A stair collides as a hidden ramp up to half a riser from the treads that are drawn, so a
			// mark there reaches further along its axis and lands on the step, not in the air (this
			// only matters where FindDetailOnPath found no tread, e.g. with sg.Blockout.StairDetails 0).
			// Elsewhere it reaches 6 cm into and out of the surface.
			LeaveMark(bSteel ? SteelMarkMaterial : MarkMaterial, End, ImpactNormal, bOnHiddenSurface ? 14.f : 6.f);
		}
	}
}

void USGWeaponViewComponent::TickTracers(float DeltaTime)
{
	for (FTracer& Tracer : Tracers)
	{
		UStaticMeshComponent* Mesh = Tracer.Mesh.Get();
		if (!Tracer.bActive || !Mesh)
		{
			continue;
		}
		const float Head = Tracer.Travelled + Tuning.TracerLengthCm;
		if (Tracer.Travelled >= Tracer.Distance)
		{
			Tracer.bActive = false;
			Mesh->SetVisibility(false);
			continue;
		}
		const float Front = FMath::Min(Head, Tracer.Distance);
		const float Length = FMath::Max(1.f, Front - Tracer.Travelled);
		// The cylinder is 100 cm tall along Z and 100 cm across.
		Mesh->SetWorldLocationAndRotation(Tracer.Start + Tracer.Direction * (Tracer.Travelled + Length * 0.5f), FRotationMatrix::MakeFromZ(Tracer.Direction).ToQuat());
		Mesh->SetWorldScale3D(FVector(Tuning.TracerWidthCm / 100.f, Tuning.TracerWidthCm / 100.f, Length / 100.f));
		Mesh->SetVisibility(true);
		Tracer.Travelled += Tuning.TracerSpeedCmPerSec * DeltaTime;
	}
}

void USGWeaponViewComponent::TickViewModel(float DeltaTime)
{
	const ASGCharacter* Character = Cast<ASGCharacter>(GetOwner());
	const USGCharacterMovementComponent* Movement = Character ? Character->GetSGMovement() : nullptr;
	const USGHitscanWeaponComponent* Weapon = Character ? Character->GetWeapon() : nullptr;
	if (!Movement || !Weapon || !Camera || !Gun)
	{
		return;
	}
	const float Aim = FMath::SmoothStep(0.f, 1.f, Weapon->GetAdsAlpha());
	const float Speed = Movement->Velocity.Size2D();
	const bool bGrounded = Movement->IsMovingOnGround();

	// Landing: the weapon and the view dip with the impact.
	if (bWasFalling && bGrounded)
	{
		Landing.Velocity.Z -= FMath::Clamp(LastFallSpeed * 0.12f, 0.f, 90.f);
	}
	bWasFalling = Movement->IsFalling();
	LastFallSpeed = bWasFalling ? FMath::Max(0.f, -Movement->Velocity.Z) : 0.f;

	KickLocation.Tick(DeltaTime, Tuning.KickStiffness, Tuning.KickDamping);
	KickRotation.Tick(DeltaTime, Tuning.KickStiffness, Tuning.KickDamping);
	Landing.Tick(DeltaTime, 180.f, 20.f);
	ViewRoll.Tick(DeltaTime, 260.f, 22.f);
	FovPunch = FMath::FInterpTo(FovPunch, 0.f, DeltaTime, 18.f);

	// Bob follows distance walked, so it keeps step with the feet at any speed.
	const float BobTarget = bGrounded ? FMath::Clamp(Speed / FMath::Max(1.f, Movement->GetTuning().WalkSpeed), 0.f, 1.6f) : 0.f;
	BobAmount = FMath::FInterpTo(BobAmount, BobTarget, DeltaTime, 8.f);
	BobPhase = FMath::Fmod(BobPhase + Speed * DeltaTime / FMath::Max(1.f, Tuning.StrideCm) * UE_TWO_PI, UE_TWO_PI * 2.f);
	const float Bob = Tuning.BobCm * BobAmount * FMath::Lerp(1.f, Tuning.AimBobScale, Aim);
	const FVector BobOffset(0.f, FMath::Sin(BobPhase * 0.5f) * Bob, -FMath::Abs(FMath::Sin(BobPhase * 0.5f + UE_HALF_PI)) * Bob * 0.7f + Bob * 0.35f);

	// Sway: the weapon lags the view when it turns, then catches up.
	const FRotator View = Character->GetViewRotation();
	FVector2D SwayTarget = FVector2D::ZeroVector;
	if (bHasLastViewRotation && DeltaTime > KINDA_SMALL_NUMBER)
	{
		const float YawRate = FRotator::NormalizeAxis(View.Yaw - LastViewRotation.Yaw) / DeltaTime;
		const float PitchRate = FRotator::NormalizeAxis(View.Pitch - LastViewRotation.Pitch) / DeltaTime;
		SwayTarget.X = FMath::Clamp(-YawRate * Tuning.SwayPerDegPerSec, -Tuning.SwayMaxDeg, Tuning.SwayMaxDeg);
		SwayTarget.Y = FMath::Clamp(-PitchRate * Tuning.SwayPerDegPerSec, -Tuning.SwayMaxDeg, Tuning.SwayMaxDeg);
	}
	LastViewRotation = View;
	bHasLastViewRotation = true;
	Sway = FMath::Vector2DInterpTo(Sway, SwayTarget * FMath::Lerp(1.f, 0.35f, Aim), DeltaTime, 9.f);

	// Breathing: a slow drift that never quite repeats.
	const float Time = GetWorld()->GetTimeSeconds();
	const FVector2D Breath(FMath::Sin(Time * 1.1f) * 0.12f + FMath::Sin(Time * 0.47f) * 0.08f, FMath::Sin(Time * 0.8f + 1.3f) * 0.16f);
	const float BreathScale = FMath::Lerp(1.f, 0.4f, Aim);

	SprintAlpha = FMath::FInterpTo(SprintAlpha, Movement->IsSprinting() ? 1.f : 0.f, DeltaTime, 9.f);
	ReloadAlpha = FMath::FInterpTo(ReloadAlpha, Weapon->IsReloading() ? 1.f : 0.f, DeltaTime, 7.f);
	StationAlpha = FMath::FInterpTo(StationAlpha, Character->IsUsingStation() ? 1.f : 0.f, DeltaTime, 8.f);
	const float Lowered = FMath::Max3(SprintAlpha * (1.f - Aim), ReloadAlpha, StationAlpha);

	FVector Location = FMath::Lerp(Tuning.HipOffset, Tuning.AimOffset, Aim);
	Location += BobOffset + KickLocation.Value + Landing.Value * 0.5f;
	Location += FVector(-4.f, -6.f, -5.f) * SprintAlpha * (1.f - Aim) + FVector(-3.f, 0.f, -4.f) * ReloadAlpha;
	// Slung low and out of the way: almost off the bottom of the view.
	Location += FVector(-6.f, -4.f, -16.f) * StationAlpha;
	Location += FVector(0.f, Sway.X * 0.25f, Sway.Y * 0.2f);

	FRotator Rotation(
		KickRotation.Value.X + Sway.Y + Breath.Y * BreathScale - 10.f * SprintAlpha * (1.f - Aim) + 16.f * ReloadAlpha,
		Sway.X + Breath.X * BreathScale - 32.f * SprintAlpha * (1.f - Aim) + 8.f * ReloadAlpha,
		KickRotation.Value.Z + Sway.X * 1.5f + 14.f * Lowered);
	Gun->SetRelativeLocationAndRotation(Location, Rotation);

	// The view itself: zoom, a touch of roll and lens push per shot, and the landing dip. No pitch
	// or yaw is added here, so the centre of the screen is always where the next shot goes.
	const float Fov = FMath::Lerp(GetHipFov() + 3.f * SprintAlpha, GetAimFov(Weapon->GetStats().AdsFov), Aim) + FovPunch;
	Camera->SetFieldOfView(Fov);
	Camera->ClearAdditiveOffset();
	Camera->AddAdditiveOffset(FTransform(FRotator(0.f, 0.f, ViewRoll.Value.X * 0.25f), FVector(0.f, 0.f, Landing.Value.Z * 0.35f)), 0.f);

	// Muzzle flash: one bright frame or two, never the same size twice.
	const bool bFlash = FlashTimeLeft > 0.f;
	if (FlashLight)
	{
		FlashLight->SetVisibility(bFlash);
		if (bFlash)
		{
			FlashLight->SetRelativeLocation(Location + Tuning.MuzzleOffset + FVector(10.f, 0.f, 0.f));
			FlashLight->SetIntensity(Tuning.FlashLumens * (FlashTimeLeft / FMath::Max(0.001f, Tuning.FlashSeconds)));
		}
	}
	if (FlashMesh)
	{
		FlashMesh->SetVisibility(bFlash);
		if (bFlash)
		{
			// Smaller when aimed, so it does not hide what the sights are on.
			const float Size = FMath::FRandRange(0.035f, 0.06f) * FMath::Lerp(1.f, 0.4f, Aim);
			FlashMesh->SetWorldLocation(GetMuzzleLocation() + Gun->GetComponentQuat().GetForwardVector() * 4.f);
			FlashMesh->SetWorldRotation(Gun->GetComponentQuat());
			FlashMesh->SetWorldScale3D(FVector(Size * 2.2f, Size, Size));
		}
	}
	FlashTimeLeft -= DeltaTime;
}

void USGWeaponViewComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TickTracers(DeltaTime);
	if (IsLocallyControlled())
	{
		TickViewModel(DeltaTime);
	}
}
