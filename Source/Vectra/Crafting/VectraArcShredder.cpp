// Vectra - Arc-Shredder at the outposts

#include "Crafting/VectraArcShredder.h"
#include "Audio/VectraSound.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Combat/VectraAttachmentTypes.h"
#include "Crafting/VectraPropKit.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "World/VectraPOIMarker.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogVectraArcShredder, Log, All);

using C = EVectraPropColor;

namespace VectraShred
{
	// loot-only things (no recipe to halve). "scrap" is Flux-Core
	static const TMap<FName, TArray<FVectraItemStack>>& GetTable()
	{
		static TMap<FName, TArray<FVectraItemStack>> Table;
		if (Table.Num() == 0)
		{
			auto Add = [](const TCHAR* Item, std::initializer_list<TPair<const TCHAR*, int32>> Yield)
			{
				TArray<FVectraItemStack>& Out = Table.Add(FName(Item));
				for (const TPair<const TCHAR*, int32>& Y : Yield)
				{
					Out.Add(FVectraItemStack(FName(Y.Key), Y.Value));
				}
			};
			Add(TEXT("rope"),          { {TEXT("scrap"), 2},   {TEXT("cloth"), 8} });
			Add(TEXT("metal_pipe"),    { {TEXT("scrap"), 5},   {TEXT("metal_fragments"), 10} });
			Add(TEXT("spring_coil"),   { {TEXT("scrap"), 6},   {TEXT("metal_fragments"), 10} });
			Add(TEXT("alloy_plate"),   { {TEXT("scrap"), 5},   {TEXT("metal_fragments"), 15} });
			Add(TEXT("trigger_group"), { {TEXT("scrap"), 10},  {TEXT("metal_fragments"), 15} });
			Add(TEXT("gears"),         { {TEXT("scrap"), 10},  {TEXT("metal_fragments"), 13} });
			Add(TEXT("optic_lens"),    { {TEXT("scrap"), 15} });
			Add(TEXT("tech_trash"),    { {TEXT("scrap"), 20},  {TEXT("hq_metal"), 1} });
			Add(TEXT("servo_motor"),   { {TEXT("scrap"), 20},  {TEXT("hq_metal"), 2} });
			// loot-only top gear: duplicates are worth the most Flux-Core
			Add(TEXT("obsidian_helm"), { {TEXT("scrap"), 50},  {TEXT("hq_metal"), 8} });
			Add(TEXT("ember_lmg"),     { {TEXT("scrap"), 100}, {TEXT("hq_metal"), 15}, {TEXT("metal_pipe"), 1}, {TEXT("spring_coil"), 1} });
		}
		return Table;
	}

	// Flux-Core that went into one of this item, counting the Flux-Core inside its crafted components
	static float EmbeddedFluxCore(FName Item, int32 Depth = 0)
	{
		if (Item == TEXT("scrap"))
		{
			return 1.f;
		}
		const int32 RecipeIndex = VectraCrafting::FindRecipeFor(Item);
		if (RecipeIndex == INDEX_NONE || Depth > 8)
		{
			return 0.f;
		}
		const FVectraRecipe& Recipe = VectraCrafting::GetRecipes()[RecipeIndex];
		float Total = 0.f;
		for (const FVectraRecipeCost& Cost : Recipe.Cost)
		{
			Total += Cost.Amount * EmbeddedFluxCore(Cost.Item, Depth + 1);
		}
		return Total / FMath::Max(1, Recipe.OutputAmount);
	}

	// Flux-Core on top of the half recipe for craftable guns and armor, by the bench they need
	// (Jonah's rule: duplicate high-tier weapons give 25 / 50 / 100). Now that components can be crafted,
	// the bonus is capped at 40% of the Flux-Core that went into the item, so craft -> shred always loses some
	static int32 BonusFluxCore(const FVectraRecipe& Recipe)
	{
		if (Recipe.Category != TEXT("Weapons") && Recipe.Category != TEXT("Armor"))
		{
			return 0;
		}
		int32 Bonus = 0;
		switch (Recipe.Workbench)
		{
		case 0:  Bonus = 2; break;
		case 1:  Bonus = 10; break;
		case 2:  Bonus = 25; break;
		default: Bonus = 50; break;
		}
		const int32 Cap = FMath::FloorToInt(EmbeddedFluxCore(Recipe.Output) * 0.4f);
		return FMath::Min(Bonus, Cap);
	}
}

AVectraArcShredder::AVectraArcShredder()
{
	ContainerType = EVectraContainerType::Storage;
	bDestroyWhenEmpty = false;
	SetNetCullDistanceSquared(FMath::Square(25000.f));

	// the crate cube root stays as an invisible anchor; colliders and shapes hang off it
	Mesh->SetVisibility(false);
	Mesh->SetHiddenInGame(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Art = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));
	Art->SetupAttachment(RootComponent);
	Art->SetVisibility(false);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVectraArcShredder::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraArcShredder, bSwitchedOn);
}

void AVectraArcShredder::BeginPlay()
{
	// Storage containers don't size themselves in the base class
	if (UVectraInventoryComponent* Inv = GetInventory())
	{
		Inv->NumSlots = InputSlots + OutputSlots;
	}

	Super::BeginPlay();
}

FText AVectraArcShredder::GetContainerTitle() const
{
	return FText::FromString(bSwitchedOn ? TEXT("Arc-Shredder (running)  -  top row in, bottom row out") : TEXT("Arc-Shredder (off)  -  top row in, bottom row out"));
}

bool AVectraArcShredder::GetShredYield(FName Item, TArray<FVectraItemStack>& Out)
{
	Out.Reset();
	if (Item.IsNone() || Item == TEXT("scrap"))
	{
		return false;
	}

	if (const TArray<FVectraItemStack>* Row = VectraShred::GetTable().Find(Item))
	{
		Out = *Row;
		return true;
	}

	const int32 RecipeIndex = VectraCrafting::FindRecipeFor(Item);
	if (RecipeIndex == INDEX_NONE)
	{
		return false;
	}

	const FVectraRecipe& Recipe = VectraCrafting::GetRecipes()[RecipeIndex];
	static const TSet<FString> Shreddable = { TEXT("Weapons"), TEXT("Armor"), TEXT("Tools"), TEXT("Medical"), TEXT("Locks"), TEXT("Attachments"), TEXT("Shields") };
	if (!Shreddable.Contains(Recipe.Category) || Recipe.OutputAmount != 1)
	{
		return false;
	}

	// half the recipe back (rounded down); anything that would round to 0 is lost
	for (const FVectraRecipeCost& Cost : Recipe.Cost)
	{
		const int32 Back = Cost.Amount / 2;
		if (Back > 0)
		{
			Out.Add(FVectraItemStack(Cost.Item, Back));
		}
	}

	const int32 Bonus = VectraShred::BonusFluxCore(Recipe);
	if (Bonus > 0)
	{
		if (FVectraItemStack* Existing = Out.FindByPredicate([](const FVectraItemStack& S) { return S.ItemId == TEXT("scrap"); }))
		{
			Existing->Quantity += Bonus;
		}
		else
		{
			Out.Add(FVectraItemStack(TEXT("scrap"), Bonus));
		}
	}
	return Out.Num() > 0;
}

int32 AVectraArcShredder::FindInputSlot() const
{
	const UVectraInventoryComponent* Inv = GetInventory();
	if (!Inv)
	{
		return INDEX_NONE;
	}

	TArray<FVectraItemStack> Yield;
	for (int32 i = 0; i < InputSlots; ++i)
	{
		if (Inv->IsValidSlot(i) && !Inv->GetSlots()[i].IsEmpty() && GetShredYield(Inv->GetSlots()[i].ItemId, Yield))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

bool AVectraArcShredder::SetSwitchedOn(bool bOn)
{
	if (!HasAuthority())
	{
		return false;
	}

	bSwitchedOn = bOn && FindInputSlot() != INDEX_NONE;
	if (bSwitchedOn)
	{
		GetWorldTimerManager().SetTimer(ShredTimer, this, &AVectraArcShredder::ShredTick, SecondsPerItem, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(ShredTimer);
	}
	OnRep_SwitchedOn();
	ForceNetUpdate();
	return bSwitchedOn == bOn;
}

void AVectraArcShredder::OnRep_SwitchedOn()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bWasOn = RunLoop != nullptr;
	if (bWasOn != bSwitchedOn)
	{
		VectraSound::Play(this, bSwitchedOn ? TEXT("Shredder_Start") : TEXT("Shredder_Stop"), GetActorLocation());
	}
	VectraSound::SetLoop(RunLoop, bSwitchedOn, TEXT("Shredder_Loop"), RootComponent);
}

void AVectraArcShredder::ShredTick()
{
	UVectraInventoryComponent* Inv = GetInventory();
	const int32 Slot = FindInputSlot();
	if (!Inv || Slot == INDEX_NONE)
	{
		SetSwitchedOn(false);
		return;
	}

	FVectraItemStack Input = Inv->GetSlots()[Slot];
	TArray<FVectraItemStack> Yield;
	GetShredYield(Input.ItemId, Yield);

	// a gun gives back the rounds that were in it
	const FName Ammo = VectraItems::GetAmmoItem(Input.ItemId);
	if (!Ammo.IsNone() && Input.Loaded > 0)
	{
		Yield.Add(FVectraItemStack(Ammo, Input.Loaded));
	}

	// ...and the attachments fitted to it
	TArray<FName> Fitted;
	VectraAttachments::GetFittedItems(Input.Mods, Fitted);
	for (const FName& Part : Fitted)
	{
		Yield.Add(FVectraItemStack(Part, 1));
	}

	// everything has to fit in the bottom row, or nothing happens
	const TArray<FVectraItemStack> Before = Inv->GetSlots();
	const int32 First = InputSlots;
	const int32 Last = InputSlots + OutputSlots - 1;
	bool bFits = true;
	for (const FVectraItemStack& Out : Yield)
	{
		if (Inv->AddItem(Out.ItemId, Out.Quantity, First, Last) > 0)
		{
			bFits = false;
			break;
		}
	}
	if (!bFits)
	{
		for (int32 i = 0; i < Before.Num(); ++i)
		{
			Inv->SetSlot(i, Before[i]);
		}
		SetSwitchedOn(false);
		return;
	}

	Input.Quantity -= 1;
	Input.Loaded = 0;
	Input.Mods = 0;
	if (Input.Quantity <= 0)
	{
		Input.Clear();
	}
	Inv->SetSlot(Slot, Input);
	VectraSound::Broadcast(this, TEXT("Shredder_Output"), GetActorLocation());
}

void AVectraArcShredder::ApplyLook()
{
	if (!bPropBuilt)
	{
		bPropBuilt = true;
		BuildProp();
	}
}

void AVectraArcShredder::BuildProp()
{
	FVectraPropKit::AddCollider(this, RootComponent, FVector(0, 0, 80), FVector(120, 160, 160));

	if (UStaticMesh* ArtAsset = ArtMesh.LoadSynchronous())
	{
		Art->SetStaticMesh(ArtAsset);
		Art->SetVisibility(true);
		return;
	}

	// placeholder: a boxy machine with a hopper on top, a chute and an output tray (Astra replaces it)
	FVectraPropKit K(this, RootComponent, Parts);
	K.Box(C::Concrete, FVector(0, 0, 5), FVector(130, 170, 10));
	K.Box(C::Galvanized, FVector(0, 0, 70), FVector(110, 150, 120));
	K.Box(C::RustDark, FVector(56, 0, 70), FVector(2, 152, 6));
	K.Box(C::RustDark, FVector(56, 0, 115), FVector(2, 152, 6));
	K.Box(C::Yellow, FVector(56, -60, 92), FVector(3, 20, 30));                      // warning panel
	K.Box(C::Black, FVector(57, -60, 92), FVector(1, 14, 24));
	K.Box(C::Rust, FVector(-10, 20, 145), FVector(80, 80, 30));                      // hopper
	K.Box(C::Black, FVector(-10, 20, 160), FVector(64, 64, 2));
	K.Box(C::Steel, FVector(60, 40, 40), FVector(30, 50, 8), FRotator(-20, 0, 0));   // output chute
	K.Box(C::RustDark, FVector(80, 40, 20), FVector(24, 56, 6));                     // tray
	K.Cyl(C::Steel, FVector(-40, -55, 140), FVector(20, 20, 40));                    // motor
	K.Cyl(C::Red, FVector(57, 55, 100), FVector(10, 10, 4), FRotator(90, 0, 0));    // big button
}

void AVectraArcShredder::SpawnAtOutposts(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Count = 0;
	for (TActorIterator<AVectraPOIMarker> It(World); It; ++It)
	{
		const FVector Centre = It->GetActorLocation();
		const float Radius = It->GetRadiusCm() * 0.5f;

		// a flat spot near the middle of the outpost
		for (int32 Attempt = 0; Attempt < 30; ++Attempt)
		{
			const float Angle = FMath::FRandRange(0.f, 2.f * PI);
			const float Dist = Radius * FMath::Sqrt(FMath::FRand());
			const FVector XY = Centre + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);

			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, FVector(XY.X, XY.Y, Centre.Z + 60000.f), FVector(XY.X, XY.Y, Centre.Z - 60000.f), ECC_Visibility))
			{
				continue;
			}
			if (Hit.ImpactNormal.Z < 0.9f || Hit.ImpactPoint.Z < 150.f || Cast<AVectraLootContainer>(Hit.GetActor()))
			{
				continue;
			}

			// room for the machine
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(Hit.GetActor());
			if (World->OverlapAnyTestByChannel(Hit.ImpactPoint + FVector(0, 0, 100), FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeBox(FVector(80, 100, 90)), Query))
			{
				continue;
			}

			const FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
			if (World->SpawnActor<AVectraArcShredder>(AVectraArcShredder::StaticClass(), Hit.ImpactPoint, Facing, Params))
			{
				++Count;
			}
			break;
		}
	}
	UE_LOG(LogVectraArcShredder, Log, TEXT("Spawned %d Arc-Shredders at outposts"), Count);
}

namespace
{
	// dev: Vectra.SpawnArcShredder puts one 3 m in front of the first player
	FAutoConsoleCommandWithWorld SpawnArcShredderCommand(
		TEXT("Vectra.SpawnArcShredder"),
		TEXT("Server: spawn an Arc-Shredder in front of the first player"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn || World->GetNetMode() == NM_Client)
			{
				return;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			const FVector Forward = FRotator(0.f, Pawn->GetActorRotation().Yaw, 0.f).Vector();
			FHitResult Hit;
			FVector Spot = Pawn->GetActorLocation() + Forward * 300.f;
			if (World->LineTraceSingleByChannel(Hit, Spot + FVector(0, 0, 500), Spot - FVector(0, 0, 2000), ECC_Visibility))
			{
				Spot = Hit.ImpactPoint;
			}
			World->SpawnActor<AVectraArcShredder>(AVectraArcShredder::StaticClass(), Spot, FRotator(0.f, Pawn->GetActorRotation().Yaw + 180.f, 0.f), Params);
		}));
}
