// Vectra - an item stack lying in the world (dropped by a player)

#include "Inventory/VectraWorldItem.h"
#include "Audio/VectraSound.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "ShooterCharacter.h"

AVectraWorldItem::AVectraWorldItem()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	SetNetUpdateFrequency(10.f);
	SetMinNetUpdateFrequency(2.f);

	// small physics box until we have item meshes
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetRelativeScale3D(FVector(0.25f));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetSimulatePhysics(true);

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
}

void AVectraWorldItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraWorldItem, Stack);
}

void AVectraWorldItem::BeginPlay()
{
	Super::BeginPlay();

	// physics runs on the server; clients just follow the replicated movement
	if (!HasAuthority())
	{
		Mesh->SetSimulatePhysics(false);
	}
	else if (Lifetime > 0.f)
	{
		SetLifeSpan(Lifetime);
	}

	ApplyLook();
}

void AVectraWorldItem::SetStack(const FVectraItemStack& NewStack)
{
	if (!HasAuthority())
	{
		return;
	}

	Stack = NewStack;
	ApplyLook();
}

void AVectraWorldItem::OnRep_Stack()
{
	ApplyLook();
}

void AVectraWorldItem::ApplyLook()
{
	if (!MeshMaterial)
	{
		if (UMaterialInterface* Base = Mesh->GetMaterial(0))
		{
			MeshMaterial = UMaterialInstanceDynamic::Create(Base, this);
			Mesh->SetMaterial(0, MeshMaterial);
		}
	}

	if (MeshMaterial)
	{
		MeshMaterial->SetVectorParameterValue(TEXT("Color"), VectraItems::GetColor(Stack.ItemId));
	}
}

FText AVectraWorldItem::GetInteractPrompt() const
{
	return FText::FromString(FString::Printf(TEXT("[E] Pick up %s x%d"), *VectraItems::GetDisplayName(Stack.ItemId).ToString(), Stack.Quantity));
}

void AVectraWorldItem::OnInteract(AShooterCharacter* User)
{
	if (!HasAuthority() || !User || !User->GetInventory() || Stack.IsEmpty())
	{
		return;
	}

	const int32 Leftover = User->GetInventory()->AddItem(Stack.ItemId, Stack.Quantity);
	if (Leftover < Stack.Quantity)
	{
		VectraSound::Broadcast(this, TEXT("Item_Pickup"), GetActorLocation());
	}

	if (Leftover <= 0)
	{
		Destroy();
	}
	else
	{
		Stack.Quantity = Leftover;
	}
}
