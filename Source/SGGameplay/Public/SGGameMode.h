#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SGGameMode.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FSGOnPawnKilled, AActor* /*Victim*/, AController* /*Killer*/);

/** Base server-authoritative game mode. Modes (Skirmish, Relay, Groundstrike...) derive from this. */
UCLASS(Config = Game)
class SGGAMEPLAY_API ASGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASGGameMode();

	/** Total lag-compensation rewind allowed (latency + interpolation), DESIGN.md 3.3. */
	float GetMaxRewindSeconds() const { return MaxRewindSeconds; }

	/** Server: a character died, while it still has its controller. Killer is null for deaths nobody caused. */
	FSGOnPawnKilled OnPawnKilled;

	/** True on the front end: the default map opened with ?frontend, where the main menu shows and nobody spawns. */
	bool IsFrontEnd() const { return bFrontEnd; }

	/** True when the world is the project's default map, the only map the front end runs on. */
	static bool IsDefaultMap(const UWorld* World);

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void SetPlayerDefaults(APawn* PlayerPawn) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

protected:
	/** 0.2 s casual; ranked modes set 0.15 s. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Netcode")
	float MaxRewindSeconds = 0.2f;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Rules")
	float RespawnDelaySeconds = 3.f;

private:
	/** Join-order slot per player; graybox spawning gives each player its own start. */
	TMap<TWeakObjectPtr<AController>, int32> SpawnSlots;
	int32 NextSpawnSlot = 0;
	bool bFrontEnd = false;

	void HandlePawnDeath(AActor* Victim, AController* Killer);
	void Respawn(TWeakObjectPtr<AController> Controller);
};
