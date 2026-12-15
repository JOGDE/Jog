// Vectra - replicated slot inventory (players, crates, death bags)

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "VectraInventoryComponent.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnVectraInventoryChanged);

/**
 *  A fixed number of item slots. The server owns the contents; clients get them replicated.
 *  All changing functions must be called on the server (they do nothing on clients).
 */
UCLASS(ClassGroup=(Vectra), meta=(BlueprintSpawnableComponent))
class VECTRA_API UVectraInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraInventoryComponent();

	/** How many slots this inventory has */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory", meta=(ClampMin=1, ClampMax=120))
	int32 NumSlots = 12;

	/** Fires on every machine whenever the contents change */
	FOnVectraInventoryChanged OnInventoryChanged;

	// ---------- read ----------

	const TArray<FVectraItemStack>& GetSlots() const { return Slots; }

	UFUNCTION(BlueprintPure, Category="Inventory")
	FVectraItemStack GetSlot(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 CountItem(FName ItemId) const;

	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsEmpty() const;

	bool IsValidSlot(int32 Index) const { return Slots.IsValidIndex(Index); }

	// ---------- write (server only) ----------

	/**
	 *  Adds items, topping up existing stacks first, then filling empty slots.
	 *  FirstSlot / LastSlot limit which slots may be used (LastSlot -1 = last slot).
	 *  Returns how many did NOT fit.
	 */
	int32 AddItem(FName ItemId, int32 Quantity, int32 FirstSlot = 0, int32 LastSlot = -1);

	/** Removes up to Quantity of an item from anywhere. Returns how many were removed */
	int32 RemoveItem(FName ItemId, int32 Quantity);

	/** Empties a slot and returns what was in it */
	FVectraItemStack TakeSlot(int32 Index);

	/** Sets a slot directly */
	void SetSlot(int32 Index, const FVectraItemStack& Stack);

	/** Server: updates the rounds loaded in a gun's slot without firing OnInventoryChanged */
	void SetLoaded(int32 Index, int32 Loaded);

	/** Empties every slot */
	void ClearAll();

	/**
	 *  Moves a whole slot into another inventory (or another range of this one).
	 *  Whatever doesn't fit stays in the source slot. Returns true if anything moved.
	 */
	static bool TransferSlot(UVectraInventoryComponent* From, int32 FromIndex, UVectraInventoryComponent* To, int32 ToFirstSlot = 0, int32 ToLastSlot = -1);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_Slots();

	/** Call after any change on the server */
	void NotifyChanged();

	UPROPERTY(ReplicatedUsing=OnRep_Slots)
	TArray<FVectraItemStack> Slots;
};
