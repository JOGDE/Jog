// Vectra - gun attachments: sights, muzzles, magazines and grips

#include "Combat/VectraAttachmentTypes.h"
#include "Combat/VectraGunTypes.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "ShooterCharacter.h"

namespace VectraAttachments
{
	static FVectraAttachmentDef A(const TCHAR* Item, uint8 Code, int32 Slot, int32 Families, const TCHAR* Effect)
	{
		FVectraAttachmentDef Def;
		Def.Item = FName(Item);
		Def.Code = Code;
		Def.Slot = Slot;
		Def.Families = Families;
		Def.Effect = Effect;
		return Def;
	}

	const TArray<FVectraAttachmentDef>& GetAll()
	{
		static const TArray<FVectraAttachmentDef> Table = []()
		{
			constexpr int32 Bullets = Pistol | SMG | Rifle | Marksman;
			TArray<FVectraAttachmentDef> T;
			FVectraAttachmentDef D;

			// ---- sights (aim with right mouse) ----
			D = A(TEXT("holo_sight"), 1, Sight, Pistol | SMG | Shotgun | Rifle | Marksman | Energy | Launcher, TEXT("1.4x sight"));
			D.Zoom = 1.4f; T.Add(D);
			D = A(TEXT("ranger_scope"), 2, Sight, Rifle | Marksman | Launcher, TEXT("3x scope"));
			D.Zoom = 3.f; T.Add(D);
			D = A(TEXT("heatseer_scope"), 3, Sight, Marksman, TEXT("6x thermal scope"));
			D.Zoom = 6.f; T.Add(D);

			// ---- muzzles ----
			D = A(TEXT("hush_can"), 4, Muzzle, Bullets, TEXT("Quiet shots, -5% damage, -10% recoil"));
			D.NoiseMul = 0.3f; D.DamageMul = 0.95f; D.RecoilMul = 0.9f; T.Add(D);
			D = A(TEXT("kick_brake"), 5, Muzzle, Bullets | Shotgun, TEXT("-25% recoil"));
			D.RecoilMul = 0.75f; T.Add(D);
			D = A(TEXT("spin_booster"), 6, Muzzle, Pistol | SMG | Rifle, TEXT("+12% fire rate, -5% damage"));
			D.RefireMul = 1.f / 1.12f; D.DamageMul = 0.95f; T.Add(D);

			// ---- magazines ----
			D = A(TEXT("fat_mag"), 7, Mag, Bullets | Energy, TEXT("+50% magazine, slower reload"));
			D.MagMul = 1.5f; D.ReloadMul = 1.15f; T.Add(D);
			D = A(TEXT("snap_mag"), 8, Mag, Bullets | Energy | Shotgun, TEXT("30% faster reload"));
			D.ReloadMul = 0.7f; T.Add(D);

			// ---- grips ----
			D = A(TEXT("anchor_grip"), 9, Grip, SMG | Shotgun | Rifle | Marksman | Energy, TEXT("-15% recoil"));
			D.RecoilMul = 0.85f; T.Add(D);
			D = A(TEXT("gyro_brace"), 10, Grip, Rifle | Marksman | Energy, TEXT("-30% recoil"));
			D.RecoilMul = 0.7f; T.Add(D);
			return T;
		}();
		return Table;
	}

	const FVectraAttachmentDef* Find(FName Item)
	{
		if (Item.IsNone())
		{
			return nullptr;
		}
		for (const FVectraAttachmentDef& Def : GetAll())
		{
			if (Def.Item == Item)
			{
				return &Def;
			}
		}
		return nullptr;
	}

	const FVectraAttachmentDef* FindByCode(uint8 Code)
	{
		if (Code == 0)
		{
			return nullptr;
		}
		for (const FVectraAttachmentDef& Def : GetAll())
		{
			if (Def.Code == Code)
			{
				return &Def;
			}
		}
		return nullptr;
	}

	int32 GetGunFamily(FName Gun)
	{
		static const TMap<FName, int32> Families = {
			{ TEXT("skitter"), Pistol },
			{ TEXT("rivet_9"), SMG }, { TEXT("buzzsaw_45"), SMG },
			{ TEXT("breacher_12"), Shotgun }, { TEXT("shrapnel_8"), Shotgun }, { TEXT("slag_hammer"), Shotgun },
			{ TEXT("scrapper_556"), Rifle }, { TEXT("cinder_7"), Rifle }, { TEXT("valkyrie_m"), Rifle }, { TEXT("apex_47"), Rifle },
			{ TEXT("overclock_lmg"), Rifle }, { TEXT("vented_overclock"), Rifle },
			{ TEXT("long_line"), Marksman }, { TEXT("vulture_308"), Marksman }, { TEXT("deadeye_mk2"), Marksman }, { TEXT("kinetic_0"), Marksman },
			{ TEXT("rail_spike"), Marksman }, { TEXT("proto_rail_spike"), Marksman },
			{ TEXT("jolt_x"), Energy }, { TEXT("arc_welder"), Energy }, { TEXT("hyper_arc_welder"), Energy },
			{ TEXT("thumper_gl"), Launcher }, { TEXT("harpoon_x"), Launcher },
		};
		const int32* Found = Families.Find(Gun);
		return Found ? *Found : 0;
	}

	bool Fits(FName Gun, FName Attachment)
	{
		const FVectraAttachmentDef* Def = Find(Attachment);
		return Def && (Def->Families & GetGunFamily(Gun)) != 0;
	}

	static uint8 CodeIn(int32 Mods, int32 Slot)
	{
		return static_cast<uint8>((static_cast<uint32>(Mods) >> (Slot * 8)) & 0xFFu);
	}

	FName GetFitted(int32 Mods, int32 Slot)
	{
		const FVectraAttachmentDef* Def = (Slot >= 0 && Slot < NumSlots) ? FindByCode(CodeIn(Mods, Slot)) : nullptr;
		return Def ? Def->Item : NAME_None;
	}

	int32 WithSlot(int32 Mods, int32 Slot, uint8 Code)
	{
		if (Slot < 0 || Slot >= NumSlots)
		{
			return Mods;
		}
		uint32 Bits = static_cast<uint32>(Mods);
		Bits &= ~(0xFFu << (Slot * 8));
		Bits |= static_cast<uint32>(Code) << (Slot * 8);
		return static_cast<int32>(Bits);
	}

	void GetFittedItems(int32 Mods, TArray<FName>& Out)
	{
		for (int32 Slot = 0; Slot < NumSlots; ++Slot)
		{
			const FName Item = GetFitted(Mods, Slot);
			if (!Item.IsNone())
			{
				Out.Add(Item);
			}
		}
	}

	void ApplyToStats(int32 Mods, FVectraGunStats& Stats, float& OutZoom, float& OutNoise)
	{
		OutZoom = 1.f;
		OutNoise = 1.f;
		for (int32 Slot = 0; Slot < NumSlots; ++Slot)
		{
			const FVectraAttachmentDef* Def = FindByCode(CodeIn(Mods, Slot));
			if (!Def || (Def->Families & GetGunFamily(Stats.Item)) == 0)
			{
				continue;
			}
			OutZoom = FMath::Max(OutZoom, Def->Zoom);
			OutNoise *= Def->NoiseMul;
			Stats.RecoilScale *= Def->RecoilMul;
			Stats.Damage *= Def->DamageMul;
			Stats.RefireRate *= Def->RefireMul;
			Stats.ReloadTime *= Def->ReloadMul;
			Stats.MagazineSize = FMath::Max(1, FMath::RoundToInt(Stats.MagazineSize * Def->MagMul));
		}
	}

	const TCHAR* GetSlotName(int32 Slot)
	{
		switch (Slot)
		{
		case Sight:  return TEXT("Sight");
		case Muzzle: return TEXT("Muzzle");
		case Mag:    return TEXT("Magazine");
		case Grip:   return TEXT("Grip");
		default:     return TEXT("?");
		}
	}

	// ---------- server ----------

	static int32 MagazineWith(FName Gun, int32 Mods)
	{
		const FVectraGunStats* Base = VectraGuns::Find(Gun);
		if (!Base)
		{
			return 0;
		}
		FVectraGunStats Tuned = *Base;
		float Zoom = 1.f;
		float Noise = 1.f;
		ApplyToStats(Mods, Tuned, Zoom, Noise);
		return Tuned.MagazineSize;
	}

	/** A smaller magazine spits out the rounds that no longer fit */
	static void FitRounds(AShooterCharacter* Character, FVectraItemStack& Gun)
	{
		const int32 MagSize = MagazineWith(Gun.ItemId, Gun.Mods);
		if (MagSize > 0 && Gun.Loaded > MagSize)
		{
			const int32 Extra = Gun.Loaded - MagSize;
			Gun.Loaded = MagSize;
			const FName Ammo = VectraItems::GetAmmoItem(Gun.ItemId);
			const int32 Left = Character->GetInventory()->AddItem(Ammo, Extra);
			if (Left > 0)
			{
				Character->DropItemAtFeet(Ammo, Left);
			}
		}
	}

	static int32 HeldGunSlot(const AShooterCharacter* Character)
	{
		const UVectraInventoryComponent* Inv = Character ? Character->GetInventory() : nullptr;
		const int32 Slot = Character ? Character->GetSelectedHotbarSlot() : INDEX_NONE;
		if (!Inv || !Inv->IsValidSlot(Slot) || !VectraItems::IsWeapon(Inv->GetSlot(Slot).ItemId))
		{
			return INDEX_NONE;
		}
		return Slot;
	}

	void ServerAttach(AShooterCharacter* Character, int32 InvIndex)
	{
		UVectraInventoryComponent* Inv = Character ? Character->GetInventory() : nullptr;
		if (!Inv || Character->IsDead() || !Inv->IsValidSlot(InvIndex))
		{
			return;
		}

		const FVectraItemStack Part = Inv->GetSlot(InvIndex);
		const FVectraAttachmentDef* Def = Find(Part.ItemId);
		if (!Def || Part.IsEmpty())
		{
			return;
		}

		const int32 GunSlot = HeldGunSlot(Character);
		if (GunSlot == INDEX_NONE)
		{
			Character->ClientNotice(TEXT("Hold the gun you want to fit it to"));
			return;
		}

		FVectraItemStack Gun = Inv->GetSlot(GunSlot);
		if (!Fits(Gun.ItemId, Def->Item))
		{
			Character->ClientNotice(FString::Printf(TEXT("%s doesn't fit the %s"),
				*VectraItems::GetDisplayName(Def->Item).ToString(), *VectraItems::GetDisplayName(Gun.ItemId).ToString()));
			return;
		}

		const FName Old = GetFitted(Gun.Mods, Def->Slot);
		if (Old == Def->Item)
		{
			return;
		}

		// take one of the part out first, so its slot can take the old part back
		FVectraItemStack Rest = Part;
		Rest.Quantity -= 1;
		if (Rest.Quantity <= 0)
		{
			Rest.Clear();
		}
		Inv->SetSlot(InvIndex, Rest);

		if (!Old.IsNone() && Inv->AddItem(Old, 1) > 0)
		{
			Inv->SetSlot(InvIndex, Part);   // undo
			Character->ClientNotice(TEXT("Inventory full"));
			return;
		}

		Gun.Mods = WithSlot(Gun.Mods, Def->Slot, Def->Code);
		FitRounds(Character, Gun);
		Inv->SetSlot(GunSlot, Gun);
		Character->ClientNotice(FString::Printf(TEXT("Fitted %s"), *VectraItems::GetDisplayName(Def->Item).ToString()));
	}

	void ServerDetach(AShooterCharacter* Character, int32 ModSlot)
	{
		UVectraInventoryComponent* Inv = Character ? Character->GetInventory() : nullptr;
		const int32 GunSlot = HeldGunSlot(Character);
		if (!Inv || Character->IsDead() || GunSlot == INDEX_NONE || ModSlot < 0 || ModSlot >= NumSlots)
		{
			return;
		}

		FVectraItemStack Gun = Inv->GetSlot(GunSlot);
		const FName Old = GetFitted(Gun.Mods, ModSlot);
		if (Old.IsNone())
		{
			return;
		}

		if (Inv->AddItem(Old, 1) > 0)
		{
			Character->ClientNotice(TEXT("Inventory full"));
			return;
		}

		// re-read: AddItem may have used an empty slot, but never the gun's own
		Gun = Inv->GetSlot(GunSlot);
		Gun.Mods = WithSlot(Gun.Mods, ModSlot, 0);
		FitRounds(Character, Gun);
		Inv->SetSlot(GunSlot, Gun);
	}
}
