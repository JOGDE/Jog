// Vectra - character skins: the catalog the shop sells from and the character wears

#include "Cosmetics/VectraSkinTypes.h"
#include "Combat/VectraHeroTypes.h"

namespace
{
	void AddBuiltIn(TArray<TPair<FName, FVectraSkinRow>>& Out, uint8 Hero, const TCHAR* Suffix, const TCHAR* Name, int32 Price, EVectraSkinRarity Rarity, const FLinearColor& Tint, bool bDefault)
	{
		const VectraHeroes::FHeroInfo& Info = VectraHeroes::Get(Hero);

		FVectraSkinRow Row;
		Row.Hero = Hero;
		Row.DisplayName = FText::FromString(FString::Printf(TEXT("%s %s"), Info.Name, Name));
		Row.Description = FText::FromString(bDefault ? TEXT("Standard issue.") : TEXT("Placeholder colour skin until the real art arrives."));
		Row.Price = Price;
		Row.Rarity = Rarity;
		Row.bDefault = bDefault;
		Row.Tint = Tint;
		Out.Emplace(FName(*FString::Printf(TEXT("%s_%s"), Info.Name, Suffix)), Row);
	}

	TArray<TPair<FName, FVectraSkinRow>> BuildCatalog()
	{
		TArray<TPair<FName, FVectraSkinRow>> Out;

		// placeholders: default (hero colour), a rare and an epic colour per character
		for (uint8 Hero = VectraHeroes::Vex; Hero < VectraHeroes::Count; ++Hero)
		{
			const FLinearColor Base = VectraHeroes::Get(Hero).Color;
			AddBuiltIn(Out, Hero, TEXT("Default"), TEXT("Standard"), 0, EVectraSkinRarity::Common, Base, true);
			AddBuiltIn(Out, Hero, TEXT("Night"), TEXT("Nightfall"), 500, EVectraSkinRarity::Rare, FLinearColor(0.08f, 0.08f, 0.12f), false);
			AddBuiltIn(Out, Hero, TEXT("Magma"), TEXT("Magma"), 1200, EVectraSkinRarity::Epic, FLinearColor(1.0f, 0.25f, 0.02f), false);
		}

		// the Data Table adds skins and replaces placeholders with the same id
		const UVectraSkinSettings* Settings = GetDefault<UVectraSkinSettings>();
		if (!Settings->SkinTable.IsNull())
		{
			if (const UDataTable* Table = Settings->SkinTable.LoadSynchronous())
			{
				if (Table->GetRowStruct() && Table->GetRowStruct()->IsChildOf(FVectraSkinRow::StaticStruct()))
				{
					Table->ForeachRow<FVectraSkinRow>(TEXT("VectraSkins"), [&Out](const FName& Id, const FVectraSkinRow& Row)
					{
						if (!VectraHeroes::IsValid(Row.Hero))
						{
							return;
						}
						if (TPair<FName, FVectraSkinRow>* Existing = Out.FindByPredicate([&Id](const TPair<FName, FVectraSkinRow>& P) { return P.Key == Id; }))
						{
							Existing->Value = Row;
						}
						else
						{
							Out.Emplace(Id, Row);
						}
					});
				}
			}
		}

		// one default per character: if the table marked its own default, the placeholder one steps aside
		for (uint8 Hero = VectraHeroes::Vex; Hero < VectraHeroes::Count; ++Hero)
		{
			int32 Defaults = 0;
			for (const TPair<FName, FVectraSkinRow>& P : Out)
			{
				Defaults += (P.Value.Hero == Hero && P.Value.bDefault) ? 1 : 0;
			}
			if (Defaults > 1)
			{
				const FName Placeholder(*FString::Printf(TEXT("%s_Default"), VectraHeroes::Get(Hero).Name));
				for (TPair<FName, FVectraSkinRow>& P : Out)
				{
					if (P.Key == Placeholder)
					{
						P.Value.bDefault = false;
						P.Value.bHiddenInShop = true;
					}
				}
			}
		}

		// group by character, then cheapest first
		Out.StableSort([](const TPair<FName, FVectraSkinRow>& A, const TPair<FName, FVectraSkinRow>& B)
		{
			if (A.Value.Hero != B.Value.Hero)
			{
				return A.Value.Hero < B.Value.Hero;
			}
			return A.Value.Price < B.Value.Price;
		});
		return Out;
	}
}

const TArray<TPair<FName, FVectraSkinRow>>& VectraSkins::GetAll()
{
	static TArray<TPair<FName, FVectraSkinRow>> Catalog = BuildCatalog();
	return Catalog;
}

const FVectraSkinRow* VectraSkins::Find(FName SkinId)
{
	for (const TPair<FName, FVectraSkinRow>& P : GetAll())
	{
		if (P.Key == SkinId)
		{
			return &P.Value;
		}
	}
	return nullptr;
}

FName VectraSkins::GetDefaultSkin(uint8 Hero)
{
	for (const TPair<FName, FVectraSkinRow>& P : GetAll())
	{
		if (P.Value.Hero == Hero && P.Value.bDefault)
		{
			return P.Key;
		}
	}
	return NAME_None;
}

FText VectraSkins::GetRarityName(EVectraSkinRarity Rarity)
{
	switch (Rarity)
	{
	case EVectraSkinRarity::Rare:      return FText::FromString(TEXT("Rare"));
	case EVectraSkinRarity::Epic:      return FText::FromString(TEXT("Epic"));
	case EVectraSkinRarity::Legendary: return FText::FromString(TEXT("Legendary"));
	default:                           return FText::FromString(TEXT("Common"));
	}
}

FLinearColor VectraSkins::GetRarityColor(EVectraSkinRarity Rarity)
{
	switch (Rarity)
	{
	case EVectraSkinRarity::Rare:      return FLinearColor(0.25f, 0.55f, 1.0f);
	case EVectraSkinRarity::Epic:      return FLinearColor(0.70f, 0.30f, 1.0f);
	case EVectraSkinRarity::Legendary: return FLinearColor(1.0f, 0.70f, 0.15f);
	default:                           return FLinearColor(0.75f, 0.75f, 0.75f);
	}
}
