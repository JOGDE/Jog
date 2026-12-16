// Vectra - access-chip vault at an outpost: a locked bunker with top-tier crates inside

#include "World/VectraVault.h"
#include "Audio/VectraSound.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Inventory/VectraLootContainer.h"
#include "World/VectraRespawnRules.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "ShooterCharacter.h"

namespace VaultSize
{
	// inside measurements (cm); the door is in the +X wall
	static constexpr float Inner = 420.f;
	static constexpr float Height = 300.f;
	static constexpr float Wall = 40.f;
	static constexpr float DoorWidth = 170.f;
	static constexpr float DoorHeight = 240.f;
}

AVectraVault::AVectraVault()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetCullDistanceSquared(FMath::Square(30000.f));
	SetNetUpdateFrequency(2.f);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Walls = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Walls"));
	Walls->SetupAttachment(RootComponent);
	Walls->SetCollisionProfileName(TEXT("BlockAll"));

	Door = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Door"));
	Door->SetupAttachment(RootComponent);
	Door->SetCollisionProfileName(TEXT("BlockAll"));

	Reader = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChipReader"));
	Reader->SetupAttachment(RootComponent);
	Reader->SetCollisionProfileName(TEXT("BlockAll"));

	ArtMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArtMesh"));
	ArtMesh->SetupAttachment(RootComponent);

	if (CubeMesh.Succeeded())
	{
		Walls->SetStaticMesh(CubeMesh.Object);
		Door->SetStaticMesh(CubeMesh.Object);
		Reader->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Walls->SetMaterial(0, ShapeMaterial.Object);
		Door->SetMaterial(0, ShapeMaterial.Object);
		Reader->SetMaterial(0, ShapeMaterial.Object);
	}

	using namespace VaultSize;
	const float Front = Inner * 0.5f + Wall * 0.5f;
	Door->SetRelativeScale3D(FVector(Wall * 0.6f, DoorWidth, DoorHeight) / 100.f);
	Reader->SetRelativeLocation(FVector(Front + Wall * 0.5f + 6.f, DoorWidth * 0.5f + 60.f, 140.f));
	Reader->SetRelativeScale3D(FVector(12.f, 30.f, 40.f) / 100.f);
}

void AVectraVault::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraVault, ChipTier);
	DOREPLIFETIME(AVectraVault, VaultName);
	DOREPLIFETIME(AVectraVault, bOpen);
}

void AVectraVault::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildWalls();
	UpdateDoor();
}

void AVectraVault::BuildWalls()
{
	using namespace VaultSize;

	Walls->ClearInstances();
	if (ArtMesh && ArtMesh->GetStaticMesh())
	{
		return;
	}

	auto Box = [this](const FVector& Centre, const FVector& Size)
	{
		Walls->AddInstance(FTransform(FRotator::ZeroRotator, Centre, Size / 100.f));
	};

	const float Outer = Inner + Wall * 2.f;
	const float Side = Inner * 0.5f + Wall * 0.5f;

	// back and side walls
	Box(FVector(-Side, 0.f, Height * 0.5f), FVector(Wall, Outer, Height));
	Box(FVector(0.f, -Side, Height * 0.5f), FVector(Inner, Wall, Height));
	Box(FVector(0.f,  Side, Height * 0.5f), FVector(Inner, Wall, Height));

	// front wall with a doorway
	const float Jamb = (Outer - DoorWidth) * 0.5f;
	Box(FVector(Side, -(DoorWidth * 0.5f + Jamb * 0.5f), Height * 0.5f), FVector(Wall, Jamb, Height));
	Box(FVector(Side,  (DoorWidth * 0.5f + Jamb * 0.5f), Height * 0.5f), FVector(Wall, Jamb, Height));
	Box(FVector(Side, 0.f, DoorHeight + (Height - DoorHeight) * 0.5f), FVector(Wall, DoorWidth, Height - DoorHeight));

	// roof (walkable) and a thin floor so it sits level on rough ground
	Box(FVector(0.f, 0.f, Height + Wall * 0.5f), FVector(Outer, Outer, Wall));
	Box(FVector(0.f, 0.f, 5.f), FVector(Inner, Inner, 10.f));
}

void AVectraVault::UpdateDoor()
{
	using namespace VaultSize;

	// the door slides up into the wall when open
	const float Side = Inner * 0.5f + Wall * 0.5f;
	const float Z = DoorHeight * 0.5f + (bOpen ? DoorHeight - 20.f : 0.f);
	Door->SetRelativeLocation(FVector(Side, 0.f, Z));

	// chip reader colour: Mk1 blue, Mk2 amber, Mk3 red; green while open
	static const FLinearColor TierColors[] = {
		FLinearColor(0.30f, 0.70f, 0.85f), FLinearColor(0.80f, 0.55f, 0.15f), FLinearColor(0.85f, 0.15f, 0.15f) };
	const FLinearColor ReaderColor = bOpen ? FLinearColor(0.2f, 0.9f, 0.3f) : TierColors[FMath::Clamp(ChipTier, 1, 3) - 1];

	if (UMaterialInstanceDynamic* MID = Reader->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), ReaderColor);
	}
	if (UMaterialInstanceDynamic* MID = Door->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.19f, 0.21f));
	}
	if (UMaterialInstanceDynamic* MID = Walls->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.30f, 0.31f, 0.33f));
	}
}

void AVectraVault::BeginPlay()
{
	Super::BeginPlay();

	BuildWalls();
	UpdateDoor();

	if (HasAuthority())
	{
		const int32 NumCrates = 2;
		Crates.SetNum(NumCrates);
		for (int32 i = 0; i < NumCrates; ++i)
		{
			SpawnCrate(i);
		}
	}
}

void AVectraVault::SpawnCrate(int32 Index)
{
	UWorld* World = GetWorld();
	if (!World || !Crates.IsValidIndex(Index))
	{
		return;
	}

	// Mk1: one military + one vault crate. Mk2: two vault crates. Mk3: a vault crate and a cargo-grade crate
	EVectraContainerType Type = EVectraContainerType::EliteCrate;
	FName Table = NAME_None;
	if (ChipTier <= 1 && Index == 0)
	{
		Type = EVectraContainerType::MilitaryCrate;
	}
	else if (ChipTier >= 3 && Index == 1)
	{
		Table = TEXT("cargo");
	}

	using namespace VaultSize;
	const FVector Local(-Inner * 0.25f, (Index == 0 ? -1.f : 1.f) * Inner * 0.25f, 10.f + 32.f);
	const FTransform Transform(GetActorRotation(), GetActorTransform().TransformPosition(Local));

	AVectraLootContainer* Crate = World->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Crate)
	{
		return;
	}

	Crate->ContainerType = Type;
	Crate->LootTableId = Table;
	Crate->FinishSpawning(Transform);
	Crate->OnDestroyed.AddDynamic(this, &AVectraVault::OnCrateDestroyed);
	Crates[Index] = Crate;
}

void AVectraVault::OnCrateDestroyed(AActor* DestroyedActor)
{
	if (!GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	const int32 Index = Crates.IndexOfByPredicate([DestroyedActor](const TObjectPtr<AVectraLootContainer>& Crate)
	{
		return Crate.Get() == DestroyedActor;
	});
	if (Index == INDEX_NONE)
	{
		return;
	}
	Crates[Index] = nullptr;

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Index]()
	{
		SpawnCrate(Index);
	}), UVectraRespawnSettings::Get().Jitter(FMath::Max(UVectraRespawnSettings::Get().VaultCrateMinutes, 0.f) * 60.f), false);
}

FName AVectraVault::GetChipItem() const
{
	switch (ChipTier)
	{
	case 3:  return TEXT("chip_mk3");
	case 2:  return TEXT("chip_mk2");
	default: return TEXT("chip_mk1");
	}
}

bool AVectraVault::IsInside(const AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Actor->GetActorLocation());
	const float Half = VaultSize::Inner * 0.5f;
	return FMath::Abs(Local.X) < Half && FMath::Abs(Local.Y) < Half && Local.Z > -50.f && Local.Z < VaultSize::Height + 50.f;
}

FText AVectraVault::GetInteractPrompt() const
{
	if (bOpen)
	{
		return FText::FromString(FString::Printf(TEXT("%s: open"), *VaultName));
	}

	return FText::FromString(FString::Printf(TEXT("[E] Insert %s"), *VectraItems::GetDisplayName(GetChipItem()).ToString()));
}

void AVectraVault::OnInteract(AShooterCharacter* User)
{
	if (!HasAuthority() || !User || bOpen)
	{
		return;
	}

	// never trap anyone: the door always opens from inside
	if (IsInside(User))
	{
		SetOpen(true);
		return;
	}

	UVectraInventoryComponent* Inventory = User->GetInventory();
	const FName Chip = GetChipItem();
	if (!Inventory || Inventory->CountItem(Chip) <= 0)
	{
		User->ClientNotice(FString::Printf(TEXT("Needs an %s"), *VectraItems::GetDisplayName(Chip).ToString()));
		VectraSound::Broadcast(this, TEXT("Lock_Denied"), User->GetActorLocation());
		return;
	}

	VectraSound::Broadcast(this, TEXT("Vault_Chip_Accept"), User->GetActorLocation());
	Inventory->RemoveItem(Chip, 1);
	SetOpen(true);
}

void AVectraVault::SetOpen(bool bNewOpen)
{
	if (bOpen != bNewOpen)
	{
		VectraSound::Broadcast(this, bNewOpen ? TEXT("Vault_Door_Open") : TEXT("Vault_Door_Close"), GetActorLocation());
	}
	bOpen = bNewOpen;
	UpdateDoor();
	ForceNetUpdate();

	if (bOpen)
	{
		GetWorldTimerManager().SetTimer(CloseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			SetOpen(false);
		}), FMath::Max(OpenSeconds, 5.f), false);
	}
}

void AVectraVault::OnRep_Open()
{
	UpdateDoor();
}
