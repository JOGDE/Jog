// Vectra - Arc-Shredder at the outposts: breaks guns, armor, tools and components back into Flux-Core and parts

#pragma once

#include "CoreMinimal.h"
#include "Inventory/VectraLootContainer.h"
#include "VectraArcShredder.generated.h"

class UAudioComponent;

class UInstancedStaticMeshComponent;
struct FVectraItemStack;

/**
 *  Open it with E like a crate. Put things in the top row (6 slots), press Turn On, and every few
 *  seconds one item is broken down into the bottom row:
 *    - anything craftable from the Weapons / Armor / Tools / Medical / Locks lists gives back half its
 *      recipe, plus Flux-Core for guns and armor (more for higher workbench tiers)
 *    - loot-only components and gear have their own table (GetShredYield)
 *  It stops when it runs out of things to break or the bottom row is full.
 *  One Arc-Shredder stands at every outpost; it can't be picked up or destroyed.
 */
UCLASS()
class VECTRA_API AVectraArcShredder : public AVectraLootContainer
{
	GENERATED_BODY()

public:

	AVectraArcShredder();

	static constexpr int32 InputSlots = 6;
	static constexpr int32 OutputSlots = 6;
	static constexpr float SecondsPerItem = 3.f;

	/** Optional real model. When set, the placeholder shapes are hidden (Astra) */
	UPROPERTY(EditAnywhere, Category="Arc-Shredder")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	bool IsSwitchedOn() const { return bSwitchedOn; }

	/** Server: the on/off button. Returns false (and stays off) when there's nothing to shred */
	bool SetSwitchedOn(bool bOn);

	/** What one of this item breaks down into. False if it can't be shredded */
	static bool GetShredYield(FName Item, TArray<FVectraItemStack>& Out);

	/** Server: puts one Arc-Shredder at every outpost (called once by the game mode) */
	static void SpawnAtOutposts(UWorld* World);

	virtual FText GetContainerTitle() const override;
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override { return 0.f; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void ApplyLook() override;

	void BuildProp();
	void ShredTick();

	/** First input slot holding something shreddable (INDEX_NONE = none) */
	int32 FindInputSlot() const;

	UPROPERTY(ReplicatedUsing=OnRep_SwitchedOn)
	bool bSwitchedOn = false;

	/** Clients (and the listen host): start / stop the grinding loop */
	UFUNCTION()
	void OnRep_SwitchedOn();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RunLoop;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Art;

	FTimerHandle ShredTimer;
	bool bPropBuilt = false;
};
