// Vectra - item definitions and item stacks

#include "Inventory/VectraItemTypes.h"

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
			// guns (the template's weapon Blueprints)
			MakeWeapon(TEXT("rifle"),            TEXT("Assault Rifle"),    TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"),                     FLinearColor(0.30f, 0.32f, 0.38f), TEXT("rifle_ammo")),
			MakeWeapon(TEXT("pistol"),           TEXT("Pistol"),           TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"),                   FLinearColor(0.28f, 0.30f, 0.34f), TEXT("pistol_ammo")),
			MakeWeapon(TEXT("grenade_launcher"), TEXT("Grenade Launcher"), TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_GrenadeLauncher.BP_ShooterWeapon_GrenadeLauncher_C"), FLinearColor(0.32f, 0.36f, 0.26f), TEXT("grenade_40mm")),

			// tools
			MakeItem(TEXT("building_plan"),   TEXT("Building Plan"),    1,    FLinearColor(0.20f, 0.35f, 0.65f)),
			MakeItem(TEXT("hammer"),          TEXT("Hammer"),           1,    FLinearColor(0.55f, 0.40f, 0.20f)),
			MakeItem(TEXT("rock"),            TEXT("Rock"),             1,    FLinearColor(0.45f, 0.45f, 0.43f)),
			MakeItem(TEXT("stone_hatchet"),   TEXT("Stone Hatchet"),    1,    FLinearColor(0.50f, 0.42f, 0.30f)),
			MakeItem(TEXT("stone_pickaxe"),   TEXT("Stone Pickaxe"),    1,    FLinearColor(0.48f, 0.44f, 0.36f)),
			MakeItem(TEXT("hatchet"),         TEXT("Hatchet"),          1,    FLinearColor(0.45f, 0.50f, 0.58f)),
			MakeItem(TEXT("pickaxe"),         TEXT("Pickaxe"),          1,    FLinearColor(0.42f, 0.48f, 0.56f)),

			// deployables
			MakeItem(TEXT("workbench1"),      TEXT("Workbench Level 1"), 1,   FLinearColor(0.40f, 0.28f, 0.16f)),
			MakeItem(TEXT("furnace"),         TEXT("Furnace"),          1,    FLinearColor(0.45f, 0.18f, 0.10f)),

			// resources
			MakeItem(TEXT("wood"),            TEXT("Wood"),             1000, FLinearColor(0.45f, 0.28f, 0.12f)),
			MakeItem(TEXT("stone"),           TEXT("Stone"),            1000, FLinearColor(0.50f, 0.50f, 0.50f)),
			MakeItem(TEXT("metal_fragments"), TEXT("Metal Fragments"),  1000, FLinearColor(0.35f, 0.40f, 0.45f)),
			MakeItem(TEXT("cloth"),           TEXT("Cloth"),            1000, FLinearColor(0.75f, 0.70f, 0.55f)),
			MakeItem(TEXT("scrap"),           TEXT("Scrap"),            1000, FLinearColor(0.80f, 0.60f, 0.10f)),
			MakeItem(TEXT("metal_ore"),       TEXT("Metal Ore"),        1000, FLinearColor(0.55f, 0.30f, 0.15f)),
			MakeItem(TEXT("sulfur_ore"),      TEXT("Sulfur Ore"),       1000, FLinearColor(0.85f, 0.75f, 0.15f)),
			MakeItem(TEXT("charcoal"),        TEXT("Charcoal"),         1000, FLinearColor(0.12f, 0.12f, 0.12f)),
			MakeItem(TEXT("sulfur"),          TEXT("Sulfur"),           1000, FLinearColor(0.90f, 0.85f, 0.30f)),
			MakeItem(TEXT("gunpowder"),       TEXT("Gunpowder"),        500,  FLinearColor(0.25f, 0.25f, 0.28f)),
			MakeItem(TEXT("hq_metal"),        TEXT("High Quality Metal"), 100, FLinearColor(0.55f, 0.62f, 0.70f)),

			// components
			MakeItem(TEXT("rope"),            TEXT("Rope"),             50,   FLinearColor(0.60f, 0.50f, 0.30f)),
			MakeItem(TEXT("gears"),           TEXT("Gears"),            20,   FLinearColor(0.55f, 0.55f, 0.60f)),
			MakeItem(TEXT("metal_pipe"),      TEXT("Metal Pipe"),       20,   FLinearColor(0.40f, 0.45f, 0.50f)),
			MakeItem(TEXT("tech_trash"),      TEXT("Tech Trash"),       20,   FLinearColor(0.20f, 0.55f, 0.35f)),

			// ammo
			MakeItem(TEXT("pistol_ammo"),     TEXT("Pistol Ammo"),      128,  FLinearColor(0.85f, 0.75f, 0.30f)),
			MakeItem(TEXT("grenade_40mm"),    TEXT("40mm Grenade"),     12,   FLinearColor(0.35f, 0.40f, 0.20f)),
			MakeItem(TEXT("rifle_ammo"),      TEXT("5.56 Rifle Ammo"),  128,  FLinearColor(0.85f, 0.55f, 0.20f)),

			// medical
			MakeItem(TEXT("bandage"),         TEXT("Bandage"),          3,    FLinearColor(0.90f, 0.90f, 0.90f)),
			MakeItem(TEXT("medical_syringe"), TEXT("Medical Syringe"),  2,    FLinearColor(0.85f, 0.20f, 0.20f)),
		};

		return Items;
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
