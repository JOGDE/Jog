// Vectra - the local player's profile: skin shop wallet, owned / equipped skins, name, mouse

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Cosmetics/VectraSkinTypes.h"
#include "Menu/VectraProfileSave.h"
#include "VectraProfileSubsystem.generated.h"


/**
 *  Lives as long as the game runs (menu and in game). Loads the profile save on start and writes it
 *  after every change. The shop buys and equips through here; the character asks it which skins to wear.
 *
 *  Coins (Jonah, 2026-12-15: one currency, earned by playing): a starting balance, CoinsPerPayout for
 *  every PayoutMinutes spent playing on a server, and WipeBonusCoins once per wipe after playing
 *  WipeBonusMinutes in it. Dev console: VectraGiveCoins 1000.
 *
 *  Settings in DefaultGame.ini under [/Script/Vectra.VectraProfileSubsystem].
 */
UCLASS(config=Game)
class VECTRA_API UVectraProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	static const FName CoinsId;

	/** Display name of the shop currency */
	UPROPERTY(Config)
	FString CurrencyName = TEXT("Coins");

	/** New profiles start with this many coins */
	UPROPERTY(Config)
	int32 StartingCoins = 1000;

	/** Coins earned for every PayoutMinutes played on a server */
	UPROPERTY(Config)
	int32 CoinsPerPayout = 25;

	UPROPERTY(Config)
	float PayoutMinutes = 10.f;

	/** Bonus once per wipe, after playing this long in it */
	UPROPERTY(Config)
	int32 WipeBonusCoins = 150;

	UPROPERTY(Config)
	float WipeBonusMinutes = 60.f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UVectraProfileSubsystem* Get(const UObject* WorldContext);

	// ---------- wallet and skins ----------

	int32 GetCoins() const;
	bool OwnsSkin(FName SkinId) const;

	/** Spends coins and adds the skin. False with a reason if it can't */
	bool BuySkin(FName SkinId, FText& OutReason);

	/** Wears an owned skin on its character */
	bool EquipSkin(FName SkinId);

	/** The skin a character wears (its default if none picked) */
	FName GetEquippedSkin(uint8 Hero) const;

	/** One entry per character, for sending to the server */
	TArray<FVectraEquippedSkin> GetEquippedList() const;

	/** Dev / reward: add (or take with a negative amount) coins */
	void AddCoins(int32 Amount);

	// ---------- name and settings ----------

	FString GetPlayerName() const;
	void SetPlayerName(const FString& Name);

	float GetMouseSensitivity() const;
	void SetMouseSensitivity(float Value);

	/** Servers this player has joined, newest first */
	const TArray<FVectraPlayedServer>& GetPlayedServers() const;
	bool HasPlayedOn(const FString& Address) const;

	/** Remember a server we're joining (Name may be empty: keeps the one we had) */
	void AddPlayedServer(const FString& Address, const FString& Name);

	/** Fires after any change (shop refresh, character reapplies skin) */
	FSimpleMulticastDelegate OnProfileChanged;

	void Save();

protected:

	void Load();

	/** Pays coins for time spent playing on a server */
	bool TickPlaytime(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UVectraProfileSave> Profile;

	FTSTicker::FDelegateHandle PlaytimeTicker;
};
