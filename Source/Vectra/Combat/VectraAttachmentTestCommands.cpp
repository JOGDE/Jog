// Vectra - console commands for testing attachments and grenades (run them in PIE on the server / listen host)
//
//   Vectra.GiveAttachmentKit
//       A Valkyrie-M and a Vulture-308 with ammo, one of every attachment, and 3 of each grenade.
//   Vectra.GunStats
//       Prints the held gun's attachments and its tuned numbers (magazine, damage, fire rate, recoil, reload, zoom).
//       Not holding a gun: uses the first gun in the inventory.
//   Vectra.FitAttachment <attachment item id>
//       Fits it straight onto the held gun (or the first gun in the inventory), no item needed. "none" clears all slots.
//       Example: Vectra.FitAttachment fat_mag   then   Vectra.GunStats

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Combat/VectraAttachmentTypes.h"
#include "Combat/VectraGunTypes.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "ShooterCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace VectraAttachmentTest
{
	static AShooterCharacter* GetHostPawn(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return nullptr;
		}
		APlayerController* PC = World->GetFirstPlayerController();
		return PC ? Cast<AShooterCharacter>(PC->GetPawn()) : nullptr;
	}

	static void Say(AShooterCharacter* Pawn, const FString& Text)
	{
		UE_LOG(LogTemp, Display, TEXT("[AttachmentTest] %s"), *Text);
		if (Pawn)
		{
			Pawn->ClientNotice(Text);
		}
	}

	/** The held gun's slot, else the first gun in the inventory (INDEX_NONE if there's none) */
	static int32 FindGunSlot(AShooterCharacter* Pawn)
	{
		const UVectraInventoryComponent* Inv = Pawn ? Pawn->GetInventory() : nullptr;
		if (!Inv)
		{
			return INDEX_NONE;
		}
		const int32 Held = Pawn->GetSelectedHotbarSlot();
		if (Inv->IsValidSlot(Held) && VectraGuns::Find(Inv->GetSlot(Held).ItemId))
		{
			return Held;
		}
		for (int32 i = 0; i < Inv->GetSlots().Num(); ++i)
		{
			if (VectraGuns::Find(Inv->GetSlot(i).ItemId))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	static FAutoConsoleCommandWithWorldAndArgs GiveKitCommand(
		TEXT("Vectra.GiveAttachmentKit"),
		TEXT("Server: gives you two guns, every attachment and some grenades"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraInventoryComponent* Inv = Pawn ? Pawn->GetInventory() : nullptr;
			if (!Inv)
			{
				Say(nullptr, TEXT("GiveAttachmentKit: no player pawn on the server"));
				return;
			}
			Inv->AddItem(TEXT("valkyrie_m"), 1);
			Inv->AddItem(TEXT("vulture_308"), 1);
			Inv->AddItem(TEXT("rifle_ap"), 90);
			for (const FVectraAttachmentDef& Def : VectraAttachments::GetAll())
			{
				Inv->AddItem(Def.Item, 1);
			}
			Inv->AddItem(TEXT("slag_grenade"), 3);
			Inv->AddItem(TEXT("shock_grenade"), 3);
			Inv->AddItem(TEXT("thermite_cluster"), 3);
			int32 Attachments = 0;
			int32 Guns = 0;
			for (const FVectraItemStack& Stack : Inv->GetSlots())
			{
				Attachments += VectraAttachments::Find(Stack.ItemId) ? Stack.Quantity : 0;
				Guns += VectraGuns::Find(Stack.ItemId) ? 1 : 0;
			}
			Say(Pawn, FString::Printf(TEXT("Attachment kit given: you now carry %d guns and %d attachments. Hold a gun, open the inventory, click an attachment to fit it"), Guns, Attachments));
		}));

	static FAutoConsoleCommandWithWorldAndArgs GunStatsCommand(
		TEXT("Vectra.GunStats"),
		TEXT("Server: prints the held gun's attachments and tuned stats"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraInventoryComponent* Inv = Pawn ? Pawn->GetInventory() : nullptr;
			const int32 GunSlot = FindGunSlot(Pawn);
			if (!Inv || GunSlot == INDEX_NONE)
			{
				Say(Pawn, TEXT("GunStats: no gun in the inventory"));
				return;
			}
			const FVectraItemStack Gun = Inv->GetSlot(GunSlot);
			const FVectraGunStats* Base = VectraGuns::Find(Gun.ItemId);

			FVectraGunStats Tuned = *Base;
			float Zoom = 1.f;
			float Noise = 1.f;
			VectraAttachments::ApplyToStats(Gun.Mods, Tuned, Zoom, Noise);

			FString Fitted;
			for (int32 Slot = 0; Slot < VectraAttachments::NumSlots; ++Slot)
			{
				const FName Item = VectraAttachments::GetFitted(Gun.Mods, Slot);
				Fitted += FString::Printf(TEXT(" %s=%s"), VectraAttachments::GetSlotName(Slot), Item.IsNone() ? TEXT("-") : *VectraItems::GetDisplayName(Item).ToString());
			}
			const FString Text = FString::Printf(TEXT("slot %d %s:%s | mag %d (base %d), dmg %.1f, refire %.3f s, recoil x%.2f, reload %.2f s, zoom %.1fx, noise x%.2f"),
				GunSlot, *VectraItems::GetDisplayName(Gun.ItemId).ToString(), *Fitted, Tuned.MagazineSize, Base->MagazineSize, Tuned.Damage,
				Tuned.RefireRate, Tuned.RecoilScale, Tuned.ReloadTime, Zoom, Noise);
			Say(Pawn, Text);
		}));

	static FAutoConsoleCommandWithWorldAndArgs FitCommand(
		TEXT("Vectra.FitAttachment"),
		TEXT("Server: fits an attachment (item id, or none) onto the held gun or the first gun in the inventory"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraInventoryComponent* Inv = Pawn ? Pawn->GetInventory() : nullptr;
			const int32 GunSlot = FindGunSlot(Pawn);
			if (!Inv || GunSlot == INDEX_NONE || Args.Num() == 0)
			{
				Say(Pawn, TEXT("FitAttachment: needs an attachment id and a gun in the inventory"));
				return;
			}

			FVectraItemStack Gun = Inv->GetSlot(GunSlot);
			if (Args[0].Equals(TEXT("none"), ESearchCase::IgnoreCase))
			{
				Gun.Mods = 0;
			}
			else
			{
				const FVectraAttachmentDef* Def = VectraAttachments::Find(FName(*Args[0]));
				if (!Def)
				{
					Say(Pawn, FString::Printf(TEXT("FitAttachment: %s isn't an attachment"), *Args[0]));
					return;
				}
				if (!VectraAttachments::Fits(Gun.ItemId, Def->Item))
				{
					Say(Pawn, FString::Printf(TEXT("FitAttachment: %s doesn't fit the %s"), *Args[0], *VectraItems::GetDisplayName(Gun.ItemId).ToString()));
					return;
				}
				Gun.Mods = VectraAttachments::WithSlot(Gun.Mods, Def->Slot, Def->Code);
			}
			Inv->SetSlot(GunSlot, Gun);
			Say(Pawn, FString::Printf(TEXT("FitAttachment: slot %d %s now has mods 0x%08x"), GunSlot, *VectraItems::GetDisplayName(Gun.ItemId).ToString(), static_cast<uint32>(Gun.Mods)));
		}));
}
