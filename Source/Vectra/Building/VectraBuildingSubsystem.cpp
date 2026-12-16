// Vectra - keeps track of every building piece; placement rules, stability and building privilege

#include "Building/VectraBuildingSubsystem.h"
#include "Building/VectraBuildingPiece.h"
#include "World/VectraPOIMarker.h"
#include "Gathering/VectraResourceNode.h"
#include "Inventory/VectraInventoryComponent.h"
#include "World/VectraWorldState.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Templates/Function.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "ShooterCharacter.h"

using namespace VectraBuild;

// =====================================================================================
//  Registry
// =====================================================================================

void UVectraBuildingSubsystem::RegisterPiece(AVectraBuildingPiece* Piece)
{
	if (!Piece)
	{
		return;
	}

	Buildings.FindOrAdd(Piece->BuildingId).AddUnique(Piece);
	NextBuildingId = FMath::Max(NextBuildingId, Piece->BuildingId + 1);

	// the server starts paying upkeep once there's something to pay for
	UWorld* World = GetWorld();
	if (World && Piece->HasAuthority() && !World->GetTimerManager().IsTimerActive(UpkeepTimer))
	{
		World->GetTimerManager().SetTimer(UpkeepTimer, this, &UVectraBuildingSubsystem::RunUpkeep, UpkeepInterval, true);
	}
}

void UVectraBuildingSubsystem::UnregisterPiece(AVectraBuildingPiece* Piece)
{
	if (!Piece)
	{
		return;
	}

	if (TArray<TWeakObjectPtr<AVectraBuildingPiece>>* List = Buildings.Find(Piece->BuildingId))
	{
		List->RemoveAll([Piece](const TWeakObjectPtr<AVectraBuildingPiece>& Entry) { return !Entry.IsValid() || Entry.Get() == Piece; });
		if (List->Num() == 0)
		{
			Buildings.Remove(Piece->BuildingId);
		}
	}
}

int32 UVectraBuildingSubsystem::AllocateBuildingId()
{
	return NextBuildingId++;
}

const TArray<TWeakObjectPtr<AVectraBuildingPiece>>* UVectraBuildingSubsystem::GetBuilding(int32 BuildingId) const
{
	return Buildings.Find(BuildingId);
}

template <typename Predicate>
static AVectraBuildingPiece* FindInBuilding(const TArray<TWeakObjectPtr<AVectraBuildingPiece>>* List, Predicate Pred)
{
	if (!List)
	{
		return nullptr;
	}

	for (const TWeakObjectPtr<AVectraBuildingPiece>& Entry : *List)
	{
		AVectraBuildingPiece* Piece = Entry.Get();
		if (IsValid(Piece) && !Piece->IsActorBeingDestroyed() && Pred(Piece))
		{
			return Piece;
		}
	}

	return nullptr;
}

AVectraBuildingPiece* UVectraBuildingSubsystem::FindSurface(int32 BuildingId, const FIntVector& Cell) const
{
	return FindInBuilding(GetBuilding(BuildingId), [&](const AVectraBuildingPiece* P) { return IsSurfaceSlot(P->PieceType) && P->GridKey == Cell; });
}

AVectraBuildingPiece* UVectraBuildingSubsystem::FindWall(int32 BuildingId, const FIntVector& Edge) const
{
	return FindInBuilding(GetBuilding(BuildingId), [&](const AVectraBuildingPiece* P) { return IsWallSlot(P->PieceType) && P->GridKey == Edge; });
}

AVectraBuildingPiece* UVectraBuildingSubsystem::FindDoor(int32 BuildingId, const FIntVector& Edge) const
{
	return FindInBuilding(GetBuilding(BuildingId), [&](const AVectraBuildingPiece* P) { return IsInsert(P->PieceType) && P->GridKey == Edge; });
}

AVectraBuildingPiece* UVectraBuildingSubsystem::FindStairs(int32 BuildingId, const FIntVector& Cell) const
{
	return FindInBuilding(GetBuilding(BuildingId), [&](const AVectraBuildingPiece* P) { return P->PieceType == EVectraPieceType::Stairs && P->GridKey == Cell; });
}

AVectraBuildingPiece* UVectraBuildingSubsystem::FindCupboard(int32 BuildingId) const
{
	return FindInBuilding(GetBuilding(BuildingId), [&](const AVectraBuildingPiece* P) { return P->PieceType == EVectraPieceType::ToolCupboard; });
}

AVectraBuildingPiece* UVectraBuildingSubsystem::FindNearestPiece(const FVector& Location, float Radius) const
{
	AVectraBuildingPiece* Best = nullptr;
	float BestDistSq = FMath::Square(Radius);

	for (const TPair<int32, TArray<TWeakObjectPtr<AVectraBuildingPiece>>>& Pair : Buildings)
	{
		for (const TWeakObjectPtr<AVectraBuildingPiece>& Entry : Pair.Value)
		{
			AVectraBuildingPiece* Piece = Entry.Get();
			if (!IsValid(Piece) || Piece->IsActorBeingDestroyed())
			{
				continue;
			}

			const float DistSq = FVector::DistSquared(Piece->GetActorLocation(), Location);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Piece;
			}
		}
	}

	return Best;
}

bool UVectraBuildingSubsystem::IsInPOIBuildZone(const UWorld* World, const FVector& Location, FString* OutPOIName)
{
	if (!World)
	{
		return false;
	}

	for (TActorIterator<AVectraPOIMarker> It(World); It; ++It)
	{
		const float Keep = It->GetRadiusCm() + POIBuildMargin;
		if (FVector::DistSquared2D(It->GetActorLocation(), Location) < FMath::Square(Keep))
		{
			if (OutPOIName)
			{
				*OutPOIName = It->POIName;
			}
			return true;
		}
	}
	return false;
}

FString UVectraBuildingSubsystem::GetPlayerId(const APawn* Pawn)
{
	// a logged-off player's sleeping body has no PlayerState, but it's still theirs
	if (Pawn && !Pawn->GetPlayerState())
	{
		if (const AShooterCharacter* Sleeper = Cast<AShooterCharacter>(Pawn))
		{
			if (Sleeper->IsSleeping())
			{
				return Sleeper->GetSleeperId();
			}
		}
	}

	return GetPlayerIdFromState(Pawn ? Pawn->GetPlayerState() : nullptr);
}

FString UVectraBuildingSubsystem::GetPlayerIdFromState(const APlayerState* PS)
{
	if (!PS)
	{
		return FString();
	}

	const FUniqueNetIdRepl& NetId = PS->GetUniqueId();
	if (NetId.IsValid())
	{
		return NetId.ToString();
	}

	return FString::Printf(TEXT("Player_%d"), PS->GetPlayerId());
}

// =====================================================================================
//  Snapping
// =====================================================================================

FTransform UVectraBuildingSubsystem::PieceTransform(const FVectraBuildPlacement& P)
{
	const FTransform Frame = GridFrame(P.Origin, P.Yaw);
	const FVector Location = Frame.TransformPosition(LocalPivot(P.Type, P.Key));
	return FTransform(FRotator(0.f, P.Yaw + LocalYaw(P.Type, P.Key, P.Rotation), 0.f), Location);
}

bool UVectraBuildingSubsystem::ComputeSnap(EVectraPieceType Type, uint8 Rotation, const FVector& ViewLocation, const FVector& ViewDir, float PlayerYaw, const AActor* IgnoreActor, FVectraBuildPlacement& Out, FText& OutError, const FVectraBuildPlacement* Previous) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraBuildSnap), false, IgnoreActor);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewDir * MaxBuildDistance, ECC_Visibility, Params);

	Out = FVectraBuildPlacement();
	Out.Type = Type;
	Out.Rotation = Rotation;

	AVectraBuildingPiece* Anchor = bHit ? Cast<AVectraBuildingPiece>(Hit.GetActor()) : nullptr;
	if (!Anchor && bHit)
	{
		Anchor = FindNearestPiece(Hit.ImpactPoint, 450.f);
	}

	// where we're aiming (pulled back a little so a hit on a face counts as in front of it)
	FVector AimPoint = bHit ? Hit.ImpactPoint - ViewDir * 5.f : FVector::ZeroVector;

	// open air: aiming past an edge of a building near you (at the sky, or over a drop) still snaps to it.
	// Try the building's level planes (the one its nearest piece sits on, and the one above) along the view ray.
	if (!Anchor && !IsInsert(Type))
	{
		if (AVectraBuildingPiece* Near = FindNearestPiece(ViewLocation, MaxBuildDistance + 300.f))
		{
			const float MaxT = bHit ? Hit.Distance : MaxBuildDistance;
			const int32 NearLevel = Near->GridKey.Z;
			for (int32 L = NearLevel; L <= NearLevel + 1 && !Anchor; ++L)
			{
				const float PlaneZ = Near->GridOrigin.Z + L * LevelHeight;
				if (FMath::Abs(ViewDir.Z) < 0.02f)
				{
					continue;
				}
				const float T = (PlaneZ - ViewLocation.Z) / ViewDir.Z;
				if (T < 100.f || T > MaxT)
				{
					continue;
				}
				const FVector Point = ViewLocation + ViewDir * T;
				if (AVectraBuildingPiece* Close = FindNearestPiece(Point, 450.f))
				{
					if (Close->BuildingId == Near->BuildingId)
					{
						Anchor = Close;
						AimPoint = Point + FVector(0.f, 0.f, L == NearLevel ? 2.f : -2.f);   // just on the building's side of the plane
					}
				}
			}

			// level planes missed (looking almost flat): the point on the ray closest to that piece
			if (!Anchor)
			{
				const float T = FMath::Clamp(FVector::DotProduct(Near->GetActorLocation() - ViewLocation, ViewDir), 100.f, MaxT);
				const FVector Point = ViewLocation + ViewDir * T;
				if (FVector::Dist(Point, Near->GetActorLocation()) < 450.f)
				{
					Anchor = Near;
					AimPoint = Point;
				}
			}
		}
	}

	if (!bHit && !Anchor)
	{
		OutError = FText::FromString(TEXT("Aim at the ground or your base"));
		return false;
	}

	// doors go into the doorway you're looking at (double/garage doors into a wall frame, bars into a window)
	if (IsInsert(Type))
	{
		if (!Anchor || Anchor->PieceType != GetInsertFrame(Type))
		{
			OutError = FText::FromString(FString::Printf(TEXT("Aim at a %s"), *GetPieceName(GetInsertFrame(Type)).ToString().ToLower()));
			return false;
		}

		Out.BuildingId = Anchor->BuildingId;
		Out.Origin = Anchor->GridOrigin;
		Out.Yaw = Anchor->GridYaw;
		Out.Key = Anchor->GridKey;
		return true;
	}

	// nothing nearby: start a new building
	if (!Anchor)
	{
		if (Type != EVectraPieceType::Foundation)
		{
			OutError = FText::FromString(TEXT("Start with a foundation"));
			return false;
		}

		Out.BuildingId = 0;
		Out.Origin = Hit.ImpactPoint;
		Out.Yaw = FMath::RoundToFloat(PlayerYaw / 5.f) * 5.f;
		Out.Key = FIntVector::ZeroValue;
		return true;
	}

	Out.BuildingId = Anchor->BuildingId;
	Out.Origin = Anchor->GridOrigin;
	Out.Yaw = Anchor->GridYaw;

	// where we're aiming, in the building's grid
	const FTransform Frame = GridFrame(Out.Origin, Out.Yaw);
	const FVector Local = Frame.InverseTransformPosition(AimPoint);
	const FVector2D Aim2D(Local.X, Local.Y);
	const FVector2D CellF(Local.X / CellSize, Local.Y / CellSize);
	const float LevelF = Local.Z / LevelHeight;

	const FIntPoint Cell(FMath::RoundToInt(CellF.X), FMath::RoundToInt(CellF.Y));

	// the last snap wins ties: another slot has to be this much closer to take over (no flicker)
	const float Stickiness = 35.f;
	const bool bHavePrevious = Previous && Previous->Type == Type && Previous->BuildingId == Out.BuildingId;

	// picks the nearest free slot (or the nearest one, if all are taken, so the error says why)
	auto PickNearest = [&](const TArray<FIntVector>& Keys, TFunctionRef<FVector2D(const FIntVector&)> Where, TFunctionRef<bool(const FIntVector&)> IsTaken) -> FIntVector
	{
		int32 BestFree = INDEX_NONE;
		float BestFreeDist = TNumericLimits<float>::Max();
		int32 BestAny = 0;
		float BestAnyDist = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Keys.Num(); ++i)
		{
			float Dist = FVector2D::Distance(Aim2D, Where(Keys[i]));
			if (bHavePrevious && Previous->Key == Keys[i])
			{
				Dist -= Stickiness;
			}
			if (Dist < BestAnyDist)
			{
				BestAnyDist = Dist;
				BestAny = i;
			}
			if (Dist < BestFreeDist && !IsTaken(Keys[i]))
			{
				BestFreeDist = Dist;
				BestFree = i;
			}
		}
		return Keys[BestFree != INDEX_NONE ? BestFree : BestAny];
	};

	auto CellCandidates = [&Cell](int32 Level)
	{
		TArray<FIntVector> Keys;
		Keys.Add(FIntVector(Cell.X, Cell.Y, Level));
		Keys.Add(FIntVector(Cell.X + 1, Cell.Y, Level));
		Keys.Add(FIntVector(Cell.X - 1, Cell.Y, Level));
		Keys.Add(FIntVector(Cell.X, Cell.Y + 1, Level));
		Keys.Add(FIntVector(Cell.X, Cell.Y - 1, Level));
		return Keys;
	};
	auto CellCentre = [](const FIntVector& K) { return FVector2D(K.X * CellSize, K.Y * CellSize); };
	const int32 B = Out.BuildingId;

	switch (Type)
	{
	case EVectraPieceType::Foundation:
	{
		Out.Key = PickNearest(CellCandidates(0), CellCentre, [this, B](const FIntVector& K) { return FindSurface(B, K) != nullptr; });
		break;
	}

	case EVectraPieceType::Floor:
	case EVectraPieceType::FloorFrame:
	case EVectraPieceType::Roof:
	{
		const int32 Level = FMath::Max(1, FMath::CeilToInt(LevelF - 0.1f));
		Out.Key = PickNearest(CellCandidates(Level), CellCentre, [this, B](const FIntVector& K) { return FindSurface(B, K) != nullptr; });
		break;
	}

	case EVectraPieceType::Stairs:
	{
		const int32 Level = FMath::Max(0, FMath::RoundToInt(LevelF));
		Out.Key = PickNearest(CellCandidates(Level), CellCentre, [this, B](const FIntVector& K) { return FindStairs(B, K) != nullptr; });
		break;
	}

	case EVectraPieceType::ToolCupboard:
	{
		Out.Key = FIntVector(Cell.X, Cell.Y, FMath::Max(0, FMath::RoundToInt(LevelF)));
		break;
	}

	default:
	{
		// walls: the nearest free edge of the cell you're aiming into
		const int32 Level = FMath::Max(0, FMath::FloorToInt(LevelF + 0.02f));
		TArray<FIntVector> Keys;
		Keys.Add(FIntVector(Cell.X * 2 + 1, Cell.Y * 2, Level));
		Keys.Add(FIntVector(Cell.X * 2 - 1, Cell.Y * 2, Level));
		Keys.Add(FIntVector(Cell.X * 2, Cell.Y * 2 + 1, Level));
		Keys.Add(FIntVector(Cell.X * 2, Cell.Y * 2 - 1, Level));
		Out.Key = PickNearest(Keys,
			[](const FIntVector& K) { return FVector2D(K.X * CellSize * 0.5f, K.Y * CellSize * 0.5f); },
			[this, B](const FIntVector& K) { return FindWall(B, K) != nullptr; });
		break;
	}
	}

	return true;
}

// =====================================================================================
//  Validation
// =====================================================================================

static bool GroundHeightAt(UWorld* World, const FVector& XY, float FromZ, float& OutZ, AActor*& OutHitActor)
{
	FHitResult Hit;
	const FVector Start(XY.X, XY.Y, FromZ + 600.f);
	const FVector End(XY.X, XY.Y, FromZ - 1200.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraBuildGround), false);

	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}

	OutZ = Hit.ImpactPoint.Z;
	OutHitActor = Hit.GetActor();
	return true;
}

/** Collision box (local to the piece pivot) used to check for players standing in the way */
static void PieceBlockingBox(EVectraPieceType Type, FVector& OutCentre, FVector& OutExtent)
{
	switch (Type)
	{
	case EVectraPieceType::Foundation:   OutCentre = FVector(0, 0, -40);  OutExtent = FVector(145, 145, 40);  break;
	case EVectraPieceType::Floor:
	case EVectraPieceType::FloorFrame:   OutCentre = FVector(0, 0, -10);  OutExtent = FVector(145, 145, 12);  break;
	case EVectraPieceType::Roof:         OutCentre = FVector(0, 0, 75);   OutExtent = FVector(145, 145, 80);  break;
	case EVectraPieceType::Stairs:       OutCentre = FVector(0, 0, 150);  OutExtent = FVector(145, 135, 145); break;
	case EVectraPieceType::ToolCupboard: OutCentre = FVector(0, 0, 90);   OutExtent = FVector(30, 30, 88);    break;
	case EVectraPieceType::Door:         OutCentre = FVector(0, 0, 108);  OutExtent = FVector(53, 8, 106);    break;
	case EVectraPieceType::DoubleDoor:
	case EVectraPieceType::GarageDoor:   OutCentre = FVector(0, 0, 135);  OutExtent = FVector(118, 8, 133);   break;
	case EVectraPieceType::WindowBars:   OutCentre = FVector(0, 0, 160);  OutExtent = FVector(48, 6, 48);     break;
	case EVectraPieceType::LowWall:      OutCentre = FVector(0, 0, 50);   OutExtent = FVector(145, 10, 48);   break;
	case EVectraPieceType::HalfWall:     OutCentre = FVector(0, 0, 75);   OutExtent = FVector(145, 10, 73);   break;
	case EVectraPieceType::WallFrame:    OutCentre = FVector(0, 0, 285);  OutExtent = FVector(145, 10, 14);   break;   // frames: only the beam matters
	case EVectraPieceType::Doorway:      OutCentre = FVector(0, 0, 260);  OutExtent = FVector(145, 10, 38);   break;
	default:                             OutCentre = FVector(0, 0, 150);  OutExtent = FVector(145, 10, 145);  break;
	}
}

bool UVectraBuildingSubsystem::ValidatePlacement(FVectraBuildPlacement& P, const FString& PlayerId, const FVector& ViewLocation, FText& OutError) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	auto Fail = [&OutError](const TCHAR* Reason)
	{
		OutError = FText::FromString(Reason);
		return false;
	};

	const bool bNewBuilding = (P.BuildingId == 0);

	// ---------- new building: sit the foundation on the terrain ----------
	if (bNewBuilding)
	{
		if (P.Type != EVectraPieceType::Foundation)
		{
			return Fail(TEXT("Start with a foundation"));
		}

		const FTransform Probe = GridFrame(P.Origin, P.Yaw);
		const FVector Corners[5] = { FVector(0, 0, 0), FVector(140, 140, 0), FVector(-140, 140, 0), FVector(140, -140, 0), FVector(-140, -140, 0) };

		float MinZ = TNumericLimits<float>::Max();
		float MaxZ = TNumericLimits<float>::Lowest();
		for (const FVector& C : Corners)
		{
			float Z = 0.f;
			AActor* HitActor = nullptr;
			if (!GroundHeightAt(World, Probe.TransformPosition(C), P.Origin.Z, Z, HitActor))
			{
				return Fail(TEXT("Not enough ground"));
			}
			if (Cast<AVectraBuildingPiece>(HitActor))
			{
				return Fail(TEXT("Too close to another building"));
			}
			MinZ = FMath::Min(MinZ, Z);
			MaxZ = FMath::Max(MaxZ, Z);
		}

		// a support skirt fills in under the low side (AVectraBuildingPiece::ComputeSkirtDepth)
		if (MaxZ - MinZ > MaxFoundationSlope)
		{
			return Fail(TEXT("Ground is too steep"));
		}

		if (MaxZ < 50.f)
		{
			return Fail(TEXT("Can't build in the water"));
		}

		P.Origin.Z = MaxZ + 30.f;
		P.Key = FIntVector::ZeroValue;
	}

	const FTransform PieceXf = PieceTransform(P);
	const FVector Pivot = PieceXf.GetLocation();

	// ---------- reach ----------
	if (FVector::Dist(ViewLocation, Pivot) > MaxBuildDistance + 300.f)
	{
		return Fail(TEXT("Too far away"));
	}

	// ---------- outposts: no building inside their zone ----------
	FString POIName;
	if (IsInPOIBuildZone(World, Pivot, &POIName))
	{
		OutError = FText::FromString(FString::Printf(TEXT("Can't build here: %s is a no-build zone (build outside the red ring on the map)"), *POIName));
		return false;
	}

	// ---------- someone else's tool cupboard ----------
	if (IsBuildingBlocked(Pivot, PlayerId))
	{
		return Fail(TEXT("Building blocked: someone else's tool cupboard"));
	}

	// ---------- slot and support rules ----------
	const int32 B = P.BuildingId;
	const FIntVector K = P.Key;

	if (!bNewBuilding)
	{
		if (IsSurfaceSlot(P.Type))
		{
			if (FindSurface(B, K))
			{
				return Fail(TEXT("Something is already there"));
			}
		}

		switch (P.Type)
		{
		case EVectraPieceType::Foundation:
		{
			if (K.Z != 0)
			{
				return Fail(TEXT("Foundations go on the ground"));
			}

			const bool bConnected =
				FindSurface(B, K + FIntVector(1, 0, 0)) || FindSurface(B, K + FIntVector(-1, 0, 0)) ||
				FindSurface(B, K + FIntVector(0, 1, 0)) || FindSurface(B, K + FIntVector(0, -1, 0));
			if (!bConnected)
			{
				return Fail(TEXT("Must connect to your foundations"));
			}

			// the ground must be under the foundation but not poking through its top
			const FTransform Frame = GridFrame(P.Origin, P.Yaw);
			const FVector Corners[5] = { FVector(0, 0, 0), FVector(140, 140, 0), FVector(-140, 140, 0), FVector(140, -140, 0), FVector(-140, -140, 0) };
			for (const FVector& C : Corners)
			{
				float Z = 0.f;
				AActor* HitActor = nullptr;
				const FVector Point = Frame.TransformPosition(LocalPivot(P.Type, K) + C);
				if (!GroundHeightAt(World, Point, P.Origin.Z, Z, HitActor))
				{
					return Fail(TEXT("Not enough ground"));
				}
				if (Cast<AVectraBuildingPiece>(HitActor))
				{
					continue;   // our own neighbouring foundation's edge
				}
				if (Z > P.Origin.Z + 40.f)
				{
					return Fail(TEXT("The ground is in the way"));
				}
				if (Z < P.Origin.Z - FoundationDepth - MaxSkirtDepth + 30.f)
				{
					return Fail(TEXT("Too high off the ground"));
				}
			}
			break;
		}

		case EVectraPieceType::Floor:
		case EVectraPieceType::FloorFrame:
		case EVectraPieceType::Roof:
		{
			if (K.Z < 1)
			{
				return Fail(TEXT("Floors go on top of walls"));
			}

			if (FindStairs(B, FIntVector(K.X, K.Y, K.Z - 1)))
			{
				return Fail(TEXT("Stairs need that space"));
			}

			auto WallSupported = [this, B](const FIntVector& Cell)
			{
				FIntVector Edges[4];
				CellEdges(Cell, Cell.Z - 1, Edges);
				for (const FIntVector& E : Edges)
				{
					const AVectraBuildingPiece* W = FindWall(B, E);
					if (W && SupportsAbove(W->PieceType))
					{
						return true;
					}
				}
				return false;
			};

			bool bSupported = WallSupported(K);
			if (!bSupported)
			{
				// one cell of overhang from a floor that sits on walls
				const FIntVector N[4] = { K + FIntVector(1, 0, 0), K + FIntVector(-1, 0, 0), K + FIntVector(0, 1, 0), K + FIntVector(0, -1, 0) };
				for (const FIntVector& Cell : N)
				{
					const AVectraBuildingPiece* S = FindSurface(B, Cell);
					if (S && S->PieceType != EVectraPieceType::Roof && WallSupported(Cell))
					{
						bSupported = true;
						break;
					}
				}
			}

			if (!bSupported)
			{
				return Fail(TEXT("Needs walls underneath"));
			}
			break;
		}

		case EVectraPieceType::Stairs:
		{
			if (FindStairs(B, K))
			{
				return Fail(TEXT("Something is already there"));
			}

			const AVectraBuildingPiece* Under = FindSurface(B, K);
			if (!Under || !IsSurface(Under->PieceType))
			{
				return Fail(TEXT("Stairs go on a foundation or floor"));
			}

			if (FindSurface(B, FIntVector(K.X, K.Y, K.Z + 1)))
			{
				return Fail(TEXT("A floor above is in the way"));
			}
			break;
		}

		case EVectraPieceType::ToolCupboard:
		{
			if (FindCupboard(B))
			{
				return Fail(TEXT("This base already has a tool cupboard"));
			}

			const AVectraBuildingPiece* Under = FindSurface(B, K);
			if (!Under || !IsSurface(Under->PieceType))
			{
				return Fail(TEXT("Place it on a foundation or floor"));
			}

			if (FindStairs(B, K))
			{
				return Fail(TEXT("Stairs are in the way"));
			}
			break;
		}

		case EVectraPieceType::Door:
		case EVectraPieceType::DoubleDoor:
		case EVectraPieceType::GarageDoor:
		case EVectraPieceType::WindowBars:
		{
			const AVectraBuildingPiece* Frame = FindWall(B, K);
			if (!Frame || Frame->PieceType != GetInsertFrame(P.Type))
			{
				return Fail(*FString::Printf(TEXT("Aim at a %s"), *GetPieceName(GetInsertFrame(P.Type)).ToString().ToLower()));
			}

			if (FindDoor(B, K))
			{
				return Fail(TEXT("That opening is already filled"));
			}
			break;
		}

		default:
		{
			// walls
			if (FindWall(B, K))
			{
				return Fail(TEXT("There's already a wall there"));
			}

			FIntVector CellA, CellB;
			EdgeCells(K, CellA, CellB);
			const AVectraBuildingPiece* SA = FindSurface(B, CellA);
			const AVectraBuildingPiece* SB = FindSurface(B, CellB);
			const bool bOnSurface = (SA && IsSurface(SA->PieceType)) || (SB && IsSurface(SB->PieceType));
			if (!bOnSurface)
			{
				return Fail(TEXT("Walls go on the edge of a foundation or floor"));
			}
			break;
		}
		}
	}

	// ---------- players standing in the way ----------
	FVector BoxCentre, BoxExtent;
	PieceBlockingBox(P.Type, BoxCentre, BoxExtent);
	const FVector WorldCentre = PieceXf.TransformPosition(BoxCentre);

	if (World->OverlapAnyTestByObjectType(WorldCentre, PieceXf.GetRotation(), FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(BoxExtent)))
	{
		return Fail(TEXT("A player is in the way"));
	}

	// trees and ore nodes
	{
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, WorldCentre, PieceXf.GetRotation(), FCollisionObjectQueryParams(ECC_WorldDynamic), FCollisionShape::MakeBox(BoxExtent));
		for (const FOverlapResult& O : Overlaps)
		{
			if (Cast<AVectraResourceNode>(O.GetActor()))
			{
				return Fail(TEXT("A tree or rock is in the way"));
			}
		}
	}

	return true;
}

// =====================================================================================
//  Privilege
// =====================================================================================

bool UVectraBuildingSubsystem::IsAuthorizedOnCupboard(const AVectraBuildingPiece* Cupboard, const FString& PlayerId) const
{
	if (!Cupboard || PlayerId.IsEmpty())
	{
		return false;
	}

	if (Cupboard->IsAuthorized(PlayerId))
	{
		return true;
	}

	// teammates of anyone on the list count too
	const AVectraWorldState* State = AVectraWorldState::Get(this);
	if (State)
	{
		for (const FString& Other : Cupboard->AuthorizedPlayers)
		{
			if (State->AreTeammates(Other, PlayerId))
			{
				return true;
			}
		}
	}
	return false;
}

bool UVectraBuildingSubsystem::IsBuildingBlocked(const FVector& Location, const FString& PlayerId) const
{
	for (const TPair<int32, TArray<TWeakObjectPtr<AVectraBuildingPiece>>>& Pair : Buildings)
	{
		const AVectraBuildingPiece* Cupboard = FindCupboard(Pair.Key);
		if (Cupboard && FVector::DistSquared(Cupboard->GetActorLocation(), Location) < FMath::Square(PrivilegeRadius) &&
			!IsAuthorizedOnCupboard(Cupboard, PlayerId))
		{
			return true;
		}
	}

	return false;
}

bool UVectraBuildingSubsystem::HasBuildingPrivilege(const FVector& Location, const FString& PlayerId) const
{
	for (const TPair<int32, TArray<TWeakObjectPtr<AVectraBuildingPiece>>>& Pair : Buildings)
	{
		const AVectraBuildingPiece* Cupboard = FindCupboard(Pair.Key);
		if (Cupboard && FVector::DistSquared(Cupboard->GetActorLocation(), Location) < FMath::Square(PrivilegeRadius) &&
			IsAuthorizedOnCupboard(Cupboard, PlayerId))
		{
			return true;
		}
	}

	return false;
}

// =====================================================================================
//  Upkeep and decay
// =====================================================================================

void UVectraBuildingSubsystem::GetUpkeepPerDay(int32 BuildingId, TMap<FName, float>& OutCost) const
{
	OutCost.Reset();
	const TArray<TWeakObjectPtr<AVectraBuildingPiece>>* List = GetBuilding(BuildingId);
	if (!List)
	{
		return;
	}

	for (const TWeakObjectPtr<AVectraBuildingPiece>& Entry : *List)
	{
		const AVectraBuildingPiece* Piece = Entry.Get();
		FName Item;
		float PerDay = 0.f;
		if (Piece && !Piece->IsActorBeingDestroyed() && VectraBuild::GetUpkeepPerDay(Piece->PieceType, Piece->Grade, Item, PerDay))
		{
			OutCost.FindOrAdd(Item) += PerDay;
		}
	}
}

FString UVectraBuildingSubsystem::DescribeUpkeep(int32 BuildingId) const
{
	TMap<FName, float> Cost;
	GetUpkeepPerDay(BuildingId, Cost);

	const AVectraBuildingPiece* Cupboard = FindCupboard(BuildingId);
	const UVectraInventoryComponent* Stock = Cupboard ? Cupboard->GetUpkeepInventory() : nullptr;

	if (Cost.Num() == 0)
	{
		return TEXT("Upkeep: nothing (twig only)");
	}

	FString Line = TEXT("Upkeep per day: ");
	float Hours = TNumericLimits<float>::Max();
	bool bFirst = true;
	for (const TPair<FName, float>& Pair : Cost)
	{
		Line += FString::Printf(TEXT("%s%d %s"), bFirst ? TEXT("") : TEXT(", "), FMath::CeilToInt(Pair.Value), *VectraItems::GetDisplayName(Pair.Key).ToString());
		bFirst = false;
		const int32 Have = Stock ? Stock->CountItem(Pair.Key) : 0;
		Hours = FMath::Min(Hours, Have / Pair.Value * 24.f);
	}

	if (Hours < 1.f)
	{
		return Line + TEXT("\nNOT PROTECTED: the base is decaying. Put resources in here");
	}
	if (Hours > 24.f * 7.f)
	{
		return Line + TEXT("\nProtected for over a week");
	}
	return Line + FString::Printf(TEXT("\nProtected for %dh"), FMath::FloorToInt(Hours));
}

void UVectraBuildingSubsystem::RunUpkeep()
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	const float DayFraction = UpkeepInterval / 86400.f;
	const float HourFraction = UpkeepInterval / 3600.f;

	TArray<int32> Ids;
	Buildings.GetKeys(Ids);

	for (const int32 BuildingId : Ids)
	{
		const TArray<TWeakObjectPtr<AVectraBuildingPiece>>* List = GetBuilding(BuildingId);
		if (!List)
		{
			continue;
		}

		AVectraBuildingPiece* Cupboard = FindCupboard(BuildingId);
		UVectraInventoryComponent* Stock = Cupboard ? Cupboard->GetUpkeepInventory() : nullptr;

		// pay this interval's share, item by item. Whatever can't be paid decays
		TSet<FName> Unpaid;
		if (Stock)
		{
			TMap<FName, float> Cost;
			GetUpkeepPerDay(BuildingId, Cost);
			TMap<FName, float>& Debt = UpkeepDebt.FindOrAdd(BuildingId);

			for (const TPair<FName, float>& Pair : Cost)
			{
				float& Owed = Debt.FindOrAdd(Pair.Key);
				Owed += Pair.Value * DayFraction;
				const int32 Whole = FMath::FloorToInt(Owed);
				if (Whole <= 0)
				{
					continue;
				}

				if (Stock->CountItem(Pair.Key) >= Whole)
				{
					Stock->RemoveItem(Pair.Key, Whole);
					Owed -= Whole;
				}
				else
				{
					Unpaid.Add(Pair.Key);
					Owed = 0.f;   // don't pile up a debt; the base decays instead
				}
			}
		}

		// decay: pieces with no cupboard at all, or whose resource ran out
		TArray<AVectraBuildingPiece*> ToDecay;
		for (const TWeakObjectPtr<AVectraBuildingPiece>& Entry : *List)
		{
			AVectraBuildingPiece* Piece = Entry.Get();
			if (!Piece || Piece->IsActorBeingDestroyed() || Piece->PieceType == EVectraPieceType::ToolCupboard)
			{
				continue;
			}

			bool bDecays = !Cupboard;
			if (!bDecays)
			{
				FName Item;
				float PerDay = 0.f;
				bDecays = VectraBuild::GetUpkeepPerDay(Piece->PieceType, Piece->Grade, Item, PerDay) && Unpaid.Contains(Item);
			}

			if (bDecays)
			{
				ToDecay.Add(Piece);
			}
		}

		for (AVectraBuildingPiece* Piece : ToDecay)
		{
			Piece->ApplyDecay(Piece->GetMaxHealth() * HourFraction / VectraBuild::GetDecayHours(Piece->Grade));
		}
	}

	// forget debts of buildings that are gone
	for (auto It = UpkeepDebt.CreateIterator(); It; ++It)
	{
		if (!Buildings.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

// =====================================================================================
//  Stability: anything that isn't held up by foundations falls down
// =====================================================================================

void UVectraBuildingSubsystem::RequestStabilityCheck(int32 BuildingId)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	PendingStability.Add(BuildingId);

	if (!World->GetTimerManager().IsTimerActive(StabilityTimer))
	{
		World->GetTimerManager().SetTimer(StabilityTimer, this, &UVectraBuildingSubsystem::RunStabilityChecks, 0.15f, false);
	}
}

void UVectraBuildingSubsystem::RunStabilityChecks()
{
	TSet<int32> ToCheck = MoveTemp(PendingStability);
	PendingStability.Reset();

	for (const int32 BuildingId : ToCheck)
	{
		const TArray<TWeakObjectPtr<AVectraBuildingPiece>>* List = GetBuilding(BuildingId);
		if (!List)
		{
			continue;
		}

		TArray<AVectraBuildingPiece*> Pieces;
		int32 MaxLevel = 0;
		for (const TWeakObjectPtr<AVectraBuildingPiece>& Entry : *List)
		{
			if (AVectraBuildingPiece* Piece = Entry.Get())
			{
				if (!Piece->IsActorBeingDestroyed())
				{
					Pieces.Add(Piece);
					MaxLevel = FMath::Max(MaxLevel, Piece->GridKey.Z);
				}
			}
		}

		TSet<FIntVector> OkSurfaces;     // cells with a held-up foundation / floor / roof
		TSet<FIntVector> OkWalls;        // edges with a held-up wall
		TSet<FIntVector> OkWallSupport;  // edges with a held-up full-height wall
		TSet<AVectraBuildingPiece*> Ok;

		// foundations stand on the ground
		for (AVectraBuildingPiece* Piece : Pieces)
		{
			if (Piece->PieceType == EVectraPieceType::Foundation)
			{
				Ok.Add(Piece);
				OkSurfaces.Add(Piece->GridKey);
			}
		}

		for (int32 Level = 0; Level <= MaxLevel; ++Level)
		{
			// walls on held-up surfaces at this level (not on roofs)
			for (AVectraBuildingPiece* Piece : Pieces)
			{
				if (!IsWallSlot(Piece->PieceType) || Piece->GridKey.Z != Level)
				{
					continue;
				}

				FIntVector A, Bc;
				EdgeCells(Piece->GridKey, A, Bc);
				const AVectraBuildingPiece* SA = OkSurfaces.Contains(A) ? FindSurface(BuildingId, A) : nullptr;
				const AVectraBuildingPiece* SB = OkSurfaces.Contains(Bc) ? FindSurface(BuildingId, Bc) : nullptr;
				if ((SA && IsSurface(SA->PieceType)) || (SB && IsSurface(SB->PieceType)))
				{
					Ok.Add(Piece);
					OkWalls.Add(Piece->GridKey);
					if (SupportsAbove(Piece->PieceType))
					{
						OkWallSupport.Add(Piece->GridKey);
					}
				}
			}

			// floors and roofs one level up, sitting on those walls
			TArray<AVectraBuildingPiece*> Direct;
			for (AVectraBuildingPiece* Piece : Pieces)
			{
				if (!IsUpperSurface(Piece->PieceType) || Piece->GridKey.Z != Level + 1)
				{
					continue;
				}

				FIntVector Edges[4];
				CellEdges(Piece->GridKey, Level, Edges);
				for (const FIntVector& E : Edges)
				{
					if (OkWallSupport.Contains(E))
					{
						Direct.Add(Piece);
						break;
					}
				}
			}

			for (AVectraBuildingPiece* Piece : Direct)
			{
				Ok.Add(Piece);
				OkSurfaces.Add(Piece->GridKey);
			}

			// one cell of overhang next to a floor that sits on walls
			for (AVectraBuildingPiece* Piece : Pieces)
			{
				if (!IsUpperSurface(Piece->PieceType) || Piece->GridKey.Z != Level + 1 || Ok.Contains(Piece))
				{
					continue;
				}

				for (AVectraBuildingPiece* Base : Direct)
				{
					const FIntVector D = Base->GridKey - Piece->GridKey;
					if (Base->PieceType != EVectraPieceType::Roof && FMath::Abs(D.X) + FMath::Abs(D.Y) == 1)
					{
						Ok.Add(Piece);
						OkSurfaces.Add(Piece->GridKey);
						break;
					}
				}
			}
		}

		// things standing on surfaces, and doors in their doorways
		for (AVectraBuildingPiece* Piece : Pieces)
		{
			if (Piece->PieceType == EVectraPieceType::Stairs || Piece->PieceType == EVectraPieceType::ToolCupboard)
			{
				if (OkSurfaces.Contains(Piece->GridKey))
				{
					Ok.Add(Piece);
				}
			}
			else if (IsInsert(Piece->PieceType))
			{
				if (OkWalls.Contains(Piece->GridKey))
				{
					Ok.Add(Piece);
				}
			}
		}

		// anything left has nothing holding it up
		for (AVectraBuildingPiece* Piece : Pieces)
		{
			if (!Ok.Contains(Piece))
			{
				Piece->Destroy();
			}
		}
	}
}
