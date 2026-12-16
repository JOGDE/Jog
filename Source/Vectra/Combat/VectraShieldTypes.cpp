// Vectra - Apex-style shields on top of health, fed by the chest piece you wear

#include "Combat/VectraShieldTypes.h"
#include "Inventory/VectraInventoryComponent.h"

namespace VectraShields
{
	float GetCapacity(FName ChestItem)
	{
		// one step of 25 per tier, like Apex's white / blue / purple / gold / red
		static const TMap<FName, float> Capacity = {
			{ TEXT("hide_vest"),        25.f },   // Padded Vest
			{ TEXT("road_sign_vest"),   50.f },   // Scrap Vest (common)
			{ TEXT("kevlar_rig"),       75.f },   // Kevlar Rig (uncommon)
			{ TEXT("metal_chestplate"), 100.f },  // Kinetic Shield Vest (rare)
			{ TEXT("apex_overcharger"), 125.f },  // Apex Overcharger (epic)
			{ TEXT("apex_dread"),       150.f },  // "Apex Dread" Armor (legendary)
		};
		const float* Found = Capacity.Find(ChestItem);
		return Found ? *Found : 0.f;
	}

	float GetMaxShield(const UVectraInventoryComponent* Wear)
	{
		if (!Wear || !Wear->IsValidSlot(ShieldWearSlot))
		{
			return 0.f;
		}
		return GetCapacity(Wear->GetSlot(ShieldWearSlot).ItemId);
	}

	float GetShield(const UVectraInventoryComponent* Wear)
	{
		const float Max = GetMaxShield(Wear);
		if (Max <= 0.f)
		{
			return 0.f;
		}
		const float Missing = Wear->GetSlot(ShieldWearSlot).Loaded / 10.f;
		return FMath::Clamp(Max - Missing, 0.f, Max);
	}

	static void SetShield(UVectraInventoryComponent* Wear, float Max, float Value)
	{
		FVectraItemStack Stack = Wear->GetSlot(ShieldWearSlot);
		Stack.Loaded = FMath::Clamp(FMath::RoundToInt((Max - Value) * 10.f), 0, FMath::RoundToInt(Max * 10.f));
		// SetSlot replicates and fires OnInventoryChanged, so the owner's HUD and inventory update
		Wear->SetSlot(ShieldWearSlot, Stack);
	}

	float AbsorbDamage(UVectraInventoryComponent* Wear, float Damage)
	{
		const float Max = GetMaxShield(Wear);
		const float Current = GetShield(Wear);
		if (Damage <= 0.f || Max <= 0.f || Current <= 0.f)
		{
			return Damage;
		}

		const float Soaked = FMath::Min(Current, Damage);
		SetShield(Wear, Max, Current - Soaked);
		return Damage - Soaked;
	}

	float AddShield(UVectraInventoryComponent* Wear, float Amount)
	{
		const float Max = GetMaxShield(Wear);
		const float Current = GetShield(Wear);
		if (Amount <= 0.f || Max <= 0.f || Current >= Max)
		{
			return 0.f;
		}

		const float Added = FMath::Min(Max - Current, Amount);
		SetShield(Wear, Max, Current + Added);
		return Added;
	}
}
