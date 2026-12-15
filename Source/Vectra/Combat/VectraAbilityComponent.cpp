// Vectra - the character a player picked: tactical (Q), ultimate (Z) and passive

#include "Combat/VectraAbilityComponent.h"
#include "Combat/VectraAbilityActor.h"
#include "Combat/VectraHeroTypes.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Building/VectraBuildingPiece.h"
#include "Crafting/VectraDeployable.h"
#include "Crafting/VectraSleepingBag.h"
#include "Movement/VectraMovementComponent.h"
#include "Survival/VectraSurvivalComponent.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

UVectraAbilityComponent::UVectraAbilityComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
	SetIsReplicatedByDefault(true);
}

void UVectraAbilityComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UVectraAbilityComponent, Hero);
	DOREPLIFETIME_CONDITION(UVectraAbilityComponent, TacticalReadyTime, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UVectraAbilityComponent, UltimateReadyTime, COND_OwnerOnly);
}

AShooterCharacter* UVectraAbilityComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

float UVectraAbilityComponent::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UVectraAbilityComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyPassives();
}

// =====================================================================================
//  Hero and passives
// =====================================================================================

void UVectraAbilityComponent::SetHero(uint8 NewHero)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (!VectraHeroes::IsValid(NewHero))
	{
		NewHero = VectraHeroes::None;
	}

	if (NewHero != Hero)
	{
		Hero = NewHero;

		// a fresh pick: tactical ready, ultimate has to charge
		const float Now = GetServerTime();
		TacticalReadyTime = Now;
		UltimateReadyTime = Now + VectraHeroes::Get(Hero).UltimateCooldown * 0.5f;
	}

	ApplyPassives();
}

void UVectraAbilityComponent::OnRep_Hero()
{
	ApplyPassives();
}

void UVectraAbilityComponent::ApplyPassives()
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	// Vex: mantles 40% faster (runs on server and owner so movement prediction matches)
	if (UVectraMovementComponent* Move = Character->GetVectraMovement())
	{
		if (BaseMantleUpTime < 0.f)
		{
			BaseMantleUpTime = Move->MantleUpTime;
			BaseMantleOverTime = Move->MantleOverTime;
		}
		const float Scale = (Hero == VectraHeroes::Vex) ? 0.6f : 1.f;
		Move->MantleUpTime = BaseMantleUpTime * Scale;
		Move->MantleOverTime = BaseMantleOverTime * Scale;
	}

	// Patch: healing items heal 25% more
	if (UVectraSurvivalComponent* Survival = Character->GetSurvivalComponent())
	{
		Survival->HealingMultiplier = (Hero == VectraHeroes::Patch) ? 1.25f : 1.f;
	}
}

float UVectraAbilityComponent::GetBuildCostMultiplier(const AShooterCharacter* Character)
{
	const UVectraAbilityComponent* Abilities = Character ? Character->GetAbilityComponent() : nullptr;
	return (Abilities && Abilities->Hero == VectraHeroes::Forge) ? 0.75f : 1.f;
}

float UVectraAbilityComponent::GetExplosionDamageMultiplier(const AShooterCharacter* Character)
{
	const UVectraAbilityComponent* Abilities = Character ? Character->GetAbilityComponent() : nullptr;
	return (Abilities && Abilities->Hero == VectraHeroes::Bulwark) ? 0.75f : 1.f;
}

float UVectraAbilityComponent::GetReviveSpeedMultiplier(const AShooterCharacter* Character)
{
	const UVectraAbilityComponent* Abilities = Character ? Character->GetAbilityComponent() : nullptr;
	return (Abilities && Abilities->Hero == VectraHeroes::Patch) ? 2.f : 1.f;
}

// =====================================================================================
//  Cooldowns and HUD
// =====================================================================================

float UVectraAbilityComponent::GetTacticalCooldownLeft() const
{
	return FMath::Max(0.f, TacticalReadyTime - GetServerTime());
}

float UVectraAbilityComponent::GetUltimateCooldownLeft() const
{
	return FMath::Max(0.f, UltimateReadyTime - GetServerTime());
}

FText UVectraAbilityComponent::GetHudText() const
{
	if (!VectraHeroes::IsValid(Hero))
	{
		return FText::FromString(TEXT("No character picked  -  press H"));
	}

	const VectraHeroes::FHeroInfo& Info = VectraHeroes::Get(Hero);
	auto Status = [](float Left)
	{
		return Left <= 0.f ? FString(TEXT("ready")) : FString::Printf(TEXT("%ds"), FMath::CeilToInt(Left));
	};

	return FText::FromString(FString::Printf(TEXT("%s\n[Q] %s  %s\n[Z] %s  %s"),
		Info.Name, Info.Tactical, *Status(GetTacticalCooldownLeft()), Info.Ultimate, *Status(GetUltimateCooldownLeft())));
}

// =====================================================================================
//  Using abilities
// =====================================================================================

void UVectraAbilityComponent::UseTactical()
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || Character->IsDowned() || !VectraHeroes::IsValid(Hero))
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextLocalUse)
	{
		return;
	}
	NextLocalUse = Now + 0.3;

	if (GetTacticalCooldownLeft() > 0.f)
	{
		Character->ClientNotice(FString::Printf(TEXT("%s ready in %ds"), VectraHeroes::Get(Hero).Tactical, FMath::CeilToInt(GetTacticalCooldownLeft())));
		return;
	}

	// the grapple pulls you on your own screen right away; the server does the same pull
	if (Hero == VectraHeroes::Vex && !Character->HasAuthority())
	{
		FVector Point;
		if (FindGrappleTarget(Point))
		{
			const FVector Dir = (Point - Character->GetActorLocation()).GetSafeNormal();
			Character->LaunchCharacter(Dir * 1800.f + FVector(0, 0, 350.f), true, true);
		}
	}

	ServerUseAbility(false);
}

void UVectraAbilityComponent::UseUltimate()
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || Character->IsDowned() || !VectraHeroes::IsValid(Hero))
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextLocalUse)
	{
		return;
	}
	NextLocalUse = Now + 0.3;

	if (GetUltimateCooldownLeft() > 0.f)
	{
		Character->ClientNotice(FString::Printf(TEXT("%s ready in %ds"), VectraHeroes::Get(Hero).Ultimate, FMath::CeilToInt(GetUltimateCooldownLeft())));
		return;
	}

	ServerUseAbility(true);
}

void UVectraAbilityComponent::ServerUseAbility_Implementation(bool bUltimate)
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || Character->IsDowned() || !VectraHeroes::IsValid(Hero))
	{
		return;
	}

	const float Now = GetServerTime();
	if ((bUltimate ? UltimateReadyTime : TacticalReadyTime) > Now + 0.25f)
	{
		return;
	}

	if (ExecuteAbility(bUltimate))
	{
		const VectraHeroes::FHeroInfo& Info = VectraHeroes::Get(Hero);
		if (bUltimate)
		{
			UltimateReadyTime = Now + Info.UltimateCooldown;
		}
		else
		{
			TacticalReadyTime = Now + Info.TacticalCooldown;
		}
	}
}

bool UVectraAbilityComponent::FindGrappleTarget(FVector& OutPoint) const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character || !GetWorld())
	{
		return false;
	}

	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * 4000.f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraGrapple), false, Character);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}

	// Jonah's rule: no grappling onto building pieces, deployables or ability walls
	const AActor* HitActor = Hit.GetActor();
	if (Cast<AVectraBuildingPiece>(HitActor) || Cast<IVectraDeployable>(HitActor) || Cast<AVectraAbilityActor>(HitActor) || Cast<APawn>(HitActor))
	{
		return false;
	}

	// ...and nothing that would drop you inside someone else's building privilege
	if (const UVectraBuildingSubsystem* Buildings = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>())
	{
		if (Buildings->IsBuildingBlocked(Hit.ImpactPoint, UVectraBuildingSubsystem::GetPlayerId(Character)))
		{
			return false;
		}
	}

	OutPoint = Hit.ImpactPoint;
	return true;
}

bool UVectraAbilityComponent::FindDeployPoint(float Range, FVector& OutPoint) const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character || !GetWorld())
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraAbilityDeploy), false, Character);
	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * Range;

	FHitResult Hit;
	FVector Point = End;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		Point = Hit.ImpactPoint;
	}

	// drop to the ground
	FHitResult Ground;
	if (!GetWorld()->LineTraceSingleByChannel(Ground, Point + FVector(0, 0, 50), Point - FVector(0, 0, 1500), ECC_Visibility, Params))
	{
		return false;
	}

	OutPoint = Ground.ImpactPoint;
	return true;
}

bool UVectraAbilityComponent::IsBlockedByPrivilege(const FVector& Location) const
{
	const UVectraBuildingSubsystem* Buildings = GetWorld() ? GetWorld()->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
	return Buildings && Buildings->IsBuildingBlocked(Location, UVectraBuildingSubsystem::GetPlayerId(GetCharacter()));
}

bool UVectraAbilityComponent::ExecuteAbility(bool bUltimate)
{
	AShooterCharacter* Character = GetCharacter();
	const FRotator Facing(0.f, Character->GetActorRotation().Yaw, 0.f);
	const FVector Fwd = Facing.Vector();

	auto DeployAt = [&](EVectraAbilityActor Kind, const FVector& Location, const FRotator& Rotation) -> bool
	{
		if (IsBlockedByPrivilege(Location))
		{
			Character->ClientNotice(TEXT("Can't use that in someone else's building privilege"));
			return false;
		}
		return AVectraAbilityActor::SpawnAbility(Character, Kind, FTransform(Rotation, Location)) != nullptr;
	};

	FVector Point;

	switch (Hero)
	{
	case VectraHeroes::Vex:
		if (!bUltimate)
		{
			if (!FindGrappleTarget(Point))
			{
				Character->ClientNotice(TEXT("Nothing to grapple (not buildings or bases)"));
				return false;
			}
			const FVector Dir = (Point - Character->GetActorLocation()).GetSafeNormal();
			Character->LaunchCharacter(Dir * 1800.f + FVector(0, 0, 350.f), true, true);
			return true;
		}
		// jump pad at your feet, launching the way you face
		return DeployAt(EVectraAbilityActor::JumpPad, Character->GetActorLocation() - FVector(0, 0, Character->GetSimpleCollisionHalfHeight()), Facing);

	case VectraHeroes::Warden:
		if (!bUltimate)
		{
			// heat scan: 60 m around you, marks last 5 s for the whole team
			ScanForTeam(Character, Character->GetActorLocation(), 6000.f, 0, 5.f);
			Character->ClientNotice(TEXT("Heat scan"));
			return true;
		}
		if (!FindDeployPoint(3000.f, Point))
		{
			Character->ClientNotice(TEXT("Aim at the ground to send the drone"));
			return false;
		}
		return DeployAt(EVectraAbilityActor::ReconDrone, Point + FVector(0, 0, 2000.f), Facing);

	case VectraHeroes::Bulwark:
		if (!bUltimate)
		{
			if (!FindDeployPoint(3000.f, Point))
			{
				return false;
			}
			return DeployAt(EVectraAbilityActor::Smoke, Point, Facing);
		}
		return DeployAt(EVectraAbilityActor::ShieldWall, Character->GetActorLocation() + Fwd * 350.f - FVector(0, 0, Character->GetSimpleCollisionHalfHeight()), Facing);

	case VectraHeroes::Patch:
		if (!bUltimate)
		{
			return DeployAt(EVectraAbilityActor::HealDrone, Character->GetActorLocation() + FVector(0, 0, 120.f), Facing);
		}
		if (!FindDeployPoint(400.f, Point))
		{
			Character->ClientNotice(TEXT("Aim at the ground to place the beacon"));
			return false;
		}
		if (IsBlockedByPrivilege(Point))
		{
			Character->ClientNotice(TEXT("Can't use that in someone else's building privilege"));
			return false;
		}
		return AVectraSleepingBag::SpawnBeacon(Character, FTransform(Facing, Point)) != nullptr;

	case VectraHeroes::Forge:
		if (!FindDeployPoint(bUltimate ? 800.f : 500.f, Point))
		{
			Character->ClientNotice(TEXT("Aim at the ground"));
			return false;
		}
		return DeployAt(bUltimate ? EVectraAbilityActor::FerroWall : EVectraAbilityActor::Barricade, Point, Facing);

	default:
		return false;
	}
}

// =====================================================================================
//  Scans
// =====================================================================================

bool UVectraAbilityComponent::IsInsideOwnBase(const AShooterCharacter* Character)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	const UVectraBuildingSubsystem* Buildings = World ? World->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
	if (!Buildings)
	{
		return false;
	}

	// a roof or floor of a building over their head...
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraInsideBase), false, Character);
	FHitResult Hit;
	const FVector Start = Character->GetActorLocation();
	if (!World->LineTraceSingleByChannel(Hit, Start, Start + FVector(0, 0, 1500.f), ECC_Visibility, Params) || !Cast<AVectraBuildingPiece>(Hit.GetActor()))
	{
		return false;
	}

	// ...in a base they (or their team) are authorized on
	const FString Id = UVectraBuildingSubsystem::GetPlayerId(Character);
	return Buildings->HasBuildingPrivilege(Character->GetActorLocation(), Id);
}

void UVectraAbilityComponent::ScanForTeam(AShooterCharacter* Owner, const FVector& Centre, float Radius, uint8 MarkerKind, float Duration, bool bOnlyMoving, bool bOwnerOnly)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || !Owner->HasAuthority())
	{
		return;
	}

	const AVectraWorldState* State = AVectraWorldState::Get(Owner);
	const FString OwnerId = UVectraBuildingSubsystem::GetPlayerId(Owner);

	TArray<FVector_NetQuantize> Found;
	TArray<AShooterCharacter*> Team;
	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		AShooterCharacter* Other = *It;
		if (Other == Owner || Other->IsDead())
		{
			continue;
		}

		const FString OtherId = UVectraBuildingSubsystem::GetPlayerId(Other);
		const bool bTeammate = State && State->AreTeammates(OwnerId, OtherId);
		if (bTeammate)
		{
			Team.Add(Other);
			continue;
		}

		if (FVector::DistSquared(Other->GetActorLocation(), Centre) > FMath::Square(Radius))
		{
			continue;
		}
		if (bOnlyMoving && Other->GetVelocity().Size2D() < 250.f)
		{
			continue;
		}
		if (IsInsideOwnBase(Other))
		{
			continue;
		}

		Found.Add(Other->GetActorLocation());
	}

	if (Found.Num() == 0 && bOnlyMoving)
	{
		return;   // the passive sense only sends when there's something to show
	}

	Owner->ClientShowMarkers(Found, MarkerKind, Duration);
	if (!bOwnerOnly)
	{
		for (AShooterCharacter* Mate : Team)
		{
			Mate->ClientShowMarkers(Found, MarkerKind, Duration);
		}
	}
}

void UVectraAbilityComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Warden passive: a faint marker on enemies moving within 35 m
	AShooterCharacter* Character = GetCharacter();
	if (Hero != VectraHeroes::Warden || !Character || !Character->HasAuthority() || Character->IsDead())
	{
		return;
	}

	SenseTimer += DeltaTime;
	if (SenseTimer >= 1.f)
	{
		SenseTimer = 0.f;
		ScanForTeam(Character, Character->GetActorLocation(), 3500.f, 1, 1.2f, true, true);
	}
}
