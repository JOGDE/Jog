// Vectra - saves the world (bases, boxes, bags, players, teams) and runs the weekly wipe

#include "World/VectraSaveSubsystem.h"
#include "World/VectraWorldSave.h"
#include "World/VectraWorldState.h"
#include "Building/VectraBuildingPiece.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Building/VectraLock.h"
#include "Crafting/VectraDeployable.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraLootContainer.h"
#include "Survival/VectraSurvivalComponent.h"
#include "ShooterCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "Menu/VectraMenuGameMode.h"
#include "GameFramework/WorldSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogVectraSave, Log, All);

namespace
{
	void CopySlots(const UVectraInventoryComponent* Inventory, TArray<FVectraItemStack>& Out)
	{
		Out.Reset();
		if (Inventory)
		{
			Out = Inventory->GetSlots();
		}
	}

	void RestoreSlots(UVectraInventoryComponent* Inventory, const TArray<FVectraItemStack>& In)
	{
		if (!Inventory)
		{
			return;
		}
		Inventory->ClearAll();
		for (int32 i = 0; i < In.Num(); ++i)
		{
			if (Inventory->IsValidSlot(i) && !In[i].IsEmpty())
			{
				Inventory->SetSlot(i, In[i]);
			}
		}
	}

	UVectraSaveSubsystem* GetSaveSubsystem(UWorld* World)
	{
		return World ? World->GetSubsystem<UVectraSaveSubsystem>() : nullptr;
	}

	FAutoConsoleCommandWithWorld SaveNowCommand(
		TEXT("Vectra.SaveNow"),
		TEXT("Server: write the world save now"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UVectraSaveSubsystem* Save = GetSaveSubsystem(World))
			{
				Save->SaveNow();
			}
		}));

	FAutoConsoleCommandWithWorld WipeNowCommand(
		TEXT("Vectra.WipeNow"),
		TEXT("Server: wipe the world now (bases, boxes, bags, saved players, teams)"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UVectraSaveSubsystem* Save = GetSaveSubsystem(World))
			{
				Save->WipeNow();
			}
		}));
}

bool UVectraSaveSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UVectraSaveSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}

	// the main menu (Lvl_MainMenu, VectraMenuGameMode) has no world to save, and must never write one
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World)
	{
		return true;
	}
	if (FPackageName::GetShortName(UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())).StartsWith(TEXT("Lvl_MainMenu")))
	{
		return false;
	}
	const AWorldSettings* Settings = World->GetWorldSettings(false, false);
	return !(Settings && Settings->DefaultGameMode && Settings->DefaultGameMode->IsChildOf(AVectraMenuGameMode::StaticClass()));
}

bool UVectraSaveSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

bool UVectraSaveSubsystem::CanWriteSave() const
{
	const UWorld* World = GetWorld();
	return IsServerWorld() && (bSaveInEditor || !World->IsPlayInEditor());
}

FString UVectraSaveSubsystem::GetSlotName() const
{
	// one save per server; the map changes every wipe, so the name doesn't include it
	return TEXT("VectraWorld");
}

FString UVectraSaveSubsystem::GetWipeMap(int32 Wipe) const
{
	// only maps that actually exist count (the copies are made in the editor with vectra_make_wipe_maps.py)
	TArray<FString> Existing;
	for (const FString& Map : WipeMaps)
	{
		if (FPackageName::DoesPackageExist(Map))
		{
			Existing.Add(Map);
		}
		else
		{
			UE_LOG(LogVectraSave, Warning, TEXT("Wipe map %s doesn't exist yet (run Tools/WorldGen/vectra_make_wipe_maps.py in the editor)"), *Map);
		}
	}
	if (Existing.Num() == 0)
	{
		return FString();
	}
	return Existing[(FMath::Max(1, Wipe) - 1) % Existing.Num()];
}

void UVectraSaveSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!IsServerWorld())
	{
		return;
	}

	EnsureLoaded();

	// a restarted server comes up on its default map: if this wipe uses another one, go there first
	// (not in the editor, where you test whatever map is open)
	if (!InWorld.IsPlayInEditor())
	{
		const FString Expected = GetWipeMap(Data->WipeNumber);
		const FString Current = UWorld::RemovePIEPrefix(InWorld.GetOutermost()->GetName());
		if (!Expected.IsEmpty() && Expected != Current && WipeMaps.Contains(Current))   // test maps stay put
		{
			UE_LOG(LogVectraSave, Log, TEXT("Wipe %d plays on %s, not %s: travelling"), Data->WipeNumber, *Expected, *Current);
			bWiping = true;   // nothing from this world gets saved over the real one
			InWorld.GetTimerManager().SetTimer(WipeTravelTimer, this, &UVectraSaveSubsystem::TravelAfterWipe, 1.f, false);
			return;
		}
	}

	// the replicated world info (teams, wipe timer)
	AVectraWorldState* State = AVectraWorldState::Get(&InWorld);
	if (!State)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		State = InWorld.SpawnActor<AVectraWorldState>(AVectraWorldState::StaticClass(), FTransform::Identity, Params);
	}
	if (State)
	{
		// saves from before the start time was recorded: assume the wipe started a week before it ends
		if (Data->WipeStartUnix <= 0 && Data->WipeEndUnix > 0)
		{
			Data->WipeStartUnix = FMath::Min<int64>(Data->WipeEndUnix - 7 * 86400, FDateTime::UtcNow().ToUnixTimestamp());
		}
		State->WipeNumber = Data->WipeNumber;
		State->WipeEndUnix = Data->WipeEndUnix;
		State->WipeStartUnix = Data->WipeStartUnix;
		State->ImportTeams(Data->Teams, Data->SoloHeroes);
		State->ImportPings(Data->MapPings);
	}

	SpawnSavedWorld();

	// players who were already in (the editor host) get their character back
	for (TActorIterator<AShooterCharacter> It(&InWorld); It; ++It)
	{
		It->SyncHeroFromWorldState();
	}

	InWorld.GetTimerManager().SetTimer(AutosaveTimer, FTimerDelegate::CreateUObject(this, &UVectraSaveSubsystem::SaveNow, true), FMath::Max(30.f, AutosaveInterval), true);
	InWorld.GetTimerManager().SetTimer(WipeCheckTimer, this, &UVectraSaveSubsystem::CheckWipe, 30.f, true);
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UVectraSaveSubsystem::OnWorldTearDown);
}

void UVectraSaveSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	Super::Deinitialize();
}

void UVectraSaveSubsystem::EnsureLoaded()
{
	if (bLoaded)
	{
		return;
	}
	bLoaded = true;

	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();

	if (CanWriteSave() && UGameplayStatics::DoesSaveGameExist(GetSlotName(), 0))
	{
		Data = Cast<UVectraWorldSave>(UGameplayStatics::LoadGameFromSlot(GetSlotName(), 0));
	}

	if (!Data)
	{
		Data = NewObject<UVectraWorldSave>(this);
		Data->WipeNumber = 1;
		Data->WipeEndUnix = ComputeNextWipe(Now);
		Data->WipeStartUnix = Now;
		UE_LOG(LogVectraSave, Log, TEXT("No world save: starting wipe 1"));
		return;
	}

	// the server was off when the wipe time passed: start fresh
	if (Data->WipeEndUnix > 0 && Now >= Data->WipeEndUnix)
	{
		const int32 Next = Data->WipeNumber + 1;
		Data = NewObject<UVectraWorldSave>(this);
		Data->WipeNumber = Next;
		Data->WipeEndUnix = ComputeNextWipe(Now);
		Data->WipeStartUnix = Now;
		UE_LOG(LogVectraSave, Log, TEXT("Wipe time passed while the server was off: starting wipe %d"), Next);
		if (CanWriteSave())
		{
			UGameplayStatics::SaveGameToSlot(Data, GetSlotName(), 0);
		}
		return;
	}

	UE_LOG(LogVectraSave, Log, TEXT("Loaded world save: wipe %d, %d pieces, %d deployables, %d players"),
		Data->WipeNumber, Data->Pieces.Num(), Data->Deployables.Num(), Data->Players.Num());
}

int64 UVectraSaveSubsystem::ComputeNextWipe(int64 FromUnix) const
{
	const FDateTime From = FDateTime::FromUnixTimestamp(FromUnix);
	FDateTime Candidate(From.GetYear(), From.GetMonth(), From.GetDay(), FMath::Clamp(WipeHourUtc, 0, 23));

	const int32 TargetDay = FMath::Clamp(WipeDayOfWeek, 0, 6);
	for (int32 i = 0; i < 8; ++i)
	{
		if (static_cast<int32>(Candidate.GetDayOfWeek()) == TargetDay && Candidate > From)
		{
			break;
		}
		Candidate += FTimespan::FromDays(1);
	}

	// don't start a wipe that only lasts a day or two
	if ((Candidate - From).GetTotalHours() < MinWipeHours)
	{
		Candidate += FTimespan::FromDays(7);
	}
	return Candidate.ToUnixTimestamp();
}

// =====================================================================================
//  Loading the world
// =====================================================================================

void UVectraSaveSubsystem::SpawnSavedWorld()
{
	UWorld* World = GetWorld();
	if (bWorldSpawned || !World || !Data)
	{
		return;
	}
	bWorldSpawned = true;

	// building pieces first, so the deployables standing on them have a floor
	for (const FVectraSavedPiece& Saved : Data->Pieces)
	{
		const FTransform Transform = UVectraBuildingSubsystem::PieceTransform(Saved.Placement);
		AVectraBuildingPiece* Piece = World->SpawnActorDeferred<AVectraBuildingPiece>(AVectraBuildingPiece::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Piece)
		{
			continue;
		}

		Piece->InitFromPlacement(Saved.Placement, Saved.PlacedBy);
		Piece->Grade = static_cast<EVectraBuildGrade>(Saved.Grade);
		Piece->Health = Piece->GetMaxHealth();
		Piece->AuthorizedPlayers = Saved.Authorized;
		Piece->FinishSpawning(Transform);

		Piece->SetHealthDirect(Saved.Health);
		if (Saved.bDoorOpen)
		{
			Piece->SetDoorOpen(true);
		}
		if (Saved.Lock.HasLock())
		{
			Piece->GetLockState() = Saved.Lock;
			Piece->OnLockChanged();
		}
		RestoreSlots(Piece->GetUpkeepInventory(), Saved.Items);
	}

	for (const FVectraSavedDeployable& Saved : Data->Deployables)
	{
		const FVectraDeployableInfo* Info = VectraCrafting::GetDeployable(Saved.Item);
		if (!Info || !Info->Class)
		{
			continue;
		}

		AActor* Actor = World->SpawnActorDeferred<AActor>(Info->Class, Saved.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Actor)
		{
			continue;
		}

		IVectraDeployable* Deployable = Cast<IVectraDeployable>(Actor);
		if (Deployable)
		{
			Deployable->InitDeployed(Saved.Variant, FString());
		}
		Actor->FinishSpawning(Saved.Transform);

		if (Deployable)
		{
			Deployable->SetDeployHealth(Saved.Health);
			Deployable->ReadSaveExtra(Saved.Extra);
		}
		if (IVectraLockable* Lockable = Cast<IVectraLockable>(Actor))
		{
			if (Saved.Lock.HasLock())
			{
				Lockable->GetLockState() = Saved.Lock;
				Lockable->OnLockChanged();
			}
		}
		if (AVectraLootContainer* Container = Cast<AVectraLootContainer>(Actor))
		{
			RestoreSlots(Container->GetInventory(), Saved.Items);
		}
	}

	SpawnSleepers();
}

void UVectraSaveSubsystem::SpawnSleepers()
{
	UWorld* World = GetWorld();
	AGameModeBase* GM = World ? World->GetAuthGameMode() : nullptr;
	if (!GM || !Data)
	{
		return;
	}

	UClass* BodyClass = GM->GetDefaultPawnClassForController(nullptr);
	if (!BodyClass || !BodyClass->IsChildOf(AShooterCharacter::StaticClass()))
	{
		UE_LOG(LogVectraSave, Warning, TEXT("No character class for sleepers: logged-off players will be restored when they rejoin instead"));
		return;
	}

	// players already in (the editor host) keep their own body
	TSet<FString> Present;
	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		const FString Id = UVectraBuildingSubsystem::GetPlayerId(*It);
		if (!Id.IsEmpty())
		{
			Present.Add(Id);
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Count = 0;
	for (const FVectraSavedPlayer& Record : Data->Players)
	{
		if (Record.Id.IsEmpty() || Present.Contains(Record.Id))
		{
			continue;
		}

		const FTransform Transform(FRotator(0.f, Record.Yaw, 0.f), Record.Location);
		if (AShooterCharacter* Sleeper = World->SpawnActor<AShooterCharacter>(BodyClass, Transform, Params))
		{
			ApplyPlayerRecord(Sleeper, Record);
			Sleeper->EnterSleep(Record.Id, Record.Name);
			Present.Add(Record.Id);
			++Count;
		}
	}

	UE_LOG(LogVectraSave, Log, TEXT("Spawned %d sleeping players"), Count);
}

// =====================================================================================
//  Saving
// =====================================================================================

void UVectraSaveSubsystem::FillPlayer(const AShooterCharacter* Character, FVectraSavedPlayer& Out)
{
	Out.Id = UVectraBuildingSubsystem::GetPlayerId(Character);
	const APlayerState* PS = Character->GetPlayerState();
	Out.Name = PS ? PS->GetPlayerName() : Character->GetSleeperName();
	Out.Location = Character->GetActorLocation();
	Out.Yaw = Character->GetController() ? Character->GetController()->GetControlRotation().Yaw : Character->GetActorRotation().Yaw;
	Out.Health = Character->GetHealth();
	if (const UVectraSurvivalComponent* Survival = Character->GetSurvivalComponent())
	{
		Out.Calories = Survival->GetCalories();
		Out.Water = Survival->GetWater();
	}
	CopySlots(Character->GetInventory(), Out.Items);
	CopySlots(Character->GetWearInventory(), Out.Wear);
}

void UVectraSaveSubsystem::CapturePlayer(const AShooterCharacter* Character)
{
	if (!IsServerWorld() || !Character || Character->IsDead() || bWiping)
	{
		return;
	}
	EnsureLoaded();

	FVectraSavedPlayer Record;
	FillPlayer(Character, Record);
	if (Record.Id.IsEmpty())
	{
		return;
	}

	ForgetPlayer(Record.Id);
	Data->Players.Add(Record);
}

void UVectraSaveSubsystem::ForgetPlayer(const FString& PlayerId)
{
	if (Data && !PlayerId.IsEmpty())
	{
		Data->Players.RemoveAll([&PlayerId](const FVectraSavedPlayer& P) { return P.Id == PlayerId; });
	}
}

bool UVectraSaveSubsystem::RestorePlayer(AShooterCharacter* Character)
{
	if (!IsServerWorld() || !Character)
	{
		return false;
	}
	EnsureLoaded();

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(Character);
	const FVectraSavedPlayer* Record = Data->Players.FindByPredicate([&Id](const FVectraSavedPlayer& P) { return P.Id == Id; });
	if (!Record || Id.IsEmpty())
	{
		return false;
	}

	ApplyPlayerRecord(Character, *Record);
	UE_LOG(LogVectraSave, Log, TEXT("Restored player %s"), *Id);
	return true;
}

void UVectraSaveSubsystem::ApplyPlayerRecord(AShooterCharacter* Character, const FVectraSavedPlayer& Rec)
{
	const FVectraSavedPlayer* Record = &Rec;
	Character->TeleportTo(Record->Location, FRotator(0.f, Record->Yaw, 0.f), false, true);
	if (AController* Controller = Character->GetController())
	{
		Controller->SetControlRotation(FRotator(0.f, Record->Yaw, 0.f));
	}

	Character->SetHealthDirect(Record->Health);
	if (UVectraSurvivalComponent* Survival = Character->GetSurvivalComponent())
	{
		Survival->SetValues(Record->Calories, Record->Water);
	}
	RestoreSlots(Character->GetInventory(), Record->Items);
	RestoreSlots(Character->GetWearInventory(), Record->Wear);
}

void UVectraSaveSubsystem::CaptureWorld()
{
	UWorld* World = GetWorld();
	if (!World || !Data)
	{
		return;
	}

	Data->Pieces.Reset();
	for (TActorIterator<AVectraBuildingPiece> It(World); It; ++It)
	{
		AVectraBuildingPiece* Piece = *It;
		if (!IsValid(Piece) || Piece->IsActorBeingDestroyed())
		{
			continue;
		}

		FVectraSavedPiece& Saved = Data->Pieces.AddDefaulted_GetRef();
		Saved.Placement = Piece->GetPlacement();
		Saved.Grade = static_cast<uint8>(Piece->Grade);
		Saved.Health = Piece->Health;
		Saved.PlacedBy = Piece->PlacedBy;
		Saved.bDoorOpen = Piece->bDoorOpen;
		Saved.Authorized = Piece->AuthorizedPlayers;
		Saved.Lock = Piece->GetLockStateConst();
		CopySlots(Piece->GetUpkeepInventory(), Saved.Items);
	}

	Data->Deployables.Reset();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		const IVectraDeployable* Deployable = Cast<IVectraDeployable>(Actor);
		if (!Deployable || !IsValid(Actor) || Actor->IsActorBeingDestroyed() || Deployable->GetDeployItem().IsNone())
		{
			continue;
		}

		FVectraSavedDeployable& Saved = Data->Deployables.AddDefaulted_GetRef();
		Saved.Item = Deployable->GetDeployItem();
		Saved.Variant = Deployable->GetDeployVariant();
		Saved.Transform = Actor->GetActorTransform();
		Saved.Health = Deployable->GetDeployHealth();
		Deployable->WriteSaveExtra(Saved.Extra);
		if (const IVectraLockable* Lockable = Cast<IVectraLockable>(Actor))
		{
			Saved.Lock = Lockable->GetLockStateConst();
		}
		if (const AVectraLootContainer* Container = Cast<AVectraLootContainer>(Actor))
		{
			CopySlots(Container->GetInventory(), Saved.Items);
		}
	}

	// everyone online and every sleeping body is saved where they stand
	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		if ((It->IsPlayerControlled() || It->IsSleeping()) && !It->IsDead())
		{
			CapturePlayer(*It);
		}
	}

	if (const AVectraWorldState* State = AVectraWorldState::Get(World))
	{
		State->ExportTeams(Data->Teams, Data->SoloHeroes);
		State->ExportPings(Data->MapPings);
	}
}

void UVectraSaveSubsystem::SaveNow(bool bAsync)
{
	if (!CanWriteSave() || bWiping)
	{
		return;
	}
	EnsureLoaded();
	CaptureWorld();

	if (bAsync)
	{
		UGameplayStatics::AsyncSaveGameToSlot(Data, GetSlotName(), 0);
	}
	else
	{
		UGameplayStatics::SaveGameToSlot(Data, GetSlotName(), 0);
	}
	UE_LOG(LogVectraSave, Log, TEXT("Saved world: %d pieces, %d deployables, %d players"), Data->Pieces.Num(), Data->Deployables.Num(), Data->Players.Num());
}

void UVectraSaveSubsystem::OnWorldTearDown(UWorld* World)
{
	if (World == GetWorld())
	{
		SaveNow(false);
	}
}

// =====================================================================================
//  Weekly wipe
// =====================================================================================

void UVectraSaveSubsystem::CheckWipe()
{
	if (bWiping || !Data || Data->WipeEndUnix <= 0)
	{
		return;
	}

	const int64 Left = Data->WipeEndUnix - FDateTime::UtcNow().ToUnixTimestamp();

	// warn everyone in the last 10 minutes
	if (Left > 0 && Left <= 600 && Left > 570)
	{
		for (TActorIterator<AShooterCharacter> It(GetWorld()); It; ++It)
		{
			It->ClientNotice(TEXT("The world wipes in 10 minutes"));
		}
	}

	if (Left <= 0)
	{
		WipeNow();
	}
}

void UVectraSaveSubsystem::WipeNow()
{
	UWorld* World = GetWorld();
	if (!IsServerWorld() || bWiping || !World)
	{
		return;
	}
	EnsureLoaded();

	const int32 Next = Data->WipeNumber + 1;
	Data = NewObject<UVectraWorldSave>(this);
	Data->WipeNumber = Next;
	Data->WipeEndUnix = ComputeNextWipe(FDateTime::UtcNow().ToUnixTimestamp());
	Data->WipeStartUnix = FDateTime::UtcNow().ToUnixTimestamp();
	if (CanWriteSave())
	{
		UGameplayStatics::SaveGameToSlot(Data, GetSlotName(), 0);
	}
	UE_LOG(LogVectraSave, Log, TEXT("WIPE: starting wipe %d"), Next);

	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		It->ClientNotice(FString::Printf(TEXT("WIPE! Wipe %d starts now"), Next));
	}

	if (World->IsPlayInEditor())
	{
		// the editor can't change maps mid-session: clear the world in place instead
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->IsA<AVectraBuildingPiece>() || Cast<IVectraDeployable>(*It))
			{
				It->Destroy();
			}
		}
		if (AVectraWorldState* State = AVectraWorldState::Get(World))
		{
			State->WipeNumber = Data->WipeNumber;
			State->WipeEndUnix = Data->WipeEndUnix;
			State->WipeStartUnix = Data->WipeStartUnix;
			State->ImportTeams(TArray<FVectraTeam>(), TArray<FVectraSoloHero>());
			State->ImportPings(TArray<FVectraMapPing>());
			State->ForceNetUpdate();
		}
		for (TActorIterator<AShooterCharacter> It(World); It; ++It)
		{
			It->SyncHeroFromWorldState();
		}
		return;
	}

	// a real server: nothing more is saved from this world, and the next map loads in a few seconds
	bWiping = true;
	World->GetTimerManager().SetTimer(WipeTravelTimer, this, &UVectraSaveSubsystem::TravelAfterWipe, 8.f, false);
}

void UVectraSaveSubsystem::TravelAfterWipe()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FString Map = Data ? GetWipeMap(Data->WipeNumber) : FString();
	if (Map.IsEmpty())
	{
		Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	}

	UE_LOG(LogVectraSave, Log, TEXT("WIPE: travelling to %s"), *Map);
	World->ServerTravel(Map + (World->GetNetMode() == NM_ListenServer ? TEXT("?listen") : TEXT("")), true);
}
