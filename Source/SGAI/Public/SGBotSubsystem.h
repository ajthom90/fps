#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SGBotSubsystem.generated.h"

class ACameraActor;
class AHUD;
class UCanvas;
class APlayerStart;
class ASGBotController;
class ASGCharacter;

DECLARE_LOG_CATEGORY_EXTERN(LogSGBots, Log, All);

/**
 * Adds and removes bots on a server, listen server or standalone game (docs/BOTS.md).
 *
 *   sg.Bots.Add [count] [profile] [team]   add bots (defaults: 1, sg.Bots.Profile, team 1)
 *   sg.Bots.Remove [count|all]             remove the newest bots
 *   sg.Bots.Stats                          log one BOTSTATS line per bot
 *   sg.Bots.Watch [index|off]              follow a bot with a chase camera (listen host or standalone)
 *   sg.Bots.Count / sg.Bots.Teams          bots to add when a map starts, and how many teams to split them over
 *
 * Bots on one team do not fight each other; human players are team 0. Team 255 is free-for-all.
 * Until game modes have teams, a bot team's side of the map is its team number's parity: odd teams
 * use the odd-numbered starts (East on Tidewall), even teams the even ones.
 */
UCLASS()
class SGAI_API USGBotSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Server: adds bots. Returns how many were added. */
	int32 AddBots(int32 Count, const FString& Profile, uint8 Team);
	/** Server: removes the newest Count bots (all of them when negative). */
	void RemoveBots(int32 Count);
	int32 GetBotCount() const;
	void LogStats() const;
	/** Follows bot Index with a chase camera on the local player's screen; negative returns the view. */
	void Watch(int32 Index);

	/** Places bots walk between when they have nothing better to do: the map's named places, or random navmesh points on a map that names none. */
	void GetRoamPoints(TArray<FVector>& OutPoints) const;

	/** Picks the start spot for a bot's next life: on its team's side, as far from its enemies as that side allows. */
	void ChooseStart(ASGBotController* Bot) const;

	/**
	 * With more bots than starts on a side, two can be given the same start. Moves a just-spawned
	 * pawn that is standing in someone else to clear floor a step or two away.
	 */
	void MoveClearOfOthers(ASGCharacter* Pawn) const;

	static bool IsDebugEnabled();
	static bool IsLogEnabled();
	/** sg.Bots.Log 2: also one BOTAIM line per burst (shots, climb, how far off the aim ended). */
	static bool IsBurstLogEnabled();
	/** sg.Bots.IgnoreHumans: bots treat human players as friends (for watching bots fight each other). */
	static bool IgnoresHumans();

private:
	void AddStartupBots();
	void TickWatch();
	void HandlePawnKilled(AActor* Victim, AController* Killer);
	/** sg.Bots.Debug: each bot's one-line description over its head, on the HUD's own canvas. */
	void DrawLabels(AHUD* HUD, UCanvas* DebugCanvas);

	FDelegateHandle HudHandle;
	/** The map's named places, read once: they do not change while the map is up. */
	mutable TArray<FVector> NamedPoints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASGBotController>> Bots;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> WatchCamera;

	int32 WatchIndex = INDEX_NONE;
	/** When Watch was last asked for, and whether the "no such bot" warning has been given since. */
	double WatchSince = 0.0;
	bool bWarnedNoWatchedBot = false;
	double NextStatsTime = 0.0;
	bool bWarnedNoNavigation = false;
	FTimerHandle StartupTimer;
};
