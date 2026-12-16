// Vectra - thrown and fired explosives: Slag-Flask, Blast-Pack, Pyre-Shaft, Apex-Breacher Rocket

#include "Combat/VectraThrownCharge.h"
#include "Audio/VectraSound.h"
#include "Building/VectraBuildingPiece.h"
#include "Crafting/VectraStorageBox.h"
#include "Crafting/VectraSleepingBag.h"
#include "Crafting/VectraDeployable.h"
#include "ShooterCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AVectraThrownCharge::AVectraThrownCharge()
{
	// a small sphere does the flying and hitting; the base class's shapes ride on it
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(6.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;
	Mesh->SetupAttachment(Collision);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->InitialSpeed = 0.f;
	Movement->bInitialVelocityInLocalSpace = false;   // Launch hands over a world-space velocity; local space would turn it by the spawn rotation a second time
	Movement->MaxSpeed = 6000.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->Bounciness = 0.3f;
	Movement->Friction = 0.6f;
	Movement->BounceVelocityStopSimulatingThreshold = 40.f;
}

void AVectraThrownCharge::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraThrownCharge, bBurning);
}

bool AVectraThrownCharge::Launch(UWorld* World, const FVectraThrownStats& InStats, const FVector& Start, const FVector& Velocity, AShooterCharacter* By)
{
	if (!World)
	{
		return false;
	}

	const FTransform Xf(Velocity.Rotation(), Start);
	AVectraThrownCharge* Charge = World->SpawnActorDeferred<AVectraThrownCharge>(AVectraThrownCharge::StaticClass(), Xf, By, By, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Charge)
	{
		return false;
	}

	Charge->ChargeItem = InStats.Item;
	Charge->Thrown = InStats;
	Charge->Movement->Velocity = Velocity;
	Charge->Movement->MaxSpeed = FMath::Max(InStats.Speed, 100.f);
	Charge->Movement->ProjectileGravityScale = InStats.bGravity ? 1.f : 0.f;
	Charge->Movement->bShouldBounce = !InStats.bSticks && !InStats.bImpact;
	if (By)
	{
		Charge->Collision->IgnoreActorWhenMoving(By, true);
	}
	Charge->FinishSpawning(Xf);

	// fuse (explosives) or a safety timeout (rockets). Fire starts when it lands
	FVectraChargeStats Blast;
	Blast.Item = InStats.Item;
	Blast.Fuse = InStats.Fuse;
	Blast.Damage = InStats.Damage;
	Blast.PlayerDamage = InStats.PlayerDamage;
	Blast.Radius = InStats.Radius;
	if (InStats.BurnSeconds > 0.f)
	{
		Charge->Stats = Blast;
		Charge->PlacedBy = By ? By->GetController() : nullptr;
		Charge->SetLifeSpan(30.f);   // never landed: give up
	}
	else
	{
		Charge->Arm(Blast, By ? By->GetController() : nullptr);
	}
	return true;
}

void AVectraThrownCharge::BeginPlay()
{
	Super::BeginPlay();

	Movement->OnProjectileStop.AddDynamic(this, &AVectraThrownCharge::OnStopped);
	Movement->OnProjectileBounce.AddDynamic(this, &AVectraThrownCharge::OnBounced);

	// rockets fly with a motor roar, grenades with a faint fizz
	VectraSound::SetLoop(LoopSound, true, ChargeItem == TEXT("apex_rocket") ? TEXT("Rocket_Flight_Loop") : TEXT("Throw_Fizz_Loop"), RootComponent);

	// look from the item (clients only know the item id)
	if (const FVectraThrownStats* Look = VectraRaid::FindThrown(ChargeItem))
	{
		Mesh->SetRelativeScale3D(Look->Scale);
		if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), Look->Color);
		}
	}
}

void AVectraThrownCharge::OnStopped(const FHitResult& Hit)
{
	if (!HasAuthority() || bStopped)
	{
		return;
	}
	bStopped = true;
	VectraSound::Broadcast(this, Thrown.bSticks ? TEXT("Throw_Stick") : TEXT("Throw_Land"), GetActorLocation());

	// ride along with doors and whatever it hit
	if (Thrown.bSticks || Thrown.BurnSeconds > 0.f)
	{
		if (AActor* Target = Hit.GetActor())
		{
			AttachToActor(Target, FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	if (Thrown.bImpact)
	{
		Explode();
		return;
	}

	if (Thrown.BurnSeconds > 0.f)
	{
		StartBurning();
	}
}

void AVectraThrownCharge::OnBounced(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	if (HasAuthority() && !bStopped && ImpactVelocity.SizeSquared() > FMath::Square(250.f))
	{
		VectraSound::Broadcast(this, TEXT("Throw_Bounce"), GetActorLocation(), nullptr, FMath::Clamp(ImpactVelocity.Size() / 1200.f, 0.3f, 1.f));
	}

	// Slag-Flask: shatters on a wall, door, deployable or player instead of bouncing back at the thrower
	if (!HasAuthority() || bStopped || !Thrown.bBlowOnStructures)
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();
	if (HitActor && (HitActor->IsA<AVectraBuildingPiece>() || HitActor->IsA<APawn>() || Cast<IVectraDeployable>(HitActor)))
	{
		bStopped = true;
		Explode();
	}
}

void AVectraThrownCharge::Explode()
{
	// Shock Grenade: everyone in the blast is locked up for a moment (the thrower too, like an arc grenade)
	UWorld* World = GetWorld();
	if (World && HasAuthority() && Thrown.StunSeconds > 0.f)
	{
		FCollisionObjectQueryParams Pawns;
		Pawns.AddObjectTypesToQuery(ECC_Pawn);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraShock), false, this);
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, Pawns, FCollisionShape::MakeSphere(Thrown.Radius), Params);

		TSet<AShooterCharacter*> Stunned;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AShooterCharacter* Player = Cast<AShooterCharacter>(Overlap.GetActor());
			if (Player && !Stunned.Contains(Player) && !Player->IsDead())
			{
				Stunned.Add(Player);
				Player->ClientSetRooted(Thrown.StunSeconds);
				Player->ClientNotice(TEXT("Shocked!"));
			}
		}
	}

	Super::Explode();
}

void AVectraThrownCharge::StartBurning()
{
	SetLifeSpan(0.f);
	bBurning = true;
	OnRep_Burning();
	BurnLeft = Thrown.BurnSeconds;
	GetWorldTimerManager().SetTimer(BurnTimer, this, &AVectraThrownCharge::BurnTick, 0.5f, true, 0.f);
}

void AVectraThrownCharge::BurnTick()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	BurnLeft -= 0.5f;
	if (BurnLeft < 0.f)
	{
		Destroy();
		return;
	}

	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraBurn), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, Objects, FCollisionShape::MakeSphere(Thrown.Radius), Params);

	TSet<AActor*> Done;
	AController* By = PlacedBy.Get();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Victim = Overlap.GetActor();
		if (!Victim || Done.Contains(Victim) || !Victim->CanBeDamaged())
		{
			continue;
		}
		Done.Add(Victim);

		if (AShooterCharacter* Player = Cast<AShooterCharacter>(Victim))
		{
			UGameplayStatics::ApplyDamage(Player, Thrown.BurnPlayerDps * 0.5f * (Player->GetMaxHealth() / 100.f), By, this, nullptr);
		}
		else if (const AVectraBuildingPiece* Piece = Cast<AVectraBuildingPiece>(Victim))
		{
			// only wood burns: stone and metal shrug it off
			if (Piece->Grade <= EVectraBuildGrade::Wood)
			{
				UGameplayStatics::ApplyDamage(Victim, Thrown.BurnBuildingDps * 0.5f, By, this, nullptr);
			}
		}
		else if (Victim->IsA<AVectraStorageBox>() || Victim->IsA<AVectraSleepingBag>())
		{
			UGameplayStatics::ApplyDamage(Victim, Thrown.BurnBuildingDps * 0.5f, By, this, nullptr);
		}
	}
}

void AVectraThrownCharge::OnRep_Burning()
{
	// a roaring fire patch
	if (bBurning)
	{
		VectraSound::Play(this, TEXT("Charge_Ignite"), GetActorLocation());
		VectraSound::SetLoop(LoopSound, false, NAME_None, nullptr);
		VectraSound::SetLoop(LoopSound, true, TEXT("Charge_Burn_Loop"), RootComponent);
	}

	// placeholder flame until Astra's fire VFX: the tip glows orange and grows
	if (bBurning && Light)
	{
		GetWorldTimerManager().ClearTimer(BlinkTimer);
		Light->SetRelativeScale3D(FVector(2.f, 2.f, 2.f));
		if (UMaterialInstanceDynamic* MID = Light->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.45f, 0.05f));
		}
	}
}
