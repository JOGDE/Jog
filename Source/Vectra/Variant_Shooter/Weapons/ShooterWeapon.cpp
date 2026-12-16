// Copyright Epic Games, Inc. All Rights Reserved.
// Vectra: patterned recoil (no bloom) and multiplayer firing.
//
// Firing runs on both the owning client and the server:
//   - the server spawns the real (replicated) projectile and makes AI noise
//   - the player who is holding the weapon gets the recoil kick and firing animation right away
// Both sides step through the same fixed recoil pattern, so there's nothing random to sync.

#include "ShooterWeapon.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/KismetMathLibrary.h"
#include "Engine/World.h"
#include "ShooterProjectile.h"
#include "ShooterWeaponHolder.h"
#include "Components/SceneComponent.h"
#include "TimerManager.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Combat/VectraGunTypes.h"
#include "Combat/VectraAttachmentTypes.h"
#include "Combat/VectraGunTricks.h"
#include "ShooterCharacter.h"

AShooterWeapon::AShooterWeapon()
{
	PrimaryActorTick.bCanEverTick = true;

	// replicate to clients; relevant whenever the owner is
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	SetReplicatingMovement(false);

	// create the root
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// create the first person mesh
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));
	FirstPersonMesh->SetupAttachment(RootComponent);

	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));
	FirstPersonMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	FirstPersonMesh->bOnlyOwnerSee = true;

	// create the third person mesh
	ThirdPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Third Person Mesh"));
	ThirdPersonMesh->SetupAttachment(RootComponent);

	ThirdPersonMesh->SetCollisionProfileName(FName("NoCollision"));
	ThirdPersonMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	ThirdPersonMesh->bOwnerNoSee = true;
}

void AShooterWeapon::BeginPlay()
{
	Super::BeginPlay();

	// fill the first ammo clip
	CurrentBullets = MagazineSize;

	if (RecoilPattern.Num() == 0)
	{
		BuildDefaultRecoilPattern();
	}

	InitializeWithOwner();
}

void AShooterWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AShooterWeapon, CurrentBullets, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterWeapon, bUsesInventoryAmmo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterWeapon, bReloading, COND_OwnerOnly);
	DOREPLIFETIME(AShooterWeapon, GunItem);
	DOREPLIFETIME(AShooterWeapon, GunMods);
}

void AShooterWeapon::OnRep_CurrentBullets()
{
	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}
}

void AShooterWeapon::ApplyGunStats(FName Item, int32 Mods)
{
	GunItem = Item;
	GunMods = Mods;
	AimZoom = 1.0f;

	const FVectraGunStats* BaseStats = VectraGuns::Find(Item);
	if (!BaseStats)
	{
		return;
	}

	// attachments tune the table numbers (recoil, damage, fire rate, magazine, reload, noise, zoom)
	FVectraGunStats Tuned = *BaseStats;
	float NoiseMul = 1.0f;
	VectraAttachments::ApplyToStats(Mods, Tuned, AimZoom, NoiseMul);
	const FVectraGunStats* Stats = &Tuned;

	if (const AShooterWeapon* Defaults = GetClass()->GetDefaultObject<AShooterWeapon>())
	{
		ShotLoudness = Defaults->ShotLoudness * NoiseMul;
		ShotNoiseRange = Defaults->ShotNoiseRange * NoiseMul;
	}

	MagazineSize = Stats->MagazineSize;
	RefireRate = Stats->RefireRate;
	bFullAuto = Stats->bFullAuto;
	ShotDamage = Stats->Damage;
	Pellets = FMath::Max(1, Stats->Pellets);
	PelletSpreadDeg = Stats->PelletSpreadDeg;
	ReloadTime = Stats->ReloadTime;
	RecoilScale = Stats->RecoilScale;
	RecoilLoopLength = FMath::Max(1, Stats->RecoilLoop);
	RecoilPattern = Stats->Recoil;
	RecoilShotIndex = 0;

	CurrentBullets = FMath::Min(CurrentBullets, MagazineSize);
}

void AShooterWeapon::OnRep_GunItem()
{
	ApplyGunStats(GunItem, GunMods);
	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}
}

void AShooterWeapon::SetInventoryAmmo(int32 Loaded)
{
	bUsesInventoryAmmo = true;
	SetBullets(Loaded);
}

void AShooterWeapon::SetBullets(int32 Count)
{
	CurrentBullets = FMath::Clamp(Count, 0, MagazineSize);
	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}
}

void AShooterWeapon::OnRep_Owner()
{
	Super::OnRep_Owner();

	if (HasActorBegunPlay())
	{
		InitializeWithOwner();
	}
}

void AShooterWeapon::InitializeWithOwner()
{
	if (bInitializedWithOwner || !GetOwner())
	{
		return;
	}

	WeaponOwner = Cast<IShooterWeaponHolder>(GetOwner());
	PawnOwner = Cast<APawn>(GetOwner());

	if (!WeaponOwner)
	{
		return;
	}

	bInitializedWithOwner = true;

	// subscribe to the owner's destroyed delegate (server destroys us; clients get that replicated)
	if (HasAuthority())
	{
		GetOwner()->OnDestroyed.AddDynamic(this, &AShooterWeapon::OnOwnerDestroyed);
	}

	// attach the meshes to the owner
	WeaponOwner->AttachWeaponMeshes(this);
}

void AShooterWeapon::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the refire timer
	GetWorld()->GetTimerManager().ClearTimer(RefireTimer);
}

void AShooterWeapon::OnOwnerDestroyed(AActor* DestroyedActor)
{
	// ensure this weapon is destroyed when the owner is destroyed
	Destroy();
}

void AShooterWeapon::ActivateWeapon()
{
	// unhide this weapon
	SetActorHiddenInGame(false);

	// the gun comes up from below instead of popping in
	DrawProgress = 0.f;
	bPuttingAway = false;
	PutAwayProgress = 0.f;

	// notify the owner
	if (WeaponOwner)
	{
		WeaponOwner->OnWeaponActivated(this);
	}
}

void AShooterWeapon::DeactivateWeapon()
{
	// ensure we're no longer firing this weapon while deactivated
	StopFiring();

	// hide the weapon
	SetActorHiddenInGame(true);

	// notify the owner
	if (WeaponOwner)
	{
		WeaponOwner->OnWeaponDeactivated(this);
	}
}

void AShooterWeapon::BeginPutAway()
{
	if (!bPuttingAway)
	{
		bPuttingAway = true;
		PutAwayStarted = GetWorld()->GetTimeSeconds();
	}
}

float AShooterWeapon::GetLoweredAlpha() const
{
	const float Draw = 1.f - FMath::InterpEaseOut(0.f, 1.f, DrawProgress, 2.f);
	return FMath::Max(Draw, PutAwayProgress);
}

void AShooterWeapon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!PawnOwner || !PawnOwner->IsLocallyControlled() || !FirstPersonMesh || IsHidden())
	{
		return;
	}

	DrawProgress = FMath::Min(1.f, DrawProgress + DeltaSeconds / FMath::Max(DrawTime, 0.01f));
	if (bPuttingAway)
	{
		PutAwayProgress = FMath::Min(1.f, PutAwayProgress + DeltaSeconds / FMath::Max(PutAwayTime, 0.01f));
		// the swap never came (same slot, refused): come back up
		if (GetWorld()->GetTimeSeconds() - PutAwayStarted > 0.6)
		{
			bPuttingAway = false;
		}
	}
	else
	{
		PutAwayProgress = FMath::Max(0.f, PutAwayProgress - DeltaSeconds / FMath::Max(PutAwayTime, 0.01f));
	}

	VisualKickLocation = FMath::VInterpTo(VisualKickLocation, FVector::ZeroVector, DeltaSeconds, VisualKickRecoverSpeed);
	VisualKickRotation = FMath::RInterpTo(VisualKickRotation, FRotator::ZeroRotator, DeltaSeconds, VisualKickRecoverSpeed);

	// lowered: down and tipped forward, out of the way
	const float Low = GetLoweredAlpha();
	const FVector Loc = VisualKickLocation + FVector(0.f, 0.f, -14.f) * Low;
	const FRotator Rot = VisualKickRotation + FRotator(-35.f, 0.f, 10.f) * Low;
	FirstPersonMesh->SetRelativeLocationAndRotation(Loc, Rot);
}

void AShooterWeapon::StartFiring()
{
	if (!WeaponOwner)
	{
		return;
	}

	// raise the firing flag
	bIsFiring = true;

	// check how much time has passed since we last shot
	// this may be under the refire rate if the weapon shoots slow enough and the player is spamming the trigger
	const float TimeSinceLastShot = GetWorld()->GetTimeSeconds() - TimeOfLastShot;

	// a pause long enough restarts the recoil pattern from the first shot
	if (TimeSinceLastShot > RecoilResetTime)
	{
		RecoilShotIndex = 0;
	}

	if (TimeSinceLastShot > RefireRate)
	{
		// fire the weapon right away
		Fire();

	} else {

		// if we're full auto, schedule the next shot once the refire time has passed
		if (bFullAuto)
		{
			GetWorld()->GetTimerManager().SetTimer(RefireTimer, this, &AShooterWeapon::Fire, FMath::Max(RefireRate - TimeSinceLastShot, KINDA_SMALL_NUMBER), false);
		}

	}
}

void AShooterWeapon::StopFiring()
{
	// lower the firing flag
	bIsFiring = false;

	// clear the refire timer
	GetWorld()->GetTimerManager().ClearTimer(RefireTimer);
}

void AShooterWeapon::Fire()
{
	// ensure the player still wants to fire. They may have let go of the trigger
	if (!bIsFiring || !WeaponOwner)
	{
		return;
	}

	// players' guns: empty or mid-reload means no shot
	if (bUsesInventoryAmmo && (CurrentBullets <= 0 || bReloading))
	{
		bIsFiring = false;
		if (CurrentBullets <= 0 && !bReloading)
		{
			WeaponOwner->OnWeaponEmpty(this);
		}
		return;
	}

	// fire a projectile at the target
	FireProjectile(WeaponOwner->GetWeaponTargetLocation());

	// update the time of our last shot
	TimeOfLastShot = GetWorld()->GetTimeSeconds();

	// make noise so the AI perception system can hear us (AI only runs on the server)
	if (HasAuthority() && PawnOwner)
	{
		MakeNoise(ShotLoudness, PawnOwner, PawnOwner->GetActorLocation(), ShotNoiseRange, ShotNoiseTag);
	}

	// are we full auto?
	if (bFullAuto)
	{
		// schedule the next shot (the Overclock LMG spins up: slower at the start of a spray)
		GetWorld()->GetTimerManager().SetTimer(RefireTimer, this, &AShooterWeapon::Fire, RefireRate * VectraGunTricks::GetRefireMultiplier(GunItem, RecoilShotIndex), false);
	} else {

		// for semi-auto weapons, schedule the cooldown notification
		GetWorld()->GetTimerManager().SetTimer(RefireTimer, this, &AShooterWeapon::FireCooldownExpired, RefireRate, false);

	}
}

void AShooterWeapon::FireCooldownExpired()
{
	// notify the owner
	if (WeaponOwner)
	{
		WeaponOwner->OnSemiWeaponRefire();
	}
}

void AShooterWeapon::FireProjectile(const FVector& TargetLocation)
{
	const bool bIsHeldLocally = PawnOwner && PawnOwner->IsLocallyControlled();

	// only the server spawns the real projectile; it replicates to everyone
	if (HasAuthority() && ProjectileClass)
	{
		const FTransform BaseTransform = CalculateProjectileSpawnTransform(TargetLocation);

		// shotguns fire several pellets in a fixed pattern (no random spread anywhere)
		for (int32 Pellet = 0; Pellet < Pellets; ++Pellet)
		{
			const FVector2D Offset = VectraGuns::GetPelletOffset(Pellet, Pellets, PelletSpreadDeg);
			const FRotator Aim = BaseTransform.Rotator() + FRotator(Offset.Y, Offset.X, 0.0f);
			const FTransform ProjectileTransform(Aim, BaseTransform.GetLocation(), FVector::OneVector);

			AShooterProjectile* Projectile = GetWorld()->SpawnActorDeferred<AShooterProjectile>(ProjectileClass, ProjectileTransform, GetOwner(), PawnOwner,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn, ESpawnActorScaleMethod::OverrideRootScale);
			if (Projectile)
			{
				if (ShotDamage > 0.0f)
				{
					Projectile->SetDamageOverride(ShotDamage);
				}
				Projectile->SetSourceGun(GunItem);
				Projectile->FinishSpawning(ProjectileTransform);
			}
		}
	}

	const FVector2D Kick = ConsumeRecoilKick() * VectraGunTricks::GetRecoilMultiplier(GunItem, PawnOwner);

	// Kinetic-0 recoil jump
	VectraGunTricks::OnFired(GunItem, Cast<AShooterCharacter>(PawnOwner));

	// feedback for the player holding the gun
	if (bIsHeldLocally)
	{
		WeaponOwner->PlayFiringMontage(FiringMontage);
		WeaponOwner->AddWeaponRecoil(Kick);

		// the model kicks up and back too, then settles (the pattern itself is the camera's)
		VisualKickRotation.Pitch = FMath::Min(VisualKickRotation.Pitch + FMath::Abs(Kick.Y) * VisualKickPerRecoil, 9.f);
		VisualKickRotation.Roll = FMath::Clamp(VisualKickRotation.Roll + Kick.X * VisualKickPerRecoil, -4.f, 4.f);
		VisualKickLocation.X = FMath::Max(VisualKickLocation.X - VisualKickBack, -5.f);
	}

	// consume bullets
	--CurrentBullets;

	if (bUsesInventoryAmmo)
	{
		CurrentBullets = FMath::Max(0, CurrentBullets);
		if (HasAuthority())
		{
			WeaponOwner->OnWeaponAmmoChanged(this, CurrentBullets);
		}
	}
	else if (CurrentBullets <= 0)
	{
		// NPC guns refill forever
		CurrentBullets = MagazineSize;
		RecoilShotIndex = 0;
	}

	// update the weapon HUD
	WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
}

FVector2D AShooterWeapon::ConsumeRecoilKick()
{
	if (RecoilPattern.Num() == 0)
	{
		return FVector2D::ZeroVector;
	}

	int32 Index = RecoilShotIndex;

	// past the end: loop over the last few entries
	if (Index >= RecoilPattern.Num())
	{
		const int32 LoopLength = FMath::Clamp(RecoilLoopLength, 1, RecoilPattern.Num());
		const int32 LoopStart = RecoilPattern.Num() - LoopLength;
		Index = LoopStart + ((Index - RecoilPattern.Num()) % LoopLength);
	}

	++RecoilShotIndex;

	return RecoilPattern[Index] * RecoilScale;
}

void AShooterWeapon::BuildDefaultRecoilPattern()
{
	if (!bFullAuto)
	{
		// semi auto: the same sharp upward kick every shot, tiny alternating drift
		RecoilPattern = {
			FVector2D( 0.10f, 1.40f),
			FVector2D(-0.10f, 1.40f),
		};
		RecoilLoopLength = 2;
		return;
	}

	// full auto "rifle" pattern, 30 shots:
	// a strong climb, then a sway left, then right, then a weaker left drift that loops
	RecoilPattern = {
		// 1-8: climb, slight right lean
		FVector2D( 0.00f, 0.55f), FVector2D( 0.04f, 0.65f), FVector2D( 0.06f, 0.75f), FVector2D( 0.08f, 0.80f),
		FVector2D( 0.08f, 0.80f), FVector2D( 0.06f, 0.75f), FVector2D( 0.04f, 0.70f), FVector2D( 0.00f, 0.65f),
		// 9-16: pull left
		FVector2D(-0.25f, 0.45f), FVector2D(-0.35f, 0.40f), FVector2D(-0.40f, 0.35f), FVector2D(-0.40f, 0.30f),
		FVector2D(-0.35f, 0.30f), FVector2D(-0.30f, 0.25f), FVector2D(-0.20f, 0.25f), FVector2D(-0.10f, 0.25f),
		// 17-24: swing right
		FVector2D( 0.20f, 0.25f), FVector2D( 0.35f, 0.25f), FVector2D( 0.45f, 0.20f), FVector2D( 0.45f, 0.20f),
		FVector2D( 0.40f, 0.20f), FVector2D( 0.30f, 0.20f), FVector2D( 0.20f, 0.20f), FVector2D( 0.10f, 0.20f),
		// 25-30: left drift (looped for long sprays)
		FVector2D(-0.20f, 0.20f), FVector2D(-0.30f, 0.20f), FVector2D(-0.30f, 0.15f), FVector2D(-0.25f, 0.15f),
		FVector2D(-0.20f, 0.15f), FVector2D(-0.15f, 0.15f),
	};
	RecoilLoopLength = 6;
}

FTransform AShooterWeapon::CalculateProjectileSpawnTransform(const FVector& TargetLocation) const
{
	// find the muzzle location
	const FVector MuzzleLoc = FirstPersonMesh->GetSocketLocation(MuzzleSocketName);

	// calculate the spawn location ahead of the muzzle
	const FVector SpawnLoc = MuzzleLoc + ((TargetLocation - MuzzleLoc).GetSafeNormal() * MuzzleOffset);

	// aim straight at the crosshair target: no random spread
	const FRotator AimRot = UKismetMathLibrary::FindLookAtRotation(SpawnLoc, TargetLocation);

	// return the built transform
	return FTransform(AimRot, SpawnLoc, FVector::OneVector);
}

const TSubclassOf<UAnimInstance>& AShooterWeapon::GetFirstPersonAnimInstanceClass() const
{
	return FirstPersonAnimInstanceClass;
}

const TSubclassOf<UAnimInstance>& AShooterWeapon::GetThirdPersonAnimInstanceClass() const
{
	return ThirdPersonAnimInstanceClass;
}
