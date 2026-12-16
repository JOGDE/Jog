// Vectra - Phantom Cache: a decoy box that blows up on raiders who open it

#include "Defense/VectraPhantomCache.h"
#include "Audio/VectraSound.h"
#include "Combat/VectraRaidTypes.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

void AVectraPhantomCache::InitDeployed(int32 Variant, const FString& PlacerId)
{
	Super::InitDeployed(0, PlacerId);   // always the small box look
}

void AVectraPhantomCache::OnInteract(AShooterCharacter* User)
{
	if (!User || !HasAuthority() || bSprung)
	{
		return;
	}

	// an enemy who gets past the lock (or finds it unlocked) sets it off
	if (VectraLocks::CanPass(Lock, User) && VectraRaid::IsHostileTo(this, OwnerId, User))
	{
		bSprung = true;
		VectraSound::Broadcast(this, TEXT("Trap_Mine_Click"), GetActorLocation());
		GetWorldTimerManager().SetTimer(SpringTimer, this, &AVectraPhantomCache::Spring, 0.4f, false);
		return;
	}

	Super::OnInteract(User);
}

void AVectraPhantomCache::Spring()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	static constexpr float Radius = 300.f;
	const FVector Centre = GetActorLocation() + FVector(0.f, 0.f, 25.f);
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraPhantom), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Centre, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius), Params);

	TSet<AActor*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AShooterCharacter* Player = Cast<AShooterCharacter>(Overlap.GetActor());
		if (!Player || Done.Contains(Player))
		{
			continue;
		}
		Done.Add(Player);
		const float Alpha = FMath::Clamp(FVector::Dist(Centre, Player->GetActorLocation()) / Radius, 0.f, 1.f);
		UGameplayStatics::ApplyDamage(Player, 75.f * FMath::Lerp(1.f, 0.3f, Alpha) * (Player->GetMaxHealth() / 100.f), nullptr, this, nullptr);
	}

	VectraSound::Broadcast(this, TEXT("Explo_PhantomCache"), Centre);
	MulticastBoom(Centre, Radius);
	if (UVectraInventoryComponent* Inv = GetInventory())
	{
		Inv->ClearAll();   // the bait goes up with it
	}
	Destroy();
}

void AVectraPhantomCache::MulticastBoom_Implementation(const FVector& Location, float Radius)
{
	if (const UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_DedicatedServer)
		{
			DrawDebugSphere(World, Location, Radius, 16, FColor(255, 120, 20), false, 0.6f, 0, 4.f);
		}
	}
}
