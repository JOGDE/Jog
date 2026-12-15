// Vectra - parties with Steam friends: invite friends from the menu, join servers together,
// and become an in-game team automatically

#include "Menu/VectraPartySubsystem.h"
#include "Menu/VectraServerBrowserSubsystem.h"
#include "Vectra.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlinePresenceInterface.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace VectraParty
{
	// what the leader keeps in the Steam lobby
	static const FName KeyGame(TEXT("VECTRA_PARTYGAME"));
	static const FName KeyPartyId(TEXT("VECTRA_PARTYID"));
	static const FName KeyServer(TEXT("VECTRA_SERVER"));
	static const FName KeyServerName(TEXT("VECTRA_SERVERNAME"));
	static const FName KeySeq(TEXT("VECTRA_SERVERSEQ"));

	static const FString GameTag(TEXT("Vectra"));

	/** The address travel URLs can carry: no option separators */
	static FString CleanPartyId(const FString& In)
	{
		FString Out;
		for (const TCHAR C : In)
		{
			if (FChar::IsAlnum(C) || C == TEXT('-') || C == TEXT('_'))
			{
				Out.AppendChar(C);
			}
		}
		return Out.Left(64);
	}
}

UVectraPartySubsystem* UVectraPartySubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVectraPartySubsystem>() : nullptr;
}

void UVectraPartySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// invites: one sent to us while the game runs, and one accepted in the Steam overlay
	// (also when the game was started from an invite)
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		InviteReceivedHandle = Sessions->AddOnSessionInviteReceivedDelegate_Handle(FOnSessionInviteReceivedDelegate::CreateUObject(this, &UVectraPartySubsystem::OnInviteReceived));
		InviteAcceptedHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &UVectraPartySubsystem::OnInviteAccepted));
	}

	// the game instance's timers keep running through map changes, so this works in the menu and in game
	GetGameInstance()->GetTimerManager().SetTimer(PollTimer, this, &UVectraPartySubsystem::Poll, 1.f, true);
}

void UVectraPartySubsystem::Deinitialize()
{
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnSessionInviteReceivedDelegate_Handle(InviteReceivedHandle);
		Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(PollTimer);
	}
	Super::Deinitialize();
}

IOnlineSubsystem* UVectraPartySubsystem::GetOnline() const
{
	return Online::GetSubsystem(GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
}

IOnlineSessionPtr UVectraPartySubsystem::GetSessions() const
{
	IOnlineSubsystem* OSS = GetOnline();
	return OSS ? OSS->GetSessionInterface() : nullptr;
}

bool UVectraPartySubsystem::IsAvailable() const
{
	const IOnlineSubsystem* OSS = GetOnline();
	return OSS && OSS->GetSubsystemName() == STEAM_SUBSYSTEM && OSS->GetFriendsInterface().IsValid();
}

FUniqueNetIdPtr UVectraPartySubsystem::GetLocalId() const
{
	IOnlineSubsystem* OSS = GetOnline();
	IOnlineIdentityPtr Identity = OSS ? OSS->GetIdentityInterface() : nullptr;
	return Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
}

FString UVectraPartySubsystem::NameOf(const FUniqueNetId& Id) const
{
	for (const FVectraFriend& Friend : Friends)
	{
		if (Friend.Id.IsValid() && *Friend.Id == Id)
		{
			return Friend.Name;
		}
	}

	// Steam knows the name of anyone we share a lobby with
	IOnlineSubsystem* OSS = GetOnline();
	IOnlineIdentityPtr Identity = OSS ? OSS->GetIdentityInterface() : nullptr;
	if (Identity.IsValid())
	{
		const FString Name = Identity->GetPlayerNickname(Id);
		if (!Name.IsEmpty())
		{
			return Name;
		}
	}
	return TEXT("Party member");
}

// =====================================================================================
//  Friends
// =====================================================================================

void UVectraPartySubsystem::RefreshFriends()
{
	IOnlineSubsystem* OSS = GetOnline();
	IOnlineFriendsPtr FriendsInt = OSS ? OSS->GetFriendsInterface() : nullptr;
	if (!IsAvailable() || !FriendsInt.IsValid())
	{
		Friends.Reset();
		Status = TEXT("Friends and parties need Steam. Start the game through Steam (not in the editor).");
		OnPartyChanged.Broadcast();
		return;
	}

	FriendsInt->ReadFriendsList(0, EFriendsLists::ToString(EFriendsLists::Default),
		FOnReadFriendsListComplete::CreateUObject(this, &UVectraPartySubsystem::OnReadFriendsComplete));
}

void UVectraPartySubsystem::OnReadFriendsComplete(int32 LocalUserNum, bool bWasSuccessful, const FString& ListName, const FString& ErrorStr)
{
	Friends.Reset();

	IOnlineSubsystem* OSS = GetOnline();
	IOnlineFriendsPtr FriendsInt = OSS ? OSS->GetFriendsInterface() : nullptr;
	if (!bWasSuccessful || !FriendsInt.IsValid())
	{
		Status = FString::Printf(TEXT("Couldn't load your Steam friends%s"), ErrorStr.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(": %s"), *ErrorStr));
		OnPartyChanged.Broadcast();
		return;
	}

	// who's in our party, to mark them in the list
	TArray<FUniqueNetIdRef> Members;
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		if (const FNamedOnlineSession* Party = Sessions->GetNamedSession(NAME_PartySession))
		{
			Members = Party->RegisteredPlayers;
		}
	}

	TArray<TSharedRef<FOnlineFriend>> List;
	FriendsInt->GetFriendsList(0, ListName, List);
	for (const TSharedRef<FOnlineFriend>& Friend : List)
	{
		FVectraFriend Entry;
		Entry.Name = Friend->GetDisplayName();
		Entry.Id = Friend->GetUserId();
		const FOnlineUserPresence& Presence = Friend->GetPresence();
		Entry.bOnline = Presence.bIsOnline;
		Entry.bInGame = Presence.bIsPlayingThisGame;
		Entry.bInParty = Members.ContainsByPredicate([&Friend](const FUniqueNetIdRef& M) { return *M == *Friend->GetUserId(); });
		Friends.Add(Entry);
	}

	// playing Vectra first, then online, then by name
	Friends.Sort([](const FVectraFriend& A, const FVectraFriend& B)
	{
		if (A.bInGame != B.bInGame) { return A.bInGame; }
		if (A.bOnline != B.bOnline) { return A.bOnline; }
		return A.Name < B.Name;
	});

	OnPartyChanged.Broadcast();
}

// =====================================================================================
//  The party
// =====================================================================================

bool UVectraPartySubsystem::IsInParty() const
{
	IOnlineSessionPtr Sessions = GetSessions();
	return Sessions.IsValid() && Sessions->GetNamedSession(NAME_PartySession) != nullptr;
}

bool UVectraPartySubsystem::IsLeader() const
{
	IOnlineSessionPtr Sessions = GetSessions();
	const FNamedOnlineSession* Party = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_PartySession) : nullptr;
	if (!Party)
	{
		return false;
	}
	const FUniqueNetIdPtr Me = GetLocalId();
	if (Me.IsValid() && Party->OwningUserId.IsValid())
	{
		return *Party->OwningUserId == *Me;
	}
	return Party->bHosting;
}

TArray<FString> UVectraPartySubsystem::GetMemberNames() const
{
	TArray<FString> Names;
	IOnlineSessionPtr Sessions = GetSessions();
	const FNamedOnlineSession* Party = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_PartySession) : nullptr;
	if (!Party)
	{
		return Names;
	}

	const FUniqueNetIdPtr Me = GetLocalId();
	for (const FUniqueNetIdRef& Member : Party->RegisteredPlayers)
	{
		FString Name = NameOf(*Member);
		if (Me.IsValid() && *Member == *Me)
		{
			Name += TEXT(" (you)");
		}
		if (Party->OwningUserId.IsValid() && *Member == *Party->OwningUserId)
		{
			Name += TEXT(" - leader");
		}
		Names.Add(Name);
	}

	// Steam didn't give us the member list: at least show how many
	if (Names.Num() == 0)
	{
		const int32 Count = FMath::Max(1, Party->SessionSettings.NumPublicConnections - Party->NumOpenPublicConnections);
		Names.Add(TEXT("You"));
		if (Count > 1)
		{
			Names.Add(FString::Printf(TEXT("+ %d more"), Count - 1));
		}
	}
	return Names;
}

void UVectraPartySubsystem::FillPartySettings(FOnlineSessionSettings& Settings) const
{
	using namespace VectraParty;

	// a friends-only Steam lobby
	Settings.NumPublicConnections = MaxPartySize;
	Settings.NumPrivateConnections = 0;
	Settings.bIsLANMatch = false;
	Settings.bIsDedicated = false;
	Settings.bShouldAdvertise = true;
	Settings.bUsesPresence = true;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.bAllowInvites = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bAllowJoinViaPresenceFriendsOnly = true;

	Settings.Set(KeyGame, GameTag, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(KeyPartyId, PartyId, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(KeyServer, PublishedAddress, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(KeyServerName, PublishedName, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(KeySeq, PublishedSeq, EOnlineDataAdvertisementType::ViaOnlineService);
}

void UVectraPartySubsystem::CreateParty(TFunction<void(bool)> Then)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!IsAvailable() || !Sessions.IsValid())
	{
		Status = TEXT("Parties need Steam. Start the game through Steam (not in the editor).");
		OnPartyChanged.Broadcast();
		if (Then) { Then(false); }
		return;
	}

	PartyId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	PublishedSeq = 1;
	FollowedSeq = -1;

	// already on a server: friends who join come straight there
	const UVectraServerBrowserSubsystem* Browser = GetGameInstance()->GetSubsystem<UVectraServerBrowserSubsystem>();
	PublishedAddress = Browser ? Browser->GetCurrentServerAddress() : FString();
	PublishedName = Browser ? Browser->GetCurrentServerName() : FString();

	FOnlineSessionSettings Settings;
	FillPartySettings(Settings);

	Status = TEXT("Making a party...");
	OnPartyChanged.Broadcast();

	Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateWeakLambda(this, [this, Then](FName SessionName, bool bSuccess)
	{
		if (SessionName != NAME_PartySession)
		{
			return;
		}
		if (IOnlineSessionPtr S = GetSessions())
		{
			S->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		}
		Status = bSuccess ? FString() : FString(TEXT("Couldn't make a party. Is Steam running?"));
		UE_LOG(LogVectra, Log, TEXT("Party: create %s"), bSuccess ? TEXT("OK") : TEXT("FAILED"));
		OnPartyChanged.Broadcast();
		if (Then) { Then(bSuccess); }
	}));

	if (!Sessions->CreateSession(0, NAME_PartySession, Settings))
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Status = TEXT("Couldn't make a party. Is Steam running?");
		OnPartyChanged.Broadcast();
		if (Then) { Then(false); }
	}
}

void UVectraPartySubsystem::InviteFriend(const FUniqueNetIdPtr& FriendId)
{
	if (!FriendId.IsValid())
	{
		return;
	}

	auto SendInvite = [this, FriendId]()
	{
		IOnlineSessionPtr Sessions = GetSessions();
		const bool bSent = Sessions.IsValid() && Sessions->SendSessionInviteToFriend(0, NAME_PartySession, *FriendId);
		Status = bSent ? FString::Printf(TEXT("Invite sent to %s"), *NameOf(*FriendId)) : FString(TEXT("Couldn't send the invite"));
		OnPartyChanged.Broadcast();
	};

	if (IsInParty())
	{
		SendInvite();
	}
	else
	{
		CreateParty([SendInvite](bool bSuccess) { if (bSuccess) { SendInvite(); } });
	}
}

void UVectraPartySubsystem::LeaveParty()
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_PartySession))
	{
		return;
	}

	PartyId.Reset();
	FollowedSeq = -1;
	Sessions->DestroySession(NAME_PartySession);
	Status = TEXT("You left the party");
	OnPartyChanged.Broadcast();
}

// =====================================================================================
//  Invites
// =====================================================================================

void UVectraPartySubsystem::OnInviteReceived(const FUniqueNetId& UserId, const FUniqueNetId& FromId, const FString& AppId, const FOnlineSessionSearchResult& InviteResult)
{
	FVectraPartyInvite Invite;
	Invite.FromName = NameOf(FromId);
	Invite.Result = InviteResult;

	// one invite per person
	Invites.RemoveAll([&Invite](const FVectraPartyInvite& I) { return I.FromName == Invite.FromName; });
	Invites.Add(Invite);

	Status = FString::Printf(TEXT("%s invited you to their party"), *Invite.FromName);
	UE_LOG(LogVectra, Log, TEXT("Party: invite from %s"), *Invite.FromName);
	OnPartyChanged.Broadcast();
}

void UVectraPartySubsystem::OnInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult)
{
	if (!bWasSuccessful || !InviteResult.IsValid())
	{
		Status = TEXT("Couldn't join that party");
		OnPartyChanged.Broadcast();
		return;
	}
	JoinParty(InviteResult);
}

void UVectraPartySubsystem::AcceptInvite(int32 Index)
{
	if (Invites.IsValidIndex(Index))
	{
		const FOnlineSessionSearchResult Result = Invites[Index].Result;
		Invites.RemoveAt(Index);
		JoinParty(Result);
	}
}

void UVectraPartySubsystem::DeclineInvite(int32 Index)
{
	if (Invites.IsValidIndex(Index))
	{
		Invites.RemoveAt(Index);
		OnPartyChanged.Broadcast();
	}
}

void UVectraPartySubsystem::JoinParty(const FOnlineSessionSearchResult& Result)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		return;
	}

	auto DoJoin = [this, Result]()
	{
		IOnlineSessionPtr S = GetSessions();
		if (!S.IsValid())
		{
			return;
		}
		Status = TEXT("Joining the party...");
		OnPartyChanged.Broadcast();

		S->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		JoinHandle = S->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateWeakLambda(this, [this](FName SessionName, EOnJoinSessionCompleteResult::Type JoinResult)
		{
			if (SessionName != NAME_PartySession)
			{
				return;
			}
			if (IOnlineSessionPtr S2 = GetSessions())
			{
				S2->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
			}
			FollowedSeq = -1;
			switch (JoinResult)
			{
			case EOnJoinSessionCompleteResult::Success:             Status = TEXT("You joined the party"); break;
			case EOnJoinSessionCompleteResult::SessionIsFull:       Status = TEXT("That party is full"); break;
			case EOnJoinSessionCompleteResult::SessionDoesNotExist: Status = TEXT("That party doesn't exist any more"); break;
			default:                                                Status = TEXT("Couldn't join that party"); break;
			}
			UE_LOG(LogVectra, Log, TEXT("Party: join result %d"), static_cast<int32>(JoinResult));
			OnPartyChanged.Broadcast();

			// the leader may already be on a server: follow straight away
			Poll();
		}));

		if (!S->JoinSession(0, NAME_PartySession, Result))
		{
			S->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
			Status = TEXT("Couldn't join that party");
			OnPartyChanged.Broadcast();
		}
	};

	// one party at a time
	if (Sessions->GetNamedSession(NAME_PartySession))
	{
		PartyId.Reset();
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
		DestroyHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateWeakLambda(this, [this, DoJoin](FName SessionName, bool)
		{
			if (SessionName != NAME_PartySession)
			{
				return;
			}
			if (IOnlineSessionPtr S = GetSessions())
			{
				S->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
			}
			DoJoin();
		}));
		if (!Sessions->DestroySession(NAME_PartySession))
		{
			Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
			DoJoin();
		}
	}
	else
	{
		DoJoin();
	}
}

// =====================================================================================
//  Following the leader
// =====================================================================================

FString UVectraPartySubsystem::GetLoginOptions() const
{
	FString Id = PartyId;
	bool bLeader = !Id.IsEmpty() && IsLeader();

	// testing without Steam: start two standalone games with -Party=test and they team up
	if (Id.IsEmpty())
	{
		FParse::Value(FCommandLine::Get(), TEXT("Party="), Id);
		bLeader = false;
	}

	Id = VectraParty::CleanPartyId(Id);
	if (Id.IsEmpty())
	{
		return FString();
	}
	return FString::Printf(TEXT("?Party=%s%s"), *Id, bLeader ? TEXT("?PartyLead=1") : TEXT(""));
}

void UVectraPartySubsystem::PublishServer(const FString& Address, const FString& Name)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid() || !IsInParty() || !IsLeader())
	{
		return;
	}
	if (Address == PublishedAddress && Name == PublishedName)
	{
		return;
	}

	PublishedAddress = Address;
	PublishedName = Name;
	++PublishedSeq;

	FOnlineSessionSettings Settings;
	FillPartySettings(Settings);
	Sessions->UpdateSession(NAME_PartySession, Settings, true);
	UE_LOG(LogVectra, Log, TEXT("Party: leader is now on '%s' (%s)"), *Name, Address.IsEmpty() ? TEXT("menu") : *Address);
}

void UVectraPartySubsystem::NotifyJoiningServer(const FString& Address, const FString& Name)
{
	PublishServer(Address, Name.IsEmpty() ? Address : Name);
}

FString UVectraPartySubsystem::GetHostAddress() const
{
	// with Steam Sockets a player-hosted game is reached through the host's Steam id (Steam relays it)
	const FUniqueNetIdPtr Me = GetLocalId();
	return (Me.IsValid() && IsAvailable()) ? FString::Printf(TEXT("steam.%s"), *Me->ToString()) : FString();
}

void UVectraPartySubsystem::NotifyHosting(const FString& Name)
{
	const FString Address = GetHostAddress();
	if (!Address.IsEmpty())
	{
		PublishServer(Address, Name);
	}
}

void UVectraPartySubsystem::NotifyInMenu()
{
	PublishServer(FString(), FString());
}

void UVectraPartySubsystem::Poll()
{
	using namespace VectraParty;

	IOnlineSessionPtr Sessions = GetSessions();
	const FNamedOnlineSession* Party = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_PartySession) : nullptr;
	if (!Party)
	{
		if (LastMemberCount != 0)
		{
			LastMemberCount = 0;
			OnPartyChanged.Broadcast();
		}
		return;
	}

	// someone joined or left: refresh the menu
	const int32 Count = FMath::Max(Party->RegisteredPlayers.Num(), Party->SessionSettings.NumPublicConnections - Party->NumOpenPublicConnections);
	if (Count != LastMemberCount)
	{
		LastMemberCount = Count;
		OnPartyChanged.Broadcast();
	}

	if (IsLeader())
	{
		return;
	}

	const FOnlineSessionSettings& Settings = Party->SessionSettings;
	FString Id;
	Settings.Get(KeyPartyId, Id);
	if (!Id.IsEmpty())
	{
		PartyId = Id;
	}

	int32 Seq = 0;
	FString Address;
	FString Name;
	Settings.Get(KeySeq, Seq);
	Settings.Get(KeyServer, Address);
	Settings.Get(KeyServerName, Name);

	if (Seq == FollowedSeq)
	{
		return;
	}
	FollowedSeq = Seq;

	// leader went back to the menu: stay where we are
	if (Address.IsEmpty())
	{
		return;
	}

	UVectraServerBrowserSubsystem* Browser = GetGameInstance()->GetSubsystem<UVectraServerBrowserSubsystem>();
	if (!Browser || Browser->GetCurrentServerAddress() == Address)
	{
		return;
	}

	Status = FString::Printf(TEXT("Following your party to %s..."), Name.IsEmpty() ? *Address : *Name);
	UE_LOG(LogVectra, Log, TEXT("Party: following the leader to %s"), *Address);
	OnPartyChanged.Broadcast();
	Browser->DirectConnect(Address, Name);
}
