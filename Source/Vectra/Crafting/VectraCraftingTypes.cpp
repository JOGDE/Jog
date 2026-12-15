// Vectra - crafting recipes and deployable items

#include "Crafting/VectraCraftingTypes.h"
#include "Crafting/VectraWorkbench.h"
#include "Crafting/VectraFurnace.h"
#include "Crafting/VectraStorageBox.h"
#include "Crafting/VectraSleepingBag.h"
#include "Inventory/VectraItemTypes.h"
#include "Combat/VectraRaidTypes.h"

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
			//  category      output             amt bench  secs   cost                                                   blueprint scrap
			R(TEXT("Tools"),  TEXT("rock"),           1, 0,  1.f, { {TEXT("stone"), 10} }),
			R(TEXT("Tools"),  TEXT("stone_hatchet"),  1, 0,  5.f, { {TEXT("wood"), 200}, {TEXT("stone"), 100} }),
			R(TEXT("Tools"),  TEXT("stone_pickaxe"),  1, 0,  5.f, { {TEXT("wood"), 200}, {TEXT("stone"), 100} }),
			R(TEXT("Tools"),  TEXT("building_plan"),  1, 0,  2.f, { {TEXT("cloth"), 10} }),
			R(TEXT("Tools"),  TEXT("hammer"),         1, 0,  2.f, { {TEXT("wood"), 100} }),
			R(TEXT("Tools"),  TEXT("hatchet"),        1, 1,  6.f, { {TEXT("wood"), 100}, {TEXT("metal_fragments"), 75} }, 75),
			R(TEXT("Tools"),  TEXT("pickaxe"),        1, 1,  6.f, { {TEXT("wood"), 100}, {TEXT("metal_fragments"), 125} }, 125),

			R(TEXT("Deployables"), TEXT("sleeping_bag"), 1, 0, 5.f, { {TEXT("cloth"), 30} }),
			R(TEXT("Deployables"), TEXT("small_box"), 1, 0,  5.f, { {TEXT("wood"), 100} }),
			R(TEXT("Deployables"), TEXT("large_box"), 1, 0,  8.f, { {TEXT("wood"), 250}, {TEXT("metal_fragments"), 50} }),
			R(TEXT("Deployables"), TEXT("furnace"),   1, 0,  8.f, { {TEXT("stone"), 200}, {TEXT("wood"), 100}, {TEXT("cloth"), 25} }),
			R(TEXT("Deployables"), TEXT("workbench1"),1, 0, 10.f, { {TEXT("wood"), 500}, {TEXT("metal_fragments"), 100}, {TEXT("scrap"), 50} }),
			// the higher benches also need rare parts from the outposts (Cog Sets, Circuit Boards, Servo Motors, Lava Glass)
			R(TEXT("Deployables"), TEXT("workbench2"),1, 1, 20.f, { {TEXT("metal_fragments"), 500}, {TEXT("hq_metal"), 20}, {TEXT("scrap"), 300}, {TEXT("gears"), 2}, {TEXT("tech_trash"), 1} }),
			R(TEXT("Deployables"), TEXT("workbench3"),1, 2, 30.f, { {TEXT("metal_fragments"), 1000}, {TEXT("hq_metal"), 100}, {TEXT("scrap"), 800}, {TEXT("servo_motor"), 2}, {TEXT("lava_glass"), 3} }),

			R(TEXT("Locks"),  TEXT("key_lock"),       1, 0,  3.f, { {TEXT("wood"), 75} }),
			R(TEXT("Locks"),  TEXT("code_lock"),      1, 0,  5.f, { {TEXT("metal_fragments"), 100} }),

			R(TEXT("Medical"), TEXT("bandage"),       1, 0,  2.f, { {TEXT("cloth"), 4} }),
			R(TEXT("Medical"), TEXT("medical_syringe"),1, 1, 4.f, { {TEXT("cloth"), 15}, {TEXT("metal_fragments"), 10} }, 75),
			R(TEXT("Medical"), TEXT("trauma_kit"),    1, 2,  8.f, { {TEXT("medical_syringe"), 1}, {TEXT("bandage"), 2}, {TEXT("cloth"), 20} }, 150),

			R(TEXT("Armor"),  TEXT("wood_helmet"),    1, 0,  5.f, { {TEXT("wood"), 75} }),
			R(TEXT("Armor"),  TEXT("hide_vest"),      1, 0,  5.f, { {TEXT("cloth"), 25} }),
			R(TEXT("Armor"),  TEXT("hide_pants"),     1, 0,  5.f, { {TEXT("cloth"), 20} }),
			R(TEXT("Armor"),  TEXT("road_sign_vest"), 1, 1, 10.f, { {TEXT("alloy_plate"), 2}, {TEXT("cloth"), 15} }, 100),
			R(TEXT("Armor"),  TEXT("road_sign_kilt"), 1, 1, 10.f, { {TEXT("alloy_plate"), 1}, {TEXT("cloth"), 10} }, 75),
			R(TEXT("Armor"),  TEXT("kevlar_rig"),     1, 2, 15.f, { {TEXT("cloth"), 40}, {TEXT("alloy_plate"), 2}, {TEXT("hq_metal"), 5} }, 200),
			R(TEXT("Armor"),  TEXT("metal_facemask"), 1, 2, 15.f, { {TEXT("hq_metal"), 15}, {TEXT("alloy_plate"), 1}, {TEXT("cloth"), 10} }, 250),
			R(TEXT("Armor"),  TEXT("metal_chestplate"),1, 3, 20.f, { {TEXT("hq_metal"), 25}, {TEXT("alloy_plate"), 2}, {TEXT("cloth"), 20} }, 500),
			R(TEXT("Armor"),  TEXT("ferro_greaves"),  1, 3, 20.f, { {TEXT("hq_metal"), 20}, {TEXT("alloy_plate"), 1}, {TEXT("cloth"), 15} }, 400),

			R(TEXT("Ammo"),   TEXT("gunpowder"),     10, 1,  2.f, { {TEXT("charcoal"), 10}, {TEXT("sulfur"), 10} }, 50),
			R(TEXT("Ammo"),   TEXT("rifle_ammo"),     4, 1,  2.f, { {TEXT("metal_fragments"), 8}, {TEXT("gunpowder"), 8} }, 75),
			R(TEXT("Ammo"),   TEXT("steel_nails"),    8, 1,  2.f, { {TEXT("metal_fragments"), 8}, {TEXT("gunpowder"), 3} }, 50),
			R(TEXT("Ammo"),   TEXT("pistol_ammo"),    4, 1,  2.f, { {TEXT("metal_fragments"), 5}, {TEXT("gunpowder"), 5} }, 50),
			R(TEXT("Ammo"),   TEXT("shotgun_shells"), 2, 1,  2.f, { {TEXT("metal_fragments"), 5}, {TEXT("gunpowder"), 5} }, 75),
			R(TEXT("Ammo"),   TEXT("rifle_ap"),       3, 2,  3.f, { {TEXT("metal_fragments"), 10}, {TEXT("gunpowder"), 10}, {TEXT("hq_metal"), 1} }, 150),
			R(TEXT("Ammo"),   TEXT("slag_shells"),    2, 2,  3.f, { {TEXT("metal_fragments"), 8}, {TEXT("gunpowder"), 8}, {TEXT("sulfur"), 10} }, 150),
			R(TEXT("Ammo"),   TEXT("arc_cell"),       4, 2,  3.f, { {TEXT("metal_fragments"), 10}, {TEXT("tech_trash"), 1}, {TEXT("sulfur"), 10} }, 200),
			R(TEXT("Ammo"),   TEXT("harpoon_bolt"),   1, 2,  4.f, { {TEXT("metal_fragments"), 25}, {TEXT("wood"), 10} }, 100),
			R(TEXT("Ammo"),   TEXT("grenade_40mm"),   2, 3,  4.f, { {TEXT("metal_fragments"), 15}, {TEXT("gunpowder"), 10} }, 150),

			R(TEXT("Explosives"), TEXT("breach_charge"), 1, 1, 6.f, { {TEXT("gunpowder"), 40}, {TEXT("rope"), 1}, {TEXT("metal_fragments"), 40} }, 125),
			R(TEXT("Explosives"), TEXT("shaped_charge"), 1, 3, 12.f, { {TEXT("gunpowder"), 150}, {TEXT("tech_trash"), 2}, {TEXT("lava_glass"), 2}, {TEXT("cloth"), 5} }, 500),

			// Jonah's 20-gun sheet. Common + Uncommon + Rare are craftable once learned; Epic and Legendary are loot only
			// (Apex-47, Rail-Spike, Overclock LMG, Arc-Welder, Harpoon-X and the red versions)
			R(TEXT("Weapons"), TEXT("rivet_9"),       1, 1, 12.f, { {TEXT("metal_fragments"), 125}, {TEXT("metal_pipe"), 1}, {TEXT("spring_coil"), 1} }, 50),
			R(TEXT("Weapons"), TEXT("skitter"),       1, 1, 12.f, { {TEXT("metal_fragments"), 150}, {TEXT("metal_pipe"), 1}, {TEXT("spring_coil"), 1}, {TEXT("rope"), 1} }, 75),
			R(TEXT("Weapons"), TEXT("scrapper_556"),  1, 1, 18.f, { {TEXT("metal_fragments"), 300}, {TEXT("wood"), 100}, {TEXT("metal_pipe"), 1}, {TEXT("spring_coil"), 1} }, 75),
			R(TEXT("Weapons"), TEXT("buzzsaw_45"),    1, 2, 20.f, { {TEXT("hq_metal"), 8}, {TEXT("metal_pipe"), 2}, {TEXT("spring_coil"), 1}, {TEXT("trigger_group"), 1} }, 200),
			R(TEXT("Weapons"), TEXT("breacher_12"),   1, 2, 20.f, { {TEXT("metal_fragments"), 100}, {TEXT("hq_metal"), 4}, {TEXT("metal_pipe"), 2}, {TEXT("spring_coil"), 1} }, 150),
			R(TEXT("Weapons"), TEXT("shrapnel_8"),    1, 2, 22.f, { {TEXT("hq_metal"), 10}, {TEXT("metal_pipe"), 2}, {TEXT("gears"), 1}, {TEXT("spring_coil"), 1} }, 250),
			R(TEXT("Weapons"), TEXT("slag_hammer"),   1, 2, 20.f, { {TEXT("hq_metal"), 8}, {TEXT("metal_pipe"), 2}, {TEXT("wood"), 100} }, 250),
			R(TEXT("Weapons"), TEXT("cinder_7"),      1, 2, 25.f, { {TEXT("hq_metal"), 15}, {TEXT("metal_pipe"), 2}, {TEXT("spring_coil"), 1}, {TEXT("trigger_group"), 1} }, 250),
			R(TEXT("Weapons"), TEXT("long_line"),     1, 2, 25.f, { {TEXT("hq_metal"), 15}, {TEXT("metal_pipe"), 2}, {TEXT("spring_coil"), 1}, {TEXT("optic_lens"), 1} }, 200),
			R(TEXT("Weapons"), TEXT("deadeye_mk2"),   1, 2, 25.f, { {TEXT("hq_metal"), 12}, {TEXT("metal_pipe"), 2}, {TEXT("spring_coil"), 2}, {TEXT("wood"), 100} }, 250),
			R(TEXT("Weapons"), TEXT("valkyrie_m"),    1, 3, 30.f, { {TEXT("hq_metal"), 50}, {TEXT("metal_pipe"), 2}, {TEXT("spring_coil"), 2}, {TEXT("trigger_group"), 1}, {TEXT("gears"), 1} }, 500),
			R(TEXT("Weapons"), TEXT("jolt_x"),        1, 3, 30.f, { {TEXT("hq_metal"), 30}, {TEXT("tech_trash"), 3}, {TEXT("spring_coil"), 1}, {TEXT("trigger_group"), 1} }, 400),
			R(TEXT("Weapons"), TEXT("vulture_308"),   1, 3, 30.f, { {TEXT("hq_metal"), 40}, {TEXT("metal_pipe"), 2}, {TEXT("optic_lens"), 1}, {TEXT("trigger_group"), 1} }, 500),
			R(TEXT("Weapons"), TEXT("kinetic_0"),     1, 3, 30.f, { {TEXT("hq_metal"), 40}, {TEXT("metal_pipe"), 3}, {TEXT("servo_motor"), 1} }, 400),
			R(TEXT("Weapons"), TEXT("thumper_gl"),    1, 3, 30.f, { {TEXT("hq_metal"), 50}, {TEXT("metal_pipe"), 4}, {TEXT("spring_coil"), 2}, {TEXT("servo_motor"), 1} }, 500),
		};

		// the raid and base defense set lives in its own file (Combat/VectraRaidTypes.cpp)
		static const TArray<FVectraRecipe> AllRecipes = []()
		{
			TArray<FVectraRecipe> Out = Recipes;
			VectraRaid::AppendRecipes(Out);
			return Out;
		}();
		return AllRecipes;
	}

	const FVectraDeployableInfo* GetDeployable(FName Item)
	{
		static TArray<FVectraDeployableInfo> Infos;
		if (Infos.Num() == 0)
		{
			auto Add = [](const TCHAR* Item, UClass* Class, const FVector& Half, const FVector& Centre, int32 Variant)
			{
				FVectraDeployableInfo Info;
				Info.Item = FName(Item);
				Info.Class = Class;
				Info.HalfExtent = Half;
				Info.CentreOffset = Centre;
				Info.Variant = Variant;
				Infos.Add(Info);
			};

			Add(TEXT("workbench1"),   AVectraWorkbench::StaticClass(),    FVector(62.f, 118.f, 130.f), FVector(5.f, 0.f, 132.f), 1);
			Add(TEXT("workbench2"),   AVectraWorkbench::StaticClass(),    FVector(62.f, 118.f, 130.f), FVector(5.f, 0.f, 132.f), 2);
			Add(TEXT("workbench3"),   AVectraWorkbench::StaticClass(),    FVector(62.f, 118.f, 130.f), FVector(5.f, 0.f, 132.f), 3);
			Add(TEXT("furnace"),      AVectraFurnace::StaticClass(),      FVector(52.f, 62.f, 56.f),   FVector(0.f, 0.f, 58.f), 0);
			Add(TEXT("small_box"),    AVectraStorageBox::StaticClass(),   FVector(32.f, 22.f, 18.f),   FVector(0.f, 0.f, 20.f), 0);
			Add(TEXT("large_box"),    AVectraStorageBox::StaticClass(),   FVector(55.f, 32.f, 30.f),   FVector(0.f, 0.f, 32.f), 1);
			Add(TEXT("sleeping_bag"), AVectraSleepingBag::StaticClass(),  FVector(40.f, 100.f, 10.f),  FVector(0.f, 0.f, 12.f), 0);
			VectraRaid::AppendDeployables(Infos);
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

namespace VectraCrafting
{
	FString GetBenchName(int32 Level)
	{
		switch (Level)
		{
		case 1:  return TEXT("Workbench");
		case 2:  return TEXT("The Rig-Bench");
		case 3:  return TEXT("Kinetic Forge");
		default: return FString::Printf(TEXT("Workbench Level %d"), Level);
		}
	}

	int32 FindRecipeFor(FName Item)
	{
		const TArray<FVectraRecipe>& Recipes = GetRecipes();
		for (int32 i = 0; i < Recipes.Num(); ++i)
		{
			if (Recipes[i].Output == Item)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	int32 GetTreeLevel(const FVectraRecipe& Recipe)
	{
		return FMath::Max(1, Recipe.Workbench);
	}

	namespace
	{
		struct FTechTreeCache
		{
			TArray<int32> Prerequisite;
			TMap<int32, TArray<TPair<FString, TArray<int32>>>> Trees;
		};

		const FTechTreeCache& GetTechTreeCache()
		{
			static FTechTreeCache Cache;
			static bool bBuilt = false;
			if (bBuilt)
			{
				return Cache;
			}
			bBuilt = true;

			const TArray<FVectraRecipe>& Recipes = GetRecipes();
			Cache.Prerequisite.Init(INDEX_NONE, Recipes.Num());

			// group blueprints by (bench level, category), keeping the first-seen category order
			for (int32 i = 0; i < Recipes.Num(); ++i)
			{
				const FVectraRecipe& Recipe = Recipes[i];
				if (Recipe.BlueprintScrap <= 0)
				{
					continue;
				}

				TArray<TPair<FString, TArray<int32>>>& Branches = Cache.Trees.FindOrAdd(GetTreeLevel(Recipe));
				TPair<FString, TArray<int32>>* Branch = Branches.FindByPredicate([&Recipe](const TPair<FString, TArray<int32>>& B) { return B.Key == Recipe.Category; });
				if (!Branch)
				{
					Branch = &Branches.Emplace_GetRef(Recipe.Category, TArray<int32>());
				}
				Branch->Value.Add(i);
			}

			// cheapest first inside a branch; each one needs the one before it
			for (TPair<int32, TArray<TPair<FString, TArray<int32>>>>& Tree : Cache.Trees)
			{
				for (TPair<FString, TArray<int32>>& Branch : Tree.Value)
				{
					Branch.Value.StableSort([&Recipes](int32 A, int32 B) { return Recipes[A].BlueprintScrap < Recipes[B].BlueprintScrap; });
					for (int32 n = 1; n < Branch.Value.Num(); ++n)
					{
						Cache.Prerequisite[Branch.Value[n]] = Branch.Value[n - 1];
					}
				}
			}
			return Cache;
		}
	}

	int32 GetPrerequisite(int32 RecipeIndex)
	{
		const FTechTreeCache& Cache = GetTechTreeCache();
		return Cache.Prerequisite.IsValidIndex(RecipeIndex) ? Cache.Prerequisite[RecipeIndex] : INDEX_NONE;
	}

	void GetTechTree(int32 BenchLevel, TArray<TPair<FString, TArray<int32>>>& OutBranches)
	{
		const FTechTreeCache& Cache = GetTechTreeCache();
		const TArray<TPair<FString, TArray<int32>>>* Tree = Cache.Trees.Find(BenchLevel);
		OutBranches = Tree ? *Tree : TArray<TPair<FString, TArray<int32>>>();
	}
}
