// Vectra - fortifications, traps and the raid alarm: Slab-Bastion High Wall, Gantry Siege-Gate,
// Slag-Spike Mat, Jaw-Snare, Shock-Cap Mine, Resonance Impact Alarm (concept art: Docs/Reference/Raid/)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Crafting/VectraDeployable.h"
#include "Inventory/VectraInteractable.h"
#include "VectraDefenseDeployable.generated.h"

class UAudioComponent;

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class AShooterCharacter;

/** Which defense this is (saved as the deployable variant: only add new kinds at the end) */
UENUM()
enum class EVectraDefenseKind : uint8
{
	SlabWall,        // 6 m stone high wall, 3 m wide
	SiegeGate,       // high wall with a gate only the owner's team (or the cupboard's) can open
	SpikeMat,        // hurts enemies standing on it
	JawSnare,        // snaps shut: damage + holds them in place for a few seconds, then needs re-setting (E)
	ShockCapMine,    // blows up when an enemy steps on it
	ResonanceAlarm,  // tells the team (message + map ping) when building pieces within 30 m are hit
};

/**
 *  One class for the simpler base-defense deployables; the kind comes from the item (variant).
 *  Traps and the gate treat the placer, their team and anyone on the tool cupboard here as friends.
 */
UCLASS()
class VECTRA_API AVectraDefenseDeployable : public AActor, public IVectraDeployable, public IVectraInteractable
{
	GENERATED_BODY()

public:

	AVectraDefenseDeployable();

	EVectraDefenseKind GetKind() const { return Kind; }

	/** Optional real model (Astra). When set, the placeholder shapes are hidden. The gate leaf stays a separate piece */
	UPROPERTY(EditAnywhere, Category="Defense")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	/** Server, alarms only: a building piece nearby was hit */
	void TriggerAlarm(const FVector& Where, const FString& What, const FString& AttackerId);

	/** Server: hold a player in place (Jaw-Snare) */
	static void RootPlayer(AShooterCharacter* Player, float Seconds);

	//~ IVectraDeployable
	virtual FName GetDeployItem() const override;
	virtual float GetDeployHealth() const override { return Health; }
	virtual float GetDeployMaxHealth() const override;
	virtual void ScheduleSupportCheck() override;
	virtual void InitDeployed(int32 Variant, const FString& PlacerId) override;
	virtual int32 GetDeployVariant() const override { return static_cast<int32>(Kind); }
	virtual void SetDeployHealth(float NewHealth) override { Health = NewHealth; }
	virtual void WriteSaveExtra(TArray<FString>& Out) const override;
	virtual void ReadSaveExtra(const TArray<FString>& In) override;

	//~ IVectraInteractable
	virtual FText GetInteractPrompt() const override;
	virtual void OnInteract(AShooterCharacter* User) override;
	virtual float GetInteractRange() const override { return 300.f; }

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;

	void BuildProp();
	void CheckSupport();
	void TrapTick();
	void Detonate();
	bool IsFriend(const AShooterCharacter* Player) const;

	UFUNCTION()
	void OnRep_State();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBoom(const FVector& Location, float Radius);

	UPROPERTY(Replicated)
	EVectraDefenseKind Kind = EVectraDefenseKind::SlabWall;

	UPROPERTY(Replicated)
	float Health = 500.f;

	/** Gate: open. Jaw-Snare: sprung (needs re-setting). Alarm: ringing */
	UPROPERTY(ReplicatedUsing=OnRep_State)
	bool bState = false;

	/** Resonance Alarm siren while it rings (clients) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AlarmLoop;

	FString OwnerId;

	FTimerHandle SupportTimer;
	FTimerHandle TrapTimer;
	FTimerHandle AlarmTimer;
	double NextAlarmTime = 0.0;
	bool bPropBuilt = false;
	bool bDetonating = false;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* GateHinge;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* GateLeaf;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Art;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> Parts;

	UPROPERTY(Transient)
	TArray<UInstancedStaticMeshComponent*> JawParts;
};
