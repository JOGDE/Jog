// Vectra - workbench: unlocks better crafting recipes when you stand near it

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Inventory/VectraInteractable.h"
#include "Crafting/VectraDeployable.h"
#include "VectraWorkbench.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 *  A deployable workbench under a small corrugated-metal shelter.
 *  Players within CraftRange can craft recipes that need this bench's level.
 *  Built from simple shapes for now; set ArtMesh to a real model to swap the look.
 */
UCLASS()
class VECTRA_API AVectraWorkbench : public AActor, public IVectraInteractable, public IVectraDeployable
{
	GENERATED_BODY()

public:

	AVectraWorkbench();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Workbench", meta=(ClampMin=1, ClampMax=3))
	int32 Level = 1;

	/** Optional real model. When set, the placeholder shapes are hidden */
	UPROPERTY(EditAnywhere, Category="Workbench")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	static constexpr float CraftRange = 400.f;

	/** Highest workbench level within reach of Location (0 = none) */
	static int32 GetWorkbenchLevelNear(const UWorld* World, const FVector& Location);

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override {}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ IVectraDeployable
	virtual FName GetDeployItem() const override;
	virtual void InitDeployed(int32 Variant, const FString& PlacerId) override;
	virtual int32 GetDeployVariant() const override { return Level; }
	virtual void SetDeployHealth(float NewHealth) override { Health = NewHealth; }
	virtual float GetDeployHealth() const override { return Health; }
	virtual float GetDeployMaxHealth() const override { return VectraDeploy::MaxHealth; }
	virtual void ScheduleSupportCheck() override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	virtual void BeginPlay() override;

	void BuildProp();
	void CheckSupport();

	UPROPERTY(Replicated)
	float Health = VectraDeploy::MaxHealth;

	FTimerHandle SupportTimer;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Art;
};
