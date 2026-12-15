// Vectra - console commands for testing shields (run them in PIE on the server / listen host)
//
//   Vectra.GiveShieldKit
//       Gives you a Kinetic Shield Vest (100), an "Apex Dread" Armor (150) and some of each shield item.
//   Vectra.HurtMe [amount, default 40]
//       Hits you for that much (100-HP scale, generic damage) so you can watch the shield soak it up.
//   Vectra.ShieldStatus
//       Prints your shield and health.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Combat/VectraShieldTypes.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PlayerController.h"

namespace VectraShieldTest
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

	static void Report(AShooterCharacter* Pawn)
	{
		const FString Text = FString::Printf(TEXT("Shield %.0f / %.0f, health %.0f / %.0f"),
			VectraShields::GetShield(Pawn->GetWearInventory()), VectraShields::GetMaxShield(Pawn->GetWearInventory()),
			Pawn->GetHealth(), Pawn->GetMaxHealth());
		UE_LOG(LogTemp, Display, TEXT("[ShieldTest] %s"), *Text);
		Pawn->ClientNotice(Text);
	}

	static FAutoConsoleCommandWithWorldAndArgs GiveKitCommand(
		TEXT("Vectra.GiveShieldKit"),
		TEXT("Server: gives you two shield vests and some of each shield item"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			if (!Pawn || !Pawn->GetInventory())
			{
				return;
			}
			UVectraInventoryComponent* Inv = Pawn->GetInventory();
			Inv->AddItem(TEXT("metal_chestplate"), 1);
			Inv->AddItem(TEXT("apex_dread"), 1);
			Inv->AddItem(TEXT("scrap_battery"), 6);
			Inv->AddItem(TEXT("shield_cell_bundle"), 3);
			Inv->AddItem(TEXT("overcharge_core"), 2);
			Inv->AddItem(TEXT("phoenix_injector"), 1);
			Pawn->ClientNotice(TEXT("Shield kit: click a vest to wear it, hold a battery/cell/core and click to charge"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs HurtMeCommand(
		TEXT("Vectra.HurtMe"),
		TEXT("Server: damages you (100-HP scale, default 40) to test shields"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			if (!Pawn)
			{
				return;
			}
			const float Amount = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 40.f;
			Pawn->TakeDamage(Amount * Pawn->GetMaxHealth() / 100.f, FDamageEvent(), nullptr, nullptr);
			Report(Pawn);
		}));

	static FAutoConsoleCommandWithWorldAndArgs StatusCommand(
		TEXT("Vectra.ShieldStatus"),
		TEXT("Server: prints your shield and health"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (AShooterCharacter* Pawn = GetHostPawn(World))
			{
				Report(Pawn);
			}
		}));
}
