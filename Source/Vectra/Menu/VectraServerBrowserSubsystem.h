// Vectra - server browser: find servers, join, host, and advertise the server we're running

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/EngineTypes.h"
#include "VectraServerBrowserSubsystem.generated.h"

class FOnlineSessionSearch;
class FOnlineSessionSearchResult;
class FOnlineSessionSettings;
class UNetDriver;

/** One row in the server browser */
struct FVectraServerEntry
{
	FString Name;
	FString Map;
	int32 Players = 0;
	int32 MaxPlayers = 0;
	int32 PingMs = 0;
	int32 WipeNumber = 0;
	/** Unix time of the next wipe (0 = unknown) */
	int64 WipeEndUnix = 0;
	/** Unix time the current wipe started (0 = unknown) */
	int64 WipeStartUnix = 0;
	/** Where to connect (resolved from the listing; matches the "played before" history) */
	FString Address;
	bool bLan = false;
	/** Index into the last search's results */
	int32 ResultIndex = INDEX_NONE;
};

enum class EVectraBrowserState : uint8
{
	Idle,
	Searching,
	Joining,
	Hosting
};

/**
 *  Uses Unreal's online subsystem (sessions), so the backend is a config switch, not new code:
 *  - in the game: Steam. Internet servers come from Steam's server list; dedicated servers and
 *    players hosting register there (see [OnlineSubsystemSteam] in DefaultEngine.ini)
 *  - in the editor (Steam switches itself off there) or with -nosteam: the Null subsystem, which finds
 *    servers on the local network (LAN), plus direct connect by IP
 *  A list from our own master server could be added as a second source in FindServers.
 *
 *  Parties (UVectraPartySubsystem) hook in here: every join carries the party id, and the party
 *  leader's joins are passed on so the party follows.
 *
 *  Servers (dedicated or a player hosting) advertise themselves from AShooterGameMode::BeginPlay and
 *  refresh their player count and wipe timer every RefreshSeconds.
 *
 *  Settings in DefaultGame.ini under [/Script/Vectra.VectraServerBrowserSubsystem].
 */
UCLASS(config=Game)
class VECTRA_API UVectraServerBrowserSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Name a dedicated server shows in the browser (command line -ServerName="..." wins) */
	UPROPERTY(Config)
	FString ServerName = TEXT("Vectra Server");

	/** The map a player-hosted game opens (the save system moves it to the right wipe map) */
	UPROPERTY(Config)
	FString HostMap = TEXT("/Game/Vectra/Maps/Lvl_Vectra");

	/** True = never search the internet, even with Steam running */
	UPROPERTY(Config)
	bool bLanOnly = false;

	/** Servers update their player count and wipe timer this often */
	UPROPERTY(Config)
	float RefreshSeconds = 15.f;

	/** Most results one search returns */
	UPROPERTY(Config)
	int32 MaxSearchResults = 200;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UVectraServerBrowserSubsystem* Get(const UObject* WorldContext);

	// ---------- client: browsing ----------

	/** Starts a search. bLan = local network. Results arrive in GetServers when OnServersUpdated fires */
	void FindServers(bool bLan);

	const TArray<FVectraServerEntry>& GetServers() const { return Servers; }

	/** Joins a server from the last search */
	void JoinServer(int32 ResultIndex);

	/** Connects straight to an address, e.g. 192.168.1.20 or 203.0.113.5:7777 */
	void DirectConnect(const FString& Address, const FString& Name = FString());

	/** Starts a game on this PC that others can join */
	void HostGame(const FString& Name, int32 MaxPlayers, bool bLan);

	/** Leaves any session (entering the main menu) */
	void LeaveSession();

	EVectraBrowserState GetState() const { return State; }

	/** True when an internet backend (Steam) is running; false = LAN only (editor, -nosteam) */
	bool UsesOnlineBackend() const;

	/** The server we're connected to or connecting to (empty in the menu) */
	const FString& GetCurrentServerAddress() const { return CurrentServerAddress; }
	const FString& GetCurrentServerName() const { return CurrentServerName; }

	/** "Searching...", "Join failed: ..." etc. for the menu; empty when there's nothing to say */
	const FString& GetStatus() const { return Status; }

	/** Last disconnect / travel error (shown once when the menu opens) */
	FString TakeLastError();

	FSimpleMulticastDelegate OnServersUpdated;

	// ---------- server: advertising ----------

	/** Server: create or refresh this server's listing (called when a game map starts) */
	void AdvertiseServer(UWorld* World);

protected:

	IOnlineSessionPtr GetSessions() const;

	/** The ?Name=... options we add to every join */
	FString GetLoginOptions() const;

	void OnFindComplete(bool bSuccess);
	void OnJoinComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void OnCreateComplete(FName SessionName, bool bSuccess);

	/** Destroys our session (if any), then runs Then */
	void DestroySessionThen(TFunction<void()> Then);

	/** Fills the advertised settings from the running world */
	void FillServerSettings(FOnlineSessionSettings& Settings, UWorld* World) const;

	/** Server: timer, keeps the listing's player count / wipe current */
	void RefreshListing();

	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& Error);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);

	TSharedPtr<FOnlineSessionSearch> Search;
	TArray<FVectraServerEntry> Servers;

	EVectraBrowserState State = EVectraBrowserState::Idle;
	FString Status;
	FString LastError;

	/** Name of the server being joined from the list, for the history */
	FString PendingJoinName;

	/** Set by HostGame for the listen server that starts next */
	FString PendingHostName;
	int32 PendingHostMaxPlayers = 0;
	bool bPendingHostLan = true;

	FString CurrentServerAddress;
	FString CurrentServerName;

	TWeakObjectPtr<UWorld> AdvertisedWorld;
	FTimerHandle RefreshTimer;

	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle CreateHandle;
	FDelegateHandle DestroyHandle;
	FDelegateHandle NetFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
