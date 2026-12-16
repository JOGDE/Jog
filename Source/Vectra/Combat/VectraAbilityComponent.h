// Vectra - the character a player picked: tactical (Q), ultimate (Z) and passive

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VectraAbilityComponent.generated.h"

class AShooterCharacter;

/**
 *  Lives on the player character. The server owns the hero and the cooldowns;
 *  the owning client gets them replicated for the HUD.
 *
 *  Vex     Q Grapple          Z Jump Pad        passive: mantles 40% faster
 *  Warden  Q Heat Scan        Z Recon Drone     passive: senses moving enemies within 35 m
 *  Bulwark Q Smoke Canister   Z Shield Wall     passive: 25% less explosive damage
 *  Patch   Q Heal Drone       Z Respawn Beacon  passive: revives twice as fast, heals 25% more
 *  Forge   Q Quick Barricade  Z Ferro Wall      passive: building and upgrading cost 25% less
 *
 *  Rule from Jonah: no ability may get anyone inside a base. Grapples can't hook building pieces
 *  or anything in someone else's building privilege, nothing deploys in someone else's privilege,
 *  and scans skip players who are inside their own base.
 */
UCLASS(ClassGroup=(Vectra))
class VECTRA_API UVectraAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraAbilityComponent();

	uint8 GetHero() const { return Hero; }

	/** Server: switch character (the world state calls this after checking the team) */
	void SetHero(uint8 NewHero);

	/** Local input. Checks the cooldown, predicts what it can (grapple) and asks the server */
	void UseTactical();
	void UseUltimate();

	/** Seconds until ready (0 = ready). Works on the owning client */
	float GetTacticalCooldownLeft() const;

	/** Server: Grapple Fuel Canister makes the tactical ready now. False if it already was (or no character picked) */
	bool RefillTactical();
	float GetUltimateCooldownLeft() const;

	/** "Q Grapple  ready     Z Jump Pad  42s" for the HUD */
	FText GetHudText() const;

	// ---------- passives other systems ask about ----------

	static float GetBuildCostMultiplier(const AShooterCharacter* Character);
	static float GetExplosionDamageMultiplier(const AShooterCharacter* Character);
	static float GetReviveSpeedMultiplier(const AShooterCharacter* Character);

	/** Server: is this player standing inside a base they're authorized on? (scans don't see them) */
	static bool IsInsideOwnBase(const AShooterCharacter* Character);

	/** Server: marks enemies of Owner within Radius of Centre for Owner's whole team */
	static void ScanForTeam(AShooterCharacter* Owner, const FVector& Centre, float Radius, uint8 MarkerKind, float Duration, bool bOnlyMoving = false, bool bOwnerOnly = false);

	/** Server, dev cheat: both abilities ready now */
	void DevResetCooldowns();

	/** Fires on every machine after the character changes (skins, art hooks) */
	FSimpleMulticastDelegate OnHeroChanged;

	/** True while Vex's grapple is pulling us */
	bool IsGrappling() const { return bGrappling; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void ServerUseAbility(bool bUltimate);

	UFUNCTION()
	void OnRep_Hero();

	/** Every machine: apply movement / healing passives */
	void ApplyPassives();

	/** Server: run one ability. Returns false (with a notice to the player) if it couldn't be used */
	bool ExecuteAbility(bool bUltimate);

	/** Grapple target under the crosshair. Shared by client prediction and the server */
	bool FindGrappleTarget(FVector& OutPoint) const;

	/** Ground point under the crosshair within Range, for deploying things */
	bool FindDeployPoint(float Range, FVector& OutPoint) const;

	/** Server: refuses deploying in someone else's building privilege */
	bool IsBlockedByPrivilege(const FVector& Location) const;

	/** Vex grapple: pulls you toward the hook point over a short time (runs on the server and the owner) */
	void StartGrapple(const FVector& Point);
	void StopGrapple(bool bBoost);
	void TickGrapple(float DeltaTime);

	/** Ground under a point, for things placed at your feet */
	bool FindGroundBelow(const FVector& From, FVector& OutPoint) const;

	/** Server: is there a player standing where a wall would go? */
	bool IsBlockedByPlayer(const FVector& Location, const FRotator& Rotation, const FVector& HalfExtent) const;

	float GetServerTime() const;
	AShooterCharacter* GetCharacter() const;

	UPROPERTY(ReplicatedUsing=OnRep_Hero)
	uint8 Hero = 0;

	/** Server time the abilities are ready again */
	UPROPERTY(Replicated)
	float TacticalReadyTime = 0.f;

	UPROPERTY(Replicated)
	float UltimateReadyTime = 0.f;

	/** Movement defaults, so passives can be undone when switching character */
	float BaseMantleUpTime = -1.f;
	float BaseMantleOverTime = -1.f;

	float SenseTimer = 0.f;

	bool bGrappling = false;
	FVector GrapplePoint = FVector::ZeroVector;
	double GrappleStartTime = 0.0;
	double GrappleRestoreCorrectionTime = 0.0;

	/** The movement caps air speed (Apex strafing); the grapple lifts that cap while it pulls */
	float BaseMaxAirSpeed = -1.f;
	double RestoreAirSpeedTime = 0.0;
	double NextLocalUse = 0.0;
};
