// Vectra - one placed building piece (foundation, wall, floor, door...)

#include "Building/VectraBuildingPiece.h"
#include "Building/VectraCollisionBoxes.h"
#include "Crafting/VectraDeployable.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "ShooterCharacter.h"
#include "ShooterProjectile.h"

AVectraBuildingPiece::AVectraBuildingPiece()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Shape = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Shape"));
	Shape->SetupAttachment(RootComponent);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // the box colliders below do the blocking
	Shape->SetCanEverAffectNavigation(false);

	DoorHinge = CreateDefaultSubobject<USceneComponent>(TEXT("DoorHinge"));
	DoorHinge->SetupAttachment(RootComponent);
	DoorHinge->SetRelativeLocation(FVector(-53.f, 0.f, 0.f));

	DoorPanel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorPanel"));
	DoorPanel->SetupAttachment(DoorHinge);
	DoorPanel->SetRelativeLocation(FVector(53.f, 0.f, 108.f));
	DoorPanel->SetRelativeScale3D(FVector(1.06f, 0.08f, 2.16f));
	DoorPanel->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	DoorPanel->SetCanEverAffectNavigation(false);
	DoorPanel->SetVisibility(false);
	DoorPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		Shape->SetStaticMesh(CubeMesh.Object);
		DoorPanel->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMat.Succeeded())
	{
		Shape->SetMaterial(0, ShapeMat.Object);
		DoorPanel->SetMaterial(0, ShapeMat.Object);
	}
}

void AVectraBuildingPiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraBuildingPiece, PieceType);
	DOREPLIFETIME(AVectraBuildingPiece, Grade);
	DOREPLIFETIME(AVectraBuildingPiece, BuildingId);
	DOREPLIFETIME(AVectraBuildingPiece, GridOrigin);
	DOREPLIFETIME(AVectraBuildingPiece, GridYaw);
	DOREPLIFETIME(AVectraBuildingPiece, GridKey);
	DOREPLIFETIME(AVectraBuildingPiece, GridRotation);
	DOREPLIFETIME(AVectraBuildingPiece, Health);
	DOREPLIFETIME(AVectraBuildingPiece, PlacedBy);
	DOREPLIFETIME(AVectraBuildingPiece, bDoorOpen);
	DOREPLIFETIME(AVectraBuildingPiece, AuthorizedPlayers);
}

void AVectraBuildingPiece::InitFromPlacement(const FVectraBuildPlacement& Placement, const FString& PlayerId)
{
	PieceType = Placement.Type;
	BuildingId = Placement.BuildingId;
	GridOrigin = Placement.Origin;
	GridYaw = Placement.Yaw;
	GridKey = Placement.Key;
	GridRotation = Placement.Rotation;
	PlacedBy = PlayerId;
	Grade = EVectraBuildGrade::Twig;
	Health = GetMaxHealth();

	if (PieceType == EVectraPieceType::ToolCupboard)
	{
		AuthorizedPlayers.AddUnique(PlayerId);
	}
}

FVectraBuildPlacement AVectraBuildingPiece::GetPlacement() const
{
	FVectraBuildPlacement P;
	P.Type = PieceType;
	P.BuildingId = BuildingId;
	P.Origin = GridOrigin;
	P.Yaw = GridYaw;
	P.Key = GridKey;
	P.Rotation = GridRotation;
	return P;
}

void AVectraBuildingPiece::BeginPlay()
{
	Super::BeginPlay();

	RebuildVisuals();

	if (UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>())
	{
		Subsystem->RegisterPiece(this);
	}
}

void AVectraBuildingPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>())
	{
		Subsystem->UnregisterPiece(this);

		// something holding other pieces up may be gone: check what's still standing
		if (HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
		{
			Subsystem->RequestStabilityCheck(BuildingId);
			VectraDeploy::RequestSupportChecksNear(GetWorld(), GetActorLocation(), 500.f);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AVectraBuildingPiece::BuildShape(UInstancedStaticMeshComponent* Target, EVectraPieceType Type)
{
	if (!Target)
	{
		return;
	}

	Target->ClearInstances();

	// the engine cube is 100 cm with its pivot in the middle
	auto Box = [Target](const FVector& Centre, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator)
	{
		Target->AddInstance(FTransform(Rot, Centre, Size / 100.f));
	};

	const float T = VectraBuild::WallThickness;

	switch (Type)
	{
	case EVectraPieceType::Foundation:
		Box(FVector(0.f, 0.f, -VectraBuild::FoundationDepth * 0.5f), FVector(300.f, 300.f, VectraBuild::FoundationDepth));
		break;

	case EVectraPieceType::Floor:
		Box(FVector(0.f, 0.f, -10.f), FVector(300.f, 300.f, 20.f));
		break;

	case EVectraPieceType::Wall:
		Box(FVector(0.f, 0.f, 150.f), FVector(300.f, T, 300.f));
		break;

	case EVectraPieceType::Doorway:
		// a 110 x 220 opening in the middle
		Box(FVector(-102.5f, 0.f, 150.f), FVector(95.f, T, 300.f));
		Box(FVector(102.5f, 0.f, 150.f), FVector(95.f, T, 300.f));
		Box(FVector(0.f, 0.f, 260.f), FVector(110.f, T, 80.f));
		break;

	case EVectraPieceType::Window:
		// a 100 x 100 opening at chest height
		Box(FVector(-100.f, 0.f, 150.f), FVector(100.f, T, 300.f));
		Box(FVector(100.f, 0.f, 150.f), FVector(100.f, T, 300.f));
		Box(FVector(0.f, 0.f, 55.f), FVector(100.f, T, 110.f));
		Box(FVector(0.f, 0.f, 255.f), FVector(100.f, T, 90.f));
		break;

	case EVectraPieceType::Stairs:
		// 8 steps of 37.5 cm climbing along +X to the next level
		for (int32 i = 0; i < 8; ++i)
		{
			const float Rise = (i + 1) * 37.5f;
			Box(FVector(-150.f + (i + 0.5f) * 37.5f, 0.f, Rise * 0.5f), FVector(37.5f, 280.f, Rise));
		}
		break;

	case EVectraPieceType::Door:
		Box(FVector(0.f, 0.f, 108.f), FVector(106.f, 8.f, 216.f));
		break;

	case EVectraPieceType::ToolCupboard:
		Box(FVector(0.f, 0.f, 90.f), FVector(60.f, 60.f, 180.f));
		break;

	case EVectraPieceType::HalfWall:
		Box(FVector(0.f, 0.f, 75.f), FVector(300.f, T, 150.f));
		break;

	case EVectraPieceType::LowWall:
		// chest-high cover you can shoot over
		Box(FVector(0.f, 0.f, 50.f), FVector(300.f, T, 100.f));
		break;

	case EVectraPieceType::WallFrame:
		// two posts and a beam: a 240 x 270 opening (for garage doors later)
		Box(FVector(-135.f, 0.f, 150.f), FVector(30.f, T, 300.f));
		Box(FVector(135.f, 0.f, 150.f), FVector(30.f, T, 300.f));
		Box(FVector(0.f, 0.f, 285.f), FVector(240.f, T, 30.f));
		break;

	case EVectraPieceType::FloorFrame:
		// a floor with a 100 x 100 hole in the middle (for hatches and drop holes)
		Box(FVector(0.f, -100.f, -10.f), FVector(300.f, 100.f, 20.f));
		Box(FVector(0.f, 100.f, -10.f), FVector(300.f, 100.f, 20.f));
		Box(FVector(-100.f, 0.f, -10.f), FVector(100.f, 100.f, 20.f));
		Box(FVector(100.f, 0.f, -10.f), FVector(100.f, 100.f, 20.f));
		break;

	case EVectraPieceType::Roof:
	{
		// a plate rising 1.5 m across the cell (27 degrees, walkable)
		const float Rise = 150.f;
		const float Length = FMath::Sqrt(300.f * 300.f + Rise * Rise);
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Rise, 300.f));
		Box(FVector(0.f, 0.f, Rise * 0.5f), FVector(Length, 300.f, 20.f), FRotator(Pitch, 0.f, 0.f));
		break;
	}

	default:
		break;
	}
}

void AVectraBuildingPiece::RebuildVisuals()
{
	if (PieceType == EVectraPieceType::Door)
	{
		// doors use the hinged panel instead of the instanced shape
		Shape->ClearInstances();
		DoorPanel->SetVisibility(true);
		DoorPanel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		ApplyDoorState();
	}
	else
	{
		BuildShape(Shape, PieceType);
	}

	VectraCollision::SyncBoxes(this, Shape, CollisionBoxes, TEXT("BlockAllDynamic"));

	const FLinearColor Color = (PieceType == EVectraPieceType::Door) ? FLinearColor(0.35f, 0.22f, 0.10f)
		: (PieceType == EVectraPieceType::ToolCupboard) ? FLinearColor(0.55f, 0.15f, 0.12f)
		: VectraBuild::GetGradeColor(Grade);

	if (!ShapeMaterial)
	{
		if (UMaterialInterface* Base = Shape->GetMaterial(0))
		{
			ShapeMaterial = UMaterialInstanceDynamic::Create(Base, this);
			Shape->SetMaterial(0, ShapeMaterial);
		}
	}
	if (!DoorMaterial)
	{
		if (UMaterialInterface* Base = DoorPanel->GetMaterial(0))
		{
			DoorMaterial = UMaterialInstanceDynamic::Create(Base, this);
			DoorPanel->SetMaterial(0, DoorMaterial);
		}
	}

	if (ShapeMaterial)
	{
		ShapeMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
	if (DoorMaterial)
	{
		DoorMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void AVectraBuildingPiece::OnRep_Grade()
{
	RebuildVisuals();
}

void AVectraBuildingPiece::OnRep_DoorOpen()
{
	ApplyDoorState();
}

void AVectraBuildingPiece::ApplyDoorState()
{
	DoorHinge->SetRelativeRotation(FRotator(0.f, bDoorOpen ? 95.f : 0.f, 0.f));
}

void AVectraBuildingPiece::UpgradeTo(EVectraBuildGrade NewGrade)
{
	if (!HasAuthority())
	{
		return;
	}

	Grade = NewGrade;
	Health = GetMaxHealth();
	RebuildVisuals();
}

void AVectraBuildingPiece::SetAuthorized(const FString& PlayerId, bool bAuthorized)
{
	if (!HasAuthority())
	{
		return;
	}

	if (bAuthorized)
	{
		AuthorizedPlayers.AddUnique(PlayerId);
	}
	else
	{
		AuthorizedPlayers.Remove(PlayerId);
	}
}

FText AVectraBuildingPiece::GetInteractPrompt() const
{
	if (PieceType == EVectraPieceType::Door)
	{
		return FText::FromString(bDoorOpen ? TEXT("[E] Close Door") : TEXT("[E] Open Door"));
	}

	if (PieceType == EVectraPieceType::ToolCupboard)
	{
		return FText::FromString(FString::Printf(TEXT("[E] Tool Cupboard: authorize / clear yourself  (%d authorized)"), AuthorizedPlayers.Num()));
	}

	return FText::GetEmpty();
}

void AVectraBuildingPiece::OnInteract(AShooterCharacter* User)
{
	if (!HasAuthority() || !User)
	{
		return;
	}

	UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>();
	const FString PlayerId = UVectraBuildingSubsystem::GetPlayerId(User);

	if (PieceType == EVectraPieceType::Door)
	{
		// doors in a base with a tool cupboard only open for authorized players
		if (Subsystem && !Subsystem->CanUseDoor(this, PlayerId))
		{
			return;
		}

		bDoorOpen = !bDoorOpen;
		ApplyDoorState();
	}
	else if (PieceType == EVectraPieceType::ToolCupboard)
	{
		SetAuthorized(PlayerId, !IsAuthorized(PlayerId));
	}
}

float AVectraBuildingPiece::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	// bullets barely scratch anything better than twig; explosives are what raids are made of
	const AShooterProjectile* Projectile = Cast<AShooterProjectile>(DamageCauser);
	const bool bExplosive = Projectile && Projectile->IsExplosive();

	float Scale = 1.f;
	if (!bExplosive)
	{
		switch (Grade)
		{
		case EVectraBuildGrade::Twig:    Scale = 1.f;   break;
		case EVectraBuildGrade::Wood:    Scale = 0.2f;  break;
		case EVectraBuildGrade::Stone:   Scale = 0.02f; break;
		default:                         Scale = 0.f;   break;
		}
	}

	const float Applied = Damage * Scale;
	Health -= Applied;

	if (Health <= 0.f)
	{
		Destroy();
	}

	return Applied;
}
