// Vectra - scatters trees, ore and hemp over the map by biome, and regrows them

#include "Gathering/VectraResourceSubsystem.h"
#include "Gathering/VectraResourceNode.h"
#include "World/VectraPOIMarker.h"
#include "Building/VectraBuildingPiece.h"
#include "Inventory/VectraLootContainer.h"
#include "World/VectraRespawnRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "GameFramework/Pawn.h"

DEFINE_LOG_CATEGORY_STATIC(LogVectraResources, Log, All);

static constexpr float SpacingCell = 600.f;

bool UVectraResourceSubsystem::LoadBiomeGrid()
{
	// may run twice on a listen server (footstep sounds load it lazily): start clean
	BiomeCells.Reset();

	// each wipe's map can have its own biome layout (Vectra_BiomeGrid_<MapName>.txt from the world
	// generator run with a new --seed); without one, fall back to the shared grid
	FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("WorldGen"), TEXT("Vectra_BiomeGrid.txt"));
	if (const UWorld* World = GetWorld())
	{
		const FString MapName = UWorld::RemovePIEPrefix(World->GetMapName());
		const FString PerMap = FPaths::Combine(FPaths::ProjectDir(), TEXT("WorldGen"), FString::Printf(TEXT("Vectra_BiomeGrid_%s.txt"), *MapName));
		if (FPaths::FileExists(PerMap))
		{
			Path = PerMap;
		}
	}
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *Path) || Lines.Num() < 2)
	{
		UE_LOG(LogVectraResources, Warning, TEXT("No biome grid at %s - resources will not spawn"), *Path);
		return false;
	}

	TArray<FString> Header;
	Lines[0].ParseIntoArrayWS(Header);
	if (Header.Num() < 5 || Header[0] != TEXT("VECTRA_BIOME_GRID"))
	{
		UE_LOG(LogVectraResources, Warning, TEXT("Biome grid header not recognised"));
		return false;
	}

	GridSize = FCString::Atoi(*Header[1]);
	GridMin = FVector2D(FCString::Atof(*Header[2]), FCString::Atof(*Header[3]));
	GridExtent = FCString::Atof(*Header[4]);

	Grid.SetNumUninitialized(GridSize * GridSize);
	for (int32 Row = 0; Row < GridSize; ++Row)
	{
		const FString& Line = Lines.IsValidIndex(Row + 1) ? Lines[Row + 1] : FString();
		for (int32 Col = 0; Col < GridSize; ++Col)
		{
			const TCHAR C = Line.IsValidIndex(Col) ? Line[Col] : TEXT('w');
			Grid[Row * GridSize + Col] = C;
			if (C != TEXT('w'))
			{
				BiomeCells.FindOrAdd(C).Add(Row * GridSize + Col);
			}
		}
	}

	return GridSize > 0;
}

TCHAR UVectraResourceSubsystem::GetBiomeAtLazy(const FVector& Location)
{
	if (GridSize <= 1 && !bTriedGridLoad)
	{
		bTriedGridLoad = true;
		LoadBiomeGrid();
	}
	return GetBiomeAt(Location);
}

TCHAR UVectraResourceSubsystem::GetBiomeAt(const FVector& Location) const
{
	if (GridSize <= 1)
	{
		return TEXT('w');
	}

	const int32 Col = FMath::RoundToInt((Location.X - GridMin.X) / GridExtent * (GridSize - 1));
	const int32 Row = FMath::RoundToInt((Location.Y - GridMin.Y) / GridExtent * (GridSize - 1));
	if (Col < 0 || Row < 0 || Col >= GridSize || Row >= GridSize)
	{
		return TEXT('w');
	}

	return Grid[Row * GridSize + Col];
}

void UVectraResourceSubsystem::SpawnInitialNodes()
{
	UWorld* World = GetWorld();
	if (!World || bSpawned || World->GetNetMode() == NM_Client)
	{
		return;
	}
	bSpawned = true;

	if (!LoadBiomeGrid())
	{
		return;
	}

	for (TActorIterator<AVectraPOIMarker> It(World); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		Keepouts.Add(FVector4(L.X, L.Y, L.Z, It->GetRadiusCm() + 1500.f));
	}

	// how many of each node per biome
	struct FPlan { TCHAR Biome; EVectraNodeType Type; int32 Count; };
	const FPlan Plans[] = {
		{ 'j', EVectraNodeType::Tree,      900 },
		{ 'j', EVectraNodeType::StoneOre,   60 },
		{ 'j', EVectraNodeType::MetalOre,   40 },
		{ 'j', EVectraNodeType::SulfurOre,  20 },
		{ 'j', EVectraNodeType::Hemp,      220 },
		{ 'j', EVectraNodeType::BerryBush, 160 },

		{ 'd', EVectraNodeType::DeadTree,   90 },
		{ 'd', EVectraNodeType::Cactus,    140 },
		{ 'd', EVectraNodeType::StoneOre,  120 },
		{ 'd', EVectraNodeType::MetalOre,   90 },
		{ 'd', EVectraNodeType::SulfurOre,  80 },
		{ 'd', EVectraNodeType::Hemp,       60 },
		{ 's', EVectraNodeType::BerryBush,  60 },

		{ 's', EVectraNodeType::PineTree,  700 },
		{ 's', EVectraNodeType::StoneOre,  150 },
		{ 's', EVectraNodeType::MetalOre,  110 },
		{ 's', EVectraNodeType::SulfurOre,  60 },

		{ 'v', EVectraNodeType::DeadTree,   60 },
		{ 'v', EVectraNodeType::StoneOre,   60 },
		{ 'v', EVectraNodeType::MetalOre,   80 },
		{ 'v', EVectraNodeType::SulfurOre, 120 },
	};

	int32 Spawned = 0, Wanted = 0;
	for (const FPlan& Plan : Plans)
	{
		Wanted += Plan.Count;
		for (int32 i = 0; i < Plan.Count; ++i)
		{
			Spawned += SpawnNode(Plan.Type, Plan.Biome) ? 1 : 0;
		}
	}

	UE_LOG(LogVectraResources, Log, TEXT("Spawned %d of %d resource nodes"), Spawned, Wanted);
}

bool UVectraResourceSubsystem::SpawnNode(EVectraNodeType Type, TCHAR Biome, bool bRespawn, const FVector& Near, float NearRadius)
{
	UWorld* World = GetWorld();
	const TArray<int32>* Cells = BiomeCells.Find(Biome);
	if (!World || !Cells || Cells->Num() == 0)
	{
		return false;
	}

	const float NodeCellSize = GridExtent / (GridSize - 1);
	const bool bOre = VectraGather::IsOre(Type);

	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		float X, Y;
		if (NearRadius > 0.f)
		{
			// a spot near the old one, still in the same biome
			const float Angle = FMath::FRandRange(0.f, 2.f * PI);
			const float Dist = NearRadius * FMath::Sqrt(FMath::FRand());
			X = Near.X + FMath::Cos(Angle) * Dist;
			Y = Near.Y + FMath::Sin(Angle) * Dist;
			if (GetBiomeAt(FVector(X, Y, 0.f)) != Biome)
			{
				continue;
			}
		}
		else
		{
			const int32 Cell = (*Cells)[FMath::RandRange(0, Cells->Num() - 1)];
			X = GridMin.X + (Cell % GridSize) * NodeCellSize + FMath::FRandRange(-0.5f, 0.5f) * NodeCellSize;
			Y = GridMin.Y + (Cell / GridSize) * NodeCellSize + FMath::FRandRange(-0.5f, 0.5f) * NodeCellSize;
		}

		// spacing
		const FIntPoint Key(FMath::FloorToInt(X / SpacingCell), FMath::FloorToInt(Y / SpacingCell));
		if (Occupied.Contains(Key))
		{
			continue;
		}

		// stay out of outposts
		bool bBlocked = false;
		for (const FVector4& K : Keepouts)
		{
			if (FVector2D::DistSquared(FVector2D(K.X, K.Y), FVector2D(X, Y)) < FMath::Square(K.W))
			{
				bBlocked = true;
				break;
			}
		}
		if (bBlocked)
		{
			continue;
		}

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraResourceSpawn), false);
		if (!World->LineTraceSingleByChannel(Hit, FVector(X, Y, 60000.f), FVector(X, Y, -10000.f), ECC_Visibility, Params))
		{
			continue;
		}

		AActor* HitActor = Hit.GetActor();
		if (Cast<AVectraResourceNode>(HitActor) || Cast<AVectraBuildingPiece>(HitActor) || Cast<AVectraLootContainer>(HitActor) ||
			Cast<APawn>(HitActor) || Cast<AVectraPOIMarker>(HitActor))
		{
			continue;
		}

		// above the beach and not on the steepest slopes (ore can sit on steeper ground)
		if (Hit.ImpactPoint.Z < 250.f || Hit.ImpactNormal.Z < (bOre ? 0.70f : 0.80f))
		{
			continue;
		}

		// regrowth never pops in next to or in view of a player, or inside a base
		if (bRespawn && !VectraRespawn::IsSpotAllowed(World, Hit.ImpactPoint))
		{
			continue;
		}

		// trees stand up straight; ore lumps lean with the slope and sink in a little
		FRotator Rot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
		FVector Loc = Hit.ImpactPoint;
		if (bOre)
		{
			Rot = FRotationMatrix::MakeFromZX(Hit.ImpactNormal, Rot.Vector()).Rotator();
			Loc -= Hit.ImpactNormal * 15.f;
		}
		else
		{
			Loc.Z -= 20.f;
		}

		const FTransform Xf(Rot, Loc);
		AVectraResourceNode* Node = World->SpawnActorDeferred<AVectraResourceNode>(AVectraResourceNode::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Node)
		{
			return false;
		}

		Node->InitNode(Type);
		Node->FinishSpawning(Xf);
		Node->OnDestroyed.AddDynamic(this, &UVectraResourceSubsystem::OnNodeDestroyed);
		if (bRespawn)
		{
			UE_LOG(LogVectraResources, Log, TEXT("Respawn: node regrew at %s, nearest player %.0f m"), *Loc.ToCompactString(), VectraRespawn::NearestPlayerMeters(World, Loc));
		}

		NodeInfo.Add(Node, TPair<EVectraNodeType, TCHAR>(Type, Biome));
		Occupied.Add(Key);
		return true;
	}

	return false;
}

void UVectraResourceSubsystem::OnNodeDestroyed(AActor* DestroyedActor)
{
	UWorld* World = GetWorld();
	TPair<EVectraNodeType, TCHAR> Info;
	if (!NodeInfo.RemoveAndCopyValue(DestroyedActor, Info) || !World || World->bIsTearingDown)
	{
		return;
	}

	const FVector L = DestroyedActor->GetActorLocation();
	Occupied.Remove(FIntPoint(FMath::FloorToInt(L.X / SpacingCell), FMath::FloorToInt(L.Y / SpacingCell)));

	const float Delay = UVectraRespawnSettings::Get().GetNodeSeconds();
	UE_LOG(LogVectraResources, Log, TEXT("Respawn: node used up at %s, regrows in %.0f s"), *L.ToCompactString(), Delay);
	ScheduleRespawn(Info.Key, Info.Value, L, Delay);
}

void UVectraResourceSubsystem::ScheduleRespawn(EVectraNodeType Type, TCHAR Biome, const FVector& OldLocation, float Delay)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &UVectraResourceSubsystem::Regrow, Type, Biome, OldLocation),
		FMath::Max(Delay, 1.f), false);
}

void UVectraResourceSubsystem::Regrow(EVectraNodeType Type, TCHAR Biome, FVector OldLocation)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	const UVectraRespawnSettings& S = UVectraRespawnSettings::Get();
	const float NearRadius = FMath::Max(S.NodeRegrowRadiusMeters, 0.f) * 100.f;

	// usually close to where it was (a farmed hill fills back up), sometimes anywhere in the biome;
	// either way the biome keeps the same number of nodes
	bool bRegrown = false;
	if (NearRadius > 0.f && FMath::FRand() < S.NodeRegrowNearbyChance)
	{
		bRegrown = SpawnNode(Type, Biome, true, OldLocation, NearRadius);
	}
	if (!bRegrown)
	{
		bRegrown = SpawnNode(Type, Biome, true);
	}
	if (!bRegrown)
	{
		ScheduleRespawn(Type, Biome, OldLocation, S.RetrySeconds);
	}
}
