// Vectra - raiding and base defense: thrown explosives, the rocket launcher, and the item/recipe/deployable rows for the raid set

#include "Combat/VectraRaidTypes.h"
#include "Audio/VectraSound.h"
#include "Combat/VectraThrownCharge.h"
#include "Combat/VectraCharge.h"
#include "Defense/VectraDefenseDeployable.h"
#include "Defense/VectraAutoSentry.h"
#include "Defense/VectraPhantomCache.h"
#include "Building/VectraBuildingPiece.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Inventory/VectraItemTypes.h"
#include "Inventory/VectraInventoryComponent.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.h"
#include "ShooterProjectile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "Misc/DateTime.h"
#include "HAL/IConsoleManager.h"

namespace VectraRaid
{
	static const FName LauncherItem(TEXT("apex_launcher"));
	static const FName RocketItem(TEXT("apex_rocket"));

	FName GetLauncherItem() { return LauncherItem; }
	FName GetRocketItem() { return RocketItem; }

	const FVectraThrownStats* FindThrown(FName ItemId)
	{
		static TArray<FVectraThrownStats> Table;
		if (Table.Num() == 0)
		{
			// Numbers against walls (wood 250 HP, stone 500, sheet metal 1000, armored 2000):
			//   Slag-Flask 60:   5 for wood, 9 for stone
			//   Blast-Pack 110:  3 for wood, 5 for stone, 10 for sheet metal
			//   Pyre-Shaft:      burns wood/twig only, 12 HP/s for 10 s (2-3 for a wooden wall or door)
			//   Apex-Breacher 300: 1 for wood, 2 for stone, 4 for sheet metal, 7 for armored
			FVectraThrownStats S;

			S = FVectraThrownStats();
			S.Item = TEXT("slag_flask");
			S.Fuse = 2.5f; S.Damage = 60.f; S.PlayerDamage = 55.f; S.Radius = 200.f; S.Speed = 1500.f; S.bBlowOnStructures = true;
			S.Scale = FVector(0.16f, 0.16f, 0.22f); S.Color = FLinearColor(0.85f, 0.35f, 0.05f);
			Table.Add(S);

			S = FVectraThrownStats();
			S.Item = TEXT("blast_pack");
			S.Fuse = 5.f; S.Damage = 110.f; S.PlayerDamage = 65.f; S.Radius = 230.f; S.Speed = 1100.f; S.bSticks = true;
			S.Scale = FVector(0.12f, 0.3f, 0.3f); S.Color = FLinearColor(0.45f, 0.38f, 0.22f);
			Table.Add(S);

			S = FVectraThrownStats();
			S.Item = TEXT("pyre_shaft");
			S.Fuse = 0.f; S.Radius = 150.f; S.Speed = 2200.f; S.bSticks = true;
			S.BurnSeconds = 10.f; S.BurnBuildingDps = 12.f; S.BurnPlayerDps = 10.f;
			S.Scale = FVector(0.6f, 0.03f, 0.03f); S.Color = FLinearColor(0.95f, 0.45f, 0.1f);
			Table.Add(S);

			// grenades (Jonah's loot design): for fighting players, weak against walls
			S = FVectraThrownStats();
			S.Item = TEXT("slag_grenade");
			S.Fuse = 3.f; S.Damage = 20.f; S.PlayerDamage = 80.f; S.Radius = 350.f; S.Speed = 1600.f;
			S.Scale = FVector(0.14f); S.Color = FLinearColor(0.75f, 0.30f, 0.08f);
			Table.Add(S);

			S = FVectraThrownStats();
			S.Item = TEXT("shock_grenade");
			S.Fuse = 1.5f; S.Damage = 5.f; S.PlayerDamage = 35.f; S.Radius = 300.f; S.Speed = 1700.f; S.bSticks = true;
			S.StunSeconds = 1.25f;
			S.Scale = FVector(0.12f, 0.12f, 0.06f); S.Color = FLinearColor(0.30f, 0.65f, 1.0f);
			Table.Add(S);

			S = FVectraThrownStats();
			S.Item = TEXT("thermite_cluster");
			S.Fuse = 0.f; S.Radius = 260.f; S.Speed = 1500.f;
			S.BurnSeconds = 8.f; S.BurnBuildingDps = 6.f; S.BurnPlayerDps = 18.f;
			S.Scale = FVector(0.16f); S.Color = FLinearColor(1.0f, 0.55f, 0.10f);
			Table.Add(S);

			S = FVectraThrownStats();
			S.Item = RocketItem;
			S.Fuse = 8.f; S.Damage = 300.f; S.PlayerDamage = 85.f; S.Radius = 220.f; S.Speed = 3500.f;
			S.bGravity = false; S.bImpact = true;
			S.Scale = FVector(0.7f, 0.12f, 0.12f); S.Color = FLinearColor(0.55f, 0.3f, 0.15f);
			Table.Add(S);
		}

		for (const FVectraThrownStats& X : Table)
		{
			if (X.Item == ItemId)
			{
				return &X;
			}
		}
		return nullptr;
	}

	// ---------- table rows ----------

	static FVectraItemDef MakeRaidItem(const TCHAR* Id, const TCHAR* Name, int32 MaxStack, const FLinearColor& Color)
	{
		FVectraItemDef Def;
		Def.Id = FName(Id);
		Def.DisplayName = FText::FromString(Name);
		Def.MaxStack = MaxStack;
		Def.Color = Color;
		return Def;
	}

	void AppendItems(TArray<FVectraItemDef>& Items)
	{
		// raid tools
		Items.Add(MakeRaidItem(TEXT("slag_flask"),      TEXT("Slag-Flask"),              10, FLinearColor(0.85f, 0.35f, 0.05f)));
		Items.Add(MakeRaidItem(TEXT("blast_pack"),      TEXT("Blast-Pack"),              10, FLinearColor(0.45f, 0.38f, 0.22f)));
		Items.Add(MakeRaidItem(TEXT("pyre_shaft"),      TEXT("Pyre-Shaft"),              20, FLinearColor(0.95f, 0.45f, 0.10f)));
		Items.Add(MakeRaidItem(TEXT("apex_launcher"),   TEXT("Apex-Breacher Launcher"),   1, FLinearColor(0.35f, 0.38f, 0.30f)));
		Items.Add(MakeRaidItem(TEXT("apex_rocket"),     TEXT("Apex-Breacher Rocket"),     3, FLinearColor(0.55f, 0.30f, 0.15f)));

		// grenades (hold and click to throw, like the Slag-Flask)
		Items.Add(MakeRaidItem(TEXT("slag_grenade"),    TEXT("Slag Grenade"),             5, FLinearColor(0.75f, 0.30f, 0.08f)));
		Items.Add(MakeRaidItem(TEXT("shock_grenade"),   TEXT("Shock Grenade"),            5, FLinearColor(0.30f, 0.65f, 1.00f)));
		Items.Add(MakeRaidItem(TEXT("thermite_cluster"),TEXT("Thermite Cluster"),         5, FLinearColor(1.00f, 0.55f, 0.10f)));

		// fortifications, traps and defenses (placed like a box)
		Items.Add(MakeRaidItem(TEXT("slab_wall"),       TEXT("Slab-Bastion High Wall"),  10, FLinearColor(0.55f, 0.55f, 0.52f)));
		Items.Add(MakeRaidItem(TEXT("siege_gate"),      TEXT("Gantry Siege-Gate"),        1, FLinearColor(0.45f, 0.45f, 0.42f)));
		Items.Add(MakeRaidItem(TEXT("spike_mat"),       TEXT("Slag-Spike Mat"),           5, FLinearColor(0.50f, 0.35f, 0.25f)));
		Items.Add(MakeRaidItem(TEXT("jaw_snare"),       TEXT("Jaw-Snare"),                5, FLinearColor(0.42f, 0.30f, 0.22f)));
		Items.Add(MakeRaidItem(TEXT("shock_cap_mine"),  TEXT("Shock-Cap Mine"),           5, FLinearColor(0.40f, 0.42f, 0.38f)));
		Items.Add(MakeRaidItem(TEXT("trip_trigger"),    TEXT("Trip-Trigger Scatter"),     1, FLinearColor(0.40f, 0.28f, 0.20f)));
		Items.Add(MakeRaidItem(TEXT("sentinel_sentry"), TEXT("Sentinel Auto-Sentry"),     1, FLinearColor(0.30f, 0.34f, 0.30f)));
		Items.Add(MakeRaidItem(TEXT("resonance_alarm"), TEXT("Resonance Impact Alarm"),   1, FLinearColor(0.70f, 0.20f, 0.15f)));
		Items.Add(MakeRaidItem(TEXT("phantom_cache"),   TEXT("Phantom Cache"),            1, FLinearColor(0.50f, 0.34f, 0.18f)));
	}

	static FVectraRecipe MakeRaidRecipe(const TCHAR* Category, const TCHAR* Output, int32 Amount, int32 Bench, float Seconds,
		std::initializer_list<TPair<const TCHAR*, int32>> Cost, int32 Blueprint)
	{
		FVectraRecipe R;
		R.Category = Category;
		R.Output = FName(Output);
		R.OutputAmount = Amount;
		R.Workbench = Bench;
		R.Seconds = Seconds;
		R.BlueprintScrap = Blueprint;
		for (const TPair<const TCHAR*, int32>& C : Cost)
		{
			R.Cost.Add({ FName(C.Key), C.Value });
		}
		return R;
	}

	void AppendRecipes(TArray<FVectraRecipe>& Recipes)
	{
		//                     category          output             amt bench secs  cost                                                                                    blueprint
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("pyre_shaft"),      3, 1,  4.f, { {TEXT("wood"), 30}, {TEXT("sulfur"), 20}, {TEXT("cloth"), 5} }, 50));
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("slag_flask"),      1, 1,  4.f, { {TEXT("gunpowder"), 60}, {TEXT("metal_fragments"), 20} }, 75));
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("blast_pack"),      1, 1,  8.f, { {TEXT("slag_flask"), 4}, {TEXT("rope"), 1}, {TEXT("cloth"), 10} }, 150));
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("apex_rocket"),     1, 3, 10.f, { {TEXT("gunpowder"), 200}, {TEXT("metal_pipe"), 2}, {TEXT("metal_fragments"), 50} }, 500));
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("apex_launcher"),   1, 3, 30.f, { {TEXT("hq_metal"), 40}, {TEXT("metal_pipe"), 4}, {TEXT("trigger_group"), 1} }, 750));

		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("slag_grenade"),    1, 1,  4.f, { {TEXT("gunpowder"), 20}, {TEXT("metal_fragments"), 30}, {TEXT("cloth"), 2} }, 75));
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("shock_grenade"),   2, 2,  5.f, { {TEXT("gunpowder"), 10}, {TEXT("tech_trash"), 1}, {TEXT("metal_fragments"), 25} }, 150));
		Recipes.Add(MakeRaidRecipe(TEXT("Explosives"), TEXT("thermite_cluster"),1, 2,  5.f, { {TEXT("sulfur"), 40}, {TEXT("charcoal"), 30}, {TEXT("metal_fragments"), 25}, {TEXT("cloth"), 5} }, 200));

		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("slab_wall"),          1, 0, 10.f, { {TEXT("stone"), 500} }, 0));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("spike_mat"),          1, 0,  6.f, { {TEXT("wood"), 300}, {TEXT("metal_fragments"), 75} }, 0));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("phantom_cache"),      1, 0,  6.f, { {TEXT("wood"), 100}, {TEXT("gunpowder"), 20} }, 0));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("jaw_snare"),          1, 1,  6.f, { {TEXT("metal_fragments"), 200}, {TEXT("spring_coil"), 1} }, 50));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("resonance_alarm"),    1, 1,  8.f, { {TEXT("metal_fragments"), 75}, {TEXT("tech_trash"), 1} }, 50));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("siege_gate"),         1, 1, 15.f, { {TEXT("stone"), 500}, {TEXT("metal_fragments"), 200}, {TEXT("gears"), 1} }, 75));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("trip_trigger"),       1, 1, 10.f, { {TEXT("wood"), 200}, {TEXT("metal_fragments"), 150}, {TEXT("metal_pipe"), 1}, {TEXT("spring_coil"), 1} }, 100));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("shock_cap_mine"),     1, 1,  6.f, { {TEXT("gunpowder"), 30}, {TEXT("metal_fragments"), 50} }, 125));
		Recipes.Add(MakeRaidRecipe(TEXT("Defense"), TEXT("sentinel_sentry"),    1, 2, 30.f, { {TEXT("hq_metal"), 20}, {TEXT("metal_fragments"), 300}, {TEXT("tech_trash"), 3}, {TEXT("gears"), 2}, {TEXT("servo_motor"), 1}, {TEXT("optic_lens"), 1} }, 500));
	}

	void AppendDeployables(TArray<FVectraDeployableInfo>& Infos)
	{
		auto Add = [&Infos](const TCHAR* Id, UClass* Class, const FVector& Half, const FVector& Centre, int32 Variant)
		{
			FVectraDeployableInfo Info;
			Info.Item = FName(Id);
			Info.Class = Class;
			Info.HalfExtent = Half;
			Info.CentreOffset = Centre;
			Info.Variant = Variant;
			Infos.Add(Info);
		};

		using K = EVectraDefenseKind;
		UClass* Defense = AVectraDefenseDeployable::StaticClass();
		Add(TEXT("slab_wall"),       Defense, FVector(20.f, 150.f, 300.f), FVector(0.f, 0.f, 302.f), static_cast<int32>(K::SlabWall));
		Add(TEXT("siege_gate"),      Defense, FVector(20.f, 150.f, 300.f), FVector(0.f, 0.f, 302.f), static_cast<int32>(K::SiegeGate));
		Add(TEXT("spike_mat"),       Defense, FVector(100.f, 100.f, 10.f), FVector(0.f, 0.f, 12.f),  static_cast<int32>(K::SpikeMat));
		Add(TEXT("jaw_snare"),       Defense, FVector(35.f, 35.f, 8.f),    FVector(0.f, 0.f, 10.f),  static_cast<int32>(K::JawSnare));
		Add(TEXT("shock_cap_mine"),  Defense, FVector(25.f, 25.f, 6.f),    FVector(0.f, 0.f, 8.f),   static_cast<int32>(K::ShockCapMine));
		Add(TEXT("resonance_alarm"), Defense, FVector(20.f, 15.f, 30.f),   FVector(0.f, 0.f, 32.f),  static_cast<int32>(K::ResonanceAlarm));
		Add(TEXT("sentinel_sentry"), AVectraAutoSentry::StaticClass(),   FVector(45.f, 45.f, 70.f), FVector(0.f, 0.f, 72.f), 0);
		Add(TEXT("trip_trigger"),    AVectraAutoSentry::StaticClass(),   FVector(30.f, 40.f, 35.f), FVector(0.f, 0.f, 37.f), 1);
		Add(TEXT("phantom_cache"),   AVectraPhantomCache::StaticClass(), FVector(32.f, 22.f, 18.f), FVector(0.f, 0.f, 20.f), 0);
	}

	// ---------- throwing and firing ----------

	static FName RaidHeldItem(const AShooterCharacter* Character)
	{
		const UVectraInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
		const int32 Slot = Character ? Character->GetSelectedHotbarSlot() : INDEX_NONE;
		return (Inventory && Inventory->IsValidSlot(Slot)) ? Inventory->GetSlot(Slot).ItemId : NAME_None;
	}

	bool HandlePrimary(AShooterCharacter* Character)
	{
		const FName Held = RaidHeldItem(Character);
		if (Held != LauncherItem && !FindThrown(Held))
		{
			return false;
		}

		Character->ServerUseRaidItem();
		return true;
	}

	void ServerUse(AShooterCharacter* Character)
	{
		UWorld* World = Character ? Character->GetWorld() : nullptr;
		UVectraInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
		if (!World || !Inventory || Character->IsDead() || Character->IsDowned())
		{
			return;
		}

		const FName Held = RaidHeldItem(Character);
		const bool bLauncher = Held == LauncherItem;
		const FName Ammo = bLauncher ? RocketItem : Held;
		const FVectraThrownStats* Stats = FindThrown(Ammo);
		if (!Stats)
		{
			return;
		}

		// a throw every 0.6 s, a rocket every 1.5 s
		static TMap<TWeakObjectPtr<AShooterCharacter>, double> NextUse;
		const double Now = World->GetTimeSeconds();
		if (const double* Next = NextUse.Find(Character))
		{
			if (Now < *Next)
			{
				return;
			}
		}

		if (Inventory->CountItem(Ammo) <= 0)
		{
			Character->ClientNotice(FString::Printf(TEXT("No %s"), *VectraItems::GetDisplayName(Ammo).ToString()));
			return;
		}

		NextUse.Add(Character, Now + (bLauncher ? 1.5 : 0.6));
		for (auto It = NextUse.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}

		const FRotator Aim = Character->GetBaseAimRotation();
		FVector Direction = Aim.Vector();
		if (Stats->bGravity)
		{
			// throws go a little up from where you look, so a lob reaches a second-floor wall
			Direction = (Direction + FVector(0.f, 0.f, 0.15f)).GetSafeNormal();
		}

		const FVector Start = Character->GetPawnViewLocation() + Aim.Vector() * 50.f;
		if (AVectraThrownCharge::Launch(World, *Stats, Start, Direction * Stats->Speed, Character))
		{
			Inventory->RemoveItem(Ammo, 1);
			VectraSound::Broadcast(Character, bLauncher ? TEXT("Gun_apex_launcher_Fire") : TEXT("Throw_Whoosh"), Start);
		}
	}

	// ---------- raid feedback ----------

	FString DescribeCauser(const AActor* Causer)
	{
		if (const AVectraCharge* Charge = Cast<AVectraCharge>(Causer))
		{
			return VectraItems::GetDisplayName(Charge->ChargeItem).ToString();
		}
		if (const AShooterProjectile* Projectile = Cast<AShooterProjectile>(Causer))
		{
			return Projectile->IsExplosive() ? TEXT("40mm shell") : TEXT("Gunfire");
		}
		if (Cast<AVectraDefenseDeployable>(Causer) || Cast<AVectraPhantomCache>(Causer))
		{
			return TEXT("Trap");
		}
		return TEXT("Melee");
	}

	static TAutoConsoleVariable<int32> CVarDefenseTargetsEveryone(
		TEXT("Vectra.DefenseTargetsEveryone"), 0,
		TEXT("Testing: 1 = sentries and traps treat every player (owner and team too) as an enemy"));

	bool IsHostileTo(const AActor* Defense, const FString& OwnerId, const AShooterCharacter* Player)
	{
		if (!Defense || !Player || Player->IsDead() || Player->IsSleeping())
		{
			return false;
		}

		if (CVarDefenseTargetsEveryone.GetValueOnGameThread() != 0)
		{
			return true;
		}

		const FString Id = UVectraBuildingSubsystem::GetPlayerId(Player);
		if (Id.IsEmpty() || Id == OwnerId)
		{
			return false;
		}

		if (const AVectraWorldState* State = AVectraWorldState::Get(Defense))
		{
			if (!OwnerId.IsEmpty() && State->AreTeammates(OwnerId, Id))
			{
				return false;
			}
		}

		// anyone on the tool cupboard here (or their teammate) is a friend
		const UVectraBuildingSubsystem* Buildings = Defense->GetWorld() ? Defense->GetWorld()->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
		return !(Buildings && Buildings->HasBuildingPrivilege(Defense->GetActorLocation(), Id));
	}

	void OnPieceDamaged(AVectraBuildingPiece* Piece, float Applied, AController* Instigator, AActor* Causer, bool bDestroyed)
	{
		UWorld* World = Piece ? Piece->GetWorld() : nullptr;
		UVectraBuildingSubsystem* Buildings = World ? World->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
		if (!Buildings)
		{
			return;
		}

		const AShooterCharacter* Attacker = Instigator ? Cast<AShooterCharacter>(Instigator->GetPawn()) : nullptr;
		const FString AttackerId = Attacker ? UVectraBuildingSubsystem::GetPlayerId(Attacker) : FString();
		const FString AttackerName = (Instigator && Instigator->PlayerState) ? Instigator->PlayerState->GetPlayerName() : FString(TEXT("someone"));

		AVectraBuildingPiece* Cupboard = Buildings->FindCupboard(Piece->BuildingId);

		// owners knocking down their own walls don't fill the log or set off alarms
		if (Cupboard && !AttackerId.IsEmpty() && Buildings->IsAuthorizedOnCupboard(Cupboard, AttackerId))
		{
			return;
		}

		const FString PieceName = (Piece->PieceType == EVectraPieceType::Door)
			? VectraBuild::GetUpgradeLabel(Piece->PieceType, Piece->Grade) + (Piece->Grade < EVectraBuildGrade::Metal ? TEXT(" Door") : TEXT(""))
			: FString::Printf(TEXT("%s %s"), *VectraBuild::GetGradeName(Piece->Grade).ToString(), *VectraBuild::GetPieceName(Piece->PieceType).ToString());
		const FString What = DescribeCauser(Causer);

		// Core Registry: one line per piece every 10 s while it's being hit, and always when it breaks
		static TMap<TWeakObjectPtr<AVectraBuildingPiece>, double> LastLogged;
		const double Now = World->GetTimeSeconds();
		const double* Last = LastLogged.Find(Piece);
		if (Cupboard && (bDestroyed || !Last || Now - *Last > 10.0))
		{
			LastLogged.Add(Piece, Now);
			const FString Time = FDateTime::UtcNow().ToString(TEXT("%H:%M"));
			Cupboard->AddRaidLogEntry(bDestroyed
				? FString::Printf(TEXT("%s UTC  BREACHED: %s by %s (%s)"), *Time, *PieceName, *What, *AttackerName)
				: FString::Printf(TEXT("%s UTC  %s hit %s, -%d HP (%s)"), *Time, *What, *PieceName, FMath::RoundToInt(Applied), *AttackerName));

			for (auto It = LastLogged.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}
		}

		// Resonance Impact Alarms within 30 m
		const FVector Where = Piece->GetActorLocation();
		for (TActorIterator<AVectraDefenseDeployable> It(World); It; ++It)
		{
			if (It->GetKind() == EVectraDefenseKind::ResonanceAlarm && FVector::DistSquared(It->GetActorLocation(), Where) < FMath::Square(3000.f))
			{
				It->TriggerAlarm(Where, FString::Printf(TEXT("%s hit by %s"), *PieceName, *What), AttackerId);
			}
		}
	}
}
