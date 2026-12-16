// Vectra - scatters trees, ore and hemp over the map by biome, and regrows them

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Gathering/VectraGatherTypes.h"
#include "VectraResourceSubsystem.generated.h"

class AVectraResourceNode;

/**
 *  Server only. Reads WorldGen/Vectra_BiomeGrid.txt (written by the map generator) to know which
 *  biome every part of the map is, then spawns nodes with per-biome counts.
 *  When a node is used up, a new one of the same kind grows somewhere else in that biome.
 */
UCLASS()
class VECTRA_API UVectraResourceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Spawn everything. Called once by the game mode */
	void SpawnInitialNodes();

	/** Biome letter at a world location: s d j v, or w for water / off the map */
	TCHAR GetBiomeAt(const FVector& Location) const;

	/** Same, but loads the grid on first use (clients: footstep surfaces) */
	TCHAR GetBiomeAtLazy(const FVector& Location);

protected:

	bool LoadBiomeGrid();
	/** bRespawn: keep away from players and bases. NearRadius > 0: pick a spot within that distance of Near */
	bool SpawnNode(EVectraNodeType Type, TCHAR Biome, bool bRespawn = false, const FVector& Near = FVector::ZeroVector, float NearRadius = 0.f);

	/** Regrows a used-up node after the timer in VectraRespawnSettings (NodeRespawnMin/MaxMinutes) */
	void ScheduleRespawn(EVectraNodeType Type, TCHAR Biome, const FVector& OldLocation, float Delay);

	/** Timer callback: regrow nearby or anywhere in the biome; if players are in the way, try again later */
	void Regrow(EVectraNodeType Type, TCHAR Biome, FVector OldLocation);

	UFUNCTION()
	void OnNodeDestroyed(AActor* DestroyedActor);

	int32 GridSize = 0;
	FVector2D GridMin = FVector2D::ZeroVector;
	float GridExtent = 0.f;
	TArray<TCHAR> Grid;
	bool bTriedGridLoad = false;

	/** Cells of each biome, for picking random spots */
	TMap<TCHAR, TArray<int32>> BiomeCells;

	/** What each node was, so it can regrow */
	TMap<AActor*, TPair<EVectraNodeType, TCHAR>> NodeInfo;

	/** Simple spacing check: occupied 6 m cells */
	TSet<FIntPoint> Occupied;

	/** Outpost areas nodes stay out of */
	TArray<FVector4> Keepouts;

	bool bSpawned = false;
};
