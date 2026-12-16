// Vectra - Warden's ultimate: a recon drone the player flies while their body stands still

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraReconDrone.generated.h"

class UAudioComponent;

class AShooterCharacter;
class USphereComponent;
class UCameraComponent;
class UInstancedStaticMeshComponent;

/**
 *  The pilot's own machine flies it (WASD toward where you look, Space to rise) and tells the
 *  server where it is; the server checks the move and shows it to everyone else.
 *  Every couple of seconds it marks enemies near it for the pilot's team. It can't go more than
 *  100 m from the pilot's body, can't fly into someone else's building privilege, and can be
 *  shot down. Z (or running out of time) goes back to your body.
 */
UCLASS(NotPlaceable)
class VECTRA_API AVectraReconDrone : public AActor
{
	GENERATED_BODY()

public:

	AVectraReconDrone();

	static constexpr float Speed = 1400.f;        // cm/s
	static constexpr float MaxRange = 10000.f;    // from the pilot's body
	static constexpr float Lifetime = 30.f;
	static constexpr float PingInterval = 2.f;
	static constexpr float PingRadius = 3000.f;
	static constexpr float MaxHealth = 100.f;

	/** Server: launch one for this player */
	static AVectraReconDrone* SpawnFor(AShooterCharacter* Pilot, const FVector& Location, const FRotator& Rotation);

	AShooterCharacter* GetPilot() const { return Pilot; }

	/** Pilot's machine: movement input for this frame */
	void AddMoveInput(float Right, float Forward);
	void SetAscending(bool bUp) { bAscend = bUp; }

	/** Pilot's machine: back to your body */
	void RequestExit();

	/** Server: land the drone (time up, shot down, pilot died) */
	void EndDrone();

	/** Seconds left (any machine) */
	float GetTimeLeft() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostNetReceiveLocationAndRotation() override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(Server, Unreliable)
	void ServerMoveDrone(FVector_NetQuantize10 NewLocation, FRotator NewRotation);

	UFUNCTION(Server, Reliable)
	void ServerExit();

	/** Can the drone be at this point? (range from the body, building privilege) */
	bool IsAllowedAt(const FVector& Location) const;

	bool IsPilotedHere() const;
	void Ping();
	float GetServerTime() const;

	UPROPERTY(VisibleAnywhere)
	USphereComponent* Collision;

	UPROPERTY(VisibleAnywhere)
	UCameraComponent* Camera;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(Replicated)
	TObjectPtr<AShooterCharacter> Pilot;

	UPROPERTY(Replicated)
	float Health = MaxHealth;

	/** Server time it lands */
	UPROPERTY(Replicated)
	float EndServerTime = 0.f;

	FVector2D MoveInput = FVector2D::ZeroVector;
	bool bAscend = false;
	float SendTimer = 0.f;
	double LastServerMoveTime = 0.0;
	bool bEnded = false;

	FTimerHandle PingTimer;
	FTimerHandle EndTimer;

	/** Rotor buzz (clients): other players can hear a drone overhead */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RotorLoop;
};
