// Vectra - lootable containers: crates, military crates, death bags

#include "Inventory/VectraLootContainer.h"
#include "Audio/VectraSound.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Inventory/VectraLootTables.h"
#include "Inventory/VectraWorldItem.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "ShooterCharacter.h"

AVectraLootContainer::AVectraLootContainer()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	// 300 players: only people nearby hear about crates, and only a few times a second
	// (an inventory change forces an update, so looting still feels instant)
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	SetNetUpdateFrequency(4.f);
	SetMinNetUpdateFrequency(1.f);

	// placeholder box until we have crate meshes
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	CylinderMesh = CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr;

	Inventory = CreateDefaultSubobject<UVectraInventoryComponent>(TEXT("Inventory"));
}

void AVectraLootContainer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraLootContainer, ContainerType);
	DOREPLIFETIME(AVectraLootContainer, OwnerName);
	DOREPLIFETIME(AVectraLootContainer, UnlockServerTime);
}

void AVectraLootContainer::BeginPlay()
{
	// size the inventory before its own BeginPlay runs (inside Super::BeginPlay)
	switch (ContainerType)
	{
	case EVectraContainerType::DeathBag:      Inventory->NumSlots = 42; break;   // backpack + hotbar + 3 worn
	case EVectraContainerType::MilitaryCrate: Inventory->NumSlots = 12; break;
	case EVectraContainerType::EliteCrate:    Inventory->NumSlots = 12; break;
	case EVectraContainerType::LockedCrate:   Inventory->NumSlots = 18; break;
	case EVectraContainerType::Barrel:        Inventory->NumSlots = 6; break;
	case EVectraContainerType::FoodCrate:     Inventory->NumSlots = 6; break;
	case EVectraContainerType::MedCrate:      Inventory->NumSlots = 6; break;
	case EVectraContainerType::IndustrialCrate: Inventory->NumSlots = 12; break;
	case EVectraContainerType::AirdropCrate:  Inventory->NumSlots = 18; break;
	case EVectraContainerType::Furnace:       Inventory->NumSlots = 6; bDestroyWhenEmpty = false; break;
	case EVectraContainerType::Storage:       bDestroyWhenEmpty = false; break;   // size set by the box itself
	default:                                  Inventory->NumSlots = 12; break;
	}

	Super::BeginPlay();

	ApplyLook();

	if (HasAuthority())
	{
		Inventory->OnInventoryChanged.AddUObject(this, &AVectraLootContainer::HandleInventoryChanged);

		if (ContainerType == EVectraContainerType::DeathBag)
		{
			if (DeathBagLifetime > 0.f)
			{
				SetLifeSpan(DeathBagLifetime);
			}
		}
		else if (ContainerType != EVectraContainerType::Furnace && ContainerType != EVectraContainerType::Storage)
		{
			ApplyDefaultLootTable();
			RollLoot();
		}
	}
}

void AVectraLootContainer::ApplyLook()
{
	FVector Scale(0.9f, 0.6f, 0.5f);
	FLinearColor Color(0.42f, 0.27f, 0.12f); // wooden crate brown

	switch (ContainerType)
	{
	case EVectraContainerType::MilitaryCrate:
		Scale = FVector(1.1f, 0.7f, 0.55f);
		Color = FLinearColor(0.12f, 0.28f, 0.12f); // olive green
		break;

	case EVectraContainerType::DeathBag:
		Scale = FVector(0.5f, 0.5f, 0.35f);
		Color = FLinearColor(0.10f, 0.25f, 0.60f); // blue bag
		break;

	case EVectraContainerType::Barrel:
		if (CylinderMesh)
		{
			Mesh->SetStaticMesh(CylinderMesh);
		}
		Scale = FVector(0.6f, 0.6f, 0.9f);
		Color = FLinearColor(0.45f, 0.18f, 0.08f); // rusty oil drum
		break;

	case EVectraContainerType::EliteCrate:
		Scale = FVector(1.2f, 0.75f, 0.6f);
		Color = FLinearColor(0.10f, 0.10f, 0.12f); // black with...
		break;

	case EVectraContainerType::LockedCrate:
		Scale = FVector(1.6f, 1.0f, 0.8f);
		Color = FLinearColor(0.70f, 0.35f, 0.05f); // airship orange
		break;

	case EVectraContainerType::FoodCrate:
		Scale = FVector(0.6f, 0.45f, 0.4f);
		Color = FLinearColor(0.55f, 0.50f, 0.20f); // ration yellow
		break;

	case EVectraContainerType::MedCrate:
		Scale = FVector(0.6f, 0.45f, 0.4f);
		Color = FLinearColor(0.80f, 0.80f, 0.80f); // white med box
		break;

	case EVectraContainerType::IndustrialCrate:
		Scale = FVector(1.0f, 0.65f, 0.55f);
		Color = FLinearColor(0.15f, 0.25f, 0.45f); // painted blue steel
		break;

	case EVectraContainerType::AirdropCrate:
		Scale = FVector(1.2f, 1.2f, 0.9f);
		Color = FLinearColor(0.85f, 0.10f, 0.08f); // legendary red
		break;

	default:
		break;
	}

	Mesh->SetWorldScale3D(Scale);

	if (UMaterialInterface* Base = Mesh->GetMaterial(0))
	{
		MeshMaterial = UMaterialInstanceDynamic::Create(Base, this);
		MeshMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, MeshMaterial);
	}
}

FName AVectraLootContainer::GetLootTableId() const
{
	if (!LootTableId.IsNone())
	{
		return LootTableId;
	}

	switch (ContainerType)
	{
	case EVectraContainerType::Barrel:        return TEXT("barrel");
	case EVectraContainerType::MilitaryCrate: return TEXT("military");
	case EVectraContainerType::EliteCrate:    return TEXT("elite");
	case EVectraContainerType::LockedCrate:   return TEXT("cargo");
	case EVectraContainerType::FoodCrate:     return TEXT("food_crate");
	case EVectraContainerType::MedCrate:      return TEXT("med_crate");
	case EVectraContainerType::IndustrialCrate: return TEXT("industrial");
	case EVectraContainerType::AirdropCrate:  return TEXT("airdrop");
	default:                                  return TEXT("crate");
	}
}

void AVectraLootContainer::ApplyDefaultLootTable()
{
	// the default tables now live in Inventory/VectraLootTables.cpp (see RollLoot);
	// LootTable is only for hand-made crates placed in a level
}

void AVectraLootContainer::RollLoot()
{
	if (LootTable.Num() == 0)
	{
		TArray<FVectraItemStack> Stacks;
		VectraLoot::Roll(GetLootTableId(), Stacks);
		for (const FVectraItemStack& Stack : Stacks)
		{
			Inventory->AddItem(Stack.ItemId, Stack.Quantity);
		}
		bWasFilled = true;
		return;
	}

	for (const FVectraLootEntry& Entry : LootTable)
	{
		if (FMath::FRand() <= Entry.Chance)
		{
			const int32 Amount = FMath::RandRange(Entry.Min, FMath::Max(Entry.Min, Entry.Max));
			Inventory->AddItem(Entry.ItemId, Amount);
		}
	}

	// never spawn an empty crate
	if (Inventory->IsEmpty() && LootTable.Num() > 0)
	{
		const FVectraLootEntry& Entry = LootTable[FMath::RandRange(0, LootTable.Num() - 1)];
		Inventory->AddItem(Entry.ItemId, FMath::Max(Entry.Min, 1));
	}

	bWasFilled = true;
}

void AVectraLootContainer::FillFromStacks(const TArray<FVectraItemStack>& Stacks)
{
	if (!HasAuthority())
	{
		return;
	}

	int32 NextFree = 0;
	for (const FVectraItemStack& Stack : Stacks)
	{
		if (Stack.IsEmpty())
		{
			continue;
		}

		// single items (guns, keys) keep their extra data (rounds loaded, which door the key opens)
		if (VectraItems::GetMaxStack(Stack.ItemId) == 1)
		{
			while (NextFree < Inventory->GetSlots().Num() && !Inventory->GetSlot(NextFree).IsEmpty())
			{
				++NextFree;
			}
			if (NextFree < Inventory->GetSlots().Num())
			{
				Inventory->SetSlot(NextFree, Stack);
				continue;
			}
		}

		Inventory->AddItem(Stack.ItemId, Stack.Quantity);
	}

	bWasFilled = true;
}

void AVectraLootContainer::HandleInventoryChanged()
{
	ForceNetUpdate();
	if (bWasFilled && bDestroyWhenEmpty && Inventory->IsEmpty())
	{
		// short delay so whoever emptied it finishes their transfer first
		SetLifeSpan(0.2f);
	}
	else if (bWasFilled && !bPartlyLootedArmed && PartlyLootedDespawnSeconds > 0.f && !Inventory->IsEmpty())
	{
		// someone took something and left the rest: the leftovers go after a while so a fresh crate can roll
		bPartlyLootedArmed = true;
		SetLifeSpan(PartlyLootedDespawnSeconds);
	}
}

FText AVectraLootContainer::GetContainerTitle() const
{
	switch (ContainerType)
	{
	case EVectraContainerType::MilitaryCrate:
		return FText::FromString(TEXT("Military Crate"));

	case EVectraContainerType::EliteCrate:
		return FText::FromString(TEXT("Vault Crate"));

	case EVectraContainerType::LockedCrate:
		return FText::FromString(TEXT("Cargo Crate"));

	case EVectraContainerType::Barrel:
		return FText::FromString(TEXT("Barrel"));

	case EVectraContainerType::FoodCrate:
		return FText::FromString(TEXT("Food Crate"));

	case EVectraContainerType::MedCrate:
		return FText::FromString(TEXT("Medical Crate"));

	case EVectraContainerType::IndustrialCrate:
		return FText::FromString(TEXT("Industrial Crate"));

	case EVectraContainerType::AirdropCrate:
		return FText::FromString(TEXT("Airdrop"));

	case EVectraContainerType::DeathBag:
		return OwnerName.IsEmpty()
			? FText::FromString(TEXT("Loot Bag"))
			: FText::FromString(FString::Printf(TEXT("%s's Loot Bag"), *OwnerName));

	default:
		return FText::FromString(TEXT("Crate"));
	}
}

FText AVectraLootContainer::GetInteractPrompt() const
{
	if (ContainerType == EVectraContainerType::Barrel)
	{
		return FText::FromString(TEXT("Barrel: hit it to break it open"));
	}

	if (IsLocked())
	{
		const int32 Secs = FMath::CeilToInt(GetLockSecondsLeft());
		return FText::FromString(FString::Printf(TEXT("Cargo Crate: unlocks in %d:%02d"), Secs / 60, Secs % 60));
	}

	return FText::FromString(FString::Printf(TEXT("[E] Open %s"), *GetContainerTitle().ToString()));
}

void AVectraLootContainer::OnInteract(AShooterCharacter* User)
{
	if (!User || ContainerType == EVectraContainerType::Barrel)
	{
		return;
	}

	if (IsLocked())
	{
		const int32 Secs = FMath::CeilToInt(GetLockSecondsLeft());
		User->ClientNotice(FString::Printf(TEXT("Locked: opens in %d:%02d"), Secs / 60, Secs % 60));
		return;
	}

	User->StartLooting(this);
}

void AVectraLootContainer::LockFor(float Seconds)
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const float Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	UnlockServerTime = Seconds > 0.f ? Now + Seconds : 0.f;
	ForceNetUpdate();
}

float AVectraLootContainer::GetLockSecondsLeft() const
{
	if (UnlockServerTime <= 0.f || !GetWorld())
	{
		return 0.f;
	}

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const float Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Max(0.f, UnlockServerTime - Now);
}

bool AVectraLootContainer::IsLocked() const
{
	return GetLockSecondsLeft() > 0.f;
}

float AVectraLootContainer::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || ContainerType != EVectraContainerType::Barrel || BarrelHealth <= 0.f)
	{
		return 0.f;
	}

	BarrelHealth -= Damage;
	if (BarrelHealth > 0.f)
	{
		VectraSound::Broadcast(this, TEXT("Loot_Barrel_Hit"), GetActorLocation());
	}
	if (BarrelHealth <= 0.f)
	{
		BreakOpen();
	}
	return Damage;
}

void AVectraLootContainer::BreakOpen()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Index = 0;
	for (const FVectraItemStack& Stack : Inventory->GetSlots())
	{
		if (Stack.IsEmpty())
		{
			continue;
		}

		// spread the drops in a little ring so they don't all sit in one spot
		const float Angle = Index++ * 1.3f;
		const FVector Location = GetActorLocation() + FVector(FMath::Cos(Angle) * 45.f, FMath::Sin(Angle) * 45.f, 30.f);
		if (AVectraWorldItem* Dropped = World->SpawnActor<AVectraWorldItem>(AVectraWorldItem::StaticClass(), Location, FRotator::ZeroRotator, Params))
		{
			Dropped->SetStack(Stack);
		}
	}

	VectraSound::Broadcast(this, TEXT("Loot_Barrel_Break"), GetActorLocation());

	// emptied barrels count as looted, so the game mode respawns one later
	bWasFilled = false;
	Destroy();
}
