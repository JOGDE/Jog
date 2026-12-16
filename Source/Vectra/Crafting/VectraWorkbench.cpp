// Vectra - workbench: unlocks better crafting recipes when you stand near it

#include "Crafting/VectraWorkbench.h"
#include "Audio/VectraSound.h"
#include "Crafting/VectraPropKit.h"
#include "ShooterCharacter.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

using C = EVectraPropColor;

AVectraWorkbench::AVectraWorkbench()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(25000.f));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Art = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));
	Art->SetupAttachment(RootComponent);
	Art->SetVisibility(false);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVectraWorkbench::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraWorkbench, Level);
	DOREPLIFETIME(AVectraWorkbench, Health);
}

int32 AVectraWorkbench::GetWorkbenchLevelNear(const UWorld* World, const FVector& Location)
{
	int32 Best = 0;
	if (!World)
	{
		return 0;
	}

	for (TActorIterator<AVectraWorkbench> It(World); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && FVector::DistSquared(It->GetActorLocation(), Location) < FMath::Square(CraftRange))
		{
			Best = FMath::Max(Best, It->Level);
		}
	}
	return Best;
}

FName AVectraWorkbench::GetDeployItem() const
{
	return Level >= 3 ? FName(TEXT("workbench3")) : Level == 2 ? FName(TEXT("workbench2")) : FName(TEXT("workbench1"));
}

void AVectraWorkbench::InitDeployed(int32 Variant, const FString& PlacerId)
{
	Level = FMath::Clamp(Variant, 1, 3);
}

FText AVectraWorkbench::GetInteractPrompt() const
{
	return FText::FromString(FString::Printf(TEXT("[E] %s tech tree  (%d HP)  -  Tab nearby to craft"), *VectraCrafting::GetBenchName(Level), FMath::CeilToInt(Health)));
}

void AVectraWorkbench::OnInteract(AShooterCharacter* User)
{
	if (User)
	{
		VectraSound::Broadcast(this, TEXT("Bench_Open"), GetActorLocation());
		User->ClientOpenTechTree(Level);
	}
}

void AVectraWorkbench::BeginPlay()
{
	Super::BeginPlay();
	BuildProp();
}

void AVectraWorkbench::BuildProp()
{
	// collision: bench, back panel and the two front posts
	FVectraPropKit::AddCollider(this, RootComponent, FVector(0, 0, 50), FVector(92, 204, 100));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(-44, 0, 160), FVector(10, 204, 140));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(62, -112, 130), FVector(12, 12, 260));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(62, 112, 130), FVector(12, 12, 260));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(-52, -112, 130), FVector(12, 12, 260));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(-52, 112, 130), FVector(12, 12, 260));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(5, 0, 262), FVector(130, 240, 6));

	if (UStaticMesh* Mesh = ArtMesh.LoadSynchronous())
	{
		Art->SetStaticMesh(Mesh);
		Art->SetVisibility(true);
		return;
	}

	FVectraPropKit K(this, RootComponent, Parts);

	// ---------------- bench frame (rusty square tube)
	for (float X : { -38.f, 38.f })
	{
		for (float Y : { -92.f, 0.f, 92.f })
		{
			K.Box(C::Rust, FVector(X, Y, 45), FVector(7, 7, 90));
		}
		K.Box(C::RustDark, FVector(X, 0, 86), FVector(6, 190, 7));       // top rails
		K.Box(C::Rust, FVector(X, 0, 24), FVector(6, 190, 6));           // shelf rails
	}
	for (float Y : { -92.f, 92.f })
	{
		K.Box(C::RustDark, FVector(0, Y, 86), FVector(76, 6, 7));
		K.Box(C::Rust, FVector(0, Y, 24), FVector(76, 6, 6));
	}
	// a pipe rail along the front-left leg
	K.Cyl(C::Rust, FVector(44, -97, 55), FVector(5, 5, 70));
	K.Cyl(C::Rust, FVector(44, -97, 20), FVector(6, 6, 6), FRotator(0, 0, 90));

	// ---------------- worktop: weathered planks
	for (int32 i = 0; i < 5; ++i)
	{
		const float X = -36.f + i * 18.f;
		K.Box(i % 2 ? C::WoodGrey : C::Wood, FVector(X, 0, 92.5f), FVector(17, 206, 5));
	}
	// bolt heads along the front edge
	for (int32 i = 0; i < 6; ++i)
	{
		K.Cyl(C::RustDark, FVector(40, -90 + i * 36, 95.3f), FVector(2.2f, 2.2f, 0.8f));
	}

	// ---------------- lower shelf, with a sheet of corrugated metal and some junk
	for (int32 i = 0; i < 4; ++i)
	{
		K.Box(i % 2 ? C::WoodDark : C::Wood, FVector(-27 + i * 18, 0, 28.5f), FVector(16, 186, 3));
	}
	K.Corrugated(C::Rust, FVector(-5, -40, 32), 60, 90, FRotator(4, 0, 0));
	K.Box(C::Black, FVector(5, 45, 41), FVector(26, 18, 20));                         // car battery
	K.Box(C::Red, FVector(5, 39, 52), FVector(3, 3, 2));
	K.Cyl(C::Black, FVector(-10, 75, 42), FVector(22, 22, 18), FRotator(0, 0, 0));    // wire spool
	K.Cyl(C::Steel, FVector(-10, 75, 42), FVector(10, 10, 20));
	// corrugated sheet leaning against the front-left
	K.Corrugated(C::Galvanized, FVector(48, -70, 45), 50, 80, FRotator(-80, 0, 0));

	// ---------------- back panel: wooden posts, chain-link, rusty sheet, slats and shelves
	for (float Y : { -97.f, -5.f, 97.f })
	{
		K.Box(C::WoodDark, FVector(-45, Y, 165), FVector(8, 10, 140));
	}
	K.Box(C::WoodGrey, FVector(-45, 0, 232), FVector(7, 210, 12));
	K.Box(C::WoodGrey, FVector(-45, 0, 104), FVector(7, 210, 10));
	K.Box(C::ChainLink, FVector(-47, -51, 168), FVector(1.2f, 84, 118));               // chain-link mesh
	for (int32 i = 0; i < 8; ++i)
	{
		K.Box(C::Steel, FVector(-46.3f, -90 + i * 11, 168), FVector(0.6f, 0.6f, 118), FRotator(0, 0, 35));
		K.Box(C::Steel, FVector(-46.3f, -90 + i * 11, 168), FVector(0.6f, 0.6f, 118), FRotator(0, 0, -35));
	}
	K.Corrugated(C::Rust, FVector(-47, -5, 170), 125, 26, FRotator(90, 0, 0), 6.5f);
	for (int32 i = 0; i < 6; ++i)
	{
		K.Box(i % 2 ? C::Wood : C::WoodGrey, FVector(-47, 50, 116 + i * 20), FVector(3, 88, 17));
	}

	// shelves on the right with cans, a lamp and gear parts
	for (float Z : { 158.f, 194.f })
	{
		K.Box(C::Wood, FVector(-34, 52, Z), FVector(22, 88, 3));
		K.Box(C::WoodDark, FVector(-40, 12, Z - 8), FVector(3, 3, 16), FRotator(-35, 0, 0));
		K.Box(C::WoodDark, FVector(-40, 92, Z - 8), FVector(3, 3, 16), FRotator(-35, 0, 0));
	}
	K.Box(C::Galvanized, FVector(-34, 16, 172), FVector(10, 7, 24));                   // oil jug
	K.Box(C::Red, FVector(-34, 16, 172), FVector(10.2f, 7.2f, 6));
	K.Cyl(C::Red, FVector(-34, 30, 170), FVector(7, 7, 20));                           // spray can
	K.Cyl(C::Galvanized, FVector(-34, 30, 181), FVector(4, 4, 3));
	K.Cyl(C::Steel, FVector(-34, 48, 164), FVector(6, 6, 9), FRotator(0, 0, 90));      // bolts and fittings
	K.Cyl(C::Black, FVector(-34, 62, 164), FVector(8, 8, 12), FRotator(0, 0, 90));
	K.Cyl(C::RustDark, FVector(-34, 40, 200), FVector(14, 14, 4), FRotator(90, 0, 0)); // gears
	K.Cyl(C::Rust, FVector(-34, 58, 200), FVector(10, 10, 4), FRotator(90, 0, 0));
	K.Cyl(C::Rust, FVector(-34, 74, 199), FVector(10, 10, 8));                         // coffee can
	// work lamp on the top shelf
	K.Box(C::Yellow, FVector(-32, 88, 213), FVector(4, 24, 3));
	K.Box(C::Yellow, FVector(-32, 77, 225), FVector(4, 3, 24));
	K.Box(C::Yellow, FVector(-32, 99, 225), FVector(4, 3, 24));
	K.Box(C::Black, FVector(-30, 88, 228), FVector(6, 20, 16));
	K.Box(C::LampGlass, FVector(-26.8f, 88, 228), FVector(0.5f, 16, 12));

	// tools hanging on the chain-link
	K.Box(C::Steel, FVector(-44, -82, 175), FVector(1.5f, 4, 36), FRotator(0, 0, 8));  // wrench
	K.Cyl(C::Steel, FVector(-44, -80, 193), FVector(9, 9, 1.5f), FRotator(0, 0, 90));
	K.Box(C::Wood, FVector(-44, -60, 178), FVector(2, 3, 30));                         // hammer
	K.Box(C::Steel, FVector(-44, -60, 194), FVector(3, 14, 4));
	K.Box(C::Red, FVector(-44, -45, 180), FVector(2, 3, 22));                          // screwdriver
	// hacksaw hanging on the rusty sheet
	K.Box(C::Steel, FVector(-44, -5, 160), FVector(1, 1.5f, 44));
	K.Box(C::Steel, FVector(-44, 5, 182), FVector(1, 20, 1.5f));
	K.Box(C::Copper, FVector(-44, 12, 150), FVector(2, 4, 16));

	// ---------------- things on the worktop
	// bench vice
	K.Box(C::RustDark, FVector(30, -20, 100), FVector(20, 18, 10));
	K.Box(C::Rust, FVector(22, -20, 112), FVector(8, 24, 16));
	K.Box(C::Rust, FVector(40, -20, 112), FVector(8, 24, 16));
	K.Cyl(C::Steel, FVector(50, -20, 106), FVector(3, 3, 30), FRotator(90, 0, 0));
	K.Cyl(C::Steel, FVector(64, -20, 106), FVector(2, 2, 18));
	K.Box(C::Rust, FVector(44, -20, 75), FVector(4, 10, 40));                          // clamp leg

	// toolbox with spanners sticking out
	K.Box(C::Galvanized, FVector(-15, -75, 108), FVector(28, 56, 26));
	K.Box(C::RustDark, FVector(-15, -75, 121.5f), FVector(28.5f, 56.5f, 1.5f));
	K.Box(C::Galvanized, FVector(-30, -75, 132), FVector(2, 56, 22), FRotator(-15, 0, 0)); // open lid
	K.Box(C::Black, FVector(-15, -75, 128), FVector(3, 18, 3));
	K.Box(C::Steel, FVector(-12, -85, 127), FVector(2, 3, 14), FRotator(0, 0, 20));
	K.Box(C::Red, FVector(-18, -65, 126), FVector(2, 3, 12), FRotator(0, 0, -25));

	// gears, copper wire and a blueprint
	K.Cyl(C::RustDark, FVector(10, -50, 97), FVector(16, 16, 3));
	K.Cyl(C::Rust, FVector(-12, -45, 97), FVector(13, 13, 3));
	K.Cyl(C::RustDark, FVector(-12, -45, 100), FVector(9, 9, 3));
	K.Cyl(C::Rust, FVector(25, 15, 98), FVector(18, 18, 3));
	K.Box(C::Paper, FVector(10, 15, 95.2f), FVector(34, 44, 0.4f), FRotator(0, 12, 0));
	for (int32 i = 0; i < 4; ++i)
	{
		K.Box(C::Copper, FVector(-15 + i * 2, -10, 95.6f), FVector(1, 34, 1), FRotator(0, 8 + i * 6, 0));
	}
	// battery, jars and a wire spool at the back
	K.Box(C::Black, FVector(-25, 38, 106), FVector(22, 30, 18));
	K.Box(C::Red, FVector(-25, 50, 116), FVector(3, 3, 2));
	K.Cyl(C::LampGlass, FVector(-28, 10, 102), FVector(9, 9, 13));
	K.Cyl(C::Steel, FVector(-28, 10, 109), FVector(9.5f, 9.5f, 2));
	K.Cyl(C::LampGlass, FVector(-28, 22, 102), FVector(9, 9, 13));
	K.Cyl(C::Steel, FVector(-28, 22, 109), FVector(9.5f, 9.5f, 2));
	K.Cyl(C::Copper, FVector(-10, 70, 101), FVector(16, 16, 10));
	// soldering iron and its cable
	K.Cyl(C::Black, FVector(15, 50, 97), FVector(3, 3, 30), FRotator(90, 30, 0));
	K.Box(C::Black, FVector(30, 70, 96), FVector(1, 40, 1), FRotator(0, -20, 0));
	// hand-crank grinder on the right end
	K.Box(C::RustDark, FVector(15, 85, 104), FVector(16, 16, 14));
	K.Cyl(C::Rust, FVector(15, 85, 118), FVector(16, 16, 22), FRotator(0, 0, 90));
	K.Cyl(C::Steel, FVector(15, 99, 118), FVector(26, 26, 4), FRotator(0, 0, 90));
	K.Box(C::Rust, FVector(15, 103, 108), FVector(3, 3, 22));
	// electrical box hanging off the front-right
	K.Box(C::Steel, FVector(48, 75, 75), FVector(8, 22, 26));
	K.Cyl(C::Black, FVector(52.5f, 68, 80), FVector(4, 4, 2), FRotator(90, 0, 0));
	K.Cyl(C::Black, FVector(52.5f, 82, 80), FVector(4, 4, 2), FRotator(90, 0, 0));
	K.Box(C::Paper, FVector(52.2f, 75, 70), FVector(0.5f, 10, 6));

	// ---------------- shelter: posts, beams, braces and a corrugated roof
	const FVector Posts[4] = { FVector(62, -112, 0), FVector(62, 112, 0), FVector(-52, -112, 0), FVector(-52, 112, 0) };
	for (const FVector& P : Posts)
	{
		K.Box(C::WoodGrey, P + FVector(0, 0, 128), FVector(11, 11, 256));
	}
	K.Box(C::WoodDark, FVector(62, 0, 252), FVector(12, 240, 14));
	K.Box(C::WoodDark, FVector(-52, 0, 258), FVector(12, 240, 14));
	for (float Y : { -112.f, 112.f })
	{
		K.Box(C::WoodDark, FVector(5, Y, 256), FVector(126, 10, 10));
		K.Box(C::Wood, FVector(45, Y, 230), FVector(5, 5, 45), FRotator(-45, 0, 0));
		K.Box(C::Wood, FVector(-35, Y, 233), FVector(5, 5, 45), FRotator(45, 0, 0));
	}
	K.Corrugated(C::Galvanized, FVector(5, 0, 266), 136, 250, FRotator(-4, 0, 0), 11.f);
	K.Box(C::Rust, FVector(5, 0, 266.6f), FVector(60, 120, 0.8f), FRotator(-4, 15, 0)); // rust patch

	// ---------------- clutter on the ground
	K.Cyl(C::Rust, FVector(70, -130, 25), FVector(40, 40, 50));                        // oil drum
	K.Cyl(C::RustDark, FVector(70, -130, 51), FVector(41, 41, 2));
	K.Box(C::Rust, FVector(90, 40, 2), FVector(50, 8, 3), FRotator(0, 30, 0));          // scrap bars
	K.Box(C::Wood, FVector(85, 70, 2.5f), FVector(60, 9, 4), FRotator(0, -20, 0));
	K.Box(C::Steel, FVector(75, -60, 2), FVector(25, 5, 3), FRotator(0, 70, 0));

	// ---------------- level 2: a welding cart and a steel parts cabinet beside the bench
	if (Level >= 2)
	{
		FVectraPropKit::AddCollider(this, RootComponent, FVector(10, -165, 70), FVector(60, 50, 140));
		// parts cabinet (left side)
		K.Box(C::Steel, FVector(10, -165, 70), FVector(56, 46, 140));
		for (int32 i = 0; i < 5; ++i)
		{
			K.Box(C::Galvanized, FVector(38.5f, -165, 18 + i * 26), FVector(1, 40, 22));      // drawers
			K.Box(C::Black, FVector(39.5f, -165, 26 + i * 26), FVector(1, 14, 2));            // handles
		}
		K.Box(C::Red, FVector(10, -165, 141), FVector(56, 46, 2));
		// welding bottles strapped to the cabinet
		K.Cyl(C::Red, FVector(-28, -150, 60), FVector(18, 18, 120));
		K.Cyl(C::Steel, FVector(-28, -150, 124), FVector(8, 8, 8));
		K.Cyl(C::Copper, FVector(-28, -180, 55), FVector(16, 16, 110));
		K.Cyl(C::Steel, FVector(-28, -180, 113), FVector(7, 7, 8));
		K.Box(C::Black, FVector(-28, -165, 80), FVector(22, 50, 3));
		// welding torch hose on the worktop
		K.Box(C::Black, FVector(20, -60, 96), FVector(1.5f, 50, 1.5f), FRotator(0, 35, 0));
		K.Cyl(C::Steel, FVector(35, -85, 97), FVector(3, 3, 18), FRotator(90, 35, 0));
		// green paint stripe on the shelter beams so you can tell the levels apart
		K.Box(C::Yellow, FVector(63, 0, 252), FVector(12.5f, 120, 4));
	}

	// ---------------- level 3: a lathe on its own stand and a generator
	if (Level >= 3)
	{
		FVectraPropKit::AddCollider(this, RootComponent, FVector(10, 175, 60), FVector(70, 60, 120));
		// generator
		K.Box(C::Red, FVector(10, 175, 35), FVector(70, 56, 50));
		K.Box(C::Black, FVector(10, 175, 64), FVector(60, 46, 8));
		K.Cyl(C::Steel, FVector(46, 175, 35), FVector(30, 30, 4), FRotator(0, 90, 90));   // flywheel cover
		K.Cyl(C::Black, FVector(-20, 160, 72), FVector(6, 6, 16));                        // exhaust
		for (float Y : { 150.f, 200.f })
		{
			K.Box(C::Black, FVector(10, Y, 5), FVector(70, 6, 10));                       // frame rails
		}
		// lathe on top of the generator frame
		K.Box(C::Steel, FVector(10, 175, 82), FVector(20, 56, 10));
		K.Box(C::RustDark, FVector(10, 152, 98), FVector(22, 14, 26));                    // headstock
		K.Box(C::RustDark, FVector(10, 198, 94), FVector(18, 10, 18));                    // tailstock
		K.Cyl(C::Galvanized, FVector(10, 175, 98), FVector(5, 5, 40), FRotator(0, 0, 90)); // workpiece
		K.Cyl(C::Steel, FVector(28, 150, 100), FVector(10, 10, 3), FRotator(0, 90, 0));    // chuck wheel
		// cable from the generator to the bench
		K.Box(C::Black, FVector(30, 120, 2), FVector(1.5f, 60, 1.5f), FRotator(0, 15, 0));
		// blue stripe on the back beam
		K.Box(C::LampGlass, FVector(-53, 0, 258), FVector(12.5f, 120, 4));
	}
}

float AVectraWorkbench::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	const float Taken = VectraDeploy::ScaleDamage(Damage, DamageCauser);
	Health -= Taken;
	if (Health <= 0.f)
	{
		Destroy();
	}
	return Taken;
}

void AVectraWorkbench::ScheduleSupportCheck()
{
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SupportTimer, this, &AVectraWorkbench::CheckSupport, 0.5f, false);
	}
}

void AVectraWorkbench::CheckSupport()
{
	if (!VectraDeploy::HasSupport(this))
	{
		Destroy();
	}
}
