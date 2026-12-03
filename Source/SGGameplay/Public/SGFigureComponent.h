#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SGFigureComponent.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * A stand-in human figure built from primitive shapes and posed in code every frame: legs that
 * step at a person's cadence for the speed, each planted foot held still on the floor, arms holding
 * a rifle that follows the aim, a lean into a sprint, a hand on the chain at a crew station, and a
 * fall on death. It replaces the cylinder-and-sphere graybox player until real
 * character models and animation exist (those are licensed or commissioned art; see docs/ART.md).
 *
 * Cosmetic only, and never built on a dedicated server. The hitboxes are separate components on
 * the character, unchanged: the figure is sized to stay inside them (the rifle and elbows aside).
 */
UCLASS(ClassGroup = (Stormglass))
class SGGAMEPLAY_API USGFigureComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	USGFigureComponent();

	/** Uniform colour: fatigues are fixed, the vest and helmet take this colour. */
	void SetAccentColor(const FLinearColor& Color);
	void SetDead(bool bDead);

	/** Centre of the drawn head relative to the capsule's centre, in the character's space (cm). For checking it against the head hitbox. */
	FVector GetHeadOffset() const;

	/**
	 * For checking the stride: whether a foot (0 left, 1 right) is planted, and where the toe end of its drawn sole is
	 * in world space (cm). A planted foot's toe should not move from one frame to the next.
	 */
	bool GetFootPlanted(int32 Side, FVector& OutToe) const;

	/**
	 * Builds a rifle from primitive shapes under Parent, in the parent's space: X forward, the
	 * receiver centred on the origin, the muzzle 44 cm ahead. With bFirstPerson it is drawn only for
	 * the owner, casts no shadow, and gets two forearms reaching in from below the view.
	 */
	static void BuildRifle(AActor* Owner, USceneComponent* Parent, bool bFirstPerson, TArray<TObjectPtr<UStaticMeshComponent>>& OutParts);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	enum EPart : int32
	{
		Pelvis, Torso, Vest, Neck, Head, Helmet,
		ThighL, ShinL, FootL, ThighR, ShinR, FootR,
		UpperArmL, ForearmL, HandL, UpperArmR, ForearmR, HandR,
		ShoulderL, ShoulderR, ElbowL, ElbowR, KneeL, KneeR,
		PartCount
	};

	UStaticMeshComponent* AddPart(const TCHAR* MeshPath, const FLinearColor& Color);
	/** Places a cylinder part as a limb from A to B (figure space), Radius cm thick. */
	void Limb(EPart Part, const FVector& A, const FVector& B, float Radius);
	void Ball(EPart Part, const FVector& Center, const FVector& Radii, const FRotator& Rotation = FRotator::ZeroRotator);
	void Pose(float DeltaTime);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RifleParts;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> RiflePivot;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> AccentMaterials;

	FLinearColor AccentColor = FLinearColor(0.85f, 0.25f, 0.05f);
	FVector LastLocation = FVector::ZeroVector;
	FVector SmoothedVelocity = FVector::ZeroVector;
	bool bHasLastLocation = false;
	/** One leg's place in the stride. */
	struct FLeg
	{
		/** On the ground: the toe stays at PlantWorld (world space; only X and Y are used) and the foot keeps the world yaw it landed with. */
		bool bPlanted = false;
		/** This stance was given up early (the foot was left behind): do not plant again until the next one. */
		bool bStanceSpent = false;
		FVector PlantWorld = FVector::ZeroVector;
		float PlantYaw = 0.f;
		/** Where the swing starts from, in figure space: the toe, the heel's lift (degrees) and the foot's yaw at lift-off. */
		FVector2D ReleaseToe = FVector2D::ZeroVector;
		float ReleaseHeelUp = 0.f;
		float ReleaseYaw = 0.f;
	};
	FLeg Legs[2];
	/** 0 to 1 over two steps (left, then right). */
	float StrideCycle = 0.f;
	/** 0 standing, 1 striding. */
	float GaitAmount = 0.f;
	/** 0 to 1: hauling a crew station's chain (ASGCharacter::IsUsingStation). */
	float StationAmount = 0.f;
	FVector StationChain = FVector::ZeroVector;
	bool bHasStationChain = false;
	float MoveAmount = 0.f;
	float SprintAmount = 0.f;
	float AirAmount = 0.f;
	float AimPitch = 0.f;
	float DeadAmount = 0.f;
	/** Height of the floor under the figure, in figure space (the capsule's bottom is at -88). */
	float FloorZ = -90.f;
	bool bIsDead = false;
};
