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
#include "SGShiftDirector.h"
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
	// Cover counts as over the camera only when it is at least this far above it.
	constexpr float CoverHeadroomCm = 30.f;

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
		bool bMoving = false;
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
		// Drawn-only detail is thin, and water and the sea are not cover.
		if (Kind == TEXT("detail") || Kind == TEXT("water") || Kind == TEXT("landmark"))
		{
			continue;
		}
		FCover Cover;
		// The Shift's moving parts move. The doors, shutters and gates stand in or under fixed walls
		// and roofs and are left out. A deck that only goes up and down (the bridge and its ramps) is
		// cover wherever it is: it goes in a channel of its own at its Calm height, and Tick tells the
		// material how far it has travelled. One such group is supported, the first one found.
		const TSharedPtr<FJsonObject>* Mover = nullptr;
		if (Box->TryGetObjectField(TEXT("mover"), Mover))
		{
			const TArray<TSharedPtr<FJsonValue>>* Offset = nullptr;
			if ((Kind != TEXT("floor") && Kind != TEXT("ramp")) || !(*Mover)->TryGetArrayField(TEXT("offset"), Offset) || Offset->Num() < 3
				|| (*Offset)[0]->AsNumber() != 0.0 || (*Offset)[1]->AsNumber() != 0.0)
			{
				continue;
			}
			const float OffsetCm = static_cast<float>((*Offset)[2]->AsNumber()) * 100.f;
			const float Start = RainNum(*Mover, TEXT("t0"), 0.f), Duration = RainNum(*Mover, TEXT("duration"), 0.f);
			if (!bMovingCover)
			{
				bMovingCover = true;
				MovingOffsetCm = OffsetCm;
				MovingStart = Start;
				MovingDuration = Duration;
			}
			else if (OffsetCm != MovingOffsetCm || Start != MovingStart || Duration != MovingDuration)
			{
				continue;
			}
			Cover.bMoving = true;
		}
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
	TArray<uint8>& Cells = CoverCells;
	Cells.SetNumZeroed(Width * Height);
	TArray<uint8> MovingCells;
	MovingCells.SetNumZeroed(Width * Height);
	CoverWidth = Width;
	CoverHeight = Height;
	CoverOrigin = Bounds.Min;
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
				uint8& Cell = (Cover.bMoving ? MovingCells : Cells)[Y * Width + X];
				Cell = FMath::Max(Cell, Level);
			}
		}
	}

	CoverMap = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!CoverMap)
	{
		CoverCells.Reset();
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
		// BGRA: the material reads the fixed cover from red and the moving deck from green.
		Pixels[Index * 4 + 0] = 0;
		Pixels[Index * 4 + 1] = MovingCells[Index];
		Pixels[Index * 4 + 2] = Cells[Index];
		Pixels[Index * 4 + 3] = 255;
	}
	Mip.BulkData.Unlock();
	CoverMap->UpdateResource();

	OutRect = FLinearColor(Bounds.Min.X, Bounds.Min.Y, 1.f / (Width * CellCm), 1.f / (Height * CellCm));
	OutZ = FLinearColor(CoverMinCm, CoverRangeCm, 0.f, 0.f);
	UE_LOG(LogSGRain, Log, TEXT("Rain cover map: %d x %d cells of %.0f cm from %d pieces%s."), Width, Height, CellCm, Covers.Num(),
		bMovingCover ? TEXT(", with a moving deck") : TEXT(""));
}

bool ASGRainActor::IsUnderCover(const FVector& Camera, float RadiusCm) const
{
	if (CoverCells.IsEmpty())
	{
		return false;
	}
	// A cell's level is its top rounded up, so one level is taken off before comparing: every cell
	// that passes really is more than CoverHeadroomCm above the camera.
	const int32 Needed = FMath::Max(1, FMath::CeilToInt32((Camera.Z + CoverHeadroomCm - CoverMinCm) / CoverRangeCm * 255.f) + 1);
	// One cell more than the radius: the material reads the map with bilinear filtering.
	const float Reach = RadiusCm + CellCm;
	const int32 X0 = FMath::FloorToInt32((Camera.X - Reach - CoverOrigin.X) / CellCm);
	const int32 X1 = FMath::FloorToInt32((Camera.X + Reach - CoverOrigin.X) / CellCm);
	const int32 Y0 = FMath::FloorToInt32((Camera.Y - Reach - CoverOrigin.Y) / CellCm);
	const int32 Y1 = FMath::FloorToInt32((Camera.Y + Reach - CoverOrigin.Y) / CellCm);
	// Off the edge of the map there is no cover.
	if (Needed > 255 || X0 < 0 || Y0 < 0 || X1 >= CoverWidth || Y1 >= CoverHeight)
	{
		return false;
	}
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		const uint8* Row = &CoverCells[Y * CoverWidth];
		for (int32 X = X0; X <= X1; ++X)
		{
			if (Row[X] < Needed)
			{
				return false;
			}
		}
	}
	return true;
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
		LayerRadiusCm.Add(RadiusCm);
		LayerCovered.Add(false);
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

	// The moving deck: where it is now, from the Shift's clock, as the subsystem moves the deck itself.
	if (bMovingCover)
	{
		if (!Director.IsValid())
		{
			DirectorRetrySeconds -= DeltaSeconds;
			if (DirectorRetrySeconds <= 0.f)
			{
				DirectorRetrySeconds = 1.f;
				Director = ASGShiftDirector::Find(GetWorld());
			}
		}
		const float MovedCm = Director.IsValid() ? MovingOffsetCm * Director->GetStepAlpha(MovingStart, MovingDuration) : 0.f;
		if (MovedCm != AppliedMovingCm)
		{
			AppliedMovingCm = MovedCm;
			for (UMaterialInstanceDynamic* Material : Materials)
			{
				Material->SetVectorParameterValue(TEXT("CoverZ"), FLinearColor(CoverMinCm, CoverRangeCm, MovedCm, 0.f));
			}
		}
	}

	// Indoors, with a roof over the whole of a layer's footprint, nothing of that layer can be seen:
	// do not draw it. Tested again only when the camera has moved a cell or 8 cm in height. Only the
	// fixed pieces count, so a layer under nothing but the bridge is still drawn (and masked).
	bool bCoverChanged = false;
	const FIntVector CoverCell(FMath::FloorToInt32((Camera.X - CoverOrigin.X) / CellCm), FMath::FloorToInt32((Camera.Y - CoverOrigin.Y) / CellCm), FMath::FloorToInt32(Camera.Z / 8.f));
	if (CoverCell != LastCoverCell)
	{
		LastCoverCell = CoverCell;
		// A wider layer covers every cell a narrower one does: once one is open to the sky, so are those.
		float OpenRadiusCm = TNumericLimits<float>::Max();
		for (int32 Index = 0; Index < Shells.Num(); ++Index)
		{
			const bool bCovered = LayerRadiusCm[Index] < OpenRadiusCm && IsUnderCover(Camera, LayerRadiusCm[Index]);
			if (!bCovered)
			{
				OpenRadiusCm = FMath::Min(OpenRadiusCm, LayerRadiusCm[Index]);
			}
			bCoverChanged |= bCovered != LayerCovered[Index];
			LayerCovered[Index] = bCovered;
		}
	}

	const float Scale = Camera.Z > MaxCameraZCm ? 0.f : (RainScale >= 0.f ? RainScale : 1.f) * Intensity;
	if (Scale != AppliedScale || bCoverChanged)
	{
		const bool bScaleChanged = Scale != AppliedScale;
		AppliedScale = Scale;
		for (int32 Index = 0; Index < Shells.Num(); ++Index)
		{
			Shells[Index]->SetVisibility(Scale > 0.f && !LayerCovered[Index]);
			if (bScaleChanged)
			{
				// More rain is more streaks first, then brighter ones.
				Materials[Index]->SetScalarParameterValue(TEXT("Density"), FMath::Clamp(Scale * 0.3f, 0.f, 1.f));
				Materials[Index]->SetScalarParameterValue(TEXT("Opacity"), LayerOpacity[Index] * FMath::Clamp(Scale, 0.5f, 2.f));
			}
		}
	}
}
