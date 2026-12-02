#include "SGAudioMapData.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGAudioData, Log, All);

namespace
{
	constexpr float CmPerM = 100.f;
	/** Feet within this of a walk surface are standing on it. */
	constexpr float FeetTolerance = 30.f;
	/** Moving parts of one group closer than this share an emitter. */
	constexpr float MoverMergeDistance = 1200.f;

	TSharedPtr<FJsonObject> LoadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Object;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogSGAudioData, Error, TEXT("Audio data file %s not found; is its Data folder staged?"), *Path);
			return nullptr;
		}
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object) || !Object.IsValid())
		{
			UE_LOG(LogSGAudioData, Error, TEXT("Audio data file %s is not valid JSON."), *Path);
			return nullptr;
		}
		return Object;
	}

	float GetNum(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, float Default = 0.f)
	{
		double Value = Default;
		return Object.IsValid() && Object->TryGetNumberField(Field, Value) ? static_cast<float>(Value) : Default;
	}

	bool ReadPointCm(const TSharedPtr<FJsonValue>& Value, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Numbers = nullptr;
		if (!Value.IsValid() || !Value->TryGetArray(Numbers) || Numbers->Num() < 3)
		{
			return false;
		}
		Out = FVector((*Numbers)[0]->AsNumber(), (*Numbers)[1]->AsNumber(), (*Numbers)[2]->AsNumber()) * CmPerM;
		return true;
	}

	void ReadPoints(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, TArray<FVector>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (Object->TryGetArrayField(Field, Values))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Values)
			{
				FVector Point;
				if (ReadPointCm(Value, Point))
				{
					Out.Add(Point);
				}
			}
		}
	}

	void ReadStrings(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (Object->TryGetArrayField(Field, Values))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Values)
			{
				Out.Add(Value->AsString());
			}
		}
	}

	/** "Catwalk_W", "CraneDeck2_E" and "Mezz_3" all belong to the names "Catwalk", "CraneDeck", "Mezz". */
	bool NameMatches(const FString& PieceName, const TArray<FString>& Names)
	{
		for (const FString& Name : Names)
		{
			if (!PieceName.StartsWith(Name, ESearchCase::CaseSensitive))
			{
				continue;
			}
			const FString Rest = PieceName.Mid(Name.Len());
			if (Rest.IsEmpty() || Rest[0] == TEXT('_') || FChar::IsDigit(Rest[0]))
			{
				return true;
			}
		}
		return false;
	}
}

float FSGAudioMapData::FSteelPiece::GetSurfaceZ(const FVector& Point) const
{
	if (!bRamp)
	{
		return WalkMaxZ;
	}
	const double Min = Bounds.Min[RiseAxis], Max = Bounds.Max[RiseAxis];
	const double Along = FMath::Clamp((Point[RiseAxis] - Min) / FMath::Max(Max - Min, 1.0), 0.0, 1.0);
	return FMath::Lerp(WalkMinZ, WalkMaxZ, static_cast<float>(bRisesPositive ? Along : 1.0 - Along));
}

bool FSGAudioMapData::Load(const FString& File)
{
	*this = FSGAudioMapData();

	const TSharedPtr<FJsonObject> Audio = LoadJson(FPaths::ProjectContentDir() / TEXT("Data/Audio") / File);
	if (!Audio.IsValid())
	{
		return false;
	}

	TArray<FString> SteelNames, SteelKinds, SteelImpactNames;
	ReadStrings(Audio, TEXT("steelNames"), SteelNames);
	ReadStrings(Audio, TEXT("steelKinds"), SteelKinds);
	ReadStrings(Audio, TEXT("steelImpactNames"), SteelImpactNames);
	const float SteelKindsAboveZ = GetNum(Audio, TEXT("steelKindsAboveZ"), 0.f);
	// Unnamed floors above this are stair landings: steel, like the flights they join.
	const float SteelUnnamedFloorsAboveZ = GetNum(Audio, TEXT("steelUnnamedFloorsAboveZ"), 1.0e6f);

	const TSharedPtr<FJsonObject>* Storm = nullptr;
	if (Audio->TryGetObjectField(TEXT("storm"), Storm))
	{
		Wind = GetNum(*Storm, TEXT("wind"));
		Rain = GetNum(*Storm, TEXT("rain"));
		ThunderMinSeconds = GetNum(*Storm, TEXT("thunderMinSeconds"));
		ThunderMaxSeconds = FMath::Max(ThunderMinSeconds, GetNum(*Storm, TEXT("thunderMaxSeconds")));
	}

	const TSharedPtr<FJsonObject>* Sea = nullptr;
	if (Audio->TryGetObjectField(TEXT("sea"), Sea))
	{
		bHasSea = ReadPointCm((*Sea)->TryGetField(TEXT("from")), SeaFrom) && ReadPointCm((*Sea)->TryGetField(TEXT("to")), SeaTo);
	}
	ReadPoints(Audio, TEXT("sirens"), Sirens);
	ReadPoints(Audio, TEXT("turbines"), Turbines);
	TurbineSpinUpSeconds = FMath::Max(0.1f, GetNum(Audio, TEXT("turbineSpinUpSeconds"), 8.f));

	const TSharedPtr<FJsonObject>* Demo = nullptr;
	if (Audio->TryGetObjectField(TEXT("demo"), Demo))
	{
		FVector Point;
		if (ReadPointCm((*Demo)->TryGetField(TEXT("steel")), Point))
		{
			DemoSteel = Point;
		}
		if (ReadPointCm((*Demo)->TryGetField(TEXT("water")), Point))
		{
			DemoWater = Point;
		}
	}

	FString BlockoutFile;
	if (Audio->TryGetStringField(TEXT("blockout"), BlockoutFile) && !BlockoutFile.IsEmpty())
	{
		const TSharedPtr<FJsonObject> Blockout = LoadJson(FPaths::ProjectContentDir() / TEXT("Data/Blockout") / BlockoutFile);
		if (!Blockout.IsValid())
		{
			return false;
		}

		struct FGroupedMover
		{
			FString Group;
			FMover Mover;
			int32 Count = 1;
		};
		TArray<FGroupedMover> Grouped;

		const TArray<TSharedPtr<FJsonValue>>* Boxes = nullptr;
		if (Blockout->TryGetArrayField(TEXT("boxes"), Boxes))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Boxes)
			{
				const TSharedPtr<FJsonObject> Box = Value->AsObject();
				if (!Box.IsValid())
				{
					continue;
				}
				FString Kind, Name;
				Box->TryGetStringField(TEXT("kind"), Kind);
				Box->TryGetStringField(TEXT("name"), Name);
				const float X = GetNum(Box, TEXT("x")), Y = GetNum(Box, TEXT("y")), W = GetNum(Box, TEXT("w")), H = GetNum(Box, TEXT("h"));
				const float Z0 = GetNum(Box, TEXT("z0")), Z1 = GetNum(Box, TEXT("z1"));
				const FBox Bounds(FVector(X, Y, Z0) * CmPerM, FVector(X + W, Y + H, Z1) * CmPerM);
				bool bCollide = true;
				Box->TryGetBoolField(TEXT("collide"), bCollide);

				const TSharedPtr<FJsonObject>* MoverObject = nullptr;
				const bool bMoves = Box->TryGetObjectField(TEXT("mover"), MoverObject);
				if (bMoves && Kind != TEXT("water") && GetNum(*MoverObject, TEXT("duration")) > 0.f)
				{
					FGroupedMover New;
					(*MoverObject)->TryGetStringField(TEXT("group"), New.Group);
					New.Mover.CalmLocation = Bounds.GetCenter();
					ReadPointCm((*MoverObject)->TryGetField(TEXT("offset")), New.Mover.Offset);
					New.Mover.Start = GetNum(*MoverObject, TEXT("t0"));
					New.Mover.Duration = GetNum(*MoverObject, TEXT("duration"));

					FGroupedMover* Near = Grouped.FindByPredicate([&New](const FGroupedMover& G)
					{
						return G.Group == New.Group && G.Mover.Start == New.Mover.Start && G.Mover.Duration == New.Mover.Duration
							&& FVector::Dist(G.Mover.CalmLocation / G.Count, New.Mover.CalmLocation) < MoverMergeDistance;
					});
					if (Near)
					{
						// CalmLocation holds the running sum until the groups are finished below.
						Near->Mover.CalmLocation += New.Mover.CalmLocation;
						++Near->Count;
					}
					else
					{
						Grouped.Add(New);
					}
				}

				if (!bCollide)
				{
					continue;
				}
				const TSharedPtr<FJsonObject>* RampObject = nullptr;
				const bool bSloped = Box->TryGetObjectField(TEXT("ramp"), RampObject);
				const bool bSteelByKind = SteelKinds.Contains(Kind) && Z1 > SteelKindsAboveZ;
				const bool bLanding = Kind == TEXT("floor") && Name.IsEmpty() && Z1 > SteelUnnamedFloorsAboveZ;
				const bool bImpactOnly = NameMatches(Name, SteelImpactNames);
				if (NameMatches(Name, SteelNames) || bSteelByKind || bLanding || bImpactOnly)
				{
					FSteelPiece Piece;
					Piece.Bounds = Bounds;
					Piece.WalkMinZ = (bSloped ? Z0 : Z1) * CmPerM;
					Piece.WalkMaxZ = Z1 * CmPerM;
					Piece.bImpactOnly = bImpactOnly;
					if (bSloped)
					{
						// "rise": "+x", "-x", "+y" or "-y" (SGBlockoutSubsystem::SpawnPiece).
						FString Rise;
						(*RampObject)->TryGetStringField(TEXT("rise"), Rise);
						Piece.bRamp = true;
						Piece.RiseAxis = Rise.EndsWith(TEXT("y")) ? 1 : 0;
						Piece.bRisesPositive = !Rise.StartsWith(TEXT("-"));
					}
					Steel.Add(Piece);
					// A moving steel piece (the bridge, a shutter) is where the JSON says only in
					// Calm, so it is matched in its Surge position too.
					FVector Offset;
					if (bMoves && ReadPointCm((*MoverObject)->TryGetField(TEXT("offset")), Offset) && !Offset.IsNearlyZero())
					{
						Piece.Bounds = Bounds.ShiftBy(Offset);
						Piece.WalkMinZ += Offset.Z;
						Piece.WalkMaxZ += Offset.Z;
						Steel.Add(Piece);
					}
				}
			}
		}
		for (FGroupedMover& G : Grouped)
		{
			G.Mover.CalmLocation /= G.Count;
			Movers.Add(G.Mover);
		}

		const TSharedPtr<FJsonObject>* Water = nullptr;
		if (Blockout->TryGetObjectField(TEXT("water"), Water))
		{
			WaterFloorZ = GetNum(*Water, TEXT("floorZ")) * CmPerM;
			WaterCalmTop = GetNum(*Water, TEXT("calmTop")) * CmPerM;
			WaterSurgeTop = GetNum(*Water, TEXT("surgeTop")) * CmPerM;
			WaterStart = GetNum(*Water, TEXT("t0"));
			WaterDuration = GetNum(*Water, TEXT("duration"));
			const TArray<TSharedPtr<FJsonValue>>* Rects = nullptr;
			if ((*Water)->TryGetArrayField(TEXT("rects"), Rects))
			{
				for (const TSharedPtr<FJsonValue>& R : *Rects)
				{
					const TArray<TSharedPtr<FJsonValue>>& V = R->AsArray();
					if (V.Num() == 4)
					{
						const FVector2D Min(V[0]->AsNumber() * CmPerM, V[1]->AsNumber() * CmPerM);
						WaterRects.Add(FBox2D(Min, Min + FVector2D(V[2]->AsNumber() * CmPerM, V[3]->AsNumber() * CmPerM)));
					}
				}
			}
		}
	}

	bLoaded = true;
	UE_LOG(LogSGAudioData, Log, TEXT("Audio map data %s: %d steel pieces, %d water areas, %d mover emitters, %d sirens, %d turbines, sea %d."),
		*File, Steel.Num(), WaterRects.Num(), Movers.Num(), Sirens.Num(), Turbines.Num(), bHasSea);
	return true;
}

bool FSGAudioMapData::IsOverWater(const FVector& Point) const
{
	const FVector2D P(Point.X, Point.Y);
	return WaterRects.ContainsByPredicate([&P](const FBox2D& R) { return R.IsInside(P); });
}

ESGAudioSurface FSGAudioMapData::GetSurfaceAtFeet(const FVector& Feet, float WaterDepth) const
{
	// Depths follow the movement rules (docs/maps/TIDEWALL.md 6.3): over 0.5 m is wading.
	if (WaterDepth > 50.f)
	{
		return ESGAudioSurface::DeepWater;
	}
	if (WaterDepth > 3.f)
	{
		return ESGAudioSurface::Water;
	}
	for (const FSteelPiece& Piece : Steel)
	{
		// Against the walk surface itself, not the piece's box: a ramp is a thin slab with floor under it.
		if (!Piece.bImpactOnly
			&& Feet.X >= Piece.Bounds.Min.X - 10.f && Feet.X <= Piece.Bounds.Max.X + 10.f
			&& Feet.Y >= Piece.Bounds.Min.Y - 10.f && Feet.Y <= Piece.Bounds.Max.Y + 10.f
			&& FMath::Abs(Feet.Z - Piece.GetSurfaceZ(Feet)) <= (Piece.bRamp ? FeetTolerance + 15.f : FeetTolerance))
		{
			return ESGAudioSurface::Steel;
		}
	}
	return ESGAudioSurface::Concrete;
}

ESGAudioSurface FSGAudioMapData::GetSurfaceAtImpact(FVector& InOutPoint, float WaterTopZ) const
{
	// Water has no collision, so a shot into it ends on the floor below the surface.
	if (InOutPoint.Z < WaterTopZ && IsOverWater(InOutPoint))
	{
		InOutPoint.Z = WaterTopZ;
		return ESGAudioSurface::Water;
	}
	for (const FSteelPiece& Piece : Steel)
	{
		if (!Piece.Bounds.ExpandBy(15.f).IsInsideOrOn(InOutPoint))
		{
			continue;
		}
		// A ramp's box is mostly air: only the slab itself (about 0.3 m thick) is steel.
		const float SurfaceZ = Piece.GetSurfaceZ(InOutPoint);
		if (!Piece.bRamp || (InOutPoint.Z <= SurfaceZ + 15.f && InOutPoint.Z >= SurfaceZ - 50.f))
		{
			return ESGAudioSurface::Steel;
		}
	}
	return ESGAudioSurface::Concrete;
}

FVector FSGAudioMapData::GetClosestWaterPoint(const FVector& To, float WaterTopZ) const
{
	const FVector2D P(To.X, To.Y);
	FVector2D Best = P;
	double BestDistSq = TNumericLimits<double>::Max();
	for (const FBox2D& Rect : WaterRects)
	{
		const FVector2D Candidate(FMath::Clamp(P.X, Rect.Min.X, Rect.Max.X), FMath::Clamp(P.Y, Rect.Min.Y, Rect.Max.Y));
		const double DistSq = FVector2D::DistSquared(P, Candidate);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return FVector(Best.X, Best.Y, WaterTopZ);
}
