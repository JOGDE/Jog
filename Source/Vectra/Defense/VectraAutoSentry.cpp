// Vectra - Sentinel Auto-Sentry (auto turret) and Trip-Trigger Scatter (shotgun trap)

#include "Defense/VectraAutoSentry.h"
#include "Audio/VectraSound.h"
#include "Audio/VectraFootstepComponent.h"
#include "Combat/VectraRaidTypes.h"
#include "Combat/VectraGunTypes.h"
#include "Combat/VectraCharge.h"
#include "Crafting/VectraPropKit.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "ShooterCharacter.h"
#include "ShooterProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

using C = EVectraPropColor;

namespace VectraSentry
{
	static const FName TrapGun(TEXT("pump_shotgun"));      // the Trip-Trigger fires like a Breacher Pump
	static const FName TrapAmmo(TEXT("shotgun_shells"));
	static constexpr float SentryRange = 3000.f;
	static constexpr float TrapRange = 800.f;
}

AVectraAutoSentry::AVectraAutoSentry()
{
	ContainerType = EVectraContainerType::Storage;
	bDestroyWhenEmpty = false;
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	SetNetUpdateFrequency(10.f);

	Mesh->SetVisibility(false);
	Mesh->SetHiddenInGame(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Inventory->NumSlots = SentrySlots;

	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(RootComponent);
	Head->SetRelativeLocation(FVector(0.f, 0.f, 105.f));

	Art = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));
	Art->SetupAttachment(RootComponent);
	Art->SetVisibility(false);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVectraAutoSentry::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraAutoSentry, Variant);
	DOREPLIFETIME(AVectraAutoSentry, Health);
	DOREPLIFETIME(AVectraAutoSentry, Aim);
}

void AVectraAutoSentry::InitDeployed(int32 InVariant, const FString& PlacerId)
{
	Variant = InVariant != 0 ? 1 : 0;
	Health = GetDeployMaxHealth();
	if (!PlacerId.IsEmpty())
	{
		OwnerId = PlacerId;
	}
}

void AVectraAutoSentry::BeginPlay()
{
	Inventory->NumSlots = SentrySlots;
	if (IsTrap())
	{
		Head->SetRelativeLocation(FVector(0.f, 0.f, 45.f));
	}

	Super::BeginPlay();

	if (HasAuthority())
	{
		SetCanBeDamaged(true);
		GetWorldTimerManager().SetTimer(ThinkTimer, this, &AVectraAutoSentry::ThinkTick, 0.1f, true, FMath::FRandRange(0.f, 0.1f));
	}
}

FText AVectraAutoSentry::GetContainerTitle() const
{
	return FText::FromString(IsTrap() ? TEXT("Trip-Trigger Scatter") : TEXT("Sentinel Auto-Sentry"));
}

FText AVectraAutoSentry::GetInteractPrompt() const
{
	return FText::FromString(FString::Printf(TEXT("[E] Open %s  (%d / %d HP)"), *GetContainerTitle().ToString(), FMath::CeilToInt(Health), FMath::RoundToInt(GetDeployMaxHealth())));
}

void AVectraAutoSentry::OnInteract(AShooterCharacter* User)
{
	if (!User || !HasAuthority())
	{
		return;
	}
	if (VectraRaid::IsHostileTo(this, OwnerId, User))
	{
		User->ClientNotice(TEXT("Only its owner's team can open it"));
		return;
	}
	User->StartLooting(this);
}

// =====================================================================================
//  What goes in: a gun and that gun's ammo (Jonah)
// =====================================================================================

FName AVectraAutoSentry::GetGun() const
{
	if (IsTrap())
	{
		return VectraSentry::TrapGun;
	}
	const FName Item = Inventory->GetSlot(0).ItemId;
	return (VectraItems::IsWeapon(Item) && VectraGuns::Find(Item)) ? Item : NAME_None;
}

FName AVectraAutoSentry::GetAmmo() const
{
	return IsTrap() ? VectraSentry::TrapAmmo : VectraItems::GetAmmoItem(GetGun());
}

FString AVectraAutoSentry::GetLoadoutHelp() const
{
	if (IsTrap())
	{
		return TEXT("Only Buckshot Shells go in. It fires at enemies who walk in front of it (8 m).");
	}
	const FName Gun = Inventory->GetSlot(0).ItemId;
	if (Gun.IsNone())
	{
		return TEXT("Put a gun in the first slot, then fill the rest with that gun's ammo. It shoots anyone who isn't on your team or your tool cupboard (30 m, the half circle it faces).");
	}
	return FString::Printf(TEXT("%s loaded. The other slots take %s only."), *VectraItems::GetDisplayName(Gun).ToString(), *VectraItems::GetDisplayName(GetAmmo()).ToString());
}

void AVectraAutoSentry::AcceptFrom(AShooterCharacter* User, UVectraInventoryComponent* From, int32 Index)
{
	if (!User || !From || !From->IsValidSlot(Index))
	{
		return;
	}

	const FName Item = From->GetSlot(Index).ItemId;
	if (Item.IsNone())
	{
		return;
	}

	if (IsTrap())
	{
		if (Item == VectraSentry::TrapAmmo)
		{
			UVectraInventoryComponent::TransferSlot(From, Index, Inventory, 0, -1);
		}
		else
		{
			User->ClientNotice(TEXT("Only Buckshot Shells go in the Trip-Trigger Scatter"));
		}
		return;
	}

	const FName Gun = Inventory->GetSlot(0).ItemId;
	if (VectraItems::IsWeapon(Item))
	{
		if (!VectraGuns::Find(Item))
		{
			User->ClientNotice(TEXT("The sentry can't use that gun"));
		}
		else if (!Gun.IsNone())
		{
			User->ClientNotice(TEXT("Take the gun that's in it out first"));
		}
		else
		{
			UVectraInventoryComponent::TransferSlot(From, Index, Inventory, 0, 0);
		}
		return;
	}

	if (Gun.IsNone())
	{
		User->ClientNotice(TEXT("Put a gun in first, then its ammo"));
		return;
	}

	const FName Ammo = VectraItems::GetAmmoItem(Gun);
	if (Item != Ammo)
	{
		User->ClientNotice(FString::Printf(TEXT("Only %s goes in with the %s"), *VectraItems::GetDisplayName(Ammo).ToString(), *VectraItems::GetDisplayName(Gun).ToString()));
		return;
	}

	UVectraInventoryComponent::TransferSlot(From, Index, Inventory, 1, -1);
}

// =====================================================================================
//  Targeting and shooting
// =====================================================================================

FVector AVectraAutoSentry::GetMuzzle() const
{
	return Head->GetComponentLocation();
}

bool AVectraAutoSentry::CanSee(const FVector& From, const AShooterCharacter* Who) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraSentrySight), false, this);
	FHitResult Hit;
	const FVector To = Who->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		return true;
	}
	return Hit.GetActor() == Who;
}

AShooterCharacter* AVectraAutoSentry::FindTarget(const FVector& Muzzle) const
{
	const float Range = IsTrap() ? VectraSentry::TrapRange : VectraSentry::SentryRange;
	const float MinDot = IsTrap() ? 0.94f : 0.f;   // trap: ~20 degrees either side; sentry: the half circle in front
	const FVector Forward = GetActorForwardVector();

	AShooterCharacter* Best = nullptr;
	float BestDist = Range * Range;
	for (TActorIterator<AShooterCharacter> It(GetWorld()); It; ++It)
	{
		AShooterCharacter* Player = *It;
		const FVector ToPlayer = Player->GetActorLocation() - Muzzle;
		const float DistSq = ToPlayer.SizeSquared();
		if (DistSq >= BestDist)
		{
			continue;
		}

		const FVector Flat = FVector(ToPlayer.X, ToPlayer.Y, 0.f).GetSafeNormal();
		if (FVector::DotProduct(Flat, Forward) < MinDot)
		{
			continue;
		}

		if (!VectraRaid::IsHostileTo(this, OwnerId, Player) || !CanSee(Muzzle, Player))
		{
			continue;
		}

		Best = Player;
		BestDist = DistSq;
	}
	return Best;
}

void AVectraAutoSentry::ThinkTick()
{
	UWorld* World = GetWorld();
	const FName Gun = GetGun();
	const FName Ammo = GetAmmo();
	if (!World || Gun.IsNone() || Ammo.IsNone() || Inventory->CountItem(Ammo) <= 0)
	{
		Target.Reset();
		return;
	}

	const double Now = World->GetTimeSeconds();
	const FVector Muzzle = GetMuzzle();
	const float Range = IsTrap() ? VectraSentry::TrapRange : VectraSentry::SentryRange;

	// keep the current target while it's alive, in range and visible; look again 4 times a second
	AShooterCharacter* Current = Target.Get();
	if (Current && (FVector::DistSquared(Current->GetActorLocation(), Muzzle) > FMath::Square(Range) || !VectraRaid::IsHostileTo(this, OwnerId, Current) || !CanSee(Muzzle, Current)))
	{
		Current = nullptr;
	}
	if (!Current && Now >= NextSearchTime)
	{
		NextSearchTime = Now + 0.25;
		Current = FindTarget(Muzzle);
		if (Current && !IsTrap())
		{
			// the lock-on chirp: you know a sentry has you
			VectraSound::Broadcast(this, TEXT("Sentry_Target"), Muzzle);
		}
	}
	Target = Current;
	if (!Current)
	{
		return;
	}

	// turn the head (the trap is fixed)
	if (!IsTrap())
	{
		const FRotator Look = (Current->GetActorLocation() - Muzzle).Rotation();
		const FVector2D NewAim(FRotator::NormalizeAxis(Look.Yaw - GetActorRotation().Yaw), Look.Pitch);
		if (!NewAim.Equals(Aim, 1.f))
		{
			Aim = NewAim;
			OnRep_Aim();
		}
	}

	if (Now < NextShotTime)
	{
		return;
	}

	const FVectraGunStats* Stats = VectraGuns::Find(Gun);
	NextShotTime = Now + (IsTrap() ? 1.0 : FMath::Max(Stats ? Stats->RefireRate : 0.2f, 0.1f));
	Inventory->RemoveItem(Ammo, 1);
	FireAt(Current, Muzzle);
}

void AVectraAutoSentry::FireAt(AShooterCharacter* Who, const FVector& Muzzle)
{
	const FVectraGunStats* Stats = VectraGuns::Find(GetGun());
	if (!Stats || !Who)
	{
		return;
	}

	const FRotator Base = (Who->GetActorLocation() + FVector(0.f, 0.f, 30.f) - Muzzle).Rotation();
	const float Range = (IsTrap() ? VectraSentry::TrapRange : VectraSentry::SentryRange) + 200.f;
	const int32 Pellets = FMath::Max(Stats->Pellets, 1);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraSentryShot), false, this);
	FVector LastEnd = Muzzle;
	for (int32 i = 0; i < Pellets; ++i)
	{
		// fixed pellet pattern, no random spread (Vectra rule)
		const FVector2D Offset = VectraGuns::GetPelletOffset(i, Pellets, Stats->PelletSpreadDeg);
		const FVector Dir = (Base + FRotator(Offset.Y, Offset.X, 0.f)).Vector();
		const FVector End = Muzzle + Dir * Range;

		FHitResult Hit;
		// Pawn channel: player capsules ignore Visibility, so a Visibility trace flew straight through its target; walls block both
		if (GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Pawn, Params))
		{
			LastEnd = Hit.ImpactPoint;
			if (AActor* HitActor = Hit.GetActor())
			{
				float Damage = Stats->Damage;
				if (const AShooterCharacter* HitPlayer = Cast<AShooterCharacter>(HitActor))
				{
					Damage *= HitPlayer->GetMaxHealth() / 100.f;
				}
				UGameplayStatics::ApplyPointDamage(HitActor, Damage, Dir, Hit, nullptr, this, nullptr);
				if (i == 0 && !Cast<AShooterCharacter>(HitActor))
				{
					VectraSound::Broadcast(this, VectraSound::Make(TEXT("Impact"), UVectraFootstepComponent::GetSurfaceAt(this, Hit)), Hit.ImpactPoint);
				}
			}
		}
		else
		{
			LastEnd = End;
		}
	}

	// the gun inside makes its own shot sound (the trap fires buckshot like a pump shotgun)
	VectraSound::Broadcast(this, IsTrap() ? FName(TEXT("Gun_breacher_12_Fire")) : VectraSound::Make(TEXT("Gun"), GetGun(), TEXT("Fire")), Muzzle);

	MulticastShot(Muzzle, LastEnd);
}

void AVectraAutoSentry::MulticastShot_Implementation(const FVector& From, const FVector& To)
{
	// placeholder tracer until Astra's muzzle flash and sound
	if (const UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_DedicatedServer)
		{
			DrawDebugLine(World, From, To, FColor(255, 210, 120), false, 0.05f, 0, 1.5f);
		}
	}
}

void AVectraAutoSentry::OnRep_Aim()
{
	Head->SetRelativeRotation(FRotator(FMath::Clamp(Aim.Y, -45.f, 45.f), Aim.X, 0.f));
}

// =====================================================================================
//  Damage, pick up, support
// =====================================================================================

float AVectraAutoSentry::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	// guns can kill a sentry (that's how you take one out), melee does half
	const bool bExplosive = VectraDamage::IsExplosive(DamageCauser);
	const float Taken = (bExplosive || Cast<AShooterProjectile>(DamageCauser)) ? Damage : Damage * 0.5f;
	Health -= Taken;
	if (Health <= 0.f)
	{
		Break();
	}
	return Taken;
}

bool AVectraAutoSentry::CanPickUp(FText& OutReason) const
{
	if (!Inventory->IsEmpty())
	{
		OutReason = FText::FromString(TEXT("Empty it first"));
		return false;
	}
	return true;
}

void AVectraAutoSentry::Break()
{
	VectraSound::Broadcast(this, TEXT("Build_Collapse_Metal"), GetActorLocation());
	VectraDeploy::DropContents(this, Inventory, GetContainerTitle().ToString());
	Destroy();
}

void AVectraAutoSentry::ScheduleSupportCheck()
{
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SupportTimer, this, &AVectraAutoSentry::CheckSupport, 0.5f, false);
	}
}

void AVectraAutoSentry::CheckSupport()
{
	if (!VectraDeploy::HasSupport(this))
	{
		Break();
	}
}

// =====================================================================================
//  Placeholder looks
// =====================================================================================

void AVectraAutoSentry::ApplyLook()
{
	if (bPropBuilt)
	{
		return;
	}
	bPropBuilt = true;

	if (IsTrap())
	{
		FVectraPropKit::AddCollider(this, RootComponent, FVector(0.f, 0.f, 35.f), FVector(60.f, 70.f, 70.f));
	}
	else
	{
		FVectraPropKit::AddCollider(this, RootComponent, FVector(0.f, 0.f, 70.f), FVector(80.f, 80.f, 140.f));
	}

	if (UStaticMesh* ArtModel = ArtMesh.LoadSynchronous())
	{
		Art->SetStaticMesh(ArtModel);
		Art->SetVisibility(true);
		return;
	}

	FVectraPropKit K(this, RootComponent, Parts);
	FVectraPropKit H(this, Head, HeadParts);

	if (IsTrap())
	{
		// a post with a sawn-off double barrel and a trip wire reel
		K.Box(C::WoodDark, FVector(-20.f, 0.f, 25.f), FVector(10.f, 50.f, 50.f));
		K.Box(C::Steel, FVector(-12.f, 0.f, 45.f), FVector(14.f, 20.f, 20.f));
		H.Cyl(C::Steel, FVector(25.f, -5.f, 0.f), FVector(8.f, 8.f, 60.f), FRotator(90.f, 0.f, 0.f));
		H.Cyl(C::Steel, FVector(25.f, 5.f, 0.f), FVector(8.f, 8.f, 60.f), FRotator(90.f, 0.f, 0.f));
		H.Box(C::Wood, FVector(-8.f, 0.f, -4.f), FVector(24.f, 14.f, 10.f));
		H.Cyl(C::Galvanized, FVector(-10.f, 0.f, 14.f), FVector(10.f, 10.f, 6.f), FRotator(0.f, 0.f, 90.f));
		return;
	}

	// tripod, servo ring, twin barrels, drum mag and a sensor box (concept: Docs/Reference/Raid/4_defense_gear.jpg)
	for (int32 i = 0; i < 3; ++i)
	{
		const float Yaw = i * 120.f;
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		K.Box(C::RustDark, Dir * 28.f + FVector(0.f, 0.f, 40.f), FVector(70.f, 6.f, 6.f), FRotator(-55.f, Yaw, 0.f));
		K.Box(C::Steel, Dir * 48.f + FVector(0.f, 0.f, 3.f), FVector(14.f, 14.f, 6.f));
	}
	K.Cyl(C::Steel, FVector(0.f, 0.f, 70.f), FVector(14.f, 14.f, 50.f));
	K.Cyl(C::Galvanized, FVector(0.f, 0.f, 95.f), FVector(34.f, 34.f, 8.f));

	H.Box(C::Steel, FVector(0.f, 0.f, 0.f), FVector(40.f, 34.f, 26.f));
	H.Cyl(C::Black, FVector(38.f, -7.f, 2.f), FVector(5.f, 5.f, 50.f), FRotator(90.f, 0.f, 0.f));
	H.Cyl(C::Black, FVector(38.f, 7.f, 2.f), FVector(5.f, 5.f, 50.f), FRotator(90.f, 0.f, 0.f));
	H.Cyl(C::RustDark, FVector(0.f, 22.f, -6.f), FVector(22.f, 22.f, 10.f), FRotator(0.f, 0.f, 90.f));   // drum mag
	H.Box(C::Galvanized, FVector(6.f, 0.f, 22.f), FVector(20.f, 18.f, 14.f));                              // sensor
	H.Cyl(C::LampGlass, FVector(17.f, 0.f, 22.f), FVector(8.f, 8.f, 2.f), FRotator(90.f, 0.f, 0.f));
}
