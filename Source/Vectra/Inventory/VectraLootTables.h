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
 *  Loot tables by id. Tiers, low to high:
 *    barrel       - breakable, roadside and outposts (salvage, components)
 *    crate        - Supply Crate, tier 1 (basic tools, crude guns, Mk1 chips)
 *    food_crate / med_crate - small themed crates at outposts
 *    military     - Military Crate, tier 2 outposts (mid guns, armor, Mk2 chips)
 *    elite        - Vault Crate, behind access-chip doors and in the volcano (top guns, Lava Glass)
 *    cargo        - locked crates on the cargo airship (the best loot in the game)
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
