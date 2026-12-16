// Vectra - console commands for testing downed / revive / finishers (run them in PIE on the listen host)
//
//   Vectra.DownedTest 1
//       (CVar) everyone gets knocked down instead of dying, even without a team, and nobody bleeds out
//       just because their whole team is down. Two PIE players not on a team: the other one can finish you.
//   Vectra.KnockDown [player, default 0]
//       Knocks that player down (0 = the host, 1 = the first client, ...). Without a team or a Suture Kit
//       they die instead, unless Vectra.DownedTest is 1.
//   Vectra.GiveSutureKit [player, default 0]
//       Gives that player a Quantum Suture Kit.
//   Vectra.AcceptTeamInvite [player, default 1]
//       That player accepts the team invite they were sent (press T on them first), so revives can be
//       tested from the host's window alone.
//   Vectra.LineUpPlayers [metres to the first, default 6] [gap, default 2.5]
//       Puts every other player in a row straight ahead of the host, facing the host, so gun tricks
//       (arc chain, rail pierce, harpoon pull) can be tested from the host's window.
//   Vectra.DownedStatus
//       Prints every player's downed state, bleed-out, revive and finish progress.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "World/VectraWorldState.h"

namespace VectraDownedTest
{
	static AShooterCharacter* GetPlayerPawn(UWorld* World, int32 Index)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return nullptr;
		}
		int32 i = 0;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It, ++i)
		{
			if (i == Index)
			{
				const APlayerController* PC = It->Get();
				return PC ? Cast<AShooterCharacter>(PC->GetPawn()) : nullptr;
			}
		}
		return nullptr;
	}

	static int32 IndexArg(const TArray<FString>& Args)
	{
		return Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
	}

	static FAutoConsoleCommandWithWorldAndArgs KnockDownCommand(
		TEXT("Vectra.KnockDown"),
		TEXT("Server: knocks a player down (0 = host, 1 = first client...)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetPlayerPawn(World, IndexArg(Args));
			if (!Pawn || Pawn->IsDead() || Pawn->IsDowned())
			{
				UE_LOG(LogTemp, Warning, TEXT("[DownedTest] no standing player with that number"));
				return;
			}
			// enough to empty health and any shield
			Pawn->TakeDamage(Pawn->GetMaxHealth() * 5.f, FDamageEvent(), nullptr, nullptr);
			UE_LOG(LogTemp, Display, TEXT("[DownedTest] downed %d, dead %d"), (int32)Pawn->IsDowned(), (int32)Pawn->IsDead());
		}));

	static FAutoConsoleCommandWithWorldAndArgs GiveKitCommand(
		TEXT("Vectra.GiveSutureKit"),
		TEXT("Server: gives a player a Quantum Suture Kit (0 = host, 1 = first client...)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetPlayerPawn(World, IndexArg(Args));
			if (Pawn && Pawn->GetInventory())
			{
				Pawn->GetInventory()->AddItem(AShooterCharacter::SutureKitItem, 1);
				Pawn->ClientNotice(TEXT("Got a Quantum Suture Kit: when you're down, hold E to get up"));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs StatusCommand(
		TEXT("Vectra.DownedStatus"),
		TEXT("Server: prints every player's downed / revive / finish state"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			for (int32 i = 0; i < 64; ++i)
			{
				AShooterCharacter* Pawn = GetPlayerPawn(World, i);
				if (!Pawn)
				{
					break;
				}
				const APlayerState* PS = Pawn->GetPlayerState();
				UE_LOG(LogTemp, Display, TEXT("[DownedTest] %d %s: hp %.0f/%.0f, downed %d, bleed-out left %.0f%% of %.0fs, revive %.0f%% (self %d), finish %.0f%%, kit %d"),
					i, PS ? *PS->GetPlayerName() : TEXT("?"), Pawn->GetHealth(), Pawn->GetMaxHealth(), (int32)Pawn->IsDowned(),
					Pawn->GetDownedHealthPercent() * 100.f, Pawn->GetBleedOutSeconds(), Pawn->GetReviveProgress() * 100.f,
					(int32)Pawn->IsSelfReviving(), Pawn->GetFinishProgress() * 100.f,
					Pawn->GetInventory() ? Pawn->GetInventory()->CountItem(AShooterCharacter::SutureKitItem) : 0);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs AcceptInviteCommand(
		TEXT("Vectra.AcceptTeamInvite"),
		TEXT("Server: that player accepts their pending team invite (default 1 = first client)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetPlayerPawn(World, Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1);
			AVectraWorldState* State = Pawn ? AVectraWorldState::Get(Pawn) : nullptr;
			if (!State)
			{
				UE_LOG(LogTemp, Warning, TEXT("[DownedTest] no player with that number"));
				return;
			}
			FString Message;
			const bool bOk = State->AcceptInvite(Pawn, Message);
			UE_LOG(LogTemp, Display, TEXT("[DownedTest] accept invite: %s (%s)"), bOk ? TEXT("joined") : TEXT("failed"), *Message);
		}));

	static FAutoConsoleCommandWithWorldAndArgs LineUpCommand(
		TEXT("Vectra.LineUpPlayers"),
		TEXT("Server: puts every other player in a row straight ahead of the host. Args: [metres to the first] [gap]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Host = GetPlayerPawn(World, 0);
			if (!Host)
			{
				UE_LOG(LogTemp, Warning, TEXT("[DownedTest] Vectra.LineUpPlayers needs a spawned host"));
				return;
			}
			const float First = (Args.Num() > 0 ? FCString::Atof(*Args[0]) : 6.f) * 100.f;
			const float Gap = (Args.Num() > 1 ? FCString::Atof(*Args[1]) : 2.5f) * 100.f;
			const FRotator Yaw(0.f, Host->GetActorRotation().Yaw, 0.f);
			const FVector Forward = Yaw.Vector();
			int32 Placed = 0;
			for (int32 i = 1; AShooterCharacter* Other = GetPlayerPawn(World, i); ++i)
			{
				FVector Spot = Host->GetActorLocation() + Forward * (First + Gap * Placed);
				// stand them on the ground there (the terrain may be higher or lower than the host)
				FHitResult Ground;
				FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(VectraLineUp), false, Other);
				GroundParams.AddIgnoredActor(Host);
				if (World->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 3000.f), Spot - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, GroundParams))
				{
					Spot = Ground.ImpactPoint + FVector(0.f, 0.f, Other->GetSimpleCollisionHalfHeight() + 5.f);
				}
				Other->TeleportTo(Spot, (-Forward).Rotation(), false, true);
				if (AController* C = Other->GetController())
				{
					C->ClientSetRotation((-Forward).Rotation());
				}
				++Placed;
			}
			UE_LOG(LogTemp, Display, TEXT("[DownedTest] lined up %d players"), Placed);
		}));
}
