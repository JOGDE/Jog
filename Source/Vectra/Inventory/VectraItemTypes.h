// Vectra - item definitions and item stacks

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "VectraItemTypes.generated.h"

/** A number of one kind of item sitting in an inventory slot */
USTRUCT(BlueprintType)
struct FVectraItemStack
{
	GENERATED_BODY()

	/** Item id from the item table (see VectraItems). None = empty slot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item")
	FName ItemId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item")
	int32 Quantity = 0;

	/** Guns: rounds currently loaded in the magazine (stays with the gun when it's moved or dropped) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item")
	int32 Loaded = 0;

	/** Guns: attachments fitted, one byte per slot (sight, muzzle, magazine, grip). See Combat/VectraAttachmentTypes.h */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item")
	int32 Mods = 0;

	bool IsEmpty() const { return ItemId.IsNone() || Quantity <= 0; }
	void Clear() { ItemId = NAME_None; Quantity = 0; Loaded = 0; Mods = 0; }

	FVectraItemStack() {}
	FVectraItemStack(FName InId, int32 InQuantity) : ItemId(InId), Quantity(InQuantity) {}
};

/** One line of a loot table: roll Chance, then give between Min and Max */
USTRUCT(BlueprintType)
struct FVectraLootEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	FName ItemId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=1))
	int32 Min = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=1))
	int32 Max = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=0, ClampMax=1))
	float Chance = 1.f;

	FVectraLootEntry() {}
	FVectraLootEntry(FName InId, int32 InMin, int32 InMax, float InChance) : ItemId(InId), Min(InMin), Max(InMax), Chance(InChance) {}
};

/** Static description of an item kind */
struct FVectraItemDef
{
	FName Id;
	FText DisplayName;
	int32 MaxStack = 1;

	/** Placeholder colour for UI slots and dropped item boxes until we have icons and meshes */
	FLinearColor Color = FLinearColor::Gray;

	/** For guns: the weapon Blueprint equipped when this item is selected on the hotbar */
	FSoftClassPath WeaponClass;

	/** For guns: the ammo item it loads */
	FName AmmoItem;

	bool IsWeapon() const { return WeaponClass.IsValid(); }
};

/** The item table. Add new items in VectraItemTypes.cpp */
namespace VectraItems
{
	VECTRA_API const TArray<FVectraItemDef>& GetAll();

	/** Returns nullptr for unknown ids */
	VECTRA_API const FVectraItemDef* Find(FName Id);

	VECTRA_API int32 GetMaxStack(FName Id);
	VECTRA_API FText GetDisplayName(FName Id);
	VECTRA_API FLinearColor GetColor(FName Id);

	/**
	 *  Loot rarity (Jonah's colour tiers): 0 Common white, 1 Uncommon blue, 2 Rare purple,
	 *  3 Epic gold, 4 Legendary red. -1 = no rarity (resources, tools, building items)
	 */
	VECTRA_API int32 GetRarity(FName Id);
	VECTRA_API FLinearColor GetRarityColor(int32 Rarity);

	/** True if this item is a gun */
	VECTRA_API bool IsWeapon(FName Id);

	/** Ammo item a gun uses (None if it isn't a gun) */
	VECTRA_API FName GetAmmoItem(FName WeaponId);

	/** Loads the weapon class for a gun item (nullptr for non-guns) */
	VECTRA_API UClass* LoadWeaponClass(FName Id);

	/** Finds the gun item for a weapon class (checks parent classes too). None if it isn't an item */
	VECTRA_API FName FindItemForWeaponClass(const UClass* WeaponClass);
}
