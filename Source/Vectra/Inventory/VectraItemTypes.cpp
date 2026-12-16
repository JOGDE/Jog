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

			// guns. Several items share one of the template's weapon Blueprints for the model;
			// their stats and recoil patterns come from Combat/VectraGunTypes.cpp.
			// The first item listed for a Blueprint is what a world pickup of that Blueprint gives you.
			MakeWeapon(TEXT("rifle"),            TEXT("Ravager AR"),           TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.30f, 0.32f, 0.38f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("pistol"),           TEXT("Kestrel Pistol"),       TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"), FLinearColor(0.28f, 0.30f, 0.34f), TEXT("pistol_ammo")),
			MakeWeapon(TEXT("grenade_launcher"), TEXT("Thumper 40mm"),         TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_GrenadeLauncher.BP_ShooterWeapon_GrenadeLauncher_C"),     FLinearColor(0.32f, 0.36f, 0.26f), TEXT("grenade_40mm")),
			MakeWeapon(TEXT("revolver"),         TEXT("Six-Iron Revolver"),    TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"), FLinearColor(0.36f, 0.30f, 0.24f), TEXT("pistol_ammo")),
			MakeWeapon(TEXT("smg"),              TEXT("Wasp SMG"),             TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.34f, 0.34f, 0.30f), TEXT("pistol_ammo")),
			MakeWeapon(TEXT("semi_rifle"),       TEXT("Ranger Semi-Rifle"),    TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.38f, 0.30f, 0.22f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("lr300"),            TEXT("Lancer AR"),            TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.26f, 0.30f, 0.36f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("bolt_rifle"),       TEXT("Longshot Bolt Rifle"),  TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.30f, 0.26f, 0.20f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("pump_shotgun"),     TEXT("Breacher Pump"),        TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.40f, 0.22f, 0.18f), TEXT("shotgun_shells")),
			MakeWeapon(TEXT("junk_scattergun"),  TEXT("Junk Scattergun"),      TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.42f, 0.34f, 0.22f), TEXT("shotgun_shells")),
			MakeWeapon(TEXT("ember_lmg"),        TEXT("Ember LMG"),            TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),  FLinearColor(0.55f, 0.20f, 0.08f), TEXT("rifle_ammo")),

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
			MakeItem(TEXT("workbench2"),      TEXT("Workbench Level 2"), 1,   FLinearColor(0.35f, 0.32f, 0.20f)),
			MakeItem(TEXT("workbench3"),      TEXT("Workbench Level 3"), 1,   FLinearColor(0.30f, 0.34f, 0.30f)),
			MakeItem(TEXT("small_box"),       TEXT("Small Storage Box"), 1,   FLinearColor(0.50f, 0.34f, 0.18f)),
			MakeItem(TEXT("large_box"),       TEXT("Large Storage Box"), 1,   FLinearColor(0.46f, 0.30f, 0.14f)),
			MakeItem(TEXT("sleeping_bag"),    TEXT("Bedroll"),          1,    FLinearColor(0.20f, 0.40f, 0.30f)),

			// locks
			MakeItem(TEXT("key_lock"),        TEXT("Key Lock"),         1,    FLinearColor(0.55f, 0.45f, 0.25f)),
			MakeItem(TEXT("code_lock"),       TEXT("Keypad Lock"),      1,    FLinearColor(0.30f, 0.35f, 0.40f)),
			MakeItem(TEXT("door_key"),        TEXT("Door Key"),         1,    FLinearColor(0.75f, 0.65f, 0.30f)),

			// armor (worn in the clothing slots)
			MakeItem(TEXT("wood_helmet"),     TEXT("Bark Helm"),        1,    FLinearColor(0.45f, 0.30f, 0.15f)),
			MakeItem(TEXT("metal_facemask"),  TEXT("Iron Visor"),       1,    FLinearColor(0.40f, 0.42f, 0.46f)),
			MakeItem(TEXT("obsidian_helm"),   TEXT("Obsidian Helm"),    1,    FLinearColor(0.10f, 0.08f, 0.12f)),
			MakeItem(TEXT("hide_vest"),       TEXT("Padded Vest"),      1,    FLinearColor(0.60f, 0.50f, 0.35f)),
			MakeItem(TEXT("road_sign_vest"),  TEXT("Salvage Plate Vest"), 1,  FLinearColor(0.70f, 0.60f, 0.20f)),
			MakeItem(TEXT("metal_chestplate"),TEXT("Ferro Cuirass"),    1,    FLinearColor(0.38f, 0.40f, 0.44f)),
			MakeItem(TEXT("hide_pants"),      TEXT("Padded Trousers"),  1,    FLinearColor(0.55f, 0.48f, 0.35f)),
			MakeItem(TEXT("road_sign_kilt"),  TEXT("Salvage Plate Tassets"), 1, FLinearColor(0.65f, 0.55f, 0.22f)),
			MakeItem(TEXT("ferro_greaves"),   TEXT("Ferro Greaves"),    1,    FLinearColor(0.36f, 0.38f, 0.42f)),

			// resources
			MakeItem(TEXT("wood"),            TEXT("Wood"),             1000, FLinearColor(0.45f, 0.28f, 0.12f)),
			MakeItem(TEXT("stone"),           TEXT("Stone"),            1000, FLinearColor(0.50f, 0.50f, 0.50f)),
			MakeItem(TEXT("metal_fragments"), TEXT("Iron Shards"),      1000, FLinearColor(0.35f, 0.40f, 0.45f)),
			MakeItem(TEXT("cloth"),           TEXT("Cloth"),            1000, FLinearColor(0.75f, 0.70f, 0.55f)),
			MakeItem(TEXT("scrap"),           TEXT("Salvage"),          1000, FLinearColor(0.80f, 0.60f, 0.10f)),
			MakeItem(TEXT("metal_ore"),       TEXT("Iron Ore"),         1000, FLinearColor(0.55f, 0.30f, 0.15f)),
			MakeItem(TEXT("sulfur_ore"),      TEXT("Brimstone Ore"),    1000, FLinearColor(0.85f, 0.75f, 0.15f)),
			MakeItem(TEXT("charcoal"),        TEXT("Charcoal"),         1000, FLinearColor(0.12f, 0.12f, 0.12f)),
			MakeItem(TEXT("sulfur"),          TEXT("Brimstone"),        1000, FLinearColor(0.90f, 0.85f, 0.30f)),
			MakeItem(TEXT("gunpowder"),       TEXT("Blast Powder"),     500,  FLinearColor(0.25f, 0.25f, 0.28f)),
			MakeItem(TEXT("hq_metal"),        TEXT("Ferro Ingot"),      100,  FLinearColor(0.55f, 0.62f, 0.70f)),
			MakeItem(TEXT("lava_glass"),      TEXT("Lava Glass"),       50,   FLinearColor(0.60f, 0.12f, 0.05f)),

			// components (found in loot, not crafted)
			MakeItem(TEXT("rope"),            TEXT("Cordage"),          50,   FLinearColor(0.60f, 0.50f, 0.30f)),
			MakeItem(TEXT("gears"),           TEXT("Cog Set"),          20,   FLinearColor(0.55f, 0.55f, 0.60f)),
			MakeItem(TEXT("metal_pipe"),      TEXT("Steel Tube"),       20,   FLinearColor(0.40f, 0.45f, 0.50f)),
			MakeItem(TEXT("tech_trash"),      TEXT("Circuit Board"),    20,   FLinearColor(0.20f, 0.55f, 0.35f)),
			MakeItem(TEXT("spring_coil"),     TEXT("Spring Coil"),      20,   FLinearColor(0.60f, 0.62f, 0.66f)),
			MakeItem(TEXT("alloy_plate"),     TEXT("Alloy Plate"),      20,   FLinearColor(0.48f, 0.52f, 0.58f)),
			MakeItem(TEXT("trigger_group"),   TEXT("Trigger Group"),    10,   FLinearColor(0.25f, 0.27f, 0.30f)),
			MakeItem(TEXT("optic_lens"),      TEXT("Optic Lens"),       10,   FLinearColor(0.50f, 0.75f, 0.90f)),
			MakeItem(TEXT("servo_motor"),     TEXT("Servo Motor"),      10,   FLinearColor(0.30f, 0.45f, 0.70f)),

			// access chips: open outpost vaults (Mk1 opens tier 2 vaults, Mk2 tier 3, Mk3 the volcano core)
			MakeItem(TEXT("chip_mk1"),        TEXT("Access Chip Mk1"),  5,    FLinearColor(0.30f, 0.70f, 0.85f)),
			MakeItem(TEXT("chip_mk2"),        TEXT("Access Chip Mk2"),  5,    FLinearColor(0.80f, 0.55f, 0.15f)),
			MakeItem(TEXT("chip_mk3"),        TEXT("Access Chip Mk3"),  5,    FLinearColor(0.85f, 0.15f, 0.15f)),

			// ammo
			MakeItem(TEXT("pistol_ammo"),     TEXT("Sidearm Rounds"),   128,  FLinearColor(0.85f, 0.75f, 0.30f)),
			MakeItem(TEXT("grenade_40mm"),    TEXT("40mm Shell"),       12,   FLinearColor(0.35f, 0.40f, 0.20f)),
			MakeItem(TEXT("rifle_ammo"),      TEXT("Rifle Rounds"),     128,  FLinearColor(0.85f, 0.55f, 0.20f)),
			MakeItem(TEXT("shotgun_shells"),  TEXT("Buckshot Shells"),  64,   FLinearColor(0.75f, 0.20f, 0.15f)),

			// explosives (placed on a wall or door, then they blow after a fuse)
			MakeItem(TEXT("breach_charge"),   TEXT("Breach Charge"),    10,   FLinearColor(0.55f, 0.45f, 0.20f)),
			MakeItem(TEXT("shaped_charge"),   TEXT("Shaped Charge"),    10,   FLinearColor(0.70f, 0.15f, 0.10f)),

			// medical
			MakeItem(TEXT("bandage"),         TEXT("Gauze Wrap"),       3,    FLinearColor(0.90f, 0.90f, 0.90f)),
			MakeItem(TEXT("medical_syringe"), TEXT("Stim Shot"),        2,    FLinearColor(0.85f, 0.20f, 0.20f)),
			MakeItem(TEXT("trauma_kit"),      TEXT("Trauma Kit"),       1,    FLinearColor(0.85f, 0.85f, 0.25f)),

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
