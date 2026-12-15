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

UENUM(BlueprintType)
enum class EVectraContainerType : uint8
{
	Crate          UMETA(DisplayName="Crate"),
	MilitaryCrate  UMETA(DisplayName="Military Crate"),
	DeathBag       UMETA(DisplayName="Death Bag"),
	Furnace        UMETA(DisplayName="Furnace"),
	Storage        UMETA(DisplayName="Storage Box"),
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

	/** Destroy the container once someone takes the last item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	bool bDestroyWhenEmpty = true;

	/** Seconds before a death bag despawns (0 = never) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot", meta=(Units="s"))
	float DeathBagLifetime = 300.f;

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

protected:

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

	bool bWasFilled = false;
};
