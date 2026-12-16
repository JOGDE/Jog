// Vectra - furnace: burns wood to smelt metal and sulfur ore

#pragma once

#include "CoreMinimal.h"
#include "Inventory/VectraLootContainer.h"
#include "Crafting/VectraDeployable.h"
#include "VectraFurnace.generated.h"

class UAudioComponent;

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/**
 *  A brick furnace with a chimney. Open it with E like a crate.
 *  Put wood in and switch it on (button in its window). While it burns:
 *    1 wood burns every 2 seconds and leaves 1 charcoal,
 *    2 metal ore -> 2 metal fragments and 2 sulfur ore -> 2 sulfur every second.
 *  It goes out when the wood runs out.
 */
UCLASS()
class VECTRA_API AVectraFurnace : public AVectraLootContainer, public IVectraDeployable
{
	GENERATED_BODY()

public:

	AVectraFurnace();

	/** Optional real model. When set, the placeholder shapes are hidden */
	UPROPERTY(EditAnywhere, Category="Furnace")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	bool IsBurning() const { return bBurning; }
	bool IsSwitchedOn() const { return bSwitchedOn; }

	/** Server: the on/off switch (only lights with wood inside) */
	void SetSwitchedOn(bool bOn);

	//~ IVectraDeployable
	virtual FName GetDeployItem() const override { return TEXT("furnace"); }
	virtual float GetDeployHealth() const override { return Health; }
	virtual float GetDeployMaxHealth() const override { return VectraDeploy::MaxHealth; }
	virtual bool CanPickUp(FText& OutReason) const override;
	virtual void SetDeployHealth(float NewHealth) override { Health = NewHealth; }
	virtual void WriteSaveExtra(TArray<FString>& Out) const override { Out.Add(bSwitchedOn ? TEXT("1") : TEXT("0")); }
	virtual void ReadSaveExtra(const TArray<FString>& In) override { if (In.Num() > 0 && In[0] == TEXT("1")) { SetSwitchedOn(true); } }
	virtual void ScheduleSupportCheck() override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	virtual FText GetContainerTitle() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void ApplyLook() override;

	void BuildProp();
	void SmeltTick();
	void UpdateFireVisuals();

	UFUNCTION()
	void OnRep_Burning();

	UPROPERTY(ReplicatedUsing=OnRep_Burning)
	bool bBurning = false;

	UPROPERTY(Replicated)
	bool bSwitchedOn = false;

	UPROPERTY(Replicated)
	float Health = VectraDeploy::MaxHealth;

	void CheckSupport();
	void Break();

	FTimerHandle SupportTimer;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> FireParts;

	UPROPERTY(VisibleAnywhere)
	UPointLightComponent* FireLight;

	/** Crackling fire while it burns (clients) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> FireLoop;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Art;

	FTimerHandle SmeltTimer;
	int32 BurnCounter = 0;
	bool bPropBuilt = false;
	float FlickerTime = 0.f;
};
