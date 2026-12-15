// Vectra - small and large wooden storage boxes: lockable, pick up with the hammer when empty

#pragma once

#include "CoreMinimal.h"
#include "Inventory/VectraLootContainer.h"
#include "Crafting/VectraDeployable.h"
#include "Building/VectraLock.h"
#include "VectraStorageBox.generated.h"

class UInstancedStaticMeshComponent;

/**
 *  A wooden box you place and fill. Small = 12 slots, large = 30 slots.
 *  Hold a key lock or code lock and left click it to lock it (L opens the lock menu).
 *  Breaks open when destroyed and spills what's inside into a loot bag.
 */
UCLASS()
class VECTRA_API AVectraStorageBox : public AVectraLootContainer, public IVectraDeployable, public IVectraLockable
{
	GENERATED_BODY()

public:

	AVectraStorageBox();

	static constexpr int32 SmallSlots = 12;
	static constexpr int32 LargeSlots = 30;

	/** Optional real model. When set, the placeholder shapes are hidden */
	UPROPERTY(EditAnywhere, Category="Storage")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	bool IsLarge() const { return BoxSize != 0; }

	//~ IVectraDeployable
	virtual FName GetDeployItem() const override { return IsLarge() ? FName(TEXT("large_box")) : FName(TEXT("small_box")); }
	virtual float GetDeployHealth() const override { return Health; }
	virtual float GetDeployMaxHealth() const override { return IsLarge() ? VectraDeploy::MaxHealth : VectraDeploy::MaxHealth * 0.5f; }
	virtual bool CanPickUp(FText& OutReason) const override;
	virtual void ScheduleSupportCheck() override;
	virtual void InitDeployed(int32 Variant, const FString& PlacerId) override;
	virtual int32 GetDeployVariant() const override { return BoxSize; }
	virtual void SetDeployHealth(float NewHealth) override { Health = NewHealth; }
	virtual void WriteSaveExtra(TArray<FString>& Out) const override { Out.Add(OwnerId); }
	virtual void ReadSaveExtra(const TArray<FString>& In) override { if (In.Num() > 0) { OwnerId = In[0]; } }

	//~ IVectraLockable
	virtual FVectraLockState& GetLockState() override { return Lock; }
	virtual const FVectraLockState& GetLockStateConst() const override { return Lock; }
	virtual void OnLockChanged() override;
	virtual bool CanAttachLock(const AShooterCharacter* User, FString& OutReason) const override;
	virtual uint8 GetLockVisual() const override { return LockVisual; }

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;

	virtual FText GetContainerTitle() const override;
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void ApplyLook() override;

	UFUNCTION()
	void OnRep_LockVisual();

	void CheckSupport();
	void Break();

	/** 0 = small, 1 = large. Set before spawning finishes, so clients get it with the first update */
	UPROPERTY(Replicated)
	uint8 BoxSize = 0;

	UPROPERTY(Replicated)
	float Health = VectraDeploy::MaxHealth;

	UPROPERTY(ReplicatedUsing=OnRep_LockVisual)
	uint8 LockVisual = 0;

	/** Server only: the code never leaves the server */
	FVectraLockState Lock;

	/** Who placed it */
	FString OwnerId;

	FTimerHandle SupportTimer;
	bool bPropBuilt = false;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(Transient)
	UStaticMeshComponent* LockMesh;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Art;
};
