// Vectra - puts whatever non-gun item is on the selected hotbar slot into the character's hands

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/VectraHeldItemTypes.h"
#include "VectraHeldItemComponent.generated.h"

class AShooterCharacter;
class UAnimInstance;
class UAnimMontage;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;

/**
 *  Lives on the player character.
 *  - The server sets HeldItemId from the selected hotbar slot; it replicates to everyone, so other players
 *    see what you hold too (the slot itself is owner-only).
 *  - Every machine attaches the item's model to the HandGrip_R socket: a first-person copy on the arms
 *    (only you see it) and a third-person copy on the body (everyone else, plus your shadow).
 *  - While a non-gun item is out, the arms and body use the pistol (one-handed) or rifle (two-handed)
 *    anim Blueprints, so the hand is raised and closed around the item. Nothing in hand: default anims.
 *  - Use motions (tool swing, throw, eat) play a montage if Astra set one for that grip style, otherwise
 *    a short code-driven wrist motion of the item.
 *  Guns are not handled here: their weapon Blueprint attaches its own meshes to the same socket.
 */
UCLASS(ClassGroup=(Vectra), meta=(BlueprintSpawnableComponent))
class VECTRA_API UVectraHeldItemComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraHeldItemComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Server: what's in hand now (None, or a gun = nothing drawn here) */
	void SetHeldItem(FName ItemId);

	UFUNCTION(BlueprintPure, Category="Vectra|Held Item")
	FName GetHeldItemId() const { return HeldItemId; }

	UFUNCTION(BlueprintPure, Category="Vectra|Held Item")
	EVectraGripStyle GetGripStyle() const { return Grip.Style; }

	UFUNCTION(BlueprintPure, Category="Vectra|Held Item")
	bool IsTwoHanded() const { return Grip.bTwoHanded; }

	/** 0 at rest, rises to 1 and back during a use motion (swing, throw, eat). For anim Blueprints */
	UFUNCTION(BlueprintPure, Category="Vectra|Held Item")
	float GetUseAlpha() const { return UseAlpha; }

	/**
	 *  World transform where the left hand should go for a two-handed item, on the arms (bFirstPerson)
	 *  or the body. Returns false when the left hand is free
	 */
	UFUNCTION(BlueprintPure, Category="Vectra|Held Item")
	bool GetLeftHandTarget(bool bFirstPerson, FTransform& OutWorld) const;

	/** Play a use motion on this machine (the local player calls it the moment they click) */
	void PlayUseMotion(float Duration = 0.35f);

	/** Local: lower the item before a swap (a hotbar key was pressed) */
	void BeginPutAway();

	/** 0 when ready, up to 1 while being drawn or put away: for anim Blueprints */
	UFUNCTION(BlueprintPure, Category="Vectra|Held Item")
	float GetLoweredAlpha() const;

	/** Server: play a use motion for everyone else (the owner already played theirs) */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastUseMotion(float Duration);

	/** Real models per item id, set by Astra on the character Blueprint. Missing ids use placeholder shapes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Art")
	TMap<FName, FVectraHeldItemArt> ArtOverrides;

	/** Arms / body anims while a one-handed or two-handed item is out. Empty = borrow the pistol / rifle weapon's */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Animation")
	TSubclassOf<UAnimInstance> OneHandFirstPersonAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Animation")
	TSubclassOf<UAnimInstance> OneHandThirdPersonAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Animation")
	TSubclassOf<UAnimInstance> TwoHandFirstPersonAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Animation")
	TSubclassOf<UAnimInstance> TwoHandThirdPersonAnim;

	/** Optional montages per grip style for the use motion (arms and body). When set, the code wrist motion is skipped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Animation")
	TMap<EVectraGripStyle, TObjectPtr<UAnimMontage>> FirstPersonUseMontages;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vectra|Held Item|Animation")
	TMap<EVectraGripStyle, TObjectPtr<UAnimMontage>> ThirdPersonUseMontages;

	/** Weapon Blueprints whose arms/body anims are borrowed when the slots above are empty */
	UPROPERTY(EditAnywhere, Category="Vectra|Held Item|Animation")
	FSoftClassPath OneHandWeaponForAnims = FSoftClassPath(TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"));

	UPROPERTY(EditAnywhere, Category="Vectra|Held Item|Animation")
	FSoftClassPath TwoHandWeaponForAnims = FSoftClassPath(TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"));

protected:

	UFUNCTION()
	void OnRep_HeldItem();

	/** Rebuilds both models for HeldItemId */
	void RebuildVisuals();
	void ClearVisuals();
	USceneComponent* BuildModel(USkeletalMeshComponent* Mesh, bool bFirstPerson, TArray<TObjectPtr<UPrimitiveComponent>>& OutParts,
		TObjectPtr<USceneComponent>& OutLeftHand);

	/** Picks the arms / body anim classes for what's in hand (only when no gun is out) */
	void UpdateAnimClasses();
	void ResolveAnimClasses(bool bTwoHanded, TSubclassOf<UAnimInstance>& OutFP, TSubclassOf<UAnimInstance>& OutTP) const;

	AShooterCharacter* GetCharacter() const;

	UPROPERTY(ReplicatedUsing=OnRep_HeldItem)
	FName HeldItemId = NAME_None;

	/** The item the models were last built for */
	FName ShownItemId = NAME_None;
	bool bShownLocal = false;

	FVectraHeldGrip Grip;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> FirstPersonRoot;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> ThirdPersonRoot;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> FirstPersonLeftHand;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> ThirdPersonLeftHand;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> Parts;

	/** The anim classes the meshes had before any item or gun, restored when the hands are empty */
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> DefaultFirstPersonAnim;

	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> DefaultThirdPersonAnim;

	/** True while this component (not a gun) chose the meshes' anim classes */
	bool bOverridingAnims = false;

	/** Use motion: -1 idle, else 0..1 */
	float UseProgress = -1.f;
	float UseDuration = 0.35f;
	float UseAlpha = 0.f;

	float DrawProgress = 1.f;
	float PutAwayProgress = 0.f;
	bool bPuttingAway = false;
	double PutAwayStarted = 0.0;
};
