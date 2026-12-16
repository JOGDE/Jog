// Vectra - Cargo Airship event: flies in, lands, its locked crates open on a timer, then it leaves

#include "World/VectraCargoAirship.h"
#include "Audio/VectraSound.h"
#include "World/VectraPOIMarker.h"
#include "Building/VectraBuildingPiece.h"
#include "Inventory/VectraLootContainer.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace CargoShape
{
	// local space: X = nose, origin = ground under the middle of the deck (cm)
	static constexpr float DeckLength = 2400.f;
	static constexpr float DeckWidth = 900.f;
	static constexpr float DeckTop = 200.f;
	static constexpr float DeckThick = 60.f;
	static constexpr float EnvelopeZ = 1700.f;
}

AVectraCargoAirship::AVectraCargoAirship()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Hull = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Hull"));
	Hull->SetupAttachment(RootComponent);
	Hull->SetCollisionProfileName(TEXT("BlockAll"));
	Hull->SetMobility(EComponentMobility::Movable);

	Envelope = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Envelope"));
	Envelope->SetupAttachment(RootComponent);
	Envelope->SetCollisionProfileName(TEXT("BlockAll"));
	Envelope->SetMobility(EComponentMobility::Movable);

	ArtMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArtMesh"));
	ArtMesh->SetupAttachment(RootComponent);
	ArtMesh->SetMobility(EComponentMobility::Movable);

	if (CubeMesh.Succeeded())
	{
		Hull->SetStaticMesh(CubeMesh.Object);
	}
	if (SphereMesh.Succeeded())
	{
		Envelope->SetStaticMesh(SphereMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Hull->SetMaterial(0, ShapeMaterial.Object);
		Envelope->SetMaterial(0, ShapeMaterial.Object);
	}
}

void AVectraCargoAirship::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVectraCargoAirship, Phase);
	DOREPLIFETIME(AVectraCargoAirship, PhaseStartTime);
	DOREPLIFETIME(AVectraCargoAirship, PhaseDuration);
	DOREPLIFETIME(AVectraCargoAirship, LandPoint);
	DOREPLIFETIME(AVectraCargoAirship, Heading);
	DOREPLIFETIME(AVectraCargoAirship, UnlockTime);
	DOREPLIFETIME(AVectraCargoAirship, DepartTime);
	DOREPLIFETIME(AVectraCargoAirship, PlaceName);
}

void AVectraCargoAirship::BeginPlay()
{
	Super::BeginPlay();
	BuildHull();
}

void AVectraCargoAirship::BuildHull()
{
	using namespace CargoShape;

	Hull->ClearInstances();
	Envelope->ClearInstances();
	if (ArtMesh && ArtMesh->GetStaticMesh())
	{
		return;
	}

	auto Box = [this](const FVector& Centre, const FVector& Size, float Pitch = 0.f)
	{
		Hull->AddInstance(FTransform(FRotator(Pitch, 0.f, 0.f), Centre, Size / 100.f));
	};

	// deck
	Box(FVector(0.f, 0.f, DeckTop - DeckThick * 0.5f), FVector(DeckLength, DeckWidth, DeckThick));

	// a ramp off each end (25 degrees, walkable)
	const float Angle = FMath::DegreesToRadians(25.f);
	const float Run = DeckTop / FMath::Tan(Angle);
	const float Length = FMath::Sqrt(Run * Run + DeckTop * DeckTop);
	Box(FVector( DeckLength * 0.5f + Run * 0.5f, 0.f, DeckTop * 0.5f - 15.f), FVector(Length, 360.f, 30.f), -25.f);
	Box(FVector(-DeckLength * 0.5f - Run * 0.5f, 0.f, DeckTop * 0.5f - 15.f), FVector(Length, 360.f, 30.f),  25.f);

	// railings down both sides (waist high: cover when crouched, mantle-able)
	for (const float Side : { -1.f, 1.f })
	{
		Box(FVector(0.f, Side * (DeckWidth * 0.5f - 10.f), DeckTop + 55.f), FVector(DeckLength - 400.f, 20.f, 110.f));
	}

	// wheelhouse at the nose (cover), and cargo pallets for cover on deck
	Box(FVector(DeckLength * 0.5f - 450.f, 0.f, DeckTop + 160.f), FVector(400.f, 560.f, 320.f));
	Box(FVector(-250.f, -250.f, DeckTop + 60.f), FVector(160.f, 160.f, 120.f));
	Box(FVector(-850.f,  250.f, DeckTop + 60.f), FVector(160.f, 160.f, 120.f));

	// struts up to the gas envelope
	for (const float X : { -800.f, 800.f })
	{
		for (const float Y : { -300.f, 300.f })
		{
			Box(FVector(X, Y, (DeckTop + EnvelopeZ) * 0.5f), FVector(30.f, 30.f, EnvelopeZ - DeckTop - 300.f));
		}
	}

	// the envelope: a long balloon above the deck, with fins at the tail
	Envelope->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, EnvelopeZ + 300.f), FVector(32.f, 11.f, 9.f)));
	Box(FVector(-1700.f, 0.f, EnvelopeZ + 300.f), FVector(300.f, 20.f, 700.f));
	Box(FVector(-1700.f, 0.f, EnvelopeZ + 300.f), FVector(300.f, 900.f, 20.f));

	if (UMaterialInstanceDynamic* MID = Hull->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.28f, 0.22f, 0.16f));   // weathered timber and iron
	}
	if (UMaterialInstanceDynamic* MID = Envelope->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.62f, 0.32f, 0.10f));   // orange canvas, easy to spot
	}
}

float AVectraCargoAirship::CruiseHeight() const
{
	return 25000.f;
}

bool AVectraCargoAirship::PickLandingSpot()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	using namespace CargoShape;

	TArray<FVector> Bases;
	for (TActorIterator<AVectraBuildingPiece> It(World); It; ++It)
	{
		Bases.Add(It->GetActorLocation());
	}

	TArray<AVectraPOIMarker*> POIs;
	for (TActorIterator<AVectraPOIMarker> It(World); It; ++It)
	{
		POIs.Add(*It);
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraCargoLanding), false, this);
	auto GroundAt = [World, &Params](const FVector& XY, FHitResult& Hit)
	{
		return World->LineTraceSingleByChannel(Hit, FVector(XY.X, XY.Y, 80000.f), FVector(XY.X, XY.Y, -20000.f), ECC_Visibility, Params);
	};

	for (int32 Attempt = 0; Attempt < 80; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = LandingRadius * FMath::Sqrt(FMath::FRand());
		const FVector XY(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		const float Yaw = FMath::FRandRange(0.f, 360.f);

		FHitResult Centre;
		if (!GroundAt(XY, Centre) || Centre.ImpactNormal.Z < 0.95f || Centre.ImpactPoint.Z < 300.f)
		{
			continue;
		}

		// must land on bare ground (the landscape), not on a rock, tree or building
		if (!Centre.GetActor() || !Centre.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape")))
		{
			continue;
		}

		// the whole deck footprint plus ramps has to be about level
		bool bFlat = true;
		const FRotator Rot(0.f, Yaw, 0.f);
		for (const FVector& Corner : { FVector(1650.f, 450.f, 0.f), FVector(1650.f, -450.f, 0.f), FVector(-1650.f, 450.f, 0.f), FVector(-1650.f, -450.f, 0.f), FVector(800.f, 0.f, 0.f), FVector(-800.f, 0.f, 0.f) })
		{
			FHitResult Hit;
			if (!GroundAt(Centre.ImpactPoint + Rot.RotateVector(Corner), Hit) || FMath::Abs(Hit.ImpactPoint.Z - Centre.ImpactPoint.Z) > 120.f)
			{
				bFlat = false;
				break;
			}
		}
		if (!bFlat)
		{
			continue;
		}

		const FVector Spot = Centre.ImpactPoint;
		if (Bases.ContainsByPredicate([this, &Spot](const FVector& B) { return FVector::Dist2D(B, Spot) < MinDistanceFromBases; }))
		{
			continue;
		}
		if (POIs.ContainsByPredicate([&Spot](const AVectraPOIMarker* P) { return FVector::Dist2D(P->GetActorLocation(), Spot) < P->GetRadiusCm() + 2500.f; }))
		{
			continue;
		}

		LandPoint = Spot;
		Heading = Yaw;

		// name it after the nearest outpost: "east of Ashfall Camp"
		const AVectraPOIMarker* Nearest = nullptr;
		for (const AVectraPOIMarker* P : POIs)
		{
			if (!Nearest || FVector::Dist2D(P->GetActorLocation(), Spot) < FVector::Dist2D(Nearest->GetActorLocation(), Spot))
			{
				Nearest = P;
			}
		}
		if (Nearest)
		{
			const FVector D = Spot - Nearest->GetActorLocation();
			// +X is east and +Y is south on our maps (Unreal's top view)
			const TCHAR* Dir = FMath::Abs(D.X) > FMath::Abs(D.Y) ? (D.X > 0.f ? TEXT("east") : TEXT("west")) : (D.Y > 0.f ? TEXT("south") : TEXT("north"));
			PlaceName = FString::Printf(TEXT("%s of %s"), Dir, *Nearest->POIName);
		}
		else
		{
			PlaceName = TEXT("the wilds");
		}
		return true;
	}

	return false;
}

void AVectraCargoAirship::StartEvent()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!PickLandingSpot())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Vectra event] Cargo airship: no flat open landing spot found, skipping this one"));
		Destroy();
		return;
	}

	const int32 Mins = FMath::RoundToInt((InboundSeconds + DescendSeconds) / 60.f);
	Announce(FString::Printf(TEXT("CARGO AIRSHIP INBOUND: landing %s in about %d min. Locked high-tier crates on board."), *PlaceName, FMath::Max(Mins, 1)));
	SetPhase(EVectraCargoPhase::Inbound, InboundSeconds);
}

void AVectraCargoAirship::SetPhase(EVectraCargoPhase NewPhase, float Duration)
{
	Phase = NewPhase;
	PhaseStartTime = GetServerTime();
	PhaseDuration = FMath::Max(Duration, 0.1f);
	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AVectraCargoAirship::OnPhaseTimer, PhaseDuration, false);
}

void AVectraCargoAirship::OnPhaseTimer()
{
	switch (Phase)
	{
	case EVectraCargoPhase::Inbound:
		SetPhase(EVectraCargoPhase::Descending, DescendSeconds);
		break;

	case EVectraCargoPhase::Descending:
	{
		const float Unlock = UnlockMinutes * 60.f;
		const float Stay = Unlock + LootMinutes * 60.f;
		UnlockTime = GetServerTime() + Unlock;
		DepartTime = GetServerTime() + Stay;
		SpawnCrates();
		Announce(FString::Printf(TEXT("Cargo airship has landed %s. Crates unlock in %d:00."), *PlaceName, FMath::RoundToInt(UnlockMinutes)));
		VectraSound::Broadcast(this, TEXT("Airship_Horn"), GetActorLocation());

		GetWorldTimerManager().SetTimer(WarningTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			VectraSound::Broadcast(this, TEXT("Airship_Crates_Unlock"), GetActorLocation());
			Announce(FString::Printf(TEXT("Cargo crates %s are OPEN. The airship leaves in %d min."), *PlaceName, FMath::RoundToInt(LootMinutes)));
		}), FMath::Max(Unlock, 0.1f), false);

		SetPhase(EVectraCargoPhase::Landed, Stay);
		break;
	}

	case EVectraCargoPhase::Landed:
		RemoveCrates();
		Announce(TEXT("The cargo airship is lifting off."));
		VectraSound::Broadcast(this, TEXT("Airship_Horn"), GetActorLocation());
		SetPhase(EVectraCargoPhase::Ascending, DescendSeconds);
		break;

	case EVectraCargoPhase::Ascending:
		SetPhase(EVectraCargoPhase::Outbound, InboundSeconds * 0.6f);
		break;

	default:
		Destroy();
		break;
	}
}

void AVectraCargoAirship::SpawnCrates()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	using namespace CargoShape;
	const FRotator Rot(0.f, Heading, 0.f);
	const float Spacing = 550.f;
	const float Start = -Spacing * (CrateCount - 1) * 0.5f - 200.f;

	for (int32 i = 0; i < CrateCount; ++i)
	{
		const FVector Local(Start + i * Spacing, (i % 2 == 0) ? -180.f : 180.f, DeckTop + 41.f);
		const FTransform Transform(Rot, LandPoint + Rot.RotateVector(Local));

		AVectraLootContainer* Crate = World->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Crate)
		{
			continue;
		}
		Crate->ContainerType = EVectraContainerType::LockedCrate;
		Crate->FinishSpawning(Transform);
		Crate->LockFor(UnlockMinutes * 60.f);
		Crates.Add(Crate);
	}
}

void AVectraCargoAirship::RemoveCrates()
{
	for (const TObjectPtr<AVectraLootContainer>& Crate : Crates)
	{
		if (IsValid(Crate))
		{
			Crate->Destroy();
		}
	}
	Crates.Reset();
}

void AVectraCargoAirship::GetPose(float ServerTime, FVector& OutLocation, FRotator& OutRotation) const
{
	const FRotator Rot(0.f, Heading, 0.f);
	const FVector Forward = Rot.Vector();
	const FVector Above = LandPoint + FVector(0.f, 0.f, CruiseHeight());
	const FVector Entry = Above - Forward * ApproachDistance;
	const FVector Exit = Above + Forward * ApproachDistance;

	const float Alpha = FMath::Clamp((ServerTime - PhaseStartTime) / PhaseDuration, 0.f, 1.f);
	const float Smooth = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);

	OutRotation = Rot;
	switch (Phase)
	{
	case EVectraCargoPhase::Inbound:    OutLocation = FMath::Lerp(Entry, Above, FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f)); break;
	case EVectraCargoPhase::Descending: OutLocation = FMath::Lerp(Above, LandPoint, Smooth); break;
	case EVectraCargoPhase::Landed:     OutLocation = LandPoint; break;
	case EVectraCargoPhase::Ascending:  OutLocation = FMath::Lerp(LandPoint, Above, Smooth); break;
	case EVectraCargoPhase::Outbound:   OutLocation = FMath::Lerp(Above, Exit, FMath::InterpEaseIn(0.f, 1.f, Alpha, 2.f)); break;
	}
}

void AVectraCargoAirship::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// nothing to do until the server has picked the spot
	if (LandPoint.IsZero() && PhaseStartTime <= 0.f)
	{
		return;
	}

	FVector Location;
	FRotator Rotation;
	GetPose(GetServerTime(), Location, Rotation);

	// no sweep: the deck pushes through anything in the way (it only lands on open ground)
	SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::None);

	// engines: full roar flying, a low idle while it sits on the ground
	if (GetNetMode() != NM_DedicatedServer)
	{
		const bool bLanded = Phase == EVectraCargoPhase::Landed;
		VectraSound::SetLoop(EngineLoop, true, TEXT("Airship_Engine_Loop"), RootComponent, bLanded ? 0.35f : 1.f, bLanded ? 0.8f : 1.f);
	}
}

bool AVectraCargoAirship::HasMarker() const
{
	return Phase <= EVectraCargoPhase::Landed && !LandPoint.IsZero();
}

FString AVectraCargoAirship::GetStatusText() const
{
	const float Now = GetServerTime();
	auto Clock = [](float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	};

	switch (Phase)
	{
	case EVectraCargoPhase::Inbound:
		return FString::Printf(TEXT("Cargo Airship inbound %s: lands in %s"), *PlaceName, *Clock(PhaseStartTime + PhaseDuration + DescendSeconds - Now));
	case EVectraCargoPhase::Descending:
		return FString::Printf(TEXT("Cargo Airship landing %s"), *PlaceName);
	case EVectraCargoPhase::Landed:
		return Now < UnlockTime
			? FString::Printf(TEXT("Cargo Airship %s: crates unlock in %s"), *PlaceName, *Clock(UnlockTime - Now))
			: FString::Printf(TEXT("Cargo Airship %s: crates OPEN, leaves in %s"), *PlaceName, *Clock(DepartTime - Now));
	default:
		return TEXT("Cargo Airship leaving");
	}
}
