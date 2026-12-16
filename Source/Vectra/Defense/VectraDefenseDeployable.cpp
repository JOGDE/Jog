// Vectra - fortifications, traps and the raid alarm (see the header)

#include "Defense/VectraDefenseDeployable.h"
#include "Audio/VectraSound.h"
#include "Combat/VectraRaidTypes.h"
#include "Combat/VectraCharge.h"
#include "Crafting/VectraPropKit.h"
#include "Building/VectraBuildingSubsystem.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"

using C = EVectraPropColor;

namespace
{
	FVector TrapHalfExtent(EVectraDefenseKind Kind)
	{
		switch (Kind)
		{
		case EVectraDefenseKind::SpikeMat:     return FVector(100.f, 100.f, 60.f);
		case EVectraDefenseKind::JawSnare:     return FVector(32.f, 32.f, 50.f);
		case EVectraDefenseKind::ShockCapMine: return FVector(25.f, 25.f, 50.f);
		default:                               return FVector::ZeroVector;
		}
	}

	bool IsTrap(EVectraDefenseKind Kind)
	{
		return Kind == EVectraDefenseKind::SpikeMat || Kind == EVectraDefenseKind::JawSnare || Kind == EVectraDefenseKind::ShockCapMine;
	}
}

AVectraDefenseDeployable::AVectraDefenseDeployable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	SetNetUpdateFrequency(2.f);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// the gate leaf swings on its hinge, so it's its own mesh with its own collision
	GateHinge = CreateDefaultSubobject<USceneComponent>(TEXT("GateHinge"));
	GateHinge->SetupAttachment(RootComponent);
	GateHinge->SetRelativeLocation(FVector(0.f, -110.f, 0.f));

	GateLeaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateLeaf"));
	GateLeaf->SetupAttachment(GateHinge);
	GateLeaf->SetRelativeLocation(FVector(0.f, 110.f, 258.f));
	GateLeaf->SetRelativeScale3D(FVector(0.15f, 2.2f, 5.15f));
	GateLeaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GateLeaf->SetVisibility(false);
	GateLeaf->SetCanEverAffectNavigation(false);
	if (CubeMesh.Succeeded())
	{
		GateLeaf->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		GateLeaf->SetMaterial(0, ShapeMaterial.Object);
	}

	Art = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));
	Art->SetupAttachment(RootComponent);
	Art->SetVisibility(false);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVectraDefenseDeployable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraDefenseDeployable, Kind);
	DOREPLIFETIME(AVectraDefenseDeployable, Health);
	DOREPLIFETIME(AVectraDefenseDeployable, bState);
}

void AVectraDefenseDeployable::InitDeployed(int32 Variant, const FString& PlacerId)
{
	Kind = static_cast<EVectraDefenseKind>(FMath::Clamp(Variant, 0, static_cast<int32>(EVectraDefenseKind::ResonanceAlarm)));
	Health = GetDeployMaxHealth();
	if (!PlacerId.IsEmpty())
	{
		OwnerId = PlacerId;
	}
}

FName AVectraDefenseDeployable::GetDeployItem() const
{
	switch (Kind)
	{
	case EVectraDefenseKind::SlabWall:       return TEXT("slab_wall");
	case EVectraDefenseKind::SiegeGate:      return TEXT("siege_gate");
	case EVectraDefenseKind::SpikeMat:       return TEXT("spike_mat");
	case EVectraDefenseKind::JawSnare:       return TEXT("jaw_snare");
	case EVectraDefenseKind::ShockCapMine:   return TEXT("shock_cap_mine");
	case EVectraDefenseKind::ResonanceAlarm: return TEXT("resonance_alarm");
	default:                                 return NAME_None;
	}
}

float AVectraDefenseDeployable::GetDeployMaxHealth() const
{
	switch (Kind)
	{
	case EVectraDefenseKind::SlabWall:
	case EVectraDefenseKind::SiegeGate:    return 1500.f;   // 5 Apex-Breachers, 14 Blast-Packs
	case EVectraDefenseKind::SpikeMat:     return 250.f;
	case EVectraDefenseKind::JawSnare:     return 200.f;
	case EVectraDefenseKind::ShockCapMine: return 50.f;
	default:                               return 200.f;
	}
}

void AVectraDefenseDeployable::WriteSaveExtra(TArray<FString>& Out) const
{
	Out.Add(OwnerId);
	Out.Add(bState ? TEXT("1") : TEXT("0"));
}

void AVectraDefenseDeployable::ReadSaveExtra(const TArray<FString>& In)
{
	if (In.Num() > 0)
	{
		OwnerId = In[0];
	}
	if (In.Num() > 1 && Kind != EVectraDefenseKind::ResonanceAlarm)
	{
		bState = In[1] == TEXT("1");
		OnRep_State();
	}
}

void AVectraDefenseDeployable::BeginPlay()
{
	Super::BeginPlay();

	BuildProp();
	OnRep_State();

	if (HasAuthority())
	{
		SetCanBeDamaged(true);
		if (IsTrap(Kind))
		{
			const float Interval = (Kind == EVectraDefenseKind::SpikeMat) ? 0.25f : 0.15f;
			GetWorldTimerManager().SetTimer(TrapTimer, this, &AVectraDefenseDeployable::TrapTick, Interval, true, FMath::FRandRange(0.f, Interval));
		}
	}
}

bool AVectraDefenseDeployable::IsFriend(const AShooterCharacter* Player) const
{
	return Player && !Player->IsDead() && !VectraRaid::IsHostileTo(this, OwnerId, Player);
}

// =====================================================================================
//  Traps
// =====================================================================================

void AVectraDefenseDeployable::TrapTick()
{
	UWorld* World = GetWorld();
	if (!World || bDetonating || (Kind == EVectraDefenseKind::JawSnare && bState))
	{
		return;
	}

	const FVector Half = TrapHalfExtent(Kind);
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraTrap), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation() + FVector(0.f, 0.f, Half.Z), GetActorQuat(), Objects, FCollisionShape::MakeBox(Half), Params);

	TSet<AActor*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AShooterCharacter* Player = Cast<AShooterCharacter>(Overlap.GetActor());
		if (!Player || Done.Contains(Player) || !VectraRaid::IsHostileTo(this, OwnerId, Player))
		{
			continue;
		}
		Done.Add(Player);

		const float Scale = Player->GetMaxHealth() / 100.f;
		switch (Kind)
		{
		case EVectraDefenseKind::SpikeMat:
			// 12 HP a second while you stand on it
			UGameplayStatics::ApplyDamage(Player, 3.f * Scale, nullptr, this, nullptr);
			VectraSound::Broadcast(this, TEXT("Trap_Spike"), Player->GetActorLocation());
			break;

		case EVectraDefenseKind::JawSnare:
			UGameplayStatics::ApplyDamage(Player, 35.f * Scale, nullptr, this, nullptr);
			RootPlayer(Player, 4.f);
			Player->ClientNotice(TEXT("Caught in a Jaw-Snare!"));
			VectraSound::Broadcast(this, TEXT("Trap_Snare_Snap"), GetActorLocation());
			bState = true;   // sprung
			OnRep_State();
			ForceNetUpdate();
			return;

		case EVectraDefenseKind::ShockCapMine:
			// a click, then it goes
			bDetonating = true;
			VectraSound::Broadcast(this, TEXT("Trap_Mine_Click"), GetActorLocation());
			GetWorldTimerManager().SetTimer(TrapTimer, this, &AVectraDefenseDeployable::Detonate, 0.25f, false);
			return;

		default:
			break;
		}
	}
}

void AVectraDefenseDeployable::RootPlayer(AShooterCharacter* Player, float Seconds)
{
	UCharacterMovementComponent* MoveComp = Player ? Player->GetCharacterMovement() : nullptr;
	if (!MoveComp)
	{
		return;
	}

	MoveComp->StopMovementImmediately();
	MoveComp->DisableMovement();
	Player->ClientSetRooted(Seconds);

	TWeakObjectPtr<UCharacterMovementComponent> WeakMove = MoveComp;
	FTimerHandle Handle;
	Player->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Player, [WeakMove]()
	{
		if (WeakMove.IsValid() && WeakMove->MovementMode == MOVE_None)
		{
			WeakMove->SetMovementMode(MOVE_Walking);
		}
	}), Seconds, false);
}

void AVectraDefenseDeployable::Detonate()
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority() || IsActorBeingDestroyed())
	{
		return;
	}

	// Shock-Cap Mine: players only, 80 at the centre down to 20 at 2.2 m
	static constexpr float Radius = 220.f;
	const FVector Centre = GetActorLocation() + FVector(0.f, 0.f, 20.f);
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraMine), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Centre, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius), Params);

	TSet<AActor*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AShooterCharacter* Player = Cast<AShooterCharacter>(Overlap.GetActor());
		if (!Player || Done.Contains(Player))
		{
			continue;
		}
		Done.Add(Player);
		const float Alpha = FMath::Clamp(FVector::Dist(Centre, Player->GetActorLocation()) / Radius, 0.f, 1.f);
		UGameplayStatics::ApplyDamage(Player, 80.f * FMath::Lerp(1.f, 0.25f, Alpha) * (Player->GetMaxHealth() / 100.f), nullptr, this, nullptr);
	}

	VectraSound::Broadcast(this, TEXT("Explo_Mine"), Centre);
	MulticastBoom(Centre, Radius);
	Destroy();
}

void AVectraDefenseDeployable::MulticastBoom_Implementation(const FVector& Location, float Radius)
{
	// placeholder flash until Astra adds the explosion VFX and sound
	if (const UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_DedicatedServer)
		{
			DrawDebugSphere(World, Location, Radius, 16, FColor(255, 200, 40), false, 0.6f, 0, 4.f);
		}
	}
}

// =====================================================================================
//  Alarm
// =====================================================================================

void AVectraDefenseDeployable::TriggerAlarm(const FVector& Where, const FString& What, const FString& AttackerId)
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority() || Kind != EVectraDefenseKind::ResonanceAlarm || OwnerId.IsEmpty())
	{
		return;
	}

	// one alert every 20 s per alarm
	const double Now = World->GetTimeSeconds();
	if (Now < NextAlarmTime)
	{
		return;
	}

	const AVectraWorldState* State = AVectraWorldState::Get(this);
	if (!AttackerId.IsEmpty() && (AttackerId == OwnerId || (State && State->AreTeammates(OwnerId, AttackerId))))
	{
		return;
	}
	NextAlarmTime = Now + 20.0;

	// everyone on the owner's team who's online gets the message; the first one's ping marks it on the team map
	AShooterCharacter* Pinger = nullptr;
	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		AShooterCharacter* Player = *It;
		if (!Player->IsPlayerControlled() || Player->IsDead())
		{
			continue;
		}
		const FString Id = UVectraBuildingSubsystem::GetPlayerId(Player);
		if (Id == OwnerId || (State && State->AreTeammates(OwnerId, Id)))
		{
			Player->ClientNotice(FString::Printf(TEXT("RESONANCE ALARM: your base is under attack (%s)"), *What));
			VectraSound::SendToPawn(Player, TEXT("Event_RaidAlarm"));
			if (!Pinger)
			{
				Pinger = Player;
			}
		}
	}

	if (Pinger)
	{
		if (AVectraWorldState* MutableState = AVectraWorldState::Get(this))
		{
			MutableState->AddPing(Pinger, Where, 0);
		}
	}

	// ring for 10 s (Astra: hook the strobe and horn on bState)
	bState = true;
	OnRep_State();
	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(AlarmTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bState = false;
		OnRep_State();
		ForceNetUpdate();
	}), 10.f, false);
}

// =====================================================================================
//  Interaction, damage, support
// =====================================================================================

FText AVectraDefenseDeployable::GetInteractPrompt() const
{
	switch (Kind)
	{
	case EVectraDefenseKind::SiegeGate:
		return FText::FromString(bState ? TEXT("[E] Close the Gantry Siege-Gate") : TEXT("[E] Open the Gantry Siege-Gate  (your team only)"));
	case EVectraDefenseKind::JawSnare:
		return FText::FromString(bState ? TEXT("[E] Set the Jaw-Snare") : TEXT("Jaw-Snare (set)"));
	case EVectraDefenseKind::ResonanceAlarm:
		return FText::FromString(TEXT("Resonance Impact Alarm: warns your team when building pieces within 30 m are hit"));
	default:
		return FText::GetEmpty();
	}
}

void AVectraDefenseDeployable::OnInteract(AShooterCharacter* User)
{
	if (!HasAuthority() || !User)
	{
		return;
	}

	if (Kind == EVectraDefenseKind::SiegeGate)
	{
		if (!IsFriend(User))
		{
			User->ClientNotice(TEXT("The gate is barred: only its owner's team can open it"));
			return;
		}
		bState = !bState;
		VectraSound::Broadcast(this, bState ? TEXT("Door_Open_Gate") : TEXT("Door_Close_Gate"), GetActorLocation());
		OnRep_State();
		ForceNetUpdate();
	}
	else if (Kind == EVectraDefenseKind::JawSnare && bState)
	{
		VectraSound::Broadcast(this, TEXT("Trap_Snare_Set"), GetActorLocation());
		bState = false;
		OnRep_State();
		ForceNetUpdate();
	}
}

void AVectraDefenseDeployable::OnRep_State()
{
	if (Kind == EVectraDefenseKind::ResonanceAlarm && GetNetMode() != NM_DedicatedServer)
	{
		VectraSound::SetLoop(AlarmLoop, bState, TEXT("Alarm_Siren_Loop"), RootComponent);
	}

	if (Kind == EVectraDefenseKind::SiegeGate)
	{
		GateHinge->SetRelativeRotation(FRotator(0.f, bState ? 95.f : 0.f, 0.f));
	}
	else if (Kind == EVectraDefenseKind::JawSnare && bPropBuilt)
	{
		// jaws flat and open when set, upright and shut when sprung
		for (UInstancedStaticMeshComponent* Part : JawParts)
		{
			if (Part)
			{
				Part->ClearInstances();
			}
		}
		FVectraPropKit K(this, RootComponent, JawParts);
		for (const float Side : { -1.f, 1.f })
		{
			if (bState)
			{
				K.Box(C::RustDark, FVector(0.f, Side * 3.f, 16.f), FVector(58.f, 3.f, 24.f));
				for (int32 i = -2; i <= 2; ++i)
				{
					K.Box(C::Steel, FVector(i * 11.f, Side * 3.f, 30.f), FVector(4.f, 3.f, 7.f), FRotator(0.f, 0.f, 45.f));
				}
			}
			else
			{
				K.Box(C::RustDark, FVector(0.f, Side * 24.f, 5.f), FVector(58.f, 22.f, 3.f));
				for (int32 i = -2; i <= 2; ++i)
				{
					K.Box(C::Steel, FVector(i * 11.f, Side * 36.f, 7.f), FVector(4.f, 7.f, 3.f));
				}
			}
		}
	}
}

float AVectraDefenseDeployable::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f || DamageCauser == this)
	{
		return 0.f;
	}

	// a mine goes off when it's hit
	if (Kind == EVectraDefenseKind::ShockCapMine)
	{
		if (!bDetonating)
		{
			bDetonating = true;
			GetWorldTimerManager().SetTimer(TrapTimer, this, &AVectraDefenseDeployable::Detonate, 0.1f, false);
		}
		return Damage;
	}

	// high walls: explosives only (a little from melee), like a stone wall
	float Taken = 0.f;
	if (Kind == EVectraDefenseKind::SlabWall || Kind == EVectraDefenseKind::SiegeGate)
	{
		// bullets do nothing; melee only scratches it
		Taken = VectraDamage::IsExplosive(DamageCauser) ? Damage : (VectraDeploy::ScaleDamage(Damage, DamageCauser) < Damage * 0.1f ? 0.f : Damage * 0.02f);
	}
	else
	{
		Taken = VectraDeploy::ScaleDamage(Damage, DamageCauser);
	}

	Health -= Taken;
	if (Health <= 0.f)
	{
		Destroy();
	}
	return Taken;
}

void AVectraDefenseDeployable::ScheduleSupportCheck()
{
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SupportTimer, this, &AVectraDefenseDeployable::CheckSupport, 0.5f, false);
	}
}

void AVectraDefenseDeployable::CheckSupport()
{
	if (!VectraDeploy::HasSupport(this))
	{
		Destroy();
	}
}

// =====================================================================================
//  Placeholder looks (Astra replaces them: ArtMesh, or the BP hooks)
// =====================================================================================

void AVectraDefenseDeployable::BuildProp()
{
	if (bPropBuilt)
	{
		return;
	}
	bPropBuilt = true;

	const bool bArt = !ArtMesh.IsNull();
	if (UStaticMesh* ArtModel = ArtMesh.LoadSynchronous())
	{
		Art->SetStaticMesh(ArtModel);
		Art->SetVisibility(true);
	}

	FVectraPropKit K(this, RootComponent, Parts);

	// traps get a query-only box so the hammer and guns can hit them, but you walk onto them
	auto TrapCollider = [this](const FVector& Centre, const FVector& Size)
	{
		if (UBoxComponent* Box = FVectraPropKit::AddCollider(this, RootComponent, Centre, Size))
		{
			Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		}
	};

	switch (Kind)
	{
	case EVectraDefenseKind::SlabWall:
		FVectraPropKit::AddCollider(this, RootComponent, FVector(0.f, 0.f, 300.f), FVector(40.f, 300.f, 600.f));
		if (!bArt)
		{
			// three tall concrete slabs on a footing, bolted plates, wire along the top
			for (int32 i = -1; i <= 1; ++i)
			{
				K.Box(C::Concrete, FVector(0.f, i * 100.f, 300.f), FVector(36.f, 98.f, 600.f));
				K.Box(C::RustDark, FVector(19.f, i * 100.f, 330.f), FVector(2.f, 70.f, 40.f));
				K.Box(C::Concrete, FVector(0.f, i * 100.f, 20.f), FVector(70.f, 98.f, 40.f));
			}
			K.Box(C::Steel, FVector(0.f, 0.f, 610.f), FVector(6.f, 300.f, 6.f));
			for (int32 i = -6; i <= 6; ++i)
			{
				K.Box(C::ChainLink, FVector(0.f, i * 23.f, 618.f), FVector(10.f, 2.f, 10.f), FRotator(0.f, 0.f, 45.f));
			}
		}
		break;

	case EVectraDefenseKind::SiegeGate:
		for (const float Side : { -1.f, 1.f })
		{
			FVectraPropKit::AddCollider(this, RootComponent, FVector(0.f, Side * 130.f, 300.f), FVector(40.f, 40.f, 600.f));
		}
		FVectraPropKit::AddCollider(this, RootComponent, FVector(0.f, 0.f, 560.f), FVector(40.f, 300.f, 80.f));
		GateLeaf->SetVisibility(true);
		GateLeaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		GateLeaf->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (!bArt)
		{
			for (const float Side : { -1.f, 1.f })
			{
				K.Box(C::Concrete, FVector(0.f, Side * 130.f, 300.f), FVector(40.f, 40.f, 600.f));
				K.Box(C::Rust, FVector(0.f, Side * 130.f, 640.f), FVector(16.f, 16.f, 80.f));
			}
			K.Box(C::Rust, FVector(0.f, 0.f, 560.f), FVector(40.f, 300.f, 80.f));         // gantry beam
			K.Box(C::RustDark, FVector(0.f, 0.f, 680.f), FVector(30.f, 300.f, 8.f));       // walkway
		}
		break;

	case EVectraDefenseKind::SpikeMat:
		TrapCollider(FVector(0.f, 0.f, 10.f), FVector(200.f, 200.f, 20.f));
		if (!bArt)
		{
			K.Box(C::Concrete, FVector(0.f, 0.f, 3.f), FVector(200.f, 200.f, 6.f));
			for (int32 i = -2; i <= 2; ++i)
			{
				K.Box(C::Rust, FVector(i * 40.f, 0.f, 8.f), FVector(4.f, 196.f, 4.f));
				K.Box(C::Rust, FVector(0.f, i * 40.f, 8.f), FVector(196.f, 4.f, 4.f));
				for (int32 j = -2; j <= 2; ++j)
				{
					K.Cyl(C::RustDark, FVector(i * 40.f + 20.f * (j % 2), j * 40.f, 24.f), FVector(4.f, 4.f, 32.f));
				}
			}
		}
		break;

	case EVectraDefenseKind::JawSnare:
		TrapCollider(FVector(0.f, 0.f, 8.f), FVector(70.f, 70.f, 16.f));
		if (!bArt)
		{
			K.Cyl(C::Steel, FVector(0.f, 0.f, 2.f), FVector(64.f, 64.f, 3.f));
			K.Box(C::RustDark, FVector(0.f, 0.f, 5.f), FVector(16.f, 16.f, 3.f));    // pressure plate
			K.Box(C::ChainLink, FVector(40.f, 0.f, 2.f), FVector(30.f, 3.f, 3.f));   // chain stake
		}
		break;

	case EVectraDefenseKind::ShockCapMine:
		TrapCollider(FVector(0.f, 0.f, 6.f), FVector(50.f, 50.f, 12.f));
		if (!bArt)
		{
			K.Cyl(C::Steel, FVector(0.f, 0.f, 4.f), FVector(48.f, 48.f, 8.f));
			K.Cyl(C::RustDark, FVector(0.f, 0.f, 10.f), FVector(20.f, 20.f, 5.f));
			K.Cyl(C::Ember, FVector(14.f, 0.f, 9.f), FVector(4.f, 4.f, 3.f));
		}
		break;

	case EVectraDefenseKind::ResonanceAlarm:
		FVectraPropKit::AddCollider(this, RootComponent, FVector(0.f, 0.f, 35.f), FVector(30.f, 22.f, 70.f));
		if (!bArt)
		{
			K.Box(C::Steel, FVector(0.f, 0.f, 20.f), FVector(6.f, 6.f, 40.f));
			K.Box(C::RustDark, FVector(0.f, 0.f, 50.f), FVector(22.f, 26.f, 30.f));
			K.Cyl(C::Black, FVector(12.f, 0.f, 52.f), FVector(14.f, 14.f, 4.f), FRotator(90.f, 0.f, 0.f));   // horn
			K.Cyl(C::Red, FVector(0.f, 0.f, 70.f), FVector(10.f, 10.f, 10.f));                              // strobe
			K.Box(C::Steel, FVector(-8.f, 8.f, 85.f), FVector(1.f, 1.f, 30.f));                               // antenna
		}
		break;
	}
}
