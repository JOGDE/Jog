// Vectra - things players place (workbench, furnace): health, pick up, falling when their floor goes

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "VectraDeployable.generated.h"

class AShooterCharacter;
class UVectraInventoryComponent;
struct FDamageEvent;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UVectraDeployable : public UInterface
{
	GENERATED_BODY()
};

class VECTRA_API IVectraDeployable
{
	GENERATED_BODY()

public:

	/** Item you get back when picking it up */
	virtual FName GetDeployItem() const = 0;

	virtual float GetDeployHealth() const = 0;
	virtual float GetDeployMaxHealth() const = 0;

	/** Server: a hammer pick-up. Returns false with a reason if it can't be picked up right now */
	virtual bool CanPickUp(FText& OutReason) const { return true; }

	/** Server: something under it may be gone; check again shortly */
	virtual void ScheduleSupportCheck() = 0;

	/** Server, before the actor finishes spawning: the item's variant (workbench level, box size) and who placed it */
	virtual void InitDeployed(int32 Variant, const FString& PlacerId) {}

	/** Variant used to rebuild it from a save */
	virtual int32 GetDeployVariant() const { return 0; }

	/** Server: health from a save */
	virtual void SetDeployHealth(float NewHealth) {}

	/** Extra state for saving (furnace on, bag owner...) */
	virtual void WriteSaveExtra(TArray<FString>& Out) const {}
	virtual void ReadSaveExtra(const TArray<FString>& In) {}
};

namespace VectraDeploy
{
	constexpr float MaxHealth = 500.f;

	/** How much of a hit a deployable takes: explosives full, bullets very little, melee a bit */
	VECTRA_API float ScaleDamage(float Damage, const AActor* DamageCauser);

	/** True if there's floor or ground right under the actor */
	VECTRA_API bool HasSupport(const AActor* Self);

	/** Server: ask every deployable near Location to re-check its support */
	VECTRA_API void RequestSupportChecksNear(UWorld* World, const FVector& Location, float Radius);

	/** Server: spill items into a loot bag where the actor stood */
	VECTRA_API void DropContents(AActor* From, UVectraInventoryComponent* Inventory, const FString& BagName);
}
