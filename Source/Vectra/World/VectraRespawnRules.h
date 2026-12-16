// Vectra - respawn timers for loot containers and farmables, and where things may (re)appear

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "VectraRespawnRules.generated.h"

enum class EVectraContainerType : uint8;

/**
 *  Every respawn timer in one place, read from DefaultGame.ini [/Script/Vectra.VectraRespawnSettings].
 *  Minutes everywhere. Event loot (cargo airship, airdrops) is not covered: it only comes from events.
 */
UCLASS(config=Game, defaultconfig)
class VECTRA_API UVectraRespawnSettings : public UObject
{
	GENERATED_BODY()

public:

	// ----- loot containers: minutes after one is emptied/broken before a new one appears -----

	/** Crates and barrels out in the wild (roadsides, forests) */
	UPROPERTY(Config) float WildCrateMinutes = 10.f;

	/** Plain crates, barrels, food and medical crates at outposts */
	UPROPERTY(Config) float OutpostCrateMinutes = 15.f;

	/** Industrial crates (uncommon tier) */
	UPROPERTY(Config) float IndustrialCrateMinutes = 15.f;

	/** Military crates (rare tier) */
	UPROPERTY(Config) float MilitaryCrateMinutes = 20.f;

	/** Vault crates (elite tier) */
	UPROPERTY(Config) float EliteCrateMinutes = 30.f;

	/** Crates inside chip-locked vaults */
	UPROPERTY(Config) float VaultCrateMinutes = 15.f;

	/** A crate someone took items from but left half full disappears this long after the first item was taken
	 *  (so leftovers don't block a fresh roll forever). 0 = never */
	UPROPERTY(Config) float PartlyLootedDespawnMinutes = 5.f;

	// ----- farmables: ore nodes, trees, cactus, hemp, berry bushes -----

	/** A used-up node regrows after a random time between these */
	UPROPERTY(Config) float NodeRespawnMinMinutes = 10.f;
	UPROPERTY(Config) float NodeRespawnMaxMinutes = 20.f;

	/** Regrown nodes try to come back within this distance of the old one (same biome), so a farmed hill fills up again */
	UPROPERTY(Config) float NodeRegrowRadiusMeters = 250.f;

	/** Chance a regrown node uses the nearby spot rather than anywhere in its biome */
	UPROPERTY(Config) float NodeRegrowNearbyChance = 0.7f;

	// ----- where respawns may appear -----

	/** +/- this fraction on every timer, so a whole outpost doesn't pop back in the same second */
	UPROPERTY(Config) float TimerJitter = 0.15f;

	/** Nothing respawns closer than this to a player */
	UPROPERTY(Config) float PlayerClearanceMeters = 30.f;

	/** Nothing respawns where a player within this distance is looking at it */
	UPROPERTY(Config) float PlayerViewMeters = 150.f;

	/** Nothing respawns this close to a building piece or placed deployable (no crates or ore inside bases) */
	UPROPERTY(Config) float BaseClearanceMeters = 8.f;

	/** When every spot is blocked (players around), try again after this many seconds */
	UPROPERTY(Config) float RetrySeconds = 60.f;

	static const UVectraRespawnSettings& Get() { return *GetDefault<UVectraRespawnSettings>(); }

	/** Seconds before an emptied container of this type comes back. bAtOutpost = it belongs to a POI */
	float GetContainerSeconds(EVectraContainerType Type, bool bAtOutpost) const;

	/** Seconds before a used-up node regrows (random in the min..max range) */
	float GetNodeSeconds() const;

	/** Applies TimerJitter to a time in seconds */
	float Jitter(float Seconds) const;
};

namespace VectraRespawn
{
	/** True when a respawn may appear at this ground point: no player close or watching, not inside a base */
	VECTRA_API bool IsSpotAllowed(const UWorld* World, const FVector& Point, const AActor* Ignore = nullptr);

	/** Metres from this point to the nearest player (for the respawn log). A huge number when nobody is on */
	VECTRA_API float NearestPlayerMeters(const UWorld* World, const FVector& Point);
}
