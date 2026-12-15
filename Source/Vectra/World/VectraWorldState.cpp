// Vectra - replicated world info: teams, characters picked, wipe timer

#include "World/VectraWorldState.h"
#include "Combat/VectraHeroTypes.h"
#include "Combat/VectraAbilityComponent.h"
#include "Building/VectraBuildingSubsystem.h"
#include "ShooterCharacter.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Misc/DateTime.h"
#include "TimerManager.h"

namespace
{
	AShooterCharacter* FindCharacter(UWorld* World, const FString& PlayerId)
	{
		if (!World || PlayerId.IsEmpty())
		{
			return nullptr;
		}
		for (TActorIterator<AShooterCharacter> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed() && UVectraBuildingSubsystem::GetPlayerId(*It) == PlayerId)
			{
				return *It;
			}
		}
		return nullptr;
	}

	FString NameOf(const AShooterCharacter* Character)
	{
		const APlayerState* PS = Character ? Character->GetPlayerState() : nullptr;
		return PS ? PS->GetPlayerName() : FString(TEXT("Player"));
	}
}

AVectraWorldState::AVectraWorldState()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.f);
}

void AVectraWorldState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraWorldState, Teams);
	DOREPLIFETIME(AVectraWorldState, WipeEndUnix);
	DOREPLIFETIME(AVectraWorldState, WipeNumber);
	DOREPLIFETIME(AVectraWorldState, WipeStartUnix);
}

AVectraWorldState* AVectraWorldState::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AVectraWorldState> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

// =====================================================================================
//  Teams
// =====================================================================================

const FVectraTeam* AVectraWorldState::FindTeamOf(const FString& PlayerId) const
{
	if (PlayerId.IsEmpty())
	{
		return nullptr;
	}
	for (const FVectraTeam& Team : Teams)
	{
		if (Team.Find(PlayerId))
		{
			return &Team;
		}
	}
	return nullptr;
}

FVectraTeam* AVectraWorldState::FindTeamMutable(const FString& PlayerId)
{
	return const_cast<FVectraTeam*>(FindTeamOf(PlayerId));
}

int32 AVectraWorldState::GetTeamId(const FString& PlayerId) const
{
	const FVectraTeam* Team = FindTeamOf(PlayerId);
	return Team ? Team->Id : 0;
}

bool AVectraWorldState::AreTeammates(const FString& A, const FString& B) const
{
	if (A.IsEmpty() || B.IsEmpty())
	{
		return false;
	}
	if (A == B)
	{
		return true;
	}
	const FVectraTeam* Team = FindTeamOf(A);
	return Team && Team->Find(B);
}

bool AVectraWorldState::Invite(AShooterCharacter* Inviter, AShooterCharacter* Target, FString& OutMessage)
{
	if (!HasAuthority() || !Inviter || !Target || Inviter == Target)
	{
		return false;
	}

	const FString InviterId = UVectraBuildingSubsystem::GetPlayerId(Inviter);
	const FString TargetId = UVectraBuildingSubsystem::GetPlayerId(Target);
	KnownNames.Add(InviterId, NameOf(Inviter));
	KnownNames.Add(TargetId, NameOf(Target));

	if (FindTeamOf(TargetId))
	{
		OutMessage = FString::Printf(TEXT("%s is already on a team"), *NameOf(Target));
		return false;
	}

	if (const FVectraTeam* Team = FindTeamOf(InviterId))
	{
		if (Team->Members.Num() >= MaxTeamSize)
		{
			OutMessage = TEXT("Your team is full (6 players)");
			return false;
		}
	}

	PendingInvites.Add(TargetId, InviterId);
	RefreshInviteNotice(TargetId);
	Target->ClientNotice(FString::Printf(TEXT("%s invited you to their team (open your inventory to accept)"), *NameOf(Inviter)));
	OutMessage = FString::Printf(TEXT("Invited %s"), *NameOf(Target));
	return true;
}

bool AVectraWorldState::AcceptInvite(AShooterCharacter* Player, FString& OutMessage)
{
	if (!HasAuthority() || !Player)
	{
		return false;
	}

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(Player);
	const FString* InviterId = PendingInvites.Find(Id);
	if (!InviterId)
	{
		OutMessage = TEXT("No team invite");
		return false;
	}
	const FString Inviter = *InviterId;
	PendingInvites.Remove(Id);
	RefreshInviteNotice(Id);

	if (FindTeamOf(Id))
	{
		OutMessage = TEXT("Leave your team first");
		return false;
	}

	FVectraTeam* Team = FindTeamMutable(Inviter);
	if (!Team)
	{
		// the inviter wasn't on a team yet: start one with them as leader
		FVectraTeam NewTeam;
		NewTeam.Id = NextTeamId++;
		NewTeam.Leader = Inviter;
		FVectraTeamMember Leader;
		Leader.Id = Inviter;
		Leader.Name = KnownNames.FindRef(Inviter);
		Leader.Hero = SoloHeroes.FindRef(Inviter);
		NewTeam.Members.Add(Leader);
		SoloHeroes.Remove(Inviter);
		Teams.Add(NewTeam);
		Team = &Teams.Last();
	}

	if (Team->Members.Num() >= MaxTeamSize)
	{
		OutMessage = TEXT("That team is full");
		return false;
	}

	FVectraTeamMember Member;
	Member.Id = Id;
	Member.Name = NameOf(Player);
	Member.Hero = SoloHeroes.FindRef(Id);
	SoloHeroes.Remove(Id);

	// one of each character per team: a clash means you pick again
	if (Member.Hero != VectraHeroes::None && Team->Members.ContainsByPredicate([&Member](const FVectraTeamMember& M) { return M.Hero == Member.Hero; }))
	{
		Member.Hero = VectraHeroes::None;
		Player->ClientNotice(TEXT("Someone on that team already plays your character: pick another"));
	}

	Team->Members.Add(Member);
	PushHeroToCharacter(Id);
	ForceNetUpdate();

	// solo map marks come along into the team
	const FString TeamKey = FString::Printf(TEXT("T%d"), Team->Id);
	MovePings(Inviter, TeamKey);
	MovePings(Id, TeamKey);
	PushPings();

	OutMessage = TEXT("You joined the team");
	if (AShooterCharacter* InviterCharacter = FindCharacter(GetWorld(), Inviter))
	{
		InviterCharacter->ClientNotice(FString::Printf(TEXT("%s joined your team"), *Member.Name));
	}
	return true;
}

void AVectraWorldState::DeclineInvite(AShooterCharacter* Player)
{
	if (HasAuthority() && Player)
	{
		const FString Id = UVectraBuildingSubsystem::GetPlayerId(Player);
		PendingInvites.Remove(Id);
		RefreshInviteNotice(Id);
	}
}

void AVectraWorldState::LeaveTeam(AShooterCharacter* Player)
{
	if (!HasAuthority() || !Player)
	{
		return;
	}

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(Player);
	for (int32 t = 0; t < Teams.Num(); ++t)
	{
		FVectraTeam& Team = Teams[t];
		const int32 Index = Team.Members.IndexOfByPredicate([&Id](const FVectraTeamMember& M) { return M.Id == Id; });
		if (Index == INDEX_NONE)
		{
			continue;
		}

		SoloHeroes.Add(Id, Team.Members[Index].Hero);
		Team.Members.RemoveAt(Index);

		if (Team.Members.Num() <= 1)
		{
			// whoever is left keeps the team's map marks
			if (Team.Members.Num() == 1)
			{
				MovePings(FString::Printf(TEXT("T%d"), Team.Id), Team.Members[0].Id);
			}

			// a team of one is no team
			for (const FVectraTeamMember& M : Team.Members)
			{
				SoloHeroes.Add(M.Id, M.Hero);
				if (AShooterCharacter* Other = FindCharacter(GetWorld(), M.Id))
				{
					Other->ClientNotice(TEXT("Your team was disbanded"));
				}
			}
			Teams.RemoveAt(t);
		}
		else if (Team.Leader == Id)
		{
			Team.Leader = Team.Members[0].Id;
		}

		Player->ClientNotice(TEXT("You left the team"));
		ForceNetUpdate();
		PushPings();
		return;
	}
}

void AVectraWorldState::NoticeTo(const FString& PlayerId, const FString& Message) const
{
	if (AShooterCharacter* Character = FindCharacter(GetWorld(), PlayerId))
	{
		Character->ClientNotice(Message);
	}
}

void AVectraWorldState::JoinParty(const FString& PlayerId, const FString& PlayerName, const FString& PartyId, bool bPartyLeader)
{
	if (!HasAuthority() || PlayerId.IsEmpty() || PartyId.IsEmpty())
	{
		return;
	}

	if (!PlayerName.IsEmpty())
	{
		KnownNames.Add(PlayerId, PlayerName);
	}
	if (bPartyLeader)
	{
		PartyLeaders.Add(PlayerId);
	}
	TArray<FString>& Party = PartyMembers.FindOrAdd(PartyId);
	Party.AddUnique(PlayerId);

	// the party's team: whichever team another party member is on
	int32 PartyTeamId = 0;
	for (const FString& Other : Party)
	{
		if (Other != PlayerId)
		{
			if (const FVectraTeam* Team = FindTeamOf(Other))
			{
				PartyTeamId = Team->Id;
				break;
			}
		}
	}

	const FVectraTeam* Mine = FindTeamOf(PlayerId);
	if (Mine)
	{
		if (PartyTeamId != 0 && PartyTeamId != Mine->Id)
		{
			NoticeTo(PlayerId, TEXT("You're still on your team from before. Leave it (inventory) and ask your party to invite you with T."));
		}
		// otherwise the rest of the party joins our team as they arrive
		return;
	}

	// nobody has a team yet: make one with a party member who is already here (and not on a team)
	if (PartyTeamId == 0)
	{
		FString Partner;
		for (const FString& Other : Party)
		{
			if (Other != PlayerId && !FindTeamOf(Other))
			{
				Partner = Other;
				break;
			}
		}
		if (Partner.IsEmpty())
		{
			return;   // first one here: wait for the others
		}

		// the party leader leads the team (if they're one of the two)
		const FString& Leader = PartyLeaders.Contains(PlayerId) ? PlayerId : Partner;
		const FString& Second = (Leader == PlayerId) ? Partner : PlayerId;

		FVectraTeam NewTeam;
		NewTeam.Id = NextTeamId++;
		NewTeam.Leader = Leader;
		for (const FString& Id : { Leader, Second })
		{
			FVectraTeamMember Member;
			Member.Id = Id;
			Member.Name = KnownNames.FindRef(Id);
			Member.Hero = SoloHeroes.FindRef(Id);
			SoloHeroes.Remove(Id);
			// one of each character per team
			if (Member.Hero != VectraHeroes::None && NewTeam.Members.ContainsByPredicate([&Member](const FVectraTeamMember& M) { return M.Hero == Member.Hero; }))
			{
				Member.Hero = VectraHeroes::None;
				NoticeTo(Id, TEXT("Someone in your party already plays your character: pick another (H)"));
			}
			NewTeam.Members.Add(Member);
		}
		Teams.Add(NewTeam);

		PushHeroToCharacter(Leader);
		PushHeroToCharacter(Second);
		PendingInvites.Remove(Leader);
		PendingInvites.Remove(Second);
		ForceNetUpdate();

		NoticeTo(Leader, FString::Printf(TEXT("Your party is a team: %s joined"), *KnownNames.FindRef(Second)));
		NoticeTo(Second, TEXT("Your party is a team"));
		UE_LOG(LogTemp, Log, TEXT("Vectra party %s: team %d made (%s + %s)"), *PartyId, NewTeam.Id, *Leader, *Second);
		return;
	}

	// join the party's team
	FVectraTeam* Team = nullptr;
	for (FVectraTeam& T : Teams)
	{
		if (T.Id == PartyTeamId)
		{
			Team = &T;
			break;
		}
	}
	if (!Team)
	{
		return;
	}
	if (Team->Members.Num() >= MaxTeamSize)
	{
		NoticeTo(PlayerId, TEXT("Your party's team is full"));
		return;
	}

	FVectraTeamMember Member;
	Member.Id = PlayerId;
	Member.Name = KnownNames.FindRef(PlayerId);
	Member.Hero = SoloHeroes.FindRef(PlayerId);
	SoloHeroes.Remove(PlayerId);
	if (Member.Hero != VectraHeroes::None && Team->Members.ContainsByPredicate([&Member](const FVectraTeamMember& M) { return M.Hero == Member.Hero; }))
	{
		Member.Hero = VectraHeroes::None;
		NoticeTo(PlayerId, TEXT("Someone in your party already plays your character: pick another (H)"));
	}

	for (const FVectraTeamMember& M : Team->Members)
	{
		NoticeTo(M.Id, FString::Printf(TEXT("%s (party) joined your team"), *Member.Name));
	}
	Team->Members.Add(Member);
	PendingInvites.Remove(PlayerId);
	PushHeroToCharacter(PlayerId);
	ForceNetUpdate();
	NoticeTo(PlayerId, TEXT("You joined your party's team"));
}

FString AVectraWorldState::GetPendingInviter(const FString& PlayerId) const
{
	const FString* Inviter = PendingInvites.Find(PlayerId);
	return Inviter ? KnownNames.FindRef(*Inviter) : FString();
}

void AVectraWorldState::RefreshInviteNotice(const FString& PlayerId) const
{
	if (AShooterCharacter* Character = FindCharacter(GetWorld(), PlayerId))
	{
		Character->SetPendingInviteFrom(GetPendingInviter(PlayerId));
	}
}

// =====================================================================================
//  Characters
// =====================================================================================

uint8 AVectraWorldState::GetHero(const FString& PlayerId) const
{
	if (const FVectraTeam* Team = FindTeamOf(PlayerId))
	{
		return Team->Find(PlayerId)->Hero;
	}
	return SoloHeroes.FindRef(PlayerId);
}

TArray<uint8> AVectraWorldState::GetTakenHeroes(const FString& PlayerId) const
{
	TArray<uint8> Taken;
	if (const FVectraTeam* Team = FindTeamOf(PlayerId))
	{
		for (const FVectraTeamMember& M : Team->Members)
		{
			if (M.Id != PlayerId && M.Hero != VectraHeroes::None)
			{
				Taken.Add(M.Hero);
			}
		}
	}
	return Taken;
}

bool AVectraWorldState::SetHero(const FString& PlayerId, uint8 Hero, FString& OutMessage)
{
	if (!HasAuthority() || !VectraHeroes::IsValid(Hero))
	{
		return false;
	}

	if (GetTakenHeroes(PlayerId).Contains(Hero))
	{
		OutMessage = FString::Printf(TEXT("A teammate is already playing %s"), VectraHeroes::Get(Hero).Name);
		return false;
	}

	if (FVectraTeam* Team = FindTeamMutable(PlayerId))
	{
		const_cast<FVectraTeamMember*>(Team->Find(PlayerId))->Hero = Hero;
		ForceNetUpdate();
	}
	else
	{
		SoloHeroes.Add(PlayerId, Hero);
	}

	PushHeroToCharacter(PlayerId);
	OutMessage = FString::Printf(TEXT("You are playing %s"), VectraHeroes::Get(Hero).Name);
	return true;
}

void AVectraWorldState::PushHeroToCharacter(const FString& PlayerId) const
{
	if (AShooterCharacter* Character = FindCharacter(GetWorld(), PlayerId))
	{
		if (UVectraAbilityComponent* Abilities = Character->GetAbilityComponent())
		{
			Abilities->SetHero(GetHero(PlayerId));
		}
	}
}

// =====================================================================================
//  Wipes and saving
// =====================================================================================

FString AVectraWorldState::GetWipeCountdownText() const
{
	if (WipeEndUnix <= 0)
	{
		return FString();
	}

	const int64 Left = FMath::Max<int64>(0, WipeEndUnix - FDateTime::UtcNow().ToUnixTimestamp());
	const int64 Days = Left / 86400;
	const int64 Hours = (Left % 86400) / 3600;
	const int64 Minutes = (Left % 3600) / 60;
	if (Days > 0)
	{
		return FString::Printf(TEXT("Wipe %d in %lldd %lldh %lldm"), WipeNumber + 1, Days, Hours, Minutes);
	}
	return FString::Printf(TEXT("Wipe %d in %lldh %lldm %llds"), WipeNumber + 1, Hours, Minutes, Left % 60);
}

void AVectraWorldState::ExportTeams(TArray<FVectraTeam>& OutTeams, TArray<FVectraSoloHero>& OutSolo) const
{
	OutTeams = Teams;
	OutSolo.Reset();
	for (const TPair<FString, uint8>& Pair : SoloHeroes)
	{
		FVectraSoloHero Solo;
		Solo.Id = Pair.Key;
		Solo.Hero = Pair.Value;
		OutSolo.Add(Solo);
	}
}

void AVectraWorldState::ImportTeams(const TArray<FVectraTeam>& InTeams, const TArray<FVectraSoloHero>& InSolo)
{
	Teams = InTeams;
	SoloHeroes.Reset();
	for (const FVectraSoloHero& Solo : InSolo)
	{
		SoloHeroes.Add(Solo.Id, Solo.Hero);
	}
	NextTeamId = 1;
	for (const FVectraTeam& Team : Teams)
	{
		NextTeamId = FMath::Max(NextTeamId, Team.Id + 1);
		for (const FVectraTeamMember& M : Team.Members)
		{
			KnownNames.Add(M.Id, M.Name);
		}
	}
	ForceNetUpdate();
}

// =====================================================================================
//  Map pings
// =====================================================================================

FString AVectraWorldState::PingKeyOf(const FString& PlayerId) const
{
	if (const FVectraTeam* Team = FindTeamOf(PlayerId))
	{
		return FString::Printf(TEXT("T%d"), Team->Id);
	}
	return PlayerId;
}

void AVectraWorldState::MovePings(const FString& FromKey, const FString& ToKey)
{
	if (FromKey == ToKey)
	{
		return;
	}

	TArray<FVectraMapPing> Moving;
	if (!Pings.RemoveAndCopyValue(FromKey, Moving))
	{
		return;
	}

	TArray<FVectraMapPing>& Target = Pings.FindOrAdd(ToKey);
	for (FVectraMapPing& Ping : Moving)
	{
		// the team keeps one base: the one already there wins
		if (Ping.Kind == 1 && Target.ContainsByPredicate([](const FVectraMapPing& P) { return P.Kind == 1; }))
		{
			continue;
		}
		Ping.Key = ToKey;
		Target.Add(Ping);
	}
	while (Target.Num() > MaxPings + 1)
	{
		const int32 Oldest = Target.IndexOfByPredicate([](const FVectraMapPing& P) { return P.Kind == 0; });
		Target.RemoveAt(Oldest == INDEX_NONE ? 0 : Oldest);
	}
}

void AVectraWorldState::AddPing(AShooterCharacter* Player, const FVector& Location, uint8 Kind)
{
	if (!HasAuthority() || !Player)
	{
		return;
	}

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(Player);
	if (Id.IsEmpty())
	{
		return;
	}
	const FString Key = PingKeyOf(Id);
	TArray<FVectraMapPing>& List = Pings.FindOrAdd(Key);

	FVectraMapPing Ping;
	Ping.Id = NextPingId++;
	Ping.Kind = Kind == 1 ? 1 : 0;
	Ping.Location = FVector(Location.X, Location.Y, 0.f);
	Ping.By = NameOf(Player);
	Ping.Key = Key;

	if (Ping.Kind == 1)
	{
		List.RemoveAll([](const FVectraMapPing& P) { return P.Kind == 1; });
	}
	else
	{
		int32 Count = 0;
		for (const FVectraMapPing& P : List)
		{
			Count += P.Kind == 0 ? 1 : 0;
		}
		if (Count >= MaxPings)
		{
			const int32 Oldest = List.IndexOfByPredicate([](const FVectraMapPing& P) { return P.Kind == 0; });
			if (Oldest != INDEX_NONE)
			{
				List.RemoveAt(Oldest);
			}
		}
	}
	List.Add(Ping);
	PushPings();

	// let the team know
	if (const FVectraTeam* Team = FindTeamOf(Id))
	{
		for (const FVectraTeamMember& M : Team->Members)
		{
			if (M.Id != Id)
			{
				if (AShooterCharacter* Other = FindCharacter(GetWorld(), M.Id))
				{
					Other->ClientNotice(Ping.Kind == 1 ? FString::Printf(TEXT("%s marked the base on the map"), *Ping.By) : FString::Printf(TEXT("%s pinged the map"), *Ping.By));
				}
			}
		}
	}
}

void AVectraWorldState::RemovePing(AShooterCharacter* Player, int32 PingId)
{
	if (!HasAuthority() || !Player)
	{
		return;
	}

	if (TArray<FVectraMapPing>* List = Pings.Find(PingKeyOf(UVectraBuildingSubsystem::GetPlayerId(Player))))
	{
		if (List->RemoveAll([PingId](const FVectraMapPing& P) { return P.Id == PingId; }) > 0)
		{
			PushPings();
		}
	}
}

TArray<FVectraMapPing> AVectraWorldState::GetPingsFor(const FString& PlayerId) const
{
	if (PlayerId.IsEmpty())
	{
		return TArray<FVectraMapPing>();
	}
	const TArray<FVectraMapPing>* List = Pings.Find(PingKeyOf(PlayerId));
	return List ? *List : TArray<FVectraMapPing>();
}

void AVectraWorldState::PushPings() const
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World)
	{
		return;
	}

	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		if (It->IsPlayerControlled())
		{
			It->SetTeamPings(GetPingsFor(UVectraBuildingSubsystem::GetPlayerId(*It)));
		}
	}
}

void AVectraWorldState::ExportPings(TArray<FVectraMapPing>& Out) const
{
	Out.Reset();
	for (const TPair<FString, TArray<FVectraMapPing>>& Pair : Pings)
	{
		for (FVectraMapPing Ping : Pair.Value)
		{
			Ping.Key = Pair.Key;
			Out.Add(Ping);
		}
	}
}

void AVectraWorldState::ImportPings(const TArray<FVectraMapPing>& In)
{
	Pings.Reset();
	NextPingId = 1;
	for (const FVectraMapPing& Ping : In)
	{
		if (!Ping.Key.IsEmpty())
		{
			Pings.FindOrAdd(Ping.Key).Add(Ping);
			NextPingId = FMath::Max(NextPingId, Ping.Id + 1);
		}
	}
	PushPings();
}

// =====================================================================================
//  Teammates on the map
// =====================================================================================

void AVectraWorldState::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(TeammateSpotsTimer, this, &AVectraWorldState::PushTeammateSpots, 1.f, true);
	}
}

void AVectraWorldState::PushTeammateSpots()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// who's where, by player id (players online and sleeping bodies)
	TMap<FString, AShooterCharacter*> ById;
	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		if (!It->IsDead() && !It->IsActorBeingDestroyed() && (It->IsPlayerControlled() || It->IsSleeping()))
		{
			const FString Id = UVectraBuildingSubsystem::GetPlayerId(*It);
			if (!Id.IsEmpty())
			{
				ById.Add(Id, *It);
			}
		}
	}

	TSet<AShooterCharacter*> OnTeams;
	for (const FVectraTeam& Team : Teams)
	{
		for (const FVectraTeamMember& Viewer : Team.Members)
		{
			AShooterCharacter* ViewerCharacter = ById.FindRef(Viewer.Id);
			if (!ViewerCharacter || !ViewerCharacter->IsPlayerControlled())
			{
				continue;
			}
			OnTeams.Add(ViewerCharacter);

			TArray<FVectraTeammateSpot> Spots;
			for (const FVectraTeamMember& Mate : Team.Members)
			{
				AShooterCharacter* MateCharacter = Mate.Id != Viewer.Id ? ById.FindRef(Mate.Id) : nullptr;
				if (!MateCharacter)
				{
					continue;
				}
				FVectraTeammateSpot& Spot = Spots.AddDefaulted_GetRef();
				Spot.Name = Mate.Name.IsEmpty() ? FString(TEXT("Teammate")) : Mate.Name;
				Spot.Location = MateCharacter->GetActorLocation();
				Spot.State = MateCharacter->IsSleeping() ? 2 : (MateCharacter->IsDowned() ? 1 : 0);
			}
			ViewerCharacter->SetTeammateSpots(Spots);
		}
	}

	// anyone not on a team sees nobody
	for (const TPair<FString, AShooterCharacter*>& Pair : ById)
	{
		if (!OnTeams.Contains(Pair.Value) && Pair.Value->GetTeammateSpots().Num() > 0)
		{
			Pair.Value->SetTeammateSpots(TArray<FVectraTeammateSpot>());
		}
	}
}
