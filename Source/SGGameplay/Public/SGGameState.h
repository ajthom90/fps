#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "SGGameState.generated.h"

/**
 * Game state. Only changes how a client follows the server clock (GetServerWorldTimeSeconds), which
 * the crew stations and the Shift use to time doors, holds and lockouts.
 */
UCLASS()
class SGGAMEPLAY_API ASGGameState : public AGameStateBase
{
	GENERATED_BODY()

protected:
	virtual void OnRep_ReplicatedWorldTimeSecondsDouble() override;
};
