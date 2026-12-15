// Vectra - the local player's profile: skin shop wallet, owned / equipped skins, name, mouse

#include "Menu/VectraProfileSubsystem.h"
#include "Menu/VectraProfileSave.h"
#include "Misc/DateTime.h"
#include "Combat/VectraHeroTypes.h"
#include "World/VectraWorldState.h"
#include "ShooterPlayerController.h"
#include "ShooterCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "Interfaces/OnlineIdentityInterface.h"

const FName UVectraProfileSubsystem::CoinsId(TEXT("Coins"));

namespace
{
	const TCHAR* ProfileSlot = TEXT("VectraProfile");

	/** Seconds between playtime checks */
	constexpr float PlaytimeStep = 5.f;

	FAutoConsoleCommandWithWorldAndArgs GiveCoinsCommand(
		TEXT("VectraGiveCoins"),
		TEXT("Dev: add coins to your local skin shop wallet. VectraGiveCoins 1000"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UVectraProfileSubsystem* Profile = UVectraProfileSubsystem::Get(World))
			{
				Profile->AddCoins(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1000);
			}
		}));
}

UVectraProfileSubsystem* UVectraProfileSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVectraProfileSubsystem>() : nullptr;
}

void UVectraProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// a dedicated server has no local player and no profile
	if (IsRunningDedicatedServer())
	{
		return;
	}

	Load();
	PlaytimeTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UVectraProfileSubsystem::TickPlaytime), PlaytimeStep);
}

void UVectraProfileSubsystem::Deinitialize()
{
	if (PlaytimeTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(PlaytimeTicker);
		PlaytimeTicker.Reset();
	}
	Save();
	Super::Deinitialize();
}

void UVectraProfileSubsystem::Load()
{
	if (UGameplayStatics::DoesSaveGameExist(ProfileSlot, 0))
	{
		Profile = Cast<UVectraProfileSave>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
	}

	if (!Profile)
	{
		Profile = Cast<UVectraProfileSave>(UGameplayStatics::CreateSaveGameObject(UVectraProfileSave::StaticClass()));
		Profile->Version = 2;
		Profile->Wallet.Add(CoinsId, StartingCoins);
		Save();
	}

	// version 1 kept only addresses
	if (Profile->Version < 2)
	{
		for (const FString& Address : Profile->RecentServers)
		{
			FVectraPlayedServer& Entry = Profile->PlayedServers.AddDefaulted_GetRef();
			Entry.Address = Address;
		}
		Profile->RecentServers.Reset();
		Profile->Version = 2;
		Save();
	}
}

void UVectraProfileSubsystem::Save()
{
	if (Profile)
	{
		UGameplayStatics::SaveGameToSlot(Profile, ProfileSlot, 0);
	}
}

// =====================================================================================
//  Wallet and skins
// =====================================================================================

int32 UVectraProfileSubsystem::GetCoins() const
{
	const int32* Coins = Profile ? Profile->Wallet.Find(CoinsId) : nullptr;
	return Coins ? *Coins : 0;
}

void UVectraProfileSubsystem::AddCoins(int32 Amount)
{
	if (!Profile)
	{
		return;
	}
	int32& Coins = Profile->Wallet.FindOrAdd(CoinsId);
	Coins = FMath::Max(0, Coins + Amount);
	Save();
	OnProfileChanged.Broadcast();
}

bool UVectraProfileSubsystem::OwnsSkin(FName SkinId) const
{
	const FVectraSkinRow* Row = VectraSkins::Find(SkinId);
	if (!Row)
	{
		return false;
	}
	return Row->bDefault || Row->Price <= 0 || (Profile && Profile->OwnedSkins.Contains(SkinId));
}

bool UVectraProfileSubsystem::BuySkin(FName SkinId, FText& OutReason)
{
	const FVectraSkinRow* Row = VectraSkins::Find(SkinId);
	if (!Profile || !Row || Row->bHiddenInShop)
	{
		OutReason = FText::FromString(TEXT("That skin isn't for sale."));
		return false;
	}
	if (OwnsSkin(SkinId))
	{
		OutReason = FText::FromString(TEXT("You already own it."));
		return false;
	}
	if (GetCoins() < Row->Price)
	{
		OutReason = FText::FromString(FString::Printf(TEXT("Not enough %s (%d more needed)."), *CurrencyName, Row->Price - GetCoins()));
		return false;
	}

	Profile->Wallet.FindOrAdd(CoinsId) -= Row->Price;
	Profile->OwnedSkins.AddUnique(SkinId);
	Save();
	OnProfileChanged.Broadcast();
	return true;
}

bool UVectraProfileSubsystem::EquipSkin(FName SkinId)
{
	const FVectraSkinRow* Row = VectraSkins::Find(SkinId);
	if (!Profile || !Row || !OwnsSkin(SkinId))
	{
		return false;
	}

	FVectraEquippedSkin* Entry = Profile->Equipped.FindByPredicate([Row](const FVectraEquippedSkin& E) { return E.Hero == Row->Hero; });
	if (!Entry)
	{
		Entry = &Profile->Equipped.AddDefaulted_GetRef();
		Entry->Hero = Row->Hero;
	}
	Entry->SkinId = SkinId;
	Save();
	OnProfileChanged.Broadcast();
	return true;
}

FName UVectraProfileSubsystem::GetEquippedSkin(uint8 Hero) const
{
	if (Profile)
	{
		for (const FVectraEquippedSkin& E : Profile->Equipped)
		{
			// a skin removed from the catalog (or sold back) falls back to the default
			if (E.Hero == Hero && OwnsSkin(E.SkinId))
			{
				return E.SkinId;
			}
		}
	}
	return VectraSkins::GetDefaultSkin(Hero);
}

TArray<FVectraEquippedSkin> UVectraProfileSubsystem::GetEquippedList() const
{
	TArray<FVectraEquippedSkin> Out;
	for (uint8 Hero = VectraHeroes::Vex; Hero < VectraHeroes::Count; ++Hero)
	{
		FVectraEquippedSkin& E = Out.AddDefaulted_GetRef();
		E.Hero = Hero;
		E.SkinId = GetEquippedSkin(Hero);
	}
	return Out;
}

// =====================================================================================
//  Name and settings
// =====================================================================================

FString UVectraProfileSubsystem::GetPlayerName() const
{
	if (Profile && !Profile->PlayerName.IsEmpty())
	{
		return Profile->PlayerName;
	}

	// with Steam: the Steam name
	const IOnlineSubsystem* OSS = Online::GetSubsystem(GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	if (OSS && OSS->GetSubsystemName() == STEAM_SUBSYSTEM && OSS->GetIdentityInterface().IsValid())
	{
		const FString SteamName = OSS->GetIdentityInterface()->GetPlayerNickname(0);
		if (!SteamName.IsEmpty())
		{
			return SteamName.Left(20);
		}
	}
	return FPlatformProcess::ComputerName();
}

void UVectraProfileSubsystem::SetPlayerName(const FString& Name)
{
	if (!Profile)
	{
		return;
	}

	// what the server accepts in a travel URL: no separators, 20 characters
	FString Clean = Name.TrimStartAndEnd().Left(20);
	for (TCHAR& C : Clean)
	{
		if (C == TEXT('?') || C == TEXT('=') || C == TEXT('#'))
		{
			C = TEXT('_');
		}
	}
	Profile->PlayerName = Clean;
	Save();
	OnProfileChanged.Broadcast();
}

float UVectraProfileSubsystem::GetMouseSensitivity() const
{
	return Profile ? Profile->MouseSensitivity : 1.f;
}

void UVectraProfileSubsystem::SetMouseSensitivity(float Value)
{
	if (Profile)
	{
		Profile->MouseSensitivity = FMath::Clamp(Value, 0.1f, 5.f);
		Save();
	}
}

const TArray<FVectraPlayedServer>& UVectraProfileSubsystem::GetPlayedServers() const
{
	static const TArray<FVectraPlayedServer> Empty;
	return Profile ? Profile->PlayedServers : Empty;
}

bool UVectraProfileSubsystem::HasPlayedOn(const FString& Address) const
{
	return Profile && !Address.IsEmpty() && Profile->PlayedServers.ContainsByPredicate([&Address](const FVectraPlayedServer& S) { return S.Address == Address; });
}

void UVectraProfileSubsystem::AddPlayedServer(const FString& Address, const FString& Name)
{
	if (!Profile || Address.IsEmpty())
	{
		return;
	}

	FVectraPlayedServer Entry;
	Entry.Address = Address;
	Entry.Name = Name;
	const int32 Old = Profile->PlayedServers.IndexOfByPredicate([&Address](const FVectraPlayedServer& S) { return S.Address == Address; });
	if (Old != INDEX_NONE)
	{
		if (Entry.Name.IsEmpty())
		{
			Entry.Name = Profile->PlayedServers[Old].Name;
		}
		Profile->PlayedServers.RemoveAt(Old);
	}
	Entry.LastJoinedUnix = FDateTime::UtcNow().ToUnixTimestamp();
	Profile->PlayedServers.Insert(Entry, 0);
	if (Profile->PlayedServers.Num() > 30)
	{
		Profile->PlayedServers.SetNum(30);
	}
	Save();
}

// =====================================================================================
//  Earning coins by playing
// =====================================================================================

bool UVectraProfileSubsystem::TickPlaytime(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!Profile || !World)
	{
		return true;
	}

	// only time on a server counts (menu, dead / respawn screens don't), and not in the editor's solo play
	const ENetMode Mode = World->GetNetMode();
	if (Mode != NM_Client && Mode != NM_ListenServer)
	{
		return true;
	}

	const AShooterPlayerController* PC = Cast<AShooterPlayerController>(GI->GetFirstLocalPlayerController(World));
	const AShooterCharacter* Character = PC ? Cast<AShooterCharacter>(PC->GetPawn()) : nullptr;
	if (!Character || Character->IsDead())
	{
		return true;
	}

	bool bChanged = false;

	// time played
	Profile->UnpaidPlaySeconds += DeltaTime;
	const float PayoutSeconds = FMath::Max(60.f, PayoutMinutes * 60.f);
	while (Profile->UnpaidPlaySeconds >= PayoutSeconds)
	{
		Profile->UnpaidPlaySeconds -= PayoutSeconds;
		Profile->Wallet.FindOrAdd(CoinsId) += CoinsPerPayout;
		bChanged = true;
	}

	// once per wipe: this server + wipe number
	if (const AVectraWorldState* State = AVectraWorldState::Get(World))
	{
		const FString Server = (Mode == NM_ListenServer) ? FString(TEXT("hosted")) : FString::Printf(TEXT("%s:%d"), *World->URL.Host, World->URL.Port);
		const FString Key = FString::Printf(TEXT("%s|%d"), *Server, State->WipeNumber);
		if (Profile->CurrentWipeKey != Key)
		{
			Profile->CurrentWipeKey = Key;
			Profile->CurrentWipeSeconds = 0.f;
		}
		Profile->CurrentWipeSeconds += DeltaTime;

		if (Profile->CurrentWipeSeconds >= WipeBonusMinutes * 60.f && !Profile->PaidWipes.Contains(Key))
		{
			Profile->PaidWipes.Add(Key);
			if (Profile->PaidWipes.Num() > 200)
			{
				Profile->PaidWipes.RemoveAt(0, Profile->PaidWipes.Num() - 200);
			}
			Profile->Wallet.FindOrAdd(CoinsId) += WipeBonusCoins;
			bChanged = true;
		}
	}

	// write the unpaid time now and then so a crash doesn't lose much
	static float SinceSave = 0.f;
	SinceSave += DeltaTime;
	if (bChanged || SinceSave >= 60.f)
	{
		SinceSave = 0.f;
		Save();
	}
	if (bChanged)
	{
		OnProfileChanged.Broadcast();
	}
	return true;
}
