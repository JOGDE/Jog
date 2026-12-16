// Vectra - each gun's special trick (Jonah's 20-gun sheet; Jonah approved Claude's picks, 2026-12-15)

#pragma once

#include "CoreMinimal.h"

class AActor;
class AController;
class APawn;
class AShooterCharacter;

/**
 *  The tricks, all on top of each gun's fixed recoil pattern (still no random bloom anywhere):
 *    Valkyrie-M      25% less recoil while moving
 *    Apex-47         40% less recoil in the air
 *    Overclock LMG   spins up: starts at half fire rate, full speed after 10 shots ("Vented" starts at full speed)
 *    Kinetic-0       recoil jump: shooting in the air, or straight down, throws you back
 *    Cinder-7        hits set the target burning (3 a second for 3 s)
 *    Jolt-X          hits scramble the target's HUD (compass, map markers) for 2 s
 *    Arc-Welder      hits arc to the nearest other player within 4 m for 40% ("Hyper-Arc" arcs to 2)
 *    Rail-Spike      slugs pierce: the next player behind (within 15 m) takes 60% ("Prototype": 80%, up to 2)
 *    Harpoon-X       a hit yanks the target toward you
 *  Numbers are a first pass; change them here.
 */
namespace VectraGunTricks
{
	/** Owner and server: recoil kick multiplier for this shot */
	VECTRA_API float GetRecoilMultiplier(FName Gun, const APawn* Shooter);

	/** Owner and server: time to the next full-auto shot is multiplied by this (ShotsInSpray = shots since the trigger went down) */
	VECTRA_API float GetRefireMultiplier(FName Gun, int32 ShotsInSpray);

	/** Owner and server, after a shot: Kinetic-0's recoil jump */
	VECTRA_API void OnFired(FName Gun, AShooterCharacter* Shooter);

	/** Server: a player was hit by a bullet from this gun (Damage after armor, in real HP) */
	VECTRA_API void OnPlayerHit(AShooterCharacter* Victim, FName Gun, float Damage, AController* By, AActor* Causer, const FVector& ShotDirection);
}
