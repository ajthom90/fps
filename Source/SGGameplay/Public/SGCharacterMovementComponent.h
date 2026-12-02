#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SGCharacterMovementComponent.generated.h"

/** Movement tuning, loaded from Content/Data/Tuning/Movement/Default.json. Units are cm and seconds. */
USTRUCT()
struct FSGMovementTuning
{
	GENERATED_BODY()

	UPROPERTY() float WalkSpeed = 450.f;
	UPROPERTY() float SprintSpeed = 680.f;
	/** Top speed while aiming down sights. */
	UPROPERTY() float AimSpeed = 270.f;
	/** Sprint only applies while moving within this many degrees of the view direction. */
	UPROPERTY() float SprintMaxAngleDegrees = 50.f;
	UPROPERTY() float MaxAcceleration = 3000.f;
	UPROPERTY() float BrakingDecelerationWalking = 2400.f;
	UPROPERTY() float GroundFriction = 8.f;
	UPROPERTY() float JumpZVelocity = 520.f;
	UPROPERTY() float AirControl = 0.35f;
	UPROPERTY() float GravityScale = 1.2f;
};

/**
 * Character Movement with Stormglass moves. Every move that changes speed is a predicted move:
 * the input travels in the saved move's flags, so client and server simulate it identically and the
 * server's corrections stay rare (DESIGN.md 3.3). Sprint is the first; slide, mantle, lean and
 * vault-kick follow the same pattern.
 */
UCLASS()
class SGGAMEPLAY_API USGCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	USGCharacterMovementComponent();

	void SetWantsToSprint(bool bWants) { bWantsToSprint = bWants; }
	bool WantsToSprint() const { return bWantsToSprint; }
	bool IsSprinting() const;

	/** Aiming down sights slows the player, so it is a predicted move like sprint. */
	void SetWantsToAim(bool bWants) { bWantsToAim = bWants; }
	bool WantsToAim() const { return bWantsToAim; }

	/** Server corrections this client has received since it spawned (prediction health check). */
	int32 GetCorrectionCount() const { return CorrectionCount; }

	const FSGMovementTuning& GetTuning() const { return Tuning; }

	virtual void InitializeComponent() override;
	virtual float GetMaxSpeed() const override;

	/** Water depth (cm) where the character stands, from the map's blockout; 0 when dry. */
	float GetWaterDepth() const;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;

	using Super::OnClientCorrectionReceived;
	virtual void OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity,
		FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition,
		uint8 ServerMovementMode, FVector ServerGravityDirection) override;

private:
	bool bWantsToSprint = false;
	bool bWantsToAim = false;
	int32 CorrectionCount = 0;
	FSGMovementTuning Tuning;
};

class FSGSavedMove : public FSavedMove_Character
{
public:
	using Super = FSavedMove_Character;

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* Character) override;

	bool bSavedWantsToSprint = false;
	bool bSavedWantsToAim = false;
};

class FSGNetworkPredictionData_Client : public FNetworkPredictionData_Client_Character
{
public:
	explicit FSGNetworkPredictionData_Client(const UCharacterMovementComponent& ClientMovement)
		: FNetworkPredictionData_Client_Character(ClientMovement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FSGSavedMove()); }
};
