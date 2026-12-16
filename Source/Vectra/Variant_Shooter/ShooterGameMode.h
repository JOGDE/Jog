// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShooterGameMode.generated.h"

class UShooterUI;
class AVectraLootContainer;
class AVectraPOIMarker;
class AVectraEventManager;
enum class EVectraContainerType : uint8;
class APlayerController;

/** A joining player's Steam party, read from their login options */
struct FVectraPendingParty
{
	TWeakObjectPtr<APlayerController> Player;
	FString PartyId;
	bool bLeader = false;
};

/**
 *  Simple GameMode for a first person shooter game
 *  Manages game UI
 *  Keeps track of team scores
 */
UCLASS(abstract)
class VECTRA_API AShooterGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
protected:

	/** Type of UI widget to spawn */
	UPROPERTY(EditAnywhere, Category="Shooter")
	TSubclassOf<UShooterUI> ShooterUIClass;

	/** The template's team score counter (off: it covers the compass) */
	UPROPERTY(EditAnywhere, Category="Shooter")
	bool bShowTemplateScore = false;

	/** Pointer to the UI widget */
	TObjectPtr<UShooterUI> ShooterUI;

	/** Map of scores by team ID */
	TMap<uint8, int32> TeamScores;

	// ---------- Vectra: loot crate spawning ----------

	/** How many regular crates to keep on the map */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=0, ClampMax=200))
	int32 LootCrateCount = 14;

	/** How many military crates to keep on the map */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=0, ClampMax=200))
	int32 MilitaryCrateCount = 4;

	// respawn timers live in DefaultGame.ini [/Script/Vectra.VectraRespawnSettings] (World/VectraRespawnRules.h)

	/** Crates spawn on the navmesh within this distance of the player starts */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=500, Units="cm"))
	float LootSpawnRadius = 5000.f;

	/** Crates won't spawn closer than this to each other */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=0, Units="cm"))
	float LootMinSpacing = 500.f;

	/** On maps with outposts: crates scattered in the open (roadsides, forests) on top of the outpost loot */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=0, ClampMax=500))
	int32 WildCrateCount = 30;

	/** On maps with outposts: barrels scattered in the open on top of the outpost barrels */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=0, ClampMax=1000))
	int32 WildBarrelCount = 80;

	/** On maps with outposts: how far from the map centre wild crates can appear */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta=(ClampMin=500, Units="cm"))
	float WildCrateRadius = 130000.f;

	/** Crates currently on the map */
	TArray<TWeakObjectPtr<AVectraLootContainer>> SpawnedCrates;

	/** Which outpost each crate belongs to (so it respawns at the same outpost) */
	TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<AVectraPOIMarker>> CrateHomes;

	/** Outposts on this map (empty on the old test level) */
	TArray<TWeakObjectPtr<AVectraPOIMarker>> POIs;

	/** Spawns one crate of the given type at a random spot. Returns true on success.
	 *  bRespawn: keep away from players and bases (VectraRespawn::IsSpotAllowed) */
	bool SpawnLootCrate(EVectraContainerType Type, bool bRespawn = false);

	/** Spawns one crate around an outpost, or anywhere in the wild when Home is null */
	bool SpawnLootCrateNear(EVectraContainerType Type, AVectraPOIMarker* Home, bool bRespawn = false);

	/** Timer callback: brings a looted crate back, or tries again later if players are in the way */
	void RespawnCrate(EVectraContainerType Type, bool bHadHome, TWeakObjectPtr<AVectraPOIMarker> Home);

	/** Spawns a crate of the given type at a ground point */
	AVectraLootContainer* SpawnCrateAt(EVectraContainerType Type, const FVector& GroundPoint);

	/** Respawn delay for a container type (better loot takes longer to come back) */
	float GetRespawnDelay(EVectraContainerType Type, bool bAtOutpost) const;

	/** Server events (cargo airship...). Spawned at BeginPlay */
	UPROPERTY(EditAnywhere, Category="Vectra|Events")
	TSubclassOf<AVectraEventManager> EventManagerClass;

	UPROPERTY(Transient)
	TObjectPtr<AVectraEventManager> EventManager;

	/** Spawns the starting set of crates */
	void SpawnInitialLoot();

	UFUNCTION()
	void OnLootCrateDestroyed(AActor* DestroyedActor);

	FTimerHandle InitialLootTimer;

	// ---------- Vectra: Steam parties become teams ----------

	/** Party id (and leader flag) from each joining player's login options, until PostLogin uses it */
	TArray<FVectraPendingParty> PendingParties;

	/** Hands pending parties to the world state (it may not exist yet while a listen server loads) */
	void ProcessPendingParties();

	FTimerHandle PartyTimer;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

public:

	/** Reads ?Party=<id> (?PartyLead=1) that the menu adds when a Steam party joins */
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;

	/** Puts the new player on their party's team */
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** A player who logged off alive wakes up in their sleeping body instead of spawning a new one */
	virtual void RestartPlayer(AController* NewPlayer) override;

	/** Increases the score for the given team */
	void IncrementTeamScore(uint8 TeamByte);

	/** True for a crate this mode spawned out in the wild (not at an outpost). Used by the respawn test command */
	bool IsWildCrate(const AActor* Crate) const
	{
		// wild crates on the big map are kept in CrateHomes with no home; on the old test level they have no entry
		if (!SpawnedCrates.Contains(TWeakObjectPtr<AVectraLootContainer>(const_cast<AVectraLootContainer*>(Cast<AVectraLootContainer>(Crate)))))
		{
			return false;
		}
		const TWeakObjectPtr<AVectraPOIMarker>* Home = CrateHomes.Find(TWeakObjectPtr<AActor>(const_cast<AActor*>(Crate)));
		return !Home || !Home->IsValid();
	}
};
