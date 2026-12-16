// Vectra - trees, ore nodes and hemp you gather resources from

#include "Gathering/VectraResourceNode.h"
#include "Audio/VectraSound.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"

static UStaticMesh* GCylinder = nullptr;
static UStaticMesh* GCone = nullptr;
static UStaticMesh* GSphere = nullptr;

AVectraResourceNode::AVectraResourceNode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	bReplicates = true;
	SetNetUpdateFrequency(2.f);
	SetMinNetUpdateFrequency(0.5f);
	SetNetCullDistanceSquared(FMath::Square(30000.f));   // only players within 300 m hear about it

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetCanEverAffectNavigation(false);
	Body->SetCachedMaxDrawDistance(40000.f);

	Top = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Top"));
	Top->SetupAttachment(RootComponent);
	Top->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Top->SetCanEverAffectNavigation(false);
	Top->SetCachedMaxDrawDistance(40000.f);

	Spot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakSpot"));
	Spot->SetupAttachment(RootComponent);
	Spot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spot->SetCastShadow(false);
	Spot->SetVisibility(false);
	Spot->SetCachedMaxDrawDistance(6000.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sph(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	GCylinder = Cyl.Object;
	GCone = Cone.Object;
	GSphere = Sph.Object;

	if (Mat.Succeeded())
	{
		Body->SetMaterial(0, Mat.Object);
		Top->SetMaterial(0, Mat.Object);
		Spot->SetMaterial(0, Mat.Object);
	}
	Spot->SetStaticMesh(GSphere);
}

void AVectraResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AVectraResourceNode, NodeType, COND_InitialOnly);
	DOREPLIFETIME(AVectraResourceNode, Remaining);
	DOREPLIFETIME(AVectraResourceNode, WeakSpot);
}

void AVectraResourceNode::InitNode(EVectraNodeType InType)
{
	NodeType = InType;
	StartAmount = VectraGather::GetPrimaryAmount(InType);
	Remaining = StartAmount;
}

void AVectraResourceNode::BeginPlay()
{
	Super::BeginPlay();
	BuildVisuals();
	UpdateWeakSpotVisual();
}

void AVectraResourceNode::BuildVisuals()
{
	// size variation from the position, so every machine agrees without replicating it
	const FVector L = GetActorLocation();
	const uint32 Hash = GetTypeHash(FIntVector(FMath::FloorToInt(L.X), FMath::FloorToInt(L.Y), 7));
	SizeScale = 0.8f + 0.45f * ((Hash % 1000) / 1000.f);
	const float S = SizeScale;

	auto Set = [](UStaticMeshComponent* C, UStaticMesh* Mesh, const FVector& Loc, const FVector& Scale)
	{
		C->SetStaticMesh(Mesh);
		C->SetRelativeLocation(Loc);
		C->SetRelativeScale3D(Scale);
		C->SetVisibility(Mesh != nullptr);
	};

	FLinearColor BodyColor(0.32f, 0.20f, 0.10f);
	FLinearColor TopColor(0.15f, 0.45f, 0.12f);

	switch (NodeType)
	{
	case EVectraNodeType::Tree:
		Set(Body, GCylinder, FVector(0, 0, 300 * S), FVector(0.5f, 0.5f, 6.f) * S);
		Set(Top, GSphere, FVector(0, 0, 680 * S), FVector(4.8f, 4.8f, 3.2f) * S);
		break;

	case EVectraNodeType::PineTree:
		Set(Body, GCylinder, FVector(0, 0, 250 * S), FVector(0.42f, 0.42f, 5.f) * S);
		Set(Top, GCone, FVector(0, 0, 620 * S), FVector(3.6f, 3.6f, 7.5f) * S);
		TopColor = FLinearColor(0.08f, 0.26f, 0.12f);
		break;

	case EVectraNodeType::DeadTree:
		Set(Body, GCylinder, FVector(0, 0, 220 * S), FVector(0.38f, 0.38f, 4.4f) * S);
		Set(Top, GCone, FVector(0, 0, 470 * S), FVector(0.5f, 0.5f, 1.2f) * S);
		BodyColor = FLinearColor(0.25f, 0.21f, 0.17f);
		TopColor = BodyColor;
		break;

	case EVectraNodeType::Cactus:
		Set(Body, GCylinder, FVector(0, 0, 130 * S), FVector(0.6f, 0.6f, 2.6f) * S);
		Set(Top, GSphere, FVector(0, 0, 260 * S), FVector(0.6f, 0.6f, 0.6f) * S);
		BodyColor = FLinearColor(0.20f, 0.42f, 0.18f);
		TopColor = BodyColor;
		break;

	case EVectraNodeType::StoneOre:
	case EVectraNodeType::MetalOre:
	case EVectraNodeType::SulfurOre:
		Set(Body, GSphere, FVector(0, 0, 45 * S), FVector(2.6f, 2.2f, 1.7f) * S);
		Set(Top, GSphere, FVector(25 * S, -15 * S, 95 * S), FVector(1.3f, 1.1f, 0.9f) * S);
		BodyColor = FLinearColor(0.42f, 0.42f, 0.40f);
		TopColor = (NodeType == EVectraNodeType::MetalOre) ? FLinearColor(0.55f, 0.30f, 0.15f)
			: (NodeType == EVectraNodeType::SulfurOre) ? FLinearColor(0.85f, 0.75f, 0.15f)
			: FLinearColor(0.50f, 0.50f, 0.48f);
		if (NodeType != EVectraNodeType::StoneOre)
		{
			BodyColor = FMath::Lerp(BodyColor, TopColor, 0.35f);
		}
		break;

	case EVectraNodeType::BerryBush:
		Set(Body, GSphere, FVector(0, 0, 45), FVector(1.1f, 1.1f, 0.9f));
		Set(Top, GSphere, FVector(12, -8, 80), FVector(0.45f, 0.45f, 0.35f));
		BodyColor = FLinearColor(0.10f, 0.32f, 0.10f);
		TopColor = FLinearColor(0.55f, 0.08f, 0.25f);   // berries
		Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		break;

	case EVectraNodeType::Hemp:
		Set(Body, GCylinder, FVector(0, 0, 55), FVector(0.25f, 0.25f, 1.1f));
		Set(Top, GSphere, FVector(0, 0, 115), FVector(0.7f, 0.7f, 0.5f));
		BodyColor = FLinearColor(0.30f, 0.50f, 0.15f);
		TopColor = FLinearColor(0.35f, 0.65f, 0.20f);
		// walk through it, but the interact trace still finds it
		Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		break;

	default:
		break;
	}

	if (NodeType == EVectraNodeType::Cactus || VectraGather::IsOre(NodeType))
	{
		Top->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	}

	auto Tint = [this](UStaticMeshComponent* C, UMaterialInstanceDynamic*& MID, const FLinearColor& Color)
	{
		if (!MID)
		{
			if (UMaterialInterface* Base = C->GetMaterial(0))
			{
				MID = UMaterialInstanceDynamic::Create(Base, this);
				C->SetMaterial(0, MID);
			}
		}
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};

	Tint(Body, BodyMaterial, BodyColor);
	Tint(Top, TopMaterial, TopColor);
	Tint(Spot, SpotMaterial, FLinearColor(3.f, 0.35f, 0.1f));   // bright orange marker

	Spot->SetRelativeScale3D(FVector(0.35f));
}

// ---------------------------------------------------------------- weak spot

int32 AVectraResourceNode::GetWeakSpotCount() const
{
	return (VectraGather::IsTree(NodeType) || VectraGather::IsOre(NodeType)) ? 6 : 0;
}

FVector AVectraResourceNode::GetWeakSpotLocation(uint8 Index) const
{
	const float S = SizeScale;
	const float Angle = Index * (2.f * PI / 6.f) + 0.4f;

	if (VectraGather::IsTree(NodeType))
	{
		const float Radius = (NodeType == EVectraNodeType::Cactus ? 32.f : NodeType == EVectraNodeType::Tree ? 27.f : 22.f) * S;
		const float Z = (110.f + 15.f * (Index % 3)) * (NodeType == EVectraNodeType::Cactus ? 0.9f : 1.f);
		return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Z);
	}

	// on the surface of the ore lump
	const FVector Half(130.f * S, 110.f * S, 85.f * S);
	const float Up = 0.35f + 0.15f * (Index % 2);
	FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), Up);
	Dir.Normalize();
	return FVector(Dir.X * Half.X, Dir.Y * Half.Y, 45.f * S + Dir.Z * Half.Z);
}

void AVectraResourceNode::OnRep_WeakSpot()
{
	UpdateWeakSpotVisual();
}

void AVectraResourceNode::UpdateWeakSpotVisual()
{
	if (WeakSpot == 255 || GetWeakSpotCount() == 0)
	{
		Spot->SetVisibility(false);
		return;
	}

	Spot->SetRelativeLocation(GetWeakSpotLocation(WeakSpot));
	Spot->SetVisibility(true);
}

// ---------------------------------------------------------------- gathering

void AVectraResourceNode::GiveTo(AShooterCharacter* User, FName Item, int32 Amount)
{
	if (!User || Item.IsNone() || Amount <= 0 || !User->GetInventory())
	{
		return;
	}

	const int32 Leftover = User->GetInventory()->AddItem(Item, Amount);
	if (Amount - Leftover > 0)
	{
		User->ClientGatherFeedback(Item, Amount - Leftover);
	}
	else
	{
		User->ClientGatherFeedback(NAME_None, 0);   // "inventory full"
	}
}

int32 AVectraResourceNode::Gather(AShooterCharacter* User, const FVectraToolStats& Tool, const FVector& HitPoint)
{
	if (!HasAuthority() || Remaining <= 0 || VectraGather::IsPickable(NodeType))
	{
		return 0;
	}

	const float Rate = (VectraGather::IsTree(NodeType) ? Tool.WoodPerHit : Tool.OrePerHit) * VectraGather::GatherRateMultiplier;
	if (Rate <= 0.f)
	{
		return 0;
	}

	// weak spot: double, then it moves
	bool bOnSpot = false;
	if (WeakSpot != 255)
	{
		const FVector SpotWorld = GetActorTransform().TransformPosition(GetWeakSpotLocation(WeakSpot));
		bOnSpot = FVector::Dist(SpotWorld, HitPoint) < VectraGather::WeakSpotRadius;
	}

	int32 Amount = FMath::Max(1, FMath::RoundToInt(Rate * (bOnSpot ? VectraGather::WeakSpotBonus : 1.f)));
	Amount = FMath::Min(Amount, Remaining);
	Remaining -= Amount;

	GiveTo(User, VectraGather::GetPrimaryItem(NodeType), Amount);

	// chop / clang for everyone nearby (a weak-spot hit rings brighter); the last hit fells the tree or breaks the rock
	{
		const bool bWood = VectraGather::IsTree(NodeType) && NodeType != EVectraNodeType::Cactus;
		const TCHAR* Group = NodeType == EVectraNodeType::Cactus ? TEXT("Gather_Cactus") : (bWood ? TEXT("Gather_Tree") : TEXT("Gather_Ore"));
		const TCHAR* What = Remaining <= 0 ? (bWood ? TEXT("Fall") : TEXT("Break")) : (bOnSpot ? TEXT("WeakSpot") : TEXT("Hit"));
		VectraSound::Broadcast(this, VectraSound::Make(Group, What), HitPoint);
	}

	const float Ratio = VectraGather::GetSecondaryRatio(NodeType);
	if (Ratio > 0.f)
	{
		GiveTo(User, VectraGather::GetSecondaryItem(NodeType), FMath::Max(1, FMath::RoundToInt(Amount * Ratio)));
	}

	if (Remaining <= 0)
	{
		Destroy();
		return Amount;
	}

	if (WeakSpot == 255 || bOnSpot)
	{
		const int32 Count = GetWeakSpotCount();
		if (Count > 1)
		{
			uint8 Next = static_cast<uint8>(FMath::RandRange(0, Count - 1));
			if (Next == WeakSpot)
			{
				Next = static_cast<uint8>((Next + 1) % Count);
			}
			WeakSpot = Next;
			UpdateWeakSpotVisual();
		}
	}

	MulticastHitShake();
	ForceNetUpdate();
	return Amount;
}

void AVectraResourceNode::MulticastHitShake_Implementation()
{
	ShakeTime = 0.25f;
	SetActorTickEnabled(true);
}

void AVectraResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ShakeTime -= DeltaSeconds;
	const float Wobble = ShakeTime > 0.f ? FMath::Sin(ShakeTime * 60.f) * ShakeTime * 6.f : 0.f;
	Top->SetRelativeRotation(FRotator(Wobble, 0.f, Wobble * 0.5f));

	if (ShakeTime <= 0.f)
	{
		SetActorTickEnabled(false);
	}
}

// ---------------------------------------------------------------- hemp

FText AVectraResourceNode::GetInteractPrompt() const
{
	if (VectraGather::IsPickable(NodeType))
	{
		return FText::FromString(FString::Printf(TEXT("[E] Pick %s"), *VectraGather::GetNodeName(NodeType).ToString()));
	}
	return FText::GetEmpty();
}

void AVectraResourceNode::OnInteract(AShooterCharacter* User)
{
	if (!VectraGather::IsPickable(NodeType) || Remaining <= 0 || !HasAuthority())
	{
		return;
	}

	VectraSound::Broadcast(this, TEXT("Gather_Pick"), GetActorLocation());
	GiveTo(User, VectraGather::GetPrimaryItem(NodeType), Remaining);
	Remaining = 0;
	Destroy();
}
