// Vectra - a point of interest on the map: grey-box outpost geometry + loot spawning info

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraPOIMarker.generated.h"

class UInstancedStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;

/** One access-chip vault at an outpost (location local to the marker) */
struct FVectraVaultSpot
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	int32 ChipTier = 1;
};

/**
 *  Placed by the world generator at every outpost.
 *  Builds simple climbable grey-box buildings (roofs, ramps, catwalks) from its name and tier,
 *  so every machine builds the same layout without replicating anything.
 *  The game mode spawns loot crates around these.
 *
 *  Tier 1: small camp. Tier 2: main biome outpost. Tier 3: the volcanic centre (best loot).
 */
UCLASS()
class VECTRA_API AVectraPOIMarker : public AActor
{
	GENERATED_BODY()

public:

	AVectraPOIMarker();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI")
	FString POIName = TEXT("Outpost");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI")
	FString Biome = TEXT("jungle");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI", meta=(ClampMin=1, ClampMax=3))
	int32 Tier = 1;

	/** Size of the flat pad the generator made for this outpost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI", meta=(Units="m"))
	float RadiusMeters = 35.f;

	/** Regular crates kept around this outpost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI|Loot")
	int32 CrateCount = -1;

	/** Military crates kept around this outpost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI|Loot")
	int32 MilitaryCrateCount = -1;

	/** Turn off to remove the grey-box buildings (e.g. once real art replaces them) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI")
	bool bBuildBlockout = true;

	/** Breakable barrels kept around this outpost (-1 = by tier) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI|Loot")
	int32 BarrelCount = -1;

	/** Spawn access-chip vaults at this outpost (tier 2: one Mk1 vault, tier 3: a Mk2 vault and the Mk3 core) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="POI|Loot")
	bool bSpawnVaults = true;

	int32 GetCrateCount() const;
	int32 GetMilitaryCrateCount() const;
	int32 GetEliteCrateCount() const;
	int32 GetBarrelCount() const;
	int32 GetFoodCrateCount() const;
	int32 GetMedCrateCount() const;

	/** Industrial Crates (Jonah's Uncommon tier): 1 at tier 1, 3 at tier 2, 2 at tier 3 */
	int32 GetIndustrialCrateCount() const;

	/** Where this outpost's vaults go (local to the marker), so the blockout keeps those spots clear */
	void GetVaultSpots(TArray<FVectraVaultSpot>& OutSpots) const;
	float GetRadiusCm() const { return RadiusMeters * 100.f; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;

	/** Rebuilds the grey-box buildings */
	void BuildBlockout();

	/** Adds one box. Location is the centre of its base, in cm, local to the marker */
	void AddBox(const FVector& BaseCentre, const FVector& SizeCm, float Yaw = 0.f, float Pitch = 0.f);

	/** A building with an outside ramp to the roof */
	void AddBuilding(FRandomStream& Rand, const FVector& BaseCentre, float Width, float Depth, float Height, float Yaw);

	void ApplyColor();

	/** Server: spawns the access-chip vaults */
	void SpawnVaults();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedVaults;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Boxes;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UTextRenderComponent* Label;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* BoxMaterial;
};
