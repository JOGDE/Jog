// Copyright Epic Games, Inc. All Rights Reserved.


#include "ShooterProjectile.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Building/VectraBuildingPiece.h"
#include "ShooterCharacter.h"
#include "Audio/VectraSound.h"
#include "Audio/VectraFootstepComponent.h"
#include "Camera/PlayerCameraManager.h"

AShooterProjectile::AShooterProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	// server-spawned, replicated to everyone
	bReplicates = true;
	SetReplicatingMovement(true);

	// create the collision component and assign it as the root
	RootComponent = CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("Collision Component"));

	CollisionComponent->SetSphereRadius(16.0f);
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionComponent->CanCharacterStepUpOn = ECanBeCharacterBase::ECB_No;

	// create the projectile movement component. No need to attach it because it's not a Scene Component
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Projectile Movement"));

	ProjectileMovement->InitialSpeed = 3000.0f;
	ProjectileMovement->MaxSpeed = 3000.0f;
	ProjectileMovement->bShouldBounce = true;

	// set the default damage type
	HitDamageType = UDamageType::StaticClass();
}

void AShooterProjectile::BeginPlay()
{
	Super::BeginPlay();
	
	// ignore the pawn that shot this projectile
	CollisionComponent->IgnoreActorWhenMoving(GetInstigator(), true);

	LastWhizCheckLocation = GetActorLocation();
}

void AShooterProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// near miss: did the bullet's path since last frame pass within ~2.5 m of my head? (not my own bullets)
	const FVector Now = GetActorLocation();
	if (!bWhizzed && !bHit && GetNetMode() != NM_DedicatedServer)
	{
		const APawn* Shooter = GetInstigator();
		const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
		if (Camera && !(Shooter && Shooter->IsLocallyControlled()))
		{
			const FVector Ear = Camera->GetCameraLocation();
			const FVector Closest = FMath::ClosestPointOnSegment(Ear, LastWhizCheckLocation, Now);
			if (FVector::DistSquared(Closest, Ear) < FMath::Square(250.f) && FVector::DistSquared(Now, Ear) > FMath::Square(60.f))
			{
				bWhizzed = true;
				VectraSound::Play(this, TEXT("Whiz_Default"), Closest);
			}
		}
	}
	LastWhizCheckLocation = Now;
}

void AShooterProjectile::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the destruction timer
	GetWorld()->GetTimerManager().ClearTimer(DestructionTimer);
}

void AShooterProjectile::NotifyHit(class UPrimitiveComponent* MyComp, AActor* Other, class UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	// ignore if we've already hit something else
	if (bHit)
	{
		return;
	}

	bHit = true;

	// disable collision on the projectile
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// pass control to BP for any extra effects (runs on every machine)
	BP_OnProjectileHit(Hit);

	// damage, noise and destruction are the server's job
	if (!HasAuthority())
	{
		return;
	}

	// make AI perception noise
	MakeNoise(NoiseLoudness, GetInstigator(), GetActorLocation(), NoiseRange, NoiseTag);

	// impact sound for everyone nearby (hits on players make their own body / shield sounds)
	if (bExplodeOnHit)
	{
		VectraSound::Broadcast(this, TEXT("Explo_Grenade"), GetActorLocation());
	}
	else if (!Cast<ACharacter>(Other))
	{
		VectraSound::Broadcast(this, VectraSound::Make(TEXT("Impact"), UVectraFootstepComponent::GetSurfaceAt(this, Hit)), Hit.ImpactPoint);
	}

	if (bExplodeOnHit)
	{
		
		// apply explosion damage centered on the projectile
		ExplosionCheck(GetActorLocation());

	} else {

		// single hit projectile. Process the collided actor
		ImpactHit = Hit;
		ProcessHit(Other, OtherComp, Hit.ImpactPoint, -Hit.ImpactNormal);

	}

	// check if we should schedule deferred destruction of the projectile
	if (DeferredDestructionTime > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(DestructionTimer, this, &AShooterProjectile::OnDeferredDestruction, DeferredDestructionTime, false);

	} else {

		// destroy the projectile right away
		Destroy();
	}
}

void AShooterProjectile::ExplosionCheck(const FVector& ExplosionCenter)
{
	// do a sphere overlap check look for nearby actors to damage
	TArray<FOverlapResult> Overlaps;

	FCollisionShape OverlapShape;
	OverlapShape.SetSphere(ExplosionRadius);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if (!bDamageOwner)
	{
		QueryParams.AddIgnoredActor(GetInstigator());
	}

	GetWorld()->OverlapMultiByObjectType(Overlaps, ExplosionCenter, FQuat::Identity, ObjectParams, OverlapShape, QueryParams);

	TArray<AActor*> DamagedActors;

	// process the overlap results
	for (const FOverlapResult& CurrentOverlap : Overlaps)
	{
		// overlaps may return the same actor multiple times per each component overlapped
		// ensure we only damage each actor once by adding it to a damaged list
		if (DamagedActors.Find(CurrentOverlap.GetActor()) == INDEX_NONE)
		{
			DamagedActors.Add(CurrentOverlap.GetActor());

			// apply physics force away from the explosion
			const FVector& ExplosionDir = CurrentOverlap.GetActor()->GetActorLocation() - GetActorLocation();

			// push and/or damage the overlapped actor
			ProcessHit(CurrentOverlap.GetActor(), CurrentOverlap.GetComponent(), GetActorLocation(), ExplosionDir.GetSafeNormal());
		}
			
	}
}

void AShooterProjectile::ProcessHit(AActor* HitActor, UPrimitiveComponent* HitComp, const FVector& HitLocation, const FVector& HitDirection)
{
	AController* InstigatorController = GetInstigator() ? GetInstigator()->GetController() : nullptr;

	// have we hit a character?
	if (ACharacter* HitCharacter = Cast<ACharacter>(HitActor))
	{
		// ignore the owner of this projectile
		if (HitCharacter != GetOwner() || bDamageOwner)
		{
			// gun table damage is on a 100-HP scale: scale it to the character's health
			float Damage = HitDamage;
			if (DamageOverride > 0.0f)
			{
				const AShooterCharacter* Shooter = Cast<AShooterCharacter>(HitCharacter);
				Damage = DamageOverride * (Shooter ? Shooter->GetMaxHealth() / 100.0f : 1.0f);
			}

			if (!bExplodeOnHit && ImpactHit.GetActor() == HitActor)
			{
				// a point hit carries the bone, so the character can tell a headshot
				UGameplayStatics::ApplyPointDamage(HitCharacter, Damage, HitDirection, ImpactHit, InstigatorController, this, HitDamageType);
			}
			else
			{
				UGameplayStatics::ApplyDamage(HitCharacter, Damage, InstigatorController, this, HitDamageType);
			}
		}
	}
	else if (HitActor && HitActor->CanBeDamaged() && HitActor != GetOwner())
	{
		// building pieces, deployables, ability walls... each decides how much it takes from the damage causer
		const float Damage = DamageOverride > 0.0f ? DamageOverride : HitDamage;
		UGameplayStatics::ApplyDamage(HitActor, Damage, InstigatorController, this, HitDamageType);
	}

	// have we hit a physics object?
	if (HitComp && HitComp->IsSimulatingPhysics())
	{
		// give some physics impulse to the object
		HitComp->AddImpulseAtLocation(HitDirection * PhysicsForce, HitLocation);
	}
}

void AShooterProjectile::OnDeferredDestruction()
{
	// destroy this actor
	Destroy();
}
