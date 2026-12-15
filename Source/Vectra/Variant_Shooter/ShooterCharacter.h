// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "VectraCharacter.h"
#include "ShooterWeaponHolder.h"
#include "ShooterCharacter.generated.h"

class AShooterWeapon;
class UInputAction;
class UInputComponent;
class UPawnNoiseEmitterComponent;
class UInputMappingContext;
class UVectraBuildComponent;
class UVectraGatherComponent;
class UVectraSurvivalComponent;
class UVectraCraftingComponent;
class UVectraInventoryComponent;
class AVectraLootContainer;
class SVectraGameHUD;
class SWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBulletCountUpdatedDelegate, int32, MagazineSize, int32, Bullets);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDamagedDelegate, float, LifePercent);

/**
 *  A player controllable first person shooter character
 *  Manages a weapon inventory through the IShooterWeaponHolder interface
 *  Manages health and death
 */
UCLASS(abstract)
class VECTRA_API AShooterCharacter : public AVectraCharacter, public IShooterWeaponHolder
{
	GENERATED_BODY()
	
	/** AI Noise emitter component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UPawnNoiseEmitterComponent* PawnNoiseEmitter;

	/** Player inventory: slots 0-5 are the hotbar, 6-35 the backpack */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraInventoryComponent* Inventory;

	/** Building plan + hammer logic */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraBuildComponent* BuildComponent;

	/** Rock / hatchet / pickaxe swinging */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraGatherComponent* GatherComponent;

	/** Crafting queue */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraCraftingComponent* CraftingComponent;

	/** Food, water and healing items */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraSurvivalComponent* SurvivalComponent;

protected:

	/** Fire weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* FireAction;

	/** Switch weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* SwitchWeaponAction;

	/** Interact (E). Created in code if left empty */
	UPROPERTY(EditAnywhere, Category ="Input|Vectra")
	UInputAction* VectraInteractAction;

	/** Open / close inventory (Tab). Created in code if left empty */
	UPROPERTY(EditAnywhere, Category ="Input|Vectra")
	UInputAction* VectraInventoryAction;

	UPROPERTY(Transient)
	UInputMappingContext* VectraInventoryContext;

	/** Building: next piece (Q / right mouse) and rotate (R), created in code */
	UPROPERTY(Transient)
	UInputAction* VectraBuildCycleAction;

	UPROPERTY(Transient)
	UInputAction* VectraBuildRotateAction;

	/** Hotbar keys 1-6, created in code */
	UPROPERTY(Transient)
	TArray<UInputAction*> VectraHotbarActions;

	/** Hotbar slot in hand (-1 = nothing). Server-owned */
	UPROPERTY(Replicated)
	int32 SelectedHotbarSlot = -1;

	/** Container this player currently has open (server-set, sent to the owning client) */
	UPROPERTY(ReplicatedUsing=OnRep_LootingContainer)
	TObjectPtr<AVectraLootContainer> LootingContainer;

	/** Walk further than this from an open container and it closes */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta = (Units = "cm"))
	float MaxLootDistance = 350.0f;

	/** How far you can reach to interact */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta = (Units = "cm"))
	float InteractTraceDistance = 300.0f;

	/** Local-only UI state */
	bool bInventoryOpen = false;
	TWeakObjectPtr<AActor> FocusedInteractable;
	FText InteractPromptText;
	float InteractTraceCooldown = 0.0f;

	TSharedPtr<SVectraGameHUD> GameHUD;
	TSharedPtr<SWidget> GameHUDContainer;

	/** Name of the first person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	FName FirstPersonWeaponSocket = FName("HandGrip_R");

	/** Name of the third person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	FName ThirdPersonWeaponSocket = FName("HandGrip_R");

	/** Max distance to use for aim traces */
	UPROPERTY(EditAnywhere, Category ="Aim", meta = (ClampMin = 0, ClampMax = 100000, Units = "cm"))
	float MaxAimDistance = 10000.0f;

	/** Max HP this character can have */
	UPROPERTY(EditAnywhere, Category="Health")
	float MaxHP = 500.0f;

	/** Current HP remaining to this character (server-owned, replicated) */
	UPROPERTY(ReplicatedUsing=OnRep_CurrentHP)
	float CurrentHP = 0.0f;

	/** Server time of the last damage we took */
	double LastDamageTime = -100.0;

	/** Recoil still waiting to be applied to the view (degrees). Spread over a few frames so kicks feel smooth */
	FVector2D PendingRecoil = FVector2D::ZeroVector;

	/** How quickly pending recoil is applied to the view. Higher = snappier kick */
	UPROPERTY(EditAnywhere, Category="Recoil", meta = (ClampMin = 1, ClampMax = 100))
	float RecoilApplySpeed = 28.0f;

	/** Team ID for this character*/
	UPROPERTY(EditAnywhere, Category="Team")
	uint8 TeamByte = 0;

	/** Actor tag to grant this character when it dies */
	UPROPERTY(EditAnywhere, Category="Team")
	FName DeathTag = FName("Dead");

	/** List of weapons picked up by the character */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<AShooterWeapon>> OwnedWeapons;

	/** Weapon currently equipped and ready to shoot with */
	UPROPERTY(ReplicatedUsing=OnRep_CurrentWeapon)
	TObjectPtr<AShooterWeapon> CurrentWeapon;

	UPROPERTY(EditAnywhere, Category ="Destruction", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RespawnTime = 5.0f;

	FTimerHandle RespawnTimer;

public:

	/** Bullet count updated delegate */
	FBulletCountUpdatedDelegate OnBulletCountUpdated;

	/** Damaged delegate */
	FDamagedDelegate OnDamaged;

public:

	/** Constructor */
	AShooterCharacter(const FObjectInitializer& ObjectInitializer);

protected:

	/** Sets starting HP before any replicated values arrive */
	virtual void PostInitializeComponents() override;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	/** Applies pending recoil to the view */
	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_CurrentHP();

	UFUNCTION()
	void OnRep_CurrentWeapon();

	/** Last weapon this machine saw equipped (to stop its fire loop on a switch) */
	TWeakObjectPtr<AShooterWeapon> LastSeenWeapon;

	/** Client -> server: trigger pulled / released, weapon switch */
	UFUNCTION(Server, Reliable)
	void ServerStartFiring();

	UFUNCTION(Server, Reliable)
	void ServerStopFiring();

	UFUNCTION(Server, Reliable)
	void ServerSwitchWeapon();

	/** Server-side weapon switch */
	void SwitchToNextWeapon();

	// ---------- Vectra: looting ----------

	void EnsureInventoryInput();
	void DoInteract();
	void DoToggleInventory();
	void SetInventoryOpen(bool bOpen);
	void UpdateInteractFocus();
	AActor* TraceForInteractable() const;
	bool CanAccessInventory(const UVectraInventoryComponent* InInventory) const;
	void SpawnDeathBag();
	void CreateGameHUD();
	void DestroyGameHUD();

	UFUNCTION()
	void OnRep_LootingContainer();

	UFUNCTION(Server, Reliable)
	void ServerInteract(AActor* Target);

	UFUNCTION(Server, Reliable)
	void ServerStopLooting();

	UFUNCTION(Server, Reliable)
	void ServerTransferSlot(UVectraInventoryComponent* From, int32 Index, UVectraInventoryComponent* To);

	UFUNCTION(Server, Reliable)
	void ServerMoveWithinInventory(int32 Index);

	UFUNCTION(Server, Reliable)
	void ServerDropSlot(UVectraInventoryComponent* From, int32 Index);

	// ---------- Vectra: guns as hotbar items ----------

	void DoSelectHotbar(int32 Slot);

	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 Slot);

	/** Server: picks a hotbar slot (same slot again = put the gun away) */
	void SelectHotbarSlot(int32 Slot);

	/** Server: makes the gun in your hand match the selected hotbar slot, and removes guns you no longer carry */
	void RefreshEquippedWeapon();

	/** Server: puts this weapon class in your hands, spawning it if needed */
	void EquipWeaponClass(UClass* WeaponClass);

	/** Server: puts the current gun away */
	void HolsterWeapon();

	/** Set once this machine has run the death reaction */
	bool bDeathHandled = false;

public:

	/** Handle incoming damage */
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

public:

	/** Handles aim inputs from either controls or UI interfaces */
	virtual void DoAim(float Yaw, float Pitch) override;

	/** Handles move inputs from either controls or UI interfaces */
	virtual void DoMove(float Right, float Forward)  override;

	/** Handles jump start inputs from either controls or UI interfaces */
	virtual void DoJumpStart()  override;

	/** Handles jump end inputs from either controls or UI interfaces */
	virtual void DoJumpEnd()  override;

	/** Handles start firing input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStartFiring();

	/** Handles stop firing input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStopFiring();

	/** Handles switch weapon input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoSwitchWeapon();

public:

	//~Begin IShooterWeaponHolder interface

	/** Attaches a weapon's meshes to the owner */
	virtual void AttachWeaponMeshes(AShooterWeapon* Weapon) override;

	/** Plays the firing montage for the weapon */
	virtual void PlayFiringMontage(UAnimMontage* Montage) override;

	/** Applies one shot of patterned recoil to the owner */
	virtual void AddWeaponRecoil(FVector2D Kick) override;

	/** Updates the weapon's HUD with the current ammo count */
	virtual void UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize) override;

	/** Calculates and returns the aim location for the weapon */
	virtual FVector GetWeaponTargetLocation() override;

	/** Gives a weapon of this class to the owner */
	virtual void AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass) override;

	/** Activates the passed weapon */
	virtual void OnWeaponActivated(AShooterWeapon* Weapon) override;

	/** Deactivates the passed weapon */
	virtual void OnWeaponDeactivated(AShooterWeapon* Weapon) override;

	/** Notifies the owner that the weapon cooldown has expired and it's ready to shoot again */
	virtual void OnSemiWeaponRefire() override;

	//~End IShooterWeaponHolder interface

protected:

	/** Returns true if the character already owns a weapon of the given class */
	AShooterWeapon* FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const;

	/** Called when this character's HP is depleted */
	void Die();

	/** Called to allow Blueprint code to react to this character's death */
	UFUNCTION(BlueprintImplementableEvent, Category="Shooter", meta = (DisplayName = "On Death"))
	void BP_OnDeath();

	/** Called from the respawn timer to destroy this character and force the PC to respawn */
	void OnRespawn();

public:

	/** Returns true if the character is dead */
	bool IsDead() const;

	// ---------- Vectra: looting ----------

	UVectraInventoryComponent* GetInventory() const { return Inventory; }

	UVectraBuildComponent* GetBuildComponent() const { return BuildComponent; }

	UVectraGatherComponent* GetGatherComponent() const { return GatherComponent; }

	UVectraCraftingComponent* GetCraftingComponent() const { return CraftingComponent; }

	UVectraSurvivalComponent* GetSurvivalComponent() const { return SurvivalComponent; }

	// ---------- Vectra: health ----------

	float GetHealth() const { return CurrentHP; }
	float GetMaxHealth() const { return MaxHP; }

	/** Server: add health (clamped to max) */
	void Heal(float Amount);

	/** Server: damage from hunger / thirst / cold that ignores armor */
	void TakeStarvationDamage(float Amount);

	/** Server: seconds since we last took damage */
	float GetTimeSinceDamaged() const;

	/** Server: put health straight to a value (loading a save) */
	void SetHealthDirect(float Value);

	/** Server: drops items on the ground in front of the player (e.g. crafted with a full inventory) */
	void DropItemAtFeet(FName ItemId, int32 Amount);

	/** Server -> owner: "+12 Wood" feedback. NAME_None means the inventory was full */
	UFUNCTION(Client, Unreliable)
	void ClientGatherFeedback(FName ItemId, int32 Amount);

	/** Recent gather lines for the HUD */
	FText GetGatherFeedText() const;

	struct FGatherFeedEntry
	{
		FString Message;
		FName ItemId;
		int32 Amount = 0;
		double Time = 0.0;
	};
	TArray<FGatherFeedEntry> GatherFeed;


	/** Dev cheat: fills your inventory with building resources. Type VectraGiveResources in the console */
	UFUNCTION(Exec)
	void VectraGiveResources();

	UFUNCTION(Server, Reliable)
	void ServerGiveResources();

	virtual void PossessedBy(AController* NewController) override;

	bool bGaveStarterKit = false;

	/** Furnace window's on/off button */
	UFUNCTION(Server, Reliable)
	void ServerToggleFurnace();

	/** R with a gun: reload from the ammo in your inventory */
	void DoReload();

	UFUNCTION(Server, Reliable)
	void ServerReload();

	void FinishReload();

	/** Server -> owner: a short message in the feed (e.g. "No Pistol Ammo") */
	UFUNCTION(Client, Unreliable)
	void ClientNotice(const FString& Message);

	/** "12 / 30    90 5.56 Rifle Ammo" for the HUD */
	FText GetAmmoText() const;

	virtual void OnWeaponAmmoChanged(AShooterWeapon* Weapon, int32 Loaded) override;
	virtual void OnWeaponEmpty(AShooterWeapon* Weapon) override;

	FTimerHandle ReloadTimer;
	float ReloadTime = 2.0f;

	/** Hotbar slot the held gun came from */
	int32 EquippedSlot = -1;

	void DoBuildCycle();
	void DoBuildRotate();

	AVectraLootContainer* GetLootingContainer() const { return LootingContainer; }
	bool IsInventoryOpen() const { return bInventoryOpen; }
	FText GetInteractPromptText() const { return InteractPromptText; }
	int32 GetSelectedHotbarSlot() const { return SelectedHotbarSlot; }

	/** Called by the inventory UI */
	void HandleInventorySlotClicked(UVectraInventoryComponent* SlotInventory, int32 Index, bool bRightClick);

	/** Server: opens a container for this player */
	void StartLooting(AVectraLootContainer* Container);

	/** Server: closes the open container */
	void StopLooting();
};
