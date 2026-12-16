// Vectra - food, water, healing items and slow health regen

#include "Survival/VectraSurvivalComponent.h"
#include "Audio/VectraSound.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "Combat/VectraShieldTypes.h"
#include "Combat/VectraAbilityComponent.h"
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

	auto S = [](const TCHAR* Id, float Shield, float Secs, float Cooldown)
	{
		FVectraConsumable X;
		X.Item = FName(Id);
		X.Shield = Shield;
		X.ShieldSeconds = Secs;
		X.UseCooldown = Cooldown;
		return X;
	};

	static const TArray<FVectraConsumable> Table = {
		//  item                 instant  over  secs  cal   water  cooldown
		// Jonah's loot design: Cloth Wrap Bandage 25 over 3 s, Adrenaline Pen 40, Medkit-Nano 100 now,
		// Phoenix Injector full heal and full shield over 6 s
		C(TEXT("bandage"),          0.f, 25.f, 3.f,   0.f,   0.f,  3.0f),
		// Adrenaline Pen also gives a 5 s, +20% run speed boost (Jonah approved, 2026-12-15)
		[&]() { FVectraConsumable X = C(TEXT("medical_syringe"), 25.f, 15.f, 3.f, 0.f, 0.f, 2.5f); X.SpeedBoost = 1.2f; X.SpeedSeconds = 5.f; return X; }(),
		// Grapple Fuel Canister: tactical ability ready again, for any character (Jonah approved the pick)
		[&]() { FVectraConsumable X = C(TEXT("grapple_fuel"), 0.f, 0.f, 0.f, 0.f, 0.f, 10.0f); X.bRefillsTactical = true; return X; }(),
		C(TEXT("trauma_kit"),     100.f,  0.f, 0.f,   0.f,   0.f,  5.0f),
		[&]() { FVectraConsumable X = C(TEXT("phoenix_injector"), 0.f, 100.f, 6.f, 100.f, 50.f, 6.0f); X.Shield = 150.f; X.ShieldSeconds = 6.f; return X; }(),
		// shields (Jonah's loot design): need a shield chest piece worn; 150 fills any vest
		//  item                    shield  secs  cooldown
		S(TEXT("scrap_battery"),       25.f, 3.f, 3.0f),
		S(TEXT("shield_cell_bundle"),  50.f, 4.f, 4.0f),
		S(TEXT("overcharge_core"),    150.f, 5.f, 5.0f),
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
	const float MaxShield = VectraShields::GetMaxShield(Character->GetWearInventory());
	const bool bWantsShield = Use->Shield > 0.f && MaxShield > 0.f
		&& VectraShields::GetShield(Character->GetWearInventory()) + ShieldPool < MaxShield - 0.5f;
	UVectraAbilityComponent* Abilities = Character->GetAbilityComponent();
	const bool bWantsTactical = Use->bRefillsTactical && Abilities && Abilities->GetTacticalCooldownLeft() > 0.f;
	const bool bWantsBoost = Use->SpeedBoost > 1.f;
	if (!(bHeals && bHurt) && !bWantsFood && !bWantsWater && !bWantsShield && !bWantsTactical && !bWantsBoost)
	{
		if (Use->bRefillsTactical)
		{
			Character->ClientNotice(TEXT("Your tactical is already ready"));
		}
		else if (Use->Shield > 0.f && !bHeals && MaxShield <= 0.f)
		{
			Character->ClientNotice(TEXT("Wear a vest to hold a shield"));
		}
		else
		{
			Character->ClientNotice(TEXT("You don't need that right now"));
		}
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

	// shields charge up over a few seconds, like Apex cells and batteries (no healing multiplier)
	if (Use->Shield > 0.f && MaxShield > 0.f)
	{
		const float Secs = FMath::Max(0.1f, Use->ShieldSeconds);
		ShieldPool = FMath::Min(ShieldPool + Use->Shield, MaxShield);
		ShieldRate = FMath::Max(ShieldRate, Use->Shield / Secs);
	}

	if (bWantsTactical)
	{
		Abilities->RefillTactical();
	}
	if (bWantsBoost && Use->SpeedSeconds > 0.f)
	{
		Character->ApplySpeedBoost(Use->SpeedBoost, Use->SpeedSeconds);
	}

	// use sound for everyone nearby (bandage rip, syringe hiss, shield cell charge, eating, drinking)
	FName UseCue = TEXT("Item_Eat");
	if (Item == TEXT("bandage"))                  UseCue = TEXT("Heal_Bandage");
	else if (Item == TEXT("medical_syringe"))     UseCue = TEXT("Heal_Syringe");
	else if (Item == TEXT("trauma_kit"))          UseCue = TEXT("Heal_Medkit");
	else if (Item == TEXT("phoenix_injector"))    UseCue = TEXT("Heal_Injector");
	else if (Item == TEXT("grapple_fuel"))        UseCue = TEXT("Item_FuelCanister");
	else if (Item == TEXT("overcharge_core"))     UseCue = TEXT("Shield_Battery");
	else if (Use->Shield > 0.f)                   UseCue = TEXT("Shield_Cell");
	else if (Use->Water > 0.f && Use->Calories <= 0.f) UseCue = TEXT("Item_Drink");
	VectraSound::Broadcast(Character, UseCue, Character->GetActorLocation());

	Character->ClientNotice(FString::Printf(TEXT("Used %s"), *VectraItems::GetDisplayName(Item).ToString()));
}

void UVectraSurvivalComponent::SetValues(float InCalories, float InWater)
{
	Calories = FMath::Clamp(InCalories, 0.f, MaxCalories);
	Water = FMath::Clamp(InWater, 0.f, MaxWater);
	HealPool = HealRate = 0.f;
	ShieldPool = ShieldRate = 0.f;
}

void UVectraSurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (Character && Character->IsDead())
	{
		// nothing carries over to the next life
		HealPool = HealRate = 0.f;
		ShieldPool = ShieldRate = 0.f;
	}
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

	// shield charging from batteries, cells and cores. Stops if the vest comes off or is full
	if (ShieldPool > 0.f)
	{
		const float Step = FMath::Min(ShieldPool, ShieldRate * DeltaTime);
		const float Added = VectraShields::AddShield(Character->GetWearInventory(), Step);
		ShieldPool = Added > 0.f ? ShieldPool - Step : 0.f;
		if (ShieldPool <= 0.f)
		{
			ShieldPool = 0.f;
			ShieldRate = 0.f;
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
