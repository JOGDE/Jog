// Vectra - item definitions and item stacks

#include "Inventory/VectraItemTypes.h"
#include "Combat/VectraRaidTypes.h"

namespace VectraItems
{
	static FVectraItemDef MakeItem(const TCHAR* Id, const TCHAR* Name, int32 MaxStack, const FLinearColor& Color)
	{
		FVectraItemDef Def;
		Def.Id = FName(Id);
		Def.DisplayName = FText::FromString(Name);
		Def.MaxStack = MaxStack;
		Def.Color = Color;
		return Def;
	}

	static FVectraItemDef MakeWeapon(const TCHAR* Id, const TCHAR* Name, const TCHAR* ClassPath, const FLinearColor& Color, const TCHAR* Ammo)
	{
		FVectraItemDef Def = MakeItem(Id, Name, 1, Color);
		Def.WeaponClass = FSoftClassPath(ClassPath);
		Def.AmmoItem = FName(Ammo);
		return Def;
	}

	const TArray<FVectraItemDef>& GetAll()
	{
		static const TArray<FVectraItemDef> Items = {
			// Item ids are internal and never change (saves, recipes and code use them);
			// the display names are Vectra's own. Full roster with tiers: Docs/ITEMS.md.

			// Jonah's 20-gun sheet (2026-12-15). Several guns share one of the template's weapon Blueprints for
			// the model until Astra makes real ones; stats and recoil come from Combat/VectraGunTypes.cpp.
			// The first item listed for a Blueprint is what a world pickup of that Blueprint gives you.
			MakeWeapon(TEXT("apex_47"), TEXT("Apex-47"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.40f, 0.34f, 0.24f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("rivet_9"), TEXT("Rivet-9"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"), FLinearColor(0.55f, 0.45f, 0.22f), TEXT("steel_nails")),
			MakeWeapon(TEXT("thumper_gl"), TEXT("Thumper-GL"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_GrenadeLauncher.BP_ShooterWeapon_GrenadeLauncher_C"), FLinearColor(0.32f, 0.36f, 0.26f), TEXT("grenade_40mm")),
			MakeWeapon(TEXT("cinder_7"), TEXT("Cinder-7"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.62f, 0.28f, 0.10f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("valkyrie_m"), TEXT("Valkyrie-M"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.22f, 0.23f, 0.25f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("scrapper_556"), TEXT("Scrapper 5.56"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.42f, 0.36f, 0.26f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("jolt_x"), TEXT("Jolt-X"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.25f, 0.45f, 0.70f), TEXT("arc_cell")),
			MakeWeapon(TEXT("skitter"), TEXT("Skitter"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"), FLinearColor(0.40f, 0.40f, 0.42f), TEXT("pistol_ammo")),
			MakeWeapon(TEXT("buzzsaw_45"), TEXT("Buzzsaw-45"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.34f, 0.30f, 0.24f), TEXT("pistol_ammo")),
			MakeWeapon(TEXT("slag_hammer"), TEXT("Slag-Hammer"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.55f, 0.25f, 0.12f), TEXT("slag_shells")),
			MakeWeapon(TEXT("breacher_12"), TEXT("Breacher-12"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.30f, 0.30f, 0.32f), TEXT("shotgun_shells")),
			MakeWeapon(TEXT("shrapnel_8"), TEXT("Shrapnel-8"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.45f, 0.32f, 0.22f), TEXT("shotgun_shells")),
			MakeWeapon(TEXT("kinetic_0"), TEXT("Kinetic-0"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.55f, 0.48f, 0.30f), TEXT("shotgun_shells")),
			MakeWeapon(TEXT("rail_spike"), TEXT("Rail-Spike"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.70f, 0.35f, 0.15f), TEXT("rail_slug")),
			MakeWeapon(TEXT("long_line"), TEXT("Long-Line"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.42f, 0.28f, 0.18f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("vulture_308"), TEXT("Vulture-308"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.38f, 0.40f, 0.28f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("deadeye_mk2"), TEXT("Deadeye-MkII"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.33f, 0.36f, 0.28f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("overclock_lmg"), TEXT("Overclock LMG"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.45f, 0.60f, 0.75f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("arc_welder"), TEXT("Arc-Welder"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.75f, 0.60f, 0.20f), TEXT("arc_cell")),
			MakeWeapon(TEXT("harpoon_x"), TEXT("Harpoon-X"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.40f, 0.34f, 0.26f), TEXT("harpoon_bolt")),
			// legendary (red) cargo-airship versions: better numbers now, their special tricks later
			MakeWeapon(TEXT("proto_rail_spike"), TEXT("\"Prototype\" Rail-Spike"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.85f, 0.20f, 0.15f), TEXT("rail_slug")),
			MakeWeapon(TEXT("vented_overclock"), TEXT("\"Vented\" Overclock LMG"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.85f, 0.20f, 0.15f), TEXT("rifle_ap")),
			MakeWeapon(TEXT("hyper_arc_welder"), TEXT("\"Hyper-Arc\" Welder"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"), FLinearColor(0.85f, 0.20f, 0.15f), TEXT("arc_cell")),

			// tools
			MakeItem(TEXT("building_plan"),   TEXT("Building Plan"),    1,    FLinearColor(0.20f, 0.35f, 0.65f)),
			MakeItem(TEXT("hammer"),          TEXT("Hammer"),           1,    FLinearColor(0.55f, 0.40f, 0.20f)),
			MakeItem(TEXT("rock"),            TEXT("Rock"),             1,    FLinearColor(0.45f, 0.45f, 0.43f)),
			MakeItem(TEXT("stone_hatchet"),   TEXT("Stone Hatchet"),    1,    FLinearColor(0.50f, 0.42f, 0.30f)),
			MakeItem(TEXT("stone_pickaxe"),   TEXT("Stone Pickaxe"),    1,    FLinearColor(0.48f, 0.44f, 0.36f)),
			MakeItem(TEXT("hatchet"),         TEXT("Iron Hatchet"),     1,    FLinearColor(0.45f, 0.50f, 0.58f)),
			MakeItem(TEXT("pickaxe"),         TEXT("Iron Pickaxe"),     1,    FLinearColor(0.42f, 0.48f, 0.56f)),

			// deployables
			MakeItem(TEXT("workbench1"),      TEXT("Workbench Level 1"), 1,   FLinearColor(0.40f, 0.28f, 0.16f)),
			MakeItem(TEXT("furnace"),         TEXT("Furnace"),          1,    FLinearColor(0.45f, 0.18f, 0.10f)),
			MakeItem(TEXT("workbench2"),      TEXT("The Rig-Bench"),   1,   FLinearColor(0.35f, 0.32f, 0.20f)),
			MakeItem(TEXT("workbench3"),      TEXT("Kinetic Forge"),   1,   FLinearColor(0.30f, 0.34f, 0.30f)),
			MakeItem(TEXT("small_box"),       TEXT("Small Storage Box"), 1,   FLinearColor(0.50f, 0.34f, 0.18f)),
			MakeItem(TEXT("large_box"),       TEXT("Large Storage Box"), 1,   FLinearColor(0.46f, 0.30f, 0.14f)),
			MakeItem(TEXT("sleeping_bag"),    TEXT("Bedroll"),          1,    FLinearColor(0.20f, 0.40f, 0.30f)),

			// locks
			MakeItem(TEXT("key_lock"),        TEXT("Key Lock"),         1,    FLinearColor(0.55f, 0.45f, 0.25f)),
			MakeItem(TEXT("code_lock"),       TEXT("Keypad Lock"),      1,    FLinearColor(0.30f, 0.35f, 0.40f)),
			MakeItem(TEXT("door_key"),        TEXT("Door Key"),         1,    FLinearColor(0.75f, 0.65f, 0.30f)),

			// armor (worn in the clothing slots)
			MakeItem(TEXT("wood_helmet"),     TEXT("Crude Helmet"),        1,    FLinearColor(0.45f, 0.30f, 0.15f)),
			MakeItem(TEXT("metal_facemask"),  TEXT("Reinforced Hardhat"),       1,    FLinearColor(0.40f, 0.42f, 0.46f)),
			MakeItem(TEXT("obsidian_helm"),   TEXT("Ballistic Mask"),    1,    FLinearColor(0.10f, 0.08f, 0.12f)),
			MakeItem(TEXT("apex_visor"),      TEXT("Apex Tactical Visor"), 1, FLinearColor(0.80f, 0.65f, 0.15f)),
			MakeItem(TEXT("kevlar_rig"),      TEXT("Kevlar Rig"),       1,    FLinearColor(0.30f, 0.34f, 0.28f)),
			MakeItem(TEXT("apex_overcharger"),TEXT("Apex Overcharger"), 1,    FLinearColor(0.80f, 0.65f, 0.15f)),
			MakeItem(TEXT("apex_dread"),      TEXT("Apex Dread Armor"), 1,    FLinearColor(0.80f, 0.15f, 0.12f)),
			MakeItem(TEXT("hide_vest"),       TEXT("Padded Vest"),      1,    FLinearColor(0.60f, 0.50f, 0.35f)),
			MakeItem(TEXT("road_sign_vest"),  TEXT("Scrap Vest"), 1,  FLinearColor(0.70f, 0.60f, 0.20f)),
			MakeItem(TEXT("metal_chestplate"),TEXT("Kinetic Shield Vest"),    1,    FLinearColor(0.38f, 0.40f, 0.44f)),
			MakeItem(TEXT("hide_pants"),      TEXT("Padded Trousers"),  1,    FLinearColor(0.55f, 0.48f, 0.35f)),
			MakeItem(TEXT("road_sign_kilt"),  TEXT("Salvage Plate Tassets"), 1, FLinearColor(0.65f, 0.55f, 0.22f)),
			MakeItem(TEXT("ferro_greaves"),   TEXT("Ferro Greaves"),    1,    FLinearColor(0.36f, 0.38f, 0.42f)),

			// resources
			MakeItem(TEXT("wood"),            TEXT("Wood"),             1000, FLinearColor(0.45f, 0.28f, 0.12f)),
			MakeItem(TEXT("stone"),           TEXT("Stone"),            1000, FLinearColor(0.50f, 0.50f, 0.50f)),
			MakeItem(TEXT("metal_fragments"), TEXT("Iron Shards"),      1000, FLinearColor(0.35f, 0.40f, 0.45f)),
			MakeItem(TEXT("cloth"),           TEXT("Cloth"),            1000, FLinearColor(0.75f, 0.70f, 0.55f)),
			MakeItem(TEXT("scrap"),           TEXT("Flux-Core"),        1000, FLinearColor(0.35f, 0.80f, 1.00f)),   // id kept as "scrap" so saves and recipes still match
			MakeItem(TEXT("metal_ore"),       TEXT("Iron Ore"),         1000, FLinearColor(0.55f, 0.30f, 0.15f)),
			MakeItem(TEXT("sulfur_ore"),      TEXT("Brimstone Ore"),    1000, FLinearColor(0.85f, 0.75f, 0.15f)),
			MakeItem(TEXT("charcoal"),        TEXT("Charcoal"),         1000, FLinearColor(0.12f, 0.12f, 0.12f)),
			MakeItem(TEXT("sulfur"),          TEXT("Brimstone"),        1000, FLinearColor(0.90f, 0.85f, 0.30f)),
			MakeItem(TEXT("gunpowder"),       TEXT("Blast Powder"),     500,  FLinearColor(0.25f, 0.25f, 0.28f)),
			MakeItem(TEXT("hq_metal"),        TEXT("Ferro Ingot"),      100,  FLinearColor(0.55f, 0.62f, 0.70f)),
			MakeItem(TEXT("lava_glass"),      TEXT("Lava Glass"),       50,   FLinearColor(0.60f, 0.12f, 0.05f)),

			// components (found in loot, or crafted from raw materials and Flux-Core)
			MakeItem(TEXT("rope"),            TEXT("Cordage"),          50,   FLinearColor(0.60f, 0.50f, 0.30f)),
			MakeItem(TEXT("gears"),           TEXT("Cog Set"),          20,   FLinearColor(0.55f, 0.55f, 0.60f)),
			MakeItem(TEXT("metal_pipe"),      TEXT("Steel Tube"),       20,   FLinearColor(0.40f, 0.45f, 0.50f)),
			MakeItem(TEXT("tech_trash"),      TEXT("Circuit Board"),    20,   FLinearColor(0.20f, 0.55f, 0.35f)),
			MakeItem(TEXT("spring_coil"),     TEXT("Spring Coil"),      20,   FLinearColor(0.60f, 0.62f, 0.66f)),
			MakeItem(TEXT("alloy_plate"),     TEXT("Alloy Plate"),      20,   FLinearColor(0.48f, 0.52f, 0.58f)),
			MakeItem(TEXT("trigger_group"),   TEXT("Trigger Group"),    10,   FLinearColor(0.25f, 0.27f, 0.30f)),
			MakeItem(TEXT("optic_lens"),      TEXT("Optic Lens"),       10,   FLinearColor(0.50f, 0.75f, 0.90f)),
			MakeItem(TEXT("servo_motor"),     TEXT("Servo Motor"),      10,   FLinearColor(0.30f, 0.45f, 0.70f)),

			// gun attachments: open the inventory while holding a gun and click one to fit it (Combat/VectraAttachmentTypes.cpp)
			MakeItem(TEXT("holo_sight"),      TEXT("Holo-Dot Sight"),     5, FLinearColor(0.55f, 0.85f, 0.55f)),
			MakeItem(TEXT("ranger_scope"),    TEXT("Ranger 3x Scope"),    5, FLinearColor(0.35f, 0.55f, 0.45f)),
			MakeItem(TEXT("heatseer_scope"),  TEXT("Heat-Seer 6x Scope"), 5, FLinearColor(0.85f, 0.40f, 0.20f)),
			MakeItem(TEXT("hush_can"),        TEXT("Hush-Can Suppressor"),5, FLinearColor(0.20f, 0.22f, 0.24f)),
			MakeItem(TEXT("kick_brake"),      TEXT("Kick-Brake"),         5, FLinearColor(0.45f, 0.42f, 0.38f)),
			MakeItem(TEXT("spin_booster"),    TEXT("Spin-Booster"),       5, FLinearColor(0.60f, 0.50f, 0.30f)),
			MakeItem(TEXT("fat_mag"),         TEXT("Fat-Mag"),            5, FLinearColor(0.35f, 0.35f, 0.30f)),
			MakeItem(TEXT("snap_mag"),        TEXT("Snap-Mag"),           5, FLinearColor(0.50f, 0.45f, 0.25f)),
			MakeItem(TEXT("anchor_grip"),     TEXT("Anchor Grip"),        5, FLinearColor(0.40f, 0.30f, 0.20f)),
			MakeItem(TEXT("gyro_brace"),      TEXT("Gyro Brace"),         5, FLinearColor(0.30f, 0.45f, 0.65f)),

			// access chips: open outpost vaults (Mk1 opens tier 2 vaults, Mk2 tier 3, Mk3 the volcano core)
			MakeItem(TEXT("chip_mk1"),        TEXT("Access Chip Mk1"),  5,    FLinearColor(0.30f, 0.70f, 0.85f)),
			MakeItem(TEXT("chip_mk2"),        TEXT("Access Chip Mk2"),  5,    FLinearColor(0.80f, 0.55f, 0.15f)),
			MakeItem(TEXT("chip_mk3"),        TEXT("Access Chip Mk3"),  5,    FLinearColor(0.85f, 0.15f, 0.15f)),

			// ammo
			MakeItem(TEXT("pistol_ammo"),     TEXT("Light Rounds"),   128,  FLinearColor(0.85f, 0.75f, 0.30f)),
			MakeItem(TEXT("grenade_40mm"),    TEXT("Pipe Bomb Round"),       12,   FLinearColor(0.35f, 0.40f, 0.20f)),
			MakeItem(TEXT("rifle_ammo"),      TEXT("Dirty 5.56mm"),     120,  FLinearColor(0.85f, 0.55f, 0.20f)),
			MakeItem(TEXT("shotgun_shells"),  TEXT("Improvised Shells"),  64,   FLinearColor(0.75f, 0.20f, 0.15f)),
			MakeItem(TEXT("rifle_ap"),        TEXT("5.56mm AP"),        90,   FLinearColor(0.70f, 0.70f, 0.30f)),
			MakeItem(TEXT("steel_nails"),     TEXT("Steel Nails"),      180,  FLinearColor(0.60f, 0.62f, 0.66f)),
			MakeItem(TEXT("slag_shells"),     TEXT("High-Pressure Slag"), 32, FLinearColor(0.85f, 0.40f, 0.10f)),
			MakeItem(TEXT("arc_cell"),        TEXT("Energy Capacitor Cell"), 80,   FLinearColor(0.30f, 0.65f, 0.95f)),
			MakeItem(TEXT("rail_slug"),       TEXT("Rail Slug"),        20,   FLinearColor(0.70f, 0.40f, 0.20f)),
			MakeItem(TEXT("harpoon_bolt"),    TEXT("Harpoon Bolt"),     12,   FLinearColor(0.50f, 0.45f, 0.35f)),

			// explosives (placed on a wall or door, then they blow after a fuse)
			MakeItem(TEXT("breach_charge"),   TEXT("Breach Charge"),    10,   FLinearColor(0.55f, 0.45f, 0.20f)),
			MakeItem(TEXT("shaped_charge"),   TEXT("Shaped Charge"),    10,   FLinearColor(0.70f, 0.15f, 0.10f)),

			// airdrop: throw it and a retro dropship flies over and drops a red-tier crate where it lands
			MakeItem(TEXT("drop_signal"),     TEXT("Airdrop Signal"),   1,    FLinearColor(0.95f, 0.25f, 0.55f)),

			// medical
			MakeItem(TEXT("bandage"),         TEXT("Cloth Wrap Bandage"), 5,    FLinearColor(0.90f, 0.90f, 0.90f)),
			MakeItem(TEXT("medical_syringe"), TEXT("Adrenaline Pen"),   3,    FLinearColor(0.85f, 0.20f, 0.20f)),
			MakeItem(TEXT("phoenix_injector"), TEXT("Phoenix Injector"), 1,  FLinearColor(0.95f, 0.55f, 0.10f)),
			MakeItem(TEXT("trauma_kit"),      TEXT("Medkit-Nano"),      2,    FLinearColor(0.85f, 0.85f, 0.25f)),
			MakeItem(TEXT("grapple_fuel"),    TEXT("Grapple Fuel Canister"), 3, FLinearColor(0.30f, 0.80f, 0.70f)),   // tactical ready again
			// downed: hold E to pick yourself up (used up); carrying one also makes you revive teammates faster
			MakeItem(TEXT("suture_kit"),      TEXT("Quantum Suture Kit"), 1,  FLinearColor(0.30f, 0.90f, 0.75f)),

			// shields: recharge the shield on your chest piece (hold and click, like meds)
			MakeItem(TEXT("scrap_battery"),     TEXT("Scrap Battery"),      6, FLinearColor(0.35f, 0.60f, 0.95f)),
			MakeItem(TEXT("shield_cell_bundle"),TEXT("Shield Cell Bundle"), 3, FLinearColor(0.25f, 0.45f, 1.00f)),
			MakeItem(TEXT("overcharge_core"),   TEXT("Overcharge Core"),    2, FLinearColor(0.55f, 0.35f, 1.00f)),

			// food and water
			MakeItem(TEXT("can_of_beans"),    TEXT("Tinned Stew"),      10,   FLinearColor(0.60f, 0.35f, 0.20f)),
			MakeItem(TEXT("granola_bar"),     TEXT("Trail Bar"),        10,   FLinearColor(0.70f, 0.55f, 0.30f)),
			MakeItem(TEXT("field_ration"),    TEXT("Field Ration"),     5,    FLinearColor(0.40f, 0.45f, 0.25f)),
			MakeItem(TEXT("water_bottle"),    TEXT("Water Flask"),      5,    FLinearColor(0.25f, 0.50f, 0.85f)),
			MakeItem(TEXT("berries"),         TEXT("Wild Berries"),     20,   FLinearColor(0.55f, 0.10f, 0.30f)),
			MakeItem(TEXT("cactus_flesh"),    TEXT("Cactus Flesh"),     20,   FLinearColor(0.35f, 0.60f, 0.30f)),
		};

		// the raid and base defense set lives in its own file (Combat/VectraRaidTypes.cpp)
		static const TArray<FVectraItemDef> AllItems = []()
		{
			TArray<FVectraItemDef> Out = Items;
			VectraRaid::AppendItems(Out);
			return Out;
		}();
		return AllItems;
	}

	int32 GetRarity(FName Id)
	{
		// Jonah's loot design (2026-12-15): white / blue / purple / gold / red
		static const TMap<FName, int32> Rarity = {
			// Common
			{ TEXT("scrapper_556"), 0 }, { TEXT("rivet_9"), 0 }, { TEXT("skitter"), 0 },
			{ TEXT("rifle_ammo"), 0 }, { TEXT("steel_nails"), 0 }, { TEXT("shotgun_shells"), 0 }, { TEXT("pistol_ammo"), 0 },
			{ TEXT("bandage"), 0 }, { TEXT("holo_sight"), 0 }, { TEXT("kick_brake"), 0 }, { TEXT("anchor_grip"), 0 }, { TEXT("snap_mag"), 0 }, { TEXT("slag_grenade"), 0 }, { TEXT("scrap_battery"), 0 }, { TEXT("wood_helmet"), 0 }, { TEXT("road_sign_vest"), 0 }, { TEXT("hide_vest"), 0 }, { TEXT("hide_pants"), 0 },
			// Uncommon
			{ TEXT("cinder_7"), 1 }, { TEXT("buzzsaw_45"), 1 }, { TEXT("breacher_12"), 1 }, { TEXT("long_line"), 1 }, { TEXT("shrapnel_8"), 1 }, { TEXT("thumper_gl"), 1 },
			{ TEXT("rifle_ap"), 1 }, { TEXT("slag_shells"), 1 }, { TEXT("arc_cell"), 1 }, { TEXT("grenade_40mm"), 1 },
			{ TEXT("medical_syringe"), 1 }, { TEXT("grapple_fuel"), 1 }, { TEXT("ranger_scope"), 1 }, { TEXT("hush_can"), 1 }, { TEXT("spin_booster"), 1 }, { TEXT("fat_mag"), 1 }, { TEXT("shock_grenade"), 1 }, { TEXT("shield_cell_bundle"), 1 }, { TEXT("kevlar_rig"), 1 }, { TEXT("metal_facemask"), 1 }, { TEXT("road_sign_kilt"), 1 }, { TEXT("breach_charge"), 1 },
			// Rare
			{ TEXT("valkyrie_m"), 2 }, { TEXT("jolt_x"), 2 }, { TEXT("vulture_308"), 2 }, { TEXT("deadeye_mk2"), 2 }, { TEXT("slag_hammer"), 2 }, { TEXT("kinetic_0"), 2 },
			{ TEXT("metal_chestplate"), 2 }, { TEXT("obsidian_helm"), 2 }, { TEXT("ferro_greaves"), 2 }, { TEXT("trauma_kit"), 2 }, { TEXT("heatseer_scope"), 2 }, { TEXT("gyro_brace"), 2 }, { TEXT("thermite_cluster"), 2 }, { TEXT("suture_kit"), 2 }, { TEXT("overcharge_core"), 2 }, { TEXT("harpoon_bolt"), 2 },
			// Epic
			{ TEXT("apex_47"), 3 }, { TEXT("rail_spike"), 3 }, { TEXT("overclock_lmg"), 3 }, { TEXT("arc_welder"), 3 }, { TEXT("harpoon_x"), 3 },
			{ TEXT("apex_overcharger"), 3 }, { TEXT("apex_visor"), 3 }, { TEXT("phoenix_injector"), 3 }, { TEXT("rail_slug"), 3 }, { TEXT("shaped_charge"), 3 }, { TEXT("drop_signal"), 3 },
			// Legendary (cargo airship only)
			{ TEXT("proto_rail_spike"), 4 }, { TEXT("vented_overclock"), 4 }, { TEXT("hyper_arc_welder"), 4 }, { TEXT("apex_dread"), 4 },
		};
		const int32* Found = Rarity.Find(Id);
		return Found ? *Found : -1;
	}

	FLinearColor GetRarityColor(int32 InRarity)
	{
		switch (InRarity)
		{
		case 0:  return FLinearColor(0.85f, 0.85f, 0.85f);   // white
		case 1:  return FLinearColor(0.20f, 0.55f, 1.00f);   // blue
		case 2:  return FLinearColor(0.65f, 0.30f, 0.95f);   // purple
		case 3:  return FLinearColor(1.00f, 0.75f, 0.10f);   // gold
		case 4:  return FLinearColor(1.00f, 0.15f, 0.10f);   // red
		default: return FLinearColor::Transparent;
		}
	}

	const FVectraItemDef* Find(FName Id)
	{
		if (Id.IsNone())
		{
			return nullptr;
		}

		for (const FVectraItemDef& Def : GetAll())
		{
			if (Def.Id == Id)
			{
				return &Def;
			}
		}

		return nullptr;
	}

	int32 GetMaxStack(FName Id)
	{
		const FVectraItemDef* Def = Find(Id);
		return Def ? Def->MaxStack : 1;
	}

	FText GetDisplayName(FName Id)
	{
		const FVectraItemDef* Def = Find(Id);
		return Def ? Def->DisplayName : FText::FromName(Id);
	}

	FLinearColor GetColor(FName Id)
	{
		const FVectraItemDef* Def = Find(Id);
		return Def ? Def->Color : FLinearColor::Gray;
	}

	bool IsWeapon(FName Id)
	{
		const FVectraItemDef* Def = Find(Id);
		return Def && Def->IsWeapon();
	}

	UClass* LoadWeaponClass(FName Id)
	{
		const FVectraItemDef* Def = Find(Id);
		return (Def && Def->IsWeapon()) ? Def->WeaponClass.TryLoadClass<UObject>() : nullptr;
	}

	FName FindItemForWeaponClass(const UClass* WeaponClass)
	{
		for (const UClass* Class = WeaponClass; Class; Class = Class->GetSuperClass())
		{
			const FString Path = Class->GetPathName();

			for (const FVectraItemDef& Def : GetAll())
			{
				if (Def.IsWeapon() && Def.WeaponClass.ToString() == Path)
				{
					return Def.Id;
				}
			}
		}

		return NAME_None;
	}

	FName GetAmmoItem(FName WeaponId)
	{
		const FVectraItemDef* Def = Find(WeaponId);
		return Def ? Def->AmmoItem : NAME_None;
	}
}
