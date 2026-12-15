// Vectra - per-gun stats and fixed recoil patterns

#pragma once

#include "CoreMinimal.h"

/**
 *  Stats for one gun item. Damage is on a 100-health scale (the character scales it to its MaxHP).
 *  Recoil is a fixed list of kicks, one per shot (X = yaw right, Y = pitch up, degrees), so every
 *  spray goes the same way and players can learn to pull against it. No random bloom anywhere:
 *  shotgun pellets also use a fixed spread pattern.
 */
struct FVectraGunStats
{
	FName Item;
	int32 MagazineSize = 30;
	float RefireRate = 0.13f;
	bool bFullAuto = true;
	float Damage = 40.f;
	int32 Pellets = 1;
	float PelletSpreadDeg = 0.f;
	float ReloadTime = 2.f;
	float RecoilScale = 1.f;
	int32 RecoilLoop = 6;
	TArray<FVector2D> Recoil;
};

namespace VectraGuns
{
	/** nullptr for items that aren't guns with custom stats */
	VECTRA_API const FVectraGunStats* Find(FName Item);

	/** Fixed direction of pellet i of N (offsets in degrees: yaw, pitch) */
	VECTRA_API FVector2D GetPelletOffset(int32 Index, int32 Count, float SpreadDeg);
}

/** Armor: wear slots and how much damage each piece blocks */
struct FVectraArmorStats
{
	FName Item;
	int32 WearSlot = 0;          // 0 head, 1 chest, 2 legs
	float BulletReduction = 0.f; // 0..1
	float MeleeReduction = 0.f;
	float ExplosionReduction = 0.f;
	bool HeadOnly = false;      // reduction only for headshots (helmets)
};

namespace VectraArmor
{
	VECTRA_API const FVectraArmorStats* Find(FName Item);
}
