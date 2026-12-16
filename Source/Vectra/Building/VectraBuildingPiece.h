// Vectra - one placed building piece (foundation, wall, floor, door...)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Building/VectraBuildingTypes.h"
#include "Inventory/VectraInteractable.h"
#include "Building/VectraLock.h"
#include "VectraBuildingPiece.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class USceneComponent;
class UMaterialInstanceDynamic;
class UBoxComponent;
class UVectraInventoryComponent;

/**
 *  A building piece. Spawned by the server, replicated to everyone.
 *  The grey-box shape is rebuilt on every machine from its type, so nothing heavy is sent.
 *  Doors open and close with the interact key; the tool cupboard authorizes you with it.
 */
UCLASS()
class VECTRA_API AVectraBuildingPiece : public AActor, public IVectraInteractable, public IVectraLockable
{
	GENERATED_BODY()

public:

	AVectraBuildingPiece();

	// ---------- grid data (set by the server before spawning finishes) ----------

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Building")
	EVectraPieceType PieceType = EVectraPieceType::Foundation;

	UPROPERTY(ReplicatedUsing=OnRep_Grade, BlueprintReadOnly, Category="Building")
	EVectraBuildGrade Grade = EVectraBuildGrade::Twig;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Building")
	int32 BuildingId = 0;

	UPROPERTY(Replicated)
	FVector GridOrigin = FVector::ZeroVector;

	UPROPERTY(Replicated)
	float GridYaw = 0.f;

	UPROPERTY(Replicated)
	FIntVector GridKey = FIntVector::ZeroValue;

	UPROPERTY(Replicated)
	uint8 GridRotation = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Building")
	float Health = 10.f;

	/** Who placed it (player id string) */
	UPROPERTY(Replicated)
	FString PlacedBy;

	// ---------- door ----------

	UPROPERTY(ReplicatedUsing=OnRep_DoorOpen, BlueprintReadOnly, Category="Building")
	bool bDoorOpen = false;

	// ---------- tool cupboard ----------

	/** Players allowed to build near this cupboard */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Building")
	TArray<FString> AuthorizedPlayers;

	// ---------- API ----------

	/** Fills the grid data from a placement (server, before FinishSpawning) */
	void InitFromPlacement(const FVectraBuildPlacement& Placement, const FString& PlayerId);

	FVectraBuildPlacement GetPlacement() const;

	float GetMaxHealth() const { return VectraBuild::GetMaxHealth(Grade); }

	/** Server: goes up one grade at full health */
	void UpgradeTo(EVectraBuildGrade NewGrade);

	bool IsAuthorized(const FString& PlayerId) const { return AuthorizedPlayers.Contains(PlayerId); }

	/** Server: adds or removes a player from the cupboard */
	void SetAuthorized(const FString& PlayerId, bool bAuthorized);

	/** Server: clears everyone off the cupboard */
	void ClearAuthorized();

	/** Tool cupboard: the upkeep resources (24 slots). Other pieces have an unused one */
	UVectraInventoryComponent* GetUpkeepInventory() const { return PieceType == EVectraPieceType::ToolCupboard ? UpkeepInventory : nullptr; }

	/** Server: upkeep wasn't paid, lose some health */
	void ApplyDecay(float Amount);

	/** Server: health straight from a save */
	void SetHealthDirect(float NewHealth);

	/** Server: door state from a save */
	void SetDoorOpen(bool bOpen);

	//~ IVectraLockable (doors)
	virtual FVectraLockState& GetLockState() override { return Lock; }
	virtual const FVectraLockState& GetLockStateConst() const override { return Lock; }
	virtual void OnLockChanged() override;
	virtual bool CanAttachLock(const AShooterCharacter* User, FString& OutReason) const override;
	virtual uint8 GetLockVisual() const override { return LockVisual; }

	/** Fills a component with this piece type's grey-box boxes (also used by the placement preview) */
	static void BuildShape(UInstancedStaticMeshComponent* Target, EVectraPieceType Type, bool bOpen = false, float SkirtDepth = 0.f);

	/**
	 *  Foundations on a slope: how much extra support (cm) to grow under the 4 m block so the low side
	 *  meets the ground instead of floating. Traces the terrain (world static only), so every machine gets the same answer.
	 */
	static float ComputeSkirtDepth(const UWorld* World, const FTransform& PieceTransform);

	// ---------- raid feedback ----------

	/** 0 Intact, 1 Fractured (under 75% HP), 2 Critical (under 35% HP). Breached = destroyed */
	UPROPERTY(ReplicatedUsing=OnRep_DamageState, BlueprintReadOnly, Category="Building")
	uint8 DamageState = 0;

	/** Hook for Astra's cracked / broken looks (0 Intact, 1 Fractured, 2 Critical) */
	UFUNCTION(BlueprintImplementableEvent, Category="Building")
	void BP_OnDamageStateChanged(uint8 NewState);

	/** Tool cupboard only: the Core Registry raid log, newest first ("14:02  Blast-Pack hit Stone Wall (Nova)") */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Building")
	TArray<FString> RaidLog;

	static constexpr int32 MaxRaidLog = 20;

	/** Server: add a line to the cupboard's raid log */
	void AddRaidLogEntry(const FString& Entry);

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;
	virtual float GetInteractRange() const override { return 300.f; }

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_Grade();

	UFUNCTION()
	void OnRep_DoorOpen();

	UFUNCTION()
	void OnRep_DamageState();

	/** Server: refresh DamageState from Health */
	void UpdateDamageState();

	UFUNCTION()
	void OnRep_LockVisual();

	/** 0 none, 1 key lock, 2 code lock open, 3 code lock locked (see VectraLocks::GetVisual) */
	UPROPERTY(ReplicatedUsing=OnRep_LockVisual)
	uint8 LockVisual = 0;

	/** Server only: the code never leaves the server */
	FVectraLockState Lock;

	UPROPERTY(Transient)
	UStaticMeshComponent* LockMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UVectraInventoryComponent* UpkeepInventory;

	void RebuildVisuals();

	/** Foundation only: extra support under the block (set at BeginPlay) */
	float SkirtDepth = 0.f;
	void ApplyDoorState();

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Shape;

	/** One real collider per box of the shape */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> CollisionBoxes;

	UPROPERTY(VisibleAnywhere, Category="Components")
	USceneComponent* DoorHinge;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* DoorPanel;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ShapeMaterial;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* DoorMaterial;
};
