// Vectra - food, water, healing items and slow health regen

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VectraSurvivalComponent.generated.h"

class AShooterCharacter;

/** What eating / drinking / using an item does */
struct FVectraConsumable
{
	FName Item;
	float InstantHeal = 0.f;
	float HealOverTime = 0.f;      // spread over HealSeconds
	float HealSeconds = 0.f;
	float Calories = 0.f;
	float Water = 0.f;
	float UseCooldown = 1.f;

	/** Shield points restored over ShieldSeconds (needs a shield chest piece worn) */
	float Shield = 0.f;
	float ShieldSeconds = 0.f;

	/** Adrenaline Pen: run this much faster for SpeedSeconds (1 = no boost) */
	float SpeedBoost = 1.f;
	float SpeedSeconds = 0.f;

	/** Grapple Fuel Canister: your tactical ability is ready again */
	bool bRefillsTactical = false;
};

/**
 *  Lives on the player character (server-authoritative, owner sees the numbers).
 *  Calories and water drain over time. At zero you slowly lose health; when both are
 *  well topped up you slowly heal (if you haven't been hurt for a while).
 *  Hold a bandage / syringe / food / water in your hand and left click to use it.
 */
UCLASS(ClassGroup=(Vectra))
class VECTRA_API UVectraSurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraSurvivalComponent();

	static const FVectraConsumable* GetConsumable(FName Item);

	static constexpr float MaxCalories = 500.f;
	static constexpr float MaxWater = 250.f;

	float GetCalories() const { return Calories; }
	float GetWater() const { return Water; }

	/** Left click with a consumable in hand. Returns true if it used the click */
	bool HandlePrimary();

	/** Server: set straight values (respawn, loading a save) */
	void SetValues(float InCalories, float InWater);

	/** Server: Patch's passive makes healing items stronger */
	float HealingMultiplier = 1.f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	UFUNCTION(Server, Reliable)
	void ServerUseHeld();

	AShooterCharacter* GetCharacter() const;

	UPROPERTY(Replicated)
	float Calories = 250.f;

	UPROPERTY(Replicated)
	float Water = 150.f;

	float HealPool = 0.f;
	float HealRate = 0.f;
	float ShieldPool = 0.f;
	float ShieldRate = 0.f;
	float StarveTimer = 0.f;
	double NextUseTime = 0.0;
	double NextLocalUse = 0.0;
};
