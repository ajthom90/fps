#include "SGFigureComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGCrewStation.h"
#include "UObject/Package.h"

namespace
{
	const TCHAR* FigureCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* FigureSpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* FigureCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* FigureShapeMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	const FLinearColor Fatigues(0.045f, 0.05f, 0.045f);
	const FLinearColor Boots(0.012f, 0.012f, 0.012f);
	const FLinearColor Skin(0.35f, 0.22f, 0.16f);
	const FLinearColor Gloves(0.02f, 0.02f, 0.022f);
	const FLinearColor GunBlack(0.012f, 0.012f, 0.014f);
	const FLinearColor GunSteel(0.035f, 0.035f, 0.04f);

	// Proportions for a 175 cm figure in a capsule 176 cm tall. Figure space: X forward, Y right,
	// Z up, origin at the capsule's centre, so the ground is at -88.
	constexpr float GroundZ = -88.f;
	constexpr float HipZ = 2.f;
	constexpr float ShoulderZ = 46.f;
	constexpr float NeckZ = 54.f;
	constexpr float HeadZ = 68.f;
	constexpr float HipHalfWidth = 10.f;
	constexpr float ShoulderHalfWidth = 19.f;
	constexpr float ThighLength = 43.f;
	constexpr float ShinLength = 43.f;
	constexpr float UpperArmLength = 30.f;
	constexpr float ForearmLength = 30.f;
	// The stride. Steps a second rise with speed from SlowCadence at SlowSpeedCm to FastCadence at
	// FastSpeedCm, and a step (one footfall to the next) is the ground covered in that time, kept
	// between MinStepCm and MaxStepCm: 2.8 steps a second at the 4.5 m/s "walk" (a jog: 1.60 m
	// steps), 3.5 at the 6.8 m/s sprint (1.94 m), 2.3 at the 2.7 m/s aimed walk (1.19 m) and 1.9 at a
	// 1.5 m/s stroll (0.79 m), which is what people do. These are the numbers the footstep sounds
	// already use (USGAudioSubsystem, which this module cannot include: keep the two alike), so the
	// feet are seen to fall as often as they are heard to. The first version stepped every 75 cm
	// at any speed: 6 steps a second walking and 9 sprinting.
	constexpr float SlowSpeedCm = 150.f;
	constexpr float FastSpeedCm = 680.f;
	constexpr float SlowCadence = 1.9f;
	constexpr float FastCadence = 3.5f;
	constexpr float MinStepCm = 70.f;
	constexpr float MaxStepCm = 220.f;
	// How far the hips travel over one planted foot. With level hips 94 cm above the floor and 86 cm
	// legs this is what the legs reach with the heel coming up at the back and a stretch of 6 to 8%.
	// A step longer than this has both feet off the ground in between, as a run does: at the 4.5 m/s
	// walk a foot is down for 0.18 s of each 0.36 s step, at the sprint for 0.12 s of 0.29 s.
	constexpr float MaxStanceCm = 80.f;
	// The foot: its ankle is 7 cm above the sole, and it is planted on its toe end, 19 cm ahead of
	// the ankle (the foot is a rigid box: turning it about anything further back would push the toe
	// through the floor as the heel comes up).
	constexpr float AnkleHeightCm = 7.f;
	constexpr float ToeAheadCm = 19.f;
	constexpr float HeelUpDeg = 42.f;
	// With these two, the head's centre stays within 2 cm of the capsule's axis (see Pose).
	constexpr float MaxSpineLeanDeg = 13.f;
	constexpr float MaxHipShiftCm = 14.f;
	// How far the hips (and so the head) may rise and fall. Standing, the hips sit 1.8 cm up, so this
	// keeps the head within 3 cm of where it is when standing. In a stride they ride at StrideHipCm,
	// give or take StrideBobCm (lowest over the planted foot, highest between steps).
	constexpr float MinHipBobCm = -0.8f;
	constexpr float MaxHipBobCm = 3.f;
	constexpr float StrideHipCm = 1.8f;
	constexpr float StrideBobCm = 1.f;

	/** A cubic through P0 and P1 that leaves and arrives with velocity M (per unit of U). */
	FVector2D FigureHermite(const FVector2D& P0, const FVector2D& P1, const FVector2D& M, float U)
	{
		const float U2 = U * U, U3 = U2 * U;
		return P0 * (2.f * U3 - 3.f * U2 + 1.f) + M * (U3 - 2.f * U2 + U) + P1 * (-2.f * U3 + 3.f * U2) + M * (U3 - U2);
	}

	UStaticMeshComponent* MakePart(AActor* Owner, USceneComponent* Parent, const TCHAR* MeshPath, const FLinearColor& Color)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		// One instance per colour for every figure and rifle in the game, so their parts batch.
		// The parts using it keep it alive; the cache itself holds nothing.
		static TMap<FColor, TWeakObjectPtr<UMaterialInstanceDynamic>> Shared;
		TWeakObjectPtr<UMaterialInstanceDynamic>& Entry = Shared.FindOrAdd(Color.ToFColor(false));
		UMaterialInstanceDynamic* Material = Entry.Get();
		if (!Material)
		{
			if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, FigureShapeMaterialPath))
			{
				Material = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
				Material->SetVectorParameterValue(TEXT("Color"), Color);
				Entry = Material;
			}
		}
		if (Material)
		{
			Part->SetMaterial(0, Material);
		}
		Part->RegisterComponent();
		return Part;
	}

	/** A box part: centre, size in cm and rotation, in the parent's space. */
	UStaticMeshComponent* Box(AActor* Owner, USceneComponent* Parent, const FVector& Center, const FVector& SizeCm, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Part = MakePart(Owner, Parent, FigureCubePath, Color);
		Part->SetRelativeLocationAndRotation(Center, Rotation);
		Part->SetRelativeScale3D(SizeCm / 100.f);
		return Part;
	}

	/** A cylinder part from A to B, in the parent's space. */
	UStaticMeshComponent* Rod(AActor* Owner, USceneComponent* Parent, const FVector& A, const FVector& B, float Radius, const FLinearColor& Color)
	{
		UStaticMeshComponent* Part = MakePart(Owner, Parent, FigureCylinderPath, Color);
		Part->SetRelativeLocationAndRotation((A + B) * 0.5f, FRotationMatrix::MakeFromZ(B - A).ToQuat());
		Part->SetRelativeScale3D(FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, FVector::Dist(A, B) / 100.f));
		return Part;
	}

	/** Middle joint of a two-bone limb from Root to Tip, bending towards Bend. */
	FVector SolveJoint(const FVector& Root, FVector& Tip, float UpperLength, float LowerLength, const FVector& Bend)
	{
		FVector ToTip = Tip - Root;
		const float Reach = UpperLength + LowerLength - 0.5f;
		float Distance = ToTip.Size();
		if (Distance > Reach)
		{
			ToTip *= Reach / Distance;
			Tip = Root + ToTip;
			Distance = Reach;
		}
		Distance = FMath::Max(Distance, 1.f);
		const FVector Axis = ToTip / Distance;
		const float Along = (UpperLength * UpperLength - LowerLength * LowerLength + Distance * Distance) / (2.f * Distance);
		const float Out = FMath::Sqrt(FMath::Max(0.f, UpperLength * UpperLength - Along * Along));
		const FVector Side = (Bend - Axis * FVector::DotProduct(Bend, Axis)).GetSafeNormal();
		return Root + Axis * Along + Side * Out;
	}
}

USGFigureComponent::USGFigureComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After movement and snapshot interpolation have placed the character for this frame.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UStaticMeshComponent* USGFigureComponent::AddPart(const TCHAR* MeshPath, const FLinearColor& Color)
{
	UStaticMeshComponent* Part = MakePart(GetOwner(), this, MeshPath, Color);
	// The owner looks out from inside the figure, so they do not see it, but they do see its shadow.
	Part->SetOwnerNoSee(true);
	Part->bCastHiddenShadow = true;
	return Part;
}

void USGFigureComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}

	Parts.SetNum(PartCount);
	auto Add = [this](EPart Part, const TCHAR* MeshPath, const FLinearColor& Color)
	{
		Parts[Part] = AddPart(MeshPath, Color);
	};
	Add(Pelvis, FigureSpherePath, Fatigues);
	Add(Torso, FigureCylinderPath, Fatigues);
	Add(Vest, FigureCubePath, AccentColor);
	Add(Neck, FigureCylinderPath, Skin);
	Add(Head, FigureSpherePath, Skin);
	Add(Helmet, FigureSpherePath, AccentColor);
	for (EPart Part : { ThighL, ShinL, ThighR, ShinR, UpperArmL, ForearmL, UpperArmR, ForearmR })
	{
		Add(Part, FigureCylinderPath, Fatigues);
	}
	Add(FootL, FigureCubePath, Boots);
	Add(FootR, FigureCubePath, Boots);
	Add(HandL, FigureSpherePath, Gloves);
	Add(HandR, FigureSpherePath, Gloves);
	// Balls at the joints, so limbs meet without gaps at any angle.
	for (EPart Part : { ShoulderL, ShoulderR, ElbowL, ElbowR, KneeL, KneeR })
	{
		Add(Part, FigureSpherePath, Fatigues);
	}
	// The accent (team) colour changes per figure, so it gets an instance of its own.
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, FigureShapeMaterialPath))
	{
		UMaterialInstanceDynamic* Accent = UMaterialInstanceDynamic::Create(Base, this);
		for (EPart Part : { Vest, Helmet })
		{
			Parts[Part]->SetMaterial(0, Accent);
		}
		AccentMaterials.Add(Accent);
	}
	SetAccentColor(AccentColor);

	RiflePivot = NewObject<USceneComponent>(GetOwner());
	RiflePivot->SetupAttachment(this);
	RiflePivot->RegisterComponent();
	BuildRifle(GetOwner(), RiflePivot, false, RifleParts);
	for (UStaticMeshComponent* Part : RifleParts)
	{
		// Like the body: the owner sees the first-person rifle instead, but this one still casts their shadow.
		Part->SetOwnerNoSee(true);
		Part->bCastHiddenShadow = true;
	}

	Pose(0.f);
}

void USGFigureComponent::SetAccentColor(const FLinearColor& Color)
{
	AccentColor = Color;
	for (UMaterialInstanceDynamic* Material : AccentMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

FVector USGFigureComponent::GetHeadOffset() const
{
	if (Parts.Num() != PartCount || !GetOwner())
	{
		return FVector::ZeroVector;
	}
	return GetOwner()->GetActorTransform().InverseTransformPosition(Parts[Head]->GetComponentLocation());
}

bool USGFigureComponent::GetFootPlanted(int32 Side, FVector& OutToe) const
{
	if (Parts.Num() != PartCount || Side < 0 || Side > 1)
	{
		OutToe = FVector::ZeroVector;
		return false;
	}
	// The foot is a box 27 x 10.5 x 8 cm whose centre is 6 cm ahead of and 3 cm below the ankle, so the
	// point ToeAheadCm ahead of and AnkleHeightCm below the ankle is this far from the centre, in the
	// box's own (scaled) space.
	const FVector ToeInBox((ToeAheadCm - 6.f) / 0.27f, 0.f, (3.f - AnkleHeightCm) / 0.08f);
	OutToe = Parts[Side == 0 ? FootL : FootR]->GetComponentTransform().TransformPosition(ToeInBox);
	return Legs[Side].bPlanted && GaitAmount > 0.99f;
}

void USGFigureComponent::SetDead(bool bDead)
{
	bIsDead = bDead;
}

void USGFigureComponent::BuildRifle(AActor* Owner, USceneComponent* Parent, bool bFirstPerson, TArray<TObjectPtr<UStaticMeshComponent>>& OutParts)
{
	OutParts.Add(Box(Owner, Parent, FVector(0, 0, 0), FVector(26, 4, 6.5), GunBlack));                                // receiver
	OutParts.Add(Box(Owner, Parent, FVector(20, 0, 0.4), FVector(18, 4.4, 5), GunBlack));                             // handguard
	OutParts.Add(Rod(Owner, Parent, FVector(28, 0, 0.6), FVector(44, 0, 0.6), 0.9f, GunSteel));                       // barrel
	OutParts.Add(Rod(Owner, Parent, FVector(40, 0, 0.6), FVector(44, 0, 0.6), 1.3f, GunSteel));                       // muzzle device
	OutParts.Add(Box(Owner, Parent, FVector(-22, 0, -1.5), FVector(18, 3.6, 7.5), GunBlack));                         // stock
	OutParts.Add(Box(Owner, Parent, FVector(-7.5, 0, -6.5), FVector(3.6, 3.2, 8.5), GunBlack, FRotator(-15, 0, 0)));  // grip
	OutParts.Add(Box(Owner, Parent, FVector(4.5, 0, -9), FVector(5.2, 2.6, 13), GunSteel, FRotator(8, 0, 0)));        // magazine
	OutParts.Add(Box(Owner, Parent, FVector(-7, 0, 4.3), FVector(3, 0.5, 2.2), GunBlack));                            // rear sight, left ear
	OutParts.Add(Box(Owner, Parent, FVector(27, 0, 4.2), FVector(1.2, 0.5, 2.6), GunBlack));                          // front sight post
	if (bFirstPerson)
	{
		// Rear sight as two ears with a notch between them, so the front post shows through when aimed.
		OutParts.Last(1)->SetRelativeLocation(FVector(-7, -0.9, 4.3));
		OutParts.Add(Box(Owner, Parent, FVector(-7, 0.9, 4.3), FVector(3, 0.5, 2.2), GunBlack));
		// Forearms reaching in from below the view to the grip and the handguard.
		OutParts.Add(Rod(Owner, Parent, FVector(-34, 9, -22), FVector(-8, 0.5, -8), 3.6f, Fatigues));
		OutParts.Add(Rod(Owner, Parent, FVector(-30, -16, -24), FVector(17, -0.5, -3.5), 3.6f, Fatigues));
		OutParts.Add(Box(Owner, Parent, FVector(-8, 0.5, -7.5), FVector(7, 6, 8), Gloves, FRotator(-15, 0, 0)));
		OutParts.Add(Box(Owner, Parent, FVector(18, -0.5, -3), FVector(9, 6.5, 6), Gloves));
		for (UStaticMeshComponent* Part : OutParts)
		{
			Part->SetOnlyOwnerSee(true);
			Part->SetCastShadow(false);
		}
	}
}

void USGFigureComponent::Limb(EPart Part, const FVector& A, const FVector& B, float Radius)
{
	UStaticMeshComponent* Mesh = Parts[Part];
	const FVector Delta = B - A;
	Mesh->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(Delta).ToQuat(), (A + B) * 0.5f,
		FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, FMath::Max(1.f, Delta.Size()) / 100.f)));
}

void USGFigureComponent::Ball(EPart Part, const FVector& Center, const FVector& Radii, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = Parts[Part];
	Mesh->SetRelativeTransform(FTransform(Rotation, Center, Radii * 2.f / 100.f));
}

void USGFigureComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Parts.Num() != PartCount)
	{
		return;
	}
	// Nobody is looking: skip the pose, and forget the last position so the speed estimate does
	// not see one long step when the figure comes back into view.
	if (!GetOwner()->WasRecentlyRendered(0.25f))
	{
		bHasLastLocation = false;
		Legs[0].bPlanted = Legs[1].bPlanted = false;
		// A death or respawn nobody watched has already happened by the time someone looks.
		DeadAmount = bIsDead ? 1.f : 0.f;
		return;
	}
	Pose(DeltaTime);
}

void USGFigureComponent::Pose(float DeltaTime)
{
	const ASGCharacter* Character = Cast<ASGCharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	// Speed from where the figure actually went, so it is right for the local player and for
	// remote players placed by snapshot interpolation alike.
	const FVector Location = Character->GetActorLocation();
	if (bHasLastLocation && DeltaTime > KINDA_SMALL_NUMBER)
	{
		const FVector Velocity = (Location - LastLocation) / DeltaTime;
		// A respawn or a correction is a jump, not a sprint.
		SmoothedVelocity = Velocity.SizeSquared() < FMath::Square(2500.f) ? FMath::VInterpTo(SmoothedVelocity, Velocity, DeltaTime, 12.f) : FVector::ZeroVector;
	}
	LastLocation = Location;
	bHasLastLocation = true;

	const USGCharacterMovementComponent* Movement = Character->GetSGMovement();
	const float WalkSpeed = Movement ? Movement->GetTuning().WalkSpeed : 450.f;
	const float SprintSpeed = Movement ? Movement->GetTuning().SprintSpeed : 680.f;
	const FVector LocalVelocity = Character->GetActorQuat().UnrotateVector(SmoothedVelocity);
	const float Speed = FVector2D(LocalVelocity.X, LocalVelocity.Y).Size();
	// In the air when nothing is under the feet. A trace works for every role: remote players'
	// movement components do not tick, so their movement mode is not kept up to date.
	FCollisionObjectQueryParams Ground;
	Ground.AddObjectTypesToQuery(ECC_WorldStatic);
	Ground.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(SGFigureGround), false, Character);
	FHitResult GroundHit;
	const bool bGroundBelow = GetWorld()->LineTraceSingleByObjectType(GroundHit, Location, Location + FVector(0.f, 0.f, GroundZ - 35.f), Ground, TraceParams);
	const bool bAirborne = !bIsDead && !bGroundBelow;
	// Where the floor is under the figure's centre. Not simply the capsule's bottom: the capsule rides
	// about 2 cm above a flat floor, and on a slope its round end holds it higher still (8 cm on a
	// stair), which would leave the boots hanging in the air. The legs reach down to it (see below);
	// past 10 cm (the capsule's centre over the edge of a step) the boots are left in the air.
	if (bGroundBelow)
	{
		const float Target = FMath::Clamp(float(GroundHit.ImpactPoint.Z - Location.Z), GroundZ - 10.f, GroundZ);
		FloorZ = DeltaTime > 0.f ? FMath::FInterpTo(FloorZ, Target, DeltaTime, 25.f) : Target;
	}

	MoveAmount = FMath::FInterpTo(MoveAmount, FMath::Clamp(Speed / WalkSpeed, 0.f, 1.f), DeltaTime, 10.f);
	SprintAmount = FMath::FInterpTo(SprintAmount, FMath::Clamp((Speed - WalkSpeed) / FMath::Max(1.f, SprintSpeed - WalkSpeed), 0.f, 1.f), DeltaTime, 8.f);
	AirAmount = FMath::FInterpTo(AirAmount, bAirborne ? 1.f : 0.f, DeltaTime, 10.f);
	DeadAmount = FMath::FInterpConstantTo(DeadAmount, bIsDead ? 1.f : 0.f, DeltaTime, 1.f / 0.45f);
	GaitAmount = FMath::FInterpTo(GaitAmount, FMath::SmoothStep(30.f, 90.f, Speed), DeltaTime, 10.f);
	StationAmount = FMath::FInterpTo(StationAmount, Character->IsUsingStation() && !bIsDead ? 1.f : 0.f, DeltaTime, 8.f);
	// The owner's own pitch comes from their controller (their camera may be elsewhere); everyone else's is replicated.
	const float ViewPitch = Character->IsLocallyControlled() ? Character->GetControlRotation().Pitch : Character->GetBaseAimRotation().Pitch;
	AimPitch = FMath::FInterpTo(AimPitch, FRotator::NormalizeAxis(ViewPitch), DeltaTime, 14.f);

	// The stride: StrideCycle runs 0 to 1 over two steps, the left leg leading the right by half.
	// Each leg is on the ground for the first Duty of its cycle and swings forward for the rest.
	const float Cadence = FMath::Lerp(SlowCadence, FastCadence, FMath::Clamp((Speed - SlowSpeedCm) / (FastSpeedCm - SlowSpeedCm), 0.f, 1.f));
	const float StepCm = FMath::Clamp(Speed / Cadence, MinStepCm, MaxStepCm);
	StrideCycle = FMath::Frac(StrideCycle + Speed * DeltaTime / (2.f * StepCm));

	// Legs step along the direction of travel (so strafing steps sideways). The feet point mostly the
	// way the figure faces, turned towards the travel, and never backwards.
	const FVector2D Travel = Speed > 20.f ? FVector2D(LocalVelocity.X, LocalVelocity.Y) / Speed : FVector2D(1.f, 0.f);
	const FVector Forward(Travel.X, Travel.Y, 0.f);
	const FVector2D FootDir = (FVector2D(1.f, 0.f) + Travel * 0.8f).GetSafeNormal();
	const float FootYaw = FMath::RadiansToDegrees(FMath::Atan2(FootDir.Y, FootDir.X));
	// 1 when the feet point the way the figure is going, 0.6 strafing, -1 walking backwards. Only a
	// foot that points along the travel can roll up on to its toe, which is what lets a leg reach far
	// behind the hips; the others take shorter stances.
	const float FootAlong = float(FVector2D::DotProduct(FootDir, Travel));
	const float StanceCm = FMath::Min(MaxStanceCm * FMath::Lerp(0.62f, 1.f, FMath::Max(0.f, FootAlong)), 1.2f * StepCm);
	const float Duty = StanceCm / (2.f * StepCm);
	const float Lean = 3.f + FMath::Lerp(4.f, 14.f, SprintAmount) * MoveAmount;
	// Not striding: standing (a shooter's stance, left foot forward, feet apart, knees soft), in the air or dead.
	const float Rest = (1.f - AirAmount) * (1.f - DeadAmount);
	const float Gait = GaitAmount * Rest;

	// Spine: leans into the run and bends a little with the aim. The head hitbox is a fixed sphere
	// over the capsule's axis, so the lean is limited and the hips move back under it (as a runner's
	// do): the drawn head stays inside the sphere that scores headshots, whatever the pose.
	const FRotator SpineRotation(FMath::Clamp(-(Lean + AimPitch * -0.25f), -MaxSpineLeanDeg, MaxSpineLeanDeg), 0.f, 0.f);
	const FVector Up = SpineRotation.RotateVector(FVector::UpVector);
	const float HeadForward = float(Up.X) * (HeadZ - HipZ - 4.f) + float(SpineRotation.RotateVector(FVector(2.f, 0.f, 0.f)).X);
	const float HipShift = FMath::Clamp(-HeadForward, -MaxHipShiftCm, MaxHipShiftCm);

	// The pose when not striding, as two angles a leg: the thigh's swing and the knee's bend.
	FVector Hip[2], RestAnkle[2];
	int32 LowSide = 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Sign = Side == 0 ? -1.f : 1.f;
		const float Thigh = AirAmount * 0.35f + Rest * (Side == 0 ? 0.24f : -0.06f);
		const float Bend = 0.12f + AirAmount * 0.7f + Rest * 0.16f;
		const FVector Splay(0.f, Sign * (2.f + 5.f * Rest), 0.f);
		Hip[Side] = FVector(HipShift, Sign * HipHalfWidth, HipZ);
		const FVector Knee = Hip[Side] + (FVector::ForwardVector * FMath::Sin(Thigh) - FVector::UpVector * FMath::Cos(Thigh)) * ThighLength + Splay * 0.5f;
		RestAnkle[Side] = Knee + (FVector::ForwardVector * FMath::Sin(Thigh - Bend) - FVector::UpVector * FMath::Cos(Thigh - Bend)) * ShinLength + Splay * 0.5f;
		if (RestAnkle[Side].Z < RestAnkle[LowSide].Z)
		{
			LowSide = Side;
		}
	}
	// Standing, whichever foot is lower is on the ground: the hips ride on it only a little (the head
	// rides with them, and must stay within 3 cm of where it is when standing) and the legs stretch
	// for the rest, so that foot's ankle is AnkleHeightCm above FloorZ. In the air the legs hang.
	const float LowAnkle = float(RestAnkle[LowSide].Z);
	const float RestDrop = FMath::Clamp(FMath::Lerp((GroundZ + AnkleHeightCm) - LowAnkle, 0.f, AirAmount), MinHipBobCm, MaxHipBobCm);
	const float LegDrop = FMath::Max(40.f, HipZ - LowAnkle);
	// Striding, the hips are lowest over the planted foot and highest between steps, a centimetre each way.
	const float StrideDrop = StrideHipCm - StrideBobCm * FMath::Cos(UE_TWO_PI * (2.f * StrideCycle - Duty));
	const float Drop = FMath::Clamp(FMath::Lerp(RestDrop, StrideDrop, Gait), MinHipBobCm, MaxHipBobCm)
		// A leaning spine lowers the head; the hips come up by as much, so the lean costs it no height.
		+ (HeadZ - HipZ - 4.f) * (1.f - float(Up.Z));
	const FVector Rise(0.f, 0.f, Drop);
	const float RestStretch = 1.f + ((HipZ + Drop - (FloorZ + AnkleHeightCm)) - LegDrop) * (1.f - AirAmount) / LegDrop;

	// The stride itself. A planted foot does not slide: where its toe came down is kept in world
	// space, and the foot is drawn there for as long as it is planted, wherever the body goes (and
	// however its speed changes, or it turns). The heel comes up about the toe as the body passes.
	// Then the foot swings to where the next step will land, leaving and arriving at the ground's
	// own speed under the body, so it neither scuffs at lift-off nor stamps forward at touch-down.
	// A stride is longer than straight legs under level hips can reach, and the hips cannot drop to
	// make up for it (the head rides on them and its hitbox does not move), so the legs stretch by
	// what is missing: 6 to 8% on the flat, and up to 17% on a stair, where the capsule rides high
	// and the floor is as much as 10 cm further down (Tools/demo/gait_model.py works these out).
	const FTransform ActorTransform = Character->GetActorTransform();
	const float ActorYaw = float(Character->GetActorRotation().Yaw);
	// How far ahead of the hip (along the travel) the toe comes down: placed so that the ankle, which
	// is behind the toe when the foot points along the travel and ahead of it walking backwards,
	// passes about as far in front of the hip as behind it.
	const float FrontCm = StanceCm * 0.5f + ToeAheadCm * FootAlong - 15.f * FMath::Max(0.f, FootAlong);
	const float HeelUpMax = HeelUpDeg * FMath::Max(0.f, FootAlong);
	const float SwingHeightCm = FMath::Clamp(4.f + 0.055f * Speed, 6.f, 42.f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FLeg& Leg = Legs[Side];
		const float Cycle = FMath::Frac(StrideCycle + (Side == 0 ? 0.f : 0.5f));
		const FVector2D HipXY(Hip[Side].X, Hip[Side].Y);
		const bool bStancePhase = Cycle < Duty;
		FVector2D ToeAt = HipXY;
		float Along = 0.f;
		if (Gait < 0.05f)
		{
			// Not striding: when it starts, a leg that begins in its swing comes from where a stance would have left it.
			Leg.bPlanted = false;
			Leg.bStanceSpent = false;
			Leg.ReleaseToe = HipXY + Travel * (FrontCm - StanceCm);
			Leg.ReleaseHeelUp = HeelUpMax;
			Leg.ReleaseYaw = FootYaw;
		}
		else if (!bStancePhase)
		{
			Leg.bPlanted = false;
			Leg.bStanceSpent = false;
		}
		else if (!Leg.bPlanted && !Leg.bStanceSpent)
		{
			// Touch-down, a fraction of a frame into the stance: put the toe where it would be by now.
			const FVector2D Landed = HipXY + Travel * (FrontCm - Cycle / Duty * StanceCm);
			Leg.PlantWorld = ActorTransform.TransformPosition(FVector(Landed.X, Landed.Y, 0.f));
			Leg.PlantYaw = ActorYaw + FootYaw;
			Leg.bPlanted = true;
		}
		if (Leg.bPlanted)
		{
			const FVector Local = ActorTransform.InverseTransformPosition(Leg.PlantWorld);
			ToeAt = FVector2D(Local.X, Local.Y);
			Along = float(FVector2D::DotProduct(ToeAt - HipXY, Travel));
			const float Across = float(FVector2D::CrossProduct(ToeAt - HipXY, Travel));
			// A foot left too far behind, ahead or aside (a sudden turn or stop, a correction, a figure
			// that was out of sight) lets go, and swings from where it last was under the body.
			if (Along < FrontCm - StanceCm - 8.f || Along > FrontCm + 8.f || FMath::Abs(Across) > 14.f)
			{
				Leg.bPlanted = false;
				Leg.bStanceSpent = true;
			}
		}

		float ToeLift = 0.f, HeelUp = 0.f, Yaw = FootYaw;
		if (Leg.bPlanted)
		{
			// The heel comes up once the toe is behind the hip, fully by the end of the stance.
			HeelUp = HeelUpMax * FMath::SmoothStep(8.f, FMath::Max(9.f, StanceCm - FrontCm), -Along);
			Yaw = FRotator::NormalizeAxis(Leg.PlantYaw - ActorYaw);
			Leg.ReleaseToe = ToeAt;
			Leg.ReleaseHeelUp = HeelUp;
			Leg.ReleaseYaw = Yaw;
		}
		else
		{
			const float Swing = bStancePhase ? 0.f : (Cycle - Duty) / (1.f - Duty);
			const FVector2D Landing = HipXY + Travel * FrontCm;
			const FVector2D GroundSpeed = Travel * -FMath::Min(StanceCm * (1.f - Duty) / Duty, 2.2f * StanceCm);
			ToeAt = FigureHermite(Leg.ReleaseToe, Landing, GroundSpeed, Swing);
			ToeLift = SwingHeightCm * FMath::Sin(UE_PI * Swing);
			// The heel stays up behind, the foot levels as it comes through, and the toe lifts a little before it lands.
			HeelUp = Leg.ReleaseHeelUp * (1.f - FMath::SmoothStep(0.1f, 0.7f, Swing)) - 8.f * FMath::SmoothStep(0.55f, 0.85f, Swing) * (1.f - FMath::SmoothStep(0.9f, 1.f, Swing));
			Yaw = FMath::Lerp(Leg.ReleaseYaw, FootYaw, FMath::SmoothStep(0.f, 0.6f, Swing));
		}

		// The foot turns about its toe, so the ankle follows from where the toe is.
		const FRotator StrideFoot(-HeelUp, Yaw, 0.f);
		const FVector StrideAnkle = FVector(ToeAt.X, ToeAt.Y, FloorZ + ToeLift) - StrideFoot.RotateVector(FVector(ToeAheadCm, 0.f, -AnkleHeightCm));
		const FVector StandAnkle(RestAnkle[Side].X, RestAnkle[Side].Y, Hip[Side].Z + (RestAnkle[Side].Z - Hip[Side].Z) * RestStretch + Drop);
		FVector Ankle = FMath::Lerp(StandAnkle, StrideAnkle, Gait);
		const FRotator FootRotation(-HeelUp * Gait, Yaw * Gait, 0.f);

		// Two bones from the hip to the ankle, the knee forward; stretched when the ankle is out of reach.
		const FVector HipJoint = Hip[Side] + Rise;
		const float LegStretch = FMath::Clamp(float(FVector::Dist(HipJoint, Ankle)) / (ThighLength + ShinLength - 0.5f), 1.f, 1.18f);
		const FVector Knee = SolveJoint(HipJoint, Ankle, ThighLength * LegStretch, ShinLength * LegStretch, FVector::ForwardVector + Forward * 0.5f + FVector(0.f, (Side == 0 ? -0.12f : 0.12f) * Rest, 0.f));

		const EPart ThighPart = Side == 0 ? ThighL : ThighR, ShinPart = Side == 0 ? ShinL : ShinR, FootPart = Side == 0 ? FootL : FootR;
		Limb(ThighPart, HipJoint, Knee, 8.f);
		Limb(ShinPart, Knee, Ankle, 6.f);
		Ball(Side == 0 ? KneeL : KneeR, Knee, FVector(7.f));
		UStaticMeshComponent* Foot = Parts[FootPart];
		Foot->SetRelativeLocationAndRotation(Ankle + FootRotation.RotateVector(FVector(6.f, 0.f, -3.f)), FootRotation);
		Foot->SetRelativeScale3D(FVector(27.f, 10.5f, 8.f) / 100.f);
	}

	// The shoulders turn the left side towards the target while the rifle is shouldered, and
	// square up for the sprint carry.
	const float Carry = SprintAmount * (1.f - DeadAmount);
	const FQuat ChestRotation = SpineRotation.Quaternion() * FRotator(0.f, 20.f * (1.f - Carry), 0.f).Quaternion();
	const FVector HipCentre = FVector(HipShift, 0.f, HipZ + 4.f) + Rise;
	const FVector Chest = HipCentre + Up * (ShoulderZ - HipZ - 4.f);
	const FVector NeckBase = HipCentre + Up * (NeckZ - HipZ - 4.f);
	Ball(Pelvis, HipCentre, FVector(11.5f, 17.f, 11.f));
	// A torso is wider than it is deep.
	UStaticMeshComponent* TorsoMesh = Parts[Torso];
	TorsoMesh->SetRelativeLocationAndRotation((HipCentre + NeckBase) * 0.5f, ChestRotation);
	TorsoMesh->SetRelativeScale3D(FVector(22.f, 33.f, float(FVector::Dist(HipCentre, NeckBase))) / 100.f);
	UStaticMeshComponent* VestMesh = Parts[Vest];
	VestMesh->SetRelativeLocationAndRotation(HipCentre + Up * 29.f, ChestRotation);
	VestMesh->SetRelativeScale3D(FVector(24.f, 35.f, 31.f) / 100.f);

	const FRotator HeadRotation(AimPitch * 0.6f, 0.f, 0.f);
	const FVector HeadCentre = NeckBase + Up * (HeadZ - NeckZ) + SpineRotation.RotateVector(FVector(2.f, 0.f, 0.f));
	Limb(Neck, NeckBase - Up * 2.f, HeadCentre, 5.f);
	Ball(Head, HeadCentre, FVector(9.5f, 8.5f, 11.f), HeadRotation);
	Ball(Helmet, HeadCentre + HeadRotation.RotateVector(FVector(-1.f, 0.f, 3.5f)), FVector(12.f, 11.f, 9.5f), HeadRotation);

	FVector Shoulder[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Shoulder[Side] = Chest + ChestRotation.RotateVector(FVector(0.f, (Side == 0 ? -1.f : 1.f) * ShoulderHalfWidth, 0.f));
	}

	// Rifle: its butt in the right shoulder, turning about it with the aim; carried low across the
	// body in a sprint; lying on the chest once dead. The butt is 31 cm behind the rifle's origin.
	const FRotator Shouldered(AimPitch, 0.f, 0.f);
	const FVector ShoulderedAt = Shoulder[1] + FVector(8.f, -5.f, -3.f) + Shouldered.RotateVector(FVector(31.f, 0.f, 1.5f));
	const FRotator Carried(-32.f, -38.f, 20.f);
	const FVector CarriedAt = Chest + FVector(22.f, 2.f, -18.f);
	const FRotator Dropped(74.f, -24.f, 0.f);
	const FVector DroppedAt = Chest + FVector(17.f, -3.f, -16.f);
	// Working a crew station (ASGCharacter::IsUsingStation): the rifle hangs muzzle down at the right
	// hip in the right hand, and the left hand is up on the chain, hauling. Arms and rifle only: the
	// spine, hips and head are where they would be anyway, so the head stays in its hitbox.
	const float Hauling = StationAmount * (1.f - DeadAmount);
	const FRotator Lowered(-68.f, 8.f, 0.f);
	const FVector LoweredAt = Chest + ChestRotation.RotateVector(FVector(15.f, ShoulderHalfWidth + 2.f, -44.f));
	const FQuat RifleRotation = FQuat::Slerp(FQuat::Slerp(FQuat::Slerp(Shouldered.Quaternion(), Carried.Quaternion(), Carry), Lowered.Quaternion(), Hauling), Dropped.Quaternion(), DeadAmount);
	const FVector RifleAt = FMath::Lerp(FMath::Lerp(FMath::Lerp(ShoulderedAt, CarriedAt, Carry), LoweredAt, Hauling), DroppedAt, DeadAmount)
		+ FVector(0.f, 0.f, FMath::Sin(StrideCycle * 2.f * UE_TWO_PI) * 1.2f * MoveAmount);
	RiflePivot->SetRelativeLocationAndRotation(RifleAt, RifleRotation);

	// Arms: hands on the handguard and the grip, elbows down and out.
	FVector HandTarget[2] = { RifleAt + RifleRotation.RotateVector(FVector(16.f, -1.f, -3.5f)), RifleAt + RifleRotation.RotateVector(FVector(-7.5f, 0.f, -6.5f)) };
	if (Hauling > 0.01f)
	{
		// The chain the station says is nearest (its handle is at hand height), found once per haul.
		// Without one (the owning client's guess, before the server has confirmed the hold) the
		// hand goes up in front of the left shoulder, where a chain would be.
		if (!bHasStationChain)
		{
			if (const ASGCrewStation* Station = ASGCrewStation::FindInReach(Character))
			{
				StationChain = Station->GetNearestChain(Location);
				bHasStationChain = true;
			}
		}
		FVector ChainAt = Shoulder[0] + FVector(40.f, 4.f, 2.f);
		if (bHasStationChain)
		{
			// In front of the body and within the arm's reach, however the figure has turned since.
			const FVector Local = ActorTransform.InverseTransformPosition(StationChain);
			ChainAt = FVector(FMath::Max(Local.X, 14.0), FMath::Clamp(Local.Y, -55.0, 25.0), Local.Z + 14.0);
		}
		// Hand over hand is beyond a one-armed stand-in: the hand rides the chain down and back up.
		ChainAt.Z += 11.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 5.2f);
		HandTarget[0] = FMath::Lerp(HandTarget[0], ChainAt, Hauling);
	}
	else
	{
		bHasStationChain = false;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Sign = Side == 0 ? -1.f : 1.f;
		const FVector Elbow = SolveJoint(Shoulder[Side], HandTarget[Side], UpperArmLength, ForearmLength, FVector(-0.2f, Sign * 0.6f, -1.f));
		Limb(Side == 0 ? UpperArmL : UpperArmR, Shoulder[Side], Elbow, 5.5f);
		Limb(Side == 0 ? ForearmL : ForearmR, Elbow, HandTarget[Side], 4.6f);
		Ball(Side == 0 ? HandL : HandR, HandTarget[Side], FVector(4.8f));
		Ball(Side == 0 ? ShoulderL : ShoulderR, Shoulder[Side], FVector(7.f));
		Ball(Side == 0 ? ElbowL : ElbowR, Elbow, FVector(5.6f));
	}

	// Death: the whole figure falls backwards about its feet and comes to rest on the ground.
	const float Fall = FMath::InterpEaseIn(0.f, 1.f, DeadAmount, 2.f);
	const FRotator FallRotation(Fall * 86.f, 0.f, 0.f);
	const FVector Feet(0.f, 0.f, FloorZ);
	SetRelativeLocationAndRotation(Feet - FallRotation.RotateVector(Feet) + FVector(0.f, 0.f, Fall * 12.f), FallRotation);
}
