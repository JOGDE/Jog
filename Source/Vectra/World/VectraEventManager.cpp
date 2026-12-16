// Vectra - server events: schedules them and announces them to everyone

#include "World/VectraEventManager.h"
#include "Audio/VectraSound.h"
#include "World/VectraServerEvent.h"
#include "World/VectraCargoAirship.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AVectraEventManager::AVectraEventManager()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(1.f);
}

AVectraEventManager* AVectraEventManager::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AVectraEventManager> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AVectraEventManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraEventManager, Announcement);
	DOREPLIFETIME(AVectraEventManager, AnnouncementServerTime);
}

void AVectraEventManager::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	// the cargo airship is always on the list; more events get added here
	if (!Schedules.ContainsByPredicate([](const FVectraEventSchedule& S) { return S.EventClass && S.EventClass->IsChildOf(AVectraCargoAirship::StaticClass()); }))
	{
		FVectraEventSchedule Cargo;
		Cargo.EventClass = AVectraCargoAirship::StaticClass();
		Cargo.IntervalSeconds = FMath::Max(CargoIntervalMinutes, 1.f) * 60.f;
		Cargo.FirstDelaySeconds = FMath::Max(CargoFirstDelayMinutes, 0.f) * 60.f;
		Schedules.Add(Cargo);
	}

	const double Now = GetWorld()->GetTimeSeconds();
	for (FVectraEventSchedule& S : Schedules)
	{
		S.NextStartTime = Now + S.FirstDelaySeconds + FMath::FRandRange(-S.RandomSpreadSeconds, S.RandomSpreadSeconds) * 0.5;
	}

	GetWorldTimerManager().SetTimer(ScheduleTimer, this, &AVectraEventManager::CheckSchedule, 5.f, true);
}

void AVectraEventManager::CheckSchedule()
{
	const double Now = GetWorld()->GetTimeSeconds();
	Running.RemoveAll([](const TObjectPtr<AVectraServerEvent>& E) { return !IsValid(E); });

	for (FVectraEventSchedule& S : Schedules)
	{
		if (!S.EventClass || Now < S.NextStartTime)
		{
			continue;
		}

		S.NextStartTime = Now + S.IntervalSeconds + FMath::FRandRange(-S.RandomSpreadSeconds, S.RandomSpreadSeconds);

		// one of each kind at a time
		const bool bAlreadyRunning = Running.ContainsByPredicate([&S](const TObjectPtr<AVectraServerEvent>& E) { return E->IsA(S.EventClass); });
		if (!bAlreadyRunning)
		{
			StartEvent(S.EventClass);
		}
	}
}

AVectraServerEvent* AVectraEventManager::StartEvent(TSubclassOf<AVectraServerEvent> EventClass)
{
	if (!HasAuthority() || !EventClass)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVectraServerEvent* Event = GetWorld()->SpawnActor<AVectraServerEvent>(EventClass, FTransform::Identity, Params);
	if (Event)
	{
		Running.Add(Event);
		Event->StartEvent();
	}

	// an event that couldn't start (no landing spot...) destroys itself straight away
	return IsValid(Event) ? Event : nullptr;
}

void AVectraEventManager::Announce(const FString& Message)
{
	if (!HasAuthority())
	{
		return;
	}

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	Announcement = Message;
	AnnouncementServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	ForceNetUpdate();

	// the whole server hears the announcement chime (2D)
	VectraSound::Broadcast(this, TEXT("Event_Announce"), FVector::ZeroVector);
	UE_LOG(LogTemp, Log, TEXT("[Vectra event] %s"), *Message);
}

FString AVectraEventManager::GetBannerText() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const float Now = GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.f);
	return (Now - AnnouncementServerTime) < 12.f ? Announcement : FString();
}
