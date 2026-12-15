// Vectra - thrown and fired explosives: Slag-Flask, Blast-Pack, Pyre-Shaft, Apex-Breacher Rocket

#pragma once

#include "CoreMinimal.h"
#include "Combat/VectraCharge.h"
#include "Combat/VectraRaidTypes.h"
#include "VectraThrownCharge.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class AShooterCharacter;

/**
 *  A charge that flies. It is an AVectraCharge, so it counts as explosive damage (full damage to walls and deployables).
 *    Slag-Flask:  bounces, blows after its fuse
 *    Blast-Pack:  sticks to the first thing it hits, blows after its fuse
 *    Pyre-Shaft:  sticks and burns wood/twig pieces, wooden boxes and players around it for 10 s
 *    Apex-Breacher Rocket: flies straight and blows on impact
 */
UCLASS()
class VECTRA_API AVectraThrownCharge : public AVectraCharge
{
	GENERATED_BODY()

public:

	AVectraThrownCharge();

	/** Server: spawn and send one on its way. Returns false if it couldn't spawn */
	static bool Launch(UWorld* World, const FVectraThrownStats& Stats, const FVector& Start, const FVector& Velocity, AShooterCharacter* By);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnStopped(const FHitResult& Hit);

	UFUNCTION()
	void OnBounced(const FHitResult& Hit, const FVector& ImpactVelocity);

	virtual void Explode() override;

	void StartBurning();
	void BurnTick();

	UFUNCTION()
	void OnRep_Burning();

	UPROPERTY(VisibleAnywhere, Category="Components")
	USphereComponent* Collision;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UProjectileMovementComponent* Movement;

	UPROPERTY(ReplicatedUsing=OnRep_Burning)
	bool bBurning = false;

	FVectraThrownStats Thrown;
	float BurnLeft = 0.f;
	bool bStopped = false;
	FTimerHandle BurnTimer;
};
