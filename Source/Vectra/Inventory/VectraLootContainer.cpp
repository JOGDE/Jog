// Vectra - lootable containers: crates, military crates, death bags

#include "Inventory/VectraLootContainer.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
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

	Inventory = CreateDefaultSubobject<UVectraInventoryComponent>(TEXT("Inventory"));
}

void AVectraLootContainer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraLootContainer, ContainerType);
	DOREPLIFETIME(AVectraLootContainer, OwnerName);
}

void AVectraLootContainer::BeginPlay()
{
	// size the inventory before its own BeginPlay runs (inside Super::BeginPlay)
	switch (ContainerType)
	{
	case EVectraContainerType::DeathBag:      Inventory->NumSlots = 42; break;   // backpack + hotbar + 3 worn
	case EVectraContainerType::MilitaryCrate: Inventory->NumSlots = 12; break;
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

void AVectraLootContainer::ApplyDefaultLootTable()
{
	if (LootTable.Num() > 0)
	{
		return;
	}

	if (ContainerType == EVectraContainerType::MilitaryCrate)
	{
		LootTable = {
			FVectraLootEntry(TEXT("rifle"),            1,  1, 0.12f),
			FVectraLootEntry(TEXT("pistol"),           1,  1, 0.25f),
			FVectraLootEntry(TEXT("rifle_ammo"),      20, 60, 0.8f),
			FVectraLootEntry(TEXT("pistol_ammo"),     20, 40, 0.5f),
			FVectraLootEntry(TEXT("gears"),            1,  3, 0.6f),
			FVectraLootEntry(TEXT("metal_pipe"),       1,  3, 0.6f),
			FVectraLootEntry(TEXT("tech_trash"),       1,  2, 0.4f),
			FVectraLootEntry(TEXT("medical_syringe"),  1,  2, 0.5f),
			FVectraLootEntry(TEXT("scrap"),           10, 25, 1.0f),
			FVectraLootEntry(TEXT("hq_metal"),         5, 15, 0.5f),
			FVectraLootEntry(TEXT("hatchet"),          1,  1, 0.2f),
			FVectraLootEntry(TEXT("grenade_40mm"),     1,  3, 0.15f),
			FVectraLootEntry(TEXT("pickaxe"),          1,  1, 0.2f),
			FVectraLootEntry(TEXT("metal_fragments"), 50,150, 0.6f),
		};
	}
	else
	{
		LootTable = {
			FVectraLootEntry(TEXT("wood"),            50, 200, 0.5f),
			FVectraLootEntry(TEXT("stone"),           50, 200, 0.5f),
			FVectraLootEntry(TEXT("metal_fragments"), 20,  75, 0.5f),
			FVectraLootEntry(TEXT("cloth"),            5,  20, 0.6f),
			FVectraLootEntry(TEXT("rope"),             1,   2, 0.3f),
			FVectraLootEntry(TEXT("pistol"),           1,   1, 0.05f),
			FVectraLootEntry(TEXT("pistol_ammo"),     10,  24, 0.35f),
			FVectraLootEntry(TEXT("bandage"),          1,   2, 0.4f),
			FVectraLootEntry(TEXT("scrap"),            2,   8, 0.9f),
			FVectraLootEntry(TEXT("stone_hatchet"),    1,   1, 0.25f),
			FVectraLootEntry(TEXT("stone_pickaxe"),    1,   1, 0.25f),
			FVectraLootEntry(TEXT("hatchet"),          1,   1, 0.06f),
			FVectraLootEntry(TEXT("pickaxe"),          1,   1, 0.06f),
		};
	}
}

void AVectraLootContainer::RollLoot()
{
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
}

FText AVectraLootContainer::GetContainerTitle() const
{
	switch (ContainerType)
	{
	case EVectraContainerType::MilitaryCrate:
		return FText::FromString(TEXT("Military Crate"));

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
	return FText::FromString(FString::Printf(TEXT("[E] Open %s"), *GetContainerTitle().ToString()));
}

void AVectraLootContainer::OnInteract(AShooterCharacter* User)
{
	if (User)
	{
		User->StartLooting(this);
	}
}
