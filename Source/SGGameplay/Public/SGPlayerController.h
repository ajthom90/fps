#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "SGPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Player controller. Builds its Enhanced Input actions in code (no input assets yet) from the
 * player's key bindings, picks the client HUD class from config so gameplay never depends on
 * SGUI, and hosts the scripted test bots used for netcode verification (sg.Bot.*, non-shipping
 * builds only).
 */
UCLASS(Config = Game)
class SGGAMEPLAY_API ASGPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASGPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void ClientSetHUD_Implementation(TSubclassOf<AHUD> NewHUDClass) override;

	/**
	 * Test only (does nothing in shipping builds): on the server, moves this player's pawn to X, Y
	 * (metres) with its feet at Z, facing Yaw. A scripted client runs it through ServerExec, since a
	 * client cannot move its own pawn (Tools/demo/README.md, `tp`).
	 */
	UFUNCTION(Exec)
	void SGDebugTeleport(float X, float Y, float Z, float Yaw);

	/** The player pressed the menu key (Escape, or Start on a gamepad). The menu lives in SGUI, which listens here. */
	FSimpleMulticastDelegate OnMenuRequested;

	/** Lets go of everything held (fire, sprint, aim, move keys): input stops reaching the game while a menu is open. */
	void ReleaseHeldInput();

protected:
	/** HUD class to spawn on clients, e.g. /Script/SGUI.SGHUD. Resolved locally; the server never loads it. */
	UPROPERTY(Config)
	FSoftClassPath ClientHUDClass;

private:
	void BuildInput();
	/** Fills the mapping context from the player's key bindings (SGKeyBindings). */
	void MapKeys();
	void OnKeyBindingsChanged();
	void OnMenu();
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookMouse(const FInputActionValue& Value);
	void OnSensitivityDown();
	void OnSensitivityUp();
	void StepMouseSensitivity(float Factor);
	void OnJump();
	void OnSprintStart();
	void OnSprintStop();
	void OnFireStart();
	void OnFireStop();
	void OnAimStart();
	void OnAimStop();
	void OnReload();
	void OnInteractStart();
	void OnInteractStop();
	void TickTestBots(float DeltaTime);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookMouseAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SensitivityDownAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SensitivityUpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MenuAction;

	FDelegateHandle KeyBindingsChangedHandle;

	double BotStrafeTimer = 0.0;
	float BotStrafeDirection = 1.f;
	double BotNextReportTime = 0.0;
	double BotNextScreenshotTime = 5.0;
	bool bBotFiring = false;
	double BotFireStartTime = 0.0;
};
