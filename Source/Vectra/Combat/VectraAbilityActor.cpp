// Vectra - things abilities put into the world: jump pad, drones, smoke, shield wall, barricades

#include "Combat/VectraAbilityActor.h"
#include "Audio/VectraSound.h"
#include "Combat/VectraCharge.h"
#include "Combat/VectraAbilityComponent.h"
#include "Crafting/VectraPropKit.h"
#include "Building/VectraBuildingSubsystem.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.h"
#include "ShooterProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

using C = EVectraPropColor;

AVectraAbilityActor::AVectraAbilityActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetCullDistanceSquared(FMath::Square(30000.f));
	SetNetUpdateFrequency(5.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void AVectraAbilityActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraAbilityActor, Kind);
	DOREPLIFETIME(AVectraAbilityActor, Health);
}

float AVectraAbilityActor::GetLifetime(EVectraAbilityActor InKind)
{
	switch (InKind)
	{
	case EVectraAbilityActor::JumpPad:    return 60.f;
	case EVectraAbilityActor::ReconDrone: return 25.f;
	case EVectraAbilityActor::Smoke:      return 18.f;
	case EVectraAbilityActor::ShieldWall: return 15.f;
	case EVectraAbilityActor::HealDrone:  return 15.f;
	case EVectraAbilityActor::Barricade:  return 90.f;
	case EVectraAbilityActor::FerroWall:  return 60.f;
	default:                              return 30.f;
	}
}

float AVectraAbilityActor::GetMaxHealth(EVectraAbilityActor InKind)
{
	switch (InKind)
	{
	case EVectraAbilityActor::ReconDrone: return 150.f;
	case EVectraAbilityActor::HealDrone:  return 150.f;
	case EVectraAbilityActor::ShieldWall: return 1500.f;
	case EVectraAbilityActor::Barricade:  return 600.f;
	case EVectraAbilityActor::FerroWall:  return 2500.f;
	default:                              return 0.f;   // can't be destroyed
	}
}

AVectraAbilityActor* AVectraAbilityActor::SpawnAbility(AShooterCharacter* Owner, EVectraAbilityActor InKind, const FTransform& Transform)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || !Owner->HasAuthority())
	{
		return nullptr;
	}

	AVectraAbilityActor* Actor = World->SpawnActorDeferred<AVectraAbilityActor>(AVectraAbilityActor::StaticClass(), Transform, nullptr, Owner, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor)
	{
		return nullptr;
	}

	Actor->Kind = InKind;
	Actor->Health = GetMaxHealth(InKind);
	Actor->OwnerId = UVectraBuildingSubsystem::GetPlayerId(Owner);
	Actor->OwnerCharacter = Owner;
	Actor->FinishSpawning(Transform);
	return Actor;
}

void AVectraAbilityActor::BeginPlay()
{
	Super::BeginPlay();

	BuildVisuals();

	// sound of each ability object: walls slam down, drones and the shield hum, smoke hisses
	if (GetNetMode() != NM_DedicatedServer)
	{
		switch (Kind)
		{
		case EVectraAbilityActor::JumpPad:    VectraSound::SetLoop(LoopSound, true, TEXT("Ability_JumpPad_Loop"), RootComponent); break;
		case EVectraAbilityActor::ReconDrone:
		case EVectraAbilityActor::HealDrone:  VectraSound::SetLoop(LoopSound, true, TEXT("Drone_Hover_Loop"), RootComponent); break;
		case EVectraAbilityActor::Smoke:      VectraSound::SetLoop(LoopSound, true, TEXT("Ability_Smoke_Loop"), RootComponent); break;
		case EVectraAbilityActor::ShieldWall: VectraSound::SetLoop(LoopSound, true, TEXT("Ability_ShieldWall_Loop"), RootComponent); break;
		default:                              VectraSound::Play(this, TEXT("Ability_Wall_Slam"), GetActorLocation()); break;
		}
	}

	if (HasAuthority())
	{
		SetLifeSpan(GetLifetime(Kind));
		SetCanBeDamaged(GetMaxHealth(Kind) > 0.f);

		if (Kind == EVectraAbilityActor::HealDrone)
		{
			GetWorldTimerManager().SetTimer(PulseTimer, this, &AVectraAbilityActor::Pulse, 0.5f, true);
		}
		else if (Kind == EVectraAbilityActor::ReconDrone)
		{
			GetWorldTimerManager().SetTimer(PulseTimer, this, &AVectraAbilityActor::Pulse, 3.f, true, 0.5f);
		}
	}
}

void AVectraAbilityActor::BuildVisuals()
{
	FVectraPropKit K(this, Root, Parts);

	switch (Kind)
	{
	case EVectraAbilityActor::JumpPad:
	{
		K.Cyl(C::Black, FVector(0, 0, 6), FVector(150, 150, 12));
		K.Cyl(C::Yellow, FVector(0, 0, 13), FVector(120, 120, 2));
		K.Cyl(C::Black, FVector(0, 0, 14.5f), FVector(80, 80, 2));
		K.Box(C::Yellow, FVector(40, 0, 16), FVector(40, 10, 2));   // arrow showing the launch direction
		K.Box(C::Yellow, FVector(58, 12, 16), FVector(20, 8, 2), FRotator(0, -45, 0));
		K.Box(C::Yellow, FVector(58, -12, 16), FVector(20, 8, 2), FRotator(0, 45, 0));

		Trigger = NewObject<UBoxComponent>(this, TEXT("PadTrigger"));
		Trigger->SetupAttachment(Root);
		Trigger->SetBoxExtent(FVector(75, 75, 40), false);
		Trigger->SetRelativeLocation(FVector(0, 0, 40));
		Trigger->SetCollisionProfileName(TEXT("Trigger"));
		Trigger->SetGenerateOverlapEvents(true);
		Trigger->RegisterComponent();
		FVectraPropKit::AddCollider(this, Root, FVector(0, 0, 6), FVector(200, 200, 12));
		break;
	}

	case EVectraAbilityActor::ReconDrone:
	case EVectraAbilityActor::HealDrone:
	{
		const bool bHeal = Kind == EVectraAbilityActor::HealDrone;
		K.Box(C::Steel, FVector(0, 0, 0), FVector(40, 40, 14));
		K.Box(bHeal ? C::Red : C::LampGlass, FVector(0, 0, 9), FVector(20, 20, 4));
		for (const FVector2D& Arm : { FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
		{
			const FVector Tip(Arm.X * 34, Arm.Y * 34, 4);
			K.Box(C::Black, Tip * 0.5f, FVector(40, 4, 3), FRotator(0, Arm.X * Arm.Y > 0 ? 45 : -45, 0));
			K.Cyl(C::Black, Tip, FVector(30, 30, 1.5f));
		}
		if (bHeal)
		{
			K.Box(C::Paper, FVector(0, 0, 11.5f), FVector(14, 4, 1));
			K.Box(C::Paper, FVector(0, 0, 11.5f), FVector(4, 14, 1));
		}
		FVectraPropKit::AddCollider(this, Root, FVector::ZeroVector, FVector(90, 90, 20));
		break;
	}

	case EVectraAbilityActor::Smoke:
	{
		// a lumpy cloud: blocks sight (visibility traces) but nothing else
		const FVector Puffs[] = {
			FVector(0, 0, 150), FVector(180, 40, 120), FVector(-170, 60, 130), FVector(60, -190, 140), FVector(-40, 200, 160),
			FVector(140, 160, 230), FVector(-150, -140, 220), FVector(0, 0, 330), FVector(200, -120, 250), FVector(-210, 110, 260),
			FVector(90, 90, 420), FVector(-100, -60, 410),
		};
		for (const FVector& P : Puffs)
		{
			K.Cyl(C::Ash, P, FVector(330, 330, 260));
			K.Box(C::Concrete, P + FVector(0, 0, 40), FVector(230, 230, 220), FRotator(0, 45, 0));
		}
		for (UInstancedStaticMeshComponent* Part : Parts)
		{
			Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Part->SetCollisionResponseToAllChannels(ECR_Ignore);
			Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
		break;
	}

	case EVectraAbilityActor::ShieldWall:
	{
		// a curved row of glowing panels: stops bullets, players walk through
		for (int32 i = -3; i <= 3; ++i)
		{
			const float A = FMath::DegreesToRadians(i * 12.f);
			const FVector P(FMath::Cos(A) * 300.f - 300.f, FMath::Sin(A) * 300.f, 140.f);
			K.Box(C::LampGlass, P, FVector(6, 66, 280), FRotator(0, i * 12.f, 0));
			K.Box(C::Steel, P + FVector(0, 0, -138), FVector(10, 66, 6), FRotator(0, i * 12.f, 0));
			UBoxComponent* Box = FVectraPropKit::AddCollider(this, Root, P, FVector(10, 66, 280), FRotator(0, i * 12.f, 0));
			Box->SetCollisionResponseToAllChannels(ECR_Ignore);
			Box->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);   // projectiles using the Projectile profile
			Box->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);        // ...and ones left on the default WorldDynamic type
			Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		}
		break;
	}

	case EVectraAbilityActor::Barricade:
	{
		K.Box(C::Steel, FVector(0, 0, 60), FVector(14, 240, 120));
		K.Box(C::Yellow, FVector(8, 0, 100), FVector(2, 240, 10));
		K.Box(C::Black, FVector(8, 0, 88), FVector(2, 240, 6));
		for (float Y : { -100.f, 100.f })
		{
			K.Box(C::RustDark, FVector(-25, Y, 30), FVector(50, 10, 10), FRotator(-35, 0, 0));
		}
		FVectraPropKit::AddCollider(this, Root, FVector(0, 0, 60), FVector(16, 240, 120));
		break;
	}

	case EVectraAbilityActor::FerroWall:
	{
		K.Box(C::Galvanized, FVector(0, 0, 200), FVector(24, 600, 400));
		for (int32 i = 0; i < 5; ++i)
		{
			K.Box(C::Steel, FVector(14, -240 + i * 120, 200), FVector(6, 14, 400));   // ribs
		}
		K.Box(C::RustDark, FVector(14, 0, 396), FVector(6, 600, 8));
		K.Box(C::Yellow, FVector(14, 0, 20), FVector(4, 600, 12));
		FVectraPropKit::AddCollider(this, Root, FVector(0, 0, 200), FVector(28, 600, 400));
		break;
	}
	}
}

void AVectraAbilityActor::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	if (Kind != EVectraAbilityActor::JumpPad)
	{
		return;
	}

	AShooterCharacter* Character = Cast<AShooterCharacter>(OtherActor);
	if (!Character || Character->IsDead() || Character->IsDowned())
	{
		return;
	}

	// launch on the server and on the player's own machine, so movement prediction agrees
	if (!HasAuthority() && !Character->IsLocallyControlled())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (const double* Last = LastLaunch.Find(Character))
	{
		if (Now - *Last < 0.75)
		{
			return;
		}
	}
	LastLaunch.Add(Character, Now);

	// boing: the jumper hears it at once, everyone else from the server
	if (Character->IsLocallyControlled())
	{
		VectraSound::Play(this, TEXT("Ability_JumpPad_Launch"), GetActorLocation());
	}
	if (HasAuthority())
	{
		VectraSound::Broadcast(this, TEXT("Ability_JumpPad_Launch"), GetActorLocation(), Character);
	}

	Character->LaunchCharacter(GetActorForwardVector() * 700.f + FVector(0, 0, 1500.f), true, true);
}

void AVectraAbilityActor::Pulse()
{
	AShooterCharacter* OwnerChar = OwnerCharacter.Get();
	if (!HasAuthority() || !OwnerChar)
	{
		return;
	}

	if (Kind == EVectraAbilityActor::ReconDrone)
	{
		UVectraAbilityComponent::ScanForTeam(OwnerChar, GetActorLocation(), 4000.f, 2, 3.2f);
		return;
	}

	if (Kind == EVectraAbilityActor::HealDrone)
	{
		const AVectraWorldState* State = AVectraWorldState::Get(this);
		for (TActorIterator<AShooterCharacter> It(GetWorld()); It; ++It)
		{
			AShooterCharacter* Other = *It;
			if (Other->IsDead() || Other->IsDowned() || FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) > FMath::Square(600.f))
			{
				continue;
			}

			const FString OtherId = UVectraBuildingSubsystem::GetPlayerId(Other);
			if (OtherId == OwnerId || (State && State->AreTeammates(OwnerId, OtherId)))
			{
				// 2 HP per half second on the 100-HP scale (4 per second)
				Other->Heal(2.f * Other->GetMaxHealth() / 100.f);
			}
		}
	}
}

float AVectraAbilityActor::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || GetMaxHealth(Kind) <= 0.f || Health <= 0.f)
	{
		return 0.f;
	}

	const bool bExplosive = VectraDamage::IsExplosive(DamageCauser);

	// the Ferro Wall is solid metal: bullets barely dent it
	float Scale = 1.f;
	if (Kind == EVectraAbilityActor::FerroWall && !bExplosive)
	{
		Scale = 0.1f;
	}

	const float Taken = Damage * Scale;
	Health -= Taken;
	if (Health <= 0.f)
	{
		VectraSound::Broadcast(this, Kind == EVectraAbilityActor::FerroWall || Kind == EVectraAbilityActor::Barricade ? TEXT("Build_Collapse_Metal") : TEXT("Ability_Break"), GetActorLocation());
		Destroy();
	}
	return Taken;
}
