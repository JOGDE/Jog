// Vectra - Sentinel Auto-Sentry (auto turret) and Trip-Trigger Scatter (shotgun trap)
// Jonah (2026-12-15): placeable auto turrets that shoot on their own; only a gun and that gun's ammo go in.

#pragma once

#include "CoreMinimal.h"
#include "Inventory/VectraLootContainer.h"
#include "Crafting/VectraDeployable.h"
#include "VectraAutoSentry.generated.h"

class UInstancedStaticMeshComponent;
class UVectraInventoryComponent;
class AShooterCharacter;

/**
 *  Variant 0 = Sentinel Auto-Sentry: slot 1 takes a gun, the other slots only that gun's ammo.
 *      Shoots enemies (not the placer, their team, or anyone on the tool cupboard here) within 30 m,
 *      in the half circle it faces, using the gun's damage and fire rate. No gun or no ammo = idle.
 *  Variant 1 = Trip-Trigger Scatter: a fixed shotgun, Buckshot Shells only. Fires down its line
 *      (8 m, narrow cone) when an enemy walks in front of it, once a second.
 *  Only friends can open it. Breaks open when destroyed and spills what's inside.
 */
UCLASS()
class VECTRA_API AVectraAutoSentry : public AVectraLootContainer, public IVectraDeployable
{
	GENERATED_BODY()

public:

	AVectraAutoSentry();

	static constexpr int32 SentrySlots = 6;

	/** Optional real model (Astra). When set, the placeholder shapes are hidden */
	UPROPERTY(EditAnywhere, Category="Defense")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	bool IsTrap() const { return Variant != 0; }

	/** Server: a player moved a stack from From[Index] into us. Puts it in the right slot or refuses with a message */
	void AcceptFrom(AShooterCharacter* User, UVectraInventoryComponent* From, int32 Index);

	/** Shown under the loot window */
	FString GetLoadoutHelp() const;

	//~ IVectraDeployable
	virtual FName GetDeployItem() const override { return IsTrap() ? FName(TEXT("trip_trigger")) : FName(TEXT("sentinel_sentry")); }
	virtual float GetDeployHealth() const override { return Health; }
	virtual float GetDeployMaxHealth() const override { return IsTrap() ? 300.f : 1000.f; }
	virtual bool CanPickUp(FText& OutReason) const override;
	virtual void ScheduleSupportCheck() override;
	virtual void InitDeployed(int32 InVariant, const FString& PlacerId) override;
	virtual int32 GetDeployVariant() const override { return Variant; }
	virtual void SetDeployHealth(float NewHealth) override { Health = NewHealth; }
	virtual void WriteSaveExtra(TArray<FString>& Out) const override { Out.Add(OwnerId); }
	virtual void ReadSaveExtra(const TArray<FString>& In) override { if (In.Num() > 0) { OwnerId = In[0]; } }

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;

	virtual FText GetContainerTitle() const override;
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void ApplyLook() override;

	void ThinkTick();
	AShooterCharacter* FindTarget(const FVector& Muzzle) const;
	bool CanSee(const FVector& From, const AShooterCharacter* Target) const;
	void FireAt(AShooterCharacter* Target, const FVector& Muzzle);
	void CheckSupport();
	void Break();

	/** The gun in slot 1 (None if empty or not a gun with stats) and its ammo */
	FName GetGun() const;
	FName GetAmmo() const;

	FVector GetMuzzle() const;

	UFUNCTION()
	void OnRep_Aim();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(const FVector& From, const FVector& To);

	UPROPERTY(Replicated)
	uint8 Variant = 0;

	UPROPERTY(Replicated)
	float Health = 1000.f;

	/** Head direction (relative yaw, pitch) for the placeholder model */
	UPROPERTY(ReplicatedUsing=OnRep_Aim)
	FVector2D Aim = FVector2D::ZeroVector;

	FString OwnerId;
	TWeakObjectPtr<AShooterCharacter> Target;
	double NextShotTime = 0.0;
	double NextSearchTime = 0.0;
	int32 PelletCycle = 0;

	FTimerHandle ThinkTimer;
	FTimerHandle SupportTimer;
	bool bPropBuilt = false;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* Head;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> HeadParts;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Art;
};
