// Vectra - things players place (workbench, furnace): health, pick up, falling when their floor goes

#include "Crafting/VectraDeployable.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraLootContainer.h"
#include "ShooterProjectile.h"
#include "Combat/VectraCharge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

float VectraDeploy::ScaleDamage(float Damage, const AActor* DamageCauser)
{
	if (VectraDamage::IsExplosive(DamageCauser))
	{
		return Damage;
	}
	if (Cast<AShooterProjectile>(DamageCauser))
	{
		return Damage * 0.05f;
	}
	return Damage * 0.5f;   // melee and anything else
}

bool VectraDeploy::HasSupport(const AActor* Self)
{
	if (!Self || !Self->GetWorld())
	{
		return true;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraDeploySupport), false, Self);
	FHitResult Hit;
	const FVector L = Self->GetActorLocation();
	return Self->GetWorld()->LineTraceSingleByChannel(Hit, L + FVector(0, 0, 15), L - FVector(0, 0, 30), ECC_Visibility, Params);
}

void VectraDeploy::RequestSupportChecksNear(UWorld* World, const FVector& Location, float Radius)
{
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (IVectraDeployable* Deployable = Cast<IVectraDeployable>(*It))
		{
			if (FVector::DistSquared(It->GetActorLocation(), Location) < FMath::Square(Radius))
			{
				Deployable->ScheduleSupportCheck();
			}
		}
	}
}

void VectraDeploy::DropContents(AActor* From, UVectraInventoryComponent* Inventory, const FString& BagName)
{
	if (!From || !Inventory || Inventory->IsEmpty() || !From->HasAuthority())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FTransform Xf(FRotator::ZeroRotator, From->GetActorLocation() + FVector(0, 0, 30));
	AVectraLootContainer* Bag = From->GetWorld()->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Bag)
	{
		return;
	}

	Bag->ContainerType = EVectraContainerType::DeathBag;
	Bag->OwnerName = BagName;
	Bag->FinishSpawning(Xf);
	Bag->FillFromStacks(Inventory->GetSlots());
	Inventory->ClearAll();
}
