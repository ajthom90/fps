#include "SGBlockoutSubsystem.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SGCrewStation.h"
#include "SGEnvironment.h"
#include "SGShiftDirector.h"
#include "SGTestRangeSubsystem.h"
#include "TimerManager.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGBlockout, Log, All);

namespace
{
	const TCHAR* BlockoutCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* BlockoutCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* BlockoutShapeMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	constexpr float CmPerM = 100.f;

	// Route timing models (docs/maps/TIDEWALL.md 6.3, 6.4).
	constexpr float DocSprint = 6.6f;          // m/s, the doc's sprint
	constexpr float DocStairFactor = 0.85f;    // stairs and ramps at 85%
	constexpr float WadeDeep = 3.0f;           // water over 0.9 m
	constexpr float WadeShallow = 4.0f;        // water 0.5-0.9 m

	float GetNum(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float Default = 0.f)
	{
		double Value = Default;
		return Obj.IsValid() && Obj->TryGetNumberField(Field, Value) ? static_cast<float>(Value) : Default;
	}

	FVector GetVec3(const TArray<TSharedPtr<FJsonValue>>& Values)
	{
		return Values.Num() >= 3 ? FVector(Values[0]->AsNumber(), Values[1]->AsNumber(), Values[2]->AsNumber()) : FVector::ZeroVector;
	}
}

namespace SGBlockoutCVars
{
	static int32 RoutesOnStart = 0;
	static FAutoConsoleVariableRef CVarRoutesOnStart(TEXT("sg.Blockout.RoutesOnStart"), RoutesOnStart,
		TEXT("Server/standalone: measure routes once the map is built. 1: measure. 2: measure, then quit."));

	static int32 PhotosOnStart = 0;
	static FAutoConsoleVariableRef CVarPhotosOnStart(TEXT("sg.Blockout.PhotosOnStart"), PhotosOnStart,
		TEXT("Standalone game: save every screenshot view to Saved/Blockout, then quit. 1: Calm and Surge. 2: Calm only."));

	static FString PhotoViews;
	static FAutoConsoleVariableRef CVarPhotoViews(TEXT("sg.Blockout.PhotoViews"), PhotoViews,
		TEXT("Plus-separated view names (a+b; -dpcvars splits on commas) to photograph (empty: all views)."));

	static float PhotoSettleSeconds = 5.f;
	static FAutoConsoleVariableRef CVarPhotoSettleSeconds(TEXT("sg.Blockout.PhotoSettleSeconds"), PhotoSettleSeconds,
		TEXT("Seconds each screenshot view waits for exposure and Lumen to settle before it is saved."));

	static int32 StairDetails = 1;
#if !UE_BUILD_SHIPPING
	// Not in Shipping: without the rails and treads a player would see through the stairs.
	static FAutoConsoleVariableRef CVarStairDetails(TEXT("sg.Blockout.StairDetails"), StairDetails,
		TEXT("For measuring what the stair detail costs. 0: leave out the drawn steps and handrails and show the collision ramps. 2: spawn each detail piece as its own actor instead of as an instance. Read when the map is built."));
#endif

	static FAutoConsoleCommandWithWorldAndArgs CmdRoutes(TEXT("sg.Blockout.Routes"),
		TEXT("Server/standalone: measure the blockout's routes on the navmesh in Calm and Surge (ROUTE log lines). Arg 'quit' exits afterwards."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGBlockoutSubsystem* Blockout = World ? World->GetSubsystem<USGBlockoutSubsystem>() : nullptr)
			{
				Blockout->MeasureRoutes(Args.Contains(TEXT("quit")));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdPhoto(TEXT("sg.Blockout.Photo"),
		TEXT("Standalone game: save a screenshot for each view in the blockout JSON. Arg: label."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USGBlockoutSubsystem* Blockout = World ? World->GetSubsystem<USGBlockoutSubsystem>() : nullptr)
			{
				Blockout->TakePhotos(Args.Num() > 0 ? Args[0] : TEXT("shot"));
			}
		}));
}

bool USGBlockoutSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

TStatId USGBlockoutSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USGBlockoutSubsystem, STATGROUP_Tickables);
}

void USGBlockoutSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const FString MapName = UWorld::RemovePIEPrefix(InWorld.GetOutermost()->GetName());
	const FSGBlockoutMap* Entry = BlockoutMaps.FindByPredicate([&MapName](const FSGBlockoutMap& M) { return M.Map == MapName; });
	if (!Entry || !Build(InWorld, Entry->File))
	{
		return;
	}

	if (InWorld.GetNetMode() != NM_Client)
	{
		SpawnStarts(InWorld);
		RestartEarlyPlayers(InWorld);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASGShiftDirector* Director = InWorld.SpawnActor<ASGShiftDirector>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		CachedDirector = Director;
		SpawnStations(InWorld);
		if (SGBlockoutCVars::RoutesOnStart > 0)
		{
			MeasureRoutes(SGBlockoutCVars::RoutesOnStart > 1);
		}
	}
	if (InWorld.GetNetMode() != NM_DedicatedServer)
	{
		const TSharedPtr<FJsonObject>* Environment = nullptr;
		if (Data->TryGetObjectField(TEXT("environment"), Environment))
		{
			SGEnvironment::SpawnSky(InWorld, *Environment);
			const TArray<TSharedPtr<FJsonValue>>* Boxes = nullptr;
			if (Data->TryGetArrayField(TEXT("boxes"), Boxes))
			{
				SGEnvironment::SpawnRain(InWorld, *Environment, *Boxes);
			}
		}
		else
		{
			USGTestRangeSubsystem::SpawnGrayboxLighting(InWorld);
		}
		SpawnLights(InWorld);
		if (SGBlockoutCVars::PhotosOnStart > 0 && InWorld.GetNetMode() == NM_Standalone)
		{
			TakePhotos(TEXT("calm"));
		}
	}
}

bool USGBlockoutSubsystem::Build(UWorld& World, const FString& File)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/Blockout") / File;
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogSGBlockout, Error, TEXT("Blockout file %s not found; is Data/Blockout staged?"), *Path);
		return false;
	}
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data) || !Data.IsValid())
	{
		UE_LOG(LogSGBlockout, Error, TEXT("Blockout file %s is not valid JSON."), *Path);
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* Boxes = nullptr;
	if (!Data->TryGetArrayField(TEXT("boxes"), Boxes))
	{
		UE_LOG(LogSGBlockout, Error, TEXT("Blockout file %s has no boxes."), *Path);
		return false;
	}
	const double BuildStart = FPlatformTime::Seconds();
	for (const TSharedPtr<FJsonValue>& Value : *Boxes)
	{
		const TSharedPtr<FJsonObject> Box = Value->AsObject();
		if (SGBlockoutCVars::StairDetails == 0 && Box.IsValid() && Box->GetStringField(TEXT("kind")) == TEXT("detail"))
		{
			continue;
		}
		SpawnPiece(World, Box);
	}
	const double PieceSeconds = FPlatformTime::Seconds() - BuildStart;

	const TSharedPtr<FJsonObject>* WaterObj = nullptr;
	if (Data->TryGetObjectField(TEXT("water"), WaterObj))
	{
		Water.FloorZ = GetNum(*WaterObj, TEXT("floorZ")) * CmPerM;
		Water.CalmTop = GetNum(*WaterObj, TEXT("calmTop")) * CmPerM;
		Water.SurgeTop = GetNum(*WaterObj, TEXT("surgeTop")) * CmPerM;
		Water.Start = GetNum(*WaterObj, TEXT("t0"));
		Water.Duration = GetNum(*WaterObj, TEXT("duration"));
		const TArray<TSharedPtr<FJsonValue>>* Rects = nullptr;
		if ((*WaterObj)->TryGetArrayField(TEXT("rects"), Rects))
		{
			for (const TSharedPtr<FJsonValue>& R : *Rects)
			{
				const TArray<TSharedPtr<FJsonValue>>& V = R->AsArray();
				if (V.Num() == 4)
				{
					const FVector2D Min(V[0]->AsNumber() * CmPerM, V[1]->AsNumber() * CmPerM);
					Water.Rects.Add(FBox2D(Min, Min + FVector2D(V[2]->AsNumber() * CmPerM, V[3]->AsNumber() * CmPerM)));
				}
			}
		}
	}

	bBuilt = true;
	UE_LOG(LogSGBlockout, Log, TEXT("Built blockout %s: %d pieces, %d Shift movers, %d crew station movers, %.0f ms to spawn the pieces."), *File, NextPieceIndex, Movers.Num(), StationMovers.Num(), PieceSeconds * 1000.0);
	return true;
}

void USGBlockoutSubsystem::SpawnPiece(UWorld& World, const TSharedPtr<FJsonObject>& Box)
{
	if (!Box.IsValid())
	{
		return;
	}
	const float X = GetNum(Box, TEXT("x")), Y = GetNum(Box, TEXT("y")), W = GetNum(Box, TEXT("w")), H = GetNum(Box, TEXT("h"));
	const float Z0 = GetNum(Box, TEXT("z0")), Z1 = GetNum(Box, TEXT("z1"));
	const FString Shape = Box->GetStringField(TEXT("shape"));
	const FString Kind = Box->GetStringField(TEXT("kind"));
	bool bCollide = true;
	Box->TryGetBoolField(TEXT("collide"), bCollide);

	FVector Center(CmPerM * (X + W / 2), CmPerM * (Y + H / 2), CmPerM * (Z0 + Z1) / 2);
	FVector SizeCm(CmPerM * W, CmPerM * H, CmPerM * (Z1 - Z0));
	FRotator Rotation = FRotator::ZeroRotator;

	const TSharedPtr<FJsonObject>* Ramp = nullptr;
	if (Box->TryGetObjectField(TEXT("ramp"), Ramp))
	{
		// A tilted slab whose top surface runs from Z0 at the low end to Z1 at the high end.
		const FString Rise = (*Ramp)->GetStringField(TEXT("rise"));
		const float Thickness = GetNum(*Ramp, TEXT("thickness"), 0.3f) * CmPerM;
		const bool bAlongX = Rise.EndsWith(TEXT("x"));
		const float Run = CmPerM * (bAlongX ? W : H);
		const float Across = CmPerM * (bAlongX ? H : W);
		const float RiseCm = CmPerM * (Z1 - Z0);
		const float Yaw = Rise == TEXT("+x") ? 0.f : Rise == TEXT("-x") ? 180.f : Rise == TEXT("+y") ? 90.f : -90.f;
		const float Angle = FMath::Atan2(RiseCm, Run);
		// 15 cm longer at each end so the slab tucks under the floors it joins (the lip stays under step height).
		const float Length = FMath::Sqrt(Run * Run + RiseCm * RiseCm) + 30.f;
		const FVector TopMid(Center.X, Center.Y, CmPerM * (Z0 + Z1) / 2);
		const FVector Normal(-FMath::Sin(Angle) * FMath::Cos(FMath::DegreesToRadians(Yaw)),
			-FMath::Sin(Angle) * FMath::Sin(FMath::DegreesToRadians(Yaw)), FMath::Cos(Angle));
		Center = TopMid - Normal * (Thickness / 2);
		SizeCm = FVector(Length, Across, Thickness);
		Rotation = FRotator(FMath::RadiansToDegrees(Angle), Yaw, 0.f);
	}

	// Drawn-only detail may be turned ("rot": [pitch, yaw, roll] in degrees, about its centre): a
	// cylinder stands on end as given, so a pipe along a wall is a cylinder pitched 90 degrees.
	// Colliding pieces are never turned: movement and the route timings assume boxes and ramps.
	const TArray<TSharedPtr<FJsonValue>>* Rot = nullptr;
	if (Kind == TEXT("detail") && !bCollide && !Ramp && Box->TryGetArrayField(TEXT("rot"), Rot) && Rot->Num() == 3)
	{
		Rotation = FRotator((*Rot)[0]->AsNumber(), (*Rot)[1]->AsNumber(), (*Rot)[2]->AsNumber());
	}

	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Shape == TEXT("cylinder") ? BlockoutCylinderPath : BlockoutCubePath);
	if (!Mesh)
	{
		UE_LOG(LogSGBlockout, Error, TEXT("Missing %s; is /Engine/BasicShapes cooked?"), BlockoutCubePath);
		return;
	}

	// Drawn-only detail (stair treads, handrails, posts): nothing stands on it or collides with it,
	// so the dedicated server skips it, and a client draws each surface's pieces as one instanced
	// component instead of hundreds of actors. Details take no piece name, so the names of the
	// colliding pieces match on server and client wherever details sit in the file. (The measuring
	// mode sg.Blockout.StairDetails 2 does name them, which is only safe while details come last.)
	if (Kind == TEXT("detail") && !bCollide && !Box->HasField(TEXT("mover")) && World.GetNetMode() != NM_DedicatedServer)
	{
		// Remembered for bullet marks: nothing traces against detail, so USGWeaponViewComponent asks
		// FindDetailOnPath which drawn piece a shot's path met.
		FDetailShape Detail;
		Detail.Transform = FTransform(Rotation.Quaternion(), Center);
		Detail.HalfExtent = (SizeCm * 0.5f).ComponentMax(FVector(0.1f));
		Detail.bCylinder = Shape == TEXT("cylinder");
		Detail.Bounds = FBox::BuildAABB(FVector::ZeroVector, Detail.HalfExtent).TransformBy(Detail.Transform);
		Detail.Mark = GetSurfaceMark(Box);
		DetailShapes.Add(Detail);
	}
	if (Kind == TEXT("detail") && !bCollide && !Box->HasField(TEXT("mover")) && SGBlockoutCVars::StairDetails != 2)
	{
		if (World.GetNetMode() != NM_DedicatedServer)
		{
			AddDetailInstance(World, Mesh, GetPieceMaterial(Box), FTransform(Rotation, Center, SizeCm / 100.f));
		}
		return;
	}

	// Built locally on every machine and never replicated. Players stand on these pieces (and on the
	// moving bridge), so Character Movement sends them as movement bases: the same name on every
	// machine plus SetNetAddressable lets server and clients resolve each other's references.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Name = *FString::Printf(TEXT("SGBlockout_%04d"), NextPieceIndex++);
	Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Required_Fatal;
	AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Center, Rotation, Params);
	Actor->SetReplicates(false);
	Actor->SetNetAddressable();
	UStaticMeshComponent* MeshComp = Actor->GetStaticMeshComponent();
	MeshComp->SetMobility(EComponentMobility::Movable);
	MeshComp->SetStaticMesh(Mesh);
	MeshComp->SetWorldScale3D(SizeCm / 100.f);
	if (bCollide)
	{
		MeshComp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	else
	{
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetCanEverAffectNavigation(false);
		// Water and the sea are lit by the sky and must not shadow what is under them.
		FString SurfaceName;
		Box->TryGetStringField(TEXT("surface"), SurfaceName);
		const bool bWater = Kind == TEXT("water") || SurfaceName.StartsWith(TEXT("Water"));
		MeshComp->SetCastShadow(!bWater);
		if (bWater)
		{
			// Keep water out of Lumen's distance fields: the 6 km sea box gets a hopelessly coarse
			// field that blocks the sky from everything near it, and water shouldn't occlude anyway.
			MeshComp->SetAffectDistanceFieldLighting(false);
			MeshComp->SetAffectDynamicIndirectLighting(false);
		}
	}

	if (World.GetNetMode() != NM_DedicatedServer)
	{
		if (UMaterialInterface* Material = GetPieceMaterial(Box))
		{
			MeshComp->SetMaterial(0, Material);
		}
		// What a bullet leaves on this piece: the surface's "mark" in the JSON ("steel"; none means
		// masonry). USGWeaponViewComponent reads the tag off whatever a shot's trace stopped on.
		if (const FName Mark = GetSurfaceMark(Box); !Mark.IsNone())
		{
			MeshComp->ComponentTags.Add(FName(*(TEXT("SGMark.") + Mark.ToString())));
		}
	}

	// A piece can be collision only: stairs collide as a ramp and are drawn as separate steps.
	bool bHidden = false;
	if (Box->TryGetBoolField(TEXT("hidden"), bHidden) && bHidden && SGBlockoutCVars::StairDetails != 0)
	{
		Actor->SetActorHiddenInGame(true);
		MeshComp->SetCastShadow(false);
	}

	if (Kind == TEXT("roof"))
	{
		Roofs.Add(Actor);
	}

	const TSharedPtr<FJsonObject>* MoverObj = nullptr;
	if (Box->TryGetObjectField(TEXT("mover"), MoverObj))
	{
		FMover Mover;
		Mover.Actor = Actor;
		Mover.CalmLocation = Center;
		const TArray<TSharedPtr<FJsonValue>>* Offset = nullptr;
		if ((*MoverObj)->TryGetArrayField(TEXT("offset"), Offset))
		{
			Mover.Offset = GetVec3(*Offset) * CmPerM;
		}
		Mover.Start = GetNum(*MoverObj, TEXT("t0"));
		Mover.Duration = GetNum(*MoverObj, TEXT("duration"));
		Movers.Add(Mover);
	}

	const TSharedPtr<FJsonObject>* StationObj = nullptr;
	if (Box->TryGetObjectField(TEXT("station"), StationObj))
	{
		FStationMover Mover;
		Mover.Actor = Actor;
		Mover.OpenLocation = Center;
		Mover.StationId = FName(*(*StationObj)->GetStringField(TEXT("id")));
		const TArray<TSharedPtr<FJsonValue>>* Offset = nullptr;
		if ((*StationObj)->TryGetArrayField(TEXT("offset"), Offset))
		{
			Mover.Offset = GetVec3(*Offset) * CmPerM;
		}
		StationMovers.Add(Mover);
	}
}

FName USGBlockoutSubsystem::GetSurfaceMark(const TSharedPtr<FJsonObject>& Box) const
{
	const TSharedPtr<FJsonObject>* Surfaces = nullptr;
	const TSharedPtr<FJsonObject>* Surface = nullptr;
	FString SurfaceName, Mark;
	if (Box->TryGetStringField(TEXT("surface"), SurfaceName) && Data->TryGetObjectField(TEXT("surfaces"), Surfaces)
		&& (*Surfaces)->TryGetObjectField(SurfaceName, Surface) && (*Surface)->TryGetStringField(TEXT("mark"), Mark))
	{
		return FName(*Mark);
	}
	return NAME_None;
}

bool USGBlockoutSubsystem::FindDetailOnPath(const FVector& Start, const FVector& End, FVector& OutPoint, FVector& OutNormal, FName& OutMark) const
{
	// About two thousand pieces, a bounds test each and the full test for the few the path passes:
	// cheap enough per shot that the pieces need no spatial index.
	const FVector PathDirection = End - Start;
	double BestT = 2.0;
	for (const FDetailShape& Detail : DetailShapes)
	{
		FVector BoundsHit, BoundsNormal;
		float BoundsTime = 0.f;
		if (!Detail.Bounds.IsInside(Start) && !FMath::LineExtentBoxIntersection(Detail.Bounds, Start, End, FVector::ZeroVector, BoundsHit, BoundsNormal, BoundsTime))
		{
			continue;
		}
		// In the piece's own space, scaled so that it is the cube (or the upright cylinder) from -1 to 1.
		const FVector A = Detail.Transform.InverseTransformPositionNoScale(Start) / Detail.HalfExtent;
		const FVector D = Detail.Transform.InverseTransformVectorNoScale(PathDirection) / Detail.HalfExtent;
		double Enter = -1.0e9, Exit = 1.0e9;
		FVector EnterNormal = FVector::ZeroVector;
		bool bSideEntry = false;
		bool bMiss = false;
		// A cylinder is bounded by planes along Z only, and by its round side across.
		for (int32 Axis = Detail.bCylinder ? 2 : 0; Axis < 3 && !bMiss; ++Axis)
		{
			if (FMath::Abs(D[Axis]) < 1.0e-9)
			{
				bMiss = FMath::Abs(A[Axis]) > 1.0;
				continue;
			}
			const double Sign = D[Axis] > 0.0 ? 1.0 : -1.0;
			const double T0 = (-Sign - A[Axis]) / D[Axis];
			const double T1 = (Sign - A[Axis]) / D[Axis];
			if (T0 > Enter)
			{
				Enter = T0;
				EnterNormal = FVector::ZeroVector;
				EnterNormal[Axis] = -Sign;
			}
			Exit = FMath::Min(Exit, T1);
		}
		if (Detail.bCylinder && !bMiss)
		{
			const double QA = D.X * D.X + D.Y * D.Y;
			const double QB = A.X * D.X + A.Y * D.Y;
			const double QC = A.X * A.X + A.Y * A.Y - 1.0;
			if (QA < 1.0e-12)
			{
				bMiss = QC > 0.0;
			}
			else
			{
				const double Disc = QB * QB - QA * QC;
				if (Disc < 0.0)
				{
					bMiss = true;
				}
				else
				{
					const double Root = FMath::Sqrt(Disc);
					const double T0 = (-QB - Root) / QA;
					if (T0 > Enter)
					{
						Enter = T0;
						bSideEntry = true;
					}
					Exit = FMath::Min(Exit, (-QB + Root) / QA);
				}
			}
		}
		// A path that starts inside a piece (Enter below zero) leaves no mark on it.
		if (bMiss || Enter > Exit || Enter < 0.0 || Enter > 1.0 || Enter >= BestT)
		{
			continue;
		}
		BestT = Enter;
		if (bSideEntry)
		{
			const FVector At = A + D * Enter;
			EnterNormal = FVector(At.X, At.Y, 0.0);
		}
		// Back out of the scaled space: a normal scales by the inverse of what positions scale by.
		OutNormal = Detail.Transform.TransformVectorNoScale(EnterNormal / Detail.HalfExtent).GetSafeNormal();
		OutPoint = Start + PathDirection * Enter;
		OutMark = Detail.Mark;
	}
	return BestT <= 1.0;
}

void USGBlockoutSubsystem::AddDetailInstance(UWorld& World, UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Transform)
{
	if (!DetailActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		DetailActor = World.SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		USceneComponent* Root = NewObject<USceneComponent>(DetailActor, TEXT("Root"));
		DetailActor->SetRootComponent(Root);
		Root->RegisterComponent();
	}
	const FString Key = Mesh->GetName() + TEXT("|") + GetNameSafe(Material);
	TObjectPtr<UInstancedStaticMeshComponent>& Instances = DetailInstances.FindOrAdd(Key);
	if (!Instances)
	{
		Instances = NewObject<UInstancedStaticMeshComponent>(DetailActor);
		Instances->SetMobility(EComponentMobility::Movable);
		Instances->SetStaticMesh(Mesh);
		if (Material)
		{
			Instances->SetMaterial(0, Material);
		}
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Instances->SetCanEverAffectNavigation(false);
		Instances->SetupAttachment(DetailActor->GetRootComponent());
		Instances->RegisterComponent();
	}
	Instances->AddInstance(Transform, /*bWorldSpace*/ true);
}

UMaterialInterface* USGBlockoutSubsystem::GetPieceMaterial(const TSharedPtr<FJsonObject>& Box)
{
	// A piece names a surface from the JSON's "surfaces" table (a material plus its parameters).
	// Pieces with the same surface and tint share one material instance, so they batch together.
	// Without a surface, or when its material is missing, the piece keeps its own flat graybox
	// colour, shared with every other piece of that colour.
	FString SurfaceName, Tint;
	Box->TryGetStringField(TEXT("surface"), SurfaceName);
	Box->TryGetStringField(TEXT("tint"), Tint);
	const FString ColorHex = Box->GetStringField(TEXT("color"));
	if (!SurfaceName.IsEmpty() && !MissingSurfaces.Contains(SurfaceName))
	{
		const FString Key = SurfaceName + TEXT("|") + Tint;
		if (const TObjectPtr<UMaterialInstanceDynamic>* Found = PieceMaterials.Find(Key))
		{
			return *Found;
		}
		const TSharedPtr<FJsonObject>* Surfaces = nullptr;
		const TSharedPtr<FJsonObject>* Surface = nullptr;
		UMaterialInterface* Base = nullptr;
		FString Path;
		if (Data->TryGetObjectField(TEXT("surfaces"), Surfaces) && (*Surfaces)->TryGetObjectField(SurfaceName, Surface))
		{
			Path = (*Surface)->GetStringField(TEXT("material"));
			Base = LoadObject<UMaterialInterface>(nullptr, *Path);
		}
		if (Base)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
			const TSharedPtr<FJsonObject>* Scalars = nullptr;
			if ((*Surface)->TryGetObjectField(TEXT("scalars"), Scalars))
			{
				for (const auto& Pair : (*Scalars)->Values)
				{
					double Value = 0.0;
					if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(Value))
					{
						Material->SetScalarParameterValue(FName(*FString(Pair.Key)), static_cast<float>(Value));
					}
				}
			}
			FString SurfaceTint;
			if (Tint.IsEmpty() && (*Surface)->TryGetStringField(TEXT("tint"), SurfaceTint))
			{
				Tint = SurfaceTint;
			}
			if (!Tint.IsEmpty())
			{
				Material->SetVectorParameterValue(TEXT("Tint"), FLinearColor(FColor::FromHex(Tint)));
			}
			PieceMaterials.Add(Key, Material);
			return Material;
		}
		// Warn once per surface, then give each of its pieces its own graybox colour.
		MissingSurfaces.Add(SurfaceName);
		UE_LOG(LogSGBlockout, Warning, TEXT("Surface %s: material %s not found (is /Game/Materials cooked?); using the graybox colours."), *SurfaceName, *Path);
	}

	if (const TObjectPtr<UMaterialInstanceDynamic>* Found = PieceMaterials.Find(ColorHex))
	{
		return *Found;
	}
	UMaterialInstanceDynamic* Material = nullptr;
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, BlockoutShapeMaterialPath))
	{
		Material = UMaterialInstanceDynamic::Create(Base, this);
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(ColorHex)));
	}
	PieceMaterials.Add(ColorHex, Material);
	return Material;
}

void USGBlockoutSubsystem::SpawnStarts(UWorld& World)
{
	const TArray<TSharedPtr<FJsonValue>>* Starts = nullptr;
	if (!Data->TryGetArrayField(TEXT("starts"), Starts))
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Index = 0; Index < Starts->Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> S = (*Starts)[Index]->AsObject();
		const FVector Location(GetNum(S, TEXT("x")) * CmPerM, GetNum(S, TEXT("y")) * CmPerM, GetNum(S, TEXT("z")) * CmPerM + 100.f);
		APlayerStart* Start = World.SpawnActor<APlayerStart>(Location, FRotator(0, GetNum(S, TEXT("yaw")), 0), Params);
		if (!Start)
		{
			continue;
		}
		// Join order alternates West / East (ASGGameMode picks starts by sorted tag).
		Start->PlayerStartTag = *FString::Printf(TEXT("Start%02d"), Index);
	}
}

void USGBlockoutSubsystem::SpawnStations(UWorld& World)
{
	const TArray<TSharedPtr<FJsonValue>>* Stations = nullptr;
	if (!Data->TryGetArrayField(TEXT("stations"), Stations))
	{
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *Stations)
	{
		const TSharedPtr<FJsonObject> S = Value->AsObject();
		if (!S.IsValid())
		{
			continue;
		}
		FSGCrewStationConfig Config;
		Config.Id = FName(*S->GetStringField(TEXT("id")));
		Config.Label = S->GetStringField(TEXT("label"));
		Config.HoldSeconds = GetNum(S, TEXT("holdSeconds"), Config.HoldSeconds);
		Config.TravelSeconds = GetNum(S, TEXT("travelSeconds"), Config.TravelSeconds);
		Config.LockoutSeconds = GetNum(S, TEXT("lockoutSeconds"), Config.LockoutSeconds);
		Config.AbortLockoutSeconds = GetNum(S, TEXT("abortLockoutSeconds"), Config.AbortLockoutSeconds);
		Config.ReachCm = GetNum(S, TEXT("reach"), Config.ReachCm / CmPerM) * CmPerM;
		Config.AudibleCm = GetNum(S, TEXT("audible"), Config.AudibleCm / CmPerM) * CmPerM;
		const TArray<TSharedPtr<FJsonValue>>* Chains = nullptr;
		if (S->TryGetArrayField(TEXT("chains"), Chains))
		{
			for (const TSharedPtr<FJsonValue>& Chain : *Chains)
			{
				Config.Chains.Add(GetVec3(Chain->AsArray()) * CmPerM);
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Doorway = nullptr;
		if (S->TryGetArrayField(TEXT("doorway"), Doorway) && Doorway->Num() == 2)
		{
			Config.DoorwayMin = GetVec3((*Doorway)[0]->AsArray()) * CmPerM;
			Config.DoorwayMax = GetVec3((*Doorway)[1]->AsArray()) * CmPerM;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASGCrewStation* Station = World.SpawnActor<ASGCrewStation>(Config.DoorwayMin, FRotator::ZeroRotator, Params);
		Station->Configure(Config);
		CachedStations.Add(Config.Id, Station);
	}
}

ASGCrewStation* USGBlockoutSubsystem::GetStation(FName Id) const
{
	TWeakObjectPtr<ASGCrewStation>& Cached = CachedStations.FindOrAdd(Id);
	if (!Cached.IsValid())
	{
		// On a client the station arrives by replication some time after the pieces are built.
		Cached = ASGCrewStation::FindById(GetWorld(), Id);
	}
	return Cached.Get();
}

void USGBlockoutSubsystem::SetAllStations(bool bShut)
{
	TSet<FName> Done;
	for (const FStationMover& Mover : StationMovers)
	{
		if (!Done.Contains(Mover.StationId))
		{
			Done.Add(Mover.StationId);
			if (ASGCrewStation* Station = GetStation(Mover.StationId))
			{
				Station->SetStateImmediate(bShut);
			}
		}
	}
}

void USGBlockoutSubsystem::RestartEarlyPlayers(UWorld& World)
{
	// A local player (standalone, PIE, listen host) logs in before the world begins play, so its pawn
	// spawned before this graybox or its starts existed: at the world origin, outside the map, with
	// that spot cached as its start. Respawn such players at the new starts. Remote clients join
	// later and are unaffected.
	AGameModeBase* GameMode = World.GetAuthGameMode();
	if (!GameMode)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || Cast<APlayerStart>(PC->StartSpot.Get()))
		{
			continue;
		}
		if (APawn* Old = PC->GetPawn())
		{
			PC->UnPossess();
			Old->Destroy();
		}
		PC->StartSpot = nullptr;
		GameMode->RestartPlayer(PC);
		UE_LOG(LogSGBlockout, Log, TEXT("Respawned %s at %s (it joined before the graybox was built)."), *PC->GetName(),
			PC->GetPawn() ? *PC->GetPawn()->GetActorLocation().ToCompactString() : TEXT("nowhere"));
	}
}

void USGBlockoutSubsystem::SpawnLights(UWorld& World)
{
	const TArray<TSharedPtr<FJsonValue>>* Lights = nullptr;
	if (!Data->TryGetArrayField(TEXT("lights"), Lights))
	{
		return;
	}
	const TSharedPtr<FJsonObject>* Environment = nullptr;
	const bool bFittings = Data->TryGetObjectField(TEXT("environment"), Environment);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const TSharedPtr<FJsonValue>& Value : *Lights)
	{
		const TArray<TSharedPtr<FJsonValue>>& L = Value->AsArray();
		if (L.Num() < 4)
		{
			continue;
		}
		const FVector Location(L[0]->AsNumber() * CmPerM, L[1]->AsNumber() * CmPerM, L[2]->AsNumber() * CmPerM);
		if (bFittings)
		{
			SGEnvironment::SpawnFitting(World, *Environment, Location, L[3]->AsNumber() * CmPerM);
		}
		else if (APointLight* Light = World.SpawnActor<APointLight>(Location, FRotator::ZeroRotator, Params))
		{
			UPointLightComponent* Comp = Cast<UPointLightComponent>(Light->GetLightComponent());
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetIntensityUnits(ELightUnits::Lumens);
			Comp->SetIntensity(3000.f);
			Comp->SetAttenuationRadius(L[3]->AsNumber() * CmPerM);
			Comp->SetCastShadows(false);
		}
	}
}

bool USGBlockoutSubsystem::SpawnNavigation(UWorld& World)
{
	// A navmesh bounds volume normally takes its size from an editor-built brush, which runtime-built
	// maps don't have. Its bounds are the union of its components' bounds, so a box component sized
	// to the blockout gives it the right extent. With Dynamic runtime generation (DefaultEngine.ini)
	// the navmesh then builds, and rebuilds the tiles the Shift's moving parts touch.
	const TArray<TSharedPtr<FJsonValue>>* Bounds = nullptr;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
	if (!NavSys || !Data->TryGetArrayField(TEXT("navBounds"), Bounds) || Bounds->Num() != 2)
	{
		return false;
	}
	const FBox Box(GetVec3((*Bounds)[0]->AsArray()) * CmPerM, GetVec3((*Bounds)[1]->AsArray()) * CmPerM);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANavMeshBoundsVolume* Volume = World.SpawnActor<ANavMeshBoundsVolume>(Box.GetCenter(), FRotator::ZeroRotator, Params);
	UBoxComponent* Extent = NewObject<UBoxComponent>(Volume, TEXT("BlockoutBounds"));
	Extent->SetupAttachment(Volume->GetRootComponent());
	Extent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Extent->SetCanEverAffectNavigation(false);
	Extent->SetBoxExtent(Box.GetExtent());
	Extent->RegisterComponent();
	NavSys->OnNavigationBoundsUpdated(Volume);
	// The nav system creates the navmesh for the configured agent (DefaultEngine.ini SupportedAgents).
	const ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
	UE_LOG(LogSGBlockout, Log, TEXT("Navigation: bounds %s, nav data %s."), *Volume->GetComponentsBoundingBox(true).ToString(),
		NavData ? *NavData->GetName() : TEXT("not created yet"));
	return true;
}

ASGShiftDirector* USGBlockoutSubsystem::GetDirector() const
{
	if (!CachedDirector.IsValid())
	{
		CachedDirector = ASGShiftDirector::Find(GetWorld());
	}
	return CachedDirector.Get();
}

void USGBlockoutSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateMovers(false);
}

void USGBlockoutSubsystem::UpdateMovers(bool bForce)
{
	const ASGShiftDirector* Director = GetDirector();
	for (FMover& Mover : Movers)
	{
		AActor* Actor = Mover.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		const float Alpha = Director ? Director->GetStepAlpha(Mover.Start, Mover.Duration) : 0.f;
		if (bForce || Alpha != Mover.LastAlpha)
		{
			Mover.LastAlpha = Alpha;
			Actor->SetActorLocation(Mover.CalmLocation + Mover.Offset * Alpha);
		}
	}
	for (FStationMover& Mover : StationMovers)
	{
		AActor* Actor = Mover.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		const ASGCrewStation* Station = GetStation(Mover.StationId);
		const float Alpha = Station ? Station->GetShutAlpha() : 0.f;
		if (bForce || Alpha != Mover.LastAlpha)
		{
			Mover.LastAlpha = Alpha;
			Actor->SetActorLocation(Mover.OpenLocation + Mover.Offset * Alpha);
			// A moving door does not sweep, so it must not catch a player half way down: it blocks
			// players only once it is seated shut, when the station moves anyone in the doorway out.
			// It stops bullets and sight wherever it is.
			if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
			{
				Root->SetCollisionResponseToChannel(ECC_Pawn, Alpha >= 1.f ? ECR_Block : ECR_Ignore);
			}
		}
	}
}

float USGBlockoutSubsystem::GetWaterTopZ() const
{
	const ASGShiftDirector* Director = GetDirector();
	const float Alpha = Director ? Director->GetStepAlpha(Water.Start, Water.Duration) : 0.f;
	return FMath::Lerp(Water.CalmTop, Water.SurgeTop, Alpha);
}

float USGBlockoutSubsystem::GetWaterDepthAt(const FVector& FeetLocation) const
{
	if (!bBuilt || Water.Rects.IsEmpty())
	{
		return 0.f;
	}
	const FVector2D P(FeetLocation.X, FeetLocation.Y);
	if (!Water.Rects.ContainsByPredicate([&P](const FBox2D& R) { return R.IsInside(P); }))
	{
		return 0.f;
	}
	const float Top = GetWaterTopZ();
	// Feet above the surface (on a ledge, the bridge or a stair) are dry; wading depth is measured
	// from the channel or basin floor, the same everywhere in the water.
	return FeetLocation.Z < Top - 5.f ? FMath::Max(0.f, Top - Water.FloorZ) : 0.f;
}

// ---------------------------------------------------------------------------
// Route measurement

FVector USGBlockoutSubsystem::PointCm(const FString& Name) const
{
	const TSharedPtr<FJsonObject>* Points = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* P = nullptr;
	if (Data.IsValid() && Data->TryGetObjectField(TEXT("points"), Points) && (*Points)->TryGetArrayField(Name, P))
	{
		// Points name the floor they stand on; navigation queries use capsule-centre height.
		return GetVec3(*P) * CmPerM + FVector(0, 0, 90.f);
	}
	UE_LOG(LogSGBlockout, Error, TEXT("Unknown route point %s"), *Name);
	return FVector::ZeroVector;
}

bool USGBlockoutSubsystem::EnsureNavigation()
{
	// The navmesh is only built when something needs it (route measurement and bots), so matches
	// without either don't pay for building it and for rebuilding tiles during the Shift.
	UWorld* World = GetWorld();
	if (!bBuilt || !World || World->GetNetMode() == NM_Client)
	{
		return false;
	}
	if (!bNavigationSpawned)
	{
		bNavigationSpawned = SpawnNavigation(*World);
	}
	return bNavigationSpawned;
}

void USGBlockoutSubsystem::GetNamedPoints(TArray<FVector>& OutPoints) const
{
	const TSharedPtr<FJsonObject>* Points = nullptr;
	if (!Data.IsValid() || !Data->TryGetObjectField(TEXT("points"), Points))
	{
		return;
	}
	for (const auto& Point : (*Points)->Values)
	{
		const TArray<TSharedPtr<FJsonValue>>* P = nullptr;
		if (Point.Value.IsValid() && Point.Value->TryGetArray(P) && P->Num() == 3)
		{
			OutPoints.Add(GetVec3(*P) * CmPerM);
		}
	}
}

void USGBlockoutSubsystem::MeasureRoutes(bool bQuitWhenDone)
{
	UWorld* World = GetWorld();
	if (!bBuilt || !World || World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogSGBlockout, Warning, TEXT("sg.Blockout.Routes needs a built blockout on a server or standalone game."));
		return;
	}
	EnsureNavigation();
	bQuitAfterRoutes = bQuitWhenDone;
	RouteStage = 0;
	RouteStageStart = FPlatformTime::Seconds();
	if (ASGShiftDirector* Director = GetDirector())
	{
		Director->SetStateImmediate(false);
	}
	SetAllStations(false);
	UpdateMovers(true);
	World->GetTimerManager().SetTimer(RouteTimer, FTimerDelegate::CreateUObject(this, &USGBlockoutSubsystem::RouteStep), 0.5f, true);
}

void USGBlockoutSubsystem::RouteStep()
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!NavSys)
	{
		UE_LOG(LogSGBlockout, Error, TEXT("ROUTE no navigation system in this world."));
		if (World)
		{
			World->GetTimerManager().ClearTimer(RouteTimer);
		}
		return;
	}
	// Let the movers settle and the dirty navmesh tiles rebuild before measuring: wait until nothing
	// is building and the tile count has held for one poll.
	const double Waited = FPlatformTime::Seconds() - RouteStageStart;
	const ARecastNavMesh* NavMesh = Cast<ARecastNavMesh>(NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate));
	const int32 Tiles = NavMesh ? NavMesh->GetNavMeshTilesCount() : 0;
	const bool bSettled = Waited >= 5.0 && Tiles > 0 && Tiles == LastTileCount && !NavSys->IsNavigationBuildInProgress();
	LastTileCount = Tiles;
	if (!bSettled)
	{
		if (Waited < 180.0)
		{
			return;
		}
		UE_LOG(LogSGBlockout, Error, TEXT("ROUTE navigation not settled after 180 s; measuring anyway."));
	}
	UE_LOG(LogSGBlockout, Log, TEXT("ROUTE navmesh %s settled after %.1f s: %d tiles, agent radius %.0f height %.0f step %.0f."),
		NavMesh ? *NavMesh->GetName() : TEXT("none"), Waited, Tiles, NavMesh ? NavMesh->AgentRadius : 0.f, NavMesh ? NavMesh->AgentHeight : 0.f,
		NavMesh ? NavMesh->GetAgentMaxStepHeight(ENavigationDataResolution::Default) : 0.f);

	if (RouteStage == 0)
	{
		MeasureAllRoutes(TEXT("Calm"));
		RouteStage = 1;
		RouteStageStart = FPlatformTime::Seconds();
		if (ASGShiftDirector* Director = GetDirector())
		{
			Director->SetStateImmediate(true);
		}
		UpdateMovers(true);
		return;
	}

	if (RouteStage == 1)
	{
		MeasureAllRoutes(TEXT("Surge"));
		if (ASGShiftDirector* Director = GetDirector())
		{
			Director->SetStateImmediate(false);
		}
		if (!StationMovers.IsEmpty())
		{
			// Once more in Calm with every crew station shut (TIDEWALL.md 11.4): the routes that used a
			// station's doorway now show the way round.
			RouteStage = 2;
			RouteStageStart = FPlatformTime::Seconds();
			SetAllStations(true);
			UpdateMovers(true);
			return;
		}
	}
	else
	{
		MeasureAllRoutes(TEXT("CalmStationsShut"));
		SetAllStations(false);
	}
	UpdateMovers(true);
	World->GetTimerManager().ClearTimer(RouteTimer);
	RouteStage = -1;
	UE_LOG(LogSGBlockout, Log, TEXT("ROUTE done."));
	if (bQuitAfterRoutes && !GIsEditor)
	{
		FPlatformMisc::RequestExit(false, TEXT("sg.Blockout.Routes quit"));
	}
}

void USGBlockoutSubsystem::MeasureAllRoutes(const TCHAR* StateName)
{
	const TArray<TSharedPtr<FJsonValue>>* Routes = nullptr;
	if (!Data->TryGetArrayField(TEXT("routes"), Routes))
	{
		return;
	}
	const bool bSurge = FCString::Strcmp(StateName, TEXT("Surge")) == 0;
	FString Dump = TEXT("[\n");
	UE_LOG(LogSGBlockout, Log, TEXT("ROUTE state=%s (doc model: sprint %.1f m/s, stairs and ramps x%.2f, wading %.0f/%.0f m/s; game: sprint %.1f m/s on the flat distance)"),
		StateName, DocSprint, DocStairFactor, WadeShallow, WadeDeep, 6.8f);
	for (const TSharedPtr<FJsonValue>& Value : *Routes)
	{
		const TSharedPtr<FJsonObject> Route = Value->AsObject();
		const FString Name = Route->GetStringField(TEXT("name"));
		const TArray<TSharedPtr<FJsonValue>>& Via = Route->GetArrayField(TEXT("via"));
		float Length = 0.f, DocSeconds = 0.f, GameSeconds = 0.f;
		bool bPartial = false;
		bool bOk = true;
		FString Legs;
		for (int32 Leg = 0; Leg + 1 < Via.Num(); ++Leg)
		{
			float L = 0.f, Ds = 0.f, Gs = 0.f;
			bool bLegPartial = false;
			bOk &= MeasureLeg(PointCm(Via[Leg]->AsString()), PointCm(Via[Leg + 1]->AsString()), L, Ds, Gs, bLegPartial);
			bPartial |= bLegPartial;
			Legs += FString::Printf(TEXT("%s%.1f%s"), Leg ? TEXT("+") : TEXT(""), L, bLegPartial ? TEXT("(partial)") : TEXT(""));
			Dump += FString::Printf(TEXT(" {\"route\": \"%s\", \"leg\": %d, \"lengthM\": %.2f, \"docModelS\": %.2f, \"gameS\": %.2f, \"partial\": %s, \"points\": ["),
				*Name, Leg, L, Ds, Gs, bLegPartial ? TEXT("true") : TEXT("false"));
			for (int32 P = 0; P < LastLegPoints.Num(); ++P)
			{
				const FVector& V = LastLegPoints[P];
				Dump += FString::Printf(TEXT("%s[%.2f, %.2f, %.2f]"), P ? TEXT(", ") : TEXT(""), V.X / CmPerM, V.Y / CmPerM, V.Z / CmPerM);
			}
			Dump += TEXT("]},\n");
			LastLegPoints.Reset();
			Length += L;
			DocSeconds += Ds;
			GameSeconds += Gs;
		}
		double DocValue = 0.0;
		const FString DocField = bSurge ? TEXT("docSurge") : TEXT("docCalm");
		const FString Doc = Route->TryGetNumberField(DocField, DocValue) ? FString::Printf(TEXT("%.0f"), DocValue) : TEXT("-");
		if (!bOk)
		{
			UE_LOG(LogSGBlockout, Log, TEXT("ROUTE state=%s route=\"%s\" result=no-path doc=%s"), StateName, *Name, *Doc);
			continue;
		}
		UE_LOG(LogSGBlockout, Log, TEXT("ROUTE state=%s route=\"%s\" lengthM=%.1f docModelS=%.1f gameS=%.1f doc=%s%s legsM=%s"),
			StateName, *Name, Length, DocSeconds, GameSeconds, *Doc, bPartial ? TEXT(" PARTIAL") : TEXT(""), *Legs);
	}
	Dump.RemoveFromEnd(TEXT(",\n"));
	Dump += TEXT("\n]\n");
	const FString DumpFile = FPaths::ProjectSavedDir() / TEXT("Blockout") / FString::Printf(TEXT("routes-%s.json"), StateName);
	FFileHelper::SaveStringToFile(Dump, *DumpFile);
	UE_LOG(LogSGBlockout, Log, TEXT("ROUTE paths saved to %s"), *DumpFile);
}

bool USGBlockoutSubsystem::MeasureLeg(const FVector& From, const FVector& To, float& OutLengthM, float& OutDocSeconds, float& OutGameSeconds, bool& bOutPartial) const
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		return false;
	}
	FNavLocation Start, End;
	const FVector Extent(150.f, 150.f, 250.f);
	if (!NavSys->ProjectPointToNavigation(From, Start, Extent) || !NavSys->ProjectPointToNavigation(To, End, Extent))
	{
		UE_LOG(LogSGBlockout, Warning, TEXT("ROUTE point off the navmesh: %s or %s"), *From.ToCompactString(), *To.ToCompactString());
		return false;
	}
	UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Start.Location, End.Location);
	if (!Path || !Path->IsValid() || Path->PathPoints.Num() < 2)
	{
		return false;
	}
	bOutPartial = Path->IsPartial();
	LastLegPoints = Path->PathPoints;

	// Walk the path in short steps, reading the real floor under each one, so stairs, ramps and
	// water are timed where they are rather than from the straight lines between path corners.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	// The floor under a sample: trace down from just above the sample and from just above the higher
	// end of its segment, and keep the hit nearer the sample's expected floor height. The first misses
	// a ramp when the straight line between path corners cuts below it; the second can land on a
	// roof over the path. Between them one finds the floor the path is on.
	float TraceTopZ = TNumericLimits<float>::Lowest();
	auto FloorAt = [World, &Objects, &TraceTopZ](const FVector& P) -> FVector
	{
		const float ExpectedZ = P.Z - 90.f;
		FVector Best = FVector(P.X, P.Y, ExpectedZ);
		float BestError = TNumericLimits<float>::Max();
		for (const float TopZ : { P.Z, FMath::Max(P.Z, TraceTopZ) })
		{
			FHitResult Hit;
			if (World->LineTraceSingleByObjectType(Hit, FVector(P.X, P.Y, TopZ + 60.f), P - FVector(0, 0, 400.f), Objects))
			{
				const float Error = FMath::Abs(Hit.ImpactPoint.Z - ExpectedZ);
				if (Error < BestError)
				{
					BestError = Error;
					Best = Hit.ImpactPoint;
				}
			}
		}
		return Best;
	};

	float LengthCm = 0.f, DocS = 0.f, GameS = 0.f;
	FVector Prev = FloorAt(Path->PathPoints[0]);
	for (int32 I = 1; I < Path->PathPoints.Num(); ++I)
	{
		const FVector A = Path->PathPoints[I - 1], B = Path->PathPoints[I];
		TraceTopZ = FMath::Max(A.Z, B.Z);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(A, B) / 50.f));
		for (int32 S = 1; S <= Steps; ++S)
		{
			const FVector Cur = FloorAt(FMath::Lerp(A, B, float(S) / Steps));
			const float Flat = FVector::Dist2D(Prev, Cur) / CmPerM;
			const float Rise = FMath::Abs(Cur.Z - Prev.Z) / CmPerM;
			const float Seg = FMath::Sqrt(Flat * Flat + Rise * Rise);
			const bool bSlope = Flat > KINDA_SMALL_NUMBER && Rise / Flat > 0.1f;
			const float Depth = GetWaterDepthAt(Cur + FVector(0, 0, 1.f)) / CmPerM;
			const float WadeSpeed = Depth > 0.9f ? WadeDeep : Depth > 0.5f ? WadeShallow : 0.f;
			LengthCm += Seg * CmPerM;
			DocS += WadeSpeed > 0.f ? Seg / WadeSpeed : Seg / (DocSprint * (bSlope ? DocStairFactor : 1.f));
			GameS += WadeSpeed > 0.f ? Flat / WadeSpeed : Flat / 6.8f;
			Prev = Cur;
		}
	}
	OutLengthM = LengthCm / CmPerM;
	OutDocSeconds = DocS;
	OutGameSeconds = GameS;
	return true;
}

// ---------------------------------------------------------------------------
// Screenshots

void USGBlockoutSubsystem::TakePhotos(const FString& Label)
{
	UWorld* World = GetWorld();
	if (!bBuilt || !World || World->GetNetMode() != NM_Standalone)
	{
		UE_LOG(LogSGBlockout, Warning, TEXT("sg.Blockout.Photo needs a built blockout in a standalone game."));
		return;
	}
	PhotoLabel = Label;
	PhotoIndex = 0;
	if (ASGShiftDirector* Director = GetDirector())
	{
		Director->SetStateImmediate(Label.Equals(TEXT("surge"), ESearchCase::IgnoreCase));
	}
	// A label with "shut" in it (e.g. sg.Blockout.Photo calm-shut) photographs the crew stations shut.
	SetAllStations(Label.Contains(TEXT("shut")));
	UpdateMovers(true);
	World->GetTimerManager().SetTimer(PhotoTimer, FTimerDelegate::CreateUObject(this, &USGBlockoutSubsystem::PhotoStep), 3.f, false);
}

void USGBlockoutSubsystem::PhotoStep()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Views = nullptr;
	if (!PC || !Data->TryGetArrayField(TEXT("views"), Views))
	{
		return;
	}

	// Each view: place the camera, wait for streaming and lighting to settle, then save.
	const int32 ViewIndex = PhotoIndex / 2;
	const bool bShoot = PhotoIndex % 2 == 1;
	if (ViewIndex >= Views->Num())
	{
		for (const TWeakObjectPtr<AActor>& Roof : Roofs)
		{
			if (Roof.IsValid())
			{
				Roof->SetActorHiddenInGame(false);
			}
		}
		UE_LOG(LogSGBlockout, Log, TEXT("PHOTO %s done."), *PhotoLabel);
		if (SGBlockoutCVars::PhotosOnStart > 0)
		{
			if (PhotoLabel == TEXT("calm") && SGBlockoutCVars::PhotosOnStart != 2)
			{
				TakePhotos(TEXT("surge"));
			}
			else if (!GIsEditor)
			{
				FPlatformMisc::RequestExit(false, TEXT("sg.Blockout.PhotosOnStart"));
			}
		}
		return;
	}
	const TSharedPtr<FJsonObject> View = (*Views)[ViewIndex]->AsObject();
	const FString ViewName = View->GetStringField(TEXT("name"));
	if (!SGBlockoutCVars::PhotoViews.IsEmpty())
	{
		TArray<FString> Wanted;
		SGBlockoutCVars::PhotoViews.ParseIntoArray(Wanted, TEXT("+"));
		if (!Wanted.Contains(ViewName))
		{
			PhotoIndex = (ViewIndex + 1) * 2;
			PhotoStep();
			return;
		}
	}
	if (bShoot)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Blockout") / FString::Printf(TEXT("%s-%s.png"), *ViewName, *PhotoLabel);
		FScreenshotRequest::RequestScreenshot(File, false, false);
		const double Elapsed = FPlatformTime::Seconds() - PhotoStartSeconds;
		const double Fps = Elapsed > 0.0 ? static_cast<double>(GFrameCounter - PhotoStartFrame) / Elapsed : 0.0;
		UE_LOG(LogSGBlockout, Log, TEXT("PHOTO %s (%.1f fps while settling)"), *File, Fps);
	}
	else
	{
		ACameraActor* Camera = Cast<ACameraActor>(PhotoCamera.Get());
		if (!Camera)
		{
			Camera = World->SpawnActor<ACameraActor>();
			PhotoCamera = Camera;
		}
		const bool bTop = View->GetBoolField(TEXT("top"));
		Camera->SetActorLocationAndRotation(
			FVector(GetNum(View, TEXT("x")), GetNum(View, TEXT("y")), GetNum(View, TEXT("z"))) * CmPerM,
			FRotator(GetNum(View, TEXT("pitch")), GetNum(View, TEXT("yaw")), 0.f));
		Camera->GetCameraComponent()->SetFieldOfView(bTop ? 34.f : 90.f);
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		for (const TWeakObjectPtr<AActor>& Roof : Roofs)
		{
			if (Roof.IsValid())
			{
				Roof->SetActorHiddenInGame(bTop);
			}
		}
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->SetActorHiddenInGame(true);
		}
		if (AHUD* Hud = PC->GetHUD())
		{
			Hud->bShowHUD = false;
		}
		PC->SetViewTargetWithBlend(Camera);
		PhotoStartFrame = GFrameCounter;
		PhotoStartSeconds = FPlatformTime::Seconds();
	}
	++PhotoIndex;
	World->GetTimerManager().SetTimer(PhotoTimer, FTimerDelegate::CreateUObject(this, &USGBlockoutSubsystem::PhotoStep), bShoot ? 0.5f : FMath::Max(0.5f, SGBlockoutCVars::PhotoSettleSeconds), false);
}
