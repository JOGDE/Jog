// Vectra - parties with Steam friends: invite friends from the menu, join servers together,
// and become an in-game team automatically

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "VectraPartySubsystem.generated.h"

class IOnlineSubsystem;

/** A Steam friend, for the menu's friends list */
struct FVectraFriend
{
	FString Name;
	FUniqueNetIdPtr Id;
	bool bOnline = false;
	/** Running Vectra right now */
	bool bInGame = false;
	bool bInParty = false;
};

/** An invite someone sent us (shown in the menu with Accept / Decline) */
struct FVectraPartyInvite
{
	FString FromName;
	FOnlineSessionSearchResult Result;
};

/**
 *  A party is a Steam lobby (a session named "PartySession", friends only, up to a team's size).
 *
 *  - The leader invites friends from the menu (or through the Steam overlay). Accepting an invite,
 *    in the menu or the overlay, joins the lobby. Starting the game from a Steam invite works too.
 *  - When the leader joins or hosts a server, the address goes into the lobby data. Everyone else in the
 *    party notices it (checked every second, in the menu and in game) and joins the same server.
 *  - Every join carries ?Party=<id> in its login options, and the server puts players with the same
 *    party id on one team (AVectraWorldState::JoinParty), the same team the T invite builds.
 *
 *  Needs Steam. In the editor (Null subsystem) there are no friends: the menu says so, and the
 *  auto-team can still be tested by starting standalone games with -Party=test.
 */
UCLASS()
class VECTRA_API UVectraPartySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	static constexpr int32 MaxPartySize = 6;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UVectraPartySubsystem* Get(const UObject* WorldContext);

	/** True when Steam is running (friends and parties work) */
	bool IsAvailable() const;

	// ---------- friends ----------

	/** Asks Steam for the friends list; OnPartyChanged fires when it arrives */
	void RefreshFriends();
	const TArray<FVectraFriend>& GetFriends() const { return Friends; }

	// ---------- the party ----------

	bool IsInParty() const;
	bool IsLeader() const;

	/** Names of everyone in the party, us included */
	TArray<FString> GetMemberNames() const;

	/** Invites a friend (makes the party first if we're not in one) */
	void InviteFriend(const FUniqueNetIdPtr& FriendId);

	void LeaveParty();

	const TArray<FVectraPartyInvite>& GetInvites() const { return Invites; }
	void AcceptInvite(int32 Index);
	void DeclineInvite(int32 Index);

	/** "Invite sent", "Joining Sam's server..." etc. */
	const FString& GetStatus() const { return Status; }

	/** Friends list, members, invites or status changed */
	FSimpleMulticastDelegate OnPartyChanged;

	// ---------- hooks for the server browser ----------

	/** "?Party=<id>" (+ "?PartyLead=1") for the login options of any join */
	FString GetLoginOptions() const;

	/** We're connecting to a server. The leader tells the party to follow */
	void NotifyJoiningServer(const FString& Address, const FString& Name);

	/** We're hosting. The leader tells the party to follow (Steam address of this PC) */
	void NotifyHosting(const FString& Name);

	/** Where others reach a game this PC hosts: "steam.<id>" (empty without Steam) */
	FString GetHostAddress() const;

	/** We're back in the main menu. The leader tells the party to wait there */
	void NotifyInMenu();

protected:

	IOnlineSubsystem* GetOnline() const;
	IOnlineSessionPtr GetSessions() const;
	FUniqueNetIdPtr GetLocalId() const;
	FString NameOf(const FUniqueNetId& Id) const;

	/** Makes the Steam lobby, then runs Then (with success) */
	void CreateParty(TFunction<void(bool)> Then);

	/** Leader: write the server we're on into the lobby */
	void PublishServer(const FString& Address, const FString& Name);

	/** Member: follow the leader if the lobby says they moved */
	void Poll();

	void FillPartySettings(FOnlineSessionSettings& Settings) const;

	void OnReadFriendsComplete(int32 LocalUserNum, bool bWasSuccessful, const FString& ListName, const FString& ErrorStr);
	void OnInviteReceived(const FUniqueNetId& UserId, const FUniqueNetId& FromId, const FString& AppId, const FOnlineSessionSearchResult& InviteResult);
	void OnInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult);
	void JoinParty(const FOnlineSessionSearchResult& Result);

	TArray<FVectraFriend> Friends;
	TArray<FVectraPartyInvite> Invites;
	FString Status;

	/** Our party's id (a GUID the leader makes; what the server groups teams by) */
	FString PartyId;

	/** Leader: what we last published */
	FString PublishedAddress;
	FString PublishedName;
	int32 PublishedSeq = 0;

	/** Member: the leader move we last followed */
	int32 FollowedSeq = -1;

	/** For the menu: member count last seen, to notice joins/leaves */
	int32 LastMemberCount = 0;

	FTimerHandle PollTimer;

	FDelegateHandle InviteReceivedHandle;
	FDelegateHandle InviteAcceptedHandle;
	FDelegateHandle CreateHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle DestroyHandle;
};
