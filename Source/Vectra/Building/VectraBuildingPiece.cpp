// Vectra - one placed building piece (foundation, wall, floor, door...)

#include "Building/VectraBuildingPiece.h"
#include "Combat/VectraCharge.h"
#include "Combat/VectraRaidTypes.h"
#include "Building/VectraCollisionBoxes.h"
#include "Crafting/VectraDeployable.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Inventory/VectraInventoryComponent.h"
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

	// 300 players and thousands of pieces: a piece only sends anything when it changes
	// (FlushNetDormancy wakes it), and only to players within 400 m
	NetDormancy = DORM_DormantAll;
	SetNetCullDistanceSquared(FMath::Square(40000.f));
	SetNetUpdateFrequency(2.f);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// tool cupboard upkeep storage (switched off for every other piece in InitFromPlacement)
	UpkeepInventory = CreateDefaultSubobject<UVectraInventoryComponent>(TEXT("UpkeepInventory"));
	UpkeepInventory->NumSlots = 24;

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
	DOREPLIFETIME(AVectraBuildingPiece, LockVisual);
	DOREPLIFETIME(AVectraBuildingPiece, DamageState);
	DOREPLIFETIME_CONDITION(AVectraBuildingPiece, RaidLog, COND_None);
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
	Grade = VectraBuild::GetStartGrade(PieceType);
	Health = GetMaxHealth();

	if (PieceType == EVectraPieceType::ToolCupboard)
	{
		AuthorizedPlayers.AddUnique(PlayerId);
	}
	else
	{
		// only the cupboard stores anything
		UpkeepInventory->NumSlots = 1;
		UpkeepInventory->SetIsReplicated(false);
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
	// size the cupboard storage before the component's own BeginPlay (inside Super::BeginPlay)
	UpkeepInventory->NumSlots = (PieceType == EVectraPieceType::ToolCupboard) ? 24 : 1;

	Super::BeginPlay();

	if (PieceType == EVectraPieceType::Foundation)
	{
		SkirtDepth = ComputeSkirtDepth(GetWorld(), GetActorTransform());
	}

	RebuildVisuals();
	OnRep_LockVisual();

	// the cupboard is dormant like every piece: wake it when its storage changes so clients see it
	if (HasAuthority() && PieceType == EVectraPieceType::ToolCupboard)
	{
		UpkeepInventory->OnInventoryChanged.AddWeakLambda(this, [this]() { FlushNetDormancy(); });
	}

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

			// a broken cupboard spills its upkeep resources
			if (PieceType == EVectraPieceType::ToolCupboard)
			{
				VectraDeploy::DropContents(this, UpkeepInventory, TEXT("Tool Cupboard"));
			}
			VectraDeploy::RequestSupportChecksNear(GetWorld(), GetActorLocation(), 500.f);
		}
	}

	Super::EndPlay(EndPlayReason);
}

float AVectraBuildingPiece::ComputeSkirtDepth(const UWorld* World, const FTransform& PieceTransform)
{
	if (!World)
	{
		return 0.f;
	}

	const float Bottom = float(PieceTransform.GetLocation().Z) - VectraBuild::FoundationDepth;
	const FVector Points[5] = { FVector(0, 0, 0), FVector(135, 135, 0), FVector(-135, 135, 0), FVector(135, -135, 0), FVector(-135, -135, 0) };

	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraFoundationSkirt), false);

	float Deepest = 0.f;
	for (const FVector& P : Points)
	{
		const FVector Top = PieceTransform.TransformPosition(P + FVector(0.f, 0.f, 50.f));
		const FVector End(Top.X, Top.Y, Bottom - VectraBuild::MaxSkirtDepth - 100.f);
		FHitResult Hit;
		const float GroundZ = World->LineTraceSingleByObjectType(Hit, Top, End, Objects, Params) ? float(Hit.ImpactPoint.Z) : float(End.Z);
		Deepest = FMath::Max(Deepest, Bottom - GroundZ);
	}

	// a little into the ground so there's no seam
	return Deepest > 5.f ? FMath::Min(Deepest + 30.f, VectraBuild::MaxSkirtDepth) : 0.f;
}

void AVectraBuildingPiece::BuildShape(UInstancedStaticMeshComponent* Target, EVectraPieceType Type, bool bOpen, float SkirtDepth)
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
		if (SkirtDepth > 0.f)
		{
			// slope support under the block, slightly narrower so it reads as a footing
			Box(FVector(0.f, 0.f, -VectraBuild::FoundationDepth - SkirtDepth * 0.5f), FVector(280.f, 280.f, SkirtDepth));
		}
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

	case EVectraPieceType::DoubleDoor:
		// two 120 x 270 leaves filling a wall frame; open = both swung 90 degrees on their outer hinges
		if (bOpen)
		{
			Box(FVector(-116.f, 60.f, 135.f), FVector(120.f, 8.f, 266.f), FRotator(0.f, 90.f, 0.f));
			Box(FVector(116.f, 60.f, 135.f), FVector(120.f, 8.f, 266.f), FRotator(0.f, 90.f, 0.f));
		}
		else
		{
			Box(FVector(-60.f, 0.f, 135.f), FVector(119.f, 8.f, 266.f));
			Box(FVector(60.f, 0.f, 135.f), FVector(119.f, 8.f, 266.f));
			Box(FVector(-60.f, 0.f, 135.f), FVector(100.f, 12.f, 10.f));     // cross braces
			Box(FVector(60.f, 0.f, 135.f), FVector(100.f, 12.f, 10.f));
		}
		break;

	case EVectraPieceType::GarageDoor:
		// a slatted shutter that rolls up into the beam
		if (bOpen)
		{
			Box(FVector(0.f, 0.f, 255.f), FVector(238.f, 26.f, 26.f));
		}
		else
		{
			Box(FVector(0.f, 0.f, 135.f), FVector(238.f, 8.f, 266.f));
			for (int32 i = 1; i < 6; ++i)
			{
				Box(FVector(0.f, 0.f, i * 45.f), FVector(238.f, 11.f, 3.f));
			}
		}
		break;

	case EVectraPieceType::WindowBars:
		// five uprights and three rails over the 100 x 100 window
		for (int32 i = -2; i <= 2; ++i)
		{
			Box(FVector(i * 20.f, 0.f, 160.f), FVector(4.f, 4.f, 100.f));
		}
		for (const float Z : { 115.f, 160.f, 205.f })
		{
			Box(FVector(0.f, 0.f, Z), FVector(100.f, 5.f, 4.f));
		}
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
	if (PieceType == EVectraPieceType::DoubleDoor || PieceType == EVectraPieceType::GarageDoor)
	{
		BuildShape(Shape, PieceType, bDoorOpen);
	}
	else if (PieceType == EVectraPieceType::Door)
	{
		// doors use the hinged panel instead of the instanced shape
		Shape->ClearInstances();
		DoorPanel->SetVisibility(true);
		DoorPanel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		ApplyDoorState();
	}
	else
	{
		BuildShape(Shape, PieceType, false, SkirtDepth);
	}

	VectraCollision::SyncBoxes(this, Shape, CollisionBoxes, TEXT("BlockAllDynamic"));

	FLinearColor Color = (PieceType == EVectraPieceType::ToolCupboard) ? FLinearColor(0.55f, 0.15f, 0.12f)
		: VectraBuild::GetGradeColor(Grade);

	// damage looks (placeholder until Astra's cracked/broken meshes): Fractured darker, Critical darker and scorched
	if (DamageState == 1)
	{
		Color = Color * 0.7f;
	}
	else if (DamageState >= 2)
	{
		Color = FLinearColor::LerpUsingHSV(Color * 0.45f, FLinearColor(0.25f, 0.08f, 0.03f), 0.35f);
	}
	Color.A = 1.f;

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

void AVectraBuildingPiece::OnRep_DamageState()
{
	RebuildVisuals();
	BP_OnDamageStateChanged(DamageState);
}

void AVectraBuildingPiece::UpdateDamageState()
{
	const uint8 NewState = VectraBuild::GetDamageState(Health, GetMaxHealth());
	if (NewState != DamageState)
	{
		DamageState = NewState;
		OnRep_DamageState();
		FlushNetDormancy();
	}
}

void AVectraBuildingPiece::AddRaidLogEntry(const FString& Entry)
{
	if (!HasAuthority() || PieceType != EVectraPieceType::ToolCupboard)
	{
		return;
	}

	RaidLog.Insert(Entry, 0);
	if (RaidLog.Num() > MaxRaidLog)
	{
		RaidLog.SetNum(MaxRaidLog);
	}
	FlushNetDormancy();
}

void AVectraBuildingPiece::OnRep_DoorOpen()
{
	ApplyDoorState();
}

void AVectraBuildingPiece::ApplyDoorState()
{
	if (PieceType == EVectraPieceType::DoubleDoor || PieceType == EVectraPieceType::GarageDoor)
	{
		// these change shape (leaves swing out, the shutter rolls up)
		if (HasActorBegunPlay())
		{
			BuildShape(Shape, PieceType, bDoorOpen);
			VectraCollision::SyncBoxes(this, Shape, CollisionBoxes, TEXT("BlockAllDynamic"));
		}
		return;
	}
	DoorHinge->SetRelativeRotation(FRotator(0.f, bDoorOpen ? 95.f : 0.f, 0.f));
}

void AVectraBuildingPiece::SetDoorOpen(bool bOpen)
{
	if (HasAuthority() && VectraBuild::IsDoorType(PieceType))
	{
		bDoorOpen = bOpen;
		ApplyDoorState();
		FlushNetDormancy();
	}
}

void AVectraBuildingPiece::OnRep_LockVisual()
{
	// double and garage doors: the lock sits on the middle of the opening
	if (PieceType == EVectraPieceType::DoubleDoor || PieceType == EVectraPieceType::GarageDoor)
	{
		VectraLocks::UpdateLockMesh(this, RootComponent, LockMesh, FVector(0.f, 0.f, PieceType == EVectraPieceType::GarageDoor ? 60.f : 120.f), LockVisual);
		return;
	}

	// the lock sits on the door panel, by the handle, on both faces
	if (PieceType == EVectraPieceType::Door)
	{
		VectraLocks::UpdateLockMesh(this, DoorPanel, LockMesh, FVector(0.38f, 0.f, -0.04f), LockVisual);
		if (LockMesh && LockVisual != 0)
		{
			// the door panel is a scaled cube: divide it out so the lock is 10 x 14 x 10-18 cm and pokes through both faces
			const FVector Panel = DoorPanel->GetRelativeScale3D();
			LockMesh->SetRelativeScale3D(FVector(0.10f / Panel.X, 0.14f / Panel.Y, (LockVisual == 1 ? 0.10f : 0.18f) / Panel.Z));
		}
	}
}

void AVectraBuildingPiece::OnLockChanged()
{
	LockVisual = VectraLocks::GetVisual(Lock);
	OnRep_LockVisual();
	FlushNetDormancy();
}

bool AVectraBuildingPiece::CanAttachLock(const AShooterCharacter* User, FString& OutReason) const
{
	if (!VectraBuild::IsDoorType(PieceType))
	{
		OutReason = TEXT("Locks go on doors and boxes");
		return false;
	}

	const UVectraBuildingSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
	if (Subsystem && Subsystem->IsBuildingBlocked(GetActorLocation(), UVectraBuildingSubsystem::GetPlayerId(User)))
	{
		OutReason = TEXT("Building blocked: someone else's tool cupboard");
		return false;
	}
	return true;
}

void AVectraBuildingPiece::ApplyDecay(float Amount)
{
	if (!HasAuthority() || Health <= 0.f || Amount <= 0.f)
	{
		return;
	}

	Health -= Amount;
	FlushNetDormancy();
	if (Health <= 0.f)
	{
		Destroy();
	}
	else
	{
		UpdateDamageState();
	}
}

void AVectraBuildingPiece::SetHealthDirect(float NewHealth)
{
	if (HasAuthority())
	{
		Health = FMath::Clamp(NewHealth, 1.f, GetMaxHealth());
		UpdateDamageState();
		FlushNetDormancy();
	}
}

void AVectraBuildingPiece::ClearAuthorized()
{
	if (HasAuthority())
	{
		AuthorizedPlayers.Reset();
		FlushNetDormancy();
	}
}

void AVectraBuildingPiece::UpgradeTo(EVectraBuildGrade NewGrade)
{
	if (!HasAuthority())
	{
		return;
	}

	Grade = NewGrade;
	Health = GetMaxHealth();
	DamageState = 0;
	RebuildVisuals();
	FlushNetDormancy();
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
	FlushNetDormancy();
}

FText AVectraBuildingPiece::GetInteractPrompt() const
{
	if (VectraBuild::IsDoorType(PieceType))
	{
		FString DoorName = VectraBuild::GetPieceName(PieceType).ToString();
		if (PieceType == EVectraPieceType::Door)
		{
			DoorName = (Grade >= EVectraBuildGrade::Metal) ? VectraBuild::GetUpgradeLabel(PieceType, Grade) : FString(TEXT("Wooden Door"));
		}
		FString Text = FString::Printf(TEXT("[E] %s %s"), bDoorOpen ? TEXT("Close") : TEXT("Open"), *DoorName);
		switch (LockVisual)
		{
		case 1: Text += TEXT("  (key lock)  [L] lock menu"); break;
		case 2: Text += TEXT("  (code lock, open)  [L] lock menu"); break;
		case 3: Text += TEXT("  (code lock, locked)  [L] lock menu"); break;
		default: break;
		}
		return FText::FromString(Text);
	}

	if (PieceType == EVectraPieceType::ToolCupboard)
	{
		return FText::FromString(FString::Printf(TEXT("[E] Tool Cupboard: open (authorized) or authorize yourself  (%d on the list)"), AuthorizedPlayers.Num()));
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

	if (VectraBuild::IsDoorType(PieceType))
	{
		// Rust-style: an unlocked door opens for anyone, a locked one only for whoever the lock lets in
		if (!VectraLocks::CanPass(Lock, User))
		{
			if (Lock.Type == VectraLocks::Code)
			{
				User->ClientOpenLockPanel(this, false);
			}
			else
			{
				User->ClientNotice(TEXT("Locked: you need the key"));
			}
			return;
		}

		SetDoorOpen(!bDoorOpen);
	}
	else if (PieceType == EVectraPieceType::ToolCupboard)
	{
		// on the list (or a teammate is): open the upkeep storage. Otherwise put yourself on the list
		if (Subsystem && Subsystem->IsAuthorizedOnCupboard(this, PlayerId))
		{
			User->StartLooting(this);
		}
		else
		{
			SetAuthorized(PlayerId, true);
			User->ClientNotice(TEXT("Authorized on the tool cupboard"));
		}
	}
}

float AVectraBuildingPiece::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	// bullets barely scratch anything better than twig; explosives are what raids are made of
	const bool bExplosive = VectraDamage::IsExplosive(DamageCauser);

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
	FlushNetDormancy();

	// raid feedback: damage look, the cupboard's Core Registry log, Resonance alarms
	if (Applied > 0.f)
	{
		VectraRaid::OnPieceDamaged(this, Applied, EventInstigator, DamageCauser, Health <= 0.f);
	}

	if (Health <= 0.f)
	{
		Destroy();
	}
	else
	{
		UpdateDamageState();
	}

	return Applied;
}
