// Vectra - crafting recipes and deployable items

#pragma once

#include "CoreMinimal.h"

class AActor;

struct FVectraRecipeCost
{
	FName Item;
	int32 Amount = 0;
};

struct FVectraRecipe
{
	FName Output;
	int32 OutputAmount = 1;
	TArray<FVectraRecipeCost> Cost;
	int32 Workbench = 0;     // workbench level needed nearby (0 = craft anywhere)
	float Seconds = 3.f;
	FString Category;

	/** 0 = everyone knows it. Otherwise it must be learned at a workbench for this much Flux-Core (item id "scrap") */
	int32 BlueprintScrap = 0;
};

/** Items that are placed into the world instead of held */
struct FVectraDeployableInfo
{
	FName Item;
	UClass* Class = nullptr;
	FVector HalfExtent = FVector(50.f);   // footprint box used for the placement check
	FVector CentreOffset = FVector(0.f, 0.f, 50.f);

	/** Passed to the actor when placed (workbench level, box size...) */
	int32 Variant = 0;
};

namespace VectraCrafting
{
	VECTRA_API const TArray<FVectraRecipe>& GetRecipes();

	/** nullptr if the item isn't deployable */
	VECTRA_API const FVectraDeployableInfo* GetDeployable(FName Item);

	/** "100 Wood, 75 Metal Fragments" */
	VECTRA_API FString DescribeCost(const FVectraRecipe& Recipe);
}
