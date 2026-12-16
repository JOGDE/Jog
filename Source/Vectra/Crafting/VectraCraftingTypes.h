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

	/** What each workbench level is called in game: 1 Workbench, 2 The Rig-Bench, 3 Kinetic Forge */
	VECTRA_API FString GetBenchName(int32 Level);

	/** Recipe index that makes this item (INDEX_NONE if it can't be crafted) */
	VECTRA_API int32 FindRecipeFor(FName Item);

	// ---------- tech tree ----------
	// Every workbench level has its own tree with one branch per category (Weapons, Armor, Ammo...).
	// Inside a branch the blueprints go cheapest first, and each one needs the one before it learned,
	// so a team picks which branches to push first. Built from the recipe list, so new recipes slot in.

	/** The blueprint that must be learned before this one (INDEX_NONE = first in its branch, or no blueprint) */
	VECTRA_API int32 GetPrerequisite(int32 RecipeIndex);

	/** Tree level a blueprint belongs to (its workbench, at least 1) */
	VECTRA_API int32 GetTreeLevel(const FVectraRecipe& Recipe);

	/** Branches of one workbench level's tree, in order: category name and recipe indices root first */
	VECTRA_API void GetTechTree(int32 BenchLevel, TArray<TPair<FString, TArray<int32>>>& OutBranches);
}
