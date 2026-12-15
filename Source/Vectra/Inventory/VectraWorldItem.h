// Vectra - an item stack lying in the world (dropped by a player)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Inventory/VectraInteractable.h"
#include "Inventory/VectraItemTypes.h"
#include "VectraWorldItem.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class VECTRA_API AVectraWorldItem : public AActor, public IVectraInteractable
{
	GENERATED_BODY()

public:

	AVectraWorldItem();

	/** What's lying here. Set on the server before or right after spawning */
	UPROPERTY(ReplicatedUsing=OnRep_Stack, BlueprintReadOnly, Category="Item")
	FVectraItemStack Stack;

	/** Seconds before a dropped item despawns */
	UPROPERTY(EditAnywhere, Category="Item", meta=(Units="s"))
	float Lifetime = 600.f;

	/** Server: sets the stack and refreshes the look */
	void SetStack(const FVectraItemStack& NewStack);

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_Stack();

	void ApplyLook();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	UStaticMeshComponent* Mesh;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* MeshMaterial;
};
