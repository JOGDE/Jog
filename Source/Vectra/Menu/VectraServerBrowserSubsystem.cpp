// Vectra - server browser: find servers, join, host, and advertise the server we're running

#include "Menu/VectraServerBrowserSubsystem.h"
#include "Menu/VectraProfileSubsystem.h"
#include "Menu/VectraPartySubsystem.h"
#include "World/VectraWorldState.h"
#include "Vectra.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "Misc/PackageName.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace VectraBrowser
{
	// what a server puts in its listing besides the map
	static const FName KeyName(TEXT("VECTRA_NAME"));
	static const FName KeyPlayers(TEXT("VECTRA_PLAYERS"));
	static const FName KeyWipe(TEXT("VECTRA_WIPE"));
	static const FName KeyWipeEnd(TEXT("VECTRA_WIPEEND"));
	static const FName KeyWipeStart(TEXT("VECTRA_WIPESTART"));
	static const FName KeyGame(TEXT("VECTRA_GAME"));

	/** Only list Vectra servers (other games on the LAN use the same subsystem) */
	static const FString GameTag(TEXT("Vectra"));
}

UVectraServerBrowserSubsystem* UVectraServerBrowserSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVectraServerBrowserSubsystem>() : nullptr;
}

void UVectraServerBrowserSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (GEngine)
	{
		NetFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UVectraServerBrowserSubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UVectraServerBrowserSubsystem::HandleTravelFailure);
	}

	// -ServerName="My server" on a dedicated server's command line
	FString FromCommandLine;
	if (FParse::Value(FCommandLine::Get(), TEXT("ServerName="), FromCommandLine) && !FromCommandLine.IsEmpty())
	{
		ServerName = FromCommandLine;
	}
}

void UVectraServerBrowserSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
	}
	Super::Deinitialize();
}

IOnlineSessionPtr UVectraServerBrowserSubsystem::GetSessions() const
{
	return Online::GetSessionInterface(GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
}

bool UVectraServerBrowserSubsystem::UsesOnlineBackend() const
{
	if (bLanOnly)
	{
		return false;
	}
	const IOnlineSubsystem* OSS = Online::GetSubsystem(GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	return OSS && OSS->GetSubsystemName() != NULL_SUBSYSTEM;
}

FString UVectraServerBrowserSubsystem::GetLoginOptions() const
{
	FString Options;
	if (const UVectraProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<UVectraProfileSubsystem>())
	{
		// travel URLs can't carry spaces or separators
		FString Name = Profile->GetPlayerName();
		Name.ReplaceCharInline(TEXT(' '), TEXT('_'));
		Name.ReplaceCharInline(TEXT('?'), TEXT('_'));
		Name.ReplaceCharInline(TEXT('='), TEXT('_'));
		Name.ReplaceCharInline(TEXT('#'), TEXT('_'));
		if (!Name.IsEmpty())
		{
			Options = FString::Printf(TEXT("?Name=%s"), *Name.Left(20));
		}
	}

	// the server puts a party on one team
	if (const UVectraPartySubsystem* Party = GetGameInstance()->GetSubsystem<UVectraPartySubsystem>())
	{
		Options += Party->GetLoginOptions();
	}
	return Options;
}

FString UVectraServerBrowserSubsystem::TakeLastError()
{
	FString Out = MoveTemp(LastError);
	LastError.Reset();
	return Out;
}

// =====================================================================================
//  Browsing
// =====================================================================================

void UVectraServerBrowserSubsystem::FindServers(bool bLan)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		Status = TEXT("No online subsystem: can't search. Use direct connect.");
		OnServersUpdated.Broadcast();
		return;
	}
	if (State == EVectraBrowserState::Searching)
	{
		return;
	}

	if (!bLan && !UsesOnlineBackend())
	{
		bLan = true;
		Status = TEXT("Searching your local network... (Steam isn't running: editor, -nosteam or Steam closed)");
	}
	else
	{
		Status = bLan ? TEXT("Searching your network...") : TEXT("Searching...");
	}

	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = bLan;
	Search->MaxSearchResults = MaxSearchResults;
	Search->PingBucketSize = 50;

	Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &UVectraServerBrowserSubsystem::OnFindComplete));

	State = EVectraBrowserState::Searching;
	Servers.Reset();
	OnServersUpdated.Broadcast();

	if (!Sessions->FindSessions(0, Search.ToSharedRef()))
	{
		OnFindComplete(false);
	}
}

void UVectraServerBrowserSubsystem::OnFindComplete(bool bSuccess)
{
	using namespace VectraBrowser;

	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	State = EVectraBrowserState::Idle;
	Servers.Reset();

	if (Search.IsValid())
	{
		for (int32 i = 0; i < Search->SearchResults.Num(); ++i)
		{
			const FOnlineSessionSearchResult& Result = Search->SearchResults[i];
			const FOnlineSessionSettings& Settings = Result.Session.SessionSettings;

			FString Game;
			Settings.Get(KeyGame, Game);
			if (Game != GameTag)
			{
				continue;
			}

			FVectraServerEntry Entry;
			Entry.ResultIndex = i;
			Settings.Get(KeyName, Entry.Name);
			if (Entry.Name.IsEmpty())
			{
				Entry.Name = Result.Session.OwningUserName;
			}
			Settings.Get(SETTING_MAPNAME, Entry.Map);
			Entry.MaxPlayers = Settings.NumPublicConnections;
			if (!Settings.Get(KeyPlayers, Entry.Players))
			{
				Entry.Players = Settings.NumPublicConnections - Result.Session.NumOpenPublicConnections;
			}
			Settings.Get(KeyWipe, Entry.WipeNumber);
			// session settings only take uint64, not int64
			uint64 WipeEnd = 0;
			Settings.Get(KeyWipeEnd, WipeEnd);
			Entry.WipeEndUnix = static_cast<int64>(WipeEnd);
			uint64 WipeStart = 0;
			Settings.Get(KeyWipeStart, WipeStart);
			Entry.WipeStartUnix = static_cast<int64>(WipeStart);
			if (IOnlineSessionPtr Sessions = GetSessions())
			{
				Sessions->GetResolvedConnectString(Result, NAME_GamePort, Entry.Address);
			}
			Entry.PingMs = Result.PingInMs;
			Entry.bLan = Settings.bIsLANMatch;
			Servers.Add(Entry);
		}
	}

	Servers.Sort([](const FVectraServerEntry& A, const FVectraServerEntry& B) { return A.Players > B.Players; });

	if (!bSuccess)
	{
		Status = TEXT("Search failed. Try again, or use direct connect.");
	}
	else if (Servers.Num() == 0)
	{
		Status = TEXT("No servers found. Host one, or use direct connect.");
	}
	else
	{
		Status = FString::Printf(TEXT("%d server%s found"), Servers.Num(), Servers.Num() == 1 ? TEXT("") : TEXT("s"));
	}
	OnServersUpdated.Broadcast();
}

void UVectraServerBrowserSubsystem::JoinServer(int32 ResultIndex)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid() || !Search.IsValid() || !Search->SearchResults.IsValidIndex(ResultIndex) || State == EVectraBrowserState::Joining)
	{
		return;
	}

	State = EVectraBrowserState::Joining;
	Status = TEXT("Joining...");
	OnServersUpdated.Broadcast();

	const FOnlineSessionSearchResult Result = Search->SearchResults[ResultIndex];
	const FVectraServerEntry* Listed = Servers.FindByPredicate([ResultIndex](const FVectraServerEntry& E) { return E.ResultIndex == ResultIndex; });
	PendingJoinName = Listed ? Listed->Name : FString();
	DestroySessionThen([this, Result]()
	{
		IOnlineSessionPtr Sessions = GetSessions();
		if (!Sessions.IsValid())
		{
			return;
		}
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &UVectraServerBrowserSubsystem::OnJoinComplete));
		if (!Sessions->JoinSession(0, NAME_GameSession, Result))
		{
			OnJoinComplete(NAME_GameSession, EOnJoinSessionCompleteResult::UnknownError);
		}
	});
}

void UVectraServerBrowserSubsystem::OnJoinComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (Sessions.IsValid())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
	}

	FString Address;
	if (Result != EOnJoinSessionCompleteResult::Success || !Sessions.IsValid() || !Sessions->GetResolvedConnectString(SessionName, Address))
	{
		State = EVectraBrowserState::Idle;
		switch (Result)
		{
		case EOnJoinSessionCompleteResult::SessionIsFull:       Status = TEXT("Join failed: the server is full."); break;
		case EOnJoinSessionCompleteResult::SessionDoesNotExist: Status = TEXT("Join failed: the server is gone. Refresh the list."); break;
		default:                                                Status = TEXT("Join failed. Refresh and try again."); break;
		}
		OnServersUpdated.Broadcast();
		return;
	}

	DirectConnect(Address, PendingJoinName);
}

void UVectraServerBrowserSubsystem::DirectConnect(const FString& InAddress, const FString& Name)
{
	const FString Address = InAddress.TrimStartAndEnd();
	UWorld* World = GetGameInstance()->GetWorld();
	APlayerController* PC = World ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	if (Address.IsEmpty() || !PC)
	{
		Status = TEXT("Type an address first, e.g. 192.168.1.20:7777");
		OnServersUpdated.Broadcast();
		return;
	}

	if (UVectraProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<UVectraProfileSubsystem>())
	{
		Profile->AddPlayedServer(Address, Name);
	}

	CurrentServerAddress = Address;
	CurrentServerName = Name;

	// party leader: the party follows us there
	if (UVectraPartySubsystem* Party = GetGameInstance()->GetSubsystem<UVectraPartySubsystem>())
	{
		Party->NotifyJoiningServer(Address, Name);
	}

	State = EVectraBrowserState::Joining;
	Status = FString::Printf(TEXT("Connecting to %s..."), *Address);
	OnServersUpdated.Broadcast();

	UE_LOG(LogVectra, Log, TEXT("Server browser: connecting to %s"), *Address);
	PC->ClientTravel(Address + GetLoginOptions(), TRAVEL_Absolute);
}

void UVectraServerBrowserSubsystem::HostGame(const FString& Name, int32 MaxPlayers, bool bLan)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World)
	{
		return;
	}

	PendingHostName = Name.TrimStartAndEnd().IsEmpty() ? FString::Printf(TEXT("%s's game"), *GetGameInstance()->GetSubsystem<UVectraProfileSubsystem>()->GetPlayerName()) : Name.TrimStartAndEnd();
	PendingHostMaxPlayers = FMath::Clamp(MaxPlayers, 1, 300);
	bPendingHostLan = bLan || !UsesOnlineBackend();

	State = EVectraBrowserState::Hosting;
	Status = TEXT("Starting your server...");
	OnServersUpdated.Broadcast();

	DestroySessionThen([this]()
	{
		if (UWorld* W = GetGameInstance()->GetWorld())
		{
			UGameplayStatics::OpenLevel(W, FName(*HostMap), true, TEXT("listen") + GetLoginOptions());
		}
	});
}

void UVectraServerBrowserSubsystem::LeaveSession()
{
	State = EVectraBrowserState::Idle;
	Status.Reset();
	CurrentServerAddress.Reset();
	CurrentServerName.Reset();

	// party leader back in the menu: the party waits (nobody gets pulled out of their game)
	if (UVectraPartySubsystem* Party = GetGameInstance()->GetSubsystem<UVectraPartySubsystem>())
	{
		Party->NotifyInMenu();
	}
	AdvertisedWorld.Reset();
	GetGameInstance()->GetTimerManager().ClearTimer(RefreshTimer);
	DestroySessionThen(nullptr);
}

void UVectraServerBrowserSubsystem::DestroySessionThen(TFunction<void()> Then)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		if (Then)
		{
			Then();
		}
		return;
	}

	Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
	DestroyHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateWeakLambda(this, [this, Then](FName, bool)
	{
		if (IOnlineSessionPtr S = GetSessions())
		{
			S->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
		}
		if (Then)
		{
			Then();
		}
	}));

	if (!Sessions->DestroySession(NAME_GameSession))
	{
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
		if (Then)
		{
			Then();
		}
	}
}

// =====================================================================================
//  Advertising (server side)
// =====================================================================================

void UVectraServerBrowserSubsystem::FillServerSettings(FOnlineSessionSettings& Settings, UWorld* World) const
{
	using namespace VectraBrowser;

	const bool bDedicated = World->GetNetMode() == NM_DedicatedServer;
	const AGameModeBase* GameMode = World->GetAuthGameMode();

	int32 MaxPlayers = PendingHostMaxPlayers;
	if (bDedicated || MaxPlayers <= 0)
	{
		MaxPlayers = (GameMode && GameMode->GameSession) ? GameMode->GameSession->MaxPlayers : 300;
	}

	Settings.NumPublicConnections = FMath::Max(1, MaxPlayers);
	Settings.NumPrivateConnections = 0;
	Settings.bIsLANMatch = bDedicated ? !UsesOnlineBackend() : (bPendingHostLan || !UsesOnlineBackend());
	Settings.bIsDedicated = bDedicated;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowInvites = true;
	Settings.bUsesPresence = false;
	Settings.bAllowJoinViaPresence = false;
	Settings.bUseLobbiesIfAvailable = false;

	const FString Name = (bDedicated || PendingHostName.IsEmpty()) ? ServerName : PendingHostName;
	const FString Map = FPackageName::GetShortName(UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()));
	const int32 Players = World->GetGameState() ? World->GetGameState()->PlayerArray.Num() : 0;

	Settings.Set(KeyGame, GameTag, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(KeyName, Name, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(SETTING_MAPNAME, Map, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(KeyPlayers, Players, EOnlineDataAdvertisementType::ViaOnlineService);

	if (const AVectraWorldState* WorldState = AVectraWorldState::Get(World))
	{
		Settings.Set(KeyWipe, WorldState->WipeNumber, EOnlineDataAdvertisementType::ViaOnlineService);
		Settings.Set(KeyWipeEnd, static_cast<uint64>(FMath::Max<int64>(0, WorldState->WipeEndUnix)), EOnlineDataAdvertisementType::ViaOnlineService);
		Settings.Set(KeyWipeStart, static_cast<uint64>(FMath::Max<int64>(0, WorldState->WipeStartUnix)), EOnlineDataAdvertisementType::ViaOnlineService);
	}
}

void UVectraServerBrowserSubsystem::AdvertiseServer(UWorld* World)
{
	if (!World || (World->GetNetMode() != NM_DedicatedServer && World->GetNetMode() != NM_ListenServer))
	{
		return;
	}

	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		UE_LOG(LogVectra, Warning, TEXT("Server browser: no online subsystem, this server won't be listed"));
		return;
	}

	AdvertisedWorld = World;
	State = EVectraBrowserState::Idle;
	Status.Reset();

	// a player hosting: the party follows them to it
	if (World->GetNetMode() == NM_ListenServer)
	{
		if (UVectraPartySubsystem* Party = GetGameInstance()->GetSubsystem<UVectraPartySubsystem>())
		{
			CurrentServerAddress = Party->GetHostAddress();
			CurrentServerName = PendingHostName.IsEmpty() ? ServerName : PendingHostName;
			Party->NotifyHosting(CurrentServerName);
		}
	}

	FOnlineSessionSettings Settings;
	FillServerSettings(Settings, World);

	// after a wipe the server travels to the next map but the listing carries on
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->UpdateSession(NAME_GameSession, Settings, true);
	}
	else
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &UVectraServerBrowserSubsystem::OnCreateComplete));
		if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
		{
			OnCreateComplete(NAME_GameSession, false);
		}
	}

	GetGameInstance()->GetTimerManager().SetTimer(RefreshTimer, this, &UVectraServerBrowserSubsystem::RefreshListing, FMath::Max(2.f, RefreshSeconds), true);
}

void UVectraServerBrowserSubsystem::OnCreateComplete(FName SessionName, bool bSuccess)
{
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		if (bSuccess)
		{
			Sessions->StartSession(SessionName);
		}
	}
	UE_LOG(LogVectra, Log, TEXT("Server browser: listing %s"), bSuccess ? TEXT("created") : TEXT("FAILED"));
}

void UVectraServerBrowserSubsystem::RefreshListing()
{
	UWorld* World = AdvertisedWorld.Get();
	IOnlineSessionPtr Sessions = GetSessions();
	if (!World || !Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		GetGameInstance()->GetTimerManager().ClearTimer(RefreshTimer);
		return;
	}

	FOnlineSessionSettings Settings;
	FillServerSettings(Settings, World);
	Sessions->UpdateSession(NAME_GameSession, Settings, true);
}

// =====================================================================================
//  Errors (shown in the menu after we're sent back to it)
// =====================================================================================

void UVectraServerBrowserSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& Error)
{
	LastError = FString::Printf(TEXT("Disconnected: %s"), Error.IsEmpty() ? ENetworkFailure::ToString(FailureType) : *Error);
	CurrentServerAddress.Reset();
	State = EVectraBrowserState::Idle;
	Status.Reset();
}

void UVectraServerBrowserSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error)
{
	LastError = FString::Printf(TEXT("Couldn't connect: %s"), Error.IsEmpty() ? ETravelFailure::ToString(FailureType) : *Error);
	CurrentServerAddress.Reset();
	State = EVectraBrowserState::Idle;
	Status.Reset();
}
