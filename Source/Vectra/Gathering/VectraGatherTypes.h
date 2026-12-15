// Vectra - gathering tools and resource node types

#pragma once

#include "CoreMinimal.h"
#include "VectraGatherTypes.generated.h"

UENUM(BlueprintType)
enum class EVectraNodeType : uint8
{
	Tree,        // jungle broadleaf
	PineTree,    // snow
	DeadTree,    // desert / volcanic
	Cactus,      // desert
	StoneOre,
	MetalOre,
	SulfurOre,
	Hemp,        // pick with E for cloth
	BerryBush,   // pick with E for berries (food + a little water)
	Count UMETA(Hidden)
};

/** How good a tool is at each job */
struct FVectraToolStats
{
	FName Item;
	float WoodPerHit = 0.f;
	float OrePerHit = 0.f;
	float SwingInterval = 1.f;   // seconds between swings
	float Damage = 0.f;          // vs players and building pieces
	float Range = 220.f;         // cm from the eyes
	int32 Shape = 0;             // first-person look: 0 rock, 1 hatchet, 2 pickaxe
	FLinearColor HeadColor = FLinearColor::Gray;
};

namespace VectraGather
{
	/** nullptr if the item isn't a gathering tool */
	VECTRA_API const FVectraToolStats* GetToolStats(FName Item);

	VECTRA_API bool IsTree(EVectraNodeType Type);
	VECTRA_API bool IsOre(EVectraNodeType Type);

	/** Picked by hand with the interact key */
	VECTRA_API bool IsPickable(EVectraNodeType Type);

	/** Main resource a node gives, and how much it holds when it spawns */
	VECTRA_API FName GetPrimaryItem(EVectraNodeType Type);
	VECTRA_API int32 GetPrimaryAmount(EVectraNodeType Type);

	/** Optional extra (ore nodes also give some stone). Amount per unit of primary */
	VECTRA_API FName GetSecondaryItem(EVectraNodeType Type);
	VECTRA_API float GetSecondaryRatio(EVectraNodeType Type);

	VECTRA_API FText GetNodeName(EVectraNodeType Type);

	/** Server-wide gather rate: every hit and every node's total (Jonah 2026-12-15: +50%) */
	constexpr float GatherRateMultiplier = 1.5f;

	/** Hitting the glowing weak spot gives this much more */
	constexpr float WeakSpotBonus = 2.0f;
	constexpr float WeakSpotRadius = 45.f;
}
