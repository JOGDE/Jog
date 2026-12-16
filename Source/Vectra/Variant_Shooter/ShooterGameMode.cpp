// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Shooter/ShooterGameMode.h"
#include "ShooterUI.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Inventory/VectraLootContainer.h"
#include "World/VectraRespawnRules.h"
#include "Vectra.h"
#include "World/VectraPOIMarker.h"
#include "Gathering/VectraResourceSubsystem.h"
#include "EngineUtils.h"
#include "Crafting/VectraArcShredder.h"
#include "ShooterCharacter.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Menu/VectraServerBrowserSubsystem.h"
#include "World/VectraWorldState.h"
#include "GameFramework/PlayerState.h"
#include "World/VectraEventManager.h"

void AShooterGameMode::BeginPlay()
{
	Super::BeginPlay();

	// list this server in the server browser (dedicated servers and players hosting)
	if (UVectraServerBrowserSubsystem* Browser = UVectraServerBrowserSubsystem::Get(this))
	{
		Browser->AdvertiseServer(GetWorld());
	}

	// the Shooter template's "0 | 0" team score sits where the compass is, and Vectra has no
	// team scores: only shown if bShowTemplateScore is ticked on the game mode
	// create the UI for the host's own player (there is none on a dedicated server)
	APlayerController* HostPlayer = bShowTemplateScore ? UGameplayStatics::GetPlayerController(GetWorld(), 0) : nullptr;
	if (HostPlayer)
	{
		if (HostPlayer->IsLocalController())
		{
			ShooterUI = CreateWidget<UShooterUI>(HostPlayer, ShooterUIClass);

			if (ShooterUI)
			{
				ShooterUI->AddToViewport(0);
			}
		}
	}

	// an Arc-Shredder at every outpost (only there: it can't be crafted or placed)
	AVectraArcShredder::SpawnAtOutposts(GetWorld());

	// give the navmesh a moment to be ready, then scatter the loot
	GetWorldTimerManager().SetTimer(InitialLootTimer, this, &AShooterGameMode::SpawnInitialLoot, 1.0f, false);

	// the host's own party (logged in while the map loaded, before the world state existed)
	GetWorldTimerManager().SetTimer(PartyTimer, this, &AShooterGameMode::ProcessPendingParties, 1.0f, false);

	// cargo airship and future server events
	if (HasAuthority())
	{
		UClass* ManagerClass = EventManagerClass ? EventManagerClass.Get() : AVectraEventManager::StaticClass();
		EventManager = GetWorld()->SpawnActor<AVectraEventManager>(ManagerClass, FTransform::Identity);
	}

	// trees, ore nodes and hemp
	if (UVectraResourceSubsystem* Resources = GetWorld()->GetSubsystem<UVectraResourceSubsystem>())
	{
		Resources->SpawnInitialNodes();
	}
}

FString AShooterGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const FString Result = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);

	const FString PartyId = UGameplayStatics::ParseOption(Options, TEXT("Party"));
	if (NewPlayerController && !PartyId.IsEmpty())
	{
		FVectraPendingParty Pending;
		Pending.Player = NewPlayerController;
		Pending.PartyId = PartyId.Left(64);
		Pending.bLeader = UGameplayStatics::HasOption(Options, TEXT("PartyLead"));
		PendingParties.Add(Pending);
	}
	return Result;
}

void AShooterGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	ProcessPendingParties();
}

void AShooterGameMode::ProcessPendingParties()
{
	AVectraWorldState* WorldState = AVectraWorldState::Get(this);
	if (!WorldState)
	{
		// try again shortly (a listen server's host logs in before BeginPlay)
		if (PendingParties.Num() > 0 && !GetWorldTimerManager().IsTimerActive(PartyTimer))
		{
			GetWorldTimerManager().SetTimer(PartyTimer, this, &AShooterGameMode::ProcessPendingParties, 1.0f, false);
		}
		return;
	}

	for (int32 i = PendingParties.Num() - 1; i >= 0; --i)
	{
		const FVectraPendingParty Pending = PendingParties[i];
		APlayerController* PC = Pending.Player.Get();
		if (!PC)
		{
			PendingParties.RemoveAt(i);
			continue;
		}
		if (!PC->PlayerState)
		{
			continue;
		}
		PendingParties.RemoveAt(i);
		WorldState->JoinParty(UVectraBuildingSubsystem::GetPlayerIdFromState(PC->PlayerState), PC->PlayerState->GetPlayerName(), Pending.PartyId, Pending.bLeader);
	}
}

void AShooterGameMode::RestartPlayer(AController* NewPlayer)
{
	if (NewPlayer && !NewPlayer->GetPawn() && NewPlayer->PlayerState)
	{
		const FString Id = UVectraBuildingSubsystem::GetPlayerIdFromState(NewPlayer->PlayerState);
		if (AShooterCharacter* Sleeper = AShooterCharacter::FindSleeper(GetWorld(), Id))
		{
			Sleeper->WakeUp();
			NewPlayer->SetControlRotation(FRotator(0.f, Sleeper->GetActorRotation().Yaw, 0.f));
			NewPlayer->Possess(Sleeper);
			if (NewPlayer->GetPawn() == Sleeper)
			{
				return;
			}
		}
	}

	Super::RestartPlayer(NewPlayer);
}

void AShooterGameMode::SpawnInitialLoot()
{
	// big map: loot lives at the outposts, plus some scattered in the wild
	for (TActorIterator<AVectraPOIMarker> It(GetWorld()); It; ++It)
	{
		POIs.Add(*It);
	}

	if (POIs.Num() > 0)
	{
		for (const TWeakObjectPtr<AVectraPOIMarker>& POI : POIs)
		{
			auto SpawnSome = [this, &POI](EVectraContainerType Type, int32 Count)
			{
				for (int32 i = 0; i < Count; ++i)
				{
					SpawnLootCrateNear(Type, POI.Get());
				}
			};

			SpawnSome(EVectraContainerType::Crate,         POI->GetCrateCount());
			SpawnSome(EVectraContainerType::MilitaryCrate, POI->GetMilitaryCrateCount());
			SpawnSome(EVectraContainerType::EliteCrate,    POI->GetEliteCrateCount());
			SpawnSome(EVectraContainerType::Barrel,        POI->GetBarrelCount());
			SpawnSome(EVectraContainerType::FoodCrate,     POI->GetFoodCrateCount());
			SpawnSome(EVectraContainerType::MedCrate,      POI->GetMedCrateCount());
			SpawnSome(EVectraContainerType::IndustrialCrate, POI->GetIndustrialCrateCount());
		}

		for (int32 i = 0; i < WildCrateCount; ++i)
		{
			SpawnLootCrateNear(EVectraContainerType::Crate, nullptr);
		}

		for (int32 i = 0; i < WildBarrelCount; ++i)
		{
			SpawnLootCrateNear(EVectraContainerType::Barrel, nullptr);
		}

		return;
	}

	// old test level: random spots on the navmesh
	for (int32 i = 0; i < LootCrateCount; ++i)
	{
		SpawnLootCrate(EVectraContainerType::Crate);
	}

	for (int32 i = 0; i < MilitaryCrateCount; ++i)
	{
		SpawnLootCrate(EVectraContainerType::MilitaryCrate);
	}

	for (int32 i = 0; i < LootCrateCount; ++i)
	{
		SpawnLootCrate(EVectraContainerType::Barrel);
	}
}

/** Half the height of each container's placeholder box, so it sits on the ground */
static float ContainerHalfHeight(EVectraContainerType Type)
{
	switch (Type)
	{
	case EVectraContainerType::MilitaryCrate: return 27.5f;
	case EVectraContainerType::EliteCrate:    return 30.f;
	case EVectraContainerType::LockedCrate:   return 40.f;
	case EVectraContainerType::AirdropCrate:  return 45.f;
	case EVectraContainerType::Barrel:        return 45.f;
	case EVectraContainerType::FoodCrate:
	case EVectraContainerType::MedCrate:      return 20.f;
	default:                                  return 25.f;
	}
}

float AShooterGameMode::GetRespawnDelay(EVectraContainerType Type, bool bAtOutpost) const
{
	return UVectraRespawnSettings::Get().GetContainerSeconds(Type, bAtOutpost);
}

AVectraLootContainer* AShooterGameMode::SpawnCrateAt(EVectraContainerType Type, const FVector& GroundPoint)
{
	const float HalfHeight = ContainerHalfHeight(Type);
	const FTransform SpawnTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), GroundPoint + FVector(0.f, 0.f, HalfHeight + 1.f));

	AVectraLootContainer* Crate = GetWorld()->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Crate)
	{
		return nullptr;
	}

	Crate->ContainerType = Type;
	Crate->PartlyLootedDespawnSeconds = FMath::Max(UVectraRespawnSettings::Get().PartlyLootedDespawnMinutes, 0.f) * 60.f;
	Crate->FinishSpawning(SpawnTransform);

	if (!IsValid(Crate))
	{
		return nullptr;
	}

	Crate->OnDestroyed.AddDynamic(this, &AShooterGameMode::OnLootCrateDestroyed);
	SpawnedCrates.Add(Crate);
	return Crate;
}

bool AShooterGameMode::SpawnLootCrateNear(EVectraContainerType Type, AVectraPOIMarker* Home, bool bRespawn)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector Centre = Home ? Home->GetActorLocation() : FVector::ZeroVector;
	const float Radius = Home ? Home->GetRadiusCm() * 0.9f : WildCrateRadius;

	for (int32 Attempt = 0; Attempt < 25; ++Attempt)
	{
		// uniform point in a disc
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = Radius * FMath::Sqrt(FMath::FRand());
		const FVector XY = Centre + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);

		FHitResult Hit;
		const FVector Start(XY.X, XY.Y, Centre.Z + 60000.f);
		const FVector End(XY.X, XY.Y, Centre.Z - 60000.f);
		if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility))
		{
			continue;
		}

		// flat enough, above the sea, and not on top of another crate
		if (Hit.ImpactNormal.Z < 0.85f || Hit.ImpactPoint.Z < 150.f || Cast<AVectraLootContainer>(Hit.GetActor()))
		{
			continue;
		}

		bool bTooClose = false;
		for (const TWeakObjectPtr<AVectraLootContainer>& Existing : SpawnedCrates)
		{
			if (Existing.IsValid() && FVector::DistSquared(Existing->GetActorLocation(), Hit.ImpactPoint) < FMath::Square(Home ? 300.f : LootMinSpacing))
			{
				bTooClose = true;
				break;
			}
		}

		if (bTooClose)
		{
			continue;
		}

		// respawns never pop in next to or in view of a player, or inside a base
		if (bRespawn && !VectraRespawn::IsSpotAllowed(World, Hit.ImpactPoint))
		{
			continue;
		}

		if (AVectraLootContainer* Crate = SpawnCrateAt(Type, Hit.ImpactPoint))
		{
			if (bRespawn)
			{
				UE_LOG(LogVectra, Log, TEXT("Respawn: %s crate back at %s, nearest player %.0f m"), Home ? TEXT("outpost") : TEXT("wild"), *Hit.ImpactPoint.ToCompactString(), VectraRespawn::NearestPlayerMeters(World, Hit.ImpactPoint));
			}
			CrateHomes.Add(Crate, Home);
			return true;
		}
	}

	return false;
}

bool AShooterGameMode::SpawnLootCrate(EVectraContainerType Type, bool bRespawn)
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!World || !NavSys)
	{
		return false;
	}

	// search around a random player start
	TArray<AActor*> Starts;
	UGameplayStatics::GetAllActorsOfClass(World, APlayerStart::StaticClass(), Starts);
	const FVector Center = Starts.Num() > 0 ? Starts[FMath::RandRange(0, Starts.Num() - 1)]->GetActorLocation() : FVector::ZeroVector;

	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		FNavLocation NavPoint;
		if (!NavSys->GetRandomReachablePointInRadius(Center, LootSpawnRadius, NavPoint))
		{
			continue;
		}

		// keep crates spread out
		bool bTooClose = false;
		for (const TWeakObjectPtr<AVectraLootContainer>& Existing : SpawnedCrates)
		{
			if (Existing.IsValid() && FVector::DistSquared(Existing->GetActorLocation(), NavPoint.Location) < FMath::Square(LootMinSpacing))
			{
				bTooClose = true;
				break;
			}
		}

		if (bTooClose)
		{
			continue;
		}

		// find the exact ground height under the nav point
		FHitResult Ground;
		const FVector TraceStart = NavPoint.Location + FVector(0.f, 0.f, 150.f);
		const FVector TraceEnd = NavPoint.Location - FVector(0.f, 0.f, 300.f);
		if (!World->LineTraceSingleByChannel(Ground, TraceStart, TraceEnd, ECC_Visibility))
		{
			continue;
		}

		if (bRespawn && !VectraRespawn::IsSpotAllowed(World, Ground.ImpactPoint))
		{
			continue;
		}

		const float HalfHeight = ContainerHalfHeight(Type);
		const FTransform SpawnTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Ground.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 1.f));

		AVectraLootContainer* Crate = World->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Crate)
		{
			continue;
		}

		Crate->ContainerType = Type;
		Crate->PartlyLootedDespawnSeconds = FMath::Max(UVectraRespawnSettings::Get().PartlyLootedDespawnMinutes, 0.f) * 60.f;
		Crate->FinishSpawning(SpawnTransform);

		if (!IsValid(Crate))
		{
			continue;
		}

		Crate->OnDestroyed.AddDynamic(this, &AShooterGameMode::OnLootCrateDestroyed);
		SpawnedCrates.Add(Crate);
		if (bRespawn)
		{
			UE_LOG(LogVectra, Log, TEXT("Respawn: wild crate back at %s, nearest player %.0f m"), *Ground.ImpactPoint.ToCompactString(), VectraRespawn::NearestPlayerMeters(World, Ground.ImpactPoint));
		}
		return true;
	}

	return false;
}

void AShooterGameMode::OnLootCrateDestroyed(AActor* DestroyedActor)
{
	const AVectraLootContainer* Crate = Cast<AVectraLootContainer>(DestroyedActor);
	if (!Crate || !GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	SpawnedCrates.RemoveAll([DestroyedActor](const TWeakObjectPtr<AVectraLootContainer>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == DestroyedActor;
	});

	// respawn the same kind of crate later: at the same outpost, or somewhere else
	const EVectraContainerType Type = Crate->ContainerType;
	TWeakObjectPtr<AVectraPOIMarker> Home;
	const bool bHadHome = CrateHomes.Contains(DestroyedActor);
	if (bHadHome)
	{
		Home = CrateHomes.FindAndRemoveChecked(DestroyedActor);
	}

	// outpost crates use the outpost timer; wild ones (Home == null) the shorter wild timer
	const bool bAtOutpost = bHadHome && Home.IsValid();
	const float Delay = FMath::Max(GetRespawnDelay(Type, bAtOutpost), 0.1f);
	UE_LOG(LogVectra, Log, TEXT("Respawn: %s crate gone at %s, a new one in %.0f s"), bAtOutpost ? TEXT("outpost") : TEXT("wild"), *DestroyedActor->GetActorLocation().ToCompactString(), Delay);

	FTimerHandle RespawnHandle;
	GetWorldTimerManager().SetTimer(RespawnHandle, FTimerDelegate::CreateUObject(this, &AShooterGameMode::RespawnCrate, Type, bHadHome, Home),
		Delay, false);
}

void AShooterGameMode::RespawnCrate(EVectraContainerType Type, bool bHadHome, TWeakObjectPtr<AVectraPOIMarker> Home)
{
	if (!GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	const bool bSpawned = bHadHome ? SpawnLootCrateNear(Type, Home.Get(), true) : SpawnLootCrate(Type, true);
	if (!bSpawned)
	{
		UE_LOG(LogVectra, Log, TEXT("Respawn: no free spot for a crate (players near or watching), retrying"));
		// every spot tried was next to or in view of a player (or the outpost is camped): try again later,
		// so the map's crate count always comes back to what it started with
		FTimerHandle RetryHandle;
		GetWorldTimerManager().SetTimer(RetryHandle, FTimerDelegate::CreateUObject(this, &AShooterGameMode::RespawnCrate, Type, bHadHome, Home),
			FMath::Max(UVectraRespawnSettings::Get().RetrySeconds, 5.f), false);
	}
}

void AShooterGameMode::IncrementTeamScore(uint8 TeamByte)
{
	// retrieve the team score if any
	int32 Score = 0;
	if (int32* FoundScore = TeamScores.Find(TeamByte))
	{
		Score = *FoundScore;
	}

	// increment the score for the given team
	++Score;
	TeamScores.Add(TeamByte, Score);

	// update the UI
	if (ShooterUI)
	{
		ShooterUI->BP_UpdateScore(TeamByte, Score);
	}
}

bool AShooterGameMode::IsWildCrate(const AActor* Crate) const
{
	// wild crates on the big map are kept in CrateHomes with no home; on the old test level they have no entry
	AVectraLootContainer* Container = const_cast<AVectraLootContainer*>(Cast<AVectraLootContainer>(Crate));
	if (!Container || !SpawnedCrates.Contains(TWeakObjectPtr<AVectraLootContainer>(Container)))
	{
		return false;
	}
	const TWeakObjectPtr<AVectraPOIMarker>* Home = CrateHomes.Find(TWeakObjectPtr<AActor>(Container));
	return !Home || !Home->IsValid();
}
