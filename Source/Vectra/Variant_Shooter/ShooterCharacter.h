// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "VectraCharacter.h"
#include "ShooterWeaponHolder.h"
#include "Crafting/VectraSleepingBag.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.generated.h"

class AShooterWeapon;
class UInputAction;
class UInputComponent;
class UPawnNoiseEmitterComponent;
class UInputMappingContext;
class UVectraBuildComponent;
class UVectraGatherComponent;
class UVectraHeldItemComponent;
class USoundBase;
class UVectraSurvivalComponent;
class UVectraAbilityComponent;
class UVectraCosmeticsComponent;
class AVectraReconDrone;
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

	/** Draws the item in your hands (rock, tools, meds, grenades, kits...) on the hand socket, for you and everyone else */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraHeldItemComponent* HeldItemComponent;

	/** Crafting queue */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraCraftingComponent* CraftingComponent;

	/** Food, water and healing items */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraSurvivalComponent* SurvivalComponent;

	/** The character picked (Vex, Warden...): Q / Z abilities and passive */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraAbilityComponent* AbilityComponent;

	/** The skin this player wears (from their profile, replicated to everyone) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraCosmeticsComponent* CosmeticsComponent;

	/** Worn armor: slot 0 head, 1 chest, 2 legs */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVectraInventoryComponent* WearInventory;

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

	/** Q tactical, Z ultimate, H character select, L lock menu, T team invite. Created in code */
	UPROPERTY(Transient)
	UInputAction* VectraTacticalAction;

	UPROPERTY(Transient)
	UInputAction* VectraUltimateAction;

	UPROPERTY(Transient)
	UInputAction* VectraHeroSelectAction;

	UPROPERTY(Transient)
	UInputAction* VectraLockMenuAction;

	UPROPERTY(Transient)
	UInputAction* VectraTeamInviteAction;

	UPROPERTY(Transient)
	UInputAction* VectraMapAction;
	/** Esc (F10 in the editor, where Esc stops play): closes windows, or opens the pause menu */
	UPROPERTY(Transient)
	UInputAction* VectraPauseAction;

	/** Hotbar slot in hand (-1 = nothing). Server-owned */
	UPROPERTY(Replicated)
	int32 SelectedHotbarSlot = -1;

	/** What this player has open: a crate, box, furnace, tool cupboard... anything with an inventory (server-set, sent to the owner) */
	UPROPERTY(ReplicatedUsing=OnRep_LootingContainer)
	TObjectPtr<AActor> LootingContainer;

	/** Walk further than this from an open container and it closes */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta = (Units = "cm"))
	float MaxLootDistance = 350.0f;

	/** How far you can reach to interact */
	UPROPERTY(EditAnywhere, Category="Vectra|Loot", meta = (Units = "cm"))
	float InteractTraceDistance = 300.0f;

	/** Local-only UI state */
	bool bInventoryOpen = false;
	bool bHeroSelectOpen = false;
	bool bMapOpen = false;

	/** Workbench tech tree window: the level shown (0 = closed). Local only */
	int32 TechTreeLevel = 0;
	bool bPauseMenuOpen = false;
	TWeakObjectPtr<AActor> LockPanelTarget;
	bool bLockPanelSetMode = false;
	TWeakObjectPtr<AShooterCharacter> FocusedDowned;

	/** Whether the mouse is currently freed for UI (applied in Tick when windows open/close) */
	bool bMouseModeUI = false;

	/** Flying Warden's drone: movement goes to it and the body stands still */
	TWeakObjectPtr<AVectraReconDrone> PilotedDrone;
	bool bPilotingDrone = false;
	FRotator PrePilotRotation = FRotator::ZeroRotator;

	/** Local: we already clicked a respawn option */
	bool bRespawnRequested = false;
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

	// ---------- downed / revive ----------

	/** On a team, a lethal hit knocks you down instead; a teammate can pick you up (E) */
	UPROPERTY(ReplicatedUsing=OnRep_Downed)
	bool bDowned = false;

	/** Bleed-out pool while downed (100-HP scale): drains over 30 s, damage takes it faster */
	UPROPERTY(Replicated)
	float DownedHealth = 0.0f;

	/** 0..1 while someone is picking you up */
	UPROPERTY(Replicated)
	float ReviveProgress = 0.0f;

	/** 0..1 while an enemy is finishing you off */
	UPROPERTY(Replicated)
	float FinishProgress = 0.0f;

	/** Who is picking us up: 0 nobody, 1 a teammate, 2 ourselves (Quantum Suture Kit) */
	UPROPERTY(ReplicatedUsing=OnRep_DownedAction)
	uint8 ReviveKind = 0;

	/** An enemy is holding E on us */
	UPROPERTY(ReplicatedUsing=OnRep_DownedAction)
	bool bBeingFinished = false;

	/** The downed player we're holding E on (everyone sees it, for the kneel / finisher animation) */
	UPROPERTY(ReplicatedUsing=OnRep_HelpTarget)
	TObjectPtr<AShooterCharacter> HelpTarget;

	UPROPERTY(Replicated)
	bool bHelpIsFinish = false;

	UFUNCTION()
	void OnRep_DownedAction();

	UFUNCTION()
	void OnRep_HelpTarget();

	/** Server: set/clear who we're holding E on */
	void SetHelpTarget(AShooterCharacter* Target, bool bFinish);

	/** Seconds the bleed-out pool lasts this time (30, shorter for quick re-knocks) */
	UPROPERTY(Replicated)
	float BleedOutSeconds = 30.0f;

	/** Server: who is picking us up (can be ourselves with a Suture Kit) */
	TWeakObjectPtr<AShooterCharacter> Reviver;

	/** Server: the enemy finishing us */
	TWeakObjectPtr<AShooterCharacter> Finisher;

	/** Server: knocks in a row without a real recovery, and when we were last picked up */
	int32 QuickDownCount = 0;
	double LastRevivedTime = -1000.0;

	/** Server: next time we check if anyone on our team is still standing */
	double NextTeamCheckTime = 0.0;

	/** Local: we're holding E on a downed player (or ourselves); move and fire are off */
	TWeakObjectPtr<AShooterCharacter> LocalHoldTarget;

	UFUNCTION()
	void OnRep_Downed();

	/** Server */
	bool ShouldGoDowned() const;
	void EnterDowned();
	void FinishRevive();
	void TickDowned(float DeltaSeconds);
	bool HasStandingTeammate() const;
	bool HasSutureKit() const;

	/** Server: whoever was picking us up / finishing us lets go (progress starts over) */
	void ClearReviver();
	void ClearFinisher();

	/** Server: we let go of whoever we were holding E on */
	void StopHelping();

	/** Interact released: stop holding a revive / finish */
	void DoInteractReleased();

	// ---------- death screen / respawn ----------

	/** Bags and beacons we can wake up on (sent to the owner when we die) */
	UPROPERTY(Replicated)
	TArray<FVectraRespawnOption> RespawnOptions;

	/** Server time we died */
	double DeathTime = 0.0;
	bool bRespawnChosen = false;

	// ---------- scan markers (local) ----------

	struct FVectraMarker
	{
		FVector Location;
		uint8 Kind = 0;
		double Expires = 0.0;
	};
	TArray<FVectraMarker> Markers;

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

	/** Shows / hides the mouse depending on which windows are open */
	void RefreshMouseMode();

	/** Server: armor reduction, headshots, character passives */
	float ModifyIncomingDamage(float Damage, struct FDamageEvent const& DamageEvent, AActor* DamageCauser);

	/** Set by ModifyIncomingDamage for the hit being processed */
	bool bLastHitWasHead = false;

	/** Server: tell whoever shot us what the hit did */
	void SendHitFeedback(AController* EventInstigator, AActor* DamageCauser, float ShieldDamage, float HealthDamage, uint8 Flags);


	/** The thing under the crosshair that a lock can go on (door or box) */
	AActor* TraceForLockable(float Distance) const;

	// ---------- Vectra: abilities, locks, teams (input) ----------

	void DoTactical();
	void DoUltimate();
	void DoHeroSelect();

	/** M: the map */
	void DoMap();
	void DoLockMenu();
	void DoTeamInvite();
	void DoPauseMenu();

	/** Left click while holding a key lock or code lock */
	bool TryAttachHeldLock();

	/** Hold E on a downed player: teammates pick up, enemies finish. Target == this: Suture Kit self-revive */
	UFUNCTION(Server, Reliable)
	void ServerStartRevive(AShooterCharacter* Target);

	/** Let go of E */
	UFUNCTION(Server, Reliable)
	void ServerStopRevive();

	UFUNCTION(Server, Reliable)
	void ServerEquipArmor(int32 Index);

	UFUNCTION(Server, Reliable)
	void ServerUnequipArmor(int32 WearIndex);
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

	/** A click used the item in hand (meds, charge, throw): play its use motion here and for everyone else */
	void PlayHeldUseMotion();

	UFUNCTION(Server, Unreliable)
	void ServerHeldUseMotion();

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

	/** Server: hand the choice of bag to the controller and start the respawn timer */
	void BeginRespawn(int32 BagId);

public:

	/** Returns true if the character is dead */
	bool IsDead() const;

	// ---------- Vectra: looting ----------

	UVectraInventoryComponent* GetInventory() const { return Inventory; }

	UVectraBuildComponent* GetBuildComponent() const { return BuildComponent; }

	UVectraGatherComponent* GetGatherComponent() const { return GatherComponent; }

	UVectraHeldItemComponent* GetHeldItemComponent() const { return HeldItemComponent; }

	/** The gun in hand, or nullptr */
	AShooterWeapon* GetCurrentWeapon() const { return CurrentWeapon; }

	UVectraCraftingComponent* GetCraftingComponent() const { return CraftingComponent; }

	UVectraSurvivalComponent* GetSurvivalComponent() const { return SurvivalComponent; }

	UVectraAbilityComponent* GetAbilityComponent() const { return AbilityComponent; }

	UVectraInventoryComponent* GetWearInventory() const { return WearInventory; }

	// ---------- Vectra: downed / revive ----------

	bool IsDowned() const { return bDowned; }
	float GetDownedHealthPercent() const { return FMath::Clamp(DownedHealth / 100.0f, 0.0f, 1.0f); }
	float GetReviveProgress() const { return ReviveProgress; }
	float GetFinishProgress() const { return FinishProgress; }
	bool IsSelfReviving() const { return ReviveKind == 2; }
	bool IsBeingFinished() const { return bBeingFinished; }
	float GetBleedOutSeconds() const { return BleedOutSeconds; }

	/** Local: true while we hold E on a downed player or on ourselves */
	bool IsHoldingRevive() const { return LocalHoldTarget.IsValid(); }
	AShooterCharacter* GetLocalHoldTarget() const { return LocalHoldTarget.Get(); }
	bool HasSutureKitLocal() const { return HasSutureKit(); }

	/** Same team (by the replicated team list, so it works on clients too) */
	static bool AreTeammates(const AShooterCharacter* A, const AShooterCharacter* B);

	/** Item that lets a downed player pick themselves up */
	static const FName SutureKitItem;

	/** Downed teammate under the crosshair (local) */
	AShooterCharacter* GetFocusedDowned() const { return FocusedDowned.Get(); }

	// ---------- Vectra: death screen ----------

	const TArray<FVectraRespawnOption>& GetRespawnOptions() const { return RespawnOptions; }

	/** Death screen button (local). 0 = a random beach */
	void RequestRespawn(int32 BagId);

	bool HasRequestedRespawn() const { return bRespawnRequested; }

	UFUNCTION(Server, Reliable)
	void ServerChooseRespawn(int32 BagId);

	// ---------- Vectra: locks ----------

	/** Server -> owner: show the keypad for a door / box (bSetCode = the "pick a code" version) */
	UFUNCTION(Client, Reliable)
	void ClientOpenLockPanel(AActor* Target, bool bSetCode);

	/** Keypad buttons. Action is a VectraLocks::EAction */
	UFUNCTION(Server, Reliable)
	void ServerLockAction(AActor* Target, uint8 Action, const FString& Code);

	void OpenLockPanel(AActor* Target, bool bSetCode);
	void CloseLockPanel();
	AActor* GetLockPanelTarget() const { return LockPanelTarget.Get(); }
	bool IsLockPanelSetMode() const { return bLockPanelSetMode; }

	// ---------- Vectra: teams ----------

	/** Name of whoever invited us (owner only, empty = none) */
	UPROPERTY(Replicated)
	FString PendingInviteFrom;

	/** Server: the world state tells us about an invite */
	void SetPendingInviteFrom(const FString& InviterName) { PendingInviteFrom = InviterName; }

	UFUNCTION(Server, Reliable)
	void ServerTeamInvite(AShooterCharacter* Target);

	UFUNCTION(Server, Reliable)
	void ServerTeamAccept();

	UFUNCTION(Server, Reliable)
	void ServerTeamDecline();

	UFUNCTION(Server, Reliable)
	void ServerTeamLeave();

	/** Tool cupboard window buttons: 0 = take me off the list, 1 = clear the list */
	UFUNCTION(Server, Reliable)
	void ServerCupboardAction(uint8 Action);

	// ---------- Vectra: characters ----------

	bool IsHeroSelectOpen() const { return bHeroSelectOpen; }
	void SetHeroSelectOpen(bool bOpen);

	// ---------- Vectra: map and team pings ----------

	bool IsMapOpen() const { return bMapOpen; }

	/** Server -> owner: E on a workbench opens its tech tree */
	UFUNCTION(Client, Reliable)
	void ClientOpenTechTree(int32 BenchLevel);

	int32 GetTechTreeLevel() const { return TechTreeLevel; }
	void CloseTechTree();
	void SetMapOpen(bool bOpen);

	/** Pings your team (or just you, solo) has on the map. Server-set, owner only */
	const TArray<FVectraMapPing>& GetTeamPings() const { return TeamPings; }

	/** Where your teammates are, any distance away. Server-set every second, owner only */
	const TArray<FVectraTeammateSpot>& GetTeammateSpots() const { return TeammateSpots; }
	void SetTeammateSpots(const TArray<FVectraTeammateSpot>& InSpots);
	void SetTeamPings(const TArray<FVectraMapPing>& InPings);

	/** Kind 0 = ping, 1 = mark the base */
	UFUNCTION(Server, Reliable)
	void ServerAddPing(FVector_NetQuantize Location, uint8 Kind);

	UFUNCTION(Server, Reliable)
	void ServerRemovePing(int32 PingId);

protected:

	UPROPERTY(Replicated)
	TArray<FVectraMapPing> TeamPings;

	UPROPERTY(Replicated)
	TArray<FVectraTeammateSpot> TeammateSpots;

public:

	// ---------- Vectra: pause menu (resume / leave server / quit) ----------

	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }
	void SetPauseMenuOpen(bool bOpen);

	/** Disconnects (or stops hosting) and goes back to the main menu */
	void LeaveServer();

	UVectraCosmeticsComponent* GetCosmeticsComponent() const { return CosmeticsComponent; }

	UFUNCTION(Server, Reliable)
	void ServerPickHero(uint8 Hero);

	/** Server -> client: heat scan / recon drone / Warden's sense. Kind 0 scan, 1 sense, 2 drone */
	UFUNCTION(Client, Unreliable)
	void ClientShowMarkers(const TArray<FVector_NetQuantize>& Locations, uint8 Kind, float Duration);

	/** Live markers for the HUD: location and kind */
	void GetActiveMarkers(TArray<TPair<FVector, uint8>>& Out) const;

	// ---------- Vectra: hit feedback (hit markers, damage numbers, shield break) ----------

	/** Flags for ClientHitFeedback */
	enum EVectraHitFlags : uint8 { HitHead = 1, HitShieldBroke = 2, HitDowned = 4, HitKilled = 8 };

	/** Server -> the shooter: we hit someone. Damage on the 100-HP scale, split into shield and health */
	UFUNCTION(Client, Unreliable)
	void ClientHitFeedback(FVector_NetQuantize Location, float ShieldDamage, float HealthDamage, uint8 Flags);

	/** One floating damage number (local player only) */
	struct FVectraDamageNumber
	{
		FVector Location;
		int32 Amount = 0;
		uint8 Kind = 0;      // 0 health, 1 shield, 2 headshot health
		double Time = 0.0;
		float Drift = 0.f;   // sideways offset so numbers from fast fire don't stack
	};

	const TArray<FVectraDamageNumber>& GetDamageNumbers() const { return DamageNumbers; }

	/** Seconds since the last hit marker / shield break, and the flags of that hit */
	double GetLastHitMarkerTime() const { return LastHitMarkerTime; }
	uint8 GetLastHitMarkerFlags() const { return LastHitMarkerFlags; }
	double GetLastShieldBreakTime() const { return LastShieldBreakTime; }

	/** Sounds for the shooter (empty = silent until the audio pass fills them) */
	UPROPERTY(EditAnywhere, Category="Vectra|Hit Feedback")
	TSoftObjectPtr<USoundBase> HitMarkerSound;

	UPROPERTY(EditAnywhere, Category="Vectra|Hit Feedback")
	TSoftObjectPtr<USoundBase> HeadshotSound;

	UPROPERTY(EditAnywhere, Category="Vectra|Hit Feedback")
	TSoftObjectPtr<USoundBase> ShieldBreakSound;

	/** Played instead of the hit sound when the hit downs or kills */
	UPROPERTY(EditAnywhere, Category="Vectra|Hit Feedback")
	TSoftObjectPtr<USoundBase> DownedSound;

	UPROPERTY(EditAnywhere, Category="Vectra|Hit Feedback")
	TSoftObjectPtr<USoundBase> KillSound;

protected:

	TArray<FVectraDamageNumber> DamageNumbers;
	double LastHitMarkerTime = -100.0;
	uint8 LastHitMarkerFlags = 0;
	double LastShieldBreakTime = -100.0;

public:

	/** Server: pushes the hero the world state has for us into the ability component */
	void SyncHeroFromWorldState();

	// ---------- Vectra: Warden's recon drone ----------

	/** Server and the pilot's machine: hand the controls and camera to a drone (nullptr = back to the body) */
	void SetPilotedDrone(AVectraReconDrone* Drone);
	AVectraReconDrone* GetPilotedDrone() const { return PilotedDrone.Get(); }
	bool IsPilotingDrone() const { return bPilotingDrone; }

	/** Dev cheats (console): VectraHero 1-5 picks a character, VectraCooldowns makes both abilities ready */
	UFUNCTION(Exec)
	void VectraHero(int32 Hero);

	UFUNCTION(Exec)
	void VectraCooldowns();

	UFUNCTION(Server, Reliable)
	void ServerDevResetCooldowns();

	// ---------- Vectra: sleepers (bodies that stay when a player logs off) ----------

	/** Server: the player logged off alive. The body stays where it is, asleep, and can be killed and looted */
	void EnterSleep(const FString& InPlayerId, const FString& InPlayerName);

	/** Server: the owner is back. Call right before they possess this body */
	void WakeUp();

	bool IsSleeping() const { return bSleeping; }

	/** Server only: the logged-off player's id (their PlayerState is gone) */
	const FString& GetSleeperId() const { return SleeperId; }
	const FString& GetSleeperName() const { return SleeperName; }

	/** Server: the sleeping body of a player, if there is one */
	static AShooterCharacter* FindSleeper(const UWorld* World, const FString& PlayerId);

protected:

	UPROPERTY(ReplicatedUsing=OnRep_Sleeping)
	bool bSleeping = false;

	UPROPERTY(Replicated)
	FString SleeperName;

	FString SleeperId;

	/** Set by WakeUp so PossessedBy doesn't load the save over the body */
	bool bWokeFromSleep = false;

	UFUNCTION()
	void OnRep_Sleeping();

	/** Art hook (Astra): play the lying-down pose / get up. Runs on every machine */
	UFUNCTION(BlueprintImplementableEvent, Category="Vectra|Sleeping")
	void BP_OnSleepingChanged(bool bNowSleeping);

	/** Art hook (Astra): knocked down / got back up or died (crawl pose on, off). Runs on every machine */
	UFUNCTION(BlueprintImplementableEvent, Category="Vectra|Downed")
	void BP_OnDownedChanged(bool bNowDowned);

	/** Art hook (Astra): someone started or stopped picking us up (0 = nobody, 1 = teammate, 2 = ourselves with a Suture Kit)
	 *  or finishing us (bFinishing). Runs on every machine */
	UFUNCTION(BlueprintImplementableEvent, Category="Vectra|Downed")
	void BP_OnDownedActionChanged(uint8 NewReviveKind, bool bFinishing);

	/** Art hook (Astra): we started/stopped holding E on a downed player (kneel / finisher animation).
	 *  Target is null when we let go. Runs on every machine */
	UFUNCTION(BlueprintImplementableEvent, Category="Vectra|Downed")
	void BP_OnHelpingDownedChanged(AShooterCharacter* Target, bool bFinishing);

public:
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

	/** Dev cheat: the raid and base defense set (explosives, launcher, traps, sentry, walls). Type VectraGiveRaidKit in the console */
	UFUNCTION(Exec)
	void VectraGiveRaidKit();

	UFUNCTION(Server, Reliable)
	void ServerGiveRaidKit();

	/** Dev cheat: starts a cargo airship event now. Type VectraCargoEvent in the console */
	UFUNCTION(Exec)
	void VectraCargoEvent();

	UFUNCTION(Server, Reliable)
	void ServerStartCargoEvent();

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

	/** Owner -> server: place the held Breach/Shaped Charge where we're looking */
	UFUNCTION(Server, Reliable)
	void ServerPlaceCharge();

	/** Server -> owner: held in place by a Jaw-Snare for a few seconds (the server does the same) */
	UFUNCTION(Client, Reliable)
	void ClientSetRooted(float Seconds);

	/** Server -> owner: a Jolt-X hit scrambles your compass and map markers for a moment */
	UFUNCTION(Client, Unreliable)
	void ClientHudDisrupted(float Seconds);

	/** Local: HUD is scrambled until this world time (Jolt-X) */
	double HudDisruptedUntil = 0.0;
	bool IsHudDisrupted() const;

	/** Server: run faster for a while (Adrenaline Pen). Sets the movement on the server and the owner together */
	void ApplySpeedBoost(float Multiplier, float Seconds);

	UFUNCTION(Client, Reliable)
	void ClientSpeedBoost(float Multiplier, float Seconds);

	/** Both sides: sets the movement component's boost and schedules it back to 1 */
	void SetSpeedBoostLocal(float Multiplier, float Seconds);
	FTimerHandle SpeedBoostTimer;

	/** Owner -> server: fit the attachment in this inventory slot to the held gun */
	UFUNCTION(Server, Reliable)
	void ServerFitAttachment(int32 Index);

	/** Owner -> server: take an attachment (0 sight, 1 muzzle, 2 magazine, 3 grip) off the held gun */
	UFUNCTION(Server, Reliable)
	void ServerRemoveAttachment(int32 ModSlot);

	/** Owner -> server: throw the held Slag-Flask / Blast-Pack / Pyre-Shaft, or fire the Apex-Breacher */
	UFUNCTION(Server, Reliable)
	void ServerUseRaidItem();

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

	/** Right mouse released: stop aiming down the sight */
	void DoAimReleased();

	/** Local only: right mouse held with a gun out. The camera zooms by the sight's AimZoom */
	bool bAimHeld = false;
	void TickAimZoom();
	void DoBuildRotate();

	/** The open crate / box / furnace, if it's a loot container */
	AVectraLootContainer* GetLootingContainer() const;

	/** Whatever is open (could be a tool cupboard) */
	AActor* GetLootingActor() const { return LootingContainer; }

	/** The open thing's inventory */
	UVectraInventoryComponent* GetLootingInventory() const;

	/** Title for the loot window */
	FText GetLootingTitle() const;

	/** Inventory, keypad, character select or the death screen is up */
	bool IsAnyWindowOpen() const;
	bool IsInventoryOpen() const { return bInventoryOpen; }
	FText GetInteractPromptText() const { return InteractPromptText; }
	int32 GetSelectedHotbarSlot() const { return SelectedHotbarSlot; }

	/** Called by the inventory UI */
	void HandleInventorySlotClicked(UVectraInventoryComponent* SlotInventory, int32 Index, bool bRightClick);

	/** Server: opens anything with an inventory (crate, box, furnace, tool cupboard) for this player */
	void StartLooting(AActor* Container);

	/** Server: closes the open container */
	void StopLooting();
};
