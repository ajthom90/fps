#include "SGTestRangeSubsystem.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "Components/SkyAtmosphereComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGTestRange, Log, All);

namespace
{
	const TCHAR* RangeCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* GridMaterialPath = TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial");
}

bool USGTestRangeSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void USGTestRangeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const FString MapName = UWorld::RemovePIEPrefix(InWorld.GetOutermost()->GetName());
	if (!TestRangeMaps.Contains(MapName))
	{
		return;
	}
	UE_LOG(LogSGTestRange, Log, TEXT("Building graybox test range on %s"), *MapName);

	// 60 x 60 m floor with 4 m walls.
	SpawnBlock(InWorld, FVector(0, 0, -50), FVector(6000, 6000, 100));
	SpawnBlock(InWorld, FVector(3050, 0, 200), FVector(100, 6200, 400));
	SpawnBlock(InWorld, FVector(-3050, 0, 200), FVector(100, 6200, 400));
	SpawnBlock(InWorld, FVector(0, 3050, 200), FVector(6200, 100, 400));
	SpawnBlock(InWorld, FVector(0, -3050, 200), FVector(6200, 100, 400));

	// Cover kept out of the central lane (y = 0) so the two duel spawns always see each other.
	SpawnBlock(InWorld, FVector(0, 700, 60), FVector(300, 120, 120));
	SpawnBlock(InWorld, FVector(0, -700, 60), FVector(300, 120, 120));
	SpawnBlock(InWorld, FVector(1500, 1200, 150), FVector(200, 200, 300));
	SpawnBlock(InWorld, FVector(-1500, 1200, 150), FVector(200, 200, 300));
	SpawnBlock(InWorld, FVector(1500, -1200, 150), FVector(200, 200, 300));
	SpawnBlock(InWorld, FVector(-1500, -1200, 150), FVector(200, 200, 300));
	// Raised platform with a ramp, for vertical movement.
	SpawnBlock(InWorld, FVector(0, 2200, 100), FVector(800, 600, 200));
	SpawnBlock(InWorld, FVector(-650, 2200, 50), FVector(600, 400, 20), FRotator(19.f, 0.f, 0.f));

	if (InWorld.GetNetMode() != NM_Client)
	{
		SpawnPlayerStarts(InWorld);
	}
	if (InWorld.GetNetMode() != NM_DedicatedServer)
	{
		SpawnGrayboxLighting(InWorld);
	}
}

void USGTestRangeSubsystem::SpawnBlock(UWorld& World, const FVector& Center, const FVector& SizeCm, const FRotator& Rotation)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, RangeCubePath);
	UMaterialInterface* Grid = LoadObject<UMaterialInterface>(nullptr, GridMaterialPath);
	if (!Cube)
	{
		UE_LOG(LogSGTestRange, Error, TEXT("Missing %s; is /Engine/BasicShapes cooked?"), RangeCubePath);
		return;
	}

	// Built locally on every machine and never replicated. Players stand on these blocks, so Character
	// Movement sends them as movement bases: the same name on every machine plus SetNetAddressable
	// lets the server and clients resolve each other's references by name.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Name = *FString::Printf(TEXT("SGTestRangeBlock_%02d"), NextBlockIndex++);
	Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Required_Fatal;
	AStaticMeshActor* Block = World.SpawnActor<AStaticMeshActor>(Center, Rotation, Params);
	Block->SetReplicates(false);
	Block->SetNetAddressable();
	UStaticMeshComponent* Mesh = Block->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(Cube);
	Mesh->SetWorldScale3D(SizeCm / 100.f);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	if (Grid)
	{
		Mesh->SetMaterial(0, Grid);
	}
}

void USGTestRangeSubsystem::SpawnPlayerStarts(UWorld& World)
{
	struct FStart { FVector Location; float Yaw; };
	const FStart Starts[] = {
		{ FVector(-750, 0, 100), 0.f },     // duel pair, 15 m apart on the open lane
		{ FVector(750, 0, 100), 180.f },
		{ FVector(-2400, -2400, 100), 45.f },
		{ FVector(2400, 2400, 100), -135.f },
		{ FVector(-2400, 2400, 100), -45.f },
		{ FVector(2400, -2400, 100), 135.f },
	};
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Starts); ++Index)
	{
		APlayerStart* Start = World.SpawnActor<APlayerStart>(Starts[Index].Location, FRotator(0, Starts[Index].Yaw, 0), Params);
		Start->PlayerStartTag = *FString::Printf(TEXT("Start%02d"), Index);
	}
}

void USGTestRangeSubsystem::SpawnGrayboxLighting(UWorld& World)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ADirectionalLight* Sun = World.SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-42.f, 35.f, 0.f), Params))
	{
		UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensity(8.f);
		Light->SetAtmosphereSunLight(true);
	}
	World.SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (ASkyLight* Sky = World.SpawnActor<ASkyLight>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		USkyLightComponent* Light = Sky->GetLightComponent();
		Light->SetMobility(EComponentMobility::Movable);
		Light->bRealTimeCapture = true;
		Light->SetIntensity(1.f);
		Light->RecaptureSky();
	}
	if (AExponentialHeightFog* Fog = World.SpawnActor<AExponentialHeightFog>(FVector(0, 0, -200), FRotator::ZeroRotator, Params))
	{
		Fog->GetComponent()->SetFogDensity(0.01f);
	}
}
