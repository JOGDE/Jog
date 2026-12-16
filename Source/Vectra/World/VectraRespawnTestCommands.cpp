// Vectra - console command for testing loot and farmable respawns
//
//   Vectra.RespawnTest
//       Server: removes the wild crate and the tree nearest the host (as if the crate was emptied and the tree
//       chopped down) and logs where they were. Their respawns then show in the log as "Respawn: ..." lines
//       with the distance to the nearest player. Shorten the timers in DefaultGame.ini
//       [/Script/Vectra.VectraRespawnSettings] to see them come back quickly.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Gathering/VectraResourceNode.h"
#include "Gathering/VectraGatherTypes.h"
#include "Inventory/VectraLootContainer.h"
#include "ShooterGameMode.h"

namespace
{
	FAutoConsoleCommandWithWorldAndArgs RespawnTestCommand(
		TEXT("Vectra.RespawnTest"),
		TEXT("Server: removes the wild crate and the tree nearest the host, so their respawns can be watched in the log"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			const APawn* Host = PC ? PC->GetPawn() : nullptr;
			const AShooterGameMode* Mode = World ? World->GetAuthGameMode<AShooterGameMode>() : nullptr;
			if (!Host || !Mode)
			{
				UE_LOG(LogTemp, Warning, TEXT("[RespawnTest] needs a spawned host on the server"));
				return;
			}
			const FVector From = Host->GetActorLocation();

			AVectraLootContainer* Crate = nullptr;
			for (TActorIterator<AVectraLootContainer> It(World); It; ++It)
			{
				if (Mode->IsWildCrate(*It) && (!Crate || FVector::DistSquared(It->GetActorLocation(), From) < FVector::DistSquared(Crate->GetActorLocation(), From)))
				{
					Crate = *It;
				}
			}

			AVectraResourceNode* Tree = nullptr;
			for (TActorIterator<AVectraResourceNode> It(World); It; ++It)
			{
				if (VectraGather::IsTree(It->GetNodeType()) && (!Tree || FVector::DistSquared(It->GetActorLocation(), From) < FVector::DistSquared(Tree->GetActorLocation(), From)))
				{
					Tree = *It;
				}
			}

			if (Crate)
			{
				UE_LOG(LogTemp, Display, TEXT("[RespawnTest] removed the nearest wild crate, %.0f m away at %s"), FVector::Dist(Crate->GetActorLocation(), From) / 100.f, *Crate->GetActorLocation().ToCompactString());
				Crate->Destroy();
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("[RespawnTest] no wild crate on the map"));
			}
			if (Tree)
			{
				UE_LOG(LogTemp, Display, TEXT("[RespawnTest] removed the nearest tree, %.0f m away at %s"), FVector::Dist(Tree->GetActorLocation(), From) / 100.f, *Tree->GetActorLocation().ToCompactString());
				Tree->Destroy();
			}
		}));
}
