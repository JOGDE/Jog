// Vectra - Cargo Airship event: flies in, lands, its locked crates open on a timer, then it leaves

#pragma once

#include "CoreMinimal.h"
#include "World/VectraServerEvent.h"
#include "VectraCargoAirship.generated.h"

class UAudioComponent;

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class AVectraLootContainer;

UENUM()
enum class EVectraCargoPhase : uint8
{
	Inbound,
	Descending,
	Landed,
	Ascending,
	Outbound,
};

/**
 *  The cargo airship (Jonah: "a cargo ship that flies down to a spot, players PvP for the high tier loot").
 *   1. Announced to the whole server, flies in high from the edge of the map (Inbound).
 *   2. Comes down on a flat open spot away from bases (Descending) and lands, deck at waist height,
 *      ramps at both ends so anyone can run up.
 *   3. Its Cargo Crates are locked for UnlockMinutes, then open for LootMinutes: hold the deck.
 *   4. Lifts off and flies away. Anything still in the crates leaves with it.
 *
 *  Movement is worked out from the replicated phase + start time on every machine, so it's smooth
 *  without replicating movement. Grey-box hull for now; Astra can drop the real model in ArtMesh.
 */
UCLASS(config=Game)
class VECTRA_API AVectraCargoAirship : public AVectraServerEvent
{
	GENERATED_BODY()

public:

	AVectraCargoAirship();

	UPROPERTY(Config, EditAnywhere, Category="Cargo", meta=(Units="min"))
	float UnlockMinutes = 10.f;

	UPROPERTY(Config, EditAnywhere, Category="Cargo", meta=(Units="min"))
	float LootMinutes = 5.f;

	UPROPERTY(Config, EditAnywhere, Category="Cargo")
	int32 CrateCount = 3;

	/** How far from the map centre it may land, and how far it flies in from (cm) */
	UPROPERTY(EditAnywhere, Category="Cargo", meta=(Units="cm"))
	float LandingRadius = 110000.f;

	UPROPERTY(EditAnywhere, Category="Cargo", meta=(Units="cm"))
	float ApproachDistance = 160000.f;

	/** Keeps this far from any player building (cm) */
	UPROPERTY(EditAnywhere, Category="Cargo", meta=(Units="cm"))
	float MinDistanceFromBases = 6000.f;

	UPROPERTY(EditAnywhere, Category="Cargo", meta=(Units="s"))
	float InboundSeconds = 150.f;

	UPROPERTY(EditAnywhere, Category="Cargo", meta=(Units="s"))
	float DescendSeconds = 30.f;

	/** Optional real model (Astra). The grey-box hull hides when this has a mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo|Art")
	UStaticMeshComponent* ArtMesh;

	//~ AVectraServerEvent
	virtual void StartEvent() override;
	virtual FString GetStatusText() const override;
	virtual bool HasMarker() const override;
	virtual FVector GetMarkerLocation() const override { return LandPoint; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: finds a flat, open landing spot. False if none was found */
	bool PickLandingSpot();

	/** Server */
	void SetPhase(EVectraCargoPhase NewPhase, float Duration);
	void OnPhaseTimer();
	void SpawnCrates();
	void RemoveCrates();

	/** Where the ship is at a server time, for the current phase */
	void GetPose(float ServerTime, FVector& OutLocation, FRotator& OutRotation) const;

	void BuildHull();

	float CruiseHeight() const;

	UPROPERTY(Replicated)
	EVectraCargoPhase Phase = EVectraCargoPhase::Inbound;

	UPROPERTY(Replicated)
	float PhaseStartTime = 0.f;

	UPROPERTY(Replicated)
	float PhaseDuration = 1.f;

	UPROPERTY(Replicated)
	FVector LandPoint = FVector::ZeroVector;

	UPROPERTY(Replicated)
	float Heading = 0.f;

	UPROPERTY(Replicated)
	float UnlockTime = 0.f;

	UPROPERTY(Replicated)
	float DepartTime = 0.f;

	/** "Ashfall Camp" */
	UPROPERTY(Replicated)
	FString PlaceName;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Hull;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UInstancedStaticMeshComponent* Envelope;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVectraLootContainer>> Crates;

	FTimerHandle PhaseTimer;
	FTimerHandle WarningTimer;

	/** Engine drone (clients): loud in flight, idling while landed */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> EngineLoop;
};
