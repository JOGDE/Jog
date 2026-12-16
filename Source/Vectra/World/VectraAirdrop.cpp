// Vectra - airdrops: a thrown Airdrop Signal calls a retro dropship that drops a red-tier crate on the spot

#include "World/VectraAirdrop.h"
#include "Audio/VectraSound.h"
#include "World/VectraPOIMarker.h"
#include "Building/VectraBuildingPiece.h"
#include "Inventory/VectraLootContainer.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace VectraAirdropArt
{
	static const FLinearColor SignalPink(1.f, 0.25f, 0.6f);
	static constexpr float CrateHalfHeight = 45.f;   // AirdropCrate placeholder box (see ShooterGameMode ContainerHalfHeight)

	static void Tint(UPrimitiveComponent* Component, const FLinearColor& Color)
	{
		if (UMaterialInstanceDynamic* MID = Component ? Component->CreateAndSetMaterialInstanceDynamic(0) : nullptr)
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Airdrop Signal (the thrown one)
// ---------------------------------------------------------------------------------------------

const FName AVectraDropSignal::ItemId(TEXT("drop_signal"));

AVectraDropSignal::AVectraDropSignal()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetCullDistanceSquared(FMath::Square(60000.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	RootComponent = Collision;
	Collision->InitSphereRadius(8.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.16f));

	SmokeColumn = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SmokeColumn"));
	SmokeColumn->SetupAttachment(Collision);
	SmokeColumn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SmokeColumn->SetUsingAbsoluteRotation(true);
	SmokeColumn->SetRelativeLocation(FVector(0.f, 0.f, 2000.f));
	SmokeColumn->SetRelativeScale3D(FVector(0.4f, 0.4f, 40.f));   // 40 m tall
	SmokeColumn->SetVisibility(false);
	SmokeColumn->SetCastShadow(false);

	Collision->SetMobility(EComponentMobility::Movable);
	Mesh->SetMobility(EComponentMobility::Movable);
	SmokeColumn->SetMobility(EComponentMobility::Movable);

	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}
	if (CylinderMesh.Succeeded())
	{
		SmokeColumn->SetStaticMesh(CylinderMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
		SmokeColumn->SetMaterial(0, ShapeMaterial.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->InitialSpeed = 0.f;          // the thrower sets Velocity
	Movement->MaxSpeed = 6000.f;
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.25f;
	Movement->Friction = 0.6f;
	Movement->BounceVelocityStopSimulatingThreshold = 60.f;
	Movement->ProjectileGravityScale = 1.f;
}

void AVectraDropSignal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraDropSignal, bLanded);
}

void AVectraDropSignal::BeginPlay()
{
	Super::BeginPlay();

	VectraAirdropArt::Tint(Mesh, VectraAirdropArt::SignalPink);
	VectraAirdropArt::Tint(SmokeColumn, VectraAirdropArt::SignalPink);

	if (HasAuthority())
	{
		Movement->OnProjectileStop.AddDynamic(this, &AVectraDropSignal::OnStopped);

		// fell off the world or got stuck bouncing: call it in wherever it is after a while
		GetWorldTimerManager().SetTimer(SafetyTimer, this, &AVectraDropSignal::Land, 10.f, false);
	}
}

void AVectraDropSignal::ServerThrow(AShooterCharacter* Character)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	UVectraInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (!World || !Inventory || Character->IsDead() || Character->IsDowned())
	{
		return;
	}

	const int32 Slot = Character->GetSelectedHotbarSlot();
	if (!Inventory->IsValidSlot(Slot) || Inventory->GetSlot(Slot).ItemId != ItemId)
	{
		return;
	}

	const FVector Aim = Character->GetBaseAimRotation().Vector();
	const FVector Start = Character->GetPawnViewLocation() + Aim * 50.f;
	const FTransform Transform(FRotator::ZeroRotator, Start);

	AVectraDropSignal* Signal = World->SpawnActorDeferred<AVectraDropSignal>(AVectraDropSignal::StaticClass(), Transform, Character, Character, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Signal)
	{
		return;
	}

	Inventory->RemoveItem(ItemId, 1);

	// a lob: a bit above where you're aiming, plus your own running speed
	const FVector Dir = (Aim + FVector(0.f, 0.f, 0.25f)).GetSafeNormal();
	Signal->Movement->Velocity = Dir * Signal->ThrowSpeed + Character->GetVelocity();
	if (const APlayerState* PS = Character->GetPlayerState())
	{
		Signal->ThrownBy = PS->GetPlayerName();
	}
	Signal->FinishSpawning(Transform);
	VectraSound::Broadcast(Character, TEXT("Throw_Whoosh"), Start);

	Character->ClientNotice(TEXT("Airdrop Signal thrown: a dropship is on its way"));
}

void AVectraDropSignal::OnStopped(const FHitResult& ImpactResult)
{
	Land();
}

void AVectraDropSignal::Land()
{
	if (!HasAuthority() || bLanded)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(SafetyTimer);
	Movement->StopMovementImmediately();
	Movement->SetActive(false);

	bLanded = true;
	OnRep_Landed();
	ForceNetUpdate();

	GetWorldTimerManager().SetTimer(CallTimer, this, &AVectraDropSignal::CallDropship, FMath::Max(CallSeconds, 0.1f), false);
}

void AVectraDropSignal::OnRep_Landed()
{
	SmokeColumn->SetVisibility(bLanded);
	if (bLanded && GetNetMode() != NM_DedicatedServer)
	{
		VectraSound::Play(this, TEXT("Airdrop_Signal_Pop"), GetActorLocation());
		VectraSound::SetLoop(SmokeLoop, true, TEXT("Airdrop_Smoke_Loop"), RootComponent);
	}
}

void AVectraDropSignal::CallDropship()
{
	const AVectraDropship* Ship = AVectraDropship::Launch(GetWorld(), GetActorLocation(), ThrownBy);

	// the smoke keeps going until about when the crate is down
	SetLifeSpan(Ship ? Ship->FlySeconds * 0.5f + Ship->FallSeconds : 30.f);
}

// ---------------------------------------------------------------------------------------------
// Dropship (server event)
// ---------------------------------------------------------------------------------------------

AVectraDropship::AVectraDropship()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	auto MakeISM = [this](const TCHAR* Name, UStaticMesh* InMesh)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(InMesh);
		return C;
	};

	Hull = MakeISM(TEXT("Hull"), CylinderMesh.Object);
	Glow = MakeISM(TEXT("Glow"), SphereMesh.Object);
	Fins = MakeISM(TEXT("Fins"), CubeMesh.Object);

	Nose = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nose"));
	Nose->SetupAttachment(RootComponent);
	Nose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Nose->SetStaticMesh(ConeMesh.Object);

	ArtMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArtMesh"));
	ArtMesh->SetupAttachment(RootComponent);
	ArtMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// the falling crate lives in world space, not on the ship
	FallingCrate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallingCrate"));
	FallingCrate->SetupAttachment(RootComponent);
	FallingCrate->SetUsingAbsoluteLocation(true);
	FallingCrate->SetUsingAbsoluteRotation(true);
	FallingCrate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FallingCrate->SetStaticMesh(CubeMesh.Object);
	FallingCrate->SetWorldScale3D(FVector(1.2f, 1.2f, 0.9f));
	FallingCrate->SetVisibility(false);

	Parachute = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Parachute"));
	Parachute->SetupAttachment(RootComponent);
	Parachute->SetUsingAbsoluteLocation(true);
	Parachute->SetUsingAbsoluteRotation(true);
	Parachute->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parachute->SetStaticMesh(SphereMesh.Object);
	Parachute->SetWorldScale3D(FVector(5.f, 5.f, 1.6f));
	Parachute->SetVisibility(false);

	FallingCrateArt = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallingCrateArt"));
	FallingCrateArt->SetupAttachment(RootComponent);
	FallingCrateArt->SetUsingAbsoluteLocation(true);
	FallingCrateArt->SetUsingAbsoluteRotation(true);
	FallingCrateArt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FallingCrateArt->SetVisibility(false);

	for (UMeshComponent* C : TArray<UMeshComponent*>{ Nose, ArtMesh, FallingCrate, Parachute, FallingCrateArt })
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetCastShadow(C != Parachute);
	}

	if (ShapeMaterial.Succeeded())
	{
		for (UMeshComponent* C : TArray<UMeshComponent*>{ Hull, Glow, Fins, Nose, FallingCrate, Parachute })
		{
			C->SetMaterial(0, ShapeMaterial.Object);
		}
	}
}

void AVectraDropship::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraDropship, DropPoint);
	DOREPLIFETIME(AVectraDropship, Heading);
	DOREPLIFETIME(AVectraDropship, StartTime);
	DOREPLIFETIME(AVectraDropship, PlaceName);
	DOREPLIFETIME(AVectraDropship, CallerName);
}

void AVectraDropship::BeginPlay()
{
	Super::BeginPlay();
	BuildShip();

	VectraAirdropArt::Tint(FallingCrate, FLinearColor(0.85f, 0.10f, 0.08f));
	VectraAirdropArt::Tint(Parachute, FLinearColor(0.95f, 0.90f, 0.80f));
}

void AVectraDropship::BuildShip()
{
	Hull->ClearInstances();
	Glow->ClearInstances();
	Fins->ClearInstances();

	if (ArtMesh && ArtMesh->GetStaticMesh())
	{
		Nose->SetVisibility(false);
		return;
	}

	// a 1950s rocket lying on its side, nose along +X, about 16 m long.
	// Pitch -90 turns the shapes' +Z axis to +X.
	const FRotator AlongX(-90.f, 0.f, 0.f);

	// fuselage (cream) and a red band
	Hull->AddInstance(FTransform(AlongX, FVector(0.f, 0.f, 0.f), FVector(3.2f, 3.2f, 11.f)));
	Hull->AddInstance(FTransform(AlongX, FVector(-650.f, 0.f, 0.f), FVector(3.4f, 3.4f, 1.f)));
	// engine bell
	Hull->AddInstance(FTransform(AlongX, FVector(-620.f, 0.f, 0.f), FVector(2.4f, 2.4f, 1.6f)));

	// nose cone
	Nose->SetRelativeTransform(FTransform(AlongX, FVector(800.f, 0.f, 0.f), FVector(3.2f, 3.2f, 5.f)));

	// three swept tail fins (top, left, right) and two stubby wings
	Fins->AddInstance(FTransform(FRotator(0.f, 0.f, 0.f),   FVector(-450.f,    0.f,  280.f), FVector(4.f, 0.2f, 3.f)));
	Fins->AddInstance(FTransform(FRotator(0.f, 0.f,  50.f), FVector(-450.f,  230.f, -150.f), FVector(4.f, 0.2f, 3.f)));
	Fins->AddInstance(FTransform(FRotator(0.f, 0.f, -50.f), FVector(-450.f, -230.f, -150.f), FVector(4.f, 0.2f, 3.f)));
	Fins->AddInstance(FTransform(FRotator::ZeroRotator,     FVector(  50.f,    0.f,  -40.f), FVector(3.f, 9.f, 0.2f)));

	// cockpit bubble and portholes (cyan glass), engine glow at the back
	Glow->AddInstance(FTransform(FRotator::ZeroRotator, FVector(450.f, 0.f, 140.f), FVector(2.2f, 1.6f, 1.2f)));
	Glow->AddInstance(FTransform(FRotator::ZeroRotator, FVector(100.f, 160.f, 30.f), FVector(0.6f)));
	Glow->AddInstance(FTransform(FRotator::ZeroRotator, FVector(100.f, -160.f, 30.f), FVector(0.6f)));
	Glow->AddInstance(FTransform(FRotator::ZeroRotator, FVector(-760.f, 0.f, 0.f), FVector(1.6f, 2.2f, 2.2f)));

	VectraAirdropArt::Tint(Hull, FLinearColor(0.85f, 0.82f, 0.72f));   // cream
	VectraAirdropArt::Tint(Nose, FLinearColor(0.80f, 0.12f, 0.10f));   // red
	VectraAirdropArt::Tint(Fins, FLinearColor(0.80f, 0.12f, 0.10f));
	VectraAirdropArt::Tint(Glow, FLinearColor(0.30f, 0.90f, 1.00f));   // cyan glass / engine
}

AVectraDropship* AVectraDropship::Launch(UWorld* World, const FVector& Target, const FString& CalledBy)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	AVectraDropship* Ship = World->SpawnActorDeferred<AVectraDropship>(AVectraDropship::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Ship)
	{
		return nullptr;
	}

	// the crate lands on whatever is on top here: on a roof if the signal is inside a building
	// (so an airdrop never puts loot inside a base), but not up in a tree canopy
	FVector Ground = Target;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraAirdropGround), false);
	FHitResult Hit;
	const FVector From = Target + FVector(0.f, 0.f, Ship->FlyHeight - 500.f);
	if (World->LineTraceSingleByChannel(Hit, From, Target - FVector(0.f, 0.f, 500.f), ECC_Visibility, Params))
	{
		const bool bBuilding = Hit.GetActor() && Hit.GetActor()->IsA<AVectraBuildingPiece>();
		if (bBuilding || Hit.ImpactPoint.Z < Target.Z + 300.f)
		{
			Ground = Hit.ImpactPoint;
		}
	}

	Ship->DropPoint = Ground;
	Ship->CallerName = CalledBy;
	Ship->FinishSpawning(FTransform::Identity);
	Ship->StartEvent();
	return IsValid(Ship) ? Ship : nullptr;
}

void AVectraDropship::StartEvent()
{
	if (!HasAuthority())
	{
		return;
	}

	Heading = FMath::FRandRange(0.f, 360.f);
	StartTime = GetServerTime();

	// "east of Ashfall Camp", like the cargo airship
	const AVectraPOIMarker* Nearest = nullptr;
	for (TActorIterator<AVectraPOIMarker> It(GetWorld()); It; ++It)
	{
		if (!Nearest || FVector::Dist2D(It->GetActorLocation(), DropPoint) < FVector::Dist2D(Nearest->GetActorLocation(), DropPoint))
		{
			Nearest = *It;
		}
	}
	if (Nearest)
	{
		const FVector D = DropPoint - Nearest->GetActorLocation();
		if (D.Size2D() < Nearest->GetRadiusCm())
		{
			PlaceName = FString::Printf(TEXT("at %s"), *Nearest->POIName);
		}
		else
		{
			const TCHAR* Dir = FMath::Abs(D.X) > FMath::Abs(D.Y) ? (D.X > 0.f ? TEXT("east") : TEXT("west")) : (D.Y > 0.f ? TEXT("south") : TEXT("north"));
			PlaceName = FString::Printf(TEXT("%s of %s"), Dir, *Nearest->POIName);
		}
	}
	else
	{
		PlaceName = TEXT("in the wilds");
	}

	const int32 Secs = FMath::RoundToInt(FlySeconds * 0.5f + FallSeconds);
	Announce(FString::Printf(TEXT("AIRDROP INBOUND %s: a dropship answered a signal. Crate lands in about %d s."), *PlaceName, Secs));

	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(CrateTimer, this, &AVectraDropship::SpawnCrate, FMath::Max(LandTime() - StartTime, 0.1f), false);
	GetWorldTimerManager().SetTimer(EndTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Destroy(); }),
		FMath::Max(FlySeconds, LandTime() - StartTime + MarkerSeconds), false);
}

void AVectraDropship::SpawnCrate()
{
	UWorld* World = GetWorld();
	if (!World || bCrateSpawned)
	{
		return;
	}
	bCrateSpawned = true;

	const FTransform Transform(FRotator(0.f, Heading, 0.f), DropPoint + FVector(0.f, 0.f, VectraAirdropArt::CrateHalfHeight + 1.f));
	AVectraLootContainer* Crate = World->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Crate)
	{
		Crate->ContainerType = EVectraContainerType::AirdropCrate;
		Crate->FinishSpawning(Transform);
	}
	VectraSound::Broadcast(this, TEXT("Airdrop_Crate_Land"), DropPoint);

	Announce(FString::Printf(TEXT("The airdrop has landed %s."), *PlaceName));
}

void AVectraDropship::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (StartTime < 0.f)
	{
		return;
	}

	const float Now = GetServerTime();
	const FRotator Rot(0.f, Heading, 0.f);
	const FVector Forward = Rot.Vector();
	const FVector Entry = Overhead() - Forward * ApproachDistance;
	const FVector Exit = Overhead() + Forward * ApproachDistance;

	// the ship: one straight pass at constant speed, overhead at the halfway mark
	const float FlyAlpha = (Now - StartTime) / FMath::Max(FlySeconds, 1.f);
	const bool bShipVisible = FlyAlpha >= 0.f && FlyAlpha <= 1.f;
	const bool bShipArt = ArtMesh->GetStaticMesh() != nullptr;
	for (UMeshComponent* C : TArray<UMeshComponent*>{ Hull, Glow, Fins, Nose })
	{
		C->SetVisibility(bShipVisible && !bShipArt);
	}
	ArtMesh->SetVisibility(bShipVisible && bShipArt);
	SetActorLocationAndRotation(FMath::Lerp(Entry, Exit, FMath::Clamp(FlyAlpha, 0.f, 1.f)), Rot);

	// sound: the engines follow the ship (3D, heard from far off, so you can tell where it's coming from)
	const bool bEars = GetNetMode() != NM_DedicatedServer;
	if (bEars)
	{
		VectraSound::SetLoop(EngineLoop, bShipVisible, TEXT("Dropship_Engine_Loop"), RootComponent);
	}

	// the crate: out the back when overhead, then down under the chute
	const bool bFalling = Now >= DropTime() && Now < LandTime();
	const bool bHasArt = FallingCrateArt->GetStaticMesh() != nullptr;
	FallingCrate->SetVisibility(bFalling && !bHasArt);
	Parachute->SetVisibility(bFalling && !bHasArt);
	FallingCrateArt->SetVisibility(bFalling && bHasArt);
	if (bEars)
	{
		if (bFalling && !bHatchSoundPlayed)
		{
			bHatchSoundPlayed = true;
			VectraSound::Play(this, TEXT("Dropship_Hatch"), Overhead());
		}
		VectraSound::SetLoop(ChuteLoop, bFalling, TEXT("Airdrop_Chute_Loop"), FallingCrate);
	}
	if (bFalling)
	{
		const float FallAlpha = (Now - DropTime()) / FMath::Max(FallSeconds, 1.f);
		// quick drop out of the hatch, then a slow chute ride
		const float Eased = FMath::InterpEaseOut(0.f, 1.f, FallAlpha, 1.6f);
		const FVector CratePos = FMath::Lerp(Overhead(), DropPoint + FVector(0.f, 0.f, VectraAirdropArt::CrateHalfHeight), Eased);
		const FRotator Sway(FMath::Sin(Now * 1.3f) * 6.f, Heading, FMath::Cos(Now * 1.1f) * 6.f);
		FallingCrate->SetWorldLocationAndRotation(CratePos, Sway);
		FallingCrateArt->SetWorldLocationAndRotation(CratePos, Sway);
		Parachute->SetWorldLocationAndRotation(CratePos + FVector(0.f, 0.f, 600.f), Sway);
	}
}

bool AVectraDropship::HasMarker() const
{
	return StartTime >= 0.f && !DropPoint.IsZero();
}

FString AVectraDropship::GetStatusText() const
{
	if (StartTime < 0.f)
	{
		return FString();
	}

	const float Now = GetServerTime();
	const int32 Left = FMath::Max(0, FMath::CeilToInt(LandTime() - Now));
	const FString Clock = FString::Printf(TEXT("%d:%02d"), Left / 60, Left % 60);

	if (Now < DropTime())
	{
		return FString::Printf(TEXT("Airdrop %s: dropship inbound, crate lands in %s"), *PlaceName, *Clock);
	}
	if (Now < LandTime())
	{
		return FString::Printf(TEXT("Airdrop %s: crate falling, lands in %s"), *PlaceName, *Clock);
	}
	return FString::Printf(TEXT("Airdrop %s: crate is down"), *PlaceName);
}
