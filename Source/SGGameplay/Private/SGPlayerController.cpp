#include "SGPlayerController.h"

#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGDebugScript.h"
#include "SGHitscanWeaponComponent.h"
#include "SGKeyBindings.h"
#include "SGNetTimeline.h"
#include "SGSnapshotInterpolationComponent.h"
#include "SGUserSettings.h"
#include "SGVideoDefaults.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGBot, Log, All);

#if !UE_BUILD_SHIPPING
namespace SGBotCVars
{
	static int32 Strafe = 0;
	static FAutoConsoleVariableRef CVarStrafe(TEXT("sg.Bot.Strafe"), Strafe, TEXT("Test bot: strafe left and right continuously (1 walk, 2 sprint)."));
	static float StrafePeriod = 0.8f;
	static FAutoConsoleVariableRef CVarStrafePeriod(TEXT("sg.Bot.StrafePeriod"), StrafePeriod, TEXT("Seconds per strafe direction."));
	static int32 Fire = 0;
	static FAutoConsoleVariableRef CVarFire(TEXT("sg.Bot.Fire"), Fire, TEXT("Test bot: aim at the nearest drawn enemy's body and hold fire."));
	static int32 Aim = 0;
	static FAutoConsoleVariableRef CVarAim(TEXT("sg.Bot.Aim"), Aim, TEXT("Test bot: aim down sights (1 hold, 2 raise and lower every 1.3 s, so the aim move flag changes mid-strafe)."));
	static float ScreenshotInterval = 0.f;
	static FAutoConsoleVariableRef CVarScreenshot(TEXT("sg.Debug.ScreenshotInterval"), ScreenshotInterval, TEXT("Save a screenshot every N seconds (0 = off). For unattended test runs."));
	static float ReportInterval = 5.f;
	static FAutoConsoleVariableRef CVarReport(TEXT("sg.Bot.ReportInterval"), ReportInterval, TEXT("Seconds between client stat reports in the log (0 = off)."));
}
#endif

namespace
{
	FVector2D ApplyInvertY(const FVector2D& Look)
	{
		return SGUserSettings::IsOn(ESGSetting::InvertY) ? FVector2D(Look.X, -Look.Y) : Look;
	}
}

ASGPlayerController::ASGPlayerController()
{
}

void ASGPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalPlayerController())
	{
		SGUserSettings::Load();
		// Normally done already when the engine came up (SGVideoDefaults::NoteStartup); this only covers a start that skipped it.
		SGVideoDefaults::EnsureFirstRun();
		BuildInput();
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
		KeyBindingsChangedHandle = SGKeyBindings::OnChanged().AddUObject(this, &ASGPlayerController::OnKeyBindingsChanged);
	}
}

void ASGPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SGKeyBindings::OnChanged().Remove(KeyBindingsChangedHandle);
	Super::EndPlay(EndPlayReason);
}

void ASGPlayerController::OnKeyBindingsChanged()
{
	MapKeys();
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->RequestRebuildControlMappings();
	}
}

void ASGPlayerController::BuildInput()
{
	if (MappingContext)
	{
		return;
	}

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	LookMouseAction = MakeAction(TEXT("IA_LookMouse"), EInputActionValueType::Axis2D);
	SensitivityDownAction = MakeAction(TEXT("IA_SensitivityDown"), EInputActionValueType::Boolean);
	SensitivityUpAction = MakeAction(TEXT("IA_SensitivityUp"), EInputActionValueType::Boolean);
	JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	SprintAction = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	FireAction = MakeAction(TEXT("IA_Fire"), EInputActionValueType::Boolean);
	AimAction = MakeAction(TEXT("IA_Aim"), EInputActionValueType::Boolean);
	ReloadAction = MakeAction(TEXT("IA_Reload"), EInputActionValueType::Boolean);
	InteractAction = MakeAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);

	MenuAction = MakeAction(TEXT("IA_Menu"), EInputActionValueType::Boolean);

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));
	MapKeys();
}

void ASGPlayerController::MapKeys()
{
	MappingContext->UnmapAll();

	// The four move keys go into one 2D vector: X = right, Y = forward.
	auto MapMoveKey = [this](ESGBindableAction Action, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(MoveAction, SGKeyBindings::GetKey(Action));
		if (bSwizzle)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		}
	};
	MapMoveKey(ESGBindableAction::MoveForward, true, false);
	MapMoveKey(ESGBindableAction::MoveBack, true, true);
	MapMoveKey(ESGBindableAction::MoveRight, false, false);
	MapMoveKey(ESGBindableAction::MoveLeft, false, true);
	MappingContext->MapKey(MoveAction, EKeys::Gamepad_Left2D);

	// Mouse up looks up. The mouse has its own action so only it takes the mouse sensitivity setting.
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(LookMouseAction, EKeys::Mouse2D);
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(this);
		Negate->bX = false;
		Negate->bZ = false;
		Mapping.Modifiers.Add(Negate);
	}
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(LookAction, EKeys::Gamepad_Right2D);
		UInputModifierScalar* Scale = NewObject<UInputModifierScalar>(this);
		Scale->Scalar = FVector(2.5, -2.5, 1.0);
		Mapping.Modifiers.Add(Scale);
	}

	MappingContext->MapKey(JumpAction, SGKeyBindings::GetKey(ESGBindableAction::Jump));
	MappingContext->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	MappingContext->MapKey(SprintAction, SGKeyBindings::GetKey(ESGBindableAction::Sprint));
	MappingContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	MappingContext->MapKey(FireAction, SGKeyBindings::GetKey(ESGBindableAction::Fire));
	MappingContext->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
	MappingContext->MapKey(AimAction, SGKeyBindings::GetKey(ESGBindableAction::Aim));
	MappingContext->MapKey(AimAction, EKeys::Gamepad_LeftTrigger);
	MappingContext->MapKey(ReloadAction, SGKeyBindings::GetKey(ESGBindableAction::Reload));
	MappingContext->MapKey(ReloadAction, EKeys::Gamepad_FaceButton_Left);
	// Held, not tapped: crew stations take a few seconds of holding (docs/maps/TIDEWALL.md 11.2).
	MappingContext->MapKey(InteractAction, SGKeyBindings::GetKey(ESGBindableAction::Interact));
	MappingContext->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Top);
	MappingContext->MapKey(MenuAction, EKeys::Escape);
	MappingContext->MapKey(MenuAction, EKeys::Gamepad_Special_Right);
	// The sensitivity step keys give way to a player who binds - or = to something else.
	if (!SGKeyBindings::IsKeyInUse(EKeys::Hyphen))
	{
		MappingContext->MapKey(SensitivityDownAction, EKeys::Hyphen);
	}
	if (!SGKeyBindings::IsKeyInUse(EKeys::Equals))
	{
		MappingContext->MapKey(SensitivityUpAction, EKeys::Equals);
	}
}

void ASGPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInput();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASGPlayerController::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASGPlayerController::OnLook);
	Input->BindAction(LookMouseAction, ETriggerEvent::Triggered, this, &ASGPlayerController::OnLookMouse);
	Input->BindAction(SensitivityDownAction, ETriggerEvent::Started, this, &ASGPlayerController::OnSensitivityDown);
	Input->BindAction(SensitivityUpAction, ETriggerEvent::Started, this, &ASGPlayerController::OnSensitivityUp);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ASGPlayerController::OnJump);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ASGPlayerController::OnSprintStart);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ASGPlayerController::OnSprintStop);
	Input->BindAction(FireAction, ETriggerEvent::Started, this, &ASGPlayerController::OnFireStart);
	Input->BindAction(FireAction, ETriggerEvent::Completed, this, &ASGPlayerController::OnFireStop);
	Input->BindAction(AimAction, ETriggerEvent::Started, this, &ASGPlayerController::OnAimStart);
	Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ASGPlayerController::OnAimStop);
	Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &ASGPlayerController::OnReload);
	Input->BindAction(MenuAction, ETriggerEvent::Started, this, &ASGPlayerController::OnMenu);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &ASGPlayerController::OnInteractStart);
	Input->BindAction(InteractAction, ETriggerEvent::Completed, this, &ASGPlayerController::OnInteractStop);
}

void ASGPlayerController::OnMove(const FInputActionValue& Value)
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->Move(Value.Get<FVector2D>());
	}
}

void ASGPlayerController::OnLook(const FInputActionValue& Value)
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->Look(ApplyInvertY(Value.Get<FVector2D>()));
	}
}

void ASGPlayerController::OnLookMouse(const FInputActionValue& Value)
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->Look(ApplyInvertY(Value.Get<FVector2D>()) * SGUserSettings::Get(ESGSetting::MouseSensitivity));
	}
}

void ASGPlayerController::OnMenu()
{
	OnMenuRequested.Broadcast();
}

void ASGPlayerController::ReleaseHeldInput()
{
	FlushPressedKeys();
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->GetWeapon()->StopFire();
		SGCharacter->SetSprinting(false);
		SGCharacter->SetAiming(false);
		SGCharacter->SetInteractHeld(false);
	}
}

void ASGPlayerController::OnSensitivityDown()
{
	StepMouseSensitivity(1.f / 1.25f);
}

void ASGPlayerController::OnSensitivityUp()
{
	StepMouseSensitivity(1.25f);
}

void ASGPlayerController::StepMouseSensitivity(float Factor)
{
	SGUserSettings::Set(ESGSetting::MouseSensitivity, SGUserSettings::Get(ESGSetting::MouseSensitivity) * Factor);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(reinterpret_cast<UPTRINT>(this)), 2.f, FColor::White,
			FString::Printf(TEXT("Mouse sensitivity %.2f"), SGUserSettings::Get(ESGSetting::MouseSensitivity)));
	}
}

void ASGPlayerController::OnJump()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->Jump();
	}
}

void ASGPlayerController::OnSprintStart()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->SetSprinting(true);
	}
}

void ASGPlayerController::OnSprintStop()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->SetSprinting(false);
	}
}

void ASGPlayerController::OnFireStart()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->GetWeapon()->StartFire();
	}
}

void ASGPlayerController::OnFireStop()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->GetWeapon()->StopFire();
	}
}

void ASGPlayerController::OnAimStart()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->SetAiming(true);
	}
}

void ASGPlayerController::OnAimStop()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->SetAiming(false);
	}
}

void ASGPlayerController::OnReload()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->GetWeapon()->RequestReload();
	}
}

void ASGPlayerController::OnInteractStart()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->SetInteractHeld(true);
	}
}

void ASGPlayerController::OnInteractStop()
{
	if (ASGCharacter* SGCharacter = GetPawn<ASGCharacter>())
	{
		SGCharacter->SetInteractHeld(false);
	}
}

void ASGPlayerController::ClientSetHUD_Implementation(TSubclassOf<AHUD> NewHUDClass)
{
	// The server's choice is ignored when a client HUD is configured: SGUI only exists on clients.
	if (UClass* LocalClass = ClientHUDClass.TryLoadClass<AHUD>())
	{
		NewHUDClass = LocalClass;
	}
	Super::ClientSetHUD_Implementation(NewHUDClass);
}

void ASGPlayerController::SGDebugTeleport(float X, float Y, float Z, float Yaw)
{
#if !UE_BUILD_SHIPPING
	ASGCharacter* Self = Cast<ASGCharacter>(GetPawn());
	if (HasAuthority() && Self)
	{
		Self->TeleportTo(FVector(X, Y, Z) * 100.f + FVector(0, 0, Self->GetSimpleCollisionHalfHeight()), FRotator(0, Yaw, 0), false, true);
		Self->GetCharacterMovement()->StopMovementImmediately();
	}
#endif
}

void ASGPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	TickTestBots(DeltaTime);
	SGDebugScript::Tick(this, DeltaTime);
}

void ASGPlayerController::TickTestBots(float DeltaTime)
{
#if !UE_BUILD_SHIPPING
	ASGCharacter* Self = GetPawn<ASGCharacter>();
	if (!IsLocalPlayerController() || !Self || Self->IsDead())
	{
		return;
	}

	if (SGBotCVars::Strafe)
	{
		BotStrafeTimer += DeltaTime;
		if (BotStrafeTimer >= SGBotCVars::StrafePeriod)
		{
			BotStrafeTimer = 0.0;
			BotStrafeDirection = -BotStrafeDirection;
		}
		// Along world Y, so the pattern does not depend on where the bot happens to be looking.
		Self->SetSprinting(SGBotCVars::Strafe >= 2);
		Self->AddMovementInput(FVector::RightVector, BotStrafeDirection);
		if (SGBotCVars::Strafe >= 2)
		{
			Self->AddMovementInput(Self->GetActorForwardVector(), 1.f);
		}
	}

	if (SGBotCVars::Aim)
	{
		Self->SetAiming(SGBotCVars::Aim == 1 || FMath::Fmod(GetWorld()->GetTimeSeconds(), 2.6) < 1.3);
	}

	if (SGBotCVars::Fire)
	{
		// Aim at the nearest live enemy as this client draws it.
		const ASGCharacter* Target = nullptr;
		double BestDistSq = TNumericLimits<double>::Max();
		for (TActorIterator<ASGCharacter> It(GetWorld()); It; ++It)
		{
			if (*It != Self && !It->IsDead())
			{
				const double DistSq = FVector::DistSquared(It->GetActorLocation(), Self->GetActorLocation());
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					Target = *It;
				}
			}
		}
		if (Target)
		{
			const FVector Aim = Target->GetActorLocation() + FVector(0, 0, 10.f);
			SetControlRotation((Aim - Self->GetPawnViewLocation()).Rotation());
			if (!bBotFiring)
			{
				bBotFiring = true;
				BotFireStartTime = GetWorld()->GetTimeSeconds();
			}
			// Every tick: the weapon drops the trigger when its owner dies, and this pawn may be new.
			// No spread: the bot's hit counts measure hit registration, not the weapon's cone.
			Self->GetWeapon()->SetSpreadEnabled(false);
			Self->GetWeapon()->StartFire();
		}
		else if (bBotFiring)
		{
			Self->GetWeapon()->SetSpreadEnabled(true);
			Self->GetWeapon()->StopFire();
			bBotFiring = false;
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	// Only once the bot has been firing at a live target for a moment (a respawned target stays
	// hidden for its first couple of frames), so test screenshots show the interesting part.
	const bool bShowsFight = !SGBotCVars::Fire || (bBotFiring && Now - BotFireStartTime > 0.5);
	if (SGBotCVars::ScreenshotInterval > 0.f && Now >= BotNextScreenshotTime && bShowsFight)
	{
		BotNextScreenshotTime = Now + SGBotCVars::ScreenshotInterval;
		FScreenshotRequest::RequestScreenshot(false);
	}
	if (SGBotCVars::ReportInterval > 0.f && (SGBotCVars::Fire || SGBotCVars::Strafe) && Now >= BotNextReportTime)
	{
		BotNextReportTime = Now + SGBotCVars::ReportInterval;
		const FSGWeaponClientStats& Stats = Self->GetWeapon()->GetClientStats();
		const USGNetTimeline* Timeline = GetWorld()->GetSubsystem<USGNetTimeline>();
		int32 Starved = 0;
		FString Others;
		for (TActorIterator<ASGCharacter> It(GetWorld()); It; ++It)
		{
			Starved += It->GetInterpolation()->GetStarvedFrames();
			if (*It != Self)
			{
				Others += FString::Printf(TEXT(" %s@%s"), *It->GetName(), *It->GetActorLocation().ToCompactString());
			}
		}
		UE_LOG(LogSGBot, Log, TEXT("CLIENTSTATS player=%s pingMs=%.0f shots=%d predictedHits=%d confirmedHits=%d kills=%d corrections=%d starvedFrames=%d latestFrame=%d renderFrame=%.2f at=%s others=%s"),
			*GetNameSafe(Self), PlayerState ? PlayerState->GetPingInMilliseconds() : -1.f, Stats.ShotsFired, Stats.PredictedHits, Stats.ConfirmedHits, Stats.ConfirmedKills,
			Self->GetSGMovement()->GetCorrectionCount(), Starved, Timeline ? Timeline->GetLatestReceivedFrame() : -1, Timeline ? Timeline->GetRenderFrame() : -1.0, *Self->GetActorLocation().ToCompactString(), *Others);
	}
#endif
}
