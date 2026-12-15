// Vectra - trees, ore nodes and hemp you gather resources from

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gathering/VectraGatherTypes.h"
#include "Inventory/VectraInteractable.h"
#include "VectraResourceNode.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class AShooterCharacter;
struct FVectraToolStats;

/**
 *  A gatherable node. Hit trees with a hatchet (or a rock) for wood, ore nodes with a pickaxe.
 *  Each hit takes resources out until the node is empty and disappears.
 *  A glowing weak spot gives double; it moves after every hit on it, like Rust's X on trees.
 *  Hemp is picked with the interact key instead.
 *
 *  Visuals are placeholder engine shapes, built the same on every machine from the type and location.
 */
UCLASS()
class VECTRA_API AVectraResourceNode : public AActor, public IVectraInteractable
{
	GENERATED_BODY()

public:

	AVectraResourceNode();

	/** Set before FinishSpawning */
	void InitNode(EVectraNodeType InType);

	EVectraNodeType GetNodeType() const { return NodeType; }
	int32 GetRemaining() const { return Remaining; }

	/** Server: a player hit this with a tool at HitPoint. Returns what was gathered (0 if nothing) */
	int32 Gather(AShooterCharacter* User, const FVectraToolStats& Tool, const FVector& HitPoint);

	// IVectraInteractable (hemp only)
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(Replicated)
	EVectraNodeType NodeType = EVectraNodeType::Tree;

	/** Primary resource left */
	UPROPERTY(Replicated)
	int32 Remaining = 0;

	/** Which preset spot glows (255 = none) */
	UPROPERTY(ReplicatedUsing=OnRep_WeakSpot)
	uint8 WeakSpot = 255;

	UFUNCTION()
	void OnRep_WeakSpot();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitShake();

	void BuildVisuals();
	void UpdateWeakSpotVisual();
	FVector GetWeakSpotLocation(uint8 Index) const;
	int32 GetWeakSpotCount() const;
	void GiveTo(AShooterCharacter* User, FName Item, int32 Amount);

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Body;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Top;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Spot;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* BodyMaterial;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* TopMaterial;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* SpotMaterial;

	/** Size variation from the location, the same on every machine */
	float SizeScale = 1.f;

	float ShakeTime = 0.f;
	int32 StartAmount = 0;
};
