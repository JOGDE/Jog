// Vectra - Apex-style shields on top of health, fed by the chest piece you wear

#pragma once

#include "CoreMinimal.h"

class UVectraInventoryComponent;

/**
 *  Shields (Jonah's loot design, 2026-12-15; Claude's numbers, change freely).
 *  The chest piece holds the shield: its capacity comes from the table in VectraShieldTypes.cpp.
 *  Damage hits the shield first and only what's left over reaches health. Shields don't come back
 *  on their own: use Scrap Batteries, Shield Cell Bundles, an Overcharge Core or a Phoenix Injector.
 *
 *  The charge lives on the vest itself (the item stack's Loaded field stores the shield that's MISSING,
 *  in tenths of a point), so a freshly crafted or looted vest is full, and a vest taken off, dropped
 *  or looted from a body keeps whatever charge it had. Numbers are on the 100-HP scale.
 */
namespace VectraShields
{
	/** Wear slot that carries the shield (chest) */
	static constexpr int32 ShieldWearSlot = 1;

	/** Shield points a chest item holds (0 = not a shield piece) */
	VECTRA_API float GetCapacity(FName ChestItem);

	/** Capacity of the chest piece being worn */
	VECTRA_API float GetMaxShield(const UVectraInventoryComponent* Wear);

	/** Shield points left right now */
	VECTRA_API float GetShield(const UVectraInventoryComponent* Wear);

	/** Server: the shield soaks up damage (100-HP scale). Returns the damage left over for health */
	VECTRA_API float AbsorbDamage(UVectraInventoryComponent* Wear, float Damage);

	/** Server: recharges the shield (100-HP scale). Returns how much was actually added */
	VECTRA_API float AddShield(UVectraInventoryComponent* Wear, float Amount);
}
