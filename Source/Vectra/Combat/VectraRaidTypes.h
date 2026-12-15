// Vectra - raiding and base defense: thrown explosives, the rocket launcher, and the item/recipe/deployable rows for the raid set
//
// Names are Jonah's (2026-12-15): Slag-Flask, Blast-Pack, Pyre-Shaft, Apex-Breacher, Slab-Bastion High Wall, Gantry Siege-Gate,
// Slag-Spike Mat, Jaw-Snare, Shock-Cap Mine, Trip-Trigger Scatter, Sentinel Auto-Sentry, Resonance Impact Alarm, Phantom Cache.
// Concept art: Docs/Reference/Raid/. Item ids never change once shipped (saves use them).

#pragma once

#include "CoreMinimal.h"

class AActor;
class AController;
class AShooterCharacter;
class AVectraBuildingPiece;
struct FVectraItemDef;
struct FVectraRecipe;
struct FVectraDeployableInfo;

/** One thrown or fired explosive */
struct FVectraThrownStats
{
	FName Item;                 // the thrown item, or the rocket (ammo) for the launcher
	float Fuse = 3.f;           // seconds after leaving your hand (rockets: safety timeout)
	float Damage = 0.f;         // to building pieces and deployables (raw HP)
	float PlayerDamage = 0.f;   // to characters at the centre, 100-HP scale
	float Radius = 200.f;
	float Speed = 1400.f;       // launch speed, cm/s
	bool bGravity = true;
	bool bSticks = false;       // stops and holds on to the first thing it hits
	bool bImpact = false;       // blows on the first hit (rockets)
	bool bBlowOnStructures = false; // bounces off the ground, but blows when it hits a wall, door, deployable or player
	float BurnSeconds = 0.f;    // > 0: sets a fire instead of (or after) the blast
	float BurnBuildingDps = 0.f; // to wood/twig pieces and wooden deployables
	float BurnPlayerDps = 0.f;  // 100-HP scale
	float StunSeconds = 0.f;    // > 0: players caught in the blast are locked in place this long (Shock Grenade)
	FVector Scale = FVector(0.2f);
	FLinearColor Color = FLinearColor::Gray;
};

namespace VectraRaid
{
	/** Stats for a thrown item or a rocket. nullptr otherwise */
	VECTRA_API const FVectraThrownStats* FindThrown(FName Item);

	/** The launcher item and its ammo */
	VECTRA_API FName GetLauncherItem();
	VECTRA_API FName GetRocketItem();

	/** Rows added to the item table, recipe list and deployable list */
	VECTRA_API void AppendItems(TArray<FVectraItemDef>& Items);
	VECTRA_API void AppendRecipes(TArray<FVectraRecipe>& Recipes);
	VECTRA_API void AppendDeployables(TArray<FVectraDeployableInfo>& Infos);

	/** Owner side: the held item is a throwable or the launcher and the click was used */
	VECTRA_API bool HandlePrimary(AShooterCharacter* Character);

	/** Server: throw the held item / fire the launcher */
	VECTRA_API void ServerUse(AShooterCharacter* Character);

	/** Server: a building piece took damage (raid log on its cupboard, Resonance alarms nearby) */
	VECTRA_API void OnPieceDamaged(AVectraBuildingPiece* Piece, float Applied, AController* Instigator, AActor* Causer, bool bDestroyed);

	/** "Blast-Pack", "Gunfire", "Melee"... for the raid log */
	VECTRA_API FString DescribeCauser(const AActor* Causer);

	/** True if this player may be shot/hit by defenses guarding Location for OwnerId (not the owner, a teammate, or on the cupboard there) */
	VECTRA_API bool IsHostileTo(const AActor* Defense, const FString& OwnerId, const AShooterCharacter* Player);
}
