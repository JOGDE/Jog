// Vectra - swinging rocks, hatchets and pickaxes

#include "Gathering/VectraGatherComponent.h"
#include "Gathering/VectraGatherTypes.h"
#include "Gathering/VectraResourceNode.h"
#include "Building/VectraBuildingPiece.h"
#include "Inventory/VectraLootContainer.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Character.h"
#include "ShooterCharacter.h"
#include "Inventory/VectraHeldItemComponent.h"

UVectraGatherComponent::UVectraGatherComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

AShooterCharacter* UVectraGatherComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

const FVectraToolStats* UVectraGatherComponent::GetHeldTool() const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->GetInventory())
	{
		return nullptr;
	}

	const int32 Slot = Character->GetSelectedHotbarSlot();
	return Slot >= 0 ? VectraGather::GetToolStats(Character->GetInventory()->GetSlot(Slot).ItemId) : nullptr;
}

bool UVectraGatherComponent::HandlePrimaryPressed()
{
	if (!GetHeldTool())
	{
		return false;
	}

	bHolding = true;
	return true;
}

void UVectraGatherComponent::HandlePrimaryReleased()
{
	bHolding = false;
}

void UVectraGatherComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->IsLocallyControlled() || !Character->IsPlayerControlled())
	{
		return;
	}

	const FVectraToolStats* Tool = GetHeldTool();
	if (!Tool || Character->IsDead() || Character->IsInventoryOpen())
	{
		bHolding = false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (bHolding && Tool && Now >= NextLocalSwing)
	{
		NextLocalSwing = Now + Tool->SwingInterval;
		if (UVectraHeldItemComponent* Held = Character->GetHeldItemComponent())
		{
			Held->PlayUseMotion(FMath::Min(0.35f, Tool->SwingInterval * 0.8f));
		}
		ServerSwing();
	}
}

void UVectraGatherComponent::ServerSwing_Implementation()
{
	AShooterCharacter* Character = GetCharacter();
	const FVectraToolStats* Tool = GetHeldTool();
	UWorld* World = GetWorld();
	if (!Character || !Tool || !World || Character->IsDead())
	{
		return;
	}

	// the server keeps its own swing clock
	const double Now = World->GetTimeSeconds();
	if (Now < LastServerSwing + Tool->SwingInterval * 0.8)
	{
		return;
	}
	LastServerSwing = Now;

	// everyone else sees the swing on the tool in this player's hand
	if (UVectraHeldItemComponent* Held = Character->GetHeldItemComponent())
	{
		Held->MulticastUseMotion(FMath::Min(0.35f, Tool->SwingInterval * 0.8f));
	}

	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * Tool->Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraToolSwing), false, Character);
	FHitResult Hit;
	if (!World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(8.f), Params))
	{
		return;
	}

	AActor* Target = Hit.GetActor();
	if (AVectraResourceNode* Node = Cast<AVectraResourceNode>(Target))
	{
		Node->Gather(Character, *Tool, Hit.ImpactPoint);
	}
	else if (Cast<ACharacter>(Target) || Cast<AVectraBuildingPiece>(Target) ||
		(Cast<AVectraLootContainer>(Target) && Cast<AVectraLootContainer>(Target)->ContainerType == EVectraContainerType::Barrel))
	{
		UGameplayStatics::ApplyDamage(Target, Tool->Damage, Character->GetController(), Character, nullptr);
	}
}
