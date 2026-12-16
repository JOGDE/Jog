// Vectra - a point of interest on the map: grey-box outpost geometry + loot spawning info

#include "World/VectraPOIMarker.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "World/VectraVault.h"
#include "Engine/World.h"

AVectraPOIMarker::AVectraPOIMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Boxes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Blockout"));
	Boxes->SetupAttachment(RootComponent);
	Boxes->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Boxes->SetStaticMesh(CubeMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMaterial.Succeeded())
	{
		Boxes->SetMaterial(0, ShapeMaterial.Object);
	}

	// editor-only name tag so outposts are easy to find in the viewport
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 2500.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(600.f);
	Label->SetHiddenInGame(true);
	Label->SetTextRenderColor(FColor::Yellow);
}

int32 AVectraPOIMarker::GetCrateCount() const
{
	if (CrateCount >= 0)
	{
		return CrateCount;
	}

	switch (Tier)
	{
	case 3:  return 4;
	case 2:  return 5;
	default: return 2;
	}
}

int32 AVectraPOIMarker::GetMilitaryCrateCount() const
{
	if (MilitaryCrateCount >= 0)
	{
		return MilitaryCrateCount;
	}

	switch (Tier)
	{
	case 3:  return 6;   // the volcanic centre has the best loot on the map
	case 2:  return 1;
	default: return 0;
	}
}

int32 AVectraPOIMarker::GetEliteCrateCount() const
{
	// the volcano has a couple of vault-grade crates out in the open (on top of its vaults)
	return Tier >= 3 ? 2 : 0;
}

int32 AVectraPOIMarker::GetBarrelCount() const
{
	if (BarrelCount >= 0)
	{
		return BarrelCount;
	}

	switch (Tier)
	{
	case 3:  return 10;
	case 2:  return 8;
	default: return 5;
	}
}

int32 AVectraPOIMarker::GetFoodCrateCount() const
{
	return Tier >= 3 ? 0 : 1;
}

int32 AVectraPOIMarker::GetMedCrateCount() const
{
	return Tier >= 2 ? 1 : 0;
}

int32 AVectraPOIMarker::GetIndustrialCrateCount() const
{
	switch (Tier)
	{
	case 3:  return 2;
	case 2:  return 3;
	default: return 1;
	}
}

void AVectraPOIMarker::GetVaultSpots(TArray<FVectraVaultSpot>& OutSpots) const
{
	OutSpots.Reset();
	if (!bSpawnVaults)
	{
		return;
	}

	if (Tier >= 3)
	{
		// Mk2 vault on the crater floor between two towers, facing the foundry
		FVectraVaultSpot Outer;
		Outer.Location = FVector(2300.f, 0.f, 0.f);
		Outer.Yaw = 180.f;
		Outer.ChipTier = 2;
		OutSpots.Add(Outer);

		// Mk3 core on the foundry's upper roof (reached by the ramp), next to the smokestack
		FVectraVaultSpot Core;
		Core.Location = FVector(420.f, 0.f, 1400.f);
		Core.Yaw = 0.f;
		Core.ChipTier = 3;
		OutSpots.Add(Core);
	}
	else if (Tier == 2)
	{
		// between two of the building pairs, facing the lookout tower
		FVectraVaultSpot Vault;
		const float Yaw = 60.f;
		Vault.Location = FRotator(0.f, Yaw, 0.f).Vector() * GetRadiusCm() * 0.6f;
		Vault.Yaw = Yaw + 180.f;
		Vault.ChipTier = 1;
		OutSpots.Add(Vault);
	}
}

void AVectraPOIMarker::SpawnVaults()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<FVectraVaultSpot> Spots;
	GetVaultSpots(Spots);

	for (const FVectraVaultSpot& Spot : Spots)
	{
		FVector Location = GetActorTransform().TransformPosition(Spot.Location);

		// floor-level vaults sit on whatever ground is under them
		if (Spot.Location.Z <= 1.f)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraVaultGround), false, this);
			if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 3000.f), Location - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Params))
			{
				Location = Hit.ImpactPoint;
			}
		}

		const FTransform Transform(FRotator(0.f, GetActorRotation().Yaw + Spot.Yaw, 0.f), Location);
		AVectraVault* Vault = World->SpawnActorDeferred<AVectraVault>(AVectraVault::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Vault)
		{
			Vault->ChipTier = Spot.ChipTier;
			Vault->VaultName = FString::Printf(TEXT("%s Vault"), *POIName);
			Vault->FinishSpawning(Transform);
			SpawnedVaults.Add(Vault);
		}
	}
}

void AVectraPOIMarker::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Label->SetText(FText::FromString(FString::Printf(TEXT("%s (T%d)"), *POIName, Tier)));
	BuildBlockout();
}

void AVectraPOIMarker::BeginPlay()
{
	Super::BeginPlay();
	ApplyColor();

	if (HasAuthority() && GetWorld() && GetWorld()->IsGameWorld())
	{
		SpawnVaults();
	}
}

void AVectraPOIMarker::ApplyColor()
{
	FLinearColor Color(0.42f, 0.42f, 0.44f);   // concrete grey

	if (Biome == TEXT("volcanic"))      Color = FLinearColor(0.22f, 0.18f, 0.16f);
	else if (Biome == TEXT("desert"))   Color = FLinearColor(0.52f, 0.46f, 0.38f);
	else if (Biome == TEXT("snow"))     Color = FLinearColor(0.50f, 0.54f, 0.58f);
	else if (Biome == TEXT("jungle"))   Color = FLinearColor(0.36f, 0.40f, 0.34f);

	if (!BoxMaterial)
	{
		if (UMaterialInterface* Base = Boxes->GetMaterial(0))
		{
			BoxMaterial = UMaterialInstanceDynamic::Create(Base, this);
			Boxes->SetMaterial(0, BoxMaterial);
		}
	}

	if (BoxMaterial)
	{
		BoxMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void AVectraPOIMarker::AddBox(const FVector& Centre, const FVector& SizeCm, float Yaw, float Pitch)
{
	// the engine cube is 100 cm with its pivot in the middle
	const FTransform Instance(FRotator(Pitch, Yaw, 0.f), Centre, SizeCm / 100.f);
	Boxes->AddInstance(Instance);
}

void AVectraPOIMarker::AddBuilding(FRandomStream& Rand, const FVector& BaseCentre, float Width, float Depth, float Height, float Yaw)
{
	const FTransform Frame(FRotator(0.f, Yaw, 0.f), BaseCentre);

	auto Place = [&](const FVector& LocalCentre, const FVector& Size, float Pitch)
	{
		const FVector Centre = Frame.TransformPosition(LocalCentre);
		AddBox(Centre, Size, Yaw, Pitch);
	};

	// the building
	Place(FVector(0.f, 0.f, Height * 0.5f), FVector(Width, Depth, Height), 0.f);

	// a ramp up the side to the roof (30 degrees, walkable)
	const float Angle = FMath::DegreesToRadians(30.f);
	const float Run = Height / FMath::Tan(Angle);
	const float Length = FMath::Sqrt(Run * Run + Height * Height);
	const float Side = (Rand.FRand() < 0.5f) ? 1.f : -1.f;
	Place(FVector(Width * 0.5f - Run * 0.5f, Side * (Depth * 0.5f + 150.f), Height * 0.5f), FVector(Length, 300.f, 40.f), 30.f);

	// a low roof wall for cover (mantle-able)
	Place(FVector(-Width * 0.5f + 20.f, 0.f, Height + 60.f), FVector(40.f, Depth * 0.7f, 120.f), 0.f);
}

void AVectraPOIMarker::BuildBlockout()
{
	Boxes->ClearInstances();

	if (!bBuildBlockout)
	{
		return;
	}

	// same name + tier = same layout on every machine
	FRandomStream Rand(GetTypeHash(POIName) ^ (Tier * 7919));
	const float R = GetRadiusCm();

	if (Tier >= 3)
	{
		// Caldera Foundry: a two-level foundry in the middle, four towers around it, catwalks between
		const float DeckHeight = 700.f;
		AddBox(FVector(0.f, 0.f, DeckHeight * 0.5f), FVector(2600.f, 2000.f, DeckHeight));
		AddBox(FVector(0.f, 0.f, DeckHeight * 1.5f), FVector(1400.f, 1000.f, DeckHeight));
		AddBox(FVector(-200.f, 0.f, DeckHeight * 2.0f + 900.f), FVector(300.f, 300.f, 1800.f));   // smokestack

		// ramp from the deck to the upper level
		const float Run = DeckHeight / FMath::Tan(FMath::DegreesToRadians(30.f));
		AddBox(FVector(700.f + Run * 0.5f - Run, 650.f, DeckHeight * 1.5f), FVector(FMath::Sqrt(Run * Run + DeckHeight * DeckHeight), 300.f, 40.f), 0.f, 30.f);

		for (int32 i = 0; i < 4; ++i)
		{
			const float Yaw = 45.f + i * 90.f;
			const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
			const FVector Base = Dir * 3200.f;
			AddBuilding(Rand, Base, 900.f, 900.f, DeckHeight, Yaw + 90.f);

			// catwalk from the tower roof to the foundry deck
			const FVector From = Dir * (3200.f - 450.f);
			const FVector To = Dir * 1300.f;
			AddBox((From + To) * 0.5f + FVector(0.f, 0.f, DeckHeight - 15.f), FVector((From - To).Size(), 250.f, 30.f), Yaw);
		}

		// low walls around the crater floor for cover (kept off the vault's spot)
		TArray<FVectraVaultSpot> Vaults;
		GetVaultSpots(Vaults);
		for (int32 i = 0; i < 10; ++i)
		{
			const float Yaw = Rand.FRandRange(0.f, 360.f);
			const FVector Pos = FRotator(0.f, Yaw, 0.f).Vector() * Rand.FRandRange(1800.f, R * 0.85f);
			if (Vaults.ContainsByPredicate([&Pos](const FVectraVaultSpot& V) { return FVector::Dist2D(V.Location, Pos) < 800.f; }))
			{
				continue;
			}
			AddBox(Pos + FVector(0.f, 0.f, 60.f), FVector(Rand.FRandRange(300.f, 700.f), 60.f, 120.f), Rand.FRandRange(0.f, 180.f));
		}
		return;
	}

	if (Tier == 2)
	{
		// main outpost: pairs of buildings joined by catwalks, plus a lookout tower
		for (int32 Pair = 0; Pair < 3; ++Pair)
		{
			const float Yaw = Pair * 120.f + Rand.FRandRange(-20.f, 20.f);
			const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
			const FVector Right = FRotator(0.f, Yaw + 90.f, 0.f).Vector();
			const float Height = Rand.FRandRange(450.f, 800.f);
			const FVector A = Dir * R * 0.35f - Right * 900.f;
			const FVector B = Dir * R * 0.35f + Right * 900.f;

			AddBuilding(Rand, A, Rand.FRandRange(800.f, 1200.f), Rand.FRandRange(700.f, 1000.f), Height, Yaw);
			AddBuilding(Rand, B, Rand.FRandRange(800.f, 1200.f), Rand.FRandRange(700.f, 1000.f), Height, Yaw);
			AddBox((A + B) * 0.5f + FVector(0.f, 0.f, Height - 15.f), FVector(250.f, 1800.f, 30.f), Yaw);
		}

		// lookout tower in the middle with a ramp
		AddBuilding(Rand, FVector::ZeroVector, 500.f, 500.f, 1400.f, Rand.FRandRange(0.f, 360.f));

		// shipping containers for cover (kept off the vault's spot)
		TArray<FVectraVaultSpot> Vaults;
		GetVaultSpots(Vaults);
		for (int32 i = 0; i < 8; ++i)
		{
			const float Yaw = Rand.FRandRange(0.f, 360.f);
			const FVector Pos = FRotator(0.f, Yaw, 0.f).Vector() * Rand.FRandRange(R * 0.15f, R * 0.85f);
			if (Vaults.ContainsByPredicate([&Pos](const FVectraVaultSpot& V) { return FVector::Dist2D(V.Location, Pos) < 900.f; }))
			{
				continue;
			}
			AddBox(Pos + FVector(0.f, 0.f, 130.f), FVector(600.f, 240.f, 260.f), Rand.FRandRange(0.f, 180.f));
		}
		return;
	}

	// tier 1 camp: a couple of sheds and some cover
	const int32 Sheds = Rand.RandRange(2, 3);
	for (int32 i = 0; i < Sheds; ++i)
	{
		const float Yaw = i * (360.f / Sheds) + Rand.FRandRange(-25.f, 25.f);
		const FVector Pos = FRotator(0.f, Yaw, 0.f).Vector() * R * Rand.FRandRange(0.25f, 0.5f);
		AddBuilding(Rand, Pos, Rand.FRandRange(500.f, 700.f), Rand.FRandRange(400.f, 600.f), Rand.FRandRange(320.f, 420.f), Yaw);
	}

	for (int32 i = 0; i < 4; ++i)
	{
		const float Yaw = Rand.FRandRange(0.f, 360.f);
		const FVector Pos = FRotator(0.f, Yaw, 0.f).Vector() * Rand.FRandRange(R * 0.2f, R * 0.8f);
		AddBox(Pos + FVector(0.f, 0.f, 60.f), FVector(Rand.FRandRange(250.f, 500.f), 60.f, 120.f), Rand.FRandRange(0.f, 180.f));
	}
}
