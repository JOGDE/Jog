// Vectra - furnace: burns wood to smelt metal and sulfur ore

#include "Crafting/VectraFurnace.h"
#include "Audio/VectraSound.h"
#include "Crafting/VectraPropKit.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

using C = EVectraPropColor;

AVectraFurnace::AVectraFurnace()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	ContainerType = EVectraContainerType::Furnace;
	bDestroyWhenEmpty = false;
	SetNetCullDistanceSquared(FMath::Square(25000.f));

	// the crate cube root stays as an invisible anchor; colliders and shapes hang off it
	Mesh->SetVisibility(false);
	Mesh->SetHiddenInGame(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(RootComponent);
	FireLight->SetRelativeLocation(FVector(30, 0, 55));
	FireLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f));
	FireLight->SetIntensity(1800.f);
	FireLight->SetAttenuationRadius(380.f);
	FireLight->SetCastShadows(false);
	FireLight->SetVisibility(false);

	Art = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));
	Art->SetupAttachment(RootComponent);
	Art->SetVisibility(false);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVectraFurnace::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraFurnace, bBurning);
	DOREPLIFETIME(AVectraFurnace, bSwitchedOn);
	DOREPLIFETIME(AVectraFurnace, Health);
}

FText AVectraFurnace::GetContainerTitle() const
{
	return FText::FromString(bBurning ? TEXT("Furnace (burning)") : TEXT("Furnace (off)"));
}

void AVectraFurnace::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SmeltTimer, this, &AVectraFurnace::SmeltTick, 1.0f, true);
	}
}

void AVectraFurnace::ApplyLook()
{
	// replaces the crate box look (and its scaling) with the furnace model
	if (!bPropBuilt)
	{
		bPropBuilt = true;
		BuildProp();
	}
	UpdateFireVisuals();
}

void AVectraFurnace::SmeltTick()
{
	UVectraInventoryComponent* Inv = GetInventory();
	if (!Inv)
	{
		return;
	}

	const bool bHasWood = Inv->CountItem(TEXT("wood")) > 0;
	if (!bHasWood && bSwitchedOn)
	{
		bSwitchedOn = false;   // out of fuel
	}
	const bool bShouldBurn = bSwitchedOn && bHasWood;

	if (bShouldBurn != bBurning)
	{
		bBurning = bShouldBurn;
		UpdateFireVisuals();
		ForceNetUpdate();
	}

	if (!bBurning)
	{
		return;
	}

	auto Convert = [Inv](FName From, FName To, int32 Amount)
	{
		const int32 Have = FMath::Min(Amount, Inv->CountItem(From));
		if (Have <= 0)
		{
			return;
		}
		Inv->RemoveItem(From, Have);
		const int32 Leftover = Inv->AddItem(To, Have);
		if (Leftover > 0)
		{
			// no room for the result: put the ore back
			Inv->RemoveItem(To, Have - Leftover);
			Inv->AddItem(From, Have);
		}
	};

	Convert(TEXT("metal_ore"), TEXT("metal_fragments"), 2);
	Convert(TEXT("sulfur_ore"), TEXT("sulfur"), 2);

	if (++BurnCounter >= 2)
	{
		BurnCounter = 0;
		Convert(TEXT("wood"), TEXT("charcoal"), 1);
	}
}

void AVectraFurnace::OnRep_Burning()
{
	UpdateFireVisuals();
}

void AVectraFurnace::UpdateFireVisuals()
{
	// whoomp as it lights, then a crackle loop; a hiss when it goes out
	if (GetNetMode() != NM_DedicatedServer)
	{
		const bool bWasBurning = FireLoop != nullptr;
		if (bBurning != bWasBurning && HasActorBegunPlay())
		{
			VectraSound::Play(this, bBurning ? TEXT("Furnace_Ignite") : TEXT("Furnace_Extinguish"), GetActorLocation());
		}
		VectraSound::SetLoop(FireLoop, bBurning, TEXT("Furnace_Loop"), RootComponent);
	}
	FireLight->SetVisibility(bBurning);
	for (UInstancedStaticMeshComponent* Part : FireParts)
	{
		if (Part)
		{
			Part->SetVisibility(bBurning);
		}
	}
	SetActorTickEnabled(bBurning && GetNetMode() != NM_DedicatedServer);
}

void AVectraFurnace::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FlickerTime += DeltaSeconds;
	const float Flicker = 0.75f + 0.15f * FMath::Sin(FlickerTime * 13.f) + 0.1f * FMath::Sin(FlickerTime * 31.f + 1.3f);
	FireLight->SetIntensity(1800.f * Flicker);
}

void AVectraFurnace::BuildProp()
{
	// collision: brick body, chimney
	FVectraPropKit::AddCollider(this, RootComponent, FVector(0, 0, 55), FVector(104, 124, 110));
	FVectraPropKit::AddCollider(this, RootComponent, FVector(-15, -32, 170), FVector(26, 26, 120));

	if (UStaticMesh* ArtAsset = ArtMesh.LoadSynchronous())
	{
		Art->SetStaticMesh(ArtAsset);
		Art->SetVisibility(true);
		return;
	}

	FVectraPropKit K(this, RootComponent, Parts);

	// ---------------- concrete feet with the ash pit between them
	K.Box(C::Concrete, FVector(0, -42, 10), FVector(100, 36, 20));
	K.Box(C::Concrete, FVector(0, 42, 10), FVector(100, 36, 20));
	K.Box(C::Concrete, FVector(-30, 0, 10), FVector(40, 50, 20));
	K.Box(C::Ash, FVector(30, 0, 3), FVector(60, 52, 6));
	K.Box(C::Black, FVector(20, 0, 12), FVector(60, 46, 12));

	// ---------------- brick body: mortar core with bricks laid in courses on every face
	const float BodyBottom = 20.f, BodyTop = 104.f;
	const float HalfX = 48.f, HalfY = 58.f;
	// mortar core, hollow at the front where the firebox is
	K.Box(C::Mortar, FVector(0, 0, 26), FVector(HalfX * 2.f, HalfY * 2.f, 12));
	K.Box(C::Mortar, FVector(0, 0, 96), FVector(HalfX * 2.f, HalfY * 2.f, 16));
	K.Box(C::Mortar, FVector(0, -45, 60), FVector(HalfX * 2.f, 26, 56));
	K.Box(C::Mortar, FVector(0, 45, 60), FVector(HalfX * 2.f, 26, 56));
	K.Box(C::Mortar, FVector(-17, 0, 60), FVector(62, 64, 56));

	const float BrickH = 7.5f, Joint = 1.2f, BrickL = 21.f, Proud = 1.2f;
	const int32 Courses = FMath::FloorToInt((BodyTop - BodyBottom) / (BrickH + Joint));

	auto LayFace = [&](bool bAlongY, float FaceOffset, float FaceHalf, int32 FaceIndex)
	{
		for (int32 Row = 0; Row < Courses; ++Row)
		{
			const float Z = BodyBottom + Joint + Row * (BrickH + Joint) + BrickH * 0.5f;
			const float Start = -FaceHalf + ((Row % 2) ? BrickL * 0.5f : 0.f);
			for (float A = Start; A < FaceHalf - 2.f; A += BrickL + Joint)
			{
				const float L = FMath::Min(BrickL, FaceHalf - A);
				const float Mid = A + L * 0.5f;

				// leave the door opening on the front face
				if (FaceIndex == 0 && FMath::Abs(Mid) < 32.f && Z > 32.f && Z < 88.f)
				{
					continue;
				}

				const uint32 H = GetTypeHash(FIntVector(Row, FMath::RoundToInt(Mid), FaceIndex));
				const EVectraPropColor Col = (H % 7 == 0) ? C::BrickDark : (H % 11 == 0) ? C::Mortar : C::Brick;
				const FVector Centre = bAlongY ? FVector(FaceOffset, Mid, Z) : FVector(Mid, FaceOffset, Z);
				const FVector Size = bAlongY ? FVector(Proud * 2.f, L, BrickH) : FVector(L, Proud * 2.f, BrickH);
				K.Box(Col, Centre, Size);
			}
		}
	};
	LayFace(true, HalfX, HalfY, 0);      // front (+X)
	LayFace(true, -HalfX, HalfY, 1);     // back
	LayFace(false, HalfY, HalfX, 2);     // right (+Y)
	LayFace(false, -HalfY, HalfX, 3);    // left

	// black soot drips under the top plate
	K.Box(C::Black, FVector(HalfX + 1.5f, 5, 98), FVector(1, 14, 10));
	K.Box(C::Black, FVector(HalfX + 1.5f, -8, 93), FVector(1, 3, 18));

	// ---------------- firebox and door
	// sooty firebox: back wall, sides and floor
	K.Box(C::Black, FVector(15, 0, 60), FVector(2, 64, 56));
	K.Box(C::Black, FVector(31, -31.5f, 60), FVector(34, 1, 56));
	K.Box(C::Black, FVector(31, 31.5f, 60), FVector(34, 1, 56));
	K.Box(C::Black, FVector(31, 0, 32.5f), FVector(34, 64, 1));
	K.Box(C::Black, FVector(31, 0, 87.5f), FVector(34, 64, 1));
	K.Box(C::RustDark, FVector(HalfX + 1.5f, 0, 88), FVector(3, 68, 5));           // frame
	K.Box(C::RustDark, FVector(HalfX + 1.5f, 0, 32), FVector(3, 68, 5));
	K.Box(C::RustDark, FVector(HalfX + 1.5f, -32, 60), FVector(3, 5, 60));
	K.Box(C::RustDark, FVector(HalfX + 1.5f, 32, 60), FVector(3, 5, 60));
	// the door, swung open on its left hinge
	const FVector Hinge(HalfX + 3.f, -31.f, 60.f);
	const FRotator DoorRot(0, -55, 0);
	const FQuat DQ = DoorRot.Quaternion();
	K.Box(C::Rust, Hinge + DQ.RotateVector(FVector(0, 15, 0)), FVector(2.5f, 30, 50), DoorRot);
	for (int32 i = 0; i < 4; ++i)
	{
		K.Box(C::Black, Hinge + DQ.RotateVector(FVector(1.4f, 6 + i * 6, -14)), FVector(0.5f, 2.5f, 12), DoorRot); // air slots
	}
	K.Box(C::RustDark, Hinge + DQ.RotateVector(FVector(2.5f, 26, 4)), FVector(2, 6, 3), DoorRot);                // latch
	K.Cyl(C::Steel, Hinge + FVector(0, 0, 14), FVector(4, 4, 6));
	K.Cyl(C::Steel, Hinge + FVector(0, 0, -14), FVector(4, 4, 6));
	// charred logs inside (always there)
	K.Cyl(C::Ash, FVector(HalfX - 8, -8, 40), FVector(9, 9, 34), FRotator(0, 0, 90));
	K.Cyl(C::WoodDark, FVector(HalfX - 10, 8, 47), FVector(8, 8, 30), FRotator(0, 20, 90));

	// ---------------- top plate, grill and straps
	K.Box(C::Rust, FVector(0, 0, 106), FVector(104, 126, 3));
	K.Box(C::RustDark, FVector(0, 0, 104.2f), FVector(105, 127, 1));
	K.Box(C::RustDark, FVector(5, 30, 108.5f), FVector(56, 46, 2));                  // grill frame
	K.Box(C::Black, FVector(5, 30, 108.6f), FVector(50, 40, 2));
	for (int32 i = 0; i < 9; ++i)
	{
		K.Box(C::RustDark, FVector(5, 12 + i * 4.5f, 109.8f), FVector(50, 1.6f, 1.6f));
	}
	// steel strap with a latch around the body
	K.Box(C::RustDark, FVector(HalfX + 2.4f, 0, 94), FVector(0.8f, HalfY * 2 + 4, 2));
	K.Box(C::RustDark, FVector(-HalfX - 2.4f, 0, 94), FVector(0.8f, HalfY * 2 + 4, 2));
	K.Box(C::RustDark, FVector(0, HalfY + 2.4f, 94), FVector(HalfX * 2 + 4, 0.8f, 2));
	K.Box(C::RustDark, FVector(0, -HalfY - 2.4f, 94), FVector(HalfX * 2 + 4, 0.8f, 2));
	K.Box(C::Rust, FVector(HalfX + 3.5f, 44, 86), FVector(3, 9, 22));
	K.Box(C::Steel, FVector(HalfX + 5.5f, 44, 86), FVector(2, 4, 10));

	// ---------------- patch panels of corrugated metal
	K.Corrugated(C::Galvanized, FVector(HalfX + 2.8f, -42, 92), 28, 26, FRotator(90, 0, 0), 5.f);
	K.Corrugated(C::Rust, FVector(10, HalfY + 2.8f, 50), 58, 50, FRotator(0, 0, 90), 6.f);
	K.Box(C::RustDark, FVector(HalfX + 3.5f, -50, 99), FVector(1.5f, 2, 2));          // rivets
	K.Box(C::RustDark, FVector(HalfX + 3.5f, -34, 99), FVector(1.5f, 2, 2));

	// ---------------- chimney: rusty pipe in three bent sections with bands
	const FVector Base(-15, -32, 108);
	K.Box(C::RustDark, Base + FVector(0, 0, 2), FVector(32, 32, 4));
	K.Cyl(C::Rust, Base + FVector(0, 0, 28), FVector(22, 22, 52));
	K.Cyl(C::RustDark, Base + FVector(0, 0, 18), FVector(24, 24, 3));
	K.Cyl(C::RustDark, Base + FVector(0, 0, 40), FVector(24, 24, 3));
	K.Cyl(C::Rust, Base + FVector(-9, 0, 70), FVector(21, 21, 42), FRotator(28, 0, 0));
	K.Cyl(C::RustDark, Base + FVector(-9, 0, 70), FVector(23, 23, 3), FRotator(28, 0, 0));
	K.Cyl(C::Rust, Base + FVector(-20, 0, 105), FVector(20, 20, 36), FRotator(8, 0, 0));
	K.Cyl(C::RustDark, Base + FVector(-19, 0, 96), FVector(22, 22, 3), FRotator(8, 0, 0));
	K.Box(C::RustDark, Base + FVector(-22, 6, 124), FVector(14, 8, 4), FRotator(8, 0, 25));   // torn lip
	K.Cyl(C::Black, Base + FVector(-22, 0, 122.8f), FVector(16, 16, 1), FRotator(8, 0, 0)); // open top
	// tie wire from the plate to the pipe
	K.Box(C::Steel, Base + FVector(12, 8, 40), FVector(0.6f, 0.6f, 70), FRotator(25, 0, 10));

	// ---------------- firewood, split logs and a poker
	K.Cyl(C::Wood, FVector(70, -55, 8), FVector(16, 16, 44), FRotator(0, 70, 90));
	K.Cyl(C::WoodGrey, FVector(65, -40, 22), FVector(14, 14, 40), FRotator(0, 60, 90));
	K.Cyl(C::Wood, FVector(-45, 70, 8), FVector(15, 15, 48), FRotator(0, 10, 90));
	K.Box(C::Wood, FVector(85, 40, 6), FVector(40, 12, 12), FRotator(0, 25, 0));
	K.Box(C::WoodGrey, FVector(80, 58, 6), FVector(38, 10, 11), FRotator(0, -15, 0));
	K.Box(C::Paper, FVector(85, 40, 12.2f), FVector(40, 11, 0.4f), FRotator(0, 25, 0));  // fresh-cut face
	K.Cyl(C::Steel, FVector(62, -72, 40), FVector(2, 2, 80), FRotator(30, 0, 0));
	K.Box(C::Steel, FVector(80, -72, 6), FVector(12, 2, 2));
	// a loose brick and some rubble
	K.Box(C::Brick, FVector(60, 15, 3), FVector(20, 9, 6), FRotator(0, 15, 0));
	K.Box(C::Concrete, FVector(-60, -60, 4), FVector(12, 10, 8), FRotator(0, 40, 0));

	// ---------------- fire (only while burning)
	FVectraPropKit Fire(this, RootComponent, FireParts);
	Fire.Box(C::Ember, FVector(HalfX - 10, 0, 42), FVector(18, 50, 5));
	Fire.Box(C::Ember, FVector(HalfX - 12, -8, 58), FVector(5, 16, 26), FRotator(0, 0, 12));
	Fire.Box(C::Ember, FVector(HalfX - 14, 14, 54), FVector(5, 12, 18), FRotator(0, 0, -18));
	Fire.Box(C::Yellow, FVector(HalfX - 11, 4, 60), FVector(4, 10, 30), FRotator(0, 0, -8));
	Fire.Box(C::Ember, FVector(25, 0, 9), FVector(30, 30, 2));                       // glowing ash below
}

void AVectraFurnace::SetSwitchedOn(bool bOn)
{
	if (!HasAuthority())
	{
		return;
	}

	bSwitchedOn = bOn && GetInventory() && GetInventory()->CountItem(TEXT("wood")) > 0;
	BurnCounter = 0;
	SmeltTick();   // light or put out straight away
	ForceNetUpdate();
}

bool AVectraFurnace::CanPickUp(FText& OutReason) const
{
	if (GetInventory() && !GetInventory()->IsEmpty())
	{
		OutReason = FText::FromString(TEXT("Empty the furnace first"));
		return false;
	}
	return true;
}

float AVectraFurnace::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	const float Taken = VectraDeploy::ScaleDamage(Damage, DamageCauser);
	Health -= Taken;
	if (Health <= 0.f)
	{
		Break();
	}
	return Taken;
}

void AVectraFurnace::Break()
{
	VectraSound::Broadcast(this, TEXT("Build_Collapse_Stone"), GetActorLocation());
	// whatever was inside spills into a bag
	VectraDeploy::DropContents(this, GetInventory(), TEXT("Furnace"));
	Destroy();
}

void AVectraFurnace::ScheduleSupportCheck()
{
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SupportTimer, this, &AVectraFurnace::CheckSupport, 0.5f, false);
	}
}

void AVectraFurnace::CheckSupport()
{
	if (!VectraDeploy::HasSupport(this))
	{
		Break();
	}
}
