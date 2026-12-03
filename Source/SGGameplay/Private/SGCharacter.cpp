#include "SGCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "SGCharacterMovementComponent.h"
#include "SGCrewStation.h"
#include "SGFigureComponent.h"
#include "SGHealthComponent.h"
#include "SGHitboxComponent.h"
#include "SGHitscanWeaponComponent.h"
#include "SGNetTimeline.h"
#include "SGSnapshotInterpolationComponent.h"
#include "SGTypes.h"
#include "SGWeaponViewComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Capsule 34 x 88. Body and head volumes for the hitboxes. The visible figure (USGFigureComponent)
	// is sized to stay inside them.
	constexpr float BodyRadius = 30.f;
	constexpr float BodyHalfHeight = 72.f;
	constexpr float BodyCenterZ = -16.f;
	constexpr float HeadRadius = 15.f;
	constexpr float HeadCenterZ = 72.f;
	constexpr float EyeHeight = 64.f;

	UStaticMeshComponent* MakeVisual(ASGCharacter* Owner, FName Name, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		UStaticMeshComponent* Component = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetStaticMesh(Mesh);
		Component->SetMaterial(0, Material);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		return Component;
	}
}

ASGCharacter::ASGCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USGCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Ticks only on the server, to force a snapshot every tick (see Tick).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Snapshot rate (DESIGN.md 3.3): every server tick. The frequency alone is not enough, because the
	// engine adds a random delay of up to one tick to each update; Tick forces the update instead.
	SetNetUpdateFrequency(SGCore::ServerTickRate * 2.f);
	SetMinNetUpdateFrequency(SGCore::ServerTickRate);

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	BaseEyeHeight = EyeHeight;
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// No skeletal mesh yet.
	if (GetMesh())
	{
		GetMesh()->SetVisibility(false);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	// Has a "Color" parameter, used to tint graybox players.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0, 0, EyeHeight));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(95.f);

	// Basic shapes are 100 cm across with the pivot at the centre.
	BodyMesh = MakeVisual(this, TEXT("BodyMesh"), Cylinder.Object, ShapeMaterial.Object);
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetRelativeLocation(FVector(0, 0, BodyCenterZ));
	BodyMesh->SetRelativeScale3D(FVector(BodyRadius * 2 / 100.f, BodyRadius * 2 / 100.f, BodyHalfHeight * 2 / 100.f));
	BodyMesh->SetOwnerNoSee(true);

	HeadMesh = MakeVisual(this, TEXT("HeadMesh"), Sphere.Object, ShapeMaterial.Object);
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	HeadMesh->SetRelativeLocation(FVector(0, 0, HeadCenterZ));
	HeadMesh->SetRelativeScale3D(FVector(HeadRadius * 2 / 100.f));
	HeadMesh->SetOwnerNoSee(true);

	GunMesh = MakeVisual(this, TEXT("GunMesh"), Cube.Object, ShapeMaterial.Object);
	GunMesh->SetupAttachment(Camera);
	GunMesh->SetRelativeLocation(FVector(40.f, 16.f, -17.f));
	// A pivot only: the first-person rifle is built from parts under it at BeginPlay.
	GunMesh->SetStaticMesh(nullptr);
	GunMesh->SetOnlyOwnerSee(true);
	GunMesh->SetCastShadow(false);
	BodyMesh->SetVisibility(false);
	HeadMesh->SetVisibility(false);

	Figure = CreateDefaultSubobject<USGFigureComponent>(TEXT("Figure"));
	Figure->SetupAttachment(GetCapsuleComponent());

	BodyHitbox = CreateDefaultSubobject<USGHitboxComponent>(TEXT("BodyHitbox"));
	BodyHitbox->SetupAttachment(GetCapsuleComponent());
	BodyHitbox->SetRelativeLocation(FVector(0, 0, BodyCenterZ));
	BodyHitbox->Shape = ESGHitboxShape::Capsule;
	BodyHitbox->Radius = BodyRadius;
	BodyHitbox->HalfHeight = BodyHalfHeight;
	BodyHitbox->DamageMultiplier = 1.f;

	HeadHitbox = CreateDefaultSubobject<USGHitboxComponent>(TEXT("HeadHitbox"));
	HeadHitbox->SetupAttachment(GetCapsuleComponent());
	HeadHitbox->SetRelativeLocation(FVector(0, 0, HeadCenterZ));
	HeadHitbox->Shape = ESGHitboxShape::Sphere;
	HeadHitbox->Radius = HeadRadius;
	HeadHitbox->DamageMultiplier = 2.f;

	Health = CreateDefaultSubobject<USGHealthComponent>(TEXT("Health"));
	Weapon = CreateDefaultSubobject<USGHitscanWeaponComponent>(TEXT("Weapon"));
	Interpolation = CreateDefaultSubobject<USGSnapshotInterpolationComponent>(TEXT("Interpolation"));
	WeaponView = CreateDefaultSubobject<USGWeaponViewComponent>(TEXT("WeaponView"));
	WeaponView->Setup(Camera, GunMesh);
}

USGCharacterMovementComponent* ASGCharacter::GetSGMovement() const
{
	return Cast<USGCharacterMovementComponent>(GetCharacterMovement());
}

void ASGCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASGCharacter, ServerFrame);
	DOREPLIFETIME(ASGCharacter, bIsDead);
	DOREPLIFETIME(ASGCharacter, bUsingStation);
	DOREPLIFETIME_CONDITION(ASGCharacter, StationRetryTime, COND_OwnerOnly);
}

void ASGCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && GetNetMode() != NM_Standalone)
	{
		SetActorTickEnabled(true);
	}

	bSnapshotInterpolation = GetLocalRole() == ROLE_SimulatedProxy && USGSnapshotInterpolationComponent::IsEnabled();
	if (bSnapshotInterpolation)
	{
		// Remote players are placed only by the interpolation component: no extrapolation, no
		// engine smoothing, so the drawn position is always a real server state at a known frame.
		GetCharacterMovement()->NetworkSmoothingMode = ENetworkSmoothingMode::Disabled;
		GetCharacterMovement()->SetComponentTickEnabled(false);
		if (ServerFrame != INDEX_NONE)
		{
			Interpolation->AddSnapshot(ServerFrame, GetReplicatedMovement().Location, GetReplicatedMovement().Rotation);
		}
	}

	RefreshLocalLook();

	if (bIsDead)
	{
		ApplyDeadState();
	}
}

void ASGCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	// On a client the controller arrives after BeginPlay, and only then is this known to be the local player.
	if (HasActorBegunPlay())
	{
		RefreshLocalLook();
	}
}

void ASGCharacter::RefreshLocalLook()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Every other player is an enemy until teams exist.
	// A bot is "locally controlled" on the server that runs it, but nobody looks through its eyes.
	// Asked of the controller, not IsPlayerControlled(): that needs the PlayerState, which can reach a
	// client after its controller does.
	const APlayerController* LocalPlayer = Cast<APlayerController>(GetController());
	const bool bLocal = LocalPlayer && LocalPlayer->IsLocalController();
	Figure->SetAccentColor(bLocal ? FLinearColor(0.1f, 0.35f, 0.9f) : FLinearColor(0.95f, 0.32f, 0.05f));
	if (bLocal && FirstPersonRifle.IsEmpty())
	{
		USGFigureComponent::BuildRifle(this, GunMesh, true, FirstPersonRifle);
	}
}

void ASGCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		// One snapshot per server tick, so clients really interpolate two ticks behind.
		ForceNetUpdate();
	}
}

bool ASGCharacter::UsesSnapshotInterpolation() const
{
	return bSnapshotInterpolation && GetLocalRole() == ROLE_SimulatedProxy;
}

void ASGCharacter::PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker)
{
	// Stamp the state about to be captured with the frame it belongs to.
	if (const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>())
	{
		ServerFrame = Timeline->GetCurrentFrame();
	}
	Super::PreReplication(ChangedPropertyTracker);
}

void ASGCharacter::PostNetReceiveLocationAndRotation()
{
	if (UsesSnapshotInterpolation())
	{
		// Handled in PostRepNotifies, once the frame stamp from the same update is known.
		return;
	}
	Super::PostNetReceiveLocationAndRotation();
}

void ASGCharacter::PostRepNotifies()
{
	Super::PostRepNotifies();
	if (UsesSnapshotInterpolation() && ServerFrame != INDEX_NONE)
	{
		const FRepMovement& Movement = GetReplicatedMovement();
		Interpolation->AddSnapshot(ServerFrame, Movement.Location, Movement.Rotation);
	}
}

void ASGCharacter::OnRep_ServerFrame()
{
	if (USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>())
	{
		Timeline->NoteReceivedFrame(ServerFrame);
	}
}

void ASGCharacter::Move(const FVector2D& Value)
{
	if (bIsDead || !Controller)
	{
		return;
	}
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value.X);
}

void ASGCharacter::Look(const FVector2D& Value)
{
	// Slower when zoomed, in proportion to the zoom.
	const float Scale = WeaponView->GetLookScale();
	AddControllerYawInput(Value.X * Scale);
	AddControllerPitchInput(Value.Y * Scale);
}

void ASGCharacter::SetSprinting(bool bSprint)
{
	bSprintHeld = bSprint;
}

void ASGCharacter::SetAiming(bool bAim)
{
	Weapon->SetAimHeld(bAim);
}

bool ASGCharacter::IsUsingStation() const
{
	if (bUsingStation)
	{
		return true;
	}
	// The owning client's guess covers only the gap until the server confirms the hold. It expires
	// by itself, so a hold the server refused or ended never leaves the weapon lowered. (This
	// character does not tick on a client, so nothing else would clear it.) The confirmation takes a
	// round trip plus the server's frame, so the guess lasts that long and half a second more: with
	// a fixed half second it ran out at 150 ms each way before the confirmation arrived.
	const UWorld* World = GetWorld();
	const double RoundTrip = GetPlayerState() ? GetPlayerState()->GetPingInMilliseconds() / 1000.0 : 0.0;
	return bPredictUsingStation && World && World->GetTimeSeconds() - PredictUsingStationTime < 0.5 + RoundTrip;
}

void ASGCharacter::SetInteractHeld(bool bHeld)
{
	if (bInteractHeld == bHeld)
	{
		return;
	}
	bInteractHeld = bHeld;
	bPredictUsingStation = false;
	if (bHeld && !bIsDead && !HasAuthority())
	{
		// Lower the weapon now if the server should accept the hold; it confirms through bUsingStation.
		const ASGCrewStation* Station = ASGCrewStation::FindInReach(this);
		bPredictUsingStation = Station && Station->GetBlock() == ESGStationBlock::None && !Weapon->IsReloading()
			&& Station->GetServerTime() >= StationRetryTime;
		PredictUsingStationTime = GetWorld()->GetTimeSeconds();
	}
	ServerSetInteractHeld(bHeld);
}

void ASGCharacter::ServerSetInteractHeld_Implementation(bool bHeld)
{
	bInteractHeld = bHeld;
	// A new press may start a hold. The stations pick it up on their next tick (and keep trying
	// while the input stays down, so a press made during a lockout starts the hold when it ends).
	// Letting go is seen the same way, which ends the hold.
	bInteractSpent = false;
}

void ASGCharacter::SetUsingStation(bool bUsing)
{
	if (HasAuthority())
	{
		bUsingStation = bUsing;
		if (bUsing)
		{
			bInteractSpent = true;
			Weapon->StopFire();
		}
	}
}

void ASGCharacter::HandleDeath()
{
	if (!HasAuthority() || bIsDead)
	{
		return;
	}
	bIsDead = true;
	ApplyDeadState();
}

void ASGCharacter::OnRep_IsDead()
{
	ApplyDeadState();
}

void ASGCharacter::ApplyDeadState()
{
	if (!bIsDead)
	{
		return;
	}
	BodyHitbox->Deactivate();
	HeadHitbox->Deactivate();
	Weapon->StopFire();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetDead(true);
	GunMesh->SetVisibility(false, true);
}
