// Vectra - server events: schedules them and announces them to everyone

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraEventManager.generated.h"

class AVectraServerEvent;

/** One kind of event and how often it runs */
USTRUCT()
struct FVectraEventSchedule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Events")
	TSubclassOf<AVectraServerEvent> EventClass;

	/** Seconds between the starts of two of these events */
	UPROPERTY(EditAnywhere, Category="Events", meta=(Units="s"))
	float IntervalSeconds = 7200.f;

	/** Seconds after the server starts before the first one */
	UPROPERTY(EditAnywhere, Category="Events", meta=(Units="s"))
	float FirstDelaySeconds = 1200.f;

	/** Each start is moved by up to this many seconds either way, so players can't set a watch by it */
	UPROPERTY(EditAnywhere, Category="Events", meta=(Units="s"))
	float RandomSpreadSeconds = 300.f;

	double NextStartTime = 0.0;
};

/**
 *  Lives on the server for the whole match (spawned by the game mode) and replicates to everyone.
 *  Starts each scheduled event when it's due (never two of the same kind at once) and carries
 *  the latest server-wide announcement for the HUD banner.
 *
 *  Adding a new event later: subclass AVectraServerEvent, then add it to Schedules
 *  (in BeginPlay below, or in a Blueprint subclass set as the game mode's EventManagerClass).
 *
 *  Config (DefaultGame.ini):
 *    [/Script/Vectra.VectraEventManager]
 *    CargoIntervalMinutes=120
 *    CargoFirstDelayMinutes=20
 */
UCLASS(config=Game)
class VECTRA_API AVectraEventManager : public AActor
{
	GENERATED_BODY()

public:

	AVectraEventManager();

	static AVectraEventManager* Get(const UObject* WorldContext);

	/** Jonah's call (2026-12-15): a cargo airship every 2 hours */
	UPROPERTY(Config, EditAnywhere, Category="Events", meta=(Units="min"))
	float CargoIntervalMinutes = 120.f;

	UPROPERTY(Config, EditAnywhere, Category="Events", meta=(Units="min"))
	float CargoFirstDelayMinutes = 20.f;

	UPROPERTY(EditAnywhere, Category="Events")
	TArray<FVectraEventSchedule> Schedules;

	/** Server: shows a message on everyone's screen */
	void Announce(const FString& Message);

	/** Server: starts an event of this class now (testing: the VectraCargoEvent console command) */
	AVectraServerEvent* StartEvent(TSubclassOf<AVectraServerEvent> EventClass);

	/** Latest announcement and when it was made (server time) */
	UPROPERTY(Replicated)
	FString Announcement;

	UPROPERTY(Replicated)
	float AnnouncementServerTime = -1000.f;

	/** The banner text, or empty once it has been up for a while */
	FString GetBannerText() const;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, every few seconds: start whatever is due */
	void CheckSchedule();

	FTimerHandle ScheduleTimer;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVectraServerEvent>> Running;
};
