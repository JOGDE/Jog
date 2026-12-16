// Vectra - things abilities put into the world: jump pad, drones, smoke, shield wall, barricades

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraAbilityActor.generated.h"

class UAudioComponent;

class AShooterCharacter;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

UENUM()
enum class EVectraAbilityActor : uint8
{
	JumpPad,      // Vex ultimate: launches anyone who steps on it
	ReconDrone,   // Warden ultimate: hovers and pulses scans for the team
	Smoke,        // Bulwark tactical: blocks sight
	ShieldWall,   // Bulwark ultimate: stops bullets, players walk through
	HealDrone,    // Patch tactical: heals teammates nearby
	Barricade,    // Forge tactical: small cover
	FerroWall,    // Forge ultimate: big metal wall
};

/**
 *  One class for every ability object; Kind decides the look and what it does.
 *  Spawned by the server only, replicated, built from simple shapes on every machine.
 */
UCLASS(NotPlaceable)
class VECTRA_API AVectraAbilityActor : public AActor
{
	GENERATED_BODY()

public:

	AVectraAbilityActor();

	/** Server: spawns and sets up an ability object */
	static AVectraAbilityActor* SpawnAbility(AShooterCharacter* Owner, EVectraAbilityActor Kind, const FTransform& Transform);

	UPROPERTY(Replicated)
	EVectraAbilityActor Kind = EVectraAbilityActor::Barricade;

	UPROPERTY(Replicated)
	float Health = 100.f;

	/** Player id of whoever made it */
	FString OwnerId;

	TWeakObjectPtr<AShooterCharacter> OwnerCharacter;

	static float GetLifetime(EVectraAbilityActor Kind);
	static float GetMaxHealth(EVectraAbilityActor Kind);

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

protected:

	virtual void BeginPlay() override;

	void BuildVisuals();

	/** Server: heal drone and recon drone work on a timer */
	void Pulse();

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* Root;

	/** Jump pad trigger */
	UPROPERTY(Transient)
	UBoxComponent* Trigger;

	FTimerHandle PulseTimer;

	/** Hum / hiss while it exists (clients) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopSound;

	/** Jump pad: who was launched when (no double launches) */
	TMap<TWeakObjectPtr<AActor>, double> LastLaunch;
};
