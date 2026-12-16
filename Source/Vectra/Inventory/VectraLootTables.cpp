// Vectra - tiered loot tables for crates, barrels, vaults and events

#include "Inventory/VectraLootTables.h"
#include "Combat/VectraGunTypes.h"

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

			// ---- barrels: smash for Flux-Core and components ----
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
				MakePick(TEXT("steel_nails"),      8, 15, 30),
				MakePick(TEXT("rifle_ammo"),       6, 8, 16),
				MakePick(TEXT("shotgun_shells"),   6,  3,  6),
				MakePick(TEXT("bandage"),          6),
				MakePick(TEXT("scrap_battery"),    5),
				MakePick(TEXT("charcoal"),         6, 20, 50),
			}),

			// ---- Scrap Piles & Toolboxes: Common (Jonah's drop chances as weights) ----
			MakeTable(TEXT("crate"), 2, 3,
			{ MakePick(TEXT("scrap"), 0, 5, 10) },
			{
				MakePick(TEXT("scrapper_556"),    45),
				MakePick(TEXT("rivet_9"),         55),
				MakePick(TEXT("skitter"),         60),
				MakePick(TEXT("rifle_ammo"),     140, 40, 40),   // Dirty 5.56mm x40
				MakePick(TEXT("steel_nails"),    120, 60, 60),
				MakePick(TEXT("shotgun_shells"), 100, 12, 12),   // Improvised Shells x12
				MakePick(TEXT("bandage"),        120, 1, 2),
				MakePick(TEXT("scrap_battery"),  100, 1, 2),     // shields
				MakePick(TEXT("holo_sight"),      25),            // attachments
				MakePick(TEXT("kick_brake"),      20),
				MakePick(TEXT("anchor_grip"),     20),
				MakePick(TEXT("snap_mag"),        20),
				MakePick(TEXT("slag_grenade"),    30),            // grenades
				MakePick(TEXT("road_sign_vest"),  50),            // Scrap Vest
				MakePick(TEXT("wood_helmet"),     40),            // Crude Helmet
				MakePick(TEXT("scrap"),           90, 15, 25),    // Flux-Core
				// Vectra extras: tools, components, food, Mk1 chips
				MakePick(TEXT("stone_hatchet"),   40),
				MakePick(TEXT("stone_pickaxe"),   40),
				MakePick(TEXT("hatchet"),         15),
				MakePick(TEXT("pickaxe"),         15),
				MakePick(TEXT("hide_pants"),      30),
				MakePick(TEXT("rope"),            40, 1, 2),
				MakePick(TEXT("spring_coil"),     40),
				MakePick(TEXT("metal_pipe"),      40),
				MakePick(TEXT("alloy_plate"),     30),
				MakePick(TEXT("gears"),           25),
				MakePick(TEXT("trigger_group"),   10),
				MakePick(TEXT("chip_mk1"),        15),
				MakePick(TEXT("can_of_beans"),    25),
				MakePick(TEXT("water_bottle"),    25),
			}),

			// ---- Industrial Crates: Uncommon ----
			MakeTable(TEXT("industrial"), 2, 4,
			{ MakePick(TEXT("scrap"), 0, 8, 15) },
			{
				MakePick(TEXT("cinder_7"),        35),
				MakePick(TEXT("buzzsaw_45"),      30),
				MakePick(TEXT("breacher_12"),     35),
				MakePick(TEXT("long_line"),       30),
				MakePick(TEXT("shrapnel_8"),      25),
				MakePick(TEXT("thumper_gl"),      15),
				MakePick(TEXT("rifle_ap"),       100, 30, 30),   // 5.56mm AP x30
				MakePick(TEXT("slag_shells"),     80, 16, 16),   // High-Pressure Slag x16
				MakePick(TEXT("arc_cell"),        70, 40, 40),   // Energy Capacitor Cells x40
				MakePick(TEXT("medical_syringe"), 75),           // Adrenaline Pen
				MakePick(TEXT("shield_cell_bundle"), 70),        // shields
				MakePick(TEXT("grapple_fuel"),    35),
				MakePick(TEXT("ranger_scope"),    25),            // attachments
				MakePick(TEXT("hush_can"),        20),
				MakePick(TEXT("spin_booster"),    20),
				MakePick(TEXT("fat_mag"),         25),
				MakePick(TEXT("holo_sight"),      25),
				MakePick(TEXT("slag_grenade"),    40, 1, 2),      // grenades
				MakePick(TEXT("shock_grenade"),   30, 1, 2),
				MakePick(TEXT("scrap_battery"),   50, 2, 3),
				MakePick(TEXT("kevlar_rig"),      35),
				MakePick(TEXT("metal_facemask"),  35),           // Reinforced Hardhat
				// Vectra extras
				MakePick(TEXT("hq_metal"),        40, 5, 12),
				MakePick(TEXT("spring_coil"),     40, 1, 2),
				MakePick(TEXT("trigger_group"),   30),
				MakePick(TEXT("gears"),           30, 1, 3),
				MakePick(TEXT("metal_pipe"),      30, 1, 3),
				MakePick(TEXT("tech_trash"),      25, 1, 2),
				MakePick(TEXT("road_sign_kilt"),  20),
				MakePick(TEXT("breach_charge"),   10),
				MakePick(TEXT("chip_mk1"),        15),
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
				MakePick(TEXT("suture_kit"),       1),           // Quantum Suture Kit (self-revive)
				MakePick(TEXT("scrap_battery"),    8, 1, 2),
				MakePick(TEXT("shield_cell_bundle"), 3),
				MakePick(TEXT("cloth"),            6, 10, 25),
			}),

			// ---- Military & High-Sec Lockers: Rare ----
			MakeTable(TEXT("military"), 3, 4,
			{ MakePick(TEXT("scrap"), 0, 10, 20) },
			{
				MakePick(TEXT("valkyrie_m"),      30),
				MakePick(TEXT("jolt_x"),          25),
				MakePick(TEXT("vulture_308"),     25),
				MakePick(TEXT("deadeye_mk2"),     25),
				MakePick(TEXT("slag_hammer"),     20),
				MakePick(TEXT("kinetic_0"),       15),
				MakePick(TEXT("metal_chestplate"),35),           // Kinetic Shield Vest
				MakePick(TEXT("obsidian_helm"),   30),           // Ballistic Mask
				MakePick(TEXT("trauma_kit"),      60),           // Medkit-Nano
				MakePick(TEXT("suture_kit"),      20),           // Quantum Suture Kit (self-revive)
				MakePick(TEXT("overcharge_core"), 45),           // shields
				MakePick(TEXT("grapple_fuel"),    40, 1, 2),
				MakePick(TEXT("heatseer_scope"),  15),           // attachments
				MakePick(TEXT("gyro_brace"),      15),
				MakePick(TEXT("ranger_scope"),    25),
				MakePick(TEXT("hush_can"),        25),
				MakePick(TEXT("fat_mag"),         25),
				MakePick(TEXT("slag_grenade"),    40, 2, 3),     // grenades
				MakePick(TEXT("shock_grenade"),   30, 1, 2),
				MakePick(TEXT("thermite_cluster"),25, 1, 2),
				MakePick(TEXT("shield_cell_bundle"), 50, 1, 2),
				// Vectra extras
				MakePick(TEXT("rifle_ap"),        50, 30, 60),
				MakePick(TEXT("slag_shells"),     25, 8, 16),
				MakePick(TEXT("harpoon_bolt"),    10, 2, 4),
				MakePick(TEXT("ferro_greaves"),   15),
				MakePick(TEXT("hq_metal"),        50, 10, 20),
				MakePick(TEXT("trigger_group"),   35),
				MakePick(TEXT("optic_lens"),      20),
				MakePick(TEXT("servo_motor"),     20),
				MakePick(TEXT("tech_trash"),      30, 1, 2),
				MakePick(TEXT("breach_charge"),   20, 1, 2),
				MakePick(TEXT("grenade_40mm"),    15, 2, 3),
				MakePick(TEXT("chip_mk2"),        15),
				MakePick(TEXT("field_ration"),    20),
			}),

			// ---- Boss Vaults (chip vaults, the volcano): Epic ----
			MakeTable(TEXT("elite"), 4, 5,
			{ MakePick(TEXT("scrap"), 0, 20, 35) },
			{
				MakePick(TEXT("apex_47"),         80),
				MakePick(TEXT("rail_spike"),      65),
				MakePick(TEXT("overclock_lmg"),   65),
				MakePick(TEXT("arc_welder"),      50),
				MakePick(TEXT("harpoon_x"),       50),
				MakePick(TEXT("apex_overcharger"),45),
				MakePick(TEXT("apex_visor"),      45),
				MakePick(TEXT("phoenix_injector"),90),
				MakePick(TEXT("suture_kit"),      40),
				MakePick(TEXT("overcharge_core"), 70, 1, 2),
				MakePick(TEXT("heatseer_scope"),  30),
				MakePick(TEXT("gyro_brace"),      30),
				MakePick(TEXT("thermite_cluster"),40, 1, 3),
				// Vectra extras
				MakePick(TEXT("rifle_ap"),        60, 45, 90),
				MakePick(TEXT("rail_slug"),       40, 4, 8),
				MakePick(TEXT("arc_cell"),        30, 40, 80),
				MakePick(TEXT("hq_metal"),        50, 15, 30),
				MakePick(TEXT("lava_glass"),      50, 2, 5),
				MakePick(TEXT("servo_motor"),     30),
				MakePick(TEXT("optic_lens"),      30),
				MakePick(TEXT("shaped_charge"),   20),
				MakePick(TEXT("chip_mk3"),        15),
				MakePick(TEXT("drop_signal"),     15),
			}),

			// ---- cargo airship crates: Epic, plenty of it ----
			MakeTable(TEXT("cargo"), 5, 7,
			{ MakePick(TEXT("scrap"), 0, 40, 60), MakePick(TEXT("lava_glass"), 0, 3, 6) },
			{
				MakePick(TEXT("apex_47"),         80),
				MakePick(TEXT("rail_spike"),      65),
				MakePick(TEXT("overclock_lmg"),   65),
				MakePick(TEXT("arc_welder"),      50),
				MakePick(TEXT("harpoon_x"),       50),
				MakePick(TEXT("apex_overcharger"),45),
				MakePick(TEXT("apex_visor"),      45),
				MakePick(TEXT("phoenix_injector"),90, 1, 2),
				MakePick(TEXT("suture_kit"),      40),
				MakePick(TEXT("overcharge_core"), 70, 1, 2),
				MakePick(TEXT("valkyrie_m"),      40),
				MakePick(TEXT("vulture_308"),     30),
				MakePick(TEXT("rifle_ap"),        70, 60, 120),
				MakePick(TEXT("rail_slug"),       40, 6, 10),
				MakePick(TEXT("hq_metal"),        60, 25, 50),
				MakePick(TEXT("shaped_charge"),   40, 1, 2),
				MakePick(TEXT("drop_signal"),     45),
				MakePick(TEXT("chip_mk3"),        25),
			}),

			// ---- Airdrop: called in with an Airdrop Signal. One Legendary for sure, then Epic gear ----
			MakeTable(TEXT("airdrop_legendary"), 1, 1, {},
			{
				MakePick(TEXT("proto_rail_spike"), 20),
				MakePick(TEXT("vented_overclock"), 20),
				MakePick(TEXT("hyper_arc_welder"), 18),
				MakePick(TEXT("apex_dread"),       15),
			}),

			MakeTable(TEXT("airdrop"), 3, 4,
			{ MakePick(TEXT("scrap"), 0, 50, 80) },
			{
				MakePick(TEXT("apex_47"),         60),
				MakePick(TEXT("overclock_lmg"),   40),
				MakePick(TEXT("apex_overcharger"),40),
				MakePick(TEXT("apex_visor"),      40),
				MakePick(TEXT("phoenix_injector"),80, 1, 2),
				MakePick(TEXT("rifle_ap"),        60, 60, 120),
				MakePick(TEXT("rail_slug"),       40, 6, 10),
				MakePick(TEXT("arc_cell"),        30, 60, 80),
				MakePick(TEXT("shaped_charge"),   30, 1, 2),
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

		// the airdrop always carries one Legendary on top of its own table
		if (TableId == TEXT("airdrop"))
		{
			Roll(TEXT("airdrop_legendary"), OutStacks);
		}

		auto Give = [&OutStacks](const FVectraLootPick& Pick)
		{
			if (!VectraItems::Find(Pick.Item))
			{
				return;
			}
			OutStacks.Add(FVectraItemStack(Pick.Item, FMath::RandRange(Pick.Min, Pick.Max)));

			// Jonah's rule: 60% of guns come with one magazine of their ammo
			if (VectraItems::IsWeapon(Pick.Item) && FMath::FRand() < 0.6f)
			{
				const FName Ammo = VectraItems::GetAmmoItem(Pick.Item);
				const FVectraGunStats* Stats = VectraGuns::Find(Pick.Item);
				if (!Ammo.IsNone() && VectraItems::Find(Ammo))
				{
					OutStacks.Add(FVectraItemStack(Ammo, FMath::Max(Stats ? Stats->MagazineSize : 10, 4)));
				}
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
