#include "SGGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameMapsSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "SGBotProvider.h"
#include "SGCharacter.h"
#include "SGGameState.h"
#include "SGHealthComponent.h"
#include "SGPlayerController.h"
#include "SGTypes.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGGameMode, Log, All);

ASGGameMode::ASGGameMode()
{
	DefaultPawnClass = ASGCharacter::StaticClass();
	PlayerControllerClass = ASGPlayerController::StaticClass();
	GameStateClass = ASGGameState::StaticClass();
	// The HUD is chosen on the client (ASGPlayerController::ClientHUDClass).
	HUDClass = nullptr;
}

void ASGGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Config/DefaultEngine.ini adds ?frontend when the game starts without a map or an address, and
	// the engine adds it again when it falls back to the default map after a failed or lost connection.
	// A server started without a map gets the option too and must still run a game.
	// Only on the default map: URL options can ride along on a relative travel to a real map.
	bFrontEnd = GetNetMode() == NM_Standalone && UGameplayStatics::HasOption(Options, TEXT("frontend")) && IsDefaultMap(GetWorld());
	UE_LOG(LogSGGameMode, Log, TEXT("InitGame map=%s frontend=%d"), *MapName, bFrontEnd ? 1 : 0);
}

bool ASGGameMode::IsDefaultMap(const UWorld* World)
{
	if (!World)
	{
		return false;
	}
	const FString DefaultMap = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
	return UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == DefaultMap;
}

void ASGGameMode::RestartPlayer(AController* NewPlayer)
{
	// Nobody plays on the front end: the main menu (SGUI) covers the screen.
	if (!bFrontEnd)
	{
		Super::RestartPlayer(NewPlayer);
	}
}

void ASGGameMode::SetPlayerDefaults(APawn* PlayerPawn)
{
	Super::SetPlayerDefaults(PlayerPawn);
	if (ASGCharacter* Character = Cast<ASGCharacter>(PlayerPawn))
	{
		Character->GetHealth()->OnDeath.AddUObject(this, &ASGGameMode::HandlePawnDeath);
	}
}

void ASGGameMode::HandlePawnDeath(AActor* Victim, AController* Killer)
{
	ASGCharacter* Character = Cast<ASGCharacter>(Victim);
	if (!Character)
	{
		return;
	}
	UE_LOG(LogSGGameMode, Log, TEXT("KILL victim=%s killer=%s"), *GetNameSafe(Victim), Killer ? *GetNameSafe(Killer->GetPawn()) : TEXT("none"));
	OnPawnKilled.Broadcast(Victim, Killer);
	Character->HandleDeath();

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &ASGGameMode::Respawn, TWeakObjectPtr<AController>(Character->GetController())), RespawnDelaySeconds, false);
}

void ASGGameMode::Respawn(TWeakObjectPtr<AController> Controller)
{
	if (!Controller.IsValid())
	{
		return;
	}
	if (APawn* Old = Controller->GetPawn())
	{
		Controller->UnPossess();
		Old->Destroy();
	}
	if (ISGBotProvider* Bots = ISGBotProvider::Get())
	{
		// A bot picks its start now, from where everyone is at this moment.
		Bots->PrepareRespawn(Controller.Get());
	}
	RestartPlayer(Controller.Get());
}

AActor* ASGGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Graybox rule, deterministic for tests: each player always uses the start for its join order
	// (Start00 for the first, Start01 for the second...). Real modes will pick safe spawns.
	// Tagged starts (e.g. the test range's) win over untagged ones the map may already contain.
	TArray<APlayerStart*> Starts;
	TArray<APlayerStart*> Untagged;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		(It->PlayerStartTag.IsNone() ? Untagged : Starts).Add(*It);
	}
	if (Starts.IsEmpty())
	{
		Starts = MoveTemp(Untagged);
	}
	if (Starts.IsEmpty())
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}
	Starts.Sort([](const APlayerStart& A, const APlayerStart& B) { return A.PlayerStartTag.LexicalLess(B.PlayerStartTag); });
	// First call for a player (during login) assigns its slot.
	const int32 Slot = Player ? SpawnSlots.FindOrAdd(Player, NextSpawnSlot) : 0;
	if (Player && Slot == NextSpawnSlot)
	{
		++NextSpawnSlot;
	}
	return Starts[Slot % Starts.Num()];
}
