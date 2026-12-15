// Vectra - replicated world info: teams, characters picked, wipe timer

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraWorldState.generated.h"

class AShooterCharacter;

USTRUCT()
struct FVectraTeamMember
{
	GENERATED_BODY()

	UPROPERTY()
	FString Id;

	UPROPERTY()
	FString Name;

	UPROPERTY()
	uint8 Hero = 0;
};

USTRUCT()
struct FVectraTeam
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Id = 0;

	UPROPERTY()
	FString Leader;

	UPROPERTY()
	TArray<FVectraTeamMember> Members;

	const FVectraTeamMember* Find(const FString& PlayerId) const
	{
		return Members.FindByPredicate([&PlayerId](const FVectraTeamMember& M) { return M.Id == PlayerId; });
	}
};

/** A player that isn't on a team still has a character picked */
USTRUCT()
struct FVectraSoloHero
{
	GENERATED_BODY()

	UPROPERTY()
	FString Id;

	UPROPERTY()
	uint8 Hero = 0;
};

/**
 *  One per world, spawned by the game mode, always relevant to every client.
 *  Holds the teams (up to 6 players, one of each character), and when the next wipe happens.
 */
UCLASS(NotPlaceable)
class VECTRA_API AVectraWorldState : public AActor
{
	GENERATED_BODY()

public:

	AVectraWorldState();

	static constexpr int32 MaxTeamSize = 6;

	static AVectraWorldState* Get(const UObject* WorldContext);

	// ---------- teams ----------

	const TArray<FVectraTeam>& GetTeams() const { return Teams; }
	const FVectraTeam* FindTeamOf(const FString& PlayerId) const;
	int32 GetTeamId(const FString& PlayerId) const;
	bool AreTeammates(const FString& A, const FString& B) const;

	/** Server: returns a reason on failure */
	bool Invite(AShooterCharacter* Inviter, AShooterCharacter* Target, FString& OutMessage);
	bool AcceptInvite(AShooterCharacter* Player, FString& OutMessage);
	void DeclineInvite(AShooterCharacter* Player);
	void LeaveTeam(AShooterCharacter* Player);

	/** Name of whoever invited this player (empty = no invite) */
	FString GetPendingInviter(const FString& PlayerId) const;

	// ---------- characters ----------

	uint8 GetHero(const FString& PlayerId) const;

	/** Characters already taken by this player's teammates */
	TArray<uint8> GetTakenHeroes(const FString& PlayerId) const;

	/** Server: pick a character (one of each per team) */
	bool SetHero(const FString& PlayerId, uint8 Hero, FString& OutMessage);

	// ---------- wipes ----------

	UPROPERTY(Replicated)
	int64 WipeEndUnix = 0;

	UPROPERTY(Replicated)
	int32 WipeNumber = 1;

	/** UTC unix time this wipe started (server browser: "wiped 2d ago") */
	UPROPERTY(Replicated)
	int64 WipeStartUnix = 0;

	/** "6d 4h 12m" */
	FString GetWipeCountdownText() const;

	// ---------- saving ----------

	void ExportTeams(TArray<FVectraTeam>& OutTeams, TArray<FVectraSoloHero>& OutSolo) const;
	void ImportTeams(const TArray<FVectraTeam>& InTeams, const TArray<FVectraSoloHero>& InSolo);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	FVectraTeam* FindTeamMutable(const FString& PlayerId);
	void PushHeroToCharacter(const FString& PlayerId) const;
	void RefreshInviteNotice(const FString& PlayerId) const;

	UPROPERTY(Replicated)
	TArray<FVectraTeam> Teams;

	/** Server only */
	TMap<FString, uint8> SoloHeroes;
	TMap<FString, FString> PendingInvites;     // target -> inviter id
	TMap<FString, FString> KnownNames;
	int32 NextTeamId = 1;
};
