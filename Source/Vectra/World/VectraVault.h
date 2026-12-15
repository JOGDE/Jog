// Vectra - access-chip vault at an outpost: a locked bunker with top-tier crates inside

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Inventory/VectraInteractable.h"
#include "VectraVault.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class AVectraLootContainer;

/**
 *  The outpost "puzzle": a small bunker whose door only opens with the right Access Chip.
 *    Mk1 chips (Supply Crates)   open the vault at tier 2 outposts.
 *    Mk2 chips (Military Crates) open the outer vault at the volcano.
 *    Mk3 chips (Vault Crates)    open the volcano's core vault (cargo-grade loot).
 *  Using a chip consumes it and opens the door for OpenSeconds, then it slams shut.
 *  Anyone inside can always open it again from inside. Crates inside respawn on their own timer.
 *
 *  Spawned by AVectraPOIMarker. Grey-box walls for now: Astra can swap in a real model through ArtMesh.
 */
UCLASS()
class VECTRA_API AVectraVault : public AActor, public IVectraInteractable
{
	GENERATED_BODY()

public:

	AVectraVault();

	/** Which chip opens it (1..3) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Vault", meta=(ClampMin=1, ClampMax=3))
	int32 ChipTier = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Vault")
	FString VaultName = TEXT("Vault");

	/** How long the door stays open after a chip is used */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault", meta=(Units="s"))
	float OpenSeconds = 120.f;

	/** How long an emptied crate inside takes to come back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault", meta=(Units="s"))
	float CrateRespawnSeconds = 900.f;

	/** Optional real model (Astra): replaces the grey-box walls when set */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vault|Art")
	UStaticMeshComponent* ArtMesh;

	bool IsOpen() const { return bOpen; }

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;
	virtual float GetInteractRange() const override { return 300.f; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server */
	void SetOpen(bool bNewOpen);

	/** Server: spawns the crate in slot Index */
	void SpawnCrate(int32 Index);

	UFUNCTION()
	void OnCrateDestroyed(AActor* DestroyedActor);

	UFUNCTION()
	void OnRep_Open();

	void UpdateDoor();
	void BuildWalls();
	FName GetChipItem() const;
	bool IsInside(const AActor* Actor) const;

	UPROPERTY(ReplicatedUsing=OnRep_Open)
	bool bOpen = false;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Walls;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Door;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Reader;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVectraLootContainer>> Crates;

	FTimerHandle CloseTimer;
};
