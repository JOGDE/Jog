// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShooterWeaponHolder.h"
#include "Animation/AnimInstance.h"
#include "ShooterWeapon.generated.h"

class IShooterWeaponHolder;
class AShooterProjectile;
class USkeletalMeshComponent;
class UAnimMontage;
class UAnimInstance;

/**
 *  Base class for a simple first person shooter weapon
 *  Provides both first person and third person perspective meshes
 *  Handles ammo and firing logic
 *  Interacts with the weapon owner through the ShooterWeaponHolder interface
 */
UCLASS(abstract)
class VECTRA_API AShooterWeapon : public AActor
{
	GENERATED_BODY()
	
	/** First person perspective mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** Third person perspective mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* ThirdPersonMesh;

protected:

	/** Cast pointer to the weapon owner */
	IShooterWeaponHolder* WeaponOwner;

	/** Type of projectiles this weapon will shoot */
	UPROPERTY(EditAnywhere, Category="Ammo")
	TSubclassOf<AShooterProjectile> ProjectileClass;

	/** Number of bullets in a magazine */
	UPROPERTY(EditAnywhere, Category="Ammo", meta = (ClampMin = 0, ClampMax = 100))
	int32 MagazineSize = 10;

	/** Number of bullets in the current magazine */
	UPROPERTY(ReplicatedUsing=OnRep_CurrentBullets)
	int32 CurrentBullets = 0;

	/** Players' guns load from their inventory and stop when empty; NPC guns refill forever */
	UPROPERTY(Replicated)
	bool bUsesInventoryAmmo = false;

	/** True while a reload is in progress (can't shoot) */
	UPROPERTY(Replicated)
	bool bReloading = false;

	UFUNCTION()
	void OnRep_CurrentBullets();
	
	/** Animation montage to play when firing this weapon */
	UPROPERTY(EditAnywhere, Category="Animation")
	UAnimMontage* FiringMontage;

	/** AnimInstance class to set for the first person character mesh when this weapon is active */
	UPROPERTY(EditAnywhere, Category="Animation")
	TSubclassOf<UAnimInstance> FirstPersonAnimInstanceClass;

	/** AnimInstance class to set for the third person character mesh when this weapon is active */
	UPROPERTY(EditAnywhere, Category="Animation")
	TSubclassOf<UAnimInstance> ThirdPersonAnimInstanceClass;

	/** Unused in Vectra: there is no random spread ("bloom"). Kept so existing Blueprints still load */
	UPROPERTY(EditAnywhere, Category="Aim|Legacy", meta = (ClampMin = 0, ClampMax = 90, Units = "Degrees"))
	float AimVariance = 0.0f;

	/** Unused in Vectra: replaced by RecoilPattern. Kept so existing Blueprints still load */
	UPROPERTY(EditAnywhere, Category="Aim|Legacy", meta = (ClampMin = 0, ClampMax = 100))
	float FiringRecoil = 0.0f;

	/**
	 *  Fixed recoil pattern, one entry per shot, in degrees. X = yaw (+ right), Y = pitch (+ up).
	 *  Every spray kicks the view the same way, so players can learn to pull against it.
	 *  Leave empty to get a built-in pattern (rifle-style for full auto, single kick for semi auto).
	 */
	UPROPERTY(EditAnywhere, Category="Recoil")
	TArray<FVector2D> RecoilPattern;

	/** Multiplies every entry of the pattern */
	UPROPERTY(EditAnywhere, Category="Recoil", meta = (ClampMin = 0, ClampMax = 10))
	float RecoilScale = 1.0f;

	/** Stop shooting this long and the next shot starts the pattern from the top */
	UPROPERTY(EditAnywhere, Category="Recoil", meta = (ClampMin = 0, ClampMax = 5, Units = "s"))
	float RecoilResetTime = 0.35f;

	/** When a spray runs past the end of the pattern, loop over this many final entries */
	UPROPERTY(EditAnywhere, Category="Recoil", meta = (ClampMin = 1, ClampMax = 30))
	int32 RecoilLoopLength = 6;

	/** Index of the next pattern entry */
	int32 RecoilShotIndex = 0;

	/** Which gun item this is (several items share one weapon Blueprint). Drives stats and recoil */
	UPROPERTY(ReplicatedUsing=OnRep_GunItem)
	FName GunItem;

	/** Attachments fitted (packed, see Combat/VectraAttachmentTypes.h). Changes stats on top of the gun table */
	UPROPERTY(ReplicatedUsing=OnRep_GunItem)
	int32 GunMods = 0;

	/** From the sight: field of view is divided by this while aiming */
	float AimZoom = 1.0f;

	UFUNCTION()
	void OnRep_GunItem();

	/** From the gun table: seconds to reload, damage per bullet on the 100-HP scale (<= 0 = the projectile's own), pellets */
	float ReloadTime = 2.0f;
	float ShotDamage = -1.0f;
	int32 Pellets = 1;
	float PelletSpreadDeg = 0.0f;

	/** Name of the first person muzzle socket where projectiles will spawn */
	UPROPERTY(EditAnywhere, Category="Aim")
	FName MuzzleSocketName;

	/** Distance ahead of the muzzle that bullets will spawn at */
	UPROPERTY(EditAnywhere, Category="Aim", meta = (ClampMin = 0, ClampMax = 1000, Units = "cm"))
	float MuzzleOffset = 10.0f;

	/** If true, this weapon will automatically fire at the refire rate */
	UPROPERTY(EditAnywhere, Category="Refire")
	bool bFullAuto = false;

	/** Time between shots for this weapon. Affects both full auto and semi auto modes */
	UPROPERTY(EditAnywhere, Category="Refire", meta = (ClampMin = 0, ClampMax = 5, Units = "s"))
	float RefireRate = 0.5f;

	/** Game time of last shot fired, used to enforce refire rate on semi auto */
	float TimeOfLastShot = 0.0f;

	/** If true, the weapon is currently firing */
	bool bIsFiring = false;

	/** Timer to handle full auto refiring */
	FTimerHandle RefireTimer;

	/** Cast pawn pointer to the owner for AI perception system interactions */
	TObjectPtr<APawn> PawnOwner;

	/** Loudness of the shot for AI perception system interactions */
	UPROPERTY(EditAnywhere, Category="Perception", meta = (ClampMin = 0, ClampMax = 100))
	float ShotLoudness = 1.0f;

	/** Max range of shot AI perception noise */
	UPROPERTY(EditAnywhere, Category="Perception", meta = (ClampMin = 0, ClampMax = 100000, Units = "cm"))
	float ShotNoiseRange = 3000.0f;

	/** Tag to apply to noise generated by shooting this weapon */
	UPROPERTY(EditAnywhere, Category="Perception")
	FName ShotNoiseTag = FName("Shot");

public:	

	/** Constructor */
	AShooterWeapon();

protected:
	
	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay Cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** On clients the owner can arrive after BeginPlay */
	virtual void OnRep_Owner() override;

	/** Hooks this weapon up to its owner (runs once, on the server and on every client) */
	void InitializeWithOwner();

	/** Returns the recoil kick for the next shot and advances the pattern */
	FVector2D ConsumeRecoilKick();

	/** Fills RecoilPattern with a built-in pattern when the Blueprint left it empty */
	void BuildDefaultRecoilPattern();

	bool bInitializedWithOwner = false;

	// ---------- Vectra: first-person gun motion (local player only) ----------

	virtual void Tick(float DeltaSeconds) override;

	/** Visual kick of the gun model per shot, on top of the camera recoil */
	FVector VisualKickLocation = FVector::ZeroVector;
	FRotator VisualKickRotation = FRotator::ZeroRotator;

	/** Draw (0..1 after the gun comes out) and put-away (0..1 while lowering before a swap) */
	float DrawProgress = 1.f;
	float PutAwayProgress = 0.f;
	bool bPuttingAway = false;
	double PutAwayStarted = 0.0;

public:

	/** Degrees of model kick per degree of camera recoil, and how fast it settles */
	UPROPERTY(EditAnywhere, Category="Vectra|Feel")
	float VisualKickPerRecoil = 1.6f;

	UPROPERTY(EditAnywhere, Category="Vectra|Feel")
	float VisualKickBack = 1.6f;

	UPROPERTY(EditAnywhere, Category="Vectra|Feel")
	float VisualKickRecoverSpeed = 14.f;

	/** Seconds for the draw and put-away motions */
	UPROPERTY(EditAnywhere, Category="Vectra|Feel")
	float DrawTime = 0.22f;

	UPROPERTY(EditAnywhere, Category="Vectra|Feel")
	float PutAwayTime = 0.1f;

	/** Local: start lowering the gun (a hotbar key was pressed) */
	void BeginPutAway();

	/** 0 when ready, up to 1 while drawn / put away: for anim Blueprints */
	float GetLoweredAlpha() const;

protected:

protected:

	/** Called when the weapon's owner is destroyed */
	UFUNCTION()
	void OnOwnerDestroyed(AActor* DestroyedActor);

public:

	/** Activates this weapon and gets it ready to fire */
	void ActivateWeapon();

	/** Deactivates this weapon */
	void DeactivateWeapon();

	/** Start firing this weapon */
	void StartFiring();

	/** Stop firing this weapon */
	void StopFiring();

protected:

	/** Fire the weapon */
	virtual void Fire();

	/** Called when the refire rate time has passed while shooting semi auto weapons */
	void FireCooldownExpired();

	/** Fire a projectile towards the target location */
	virtual void FireProjectile(const FVector& TargetLocation);

	/** Calculates the spawn transform for projectiles shot by this weapon */
	FTransform CalculateProjectileSpawnTransform(const FVector& TargetLocation) const;

public:

	/** Returns the first person mesh */
	UFUNCTION(BlueprintPure, Category="Weapon")
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; };

	/** Returns the third person mesh */
	UFUNCTION(BlueprintPure, Category="Weapon")
	USkeletalMeshComponent* GetThirdPersonMesh() const { return ThirdPersonMesh; };

	/** Returns the first person anim instance class */
	const TSubclassOf<UAnimInstance>& GetFirstPersonAnimInstanceClass() const;

	/** Returns the third person anim instance class */
	const TSubclassOf<UAnimInstance>& GetThirdPersonAnimInstanceClass() const;

	/** Returns the magazine size */
	int32 GetMagazineSize() const { return MagazineSize; };

	/** Returns the current bullet count */
	int32 GetBulletCount() const { return CurrentBullets; }

	/** Server: switch to inventory ammo with this many rounds loaded */
	void SetInventoryAmmo(int32 Loaded);

	/** Server: sets the loaded rounds */
	void SetBullets(int32 Count);

	/** Server (and owner, through replication): becomes this gun item, taking its magazine, fire rate, damage and recoil pattern */
	void ApplyGunStats(FName Item, int32 Mods = 0);

	FName GetGunItem() const { return GunItem; }
	int32 GetGunMods() const { return GunMods; }
	float GetAimZoom() const { return AimZoom; }
	float GetReloadTime() const { return ReloadTime; }

	void SetReloading(bool bNew) { bReloading = bNew; }
	bool IsReloading() const { return bReloading; }
	bool UsesInventoryAmmo() const { return bUsesInventoryAmmo; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
