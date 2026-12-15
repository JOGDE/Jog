// Vectra - saves the world (bases, boxes, bags, players, teams) and runs the weekly wipe

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VectraSaveSubsystem.generated.h"

class UVectraWorldSave;
class AShooterCharacter;
struct FVectraSavedPlayer;

/**
 *  Server only. Loads the save when the world starts, autosaves every few minutes and when the
 *  server stops, and keeps players' bodies (position, health, items) for when they reconnect.
 *
 *  Weekly wipe: when the wipe time passes the save is cleared and the server loads the next map
 *  in WipeMaps (each one can have its own biome layout), or reloads the current map.
 *  Blueprints are separate (monthly, UVectraBlueprintSave). Settings live in DefaultGame.ini under
 *  [/Script/Vectra.VectraSaveSubsystem].
 */
UCLASS(config=Game)
class VECTRA_API UVectraSaveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Seconds between autosaves */
	UPROPERTY(Config)
	float AutosaveInterval = 300.f;

	/** Day the wipe happens: 0 Monday ... 3 Thursday ... 6 Sunday (UTC) */
	UPROPERTY(Config)
	int32 WipeDayOfWeek = 3;

	/** Hour of the wipe (UTC). 19 = 1 PM in Chicago (winter) */
	UPROPERTY(Config)
	int32 WipeHourUtc = 19;

	/** A brand new world shorter than this skips to the following week */
	UPROPERTY(Config)
	float MinWipeHours = 72.f;

	/** Maps to rotate through, one per wipe (e.g. /Game/Maps/Lvl_Vectra_W1). Empty = reload the same map */
	UPROPERTY(Config)
	TArray<FString> WipeMaps;

	/** Set false to stop saving in the editor (PIE) */
	UPROPERTY(Config)
	bool bSaveInEditor = true;

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Not on the main menu map: nothing to save or wipe there */
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Server: puts a reconnecting player back where they logged off. True if there was a record */
	bool RestorePlayer(AShooterCharacter* Character);

	/** Server: a player died, their saved body is gone */
	void ForgetPlayer(const FString& PlayerId);

	/** Server: remember this player's body (logging off) */
	void CapturePlayer(const AShooterCharacter* Character);

	/** Server: write the save now */
	void SaveNow(bool bAsync = false);

	/** Server: wipe now (dev command, and the weekly timer) */
	void WipeNow();

	/** Next wipe time after From (UTC unix) */
	int64 ComputeNextWipe(int64 FromUnix) const;

protected:

	bool IsServerWorld() const;

	/** The map a wipe plays on (empty = no rotation set up) */
	FString GetWipeMap(int32 Wipe) const;
	bool CanWriteSave() const;
	FString GetSlotName() const;
	void EnsureLoaded();
	void SpawnSavedWorld();

	/** Logged-off players lie asleep where they left (after a server restart too) */
	void SpawnSleepers();

	/** Puts a saved player's position, health, survival and items on a body */
	void ApplyPlayerRecord(AShooterCharacter* Character, const FVectraSavedPlayer& Record);
	void CaptureWorld();
	void CheckWipe();
	void TravelAfterWipe();
	void OnWorldTearDown(UWorld* World);
	static void FillPlayer(const AShooterCharacter* Character, FVectraSavedPlayer& Out);

	UPROPERTY(Transient)
	TObjectPtr<UVectraWorldSave> Data;

	bool bLoaded = false;
	bool bWorldSpawned = false;
	bool bWiping = false;

	FTimerHandle AutosaveTimer;
	FTimerHandle WipeCheckTimer;
	FTimerHandle WipeTravelTimer;
	FDelegateHandle TearDownHandle;
};
