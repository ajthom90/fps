#include "SGRainActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TextureResource.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGRain, Log, All);

namespace
{
	const TCHAR* RainCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* RainMaterialPath = TEXT("/Game/Materials/M_SG_Rain.M_SG_Rain");
	constexpr float CellCm = 25.f;
	// Heights in the cover map are 8 bits over this range (16 cm steps).
	constexpr float CoverMinCm = -1000.f;
	constexpr float CoverRangeCm = 4000.f;
	// Above this the camera is a map overview (the top-down photo), not somebody standing in the rain.
	constexpr float MaxCameraZCm = 6000.f;

	float RainScale = -1.f;
#if !UE_BUILD_SHIPPING
	// Not in Shipping: rain is the same for every player, so nobody may switch theirs off.
	FAutoConsoleVariableRef CVarRain(TEXT("sg.Rain"), RainScale,
		TEXT("Test only: scales the falling rain's intensity (0 hides it). -1: as the map's environment table says."));
#endif

	float RainNum(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float Default)
	{
		double Value = Default;
		return Obj.IsValid() && Obj->TryGetNumberField(Field, Value) ? static_cast<float>(Value) : Default;
	}
}

ASGRainActor::ASGRainActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the camera manager has placed this frame's view.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetReplicates(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void ASGRainActor::BuildCoverMap(const TArray<TSharedPtr<FJsonValue>>& Boxes, FLinearColor& OutRect, FLinearColor& OutZ)
{
	struct FCover
	{
		FBox2D Rect;
		float Low = 0.f, High = 0.f;   // cm; a ramp's top runs from Low to High along Rise
		FVector2D Rise = FVector2D::ZeroVector;
	};
	TArray<FCover> Covers;
	FBox2D Bounds(ForceInit);
	for (const TSharedPtr<FJsonValue>& Value : Boxes)
	{
		const TSharedPtr<FJsonObject> Box = Value->AsObject();
		if (!Box.IsValid())
		{
			continue;
		}
		const FString Kind = Box->GetStringField(TEXT("kind"));
		// Drawn-only detail is thin, water and the sea are not cover, and the Shift's moving parts move.
		if (Kind == TEXT("detail") || Kind == TEXT("water") || Kind == TEXT("landmark") || Box->HasField(TEXT("mover")))
		{
			continue;
		}
		FCover Cover;
		const FVector2D Min(RainNum(Box, TEXT("x"), 0.f) * 100.f, RainNum(Box, TEXT("y"), 0.f) * 100.f);
		Cover.Rect = FBox2D(Min, Min + FVector2D(RainNum(Box, TEXT("w"), 0.f), RainNum(Box, TEXT("h"), 0.f)) * 100.f);
		Cover.High = RainNum(Box, TEXT("z1"), 0.f) * 100.f;
		Cover.Low = Cover.High;
		const TSharedPtr<FJsonObject>* Ramp = nullptr;
		if (Box->TryGetObjectField(TEXT("ramp"), Ramp))
		{
			const FString Rise = (*Ramp)->GetStringField(TEXT("rise"));
			Cover.Low = RainNum(Box, TEXT("z0"), 0.f) * 100.f;
			Cover.Rise = Rise == TEXT("+x") ? FVector2D(1, 0) : Rise == TEXT("-x") ? FVector2D(-1, 0) : Rise == TEXT("+y") ? FVector2D(0, 1) : FVector2D(0, -1);
		}
		Covers.Add(Cover);
		Bounds += Cover.Rect;
	}
	if (Covers.IsEmpty())
	{
		return;
	}

	const int32 Width = FMath::Clamp(FMath::CeilToInt32(Bounds.GetSize().X / CellCm), 1, 2048);
	const int32 Height = FMath::Clamp(FMath::CeilToInt32(Bounds.GetSize().Y / CellCm), 1, 2048);
	TArray<uint8> Cells;
	Cells.SetNumZeroed(Width * Height);
	for (const FCover& Cover : Covers)
	{
		const int32 X0 = FMath::Clamp(FMath::FloorToInt32((Cover.Rect.Min.X - Bounds.Min.X) / CellCm), 0, Width - 1);
		const int32 X1 = FMath::Clamp(FMath::CeilToInt32((Cover.Rect.Max.X - Bounds.Min.X) / CellCm), 0, Width);
		const int32 Y0 = FMath::Clamp(FMath::FloorToInt32((Cover.Rect.Min.Y - Bounds.Min.Y) / CellCm), 0, Height - 1);
		const int32 Y1 = FMath::Clamp(FMath::CeilToInt32((Cover.Rect.Max.Y - Bounds.Min.Y) / CellCm), 0, Height);
		const FVector2D Size = Cover.Rect.GetSize();
		for (int32 Y = Y0; Y < Y1; ++Y)
		{
			for (int32 X = X0; X < X1; ++X)
			{
				float Top = Cover.High;
				if (!Cover.Rise.IsZero())
				{
					const FVector2D P = Bounds.Min + FVector2D(X + 0.5f, Y + 0.5f) * CellCm - Cover.Rect.Min;
					float Along = Cover.Rise.X != 0.f ? P.X / FMath::Max(1.f, Size.X) : P.Y / FMath::Max(1.f, Size.Y);
					Along = Cover.Rise.X + Cover.Rise.Y < 0.f ? 1.f - Along : Along;
					Top = FMath::Lerp(Cover.Low, Cover.High, FMath::Clamp(Along, 0.f, 1.f));
				}
				const uint8 Level = static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32((Top - CoverMinCm) / CoverRangeCm * 255.f), 0, 255));
				uint8& Cell = Cells[Y * Width + X];
				Cell = FMath::Max(Cell, Level);
			}
		}
	}

	CoverMap = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!CoverMap)
	{
		return;
	}
	CoverMap->SRGB = false;
	CoverMap->CompressionSettings = TC_Masks;
	CoverMap->Filter = TF_Bilinear;
	CoverMap->AddressX = TA_Clamp;
	CoverMap->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = CoverMap->GetPlatformData()->Mips[0];
	uint8* Pixels = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		Pixels[Index * 4 + 0] = Pixels[Index * 4 + 1] = Pixels[Index * 4 + 2] = Cells[Index];
		Pixels[Index * 4 + 3] = 255;
	}
	Mip.BulkData.Unlock();
	CoverMap->UpdateResource();

	OutRect = FLinearColor(Bounds.Min.X, Bounds.Min.Y, 1.f / (Width * CellCm), 1.f / (Height * CellCm));
	OutZ = FLinearColor(CoverMinCm, CoverRangeCm, 0.f, 0.f);
	UE_LOG(LogSGRain, Log, TEXT("Rain cover map: %d x %d cells of %.0f cm from %d pieces."), Width, Height, CellCm, Covers.Num());
}

void ASGRainActor::Configure(const TSharedPtr<FJsonObject>& Rain, const TArray<TSharedPtr<FJsonValue>>& Boxes)
{
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, RainCylinderPath);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, RainMaterialPath);
	if (!Cylinder || !Base)
	{
		UE_LOG(LogSGRain, Warning, TEXT("No rain: %s or %s is missing (is /Game/Materials cooked?)."), RainCylinderPath, RainMaterialPath);
		return;
	}
	FLinearColor Rect(0, 0, 0, 0), Z(CoverMinCm, CoverRangeCm, 0, 0);
	BuildCoverMap(Boxes, Rect, Z);

	Intensity = RainNum(Rain, TEXT("intensity"), 1.f);
	const float HeightCm = RainNum(Rain, TEXT("heightM"), 24.f) * 100.f;
	FString Hex;
	const FLinearColor Color = Rain->TryGetStringField(TEXT("color"), Hex) ? FLinearColor(FColor::FromHex(Hex)) : FLinearColor(0.6f, 0.65f, 0.68f);

	// Each layer: [radius m, streak columns round the circle, streak length m, streak width mm, opacity].
	const TArray<TSharedPtr<FJsonValue>>* Layers = nullptr;
	if (!Rain->TryGetArrayField(TEXT("layers"), Layers))
	{
		return;
	}
	for (int32 Index = 0; Index < Layers->Num(); ++Index)
	{
		const TArray<TSharedPtr<FJsonValue>>& L = (*Layers)[Index]->AsArray();
		if (L.Num() < 5)
		{
			continue;
		}
		const float RadiusCm = L[0]->AsNumber() * 100.f;
		const float Columns = L[1]->AsNumber();
		UStaticMeshComponent* Shell = NewObject<UStaticMeshComponent>(this);
		Shell->SetupAttachment(RootComponent);
		Shell->SetMobility(EComponentMobility::Movable);
		Shell->SetStaticMesh(Cylinder);
		// The engine's cylinder is 100 cm across and 100 cm tall.
		Shell->SetRelativeScale3D(FVector(RadiusCm / 50.f, RadiusCm / 50.f, HeightCm / 100.f));
		Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shell->SetGenerateOverlapEvents(false);
		Shell->SetCanEverAffectNavigation(false);
		Shell->SetCastShadow(false);
		Shell->SetAffectDistanceFieldLighting(false);
		Shell->SetAffectDynamicIndirectLighting(false);
		Shell->SetVisibleInRayTracing(false);
		Shell->bVisibleInReflectionCaptures = false;
		Shell->bVisibleInRealTimeSkyCaptures = false;
		// Far layers first; they share a centre, so distance sorting cannot order them.
		Shell->SetTranslucentSortPriority(-Index - 1 + Layers->Num());
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
		Material->SetScalarParameterValue(TEXT("Columns"), Columns);
		Material->SetScalarParameterValue(TEXT("StreakLength"), L[2]->AsNumber());
		// The streak's half width as a share of its column.
		Material->SetScalarParameterValue(TEXT("StreakWidth"), L[3]->AsNumber() * 0.05f / FMath::Max(0.01f, UE_TWO_PI * RadiusCm / Columns));
		Material->SetScalarParameterValue(TEXT("Layer"), Index + 1.f);
		Material->SetScalarParameterValue(TEXT("Speed"), RainNum(Rain, TEXT("speedMps"), 9.f));
		Material->SetScalarParameterValue(TEXT("Slant"), RainNum(Rain, TEXT("slant"), 0.05f) * Columns / FMath::Max(0.01f, UE_TWO_PI * RadiusCm / 100.f));
		Material->SetScalarParameterValue(TEXT("HalfHeight"), HeightCm * 0.5f);
		Material->SetScalarParameterValue(TEXT("Brightness"), RainNum(Rain, TEXT("brightness"), 1.f));
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Material->SetVectorParameterValue(TEXT("CoverRect"), Rect);
		Material->SetVectorParameterValue(TEXT("CoverZ"), Z);
		if (CoverMap)
		{
			Material->SetTextureParameterValue(TEXT("CoverMap"), CoverMap);
		}
		Shell->SetMaterial(0, Material);
		Shell->RegisterComponent();
		Shells.Add(Shell);
		Materials.Add(Material);
		LayerOpacity.Add(L[4]->AsNumber());
	}
	UE_LOG(LogSGRain, Log, TEXT("Rain: %d layers, intensity %.2f."), Shells.Num(), Intensity);
}

void ASGRainActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();
	SetActorLocation(Camera);
	const float Scale = Camera.Z > MaxCameraZCm ? 0.f : (RainScale >= 0.f ? RainScale : 1.f) * Intensity;
	if (Scale != AppliedScale)
	{
		AppliedScale = Scale;
		for (int32 Index = 0; Index < Shells.Num(); ++Index)
		{
			Shells[Index]->SetVisibility(Scale > 0.f);
			// More rain is more streaks first, then brighter ones.
			Materials[Index]->SetScalarParameterValue(TEXT("Density"), FMath::Clamp(Scale * 0.3f, 0.f, 1.f));
			Materials[Index]->SetScalarParameterValue(TEXT("Opacity"), LayerOpacity[Index] * FMath::Clamp(Scale, 0.5f, 2.f));
		}
	}
}
