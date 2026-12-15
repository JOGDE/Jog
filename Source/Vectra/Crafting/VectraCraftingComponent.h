// Vectra - the player's crafting queue

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VectraCraftingComponent.generated.h"

class AShooterCharacter;
struct FVectraRecipe;

USTRUCT()
struct FVectraCraftJob
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Recipe = INDEX_NONE;

	/** Server time it finishes */
	UPROPERTY()
	float FinishTime = 0.f;

	UPROPERTY()
	float Duration = 1.f;
};

/**
 *  Click a recipe in the inventory screen to queue it. Ingredients are taken when it's queued,
 *  and the item lands in your inventory when its timer finishes.
 *  Recipes that need a workbench need one within a few metres when you queue them.
 */
UCLASS(ClassGroup=(Vectra))
class VECTRA_API UVectraCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraCraftingComponent();

	/** Ask the server to craft a recipe (by index into VectraCrafting::GetRecipes) */
	void RequestCraft(int32 RecipeIndex);

	/** Why a recipe can't be crafted right now (empty = it can) */
	FText GetBlockReason(int32 RecipeIndex) const;

	/** Workbench level within reach of this player */
	int32 GetNearbyWorkbenchLevel() const;

	/** "Crafting Hatchet 4s (+2 queued)" or empty */
	FText GetQueueText() const;

	/** True if the recipe needs no blueprint, or this player learned it */
	bool IsKnown(int32 RecipeIndex) const;

	/** Server: load this player's blueprints (wiped if they're from an earlier month) */
	void LoadBlueprints();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr int32 MaxQueue = 8;

protected:

	UFUNCTION(Server, Reliable)
	void ServerCraft(int32 RecipeIndex);

	UFUNCTION(Server, Reliable)
	void ServerLearn(int32 RecipeIndex);

	void SaveBlueprints() const;
	FString GetSaveSlot() const;

	AShooterCharacter* GetCharacter() const;
	float GetServerTime() const;

	UPROPERTY(Replicated)
	TArray<FVectraCraftJob> Queue;

	/** Learned blueprints (recipe output ids) */
	UPROPERTY(Replicated)
	TArray<FName> KnownBlueprints;
};
