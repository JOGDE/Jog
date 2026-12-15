// Vectra - this player's local profile: wallet, owned skins, equipped skins, name and settings

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Cosmetics/VectraSkinTypes.h"
#include "VectraProfileSave.generated.h"

/** A server this player has joined (the browser's "played before" tab) */
USTRUCT()
struct FVectraPlayedServer
{
	GENERATED_BODY()

	/** What we connect to, e.g. 192.168.1.20:7777 */
	UPROPERTY()
	FString Address;

	/** Its name when we last joined (empty for a direct connect we never saw listed) */
	UPROPERTY()
	FString Name;

	/** UTC unix time we last joined */
	UPROPERTY()
	int64 LastJoinedUnix = 0;
};

/**
 *  Saved on the player's own PC (slot "VectraProfile"). Cosmetics are permanent, so this is never wiped.
 *
 *  STUB: a local file is easy to edit, so ownership and currency here are only good for testing.
 *  When there is an online backend (Steam inventory, EOS, our own account server) the wallet and
 *  owned skins move there and this keeps only settings and a cache.
 */
UCLASS()
class VECTRA_API UVectraProfileSave : public USaveGame
{
	GENERATED_BODY()

public:

	/** Bumped when the layout changes */
	UPROPERTY()
	int32 Version = 1;

	/** Currency id -> amount. Only "Coins" so far; a premium currency can be added without breaking old saves */
	UPROPERTY()
	TMap<FName, int32> Wallet;

	/** Skins bought (defaults are always owned and not listed) */
	UPROPERTY()
	TArray<FName> OwnedSkins;

	/** What each character wears */
	UPROPERTY()
	TArray<FVectraEquippedSkin> Equipped;

	/** Name shown to others in game (empty = the computer's name) */
	UPROPERTY()
	FString PlayerName;

	/** Mouse look multiplier */
	UPROPERTY()
	float MouseSensitivity = 1.f;

	/** Seconds played in a game world that haven't been paid out yet */
	UPROPERTY()
	float UnpaidPlaySeconds = 0.f;

	/** Wipes already paid the wipe bonus ("server address|wipe number") */
	UPROPERTY()
	TArray<FString> PaidWipes;

	/** The wipe being played now and how long we've played in it */
	UPROPERTY()
	FString CurrentWipeKey;

	UPROPERTY()
	float CurrentWipeSeconds = 0.f;

	/** Old list of addresses (version 1); moved into PlayedServers on load */
	UPROPERTY()
	TArray<FString> RecentServers;

	/** Servers joined, newest first */
	UPROPERTY()
	TArray<FVectraPlayedServer> PlayedServers;
};
