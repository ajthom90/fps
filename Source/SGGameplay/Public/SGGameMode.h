#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SGGameMode.generated.h"

/** Base server-authoritative game mode. Modes (Skirmish, Uplink, Stormfront...) derive from this. */
UCLASS()
class SGGAMEPLAY_API ASGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASGGameMode();
};
