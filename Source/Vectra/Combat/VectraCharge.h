// Vectra - placed raiding explosives (Breach Charge, Shaped Charge)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraCharge.generated.h"

class UAudioComponent;

class UStaticMeshComponent;
class AShooterCharacter;

/** Stats for one explosive item */
struct FVectraChargeStats
{
	FName Item;
	float Fuse = 6.f;          // seconds after placing
	float Damage = 150.f;      // to building pieces and deployables (raw HP)
	float PlayerDamage = 60.f; // to characters at the centre, on the 100-HP scale
	float Radius = 250.f;      // cm
};

namespace VectraDamage
{
	/** True for explosive damage causers: explosive projectiles (40mm) and placed charges */
	VECTRA_API bool IsExplosive(const AActor* DamageCauser);
}

/**
 *  A charge stuck to a wall, door or floor. Counts down, then blows up: full damage to every
 *  building piece and deployable in the radius, falloff damage to players.
 *  Numbers (wood wall 250 HP, stone 500, sheet metal 1000, armored 2000):
 *    Breach Charge 150: 2 for wood, 4 for stone, 7 for sheet metal
 *    Shaped Charge 550: 1 for wood or stone, 2 for sheet metal, 4 for armored
 */
UCLASS()
class VECTRA_API AVectraCharge : public AActor
{
	GENERATED_BODY()

public:

	AVectraCharge();

	static const FVectraChargeStats* FindStats(FName Item);

	/** Owner side: held item is a charge and the click was used to place it */
	static bool HandlePrimary(AShooterCharacter* Character);

	/** Server: places the held charge where the character is looking */
	static void ServerPlace(AShooterCharacter* Character);

	UPROPERTY(Replicated)
	FName ChargeItem;

	void Arm(const FVectraChargeStats& Stats, AController* InstigatorController);

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	virtual void Explode();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBoom(const FVector& Location, float Radius);

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Light;

	FVectraChargeStats Stats;

	TWeakObjectPtr<AController> PlacedBy;

	FTimerHandle FuseTimer;
	FTimerHandle BlinkTimer;

	/** Ticking beep while a placed charge counts down; a grenade's hiss; a rocket's motor; a fire's crackle (clients) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopSound;
};
