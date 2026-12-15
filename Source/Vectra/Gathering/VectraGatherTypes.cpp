// Vectra - gathering tools and resource node types

#include "Gathering/VectraGatherTypes.h"

namespace VectraGather
{
	static FVectraToolStats MakeTool(const TCHAR* Item, float Wood, float Ore, float Interval, float Damage, int32 Shape, const FLinearColor& Head)
	{
		FVectraToolStats T;
		T.Item = FName(Item);
		T.WoodPerHit = Wood;
		T.OrePerHit = Ore;
		T.SwingInterval = Interval;
		T.Damage = Damage;
		T.Shape = Shape;
		T.HeadColor = Head;
		return T;
	}

	const FVectraToolStats* GetToolStats(FName Item)
	{
		static const TArray<FVectraToolStats> Tools = {
			//          item               wood  ore  swing  dmg  shape  head colour
			MakeTool(TEXT("rock"),          5.f,  5.f, 0.90f,  8.f, 0, FLinearColor(0.45f, 0.45f, 0.43f)),
			MakeTool(TEXT("stone_hatchet"),12.f,  2.f, 0.85f, 14.f, 1, FLinearColor(0.50f, 0.50f, 0.48f)),
			MakeTool(TEXT("stone_pickaxe"), 3.f, 12.f, 0.85f, 15.f, 2, FLinearColor(0.50f, 0.50f, 0.48f)),
			MakeTool(TEXT("hatchet"),      20.f,  3.f, 0.75f, 20.f, 1, FLinearColor(0.60f, 0.65f, 0.70f)),
			MakeTool(TEXT("pickaxe"),       4.f, 20.f, 0.75f, 22.f, 2, FLinearColor(0.60f, 0.65f, 0.70f)),
		};

		for (const FVectraToolStats& T : Tools)
		{
			if (T.Item == Item)
			{
				return &T;
			}
		}
		return nullptr;
	}

	bool IsTree(EVectraNodeType Type)
	{
		return Type == EVectraNodeType::Tree || Type == EVectraNodeType::PineTree || Type == EVectraNodeType::DeadTree || Type == EVectraNodeType::Cactus;
	}

	bool IsOre(EVectraNodeType Type)
	{
		return Type == EVectraNodeType::StoneOre || Type == EVectraNodeType::MetalOre || Type == EVectraNodeType::SulfurOre;
	}

	bool IsPickable(EVectraNodeType Type)
	{
		return Type == EVectraNodeType::Hemp || Type == EVectraNodeType::BerryBush;
	}

	FName GetPrimaryItem(EVectraNodeType Type)
	{
		switch (Type)
		{
		case EVectraNodeType::StoneOre:  return TEXT("stone");
		case EVectraNodeType::MetalOre:  return TEXT("metal_ore");
		case EVectraNodeType::SulfurOre: return TEXT("sulfur_ore");
		case EVectraNodeType::Hemp:      return TEXT("cloth");
		case EVectraNodeType::BerryBush: return TEXT("berries");
		case EVectraNodeType::Cactus:    return TEXT("cloth");   // cactus fibre
		default:                         return TEXT("wood");
		}
	}

	static int32 GetBaseAmount(EVectraNodeType Type)
	{
		switch (Type)
		{
		case EVectraNodeType::Tree:      return 300;
		case EVectraNodeType::PineTree:  return 250;
		case EVectraNodeType::DeadTree:  return 150;
		case EVectraNodeType::Cactus:    return 40;
		case EVectraNodeType::StoneOre:  return 600;
		case EVectraNodeType::MetalOre:  return 300;
		case EVectraNodeType::SulfurOre: return 250;
		case EVectraNodeType::Hemp:      return 10;
		case EVectraNodeType::BerryBush: return 4;
		default:                         return 100;
		}
	}

	int32 GetPrimaryAmount(EVectraNodeType Type)
	{
		// bigger nodes too, so a node still takes the same number of hits
		return FMath::Max(1, FMath::RoundToInt(GetBaseAmount(Type) * GatherRateMultiplier));
	}

	FName GetSecondaryItem(EVectraNodeType Type)
	{
		if (Type == EVectraNodeType::Cactus)
		{
			return TEXT("cactus_flesh");
		}
		return (Type == EVectraNodeType::MetalOre || Type == EVectraNodeType::SulfurOre) ? FName(TEXT("stone")) : NAME_None;
	}

	float GetSecondaryRatio(EVectraNodeType Type)
	{
		return (Type == EVectraNodeType::MetalOre) ? 0.6f : (Type == EVectraNodeType::SulfurOre) ? 0.5f : (Type == EVectraNodeType::Cactus) ? 0.1f : 0.f;
	}

	FText GetNodeName(EVectraNodeType Type)
	{
		switch (Type)
		{
		case EVectraNodeType::Tree:      return FText::FromString(TEXT("Tree"));
		case EVectraNodeType::PineTree:  return FText::FromString(TEXT("Pine Tree"));
		case EVectraNodeType::DeadTree:  return FText::FromString(TEXT("Dead Tree"));
		case EVectraNodeType::Cactus:    return FText::FromString(TEXT("Cactus"));
		case EVectraNodeType::StoneOre:  return FText::FromString(TEXT("Stone Node"));
		case EVectraNodeType::MetalOre:  return FText::FromString(TEXT("Metal Ore Node"));
		case EVectraNodeType::SulfurOre: return FText::FromString(TEXT("Sulfur Ore Node"));
		case EVectraNodeType::Hemp:      return FText::FromString(TEXT("Hemp"));
		case EVectraNodeType::BerryBush: return FText::FromString(TEXT("Berry Bush"));
		default:                         return FText::GetEmpty();
		}
	}
}
