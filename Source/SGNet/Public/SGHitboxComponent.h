#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SGHitboxComponent.generated.h"

UENUM()
enum class ESGHitboxShape : uint8
{
	Sphere,
	/** Capsule along the component's local Z axis. HalfHeight includes the end caps, as in UCapsuleComponent. */
	Capsule
};

/**
 * One damageable volume on an actor. Hitboxes are not physics bodies: the server records their
 * transforms every tick for lag compensation and tests shots against them analytically, and the
 * shooting client runs the same test against what it renders.
 */
UCLASS(ClassGroup = (Stormglass), meta = (BlueprintSpawnableComponent))
class SGNET_API USGHitboxComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	USGHitboxComponent();

	UPROPERTY(EditAnywhere, Category = "Hitbox")
	ESGHitboxShape Shape = ESGHitboxShape::Capsule;

	UPROPERTY(EditAnywhere, Category = "Hitbox", meta = (ClampMin = "1"))
	float Radius = 30.f;

	UPROPERTY(EditAnywhere, Category = "Hitbox", meta = (ClampMin = "1", EditCondition = "Shape == ESGHitboxShape::Capsule"))
	float HalfHeight = 70.f;

	/** Damage multiplier for hits on this volume (e.g. 2.0 for the head). */
	UPROPERTY(EditAnywhere, Category = "Hitbox")
	float DamageMultiplier = 1.f;

	/** Ray test against this hitbox placed at an arbitrary world transform (current or rewound). */
	bool RayTestAt(const FTransform& WorldTransform, const FVector& Origin, const FVector& Direction, double MaxDistance, double& OutDistance) const;

	/** Ray test against the hitbox where it is right now. */
	bool RayTest(const FVector& Origin, const FVector& Direction, double MaxDistance, double& OutDistance) const
	{
		return RayTestAt(GetComponentTransform(), Origin, Direction, MaxDistance, OutDistance);
	}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
