// Vectra - tiered loot tables for crates, barrels, vaults and events

#include "Inventory/VectraLootTables.h"

namespace VectraLoot
{
	static FVectraLootPick MakePick(const TCHAR* Item, int32 Weight, int32 Min = 1, int32 Max = 1)
	{
		FVectraLootPick Out;
		Out.Item = FName(Item);
		Out.Weight = Weight;
		Out.Min = Min;
		Out.Max = FMath::Max(Min, Max);
		return Out;
	}

	static FVectraLootTable MakeTable(const TCHAR* Id, int32 MinRolls, int32 MaxRolls, TArray<FVectraLootPick> Guaranteed, TArray<FVectraLootPick> Picks)
	{
		FVectraLootTable Out;
		Out.Id = FName(Id);
		Out.MinRolls = MinRolls;
		Out.MaxRolls = FMath::Max(MinRolls, MaxRolls);
		Out.Guaranteed = MoveTemp(Guaranteed);
		Out.Picks = MoveTemp(Picks);
		return Out;
	}

	const TArray<FVectraLootTable>& GetAll()
	{
		//                       item            weight  min  max
		static const TArray<FVectraLootTable> Tables = {

			// ---- barrels: smash for salvage and components ----
			MakeTable(TEXT("barrel"), 1, 2,
			{ MakePick(TEXT("scrap"), 0, 2, 5) },
			{
				MakePick(TEXT("metal_fragments"), 20, 10, 35),
				MakePick(TEXT("cloth"),           15,  4, 12),
				MakePick(TEXT("rope"),             8),
				MakePick(TEXT("spring_coil"),      6),
				MakePick(TEXT("metal_pipe"),       6),
				MakePick(TEXT("alloy_plate"),      8),
				MakePick(TEXT("gears"),            5),
				MakePick(TEXT("tech_trash"),       2),
				MakePick(TEXT("pistol_ammo"),      8,  6, 12),
				MakePick(TEXT("shotgun_shells"),   6,  3,  6),
				MakePick(TEXT("bandage"),          6),
				MakePick(TEXT("charcoal"),         6, 20, 50),
			}),

			// ---- Supply Crate (tier 1) ----
			MakeTable(TEXT("crate"), 2, 3,
			{ MakePick(TEXT("scrap"), 0, 5, 10) },
			{
				MakePick(TEXT("stone_hatchet"),   10),
				MakePick(TEXT("stone_pickaxe"),   10),
				MakePick(TEXT("hatchet"),          4),
				MakePick(TEXT("pickaxe"),          4),
				MakePick(TEXT("junk_scattergun"),  4),
				MakePick(TEXT("revolver"),         3),
				MakePick(TEXT("pistol"),           1),
				MakePick(TEXT("wood_helmet"),      6),
				MakePick(TEXT("hide_vest"),        6),
				MakePick(TEXT("hide_pants"),       6),
				MakePick(TEXT("pistol_ammo"),     10, 10, 24),
				MakePick(TEXT("shotgun_shells"),   8,  4, 10),
				MakePick(TEXT("bandage"),          8,  1,  2),
				MakePick(TEXT("rope"),             8,  1,  2),
				MakePick(TEXT("spring_coil"),      7),
				MakePick(TEXT("metal_pipe"),       7),
				MakePick(TEXT("alloy_plate"),      6),
				MakePick(TEXT("gears"),            5),
				MakePick(TEXT("trigger_group"),    2),
				MakePick(TEXT("tech_trash"),       2),
				MakePick(TEXT("chip_mk1"),         3),
				MakePick(TEXT("can_of_beans"),     5),
				MakePick(TEXT("water_bottle"),     5),
				MakePick(TEXT("metal_fragments"),  8, 25, 75),
			}),

			// ---- small themed crates at outposts ----
			MakeTable(TEXT("food_crate"), 2, 3, {},
			{
				MakePick(TEXT("can_of_beans"),    10, 1, 2),
				MakePick(TEXT("granola_bar"),     10, 1, 3),
				MakePick(TEXT("water_bottle"),    10, 1, 2),
				MakePick(TEXT("field_ration"),     3),
				MakePick(TEXT("berries"),          5, 3, 6),
			}),

			MakeTable(TEXT("med_crate"), 1, 2, {},
			{
				MakePick(TEXT("bandage"),         12, 1, 3),
				MakePick(TEXT("medical_syringe"),  8, 1, 2),
				MakePick(TEXT("trauma_kit"),       2),
				MakePick(TEXT("cloth"),            6, 10, 25),
			}),

			// ---- Military Crate (tier 2 outposts) ----
			MakeTable(TEXT("military"), 3, 4,
			{ MakePick(TEXT("scrap"), 0, 10, 20) },
			{
				MakePick(TEXT("semi_rifle"),       5),
				MakePick(TEXT("pistol"),           5),
				MakePick(TEXT("smg"),              3),
				MakePick(TEXT("pump_shotgun"),     3),
				MakePick(TEXT("rifle"),            1),
				MakePick(TEXT("lr300"),            1),
				MakePick(TEXT("bolt_rifle"),       1),
				MakePick(TEXT("road_sign_vest"),   4),
				MakePick(TEXT("road_sign_kilt"),   4),
				MakePick(TEXT("metal_facemask"),   2),
				MakePick(TEXT("rifle_ammo"),      10, 20, 60),
				MakePick(TEXT("pistol_ammo"),      8, 20, 40),
				MakePick(TEXT("shotgun_shells"),   6, 8, 16),
				MakePick(TEXT("medical_syringe"),  8, 1, 2),
				MakePick(TEXT("trauma_kit"),       2),
				MakePick(TEXT("hq_metal"),         6, 5, 15),
				MakePick(TEXT("spring_coil"),      6, 1, 2),
				MakePick(TEXT("trigger_group"),    5),
				MakePick(TEXT("gears"),            5, 1, 3),
				MakePick(TEXT("metal_pipe"),       5, 1, 3),
				MakePick(TEXT("optic_lens"),       2),
				MakePick(TEXT("servo_motor"),      2),
				MakePick(TEXT("tech_trash"),       4, 1, 2),
				MakePick(TEXT("breach_charge"),    2),
				MakePick(TEXT("grenade_40mm"),     2, 1, 3),
				MakePick(TEXT("chip_mk2"),         2),
				MakePick(TEXT("field_ration"),     3),
			}),

			// ---- Vault Crate (behind chip doors, and the volcano) ----
			MakeTable(TEXT("elite"), 4, 5,
			{ MakePick(TEXT("scrap"), 0, 20, 35) },
			{
				MakePick(TEXT("rifle"),            5),
				MakePick(TEXT("lr300"),            5),
				MakePick(TEXT("bolt_rifle"),       4),
				MakePick(TEXT("grenade_launcher"), 2),
				MakePick(TEXT("ember_lmg"),        1),
				MakePick(TEXT("metal_chestplate"), 3),
				MakePick(TEXT("ferro_greaves"),    3),
				MakePick(TEXT("metal_facemask"),   4),
				MakePick(TEXT("obsidian_helm"),    1),
				MakePick(TEXT("rifle_ammo"),      10, 40, 90),
				MakePick(TEXT("grenade_40mm"),     3, 2, 4),
				MakePick(TEXT("trauma_kit"),       6, 1, 2),
				MakePick(TEXT("hq_metal"),         8, 15, 30),
				MakePick(TEXT("servo_motor"),      4),
				MakePick(TEXT("optic_lens"),       4),
				MakePick(TEXT("trigger_group"),    5, 1, 2),
				MakePick(TEXT("lava_glass"),       6, 2, 5),
				MakePick(TEXT("breach_charge"),    4, 1, 2),
				MakePick(TEXT("shaped_charge"),    2),
				MakePick(TEXT("chip_mk3"),         2),
			}),

			// ---- cargo airship locked crates: the best loot in the game ----
			MakeTable(TEXT("cargo"), 5, 7,
			{ MakePick(TEXT("scrap"), 0, 40, 60), MakePick(TEXT("lava_glass"), 0, 3, 6) },
			{
				MakePick(TEXT("rifle"),            6),
				MakePick(TEXT("lr300"),            6),
				MakePick(TEXT("bolt_rifle"),       4),
				MakePick(TEXT("grenade_launcher"), 3),
				MakePick(TEXT("ember_lmg"),        3),
				MakePick(TEXT("metal_chestplate"), 4),
				MakePick(TEXT("ferro_greaves"),    4),
				MakePick(TEXT("obsidian_helm"),    3),
				MakePick(TEXT("rifle_ammo"),      10, 60, 120),
				MakePick(TEXT("grenade_40mm"),     4, 3, 6),
				MakePick(TEXT("trauma_kit"),       6, 2, 3),
				MakePick(TEXT("hq_metal"),         8, 25, 50),
				MakePick(TEXT("servo_motor"),      4, 1, 2),
				MakePick(TEXT("optic_lens"),       4, 1, 2),
				MakePick(TEXT("shaped_charge"),    4, 1, 2),
				MakePick(TEXT("breach_charge"),    4, 2, 3),
				MakePick(TEXT("chip_mk3"),         3),
			}),
		};
		return Tables;
	}

	const FVectraLootTable* Find(FName TableId)
	{
		for (const FVectraLootTable& Table : GetAll())
		{
			if (Table.Id == TableId)
			{
				return &Table;
			}
		}
		return nullptr;
	}

	void Roll(FName TableId, TArray<FVectraItemStack>& OutStacks)
	{
		const FVectraLootTable* Table = Find(TableId);
		if (!Table)
		{
			return;
		}

		auto Give = [&OutStacks](const FVectraLootPick& Pick)
		{
			if (VectraItems::Find(Pick.Item))
			{
				OutStacks.Add(FVectraItemStack(Pick.Item, FMath::RandRange(Pick.Min, Pick.Max)));
			}
		};

		for (const FVectraLootPick& Pick : Table->Guaranteed)
		{
			Give(Pick);
		}

		// weighted draws without putting the drawn pick back
		TArray<FVectraLootPick> Pool = Table->Picks;
		const int32 Rolls = FMath::RandRange(Table->MinRolls, Table->MaxRolls);
		for (int32 r = 0; r < Rolls && Pool.Num() > 0; ++r)
		{
			int32 Total = 0;
			for (const FVectraLootPick& Pick : Pool)
			{
				Total += FMath::Max(0, Pick.Weight);
			}
			if (Total <= 0)
			{
				break;
			}

			int32 Ticket = FMath::RandRange(0, Total - 1);
			for (int32 i = 0; i < Pool.Num(); ++i)
			{
				Ticket -= FMath::Max(0, Pool[i].Weight);
				if (Ticket < 0)
				{
					Give(Pool[i]);
					Pool.RemoveAt(i);
					break;
				}
			}
		}
	}
}
