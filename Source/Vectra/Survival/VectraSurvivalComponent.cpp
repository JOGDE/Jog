// Vectra - food, water, healing items and slow health regen

#include "Survival/VectraSurvivalComponent.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "ShooterCharacter.h"

UVectraSurvivalComponent::UVectraSurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
	SetIsReplicatedByDefault(true);
}

void UVectraSurvivalComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UVectraSurvivalComponent, Calories, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UVectraSurvivalComponent, Water, COND_OwnerOnly);
}

const FVectraConsumable* UVectraSurvivalComponent::GetConsumable(FName Item)
{
	auto C = [](const TCHAR* Id, float Instant, float Over, float Secs, float Cal, float Wat, float Cooldown)
	{
		FVectraConsumable X;
		X.Item = FName(Id);
		X.InstantHeal = Instant;
		X.HealOverTime = Over;
		X.HealSeconds = Secs;
		X.Calories = Cal;
		X.Water = Wat;
		X.UseCooldown = Cooldown;
		return X;
	};

	static const TArray<FVectraConsumable> Table = {
		//  item                 instant  over  secs  cal   water  cooldown
		// Jonah's loot design: Cloth Wrap Bandage 25 over 3 s, Adrenaline Pen 40, Medkit-Nano 100 now,
		// Phoenix Injector full heal over 6 s (shield halves wait for the shield system)
		C(TEXT("bandage"),          0.f, 25.f, 3.f,   0.f,   0.f,  3.0f),
		C(TEXT("medical_syringe"), 25.f, 15.f, 3.f,   0.f,   0.f,  2.5f),
		C(TEXT("trauma_kit"),     100.f,  0.f, 0.f,   0.f,   0.f,  5.0f),
		C(TEXT("phoenix_injector"), 0.f, 100.f, 6.f, 100.f, 50.f,  6.0f),
		C(TEXT("can_of_beans"),     0.f,  5.f, 5.f, 150.f,  15.f,  1.5f),
		C(TEXT("granola_bar"),      0.f,  3.f, 3.f,  80.f,   0.f,  1.0f),
		C(TEXT("field_ration"),     0.f,  8.f, 6.f, 300.f,  40.f,  2.0f),
		C(TEXT("water_bottle"),     0.f,  0.f, 0.f,   0.f, 120.f,  1.0f),
		C(TEXT("berries"),          0.f,  2.f, 2.f,  20.f,   6.f,  0.6f),
		C(TEXT("cactus_flesh"),     0.f,  2.f, 2.f,  30.f,  20.f,  0.8f),
	};

	for (const FVectraConsumable& X : Table)
	{
		if (X.Item == Item)
		{
			return &X;
		}
	}
	return nullptr;
}

AShooterCharacter* UVectraSurvivalComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

static FName HeldItemOf(const AShooterCharacter* Character)
{
	if (!Character || !Character->GetInventory())
	{
		return NAME_None;
	}
	const int32 Slot = Character->GetSelectedHotbarSlot();
	return Slot >= 0 ? Character->GetInventory()->GetSlot(Slot).ItemId : NAME_None;
}

bool UVectraSurvivalComponent::HandlePrimary()
{
	if (!GetConsumable(HeldItemOf(GetCharacter())))
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextLocalUse)
	{
		NextLocalUse = Now + 0.5;
		ServerUseHeld();
	}
	return true;
}

void UVectraSurvivalComponent::ServerUseHeld_Implementation()
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || Character->IsDowned() || !Character->GetInventory())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextUseTime)
	{
		return;
	}

	const int32 Slot = Character->GetSelectedHotbarSlot();
	const FName Item = HeldItemOf(Character);
	const FVectraConsumable* Use = GetConsumable(Item);
	if (!Use || Slot < 0)
	{
		return;
	}

	// nothing to gain: don't waste it
	const bool bHurt = Character->GetHealth() < Character->GetMaxHealth() - 0.5f;
	const bool bWantsFood = Use->Calories > 0.f && Calories < MaxCalories - 5.f;
	const bool bWantsWater = Use->Water > 0.f && Water < MaxWater - 5.f;
	const bool bHeals = Use->InstantHeal + Use->HealOverTime > 0.f;
	if (!(bHeals && bHurt) && !bWantsFood && !bWantsWater)
	{
		Character->ClientNotice(TEXT("You don't need that right now"));
		return;
	}

	FVectraItemStack Stack = Character->GetInventory()->GetSlot(Slot);
	Stack.Quantity -= 1;
	if (Stack.Quantity <= 0)
	{
		Stack.Clear();
	}
	Character->GetInventory()->SetSlot(Slot, Stack);

	NextUseTime = Now + Use->UseCooldown;
	Calories = FMath::Min(MaxCalories, Calories + Use->Calories);
	Water = FMath::Min(MaxWater, Water + Use->Water);

	// numbers in the table are on a 100-health scale
	const float Scale = Character->GetMaxHealth() / 100.f * HealingMultiplier;
	Character->Heal(Use->InstantHeal * Scale);
	if (Use->HealOverTime > 0.f && Use->HealSeconds > 0.f)
	{
		HealPool += Use->HealOverTime * Scale;
		HealRate = FMath::Max(HealRate, Use->HealOverTime * Scale / Use->HealSeconds);
	}

	Character->ClientNotice(FString::Printf(TEXT("Used %s"), *VectraItems::GetDisplayName(Item).ToString()));
}

void UVectraSurvivalComponent::SetValues(float InCalories, float InWater)
{
	Calories = FMath::Clamp(InCalories, 0.f, MaxCalories);
	Water = FMath::Clamp(InWater, 0.f, MaxWater);
}

void UVectraSurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->HasAuthority() || Character->IsDead() || Character->IsDowned() || !Character->IsPlayerControlled())
	{
		return;
	}

	// drain: a full stomach lasts ~80 minutes, full water ~50 minutes; sprinting burns more
	const float Burn = Character->GetVelocity().Size2D() > 500.f ? 1.6f : 1.f;
	Calories = FMath::Max(0.f, Calories - 0.10f * Burn * DeltaTime);
	Water = FMath::Max(0.f, Water - 0.08f * Burn * DeltaTime);

	// healing over time from bandages, syringes and food
	if (HealPool > 0.f)
	{
		const float Step = FMath::Min(HealPool, HealRate * DeltaTime);
		HealPool -= Step;
		Character->Heal(Step);
		if (HealPool <= 0.f)
		{
			HealRate = 0.f;
		}
	}

	// starving or thirsty: lose 1 HP every 2 seconds for each
	if (Calories <= 0.f || Water <= 0.f)
	{
		StarveTimer += DeltaTime;
		if (StarveTimer >= 2.f)
		{
			StarveTimer = 0.f;
			const float Damage = (Calories <= 0.f ? 1.f : 0.f) + (Water <= 0.f ? 1.f : 0.f);
			Character->TakeStarvationDamage(Damage * Character->GetMaxHealth() / 100.f);
		}
	}
	else if (Calories > 200.f && Water > 100.f && Character->GetTimeSinceDamaged() > 10.f)
	{
		// well fed: slow natural regen
		Character->Heal(0.15f * DeltaTime * Character->GetMaxHealth() / 100.f);
	}
}
