// Vectra - per-gun stats and fixed recoil patterns

#include "Combat/VectraGunTypes.h"

namespace
{
	FVectraGunStats Gun(const TCHAR* Item, int32 Mag, float Refire, bool bAuto, float Damage, float Reload, float RecoilScale, int32 Loop, TArray<FVector2D> Recoil, int32 Pellets = 1, float Spread = 0.f)
	{
		FVectraGunStats S;
		S.Item = FName(Item);
		S.MagazineSize = Mag;
		S.RefireRate = Refire;
		S.bFullAuto = bAuto;
		S.Damage = Damage;
		S.ReloadTime = Reload;
		S.RecoilScale = RecoilScale;
		S.RecoilLoop = Loop;
		S.Recoil = MoveTemp(Recoil);
		S.Pellets = Pellets;
		S.PelletSpreadDeg = Spread;
		return S;
	}

	using V = FVector2D;
}

const FVectraGunStats* VectraGuns::Find(FName Item)
{
	static const TArray<FVectraGunStats> Table = {
		// ---- pistols ----
		// revolver: big single kick, slight left
		Gun(TEXT("revolver"), 8, 0.25f, false, 35.f, 2.2f, 1.f, 2,
			{ V(-0.10f, 2.0f), V(-0.05f, 1.9f) }),

		// semi-auto pistol: quick light taps, slow climb right
		Gun(TEXT("pistol"), 10, 0.15f, false, 40.f, 1.8f, 1.f, 4,
			{ V(0.05f, 1.2f), V(0.10f, 1.3f), V(0.15f, 1.3f), V(0.10f, 1.25f), V(0.15f, 1.3f), V(0.10f, 1.25f) }),

		// ---- SMG: fast, low kick, sways right then left ----
		Gun(TEXT("smg"), 24, 0.10f, true, 30.f, 2.4f, 1.f, 6,
			{ V(0.00f, 0.35f), V(0.05f, 0.40f), V(0.08f, 0.45f), V(0.10f, 0.45f), V(0.12f, 0.40f), V(0.12f, 0.35f),
			  V(0.10f, 0.30f), V(0.05f, 0.30f), V(-0.05f, 0.28f), V(-0.12f, 0.28f), V(-0.18f, 0.25f), V(-0.20f, 0.25f),
			  V(-0.18f, 0.22f), V(-0.12f, 0.22f), V(-0.05f, 0.20f), V(0.05f, 0.20f), V(0.12f, 0.20f), V(0.15f, 0.20f),
			  V(0.12f, 0.18f), V(0.05f, 0.18f), V(-0.05f, 0.18f), V(-0.10f, 0.18f), V(-0.08f, 0.18f), V(0.00f, 0.18f) }),

		// ---- rifles ----
		// semi-auto rifle: medium kick, steady
		Gun(TEXT("semi_rifle"), 16, 0.175f, false, 40.f, 2.4f, 1.f, 4,
			{ V(0.05f, 1.0f), V(-0.05f, 1.05f), V(0.08f, 1.1f), V(-0.05f, 1.1f), V(0.05f, 1.05f), V(-0.08f, 1.1f) }),

		// assault rifle: the classic pattern (strong climb, left, right, left loop)
		Gun(TEXT("rifle"), 30, 0.133f, true, 50.f, 2.6f, 1.f, 6,
			{ V( 0.00f, 0.55f), V( 0.04f, 0.65f), V( 0.06f, 0.75f), V( 0.08f, 0.80f), V( 0.08f, 0.80f), V( 0.06f, 0.75f), V( 0.04f, 0.70f), V( 0.00f, 0.65f),
			  V(-0.25f, 0.45f), V(-0.35f, 0.40f), V(-0.40f, 0.35f), V(-0.40f, 0.30f), V(-0.35f, 0.30f), V(-0.30f, 0.25f), V(-0.20f, 0.25f), V(-0.10f, 0.25f),
			  V( 0.20f, 0.25f), V( 0.35f, 0.25f), V( 0.45f, 0.20f), V( 0.45f, 0.20f), V( 0.40f, 0.20f), V( 0.30f, 0.20f), V( 0.20f, 0.20f), V( 0.10f, 0.20f),
			  V(-0.20f, 0.20f), V(-0.30f, 0.20f), V(-0.30f, 0.15f), V(-0.25f, 0.15f), V(-0.20f, 0.15f), V(-0.15f, 0.15f) }),

		// LR-300: easier to control, mostly straight up with a small right hook
		Gun(TEXT("lr300"), 30, 0.12f, true, 40.f, 2.4f, 1.f, 6,
			{ V( 0.00f, 0.45f), V( 0.02f, 0.50f), V( 0.03f, 0.55f), V( 0.04f, 0.55f), V( 0.05f, 0.50f), V( 0.06f, 0.45f), V( 0.08f, 0.40f), V( 0.10f, 0.35f),
			  V( 0.12f, 0.30f), V( 0.14f, 0.28f), V( 0.15f, 0.25f), V( 0.14f, 0.22f), V( 0.10f, 0.20f), V( 0.05f, 0.20f), V( 0.00f, 0.20f), V(-0.05f, 0.18f),
			  V(-0.08f, 0.18f), V(-0.10f, 0.16f), V(-0.08f, 0.16f), V(-0.04f, 0.16f), V( 0.00f, 0.15f), V( 0.04f, 0.15f), V( 0.06f, 0.15f), V( 0.04f, 0.15f) }),

		// bolt action: one huge kick per shot
		Gun(TEXT("bolt_rifle"), 4, 1.7f, false, 85.f, 3.5f, 1.f, 1,
			{ V(0.0f, 3.5f) }),

		// pump shotgun: 12 pellets in a fixed ring pattern, heavy kick
		Gun(TEXT("pump_shotgun"), 6, 1.0f, false, 15.f, 3.2f, 1.f, 1,
			{ V(0.15f, 3.0f) }, 12, 4.0f),

		// grenade launcher
		Gun(TEXT("grenade_launcher"), 6, 0.9f, false, 0.f, 3.0f, 1.f, 1,
			{ V(0.0f, 2.5f) }),

		// junk scattergun: crude two-shot, 8 pellets in a wide fixed ring, slow reload
		Gun(TEXT("junk_scattergun"), 2, 0.6f, false, 13.f, 3.8f, 1.f, 1,
			{ V(-0.20f, 3.4f) }, 8, 5.5f),

		// Ember LMG (loot only): big drum, heavy start that settles into a slow drift right
		Gun(TEXT("ember_lmg"), 60, 0.11f, true, 42.f, 4.5f, 1.f, 12,
			{ V( 0.00f, 0.70f), V( 0.02f, 0.75f), V( 0.04f, 0.70f), V( 0.06f, 0.60f), V( 0.08f, 0.50f), V( 0.10f, 0.42f),
			  V( 0.12f, 0.35f), V( 0.14f, 0.30f), V( 0.15f, 0.26f), V( 0.15f, 0.24f), V( 0.14f, 0.22f), V( 0.12f, 0.22f),
			  V( 0.08f, 0.20f), V( 0.04f, 0.20f), V( 0.00f, 0.20f), V(-0.04f, 0.20f), V(-0.06f, 0.18f), V(-0.06f, 0.18f),
			  V(-0.04f, 0.18f), V( 0.00f, 0.18f), V( 0.04f, 0.18f), V( 0.08f, 0.18f), V( 0.10f, 0.18f), V( 0.10f, 0.18f) }),
	};

	for (const FVectraGunStats& S : Table)
	{
		if (S.Item == Item)
		{
			return &S;
		}
	}
	return nullptr;
}

FVector2D VectraGuns::GetPelletOffset(int32 Index, int32 Count, float SpreadDeg)
{
	if (Count <= 1 || Index == 0)
	{
		return FVector2D::ZeroVector;
	}

	// pellet 0 in the middle, then an inner ring of 4 and an outer ring with the rest
	const int32 Inner = FMath::Min(4, Count - 1);
	if (Index <= Inner)
	{
		const float A = (Index - 1) * (2.f * PI / Inner) + PI / 4.f;
		return FVector2D(FMath::Cos(A), FMath::Sin(A)) * SpreadDeg * 0.45f;
	}

	const int32 Outer = Count - 1 - Inner;
	const float A = (Index - 1 - Inner) * (2.f * PI / FMath::Max(1, Outer));
	return FVector2D(FMath::Cos(A), FMath::Sin(A)) * SpreadDeg;
}

const FVectraArmorStats* VectraArmor::Find(FName Item)
{
	auto A = [](const TCHAR* Id, int32 Slot, float Bullet, float Melee, float Explosion, bool bHead)
	{
		FVectraArmorStats S;
		S.Item = FName(Id);
		S.WearSlot = Slot;
		S.BulletReduction = Bullet;
		S.MeleeReduction = Melee;
		S.ExplosionReduction = Explosion;
		S.HeadOnly = bHead;
		return S;
	};

	static const TArray<FVectraArmorStats> Table = {
		//  item                 slot  bullet melee explosion
		A(TEXT("wood_helmet"),      0, 0.10f, 0.15f, 0.05f, false),
		A(TEXT("metal_facemask"),   0, 0.25f, 0.30f, 0.10f, false),
		A(TEXT("hide_vest"),        1, 0.08f, 0.15f, 0.05f, false),
		A(TEXT("road_sign_vest"),   1, 0.20f, 0.25f, 0.10f, false),
		A(TEXT("metal_chestplate"), 1, 0.35f, 0.35f, 0.15f, false),
		A(TEXT("hide_pants"),       2, 0.05f, 0.10f, 0.05f, false),
		A(TEXT("road_sign_kilt"),   2, 0.12f, 0.15f, 0.08f, false),
		A(TEXT("obsidian_helm"),    0, 0.35f, 0.35f, 0.20f, false),
		A(TEXT("ferro_greaves"),    2, 0.20f, 0.20f, 0.12f, false),
	};

	for (const FVectraArmorStats& S : Table)
	{
		if (S.Item == Item)
		{
			return &S;
		}
	}
	return nullptr;
}
