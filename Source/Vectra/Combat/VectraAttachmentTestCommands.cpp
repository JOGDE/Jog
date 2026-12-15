// Vectra - console commands for testing attachments and grenades (run them in PIE on the server / listen host)
//
//   Vectra.GiveAttachmentKit
//       A Valkyrie-M and a Vulture-308 with ammo, one of every attachment, and 3 of each grenade.
//   Vectra.GunStats
//       Prints the held gun's attachments and its tuned numbers (magazine, damage, fire rate, recoil, reload, zoom).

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

	static FAutoConsoleCommandWithWorldAndArgs GiveKitCommand(
		TEXT("Vectra.GiveAttachmentKit"),
		TEXT("Server: gives you two guns, every attachment and some grenades"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraInventoryComponent* Inv = Pawn ? Pawn->GetInventory() : nullptr;
			if (!Inv)
			{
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
			Pawn->ClientNotice(TEXT("Attachment kit: hold a gun, open the inventory, click an attachment to fit it"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs GunStatsCommand(
		TEXT("Vectra.GunStats"),
		TEXT("Server: prints the held gun's attachments and tuned stats"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraInventoryComponent* Inv = Pawn ? Pawn->GetInventory() : nullptr;
			const int32 Held = Pawn ? Pawn->GetSelectedHotbarSlot() : INDEX_NONE;
			if (!Inv || !Inv->IsValidSlot(Held))
			{
				return;
			}
			const FVectraItemStack Gun = Inv->GetSlot(Held);
			const FVectraGunStats* Base = VectraGuns::Find(Gun.ItemId);
			if (!Base)
			{
				Pawn->ClientNotice(TEXT("Hold a gun first"));
				return;
			}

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
			const FString Text = FString::Printf(TEXT("%s:%s | mag %d (base %d), dmg %.1f, refire %.3f s, recoil x%.2f, reload %.2f s, zoom %.1fx, noise x%.2f"),
				*VectraItems::GetDisplayName(Gun.ItemId).ToString(), *Fitted, Tuned.MagazineSize, Base->MagazineSize, Tuned.Damage,
				Tuned.RefireRate, Tuned.RecoilScale, Tuned.ReloadTime, Zoom, Noise);
			UE_LOG(LogTemp, Display, TEXT("[GunStats] %s"), *Text);
			Pawn->ClientNotice(Text);
		}));
}
