// Vectra - lootable containers: crates, military crates, death bags

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Inventory/VectraInteractable.h"
#include "Inventory/VectraItemTypes.h"
#include "VectraLootContainer.generated.h"

class UStaticMeshComponent;
class UVectraInventoryComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;

UENUM(BlueprintType)
enum class EVectraContainerType : uint8
{
	Crate          UMETA(DisplayName="Crate"),
	MilitaryCrate  UMETA(DisplayName="Military Crate"),
	DeathBag       UMETA(DisplayName="Death Bag"),
	Furnace        UMETA(DisplayName="Furnace"),
	Storage        UMETA(DisplayName="Storage Box"),

	// added for the loot tiers (keep new values at the end: saved maps store the number)
	Barrel         UMETA(DisplayName="Barrel"),
	EliteCrate     UMETA(DisplayName="Vault Crate"),
	LockedCrate    UMETA(DisplayName="Cargo Crate (locked)"),
	FoodCrate      UMETA(DisplayName="Food Crate"),
	MedCrate       UMETA(DisplayName="Medical Crate"),
	IndustrialCrate UMETA(DisplayName="Industrial Crate"),
	AirdropCrate   UMETA(DisplayName="Airdrop Crate"),
};

/**
 *  A box of loot. Filled from a loot table on the server when it spawns.
 *  Crates disappear once emptied (the game mode respawns new ones elsewhere);
 *  death bags disappear when emptied or after their lifetime runs out.
 */
UCLASS()
class VECTRA_API AVectraLootContainer : public AActor, public IVectraInteractable
{
	GENERATED_BODY()

public:

	AVectraLootContainer();

	/** Decides the default look, size and loot table */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Loot")
	EVectraContainerType ContainerType = EVectraContainerType::Crate;

	/** Leave empty to use the default table for the container type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	TArray<FVectraLootEntry> LootTable;

	/** Named table from Inventory/VectraLootTables.cpp. None = the default for the container type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	FName LootTableId = NAME_None;

	/** Barrels: damage needed to smash it open (raw damage, a rock swing or a couple of bullets) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	float BarrelHealth = 30.f;

	/** Locked crates: server time when it opens (0 = not locked) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Loot")
	float UnlockServerTime = 0.f;

	/** Server: lock this crate for the given seconds (cargo airship crates) */
	void LockFor(float Seconds);

	/** True while a locked crate's timer is still running */
	bool IsLocked() const;

	/** Seconds left on the lock (0 when open) */
	float GetLockSecondsLeft() const;

	/** Table id this container rolls from */
	FName GetLootTableId() const;

	/** Destroy the container once someone takes the last item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	bool bDestroyWhenEmpty = true;

	/** Seconds before a death bag despawns (0 = never) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot", meta=(Units="s"))
	float DeathBagLifetime = 300.f;

	/** Seconds after the first item is taken before a half-looted crate disappears (and so respawns fresh).
	 *  0 = stays until emptied. Set by the game mode on map crates from VectraRespawnSettings */
	float PartlyLootedDespawnSeconds = 0.f;

	/** Name shown above the loot window for death bags */
	UPROPERTY(Replicated)
	FString OwnerName;

	UVectraInventoryComponent* GetInventory() const { return Inventory; }

	/** Server: puts the given items into a freshly spawned death bag */
	void FillFromStacks(const TArray<FVectraItemStack>& Stacks);

	/** Title for the loot window */
	virtual FText GetContainerTitle() const;

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	/** Server: barrels spill their contents on the ground and disappear */
	void BreakOpen();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Fills LootTable with the default for this container type when it's empty */
	void ApplyDefaultLootTable();

	/** Server: rolls the loot table into the inventory */
	void RollLoot();

	/** Server: destroys us once emptied */
	void HandleInventoryChanged();

	virtual void ApplyLook();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	UStaticMeshComponent* Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	UVectraInventoryComponent* Inventory;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* MeshMaterial;

	UPROPERTY()
	UStaticMesh* CylinderMesh;

	bool bWasFilled = false;

	/** The half-looted despawn timer is running */
	bool bPartlyLootedArmed = false;
};
