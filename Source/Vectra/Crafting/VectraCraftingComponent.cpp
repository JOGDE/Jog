// Vectra - the player's crafting queue

#include "Crafting/VectraCraftingComponent.h"
#include "Audio/VectraSound.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Crafting/VectraWorkbench.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "ShooterCharacter.h"
#include "Crafting/VectraBlueprintSave.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Kismet/GameplayStatics.h"

UVectraCraftingComponent::UVectraCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
	SetIsReplicatedByDefault(true);
}

void UVectraCraftingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UVectraCraftingComponent, Queue, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UVectraCraftingComponent, KnownBlueprints, COND_OwnerOnly);
}

AShooterCharacter* UVectraCraftingComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

float UVectraCraftingComponent::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	const AGameStateBase* GS = World->GetGameState();
	return GS ? static_cast<float>(GS->GetServerWorldTimeSeconds()) : World->GetTimeSeconds();
}

int32 UVectraCraftingComponent::GetNearbyWorkbenchLevel() const
{
	const AActor* Owner = GetOwner();
	return Owner ? AVectraWorkbench::GetWorkbenchLevelNear(GetWorld(), Owner->GetActorLocation()) : 0;
}

FText UVectraCraftingComponent::GetBlockReason(int32 RecipeIndex) const
{
	const TArray<FVectraRecipe>& Recipes = VectraCrafting::GetRecipes();
	const AShooterCharacter* Character = GetCharacter();
	if (!Recipes.IsValidIndex(RecipeIndex) || !Character || !Character->GetInventory())
	{
		return FText::FromString(TEXT("Unavailable"));
	}

	const FVectraRecipe& Recipe = Recipes[RecipeIndex];
	if (!IsKnown(RecipeIndex))
	{
		// tech tree: the blueprint before this one in its branch comes first
		const int32 Needed = VectraCrafting::GetPrerequisite(RecipeIndex);
		if (Needed != INDEX_NONE && !IsKnown(Needed))
		{
			return FText::FromString(FString::Printf(TEXT("Blueprint: learn %s first (%s tech tree)"),
				*VectraItems::GetDisplayName(Recipes[Needed].Output).ToString(), *VectraCrafting::GetBenchName(VectraCrafting::GetTreeLevel(Recipe))));
		}

		const int32 Bench = FMath::Max(1, Recipe.Workbench);
		if (GetNearbyWorkbenchLevel() < Bench)
		{
			return FText::FromString(FString::Printf(TEXT("Blueprint: learn at a Workbench Level %d (%d Flux-Core)"), Bench, Recipe.BlueprintScrap));
		}
		if (Character->GetInventory()->CountItem(TEXT("scrap")) < Recipe.BlueprintScrap)
		{
			return FText::FromString(FString::Printf(TEXT("Blueprint: need %d Flux-Core to learn"), Recipe.BlueprintScrap));
		}
		return FText::FromString(FString::Printf(TEXT("Click to learn the blueprint (%d Flux-Core)"), Recipe.BlueprintScrap));
	}

	if (Recipe.Workbench > GetNearbyWorkbenchLevel())
	{
		return FText::FromString(FString::Printf(TEXT("Needs Workbench Level %d nearby"), Recipe.Workbench));
	}

	for (const FVectraRecipeCost& C : Recipe.Cost)
	{
		if (Character->GetInventory()->CountItem(C.Item) < C.Amount)
		{
			return FText::FromString(FString::Printf(TEXT("Need %d %s"), C.Amount, *VectraItems::GetDisplayName(C.Item).ToString()));
		}
	}

	if (Queue.Num() >= MaxQueue)
	{
		return FText::FromString(TEXT("Crafting queue full"));
	}

	return FText::GetEmpty();
}

void UVectraCraftingComponent::RequestCraft(int32 RecipeIndex)
{
	if (!IsKnown(RecipeIndex))
	{
		ServerLearn(RecipeIndex);
		return;
	}

	if (GetBlockReason(RecipeIndex).IsEmpty())
	{
		ServerCraft(RecipeIndex);
	}
}

bool UVectraCraftingComponent::IsKnown(int32 RecipeIndex) const
{
	const TArray<FVectraRecipe>& Recipes = VectraCrafting::GetRecipes();
	if (!Recipes.IsValidIndex(RecipeIndex))
	{
		return false;
	}
	const FVectraRecipe& Recipe = Recipes[RecipeIndex];
	return Recipe.BlueprintScrap <= 0 || KnownBlueprints.Contains(Recipe.Output);
}

void UVectraCraftingComponent::ServerLearn_Implementation(int32 RecipeIndex)
{
	AShooterCharacter* Character = GetCharacter();
	const TArray<FVectraRecipe>& Recipes = VectraCrafting::GetRecipes();
	if (!Character || Character->IsDead() || !Character->GetInventory() || !Recipes.IsValidIndex(RecipeIndex) || IsKnown(RecipeIndex))
	{
		return;
	}

	const FVectraRecipe& Recipe = Recipes[RecipeIndex];
	const int32 Needed = VectraCrafting::GetPrerequisite(RecipeIndex);
	if (Needed != INDEX_NONE && !IsKnown(Needed))
	{
		Character->ClientNotice(FString::Printf(TEXT("Learn %s first"), *VectraItems::GetDisplayName(Recipes[Needed].Output).ToString()));
		return;
	}

	if (GetNearbyWorkbenchLevel() < FMath::Max(1, Recipe.Workbench) ||
		Character->GetInventory()->CountItem(TEXT("scrap")) < Recipe.BlueprintScrap)
	{
		return;
	}

	Character->GetInventory()->RemoveItem(TEXT("scrap"), Recipe.BlueprintScrap);
	KnownBlueprints.AddUnique(Recipe.Output);
	SaveBlueprints();
	Character->ClientNotice(FString::Printf(TEXT("Learned: %s"), *VectraItems::GetDisplayName(Recipe.Output).ToString()));
	VectraSound::Broadcast(Character, TEXT("Craft_Learn"), Character->GetActorLocation());
}

FString UVectraCraftingComponent::GetSaveSlot() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	FString Id = UVectraBuildingSubsystem::GetPlayerId(Pawn);
	if (Id.IsEmpty())
	{
		return FString();
	}

	// keep it file-name safe
	for (TCHAR& C : Id)
	{
		if (!FChar::IsAlnum(C))
		{
			C = TEXT('_');
		}
	}
	return TEXT("VectraBlueprints_") + Id;
}

void UVectraCraftingComponent::LoadBlueprints()
{
	KnownBlueprints.Reset();

	const FString Slot = GetSaveSlot();
	if (Slot.IsEmpty() || !UGameplayStatics::DoesSaveGameExist(Slot, 0))
	{
		return;
	}

	const UVectraBlueprintSave* Save = Cast<UVectraBlueprintSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	if (Save && Save->Month == UVectraBlueprintSave::GetCurrentMonth())
	{
		KnownBlueprints = Save->Blueprints;
	}
	// a save from an earlier month is the monthly blueprint wipe: start empty
}

void UVectraCraftingComponent::SaveBlueprints() const
{
	const FString Slot = GetSaveSlot();
	if (Slot.IsEmpty())
	{
		return;
	}

	UVectraBlueprintSave* Save = Cast<UVectraBlueprintSave>(UGameplayStatics::CreateSaveGameObject(UVectraBlueprintSave::StaticClass()));
	Save->Month = UVectraBlueprintSave::GetCurrentMonth();
	Save->Blueprints = KnownBlueprints;
	UGameplayStatics::SaveGameToSlot(Save, Slot, 0);
}

void UVectraCraftingComponent::ServerCraft_Implementation(int32 RecipeIndex)
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || !GetBlockReason(RecipeIndex).IsEmpty())
	{
		return;
	}

	const FVectraRecipe& Recipe = VectraCrafting::GetRecipes()[RecipeIndex];
	for (const FVectraRecipeCost& C : Recipe.Cost)
	{
		Character->GetInventory()->RemoveItem(C.Item, C.Amount);
	}

	const float Start = Queue.Num() > 0 ? FMath::Max(GetServerTime(), Queue.Last().FinishTime) : GetServerTime();

	FVectraCraftJob Job;
	Job.Recipe = RecipeIndex;
	Job.Duration = Recipe.Seconds;
	Job.FinishTime = Start + Recipe.Seconds;
	Queue.Add(Job);
	VectraSound::Broadcast(Character, TEXT("Craft_Start"), Character->GetActorLocation());
}

void UVectraCraftingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->HasAuthority() || Queue.Num() == 0)
	{
		return;
	}

	const float Now = GetServerTime();
	while (Queue.Num() > 0 && Queue[0].FinishTime <= Now)
	{
		const FVectraRecipe& Recipe = VectraCrafting::GetRecipes()[Queue[0].Recipe];
		Queue.RemoveAt(0);

		if (Character->IsDead() || !Character->GetInventory())
		{
			continue;
		}

		const int32 Leftover = Character->GetInventory()->AddItem(Recipe.Output, Recipe.OutputAmount);
		VectraSound::Broadcast(Character, TEXT("Craft_Done"), Character->GetActorLocation());
		Character->ClientGatherFeedback(Recipe.Output, Recipe.OutputAmount - Leftover);
		if (Leftover > 0)
		{
			Character->DropItemAtFeet(Recipe.Output, Leftover);
		}
	}
}

FText UVectraCraftingComponent::GetQueueText() const
{
	if (Queue.Num() == 0)
	{
		return FText::GetEmpty();
	}

	const FVectraRecipe& Recipe = VectraCrafting::GetRecipes()[Queue[0].Recipe];
	const float Left = FMath::Max(0.f, Queue[0].FinishTime - GetServerTime());
	FString Text = FString::Printf(TEXT("Crafting %s  %.0fs"), *VectraItems::GetDisplayName(Recipe.Output).ToString(), FMath::CeilToFloat(Left));
	if (Queue.Num() > 1)
	{
		Text += FString::Printf(TEXT("   (+%d queued)"), Queue.Num() - 1);
	}
	return FText::FromString(Text);
}
