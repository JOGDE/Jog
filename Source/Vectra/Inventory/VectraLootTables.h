// Vectra - tiered loot tables for crates, barrels, vaults and events

#pragma once

#include "CoreMinimal.h"
#include "Inventory/VectraItemTypes.h"

/** One weighted choice in a loot table */
struct FVectraLootPick
{
	FName Item;
	int32 Weight = 10;
	int32 Min = 1;
	int32 Max = 1;
};

/**
 *  A loot table: every Guaranteed line is always given, then MinRolls..MaxRolls different
 *  picks are drawn by weight (the same pick is never drawn twice in one container).
 */
struct FVectraLootTable
{
	FName Id;
	int32 MinRolls = 1;
	int32 MaxRolls = 2;
	TArray<FVectraLootPick> Guaranteed;
	TArray<FVectraLootPick> Picks;
};

/**
 *  Loot tables by id, built from Jonah's loot design (2026-12-15). Weights are his drop chances in %.
 *    barrel       - breakable, everywhere (Flux-Core, components)
 *    crate        - "Scrap Piles & Toolboxes": Common (white) gear
 *    industrial   - "Industrial Crates": Uncommon (blue) gear
 *    food_crate / med_crate - small themed crates at outposts
 *    military     - "Military & High-Sec Lockers": Rare (purple) gear
 *    elite        - "Boss Vaults" (chip vaults, the volcano): Epic (gold) gear
 *    cargo        - cargo airship crates: Epic gear, more of it, plus Airdrop Signals
 *    airdrop      - "Airdrop Exclusives": one Legendary (red) item + Epic gear
 *  60% of guns rolled come with one magazine of their ammo.
 *  Edit the numbers in VectraLootTables.cpp. Docs/ITEMS.md explains the roster.
 */
namespace VectraLoot
{
	VECTRA_API const FVectraLootTable* Find(FName TableId);

	/** Rolls a table into stacks (one stack per item; the inventory splits them as it adds) */
	VECTRA_API void Roll(FName TableId, TArray<FVectraItemStack>& OutStacks);

	/** Every table, for debugging and the docs */
	VECTRA_API const TArray<FVectraLootTable>& GetAll();
}
