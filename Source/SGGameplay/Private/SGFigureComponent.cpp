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
	constexpr float StrideCm = 150.f;
	// With these two, the head's centre stays within 2 cm of the capsule's axis (see Pose).
	constexpr float MaxSpineLeanDeg = 13.f;
	constexpr float MaxHipShiftCm = 14.f;
	// How far the hips (and so the head) may rise and fall with the stride. Standing, the hips sit
	// 1.6 cm up, so this keeps the head within 3 cm of where it is when standing.
	constexpr float MinHipBobCm = -0.8f;
	constexpr float MaxHipBobCm = 3.f;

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
		// A death or respawn nobody watched has already happened by the time someone looks.
		DeadAmount = bIsDead ? 1.f : 0.f;
		const ASGCharacter* Unseen = Cast<ASGCharacter>(GetOwner());
		StationAmount = Unseen && Unseen->IsUsingStation() && !bIsDead ? 1.f : 0.f;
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
	// The owner's own pitch comes from their controller (their camera may be elsewhere); everyone else's is replicated.
	const float ViewPitch = Character->IsLocallyControlled() ? Character->GetControlRotation().Pitch : Character->GetBaseAimRotation().Pitch;
	AimPitch = FMath::FInterpTo(AimPitch, FRotator::NormalizeAxis(ViewPitch), DeltaTime, 14.f);
	StridePhase = FMath::Fmod(StridePhase + Speed * DeltaTime / StrideCm * UE_TWO_PI, UE_TWO_PI);

	// Legs swing along the direction of travel (so strafing steps sideways), further when sprinting.
	const FVector2D Travel = Speed > 20.f ? FVector2D(LocalVelocity.X, LocalVelocity.Y) / Speed : FVector2D(1.f, 0.f);
	const FVector Forward(Travel.X, Travel.Y, 0.f);
	const float Swing = FMath::DegreesToRadians(FMath::Lerp(26.f, 34.f, SprintAmount)) * MoveAmount * (1.f - AirAmount);
	const float KneeLift = FMath::DegreesToRadians(FMath::Lerp(48.f, 78.f, SprintAmount)) * MoveAmount;
	const float Lean = 3.f + FMath::Lerp(4.f, 14.f, SprintAmount) * MoveAmount;
	// Standing still: a shooter's stance, left foot forward, feet apart, knees soft.
	const float Idle = (1.f - MoveAmount) * (1.f - AirAmount) * (1.f - DeadAmount);

	// Spine: leans into the run and bends a little with the aim. The head hitbox is a fixed sphere
	// over the capsule's axis, so the lean is limited and the hips move back under it (as a runner's
	// do): the drawn head stays inside the sphere that scores headshots, whatever the pose.
	const FRotator SpineRotation(FMath::Clamp(-(Lean + AimPitch * -0.25f), -MaxSpineLeanDeg, MaxSpineLeanDeg), 0.f, 0.f);
	const FVector Up = SpineRotation.RotateVector(FVector::UpVector);
	const float HeadForward = float(Up.X) * (HeadZ - HipZ - 4.f) + float(SpineRotation.RotateVector(FVector(2.f, 0.f, 0.f)).X);
	const float HipShift = FMath::Clamp(-HeadForward, -MaxHipShiftCm, MaxHipShiftCm);

	// A stride is longer than straight legs under level hips can reach, and the hips cannot drop to
	// make up for it, because the head rides on them and its hitbox does not move. So the stride is
	// made the way a person makes it: the trailing foot rolls up on to its toes (its ankle lifts),
	// the leading foot lands on its heel, the swing sits a little behind the hips, and only what is
	// still missing comes from stretching the legs (about 5% walking, 9% at a full sprint).
	const float Striding = MoveAmount * (1.f - AirAmount) * (1.f - DeadAmount);
	FVector Hip[2], Knee[2], Ankle[2];
	float AnkleLift[2], FootPitch[2];
	int32 LowSide = 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Sign = Side == 0 ? -1.f : 1.f;
		const float Phase = StridePhase + (Side == 0 ? 0.f : UE_PI);
		// The thigh swings; the knee bends while the leg comes forward and straightens to land.
		const float Thigh = FMath::Sin(Phase) * Swing - 0.08f * Striding + AirAmount * 0.35f + Idle * (Side == 0 ? 0.24f : -0.06f);
		const float Bend = FMath::Max(0.f, FMath::Cos(Phase)) * KneeLift + 0.12f + AirAmount * 0.7f + Idle * 0.16f;
		const FVector Splay(0.f, Sign * (2.f + 5.f * Idle), 0.f);
		Hip[Side] = FVector(HipShift, Sign * HipHalfWidth, HipZ);
		Knee[Side] = Hip[Side] + (Forward * FMath::Sin(Thigh) - FVector::UpVector * FMath::Cos(Thigh)) * ThighLength + Splay * 0.5f;
		Ankle[Side] = Knee[Side] + (Forward * FMath::Sin(Thigh - Bend) - FVector::UpVector * FMath::Cos(Thigh - Bend)) * ShinLength + Splay * 0.5f;
		// How far behind (negative) or ahead of the hip the foot is, as the sine of the leg's angle.
		const float Reach = FMath::Sin(Thigh - Bend * 0.5f) * Striding;
		AnkleLift[Side] = Reach < 0.f ? FMath::Min(10.f, -Reach * 16.f) : Reach * 4.f;
		FootPitch[Side] = Reach < 0.f ? -FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(AnkleLift[Side] / 17.f, 0.f, 0.7f))) : Reach * 45.f;
		if (Ankle[Side].Z - AnkleLift[Side] < Ankle[LowSide].Z - AnkleLift[LowSide])
		{
			LowSide = Side;
		}
	}
	// Whichever foot is lower stands on the ground. The hips ride on it only a little (the head rides
	// with them, and must stay within 3 cm of where it is when standing); the legs stretch for the
	// rest, so that foot's ankle lands 7 cm above FloorZ, plus its lift. In the air the legs hang.
	const float LowAnkle = float(Ankle[LowSide].Z);
	const float Drop = FMath::Clamp(FMath::Lerp((GroundZ + 7.f) - (LowAnkle - AnkleLift[LowSide]), 0.f, AirAmount), MinHipBobCm, MaxHipBobCm)
		// A leaning spine lowers the head; the hips come up by as much, so the lean costs it no height.
		+ (HeadZ - HipZ - 4.f) * (1.f - float(Up.Z));
	const FVector Rise(0.f, 0.f, Drop);
	const float LegDrop = FMath::Max(40.f, HipZ - LowAnkle);
	const float Stretch = 1.f + ((HipZ + Drop - (FloorZ + 7.f + AnkleLift[LowSide])) - LegDrop) * (1.f - AirAmount) / LegDrop;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Knee[Side].Z = Hip[Side].Z + (Knee[Side].Z - Hip[Side].Z) * Stretch;
		Ankle[Side].Z = Hip[Side].Z + (Ankle[Side].Z - Hip[Side].Z) * Stretch;
	}

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const EPart ThighPart = Side == 0 ? ThighL : ThighR, ShinPart = Side == 0 ? ShinL : ShinR, FootPart = Side == 0 ? FootL : FootR;
		Limb(ThighPart, Hip[Side] + Rise, Knee[Side] + Rise, 8.f);
		Limb(ShinPart, Knee[Side] + Rise, Ankle[Side] + Rise, 6.f);
		Ball(Side == 0 ? KneeL : KneeR, Knee[Side] + Rise, FVector(7.f));
		UStaticMeshComponent* Foot = Parts[FootPart];
		const FRotator FootRotation(FootPitch[Side], Forward.Rotation().Yaw, 0.f);
		Foot->SetRelativeLocationAndRotation(Ankle[Side] + Rise + FootRotation.RotateVector(FVector(6.f, 0.f, -3.f)), FootRotation);
		Foot->SetRelativeScale3D(FVector(27.f, 10.5f, 8.f) / 100.f);
	}

	// The shoulders turn the left side towards the target while the rifle is shouldered, and
	// square up for the sprint carry.
	// Working a crew station's chain (replicated to everyone): the rifle comes down as in the sprint
	// carry, held in the left hand, and the right hand hauls on the chain.
	StationAmount = FMath::FInterpTo(StationAmount, Character->IsUsingStation() && !bIsDead ? 1.f : 0.f, DeltaTime, 9.f);
	const float Carry = FMath::Max(SprintAmount, StationAmount) * (1.f - DeadAmount);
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
	const FQuat RifleRotation = FQuat::Slerp(FQuat::Slerp(Shouldered.Quaternion(), Carried.Quaternion(), Carry), Dropped.Quaternion(), DeadAmount);
	const FVector RifleAt = FMath::Lerp(FMath::Lerp(ShoulderedAt, CarriedAt, Carry), DroppedAt, DeadAmount) + FVector(0.f, 0.f, FMath::Sin(StridePhase * 2.f) * 1.2f * MoveAmount);
	RiflePivot->SetRelativeLocationAndRotation(RifleAt, RifleRotation);

	// Arms: hands on the handguard and the grip, elbows down and out.
	FVector HandTarget[2] = { RifleAt + RifleRotation.RotateVector(FVector(16.f, -1.f, -3.5f)), RifleAt + RifleRotation.RotateVector(FVector(-7.5f, 0.f, -6.5f)) };
	if (StationAmount > 0.f)
	{
		// Two pulls a second towards the chain being worked (straight ahead if it is not known here):
		// the hand reaches out and up the chain to head height, then draws it down to belly height.
		// Both ends stay inside the 60 cm arm, so the elbow neither locks nor folds right up. The phase
		// is this machine's own: it only has to look like hauling.
		const float Reach = 0.5f + 0.5f * FMath::Sin(static_cast<float>(GetWorld()->GetTimeSeconds()) * 2.f * UE_PI * 2.f);
		FVector Towards(1.f, 0.1f, 0.f);
		if (const ASGCrewStation* Station = ASGCrewStation::FindInReach(Character))
		{
			const FVector Chain = GetComponentTransform().InverseTransformPosition(Station->GetNearestChain(Character->GetActorLocation()));
			// Never behind the back: a holder looking over their shoulder reaches out to the side.
			Towards = FVector(FMath::Max(Chain.X - Shoulder[1].X, 8.f), Chain.Y - Shoulder[1].Y, 0.f).GetSafeNormal2D();
		}
		const FVector OnChain = Shoulder[1] + Towards * FMath::Lerp(34.f, 52.f, Reach) + FVector(0.f, 0.f, FMath::Lerp(-30.f, 22.f, Reach));
		HandTarget[1] = FMath::Lerp(HandTarget[1], OnChain, StationAmount * (1.f - DeadAmount));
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
