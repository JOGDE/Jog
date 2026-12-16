// Vectra - the character a player picked: tactical (Q), ultimate (Z) and passive

#include "Combat/VectraAbilityComponent.h"
#include "Audio/VectraSound.h"
#include "Combat/VectraAbilityActor.h"
#include "Combat/VectraReconDrone.h"
#include "Combat/VectraHeroTypes.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Building/VectraBuildingPiece.h"
#include "Crafting/VectraDeployable.h"
#include "Crafting/VectraSleepingBag.h"
#include "Movement/VectraMovementComponent.h"
#include "Survival/VectraSurvivalComponent.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.h"
#include "AI/ShooterNPC.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Vectra.h"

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
		const bool bFirstPick = Hero == VectraHeroes::None;
		Hero = NewHero;
		StopGrapple(false);

		// first pick: both ready. Switching later keeps any cooldown
		// that's still running, so swapping characters can't be used to skip it
		const float Now = GetServerTime();
		if (bFirstPick)
		{
			TacticalReadyTime = Now;
			UltimateReadyTime = Now;
		}
		else
		{
			TacticalReadyTime = FMath::Max(TacticalReadyTime, Now);
			UltimateReadyTime = FMath::Max(UltimateReadyTime, Now + VectraHeroes::Get(Hero).UltimateCooldown * 0.5f);
		}
	}

	ApplyPassives();
}

void UVectraAbilityComponent::OnRep_Hero()
{
	ApplyPassives();
}

void UVectraAbilityComponent::ApplyPassives()
{
	// skins and other looks follow the character (every machine)
	OnHeroChanged.Broadcast();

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

bool UVectraAbilityComponent::RefillTactical()
{
	if (!VectraHeroes::IsValid(Hero) || GetTacticalCooldownLeft() <= 0.f)
	{
		return false;
	}
	TacticalReadyTime = GetServerTime();
	return true;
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

	if (const AShooterCharacter* Character = GetCharacter())
	{
		if (const AVectraReconDrone* Drone = Character->GetPilotedDrone())
		{
			return FText::FromString(FString::Printf(TEXT("RECON DRONE  %ds left\nWASD fly where you look, Space up\n[Z] back to your body"), FMath::CeilToInt(Drone->GetTimeLeft())));
		}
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
	UE_LOG(LogVectra, Log, TEXT("Ability: Q pressed (hero %d)"), (int32)Hero);
	if (!Character || Character->IsDead() || Character->IsDowned())
	{
		return;
	}
	if (!VectraHeroes::IsValid(Hero))
	{
		Character->ClientNotice(TEXT("Pick a character first (H)"));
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
			StartGrapple(Point);
		}
	}

	ServerUseAbility(false);
}

void UVectraAbilityComponent::UseUltimate()
{
	AShooterCharacter* Character = GetCharacter();
	UE_LOG(LogVectra, Log, TEXT("Ability: Z pressed (hero %d)"), (int32)Hero);
	if (!Character || Character->IsDead() || Character->IsDowned())
	{
		return;
	}
	if (!VectraHeroes::IsValid(Hero))
	{
		Character->ClientNotice(TEXT("Pick a character first (H)"));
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
		UE_LOG(LogVectra, Log, TEXT("Ability: server refused (no character picked on the server, dead or downed)"));
		return;
	}

	const float Now = GetServerTime();
	if ((bUltimate ? UltimateReadyTime : TacticalReadyTime) > Now + 0.25f)
	{
		UE_LOG(LogVectra, Log, TEXT("Ability: server says still cooling down"));
		return;
	}

	const bool bUsed = ExecuteAbility(bUltimate);
	UE_LOG(LogVectra, Log, TEXT("Ability: server ran %s for hero %d: %s"), bUltimate ? TEXT("ultimate") : TEXT("tactical"), (int32)Hero, bUsed ? TEXT("used") : TEXT("refused"));
	if (bUsed)
	{
		const VectraHeroes::FHeroInfo& Info = VectraHeroes::Get(Hero);
		Character->ClientNotice(bUltimate ? Info.Ultimate : Info.Tactical);
		// Ability_<Hero>_Tactical / _Ultimate: grapple shot, scan pulse, smoke launcher, drone launch, wall slam...
		VectraSound::Broadcast(Character, VectraSound::Make(TEXT("Ability"), Info.Name, bUltimate ? TEXT("Ultimate") : TEXT("Tactical")), Character->GetActorLocation());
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

/** How far the grapple reaches (100 m, Jonah's call) */
static constexpr float VectraGrappleRange = 10000.f;

bool UVectraAbilityComponent::FindGrappleTarget(FVector& OutPoint) const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character || !GetWorld())
	{
		return false;
	}

	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * VectraGrappleRange;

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
			StartGrapple(Point);
			return true;
		}
		// jump pad on the ground under you, launching the way you face
		if (!FindGroundBelow(Character->GetActorLocation(), Point))
		{
			Character->ClientNotice(TEXT("Stand on the ground to place the jump pad"));
			return false;
		}
		// the pad throws you about 15 m: don't let it land anyone in someone else's base
		for (const float Ahead : { 500.f, 1000.f, 1500.f, 2000.f })
		{
			if (IsBlockedByPrivilege(Point + Fwd * Ahead))
			{
				Character->ClientNotice(TEXT("Too close to someone else's base for a jump pad"));
				return false;
			}
		}
		return DeployAt(EVectraAbilityActor::JumpPad, Point, Facing);

	case VectraHeroes::Warden:
		if (!bUltimate)
		{
			// heat scan: 60 m around you, marks last 5 s for the whole team
			ScanForTeam(Character, Character->GetActorLocation(), 6000.f, 0, 5.f);
			Character->ClientNotice(TEXT("Heat scan"));
			return true;
		}
		{
			// a drone you fly: it lifts off just in front of you and takes over your controls
			const FVector Start = Character->GetActorLocation() + Fwd * 80.f + FVector(0.f, 0.f, 120.f);
			if (IsBlockedByPrivilege(Start))
			{
				Character->ClientNotice(TEXT("Can't use that in someone else's building privilege"));
				return false;
			}
			return AVectraReconDrone::SpawnFor(Character, Start, Character->GetControlRotation()) != nullptr;
		}

	case VectraHeroes::Bulwark:
		if (!bUltimate)
		{
			if (!FindDeployPoint(3000.f, Point))
			{
				return false;
			}
			return DeployAt(EVectraAbilityActor::Smoke, Point, Facing);
		}
		if (!FindGroundBelow(Character->GetActorLocation() + Fwd * 350.f, Point))
		{
			Character->ClientNotice(TEXT("No ground in front of you for the shield"));
			return false;
		}
		return DeployAt(EVectraAbilityActor::ShieldWall, Point, Facing);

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
		{
			// walls can't be dropped on top of someone (no trapping players, no pushing them through bases)
			const FVector Half = bUltimate ? FVector(14.f, 300.f, 200.f) : FVector(8.f, 120.f, 60.f);
			if (IsBlockedByPlayer(Point + FVector(0.f, 0.f, Half.Z), Facing, Half))
			{
				Character->ClientNotice(TEXT("Someone is standing there"));
				return false;
			}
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

	// AI soldiers show up too
	for (TActorIterator<AShooterNPC> It(World); It; ++It)
	{
		const AShooterNPC* NPC = *It;
		if (NPC->IsNPCDead() || FVector::DistSquared(NPC->GetActorLocation(), Centre) > FMath::Square(Radius))
		{
			continue;
		}
		if (bOnlyMoving && NPC->GetVelocity().Size2D() < 250.f)
		{
			continue;
		}
		Found.Add(NPC->GetActorLocation());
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

	if (bGrappling)
	{
		TickGrapple(DeltaTime);
	}

	if (RestoreAirSpeedTime > 0.0 && GetWorld()->GetTimeSeconds() >= RestoreAirSpeedTime)
	{
		RestoreAirSpeedTime = 0.0;
		if (const AShooterCharacter* Flyer = GetCharacter())
		{
			if (UVectraMovementComponent* Move = Flyer->GetVectraMovement())
			{
				Move->MaxAirSpeed = BaseMaxAirSpeed > 0.f ? BaseMaxAirSpeed : Move->MaxAirSpeed;
			}
		}
		if (!bGrappling && GrappleRestoreCorrectionTime <= 0.0)
		{
			SetComponentTickInterval(0.25f);
		}
	}

	// the server goes back to checking the client's movement a moment after a grapple
	if (GrappleRestoreCorrectionTime > 0.0 && GetWorld()->GetTimeSeconds() >= GrappleRestoreCorrectionTime)
	{
		GrappleRestoreCorrectionTime = 0.0;
		if (const AShooterCharacter* Grappler = GetCharacter())
		{
			if (UVectraMovementComponent* Move = Grappler->GetVectraMovement())
			{
				Move->bIgnoreClientMovementErrorChecksAndCorrection = false;
			}
		}
	}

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

// =====================================================================================
//  Vex grapple
// =====================================================================================

namespace VectraGrapple
{
	constexpr float PullSpeed = 1600.f;      // cm/s toward the hook (Jonah: a bit slower)
	constexpr float SideSpeed = 650.f;       // cm/s you can steer left / right with A / D while pulled
	constexpr float MaxTime = 7.5f;          // seconds before it lets go (enough to cover the full 100 m)
	constexpr float ReleaseDistance = 180.f; // close enough: let go with a hop
}

void UVectraAbilityComponent::StartGrapple(const FVector& Point)
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	bGrappling = true;
	GrapplePoint = Point;
	GrappleStartTime = GetWorld()->GetTimeSeconds();

	// tick every frame while pulling
	SetComponentTickInterval(0.f);

	// lift the air-speed cap so the pull isn't clipped to strafing speed
	if (UVectraMovementComponent* Move = Character->GetVectraMovement())
	{
		if (BaseMaxAirSpeed < 0.f)
		{
			BaseMaxAirSpeed = Move->MaxAirSpeed;
		}
		Move->MaxAirSpeed = FMath::Max(BaseMaxAirSpeed, 2600.f);
		RestoreAirSpeedTime = 0.0;
	}

	// the pull is run on both machines; the server trusts the owner's position meanwhile so it
	// doesn't snap them back for being a few frames apart
	if (Character->HasAuthority() && !Character->IsLocallyControlled())
	{
		if (UVectraMovementComponent* Move = Character->GetVectraMovement())
		{
			Move->bIgnoreClientMovementErrorChecksAndCorrection = true;
			GrappleRestoreCorrectionTime = 0.0;
		}
	}

	// a little lift so you leave the ground straight away
	Character->LaunchCharacter(FVector(0.f, 0.f, 300.f), false, true);
}

void UVectraAbilityComponent::StopGrapple(bool bBoost)
{
	if (!bGrappling)
	{
		return;
	}
	bGrappling = false;

	AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	// arriving: a hop up and forward so you clear the ledge you hooked
	if (bBoost)
	{
		const FVector Flat = (GrapplePoint - Character->GetActorLocation()).GetSafeNormal2D();
		Character->LaunchCharacter(Flat * 600.f + FVector(0.f, 0.f, 450.f), true, true);
	}

	if (Character->HasAuthority() && !Character->IsLocallyControlled())
	{
		GrappleRestoreCorrectionTime = GetWorld()->GetTimeSeconds() + 0.6;
	}

	// keep the fling for a moment, then the normal air cap comes back
	RestoreAirSpeedTime = GetWorld()->GetTimeSeconds() + 1.0;
	SetComponentTickInterval(0.f);
}

void UVectraAbilityComponent::TickGrapple(float DeltaTime)
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || Character->IsDowned())
	{
		StopGrapple(false);
		return;
	}

	const double Elapsed = GetWorld()->GetTimeSeconds() - GrappleStartTime;
	const FVector ToPoint = GrapplePoint - Character->GetActorLocation();
	const float Distance = ToPoint.Size();

	// jump lets go early (keeps your speed)
	if (Character->bPressedJump && Elapsed > 0.15)
	{
		StopGrapple(false);
		return;
	}

	if (Distance < VectraGrapple::ReleaseDistance)
	{
		StopGrapple(true);
		return;
	}

	// ran out of time, or something is in the way and we stopped moving
	const bool bStuck = Elapsed > 0.35 && Character->GetVelocity().Size() < 250.f;
	if (Elapsed > VectraGrapple::MaxTime || bStuck)
	{
		StopGrapple(Distance < 450.f);
		return;
	}

	// steer straight at the hook; a bit of extra lift counters gravity for the next frame
	const FVector PullDir = ToPoint / Distance;
	FVector Pull = PullDir * VectraGrapple::PullSpeed + FVector(0.f, 0.f, 60.f);

	// A / D swing you a little to the side (the pull keeps bending you back toward the hook).
	// Uses the movement input the server also gets from the client, so both sides agree
	if (const UVectraMovementComponent* Move = Character->GetVectraMovement())
	{
		const FVector Right = FVector::CrossProduct(FVector::UpVector, PullDir).GetSafeNormal();
		const FVector Accel = Move->GetCurrentAcceleration();
		const float MaxAccel = FMath::Max(Move->GetMaxAcceleration(), 1.f);
		const float Side = FMath::Clamp(FVector::DotProduct(Accel, Right) / MaxAccel, -1.f, 1.f);
		Pull += Right * Side * VectraGrapple::SideSpeed;
	}
	Character->LaunchCharacter(Pull, true, true);
}

bool UVectraAbilityComponent::FindGroundBelow(const FVector& From, FVector& OutPoint) const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character || !GetWorld())
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraAbilityGround), false, Character);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From + FVector(0.f, 0.f, 50.f), From - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
	{
		return false;
	}
	OutPoint = Hit.ImpactPoint;
	return true;
}

bool UVectraAbilityComponent::IsBlockedByPlayer(const FVector& Location, const FRotator& Rotation, const FVector& HalfExtent) const
{
	if (!GetWorld())
	{
		return false;
	}

	FCollisionObjectQueryParams Objects(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraAbilityWallCheck), false);
	return GetWorld()->OverlapAnyTestByObjectType(Location, Rotation.Quaternion(), Objects, FCollisionShape::MakeBox(HalfExtent), Params);
}

void UVectraAbilityComponent::DevResetCooldowns()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		const float Now = GetServerTime();
		TacticalReadyTime = Now;
		UltimateReadyTime = Now;
	}
}
