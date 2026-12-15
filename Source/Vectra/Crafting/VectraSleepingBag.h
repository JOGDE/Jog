// Vectra - sleeping bags (respawn points) and Patch's respawn beacon

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Inventory/VectraInteractable.h"
#include "Crafting/VectraDeployable.h"
#include "VectraSleepingBag.generated.h"

class AShooterCharacter;
class UInstancedStaticMeshComponent;

/** One line of the death screen's "respawn at" list */
USTRUCT()
struct FVectraRespawnOption
{
	GENERATED_BODY()

	UPROPERTY()
	int32 BagId = 0;

	UPROPERTY()
	FString Name;

	/** Seconds until it can be used, when the list was sent */
	UPROPERTY()
	int32 ReadyInSeconds = 0;

	UPROPERTY()
	int32 DistanceMeters = 0;
};

/**
 *  Place it, and when you die you can choose to wake up on it instead of a random beach.
 *  Each bag has a 5 minute cooldown after you respawn on it.
 *  Patch's respawn beacon is the same thing for the whole team: one use, gone after 3 minutes.
 */
UCLASS()
class VECTRA_API AVectraSleepingBag : public AActor, public IVectraInteractable, public IVectraDeployable
{
	GENERATED_BODY()

public:

	AVectraSleepingBag();

	static constexpr float RespawnCooldown = 300.f;
	static constexpr float BeaconLifetime = 180.f;

	/** Server: Patch's ultimate */
	static AVectraSleepingBag* SpawnBeacon(AShooterCharacter* Owner, const FTransform& Transform);

	static AVectraSleepingBag* FindById(UWorld* World, int32 BagId);

	/** Server: every bag and beacon this player may wake up on, closest first */
	static void GetRespawnOptions(UWorld* World, const FString& PlayerId, const FVector& From, TArray<FVectraRespawnOption>& Out);

	/** Server: may this player respawn here right now? */
	bool CanRespawn(const FString& PlayerId) const;

	/** Server: seconds left on the cooldown */
	int32 GetCooldownLeft() const;

	/** Server: someone woke up here */
	void MarkUsed();

	/** Where to put a player who wakes up here */
	FTransform GetSpawnTransform() const;

	int32 GetBagId() const { return BagId; }
	const FString& GetOwnerId() const { return OwnerId; }
	bool IsBeacon() const { return bBeacon; }

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;

	//~ IVectraDeployable
	virtual FName GetDeployItem() const override { return bBeacon ? NAME_None : FName(TEXT("sleeping_bag")); }
	virtual float GetDeployHealth() const override { return Health; }
	virtual float GetDeployMaxHealth() const override { return 100.f; }
	virtual bool CanPickUp(FText& OutReason) const override;
	virtual void ScheduleSupportCheck() override;
	virtual void InitDeployed(int32 Variant, const FString& PlacerId) override;
	virtual void SetDeployHealth(float NewHealth) override { Health = NewHealth; }
	virtual void WriteSaveExtra(TArray<FString>& Out) const override;
	virtual void ReadSaveExtra(const TArray<FString>& In) override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;

	void BuildProp();
	void CheckSupport();

	UPROPERTY(Replicated)
	FString OwnerId;

	UPROPERTY(Replicated)
	FString OwnerName;

	UPROPERTY(Replicated)
	bool bBeacon = false;

	UPROPERTY(Replicated)
	float Health = 100.f;

	/** Server: unix time the bag can be used again (survives saving) */
	int64 ReadyUnix = 0;

	int32 BagId = 0;

	FTimerHandle SupportTimer;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;
};
