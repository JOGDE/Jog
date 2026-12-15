// Vectra - crafting recipes and deployable items

#include "Crafting/VectraCraftingTypes.h"
#include "Crafting/VectraWorkbench.h"
#include "Crafting/VectraFurnace.h"
#include "Inventory/VectraItemTypes.h"

namespace VectraCrafting
{
	static FVectraRecipe R(const TCHAR* Category, const TCHAR* Output, int32 Amount, int32 Bench, float Seconds,
		std::initializer_list<TPair<const TCHAR*, int32>> Cost, int32 Blueprint = 0)
	{
		FVectraRecipe Recipe;
		Recipe.BlueprintScrap = Blueprint;
		Recipe.Category = Category;
		Recipe.Output = FName(Output);
		Recipe.OutputAmount = Amount;
		Recipe.Workbench = Bench;
		Recipe.Seconds = Seconds;
		for (const TPair<const TCHAR*, int32>& C : Cost)
		{
			Recipe.Cost.Add({ FName(C.Key), C.Value });
		}
		return Recipe;
	}

	const TArray<FVectraRecipe>& GetRecipes()
	{
		static const TArray<FVectraRecipe> Recipes = {
			//  category      output             amt bench  secs   cost
			R(TEXT("Tools"),  TEXT("rock"),           1, 0,  1.f, { {TEXT("stone"), 10} }),
			R(TEXT("Tools"),  TEXT("stone_hatchet"),  1, 0,  5.f, { {TEXT("wood"), 200}, {TEXT("stone"), 100} }),
			R(TEXT("Tools"),  TEXT("stone_pickaxe"),  1, 0,  5.f, { {TEXT("wood"), 200}, {TEXT("stone"), 100} }),
			R(TEXT("Tools"),  TEXT("building_plan"),  1, 0,  2.f, { {TEXT("cloth"), 10} }),
			R(TEXT("Tools"),  TEXT("hammer"),         1, 0,  2.f, { {TEXT("wood"), 100} }),
			R(TEXT("Tools"),  TEXT("hatchet"),        1, 1,  6.f, { {TEXT("wood"), 100}, {TEXT("metal_fragments"), 75} }, 75),
			R(TEXT("Tools"),  TEXT("pickaxe"),        1, 1,  6.f, { {TEXT("wood"), 100}, {TEXT("metal_fragments"), 125} }, 125),

			R(TEXT("Deployables"), TEXT("furnace"),   1, 0,  8.f, { {TEXT("stone"), 200}, {TEXT("wood"), 100}, {TEXT("cloth"), 25} }),
			R(TEXT("Deployables"), TEXT("workbench1"),1, 0, 10.f, { {TEXT("wood"), 500}, {TEXT("metal_fragments"), 100}, {TEXT("scrap"), 50} }),

			R(TEXT("Medical"), TEXT("bandage"),       1, 0,  2.f, { {TEXT("cloth"), 4} }),
			R(TEXT("Medical"), TEXT("medical_syringe"),1, 1, 4.f, { {TEXT("cloth"), 15}, {TEXT("metal_fragments"), 10} }, 75),

			R(TEXT("Ammo"),   TEXT("gunpowder"),     10, 1,  2.f, { {TEXT("charcoal"), 10}, {TEXT("sulfur"), 10} }, 50),
			R(TEXT("Ammo"),   TEXT("pistol_ammo"),    4, 1,  2.f, { {TEXT("metal_fragments"), 5}, {TEXT("gunpowder"), 5} }, 50),
			R(TEXT("Ammo"),   TEXT("rifle_ammo"),     3, 1,  3.f, { {TEXT("metal_fragments"), 10}, {TEXT("gunpowder"), 10} }, 125),
			R(TEXT("Ammo"),   TEXT("grenade_40mm"),   2, 1,  4.f, { {TEXT("metal_fragments"), 15}, {TEXT("gunpowder"), 10} }, 150),

			R(TEXT("Weapons"), TEXT("pistol"),        1, 1, 15.f, { {TEXT("metal_fragments"), 150}, {TEXT("metal_pipe"), 1}, {TEXT("cloth"), 25} }, 150),
		};
		return Recipes;
	}

	const FVectraDeployableInfo* GetDeployable(FName Item)
	{
		static TArray<FVectraDeployableInfo> Infos;
		if (Infos.Num() == 0)
		{
			FVectraDeployableInfo Bench;
			Bench.Item = TEXT("workbench1");
			Bench.Class = AVectraWorkbench::StaticClass();
			Bench.HalfExtent = FVector(62.f, 118.f, 130.f);
			Bench.CentreOffset = FVector(5.f, 0.f, 132.f);
			Infos.Add(Bench);

			FVectraDeployableInfo Furnace;
			Furnace.Item = TEXT("furnace");
			Furnace.Class = AVectraFurnace::StaticClass();
			Furnace.HalfExtent = FVector(52.f, 62.f, 56.f);
			Furnace.CentreOffset = FVector(0.f, 0.f, 58.f);
			Infos.Add(Furnace);
		}

		for (const FVectraDeployableInfo& Info : Infos)
		{
			if (Info.Item == Item)
			{
				return &Info;
			}
		}
		return nullptr;
	}

	FString DescribeCost(const FVectraRecipe& Recipe)
	{
		FString Out;
		for (const FVectraRecipeCost& C : Recipe.Cost)
		{
			if (!Out.IsEmpty())
			{
				Out += TEXT(", ");
			}
			Out += FString::Printf(TEXT("%d %s"), C.Amount, *VectraItems::GetDisplayName(C.Item).ToString());
		}
		return Out;
	}
}
