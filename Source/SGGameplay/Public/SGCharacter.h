#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SGCharacter.generated.h"

class UCameraComponent;
class USGCharacterMovementComponent;
class USGFigureComponent;
class USGHealthComponent;
class USGHitboxComponent;
class USGHitscanWeaponComponent;
class USGSnapshotInterpolationComponent;
class USGWeaponViewComponent;
class UStaticMeshComponent;

/**
 * Graybox player character. The local player's own movement is predicted by Character Movement;
 * remote players are drawn by snapshot interpolation at a known delay so the server can rewind
 * to exactly what a shooter saw.
 */
UCLASS()
class SGGAMEPLAY_API ASGCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASGCharacter(const FObjectInitializer& ObjectInitializer);

	USGCharacterMovementComponent* GetSGMovement() const;
	USGHealthComponent* GetHealth() const { return Health; }
	USGHitscanWeaponComponent* GetWeapon() const { return Weapon; }
	USGSnapshotInterpolationComponent* GetInterpolation() const { return Interpolation; }
	bool IsDead() const { return bIsDead; }

	// Input (owning client)
	void Move(const FVector2D& Value);
	void Look(const FVector2D& Value);
	void SetSprinting(bool bSprint);
	void SetAiming(bool bAim);
	/** The sprint key is down. Whether the character sprints is decided by the weapon (firing and aiming end a sprint). */
	bool IsSprintHeld() const { return bSprintHeld; }

	/** The interact input (owning client): held to work a crew station's chain (ASGCrewStation). */
	void SetInteractHeld(bool bHeld);
	/** Owning client and server: the interact input is down. */
	bool IsInteractHeld() const { return bInteractHeld; }
	/** Working a crew station: the weapon is lowered and cannot fire, aim, reload or sprint. On the owning client this is predicted. */
	bool IsUsingStation() const { return bUsingStation || bPredictUsingStation; }
	/** Server, called by the station when a hold starts and ends. */
	void SetUsingStation(bool bUsing);

	/** Server: kill effects; the game mode handles respawn. */
	void HandleDeath();

	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override;
	virtual void PostNetReceiveLocationAndRotation() override;
	virtual void PostRepNotifies() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GunMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGHitboxComponent> BodyHitbox;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGHitboxComponent> HeadHitbox;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGHitscanWeaponComponent> Weapon;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGSnapshotInterpolationComponent> Interpolation;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGWeaponViewComponent> WeaponView;

	/** The visible body, posed in code. BodyMesh and HeadMesh remain as hidden references for the hitbox volumes. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USGFigureComponent> Figure;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FirstPersonRifle;

	/** Server frame the replicated state was captured on; sent with every update. */
	UPROPERTY(ReplicatedUsing = OnRep_ServerFrame)
	int32 ServerFrame = INDEX_NONE;

	UPROPERTY(ReplicatedUsing = OnRep_IsDead)
	bool bIsDead = false;

	UFUNCTION()
	void OnRep_ServerFrame();

	UFUNCTION()
	void OnRep_IsDead();

	/** Server-confirmed: this character is holding a crew station's chain. */
	UPROPERTY(Replicated)
	bool bUsingStation = false;

	UFUNCTION(Server, Reliable)
	void ServerSetInteractHeld(bool bHeld);

private:
	bool UsesSnapshotInterpolation() const;
	void ApplyDeadState();

	bool bSnapshotInterpolation = false;
	bool bSprintHeld = false;
	bool bInteractHeld = false;
	/** Owning client: lower the weapon at once on a hold the server should accept, until it confirms or 0.5 s pass. */
	bool bPredictUsingStation = false;
	bool bWasUsingStation = false;
	double PredictUsingStationTime = 0.0;

	/** Colours the figure and, for the owning player, builds the first-person rifle. Safe to call again. */
	void RefreshLocalLook();
};
