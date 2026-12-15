// Vectra - character skins: the catalog the shop sells from and the character wears

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "VectraSkinTypes.generated.h"

class USkeletalMesh;
class UMaterialInterface;
class UTexture2D;

UENUM(BlueprintType)
enum class EVectraSkinRarity : uint8
{
	Common,
	Rare,
	Epic,
	Legendary
};

/**
 *  One skin. Rows live in a Data Table (row struct "VectraSkinRow", set the table in
 *  DefaultGame.ini [/Script/Vectra.VectraSkinSettings] SkinTable=...). The row name is the skin id
 *  that gets saved, so never rename a row once players own it.
 *
 *  Until the table exists, a built-in list of placeholder skins is used (a default plus two
 *  colour variants per character). Rows in the table replace built-in rows with the same id.
 *
 *  Art (Astra, issue for the shop): Mesh / Materials / Icon. When Mesh is empty the character keeps
 *  its current mesh and only the Tint colour is pushed into its materials (placeholder look).
 */
USTRUCT(BlueprintType)
struct VECTRA_API FVectraSkinRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Which character wears it: 1 Vex, 2 Warden, 3 Bulwark, 4 Patch, 5 Forge (VectraHeroes) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin", meta=(ClampMin=1, ClampMax=5))
	uint8 Hero = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin", meta=(MultiLine=true))
	FText Description;

	/** Price in the shop currency. 0 = free */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin", meta=(ClampMin=0))
	int32 Price = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin")
	EVectraSkinRarity Rarity = EVectraSkinRarity::Common;

	/** Every player owns it from the start and wears it until they pick another (one per character) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin")
	bool bDefault = false;

	/** Hidden from the shop (event / unreleased skins). Owned copies still work */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin")
	bool bHiddenInShop = false;

	/** Placeholder look: colour pushed into the body materials (parameter names in UVectraSkinSettings) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin")
	FLinearColor Tint = FLinearColor::White;

	/** Third-person body others see. Empty = keep the character's mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin|Art")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** First-person arms. Empty = keep */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin|Art")
	TSoftObjectPtr<USkeletalMesh> FirstPersonMesh;

	/** Material overrides for the body, by slot index. Empty entries keep the mesh's own material */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin|Art")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;

	/** Shop picture */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skin|Art")
	TSoftObjectPtr<UTexture2D> Icon;
};

/** A character and the skin it wears; what a client tells the server it has equipped */
USTRUCT(BlueprintType)
struct VECTRA_API FVectraEquippedSkin
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Skin")
	uint8 Hero = 0;

	UPROPERTY(BlueprintReadOnly, Category="Skin")
	FName SkinId;
};

/** Settings in DefaultGame.ini under [/Script/Vectra.VectraSkinSettings] */
UCLASS(config=Game)
class VECTRA_API UVectraSkinSettings : public UObject
{
	GENERATED_BODY()

public:

	/** The skin Data Table (row struct VectraSkinRow). Empty = built-in placeholder list only */
	UPROPERTY(Config)
	TSoftObjectPtr<UDataTable> SkinTable;

	/** Material parameters the placeholder Tint is written to (whichever the material has) */
	UPROPERTY(Config)
	TArray<FName> TintParameters = { FName("Tint"), FName("BaseColor"), FName("Color") };
};

/** The skin catalog: built-in placeholders merged with the Data Table */
namespace VectraSkins
{
	/** Every skin by id, in display order */
	VECTRA_API const TArray<TPair<FName, FVectraSkinRow>>& GetAll();

	/** nullptr if the id is unknown */
	VECTRA_API const FVectraSkinRow* Find(FName SkinId);

	/** The free skin a character wears by default */
	VECTRA_API FName GetDefaultSkin(uint8 Hero);

	/** "Common", "Rare"... */
	VECTRA_API FText GetRarityName(EVectraSkinRarity Rarity);
	VECTRA_API FLinearColor GetRarityColor(EVectraSkinRarity Rarity);
}
