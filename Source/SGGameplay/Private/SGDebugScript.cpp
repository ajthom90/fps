#include "SGDebugScript.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SGCharacter.h"
#include "SGCharacterMovementComponent.h"
#include "SGCrewStation.h"
#include "SGFigureComponent.h"
#include "SGHealthComponent.h"
#include "SGHitscanWeaponComponent.h"
#include "SGPlayerController.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGDemo, Log, All);

namespace SGDebugScript
{
	static FString ScriptFile;
	static FAutoConsoleVariableRef CVarScript(TEXT("sg.Debug.Script"), ScriptFile,
		TEXT("Test only: path of a script that drives the local player (see Tools/demo/README.md). Set at launch with -dpcvars."));

	struct FStep
	{
		double Time = 0.0;
		TArray<FString> Args;
	};

	enum class ECam : uint8 { FirstPerson, Orbit, Fixed };

	struct FState
	{
		FString Loaded;
		TArray<FStep> Steps;
		int32 Next = 0;
		double StartTime = -1.0;
		FVector2D Move = FVector2D::ZeroVector;   // X right, Y forward
		FVector2D Turn = FVector2D::ZeroVector;   // degrees per second: X yaw, Y pitch
		bool bSprint = false;
		bool bAim = false;
		bool bFire = false;
		bool bTrace = false;
		ECam Cam = ECam::FirstPerson;
		float CamDistance = 300.f;
		float CamYaw = 0.f;
		float CamPitch = -10.f;
		float CamTargetZ = 0.f;
		FVector CamFixed = FVector::ZeroVector;
		float CamFov = 70.f;
		TWeakObjectPtr<ACameraActor> Camera;
		TWeakObjectPtr<ASGCharacter> LastPawn;
		int32 LastShots = 0;
		FString ShotOnFire;
		int32 ShotOnFireAt = 0;
		// `wait`: the script clock stands still at WaitAt until the crew station is in this state.
		FString WaitFor;
		double WaitAt = 0.0;
		double WaitSince = 0.0;
		double WaitTimeout = 0.0;
		// `shotdoor`: screenshots taken when the drawn door passes a point (0 open, 1 shut).
		TArray<TPair<FString, float>> DoorShots;
		float LastDoor = -1.f;
	};
	static FState State;

	static float Num(const TArray<FString>& Args, int32 Index, float Default = 0.f)
	{
		return Args.IsValidIndex(Index) ? FCString::Atof(*Args[Index]) : Default;
	}

	static void Screenshot(const FString& Name)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Demo") / (Name + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(File, false, false);
		UE_LOG(LogSGDemo, Log, TEXT("DEMO screenshot %s"), *File);
	}

	static void Load(const FString& File)
	{
		State = FState();
		State.Loaded = File;
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *File))
		{
			UE_LOG(LogSGDemo, Error, TEXT("DEMO cannot read script %s"), *File);
			return;
		}
		for (const FString& Line : Lines)
		{
			FString Text = Line;
			int32 Comment = INDEX_NONE;
			if (Text.FindChar(TEXT('#'), Comment))
			{
				Text.LeftInline(Comment);
			}
			FStep Step;
			Text.ParseIntoArrayWS(Step.Args);
			if (Step.Args.Num() >= 2)
			{
				Step.Time = FCString::Atod(*Step.Args[0]);
				Step.Args.RemoveAt(0);
				State.Steps.Add(MoveTemp(Step));
			}
		}
		State.Steps.StableSort([](const FStep& A, const FStep& B) { return A.Time < B.Time; });
		UE_LOG(LogSGDemo, Log, TEXT("DEMO loaded %d steps from %s"), State.Steps.Num(), *File);
	}

	static void Run(ASGPlayerController* PC, ASGCharacter* Self, const TArray<FString>& Args)
	{
		const FString& Cmd = Args[0];
		UE_LOG(LogSGDemo, Log, TEXT("DEMO step %s"), *FString::Join(Args, TEXT(" ")));
		if (Cmd == TEXT("tp"))
		{
			// Metres, z at the feet; then yaw and pitch in degrees.
			if (Self->HasAuthority())
			{
				Self->TeleportTo(FVector(Num(Args, 1), Num(Args, 2), Num(Args, 3)) * 100.f + FVector(0, 0, 90.f), FRotator(0, Num(Args, 4), 0), false, true);
				Self->GetCharacterMovement()->StopMovementImmediately();
			}
			else
			{
				// A client cannot move its own pawn: the server does it and corrects the client.
				PC->ServerExec(FString::Printf(TEXT("SGDebugTeleport %.3f %.3f %.3f %.3f"), Num(Args, 1), Num(Args, 2), Num(Args, 3), Num(Args, 4)));
			}
			PC->SetControlRotation(FRotator(Num(Args, 5), Num(Args, 4), 0));
		}
		else if (Cmd == TEXT("look"))
		{
			PC->SetControlRotation(FRotator(Num(Args, 2), Num(Args, 1), 0));
		}
		else if (Cmd == TEXT("turn"))
		{
			State.Turn = FVector2D(Num(Args, 1), Num(Args, 2));
		}
		else if (Cmd == TEXT("move"))
		{
			State.Move = FVector2D(Num(Args, 2), Num(Args, 1));
		}
		else if (Cmd == TEXT("sprint"))
		{
			State.bSprint = Num(Args, 1) != 0.f;
		}
		else if (Cmd == TEXT("aim"))
		{
			State.bAim = Num(Args, 1) != 0.f;
		}
		else if (Cmd == TEXT("fire"))
		{
			State.bFire = Num(Args, 1) != 0.f;
			if (!State.bFire)
			{
				Self->GetWeapon()->StopFire();
			}
		}
		else if (Cmd == TEXT("use"))
		{
			// Hold or release the interact input (crew stations).
			Self->SetInteractHeld(Num(Args, 1) != 0.f);
		}
		else if (Cmd == TEXT("jump"))
		{
			Self->Jump();
		}
		else if (Cmd == TEXT("reload"))
		{
			Self->GetWeapon()->RequestReload();
		}
		else if (Cmd == TEXT("kill"))
		{
			if (USGHealthComponent* Health = Self->FindComponentByClass<USGHealthComponent>(); Health && Self->HasAuthority())
			{
				Health->ApplyDamage(10000.f, nullptr);
			}
		}
		else if (Cmd == TEXT("cam"))
		{
			const FString Mode = Args.IsValidIndex(1) ? Args[1] : TEXT("fp");
			if (Mode == TEXT("orbit"))
			{
				// Distance (cm), yaw relative to the way the player faces (0 = from behind, 180 = from the front), pitch, height of the point looked at.
				State.Cam = ECam::Orbit;
				State.CamDistance = Num(Args, 2, 300.f);
				State.CamYaw = Num(Args, 3);
				State.CamPitch = Num(Args, 4, -10.f);
				State.CamTargetZ = Num(Args, 5);
			}
			else if (Mode == TEXT("fixed"))
			{
				// A camera at a fixed place (metres) that keeps looking at the player.
				State.Cam = ECam::Fixed;
				State.CamFixed = FVector(Num(Args, 2), Num(Args, 3), Num(Args, 4)) * 100.f;
				State.CamTargetZ = Num(Args, 5);
			}
			else
			{
				State.Cam = ECam::FirstPerson;
			}
		}
		else if (Cmd == TEXT("camfov"))
		{
			// Field of view of the outside camera (degrees); it starts at 70.
			State.CamFov = Num(Args, 1, 70.f);
		}
		else if (Cmd == TEXT("hud"))
		{
			if (AHUD* Hud = PC->GetHUD())
			{
				Hud->bShowHUD = Num(Args, 1) != 0.f;
			}
		}
		else if (Cmd == TEXT("shot") && Args.Num() > 1)
		{
			Screenshot(Args[1]);
		}
		else if (Cmd == TEXT("shotonfire") && Args.Num() > 1)
		{
			// Saves the frame in which the Nth shot from now is fired (muzzle flash, tracer).
			State.ShotOnFire = Args[1];
			State.ShotOnFireAt = Self->GetWeapon()->GetClientStats().ShotsFired + FMath::Max(1, int32(Num(Args, 2, 1.f)));
		}
		else if (Cmd == TEXT("trace"))
		{
			State.bTrace = Num(Args, 1) != 0.f;
		}
		else if (Cmd == TEXT("wait") && Args.Num() > 1)
		{
			// Hold the script clock until the first crew station is shut, open, held, free or moving,
			// as this machine sees it (at most the given seconds, default 60).
			State.WaitFor = Args[1];
			State.WaitSince = PC->GetWorld()->GetTimeSeconds();
			State.WaitTimeout = Num(Args, 2, 60.f);
		}
		else if (Cmd == TEXT("shotdoor") && Args.Num() > 2)
		{
			State.DoorShots.Emplace(Args[1], Num(Args, 2));
		}
		else if (Cmd == TEXT("srv") && Args.Num() > 1)
		{
			// A console command run on the server (ServerExec; on a standalone game, here).
			TArray<FString> Rest(Args);
			Rest.RemoveAt(0);
			PC->ServerExec(FString::Join(Rest, TEXT(" ")));
		}
		else if (Cmd == TEXT("cmd") && Args.Num() > 1)
		{
			TArray<FString> Rest(Args);
			Rest.RemoveAt(0);
			GEngine->Exec(PC->GetWorld(), *FString::Join(Rest, TEXT(" ")));
		}
		else if (Cmd == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(false, TEXT("sg.Debug.Script"));
		}
		else
		{
			UE_LOG(LogSGDemo, Warning, TEXT("DEMO unknown step %s"), *Cmd);
		}
	}

	void Tick(ASGPlayerController* PC, float DeltaTime)
	{
		if (ScriptFile.IsEmpty() || !PC->IsLocalPlayerController())
		{
			return;
		}
		if (State.Loaded != ScriptFile)
		{
			Load(ScriptFile);
		}
		ASGCharacter* Self = PC->GetPawn<ASGCharacter>();
		UWorld* World = PC->GetWorld();
		if (!Self || !World)
		{
			return;
		}
		const double Now = World->GetTimeSeconds();
		if (State.StartTime < 0.0)
		{
			State.StartTime = Now;
		}
		if (State.LastPawn != Self)
		{
			State.LastPawn = Self;
			State.LastShots = 0;
		}

		TActorIterator<ASGCrewStation> StationIt(World);
		const ASGCrewStation* Station = StationIt ? *StationIt : nullptr;
		const float Door = Station ? Station->GetShutAlpha() : -1.f;
		for (int32 Index = State.DoorShots.Num() - 1; Index >= 0; --Index)
		{
			const float At = State.DoorShots[Index].Value;
			if (State.LastDoor >= 0.f && Door >= 0.f && ((State.LastDoor < At && Door >= At) || (State.LastDoor > At && Door <= At)))
			{
				UE_LOG(LogSGDemo, Log, TEXT("DEMO door=%.3f passed %.2f"), Door, At);
				Screenshot(State.DoorShots[Index].Key);
				State.DoorShots.RemoveAt(Index);
			}
		}
		State.LastDoor = Door;

		if (!State.WaitFor.IsEmpty())
		{
			const FString& W = State.WaitFor;
			const bool bMet = Station && ((W == TEXT("shut") && Door >= 0.999f) || (W == TEXT("open") && Door <= 0.001f)
				|| (W == TEXT("held") && Station->GetHolder()) || (W == TEXT("free") && !Station->GetHolder()) || (W == TEXT("moving") && Station->IsMoving()));
			if (bMet || Now - State.WaitSince > State.WaitTimeout)
			{
				UE_LOG(LogSGDemo, Log, TEXT("DEMO wait %s %s after %.2f s"), *W, bMet ? TEXT("done") : TEXT("TIMED OUT"), Now - State.WaitSince);
				State.WaitFor.Reset();
			}
			else
			{
				State.StartTime = Now - State.WaitAt;
			}
		}
		const double T = Now - State.StartTime;
		while (State.WaitFor.IsEmpty() && State.Next < State.Steps.Num() && State.Steps[State.Next].Time <= T)
		{
			Run(PC, Self, State.Steps[State.Next++].Args);
			if (!State.WaitFor.IsEmpty())
			{
				State.WaitAt = T;
			}
		}

		USGHitscanWeaponComponent* Weapon = Self->GetWeapon();
		if (!Self->IsDead())
		{
			Self->Move(State.Move);
			Self->SetSprinting(State.bSprint);
			Self->SetAiming(State.bAim);
			if (State.bFire)
			{
				Weapon->StartFire();
			}
			if (!State.Turn.IsZero())
			{
				FRotator Rotation = PC->GetControlRotation();
				Rotation.Yaw += State.Turn.X * DeltaTime;
				Rotation.Pitch = FMath::ClampAngle(Rotation.Pitch + State.Turn.Y * DeltaTime, -89.f, 89.f);
				PC->SetControlRotation(Rotation);
			}
		}

		// An outside camera shows the player as others see them (the figure is hidden only from its owner's own view).
		if (State.Cam == ECam::FirstPerson)
		{
			if (PC->GetViewTarget() != Self)
			{
				PC->SetViewTarget(Self);
			}
		}
		else
		{
			ACameraActor* Camera = State.Camera.Get();
			if (!Camera)
			{
				Camera = World->SpawnActor<ACameraActor>();
				Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
				Camera->GetCameraComponent()->SetFieldOfView(70.f);
				State.Camera = Camera;
			}
			// This runs before the player moves this frame, so lead by one frame's travel.
			const FVector Target = Self->GetActorLocation() + Self->GetVelocity() * DeltaTime + FVector(0, 0, State.CamTargetZ);
			FVector From = State.CamFixed;
			if (State.Cam == ECam::Orbit)
			{
				From = Target - FRotator(State.CamPitch, Self->GetActorRotation().Yaw + State.CamYaw, 0).Vector() * State.CamDistance;
			}
			Camera->SetActorLocationAndRotation(From, (Target - From).Rotation());
			Camera->GetCameraComponent()->SetFieldOfView(State.CamFov);
			if (PC->GetViewTarget() != Camera)
			{
				PC->SetViewTarget(Camera);
			}
		}

		const int32 Shots = Weapon->GetClientStats().ShotsFired;
		const FRotator View = PC->GetControlRotation();
		const UCameraComponent* Eye = Self->FindComponentByClass<UCameraComponent>();
		if (Shots != State.LastShots)
		{
			UE_LOG(LogSGDemo, Log, TEXT("DEMO shot=%d t=%.3f pitch=%.3f yaw=%.3f spreadDeg=%.3f ads=%.2f"), Shots, T,
				FRotator::NormalizeAxis(View.Pitch), FRotator::NormalizeAxis(View.Yaw), Weapon->GetCurrentSpreadDeg(), Weapon->GetAdsAlpha());
			State.LastShots = Shots;
			if (!State.ShotOnFire.IsEmpty() && Shots >= State.ShotOnFireAt)
			{
				Screenshot(State.ShotOnFire);
				State.ShotOnFire.Reset();
			}
		}
		if (State.bTrace)
		{
			const USGFigureComponent* Figure = Self->FindComponentByClass<USGFigureComponent>();
			const FVector Head = Figure ? Figure->GetHeadOffset() : FVector::ZeroVector;
			FVector Toe[2] = { FVector::ZeroVector, FVector::ZeroVector };
			const bool bPlanted[2] = { Figure && Figure->GetFootPlanted(0, Toe[0]), Figure && Figure->GetFootPlanted(1, Toe[1]) };
			const FVector Location = Self->GetActorLocation();
			const USGCharacterMovementComponent* Movement = Self->GetSGMovement();
			UE_LOG(LogSGDemo, Log, TEXT("DEMO trace t=%.3f x=%.1f y=%.1f feetZ=%.1f speed=%.0f ground=%d sprint=%d pitch=%.3f yaw=%.3f fov=%.2f ads=%.2f spreadDeg=%.3f shots=%d seen=%d headX=%.1f headY=%.1f headZ=%.1f station=%d corr=%d door=%.2f dt=%.4f footL=%d toeLx=%.2f toeLy=%.2f toeLz=%.2f footR=%d toeRx=%.2f toeRy=%.2f toeRz=%.2f"),
				T, Location.X, Location.Y, Location.Z - Self->GetSimpleCollisionHalfHeight(), Movement->Velocity.Size2D(), Movement->IsMovingOnGround() ? 1 : 0, Movement->IsSprinting() ? 1 : 0,
				FRotator::NormalizeAxis(View.Pitch), FRotator::NormalizeAxis(View.Yaw), Eye ? Eye->FieldOfView : 0.f, Weapon->GetAdsAlpha(), Weapon->GetCurrentSpreadDeg(), Shots, Self->WasRecentlyRendered(0.25f) ? 1 : 0, Head.X, Head.Y, Head.Z,
				Self->IsUsingStation() ? 1 : 0, Movement->GetCorrectionCount(), Door, DeltaTime,
				bPlanted[0] ? 1 : 0, Toe[0].X, Toe[0].Y, Toe[0].Z, bPlanted[1] ? 1 : 0, Toe[1].X, Toe[1].Y, Toe[1].Z);
		}
	}
}

#else

namespace SGDebugScript
{
	void Tick(ASGPlayerController*, float) {}
}

#endif
