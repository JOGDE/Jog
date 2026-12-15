// Vectra - console commands that make the raid set testable without clicking around (run them in PIE on the server / listen host)
//
//   Vectra.SpawnTestBase [grade 0-4 = twig..armored, default 2 stone] [metres ahead, default 6]
//       Two foundations with a wall and a doorway+door facing you, and a tool cupboard owned by a fake player,
//       so explosives, the raid log (Core Registry) and damage states can be checked right away.
//   Vectra.LoadSentry [gun item, default buzzsaw_45]
//       Fills the nearest Sentinel Auto-Sentry (15 m) with that gun and 128 of its ammo, and checks that
//       rifle ammo is refused when the gun is an SMG.
//   Vectra.GiveItem <item id> [count, default 1]
//       Puts any item in your backpack (e.g. drop_signal, apex_47), for testing things that are hard to loot.
//   Vectra.DefenseTargetsEveryone 0/1 (console variable)
//       1 = sentries and traps treat everyone (you too) as an enemy, for solo testing.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Building/VectraBuildingPiece.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Defense/VectraAutoSentry.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "ShooterCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace VectraRaidTest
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
		UE_LOG(LogTemp, Display, TEXT("[RaidTest] %s"), *Text);
		if (Pawn)
		{
			Pawn->ClientNotice(Text);
		}
	}

	static AVectraBuildingPiece* SpawnPiece(UWorld* World, UVectraBuildingSubsystem* Buildings, FVectraBuildPlacement Placement, EVectraBuildGrade Grade)
	{
		const FTransform Transform = UVectraBuildingSubsystem::PieceTransform(Placement);
		AVectraBuildingPiece* Piece = World->SpawnActorDeferred<AVectraBuildingPiece>(AVectraBuildingPiece::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Piece)
		{
			return nullptr;
		}
		Piece->InitFromPlacement(Placement, TEXT("raidtest_owner"));
		Piece->FinishSpawning(Transform);
		if (Grade != Piece->Grade && VectraBuild::CanUpgrade(Placement.Type))
		{
			Piece->UpgradeTo(Grade);
		}
		return Piece;
	}

	FAutoConsoleCommandWithWorldAndArgs SpawnTestBaseCommand(
		TEXT("Vectra.SpawnTestBase"),
		TEXT("Server: two foundations with a wall, a doorway + door and a cupboard owned by a fake player, in front of you. Args: [grade 0-4] [metres]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraBuildingSubsystem* Buildings = World ? World->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
			if (!Pawn || !Buildings)
			{
				UE_LOG(LogTemp, Warning, TEXT("[RaidTest] Vectra.SpawnTestBase needs a spawned player on the server"));
				return;
			}

			const int32 GradeArg = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 0, 4) : 2;
			const float Metres = Args.Num() > 1 ? FMath::Clamp(FCString::Atof(*Args[1]), 3.f, 30.f) : 6.f;
			const EVectraBuildGrade Grade = static_cast<EVectraBuildGrade>(GradeArg);

			// the grid faces away from you: local -X is your side, so the near edge holds the wall and the door
			const float Yaw = Pawn->GetActorRotation().Yaw;
			const FVector Forward = FRotator(0.f, Yaw, 0.f).Vector();
			FVector Origin = Pawn->GetActorLocation() + Forward * (Metres * 100.f);
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraRaidTest), false, Pawn);
			if (World->LineTraceSingleByChannel(Hit, Origin + FVector(0, 0, 500), Origin - FVector(0, 0, 3000), ECC_Visibility, Params))
			{
				Origin = Hit.ImpactPoint + FVector(0.f, 0.f, 20.f);
			}

			FVectraBuildPlacement P;
			P.BuildingId = Buildings->AllocateBuildingId();
			P.Origin = Origin;
			P.Yaw = Yaw;

			P.Type = EVectraPieceType::Foundation;
			P.Key = FIntVector(0, 0, 0);
			SpawnPiece(World, Buildings, P, Grade);
			P.Key = FIntVector(0, 1, 0);
			SpawnPiece(World, Buildings, P, Grade);

			P.Type = EVectraPieceType::Wall;
			P.Key = FIntVector(-1, 0, 0);
			AVectraBuildingPiece* Wall = SpawnPiece(World, Buildings, P, Grade);

			P.Type = EVectraPieceType::Doorway;
			P.Key = FIntVector(-1, 2, 0);
			SpawnPiece(World, Buildings, P, Grade);

			P.Type = EVectraPieceType::Door;
			const EVectraBuildGrade DoorGrade = Grade >= EVectraBuildGrade::Metal ? Grade : EVectraBuildGrade::Wood;
			SpawnPiece(World, Buildings, P, DoorGrade);

			P.Type = EVectraPieceType::ToolCupboard;
			P.Key = FIntVector(0, 1, 0);
			SpawnPiece(World, Buildings, P, EVectraBuildGrade::Twig);

			Say(Pawn, FString::Printf(TEXT("Test base: %s wall (%d HP) and door ahead; the cupboard belongs to a fake player, so your hits go in its raid log"),
				*VectraBuild::GetGradeName(Grade).ToString(), Wall ? FMath::RoundToInt(Wall->Health) : 0));
		}));

	FAutoConsoleCommandWithWorldAndArgs LoadSentryCommand(
		TEXT("Vectra.LoadSentry"),
		TEXT("Server: put a gun (default buzzsaw_45) and 128 of its ammo in the nearest Sentinel Auto-Sentry, and test that wrong ammo is refused"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			if (!Pawn)
			{
				UE_LOG(LogTemp, Warning, TEXT("[RaidTest] Vectra.LoadSentry needs a spawned player on the server"));
				return;
			}

			AVectraAutoSentry* Sentry = nullptr;
			float Best = FMath::Square(1500.f);
			for (TActorIterator<AVectraAutoSentry> It(World); It; ++It)
			{
				const float DistSq = FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation());
				if (!It->IsTrap() && DistSq < Best)
				{
					Best = DistSq;
					Sentry = *It;
				}
			}
			UVectraInventoryComponent* SentryInv = Sentry ? Sentry->GetInventory() : nullptr;
			UVectraInventoryComponent* Mine = Pawn->GetInventory();
			if (!SentryInv || !Mine)
			{
				Say(Pawn, TEXT("No Sentinel Auto-Sentry within 15 m"));
				return;
			}

			const FName Gun = Args.Num() > 0 ? FName(*Args[0]) : FName(TEXT("buzzsaw_45"));
			const FName Ammo = VectraItems::GetAmmoItem(Gun);
			if (!VectraItems::IsWeapon(Gun) || Ammo.IsNone())
			{
				Say(Pawn, FString::Printf(TEXT("%s isn't a gun"), *Gun.ToString()));
				return;
			}

			// go through the same path a player's click uses: from your backpack into the sentry
			SentryInv->ClearAll();
			const int32 Free = Mine->GetSlots().Num() - 1;
			auto Offer = [&](FName Item, int32 Count) -> bool
			{
				FVectraItemStack Stack(Item, Count);
				const FVectraItemStack Old = Mine->GetSlot(Free);
				Mine->SetSlot(Free, Stack);
				Sentry->AcceptFrom(Pawn, Mine, Free);
				const bool bTaken = Mine->GetSlot(Free).IsEmpty();
				Mine->SetSlot(Free, Old);
				return bTaken;
			};

			const bool bGun = Offer(Gun, 1);
			const bool bAmmo = Offer(Ammo, 128);
			const FName WrongAmmo = (Ammo == TEXT("rifle_ammo")) ? FName(TEXT("pistol_ammo")) : FName(TEXT("rifle_ammo"));
			const bool bWrongRefused = !Offer(WrongAmmo, 10);
			const bool bJunkRefused = !Offer(TEXT("wood"), 10);

			Say(Pawn, FString::Printf(TEXT("Sentry load: gun %s, ammo %s, wrong ammo refused %s, wood refused %s. Set Vectra.DefenseTargetsEveryone 1 to let it shoot you"),
				bGun ? TEXT("OK") : TEXT("FAILED"), bAmmo ? TEXT("OK") : TEXT("FAILED"),
				bWrongRefused ? TEXT("OK") : TEXT("FAILED"), bJunkRefused ? TEXT("OK") : TEXT("FAILED")));
		}));

	FAutoConsoleCommandWithWorldAndArgs GiveItemCommand(
		TEXT("Vectra.GiveItem"),
		TEXT("Server: put an item in your backpack. Args: <item id> [count]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AShooterCharacter* Pawn = GetHostPawn(World);
			UVectraInventoryComponent* Mine = Pawn ? Pawn->GetInventory() : nullptr;
			if (!Mine || Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("[RaidTest] Vectra.GiveItem <item id> [count] needs a spawned player on the server"));
				return;
			}

			const FName Item(*Args[0]);
			if (!VectraItems::Find(Item))
			{
				Say(Pawn, FString::Printf(TEXT("%s isn't an item"), *Item.ToString()));
				return;
			}
			const int32 Count = Args.Num() > 1 ? FMath::Max(FCString::Atoi(*Args[1]), 1) : 1;
			const int32 Left = Mine->AddItem(Item, Count);
			Say(Pawn, FString::Printf(TEXT("Gave %d %s%s"), Count - Left, *VectraItems::GetDisplayName(Item).ToString(), Left > 0 ? TEXT(" (backpack full)") : TEXT("")));
		}));
}
