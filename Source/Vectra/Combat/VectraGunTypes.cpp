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

	/**
	 *  A fixed spray pattern built from a few numbers, so every gun has its own learnable shape.
	 *  Same inputs = same pattern every time (no randomness anywhere).
	 *  Climb goes from UpStart to UpEnd over the magazine; the sideways part is a sine sway
	 *  (SwayAmp degrees, one full left-right every SwayPeriod shots, starting to the right when
	 *  Phase is 0) plus a steady Drift per shot (+ = right).
	 */
	TArray<FVector2D> MakeRecoilPattern(int32 Shots, float UpStart, float UpEnd, float SwayAmp, float SwayPeriod, float Drift, float Phase = 0.f)
	{
		TArray<FVector2D> Out;
		Out.Reserve(Shots);
		for (int32 i = 0; i < Shots; ++i)
		{
			const float T = Shots > 1 ? float(i) / float(Shots - 1) : 0.f;
			const float Up = FMath::Lerp(UpStart, UpEnd, FMath::Sqrt(T));
			const float Side = SwayAmp * FMath::Sin((2.f * PI * i / FMath::Max(SwayPeriod, 1.f)) + Phase) + Drift;
			Out.Add(FVector2D(Side, Up));
		}
		return Out;
	}
}

const FVectraGunStats* VectraGuns::Find(FName Item)
{
	static const TArray<FVectraGunStats> Table = {
		// Jonah's 20-gun sheet (2026-12-15). Ammo, fire mode, numbers and tiers are Claude's first pass:
		// Docs/ITEMS.md lists them for Jonah to adjust. Damage is on the 100-HP scale.
		//   item              mag  refire  auto   dmg   reload scale loop  recoil

		// ---- assault rifles and carbines ----
		// Apex-47: the classic heavy AR. Strong climb, then left, right, left loop (learn it and it shreds)
		Gun(TEXT("apex_47"), 30, 0.133f, true, 50.f, 2.6f, 1.f, 6,
			{ V( 0.00f, 0.55f), V( 0.04f, 0.65f), V( 0.06f, 0.75f), V( 0.08f, 0.80f), V( 0.08f, 0.80f), V( 0.06f, 0.75f), V( 0.04f, 0.70f), V( 0.00f, 0.65f),
			  V(-0.25f, 0.45f), V(-0.35f, 0.40f), V(-0.40f, 0.35f), V(-0.40f, 0.30f), V(-0.35f, 0.30f), V(-0.30f, 0.25f), V(-0.20f, 0.25f), V(-0.10f, 0.25f),
			  V( 0.20f, 0.25f), V( 0.35f, 0.25f), V( 0.45f, 0.20f), V( 0.45f, 0.20f), V( 0.40f, 0.20f), V( 0.30f, 0.20f), V( 0.20f, 0.20f), V( 0.10f, 0.20f),
			  V(-0.20f, 0.20f), V(-0.30f, 0.20f), V(-0.30f, 0.15f), V(-0.25f, 0.15f), V(-0.20f, 0.15f), V(-0.15f, 0.15f) }),

		// Valkyrie-M: bullpup, the easy one. Mostly straight up with a small right hook
		Gun(TEXT("valkyrie_m"), 30, 0.12f, true, 42.f, 2.4f, 1.f, 6,
			{ V( 0.00f, 0.45f), V( 0.02f, 0.50f), V( 0.03f, 0.55f), V( 0.04f, 0.55f), V( 0.05f, 0.50f), V( 0.06f, 0.45f), V( 0.08f, 0.40f), V( 0.10f, 0.35f),
			  V( 0.12f, 0.30f), V( 0.14f, 0.28f), V( 0.15f, 0.25f), V( 0.14f, 0.22f), V( 0.10f, 0.20f), V( 0.05f, 0.20f), V( 0.00f, 0.20f), V(-0.05f, 0.18f),
			  V(-0.08f, 0.18f), V(-0.10f, 0.16f), V(-0.08f, 0.16f), V(-0.04f, 0.16f), V( 0.00f, 0.15f), V( 0.04f, 0.15f), V( 0.06f, 0.15f), V( 0.04f, 0.15f) }),

		// Cinder-7: heated carbine. Fast, hard pull to the left that it never comes back from
		Gun(TEXT("cinder_7"), 30, 0.11f, true, 45.f, 2.3f, 1.f, 8,
			MakeRecoilPattern(30, 0.60f, 0.22f, 0.10f, 10.f, -0.12f)),

		// Scrapper 5.56: crude drum AR. 45 rounds, slow-ish, wide lazy zig-zag
		Gun(TEXT("scrapper_556"), 45, 0.15f, true, 38.f, 3.4f, 1.f, 10,
			MakeRecoilPattern(45, 0.50f, 0.25f, 0.35f, 12.f, 0.02f)),

		// Rivet-9: pneumatic nail-spitter (Jonah: fast close-range SMG). Full auto on Steel Nails, light rattle up and right
		Gun(TEXT("rivet_9"), 30, 0.085f, true, 24.f, 2.2f, 1.f, 10,
			MakeRecoilPattern(30, 0.40f, 0.22f, 0.09f, 7.f, 0.05f)),

		// ---- SMGs ----
		// Jolt-X: electric SMG on Arc Cells. Very fast, very flat, tiny buzz side to side
		Gun(TEXT("jolt_x"), 36, 0.075f, true, 24.f, 2.2f, 1.f, 12,
			MakeRecoilPattern(36, 0.28f, 0.14f, 0.08f, 6.f, 0.f)),

		// Skitter: chain-stock machine pistol. Fastest gun in the game, kicks hard up and right
		Gun(TEXT("skitter"), 24, 0.07f, true, 22.f, 1.8f, 1.f, 8,
			MakeRecoilPattern(24, 0.55f, 0.30f, 0.12f, 8.f, 0.10f)),

		// Buzzsaw-45: the solid SMG. Sways right then left
		Gun(TEXT("buzzsaw_45"), 30, 0.10f, true, 30.f, 2.4f, 1.f, 6,
			{ V(0.00f, 0.35f), V(0.05f, 0.40f), V(0.08f, 0.45f), V(0.10f, 0.45f), V(0.12f, 0.40f), V(0.12f, 0.35f),
			  V(0.10f, 0.30f), V(0.05f, 0.30f), V(-0.05f, 0.28f), V(-0.12f, 0.28f), V(-0.18f, 0.25f), V(-0.20f, 0.25f),
			  V(-0.18f, 0.22f), V(-0.12f, 0.22f), V(-0.05f, 0.20f), V(0.05f, 0.20f), V(0.12f, 0.20f), V(0.15f, 0.20f),
			  V(0.12f, 0.18f), V(0.05f, 0.18f), V(-0.05f, 0.18f), V(-0.10f, 0.18f), V(-0.08f, 0.18f), V(0.00f, 0.18f) }),

		// Slag-Hammer: break-action heavy-bore slag cannon. 2 barrels of High-Pressure Slag, hits like a truck up close
		Gun(TEXT("slag_hammer"), 2, 0.35f, false, 16.f, 3.2f, 1.f, 1,
			{ V(-0.20f, 3.8f) }, 10, 5.0f),

		// Breacher-12: pump shotgun
		Gun(TEXT("breacher_12"), 6, 1.0f, false, 15.f, 3.2f, 1.f, 1,
			{ V(0.15f, 3.0f) }, 12, 4.0f),

		// Shrapnel-8: drum shotgun, semi-auto, 8 shells, tighter ring
		Gun(TEXT("shrapnel_8"), 8, 0.35f, false, 11.f, 3.8f, 1.f, 2,
			{ V(0.10f, 2.2f), V(-0.10f, 2.2f) }, 10, 3.2f),

		// Kinetic-0: compressed-air cannon firing one tungsten slug (Jonah: recoil jump comes later with movement)
		Gun(TEXT("kinetic_0"), 4, 0.9f, false, 92.f, 3.6f, 1.f, 1,
			{ V(0.0f, 4.0f) }),

		// ---- marksman ----
		// Vulture-308: DMR. Semi-auto, punchy, each shot climbs and leans right
		Gun(TEXT("vulture_308"), 10, 0.30f, false, 55.f, 2.8f, 1.f, 4,
			{ V(0.10f, 1.6f), V(0.15f, 1.7f), V(0.10f, 1.7f), V(0.15f, 1.8f), V(0.10f, 1.7f), V(0.15f, 1.8f) }),

		// Long-Line: low-recoil scout rifle (3x optic later). Semi-auto, small straight kick
		Gun(TEXT("long_line"), 8, 0.45f, false, 62.f, 2.8f, 1.f, 2,
			{ V(0.03f, 1.3f), V(-0.03f, 1.3f) }),

		// Rail-Spike: rail rifle on Rail Slugs. 3 shots, hits harder than anything
		Gun(TEXT("rail_spike"), 3, 1.4f, false, 110.f, 4.0f, 1.f, 1,
			{ V(0.0f, 4.2f) }),

		// Deadeye-MkII: lever action. 7 rounds, quick follow-ups, small kick
		Gun(TEXT("deadeye_mk2"), 7, 0.65f, false, 60.f, 3.2f, 1.f, 2,
			{ V(0.05f, 2.2f), V(-0.05f, 2.2f) }),

		// ---- heavy and special ----
		// Overclock LMG: 100-round belt. Heavy start, settles into a slow drift right
		Gun(TEXT("overclock_lmg"), 100, 0.10f, true, 40.f, 5.0f, 1.f, 12,
			MakeRecoilPattern(100, 0.70f, 0.16f, 0.06f, 16.f, 0.05f)),

		// Thumper-GL: 3-shot rotary grenade launcher (pipe bomb rounds)
		Gun(TEXT("thumper_gl"), 3, 0.9f, false, 0.f, 3.0f, 1.f, 1,
			{ V(0.0f, 2.5f) }),

		// Arc-Welder: energy projector on Arc Cells. Melts up close, almost no kick
		Gun(TEXT("arc_welder"), 40, 0.06f, true, 15.f, 3.0f, 1.f, 10,
			MakeRecoilPattern(40, 0.12f, 0.08f, 0.05f, 5.f, 0.f)),

		// Harpoon-X: one heavy harpoon, then a long reload
		Gun(TEXT("harpoon_x"), 1, 0.5f, false, 95.f, 3.4f, 1.f, 1,
			{ V(0.0f, 2.8f) }),

		// ---- legendary (red) cargo-airship / airdrop versions: better numbers now; their special tricks
		// (hitscan + thermal lock, endless belt with coolant, chain lightning) come later ----
		Gun(TEXT("proto_rail_spike"), 4, 1.1f, false, 130.f, 3.4f, 1.f, 1,
			{ V(0.0f, 3.6f) }),

		Gun(TEXT("vented_overclock"), 150, 0.085f, true, 42.f, 4.5f, 1.f, 12,
			MakeRecoilPattern(150, 0.55f, 0.12f, 0.05f, 16.f, 0.03f)),

		Gun(TEXT("hyper_arc_welder"), 60, 0.05f, true, 17.f, 2.6f, 1.f, 10,
			MakeRecoilPattern(60, 0.10f, 0.06f, 0.04f, 5.f, 0.f)),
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
		// Jonah's loot design: helmets reduce headshot damage only (15 / 25 / 40 / 50%).
		// His chest pieces carry the shield instead (25 / 50 / 75 / 100 / 125 / 150 points, see
		// Combat/VectraShieldTypes.cpp), so they no longer cut bullet damage, only melee and blasts.
		//  item                  slot  bullet melee explosion headOnly
		A(TEXT("wood_helmet"),      0, 0.15f, 0.10f, 0.05f, true),    // Crude Helmet (T1)
		A(TEXT("metal_facemask"),   0, 0.25f, 0.20f, 0.10f, true),    // Reinforced Hardhat (T2)
		A(TEXT("obsidian_helm"),    0, 0.40f, 0.30f, 0.15f, true),    // Ballistic Mask (T3)
		A(TEXT("apex_visor"),       0, 0.50f, 0.35f, 0.20f, true),    // Apex Tactical Visor (T4)
		A(TEXT("hide_vest"),        1, 0.00f, 0.15f, 0.05f, false),   // Padded Vest
		A(TEXT("road_sign_vest"),   1, 0.00f, 0.20f, 0.08f, false),   // Scrap Vest (T1)
		A(TEXT("kevlar_rig"),       1, 0.00f, 0.25f, 0.10f, false),   // Kevlar Rig (T2)
		A(TEXT("metal_chestplate"), 1, 0.00f, 0.30f, 0.15f, false),   // Kinetic Shield Vest (T3)
		A(TEXT("apex_overcharger"), 1, 0.00f, 0.35f, 0.18f, false),   // Apex Overcharger (T4)
		A(TEXT("apex_dread"),       1, 0.00f, 0.40f, 0.22f, false),   // Apex Dread (T5)
		A(TEXT("hide_pants"),       2, 0.05f, 0.10f, 0.05f, false),   // Padded Trousers
		A(TEXT("road_sign_kilt"),   2, 0.12f, 0.15f, 0.08f, false),   // Salvage Plate Tassets
		A(TEXT("ferro_greaves"),    2, 0.20f, 0.20f, 0.12f, false),   // Ferro Greaves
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
