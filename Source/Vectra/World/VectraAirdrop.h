// Vectra - airdrops: a thrown Airdrop Signal calls a retro dropship that drops a red-tier crate on the spot

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/VectraServerEvent.h"
#include "VectraAirdrop.generated.h"

class UAudioComponent;

class USphereComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UProjectileMovementComponent;
class AShooterCharacter;

/**
 *  The thrown Airdrop Signal (Jonah, 2026-12-15: "the player can throw them and it drops in from a
 *  retro space ship"). Click with it on the hotbar to throw it like a grenade. Where it comes to rest
 *  it pops a tall pink smoke column everyone can see, and after CallSeconds the dropship is on its way.
 *  Found in Vault Crates (Epic) and on the cargo airship.
 */
UCLASS(config=Game)
class VECTRA_API AVectraDropSignal : public AActor
{
	GENERATED_BODY()

public:

	AVectraDropSignal();

	static const FName ItemId;

	/** Server: throws the signal the character is holding */
	static void ServerThrow(AShooterCharacter* Character);

	/** Seconds from landing until the dropship is called in */
	UPROPERTY(Config, EditAnywhere, Category="Airdrop", meta=(Units="s"))
	float CallSeconds = 8.f;

	UPROPERTY(EditAnywhere, Category="Airdrop", meta=(Units="cm/s"))
	float ThrowSpeed = 1500.f;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnStopped(const FHitResult& ImpactResult);

	UFUNCTION()
	void OnRep_Landed();

	/** Server */
	void Land();
	void CallDropship();

	UPROPERTY(VisibleAnywhere, Category="Components")
	USphereComponent* Collision;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Mesh;

	/** Placeholder smoke: a tall thin pink column (Astra: swap for a smoke particle) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* SmokeColumn;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UProjectileMovementComponent* Movement;

	UPROPERTY(ReplicatedUsing=OnRep_Landed)
	bool bLanded = false;

	FString ThrownBy;

	FTimerHandle CallTimer;
	FTimerHandle SafetyTimer;

	/** Smoke hiss while the column is up (clients) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SmokeLoop;

};

/**
 *  The retro dropship. Flies in a straight line high over the signal, kicks the crate out the back
 *  when it passes overhead, and flies off. The crate comes down under a parachute and lands as an
 *  Airdrop crate (18 slots, table "airdrop": always one Legendary + Epic gear), open to anyone.
 *  The whole server gets a banner and a map marker, so whoever threw it has to hold the spot.
 *
 *  Movement is computed from replicated times on every machine (like the cargo airship).
 *  Grey-box ship for now: a finned rocket hull. Astra can put the real model in ArtMesh.
 */
UCLASS(config=Game)
class VECTRA_API AVectraDropship : public AVectraServerEvent
{
	GENERATED_BODY()

public:

	AVectraDropship();

	/** Server: send a dropship to the ground under Target */
	static AVectraDropship* Launch(UWorld* World, const FVector& Target, const FString& CalledBy);

	/** Seconds the whole fly-over takes (it is overhead at the halfway point) */
	UPROPERTY(Config, EditAnywhere, Category="Airdrop", meta=(Units="s"))
	float FlySeconds = 50.f;

	/** Seconds the crate takes to come down under its parachute */
	UPROPERTY(Config, EditAnywhere, Category="Airdrop", meta=(Units="s"))
	float FallSeconds = 25.f;

	/** How long the marker stays up after the crate lands */
	UPROPERTY(Config, EditAnywhere, Category="Airdrop", meta=(Units="s"))
	float MarkerSeconds = 180.f;

	UPROPERTY(EditAnywhere, Category="Airdrop", meta=(Units="cm"))
	float FlyHeight = 15000.f;

	UPROPERTY(EditAnywhere, Category="Airdrop", meta=(Units="cm"))
	float ApproachDistance = 120000.f;

	/** Optional real model (Astra). The grey-box ship hides when this has a mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Airdrop|Art")
	UStaticMeshComponent* ArtMesh;

	/** Optional real crate + parachute model for the fall (Astra) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Airdrop|Art")
	UStaticMeshComponent* FallingCrateArt;

	//~ AVectraServerEvent
	virtual void StartEvent() override;
	virtual FString GetStatusText() const override;
	virtual bool HasMarker() const override;
	virtual FVector GetMarkerLocation() const override { return DropPoint; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void BuildShip();

	/** Server */
	void SpawnCrate();

	float DropTime() const { return StartTime + FlySeconds * 0.5f; }
	float LandTime() const { return DropTime() + FallSeconds; }
	FVector Overhead() const { return DropPoint + FVector(0.f, 0.f, FlyHeight); }

	UPROPERTY(Replicated)
	FVector DropPoint = FVector::ZeroVector;

	UPROPERTY(Replicated)
	float Heading = 0.f;

	UPROPERTY(Replicated)
	float StartTime = -1.f;

	UPROPERTY(Replicated)
	FString PlaceName;

	UPROPERTY(Replicated)
	FString CallerName;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Hull;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Glow;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Fins;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Nose;

	/** The falling crate and its chute, positioned in world space */
	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* FallingCrate;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Parachute;

	bool bCrateSpawned = false;

	FTimerHandle CrateTimer;
	FTimerHandle EndTimer;

	/** Engine roar of the retro ship as it passes, and the chute flapping as the crate comes down (clients) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> EngineLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChuteLoop;

	bool bHatchSoundPlayed = false;
};
