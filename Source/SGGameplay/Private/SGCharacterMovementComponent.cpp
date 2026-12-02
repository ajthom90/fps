#include "SGCharacterMovementComponent.h"

#include "EngineLogs.h"
#include "GameFramework/Character.h"
#include "SGBlockoutSubsystem.h"
#include "SGTuning.h"

USGCharacterMovementComponent::USGCharacterMovementComponent()
{
	bWantsInitializeComponent = true;
	NavAgentProps.bCanCrouch = true;
	bCanWalkOffLedgesWhenCrouching = true;
}

void USGCharacterMovementComponent::InitializeComponent()
{
	Super::InitializeComponent();

	// Server and clients load the same file, so predicted and authoritative moves agree.
	SGTuning::Load(TEXT("Movement/Default.json"), Tuning);
	MaxWalkSpeed = Tuning.WalkSpeed;
	MaxAcceleration = Tuning.MaxAcceleration;
	BrakingDecelerationWalking = Tuning.BrakingDecelerationWalking;
	GroundFriction = Tuning.GroundFriction;
	JumpZVelocity = Tuning.JumpZVelocity;
	AirControl = Tuning.AirControl;
	GravityScale = Tuning.GravityScale;
}

bool USGCharacterMovementComponent::IsSprinting() const
{
	if (!bWantsToSprint || bWantsToAim || !IsMovingOnGround() || !CharacterOwner)
	{
		return false;
	}
	// Uses acceleration (input) rather than velocity, which is identical on client and server.
	const FVector Input = GetCurrentAcceleration().GetSafeNormal2D();
	if (Input.IsNearlyZero())
	{
		return false;
	}
	const FVector Facing = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	return FVector::DotProduct(Input, Facing) >= FMath::Cos(FMath::DegreesToRadians(Tuning.SprintMaxAngleDegrees));
}

float USGCharacterMovementComponent::GetMaxSpeed() const
{
	// Wading (docs/maps/TIDEWALL.md 6.3): no sprint in water over 0.5 m; 4 m/s to 0.9 m, 3 m/s deeper.
	// The depth comes from the Shift clock, so client prediction and the server agree.
	const float WaterDepth = GetWaterDepth();
	if (MovementMode == MOVE_Walking && WaterDepth > 50.f)
	{
		return FMath::Min(Super::GetMaxSpeed(), WaterDepth > 90.f ? 300.f : 400.f);
	}
	if (MovementMode == MOVE_Walking && !IsCrouching() && IsSprinting())
	{
		return Tuning.SprintSpeed;
	}
	if (MovementMode == MOVE_Walking && bWantsToAim)
	{
		return FMath::Min(Super::GetMaxSpeed(), Tuning.AimSpeed);
	}
	return Super::GetMaxSpeed();
}

float USGCharacterMovementComponent::GetWaterDepth() const
{
	const UWorld* World = GetWorld();
	const USGBlockoutSubsystem* Blockout = World ? World->GetSubsystem<USGBlockoutSubsystem>() : nullptr;
	if (!Blockout || !UpdatedComponent || !CharacterOwner)
	{
		return 0.f;
	}
	const FVector Feet = UpdatedComponent->GetComponentLocation() - FVector(0, 0, CharacterOwner->GetSimpleCollisionHalfHeight());
	return Blockout->GetWaterDepthAt(Feet);
}

void USGCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToAim = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

FNetworkPredictionData_Client* USGCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		USGCharacterMovementComponent* MutableThis = const_cast<USGCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FSGNetworkPredictionData_Client(*this);
	}
	return ClientPredictionData;
}

void USGCharacterMovementComponent::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity,
	FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition,
	uint8 ServerMovementMode, FVector ServerGravityDirection)
{
	++CorrectionCount;
	UE_LOG(LogNetPlayerMovement, Verbose, TEXT("Correction %d: server %s client %s"), CorrectionCount, *NewLocation.ToCompactString(), *UpdatedComponent->GetComponentLocation().ToCompactString());
	Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewMovementBaseInterfaceData, NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);
}

bool USGCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	// Replaying saved moves overwrites the custom flags through PrepMoveFor; the engine restores
	// jump and crouch afterwards but not custom flags, so restore the live input here.
	const bool bRealWantsToSprint = bWantsToSprint;
	const bool bRealWantsToAim = bWantsToAim;
	const bool bResult = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsToSprint = bRealWantsToSprint;
	bWantsToAim = bRealWantsToAim;
	return bResult;
}

// ---- Saved move ----

void FSGSavedMove::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = false;
	bSavedWantsToAim = false;
}

uint8 FSGSavedMove::GetCompressedFlags() const
{
	uint8 Flags = Super::GetCompressedFlags();
	if (bSavedWantsToSprint)
	{
		Flags |= FLAG_Custom_0;
	}
	if (bSavedWantsToAim)
	{
		Flags |= FLAG_Custom_1;
	}
	return Flags;
}

bool FSGSavedMove::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSGSavedMove* Other = static_cast<const FSGSavedMove*>(NewMove.Get());
	if (bSavedWantsToSprint != Other->bSavedWantsToSprint || bSavedWantsToAim != Other->bSavedWantsToAim)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSGSavedMove::SetMoveFor(ACharacter* Character, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
	if (const USGCharacterMovementComponent* Movement = Cast<USGCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		bSavedWantsToSprint = Movement->WantsToSprint();
		bSavedWantsToAim = Movement->WantsToAim();
	}
}

void FSGSavedMove::PrepMoveFor(ACharacter* Character)
{
	Super::PrepMoveFor(Character);
	if (USGCharacterMovementComponent* Movement = Cast<USGCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		Movement->SetWantsToSprint(bSavedWantsToSprint);
		Movement->SetWantsToAim(bSavedWantsToAim);
	}
}
