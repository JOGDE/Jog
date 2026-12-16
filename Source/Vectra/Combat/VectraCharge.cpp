// Vectra - placed raiding explosives (Breach Charge, Shaped Charge)

#include "Combat/VectraCharge.h"
#include "Audio/VectraSound.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"
#include "ShooterCharacter.h"
#include "ShooterProjectile.h"
#include "Inventory/VectraInventoryComponent.h"
#include "World/VectraAirdrop.h"

bool VectraDamage::IsExplosive(const AActor* DamageCauser)
{
	if (const AShooterProjectile* Projectile = Cast<AShooterProjectile>(DamageCauser))
	{
		return Projectile->IsExplosive();
	}
	return DamageCauser && DamageCauser->IsA<AVectraCharge>();
}

const FVectraChargeStats* AVectraCharge::FindStats(FName Item)
{
	auto S = [](const TCHAR* Id, float Fuse, float Damage, float PlayerDamage, float Radius)
	{
		FVectraChargeStats X;
		X.Item = FName(Id);
		X.Fuse = Fuse;
		X.Damage = Damage;
		X.PlayerDamage = PlayerDamage;
		X.Radius = Radius;
		return X;
	};

	static const TArray<FVectraChargeStats> Table = {
		//  item                 fuse  damage  player  radius
		S(TEXT("breach_charge"),  6.f, 150.f,   60.f, 250.f),
		S(TEXT("shaped_charge"), 10.f, 550.f,   90.f, 300.f),
	};

	for (const FVectraChargeStats& X : Table)
	{
		if (X.Item == Item)
		{
			return &X;
		}
	}
	return nullptr;
}

static FName ChargeHeldItem(const AShooterCharacter* Character)
{
	const UVectraInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	const int32 Slot = Character ? Character->GetSelectedHotbarSlot() : INDEX_NONE;
	return (Inventory && Inventory->IsValidSlot(Slot)) ? Inventory->GetSlot(Slot).ItemId : NAME_None;
}

bool AVectraCharge::HandlePrimary(AShooterCharacter* Character)
{
	// the Airdrop Signal is thrown through the same click and server call as the charges
	const FName Held = ChargeHeldItem(Character);
	if (!FindStats(Held) && Held != AVectraDropSignal::ItemId)
	{
		return false;
	}

	Character->ServerPlaceCharge();
	return true;
}

void AVectraCharge::ServerPlace(AShooterCharacter* Character)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World || Character->IsDead() || Character->IsDowned())
	{
		return;
	}

	const FName Item = ChargeHeldItem(Character);
	if (Item == AVectraDropSignal::ItemId)
	{
		AVectraDropSignal::ServerThrow(Character);
		return;
	}

	const FVectraChargeStats* ItemStats = FindStats(Item);
	UVectraInventoryComponent* Inventory = Character->GetInventory();
	if (!ItemStats || !Inventory)
	{
		return;
	}

	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * 250.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraPlaceCharge), false, Character);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		Character->ClientNotice(TEXT("Get closer to a wall, door or floor"));
		return;
	}

	const FTransform Transform(Hit.ImpactNormal.Rotation(), Hit.ImpactPoint + Hit.ImpactNormal * 4.f);
	AVectraCharge* Charge = World->SpawnActorDeferred<AVectraCharge>(AVectraCharge::StaticClass(), Transform, Character, Character, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Charge)
	{
		return;
	}

	Inventory->RemoveItem(Item, 1);
	VectraSound::Broadcast(Character, TEXT("Charge_Place"), Hit.ImpactPoint);
	Charge->ChargeItem = Item;
	Charge->FinishSpawning(Transform);
	Charge->Arm(*ItemStats, Character->GetController());

	// ride along with doors and whatever it's stuck to
	if (AActor* Target = Hit.GetActor())
	{
		Charge->AttachToActor(Target, FAttachmentTransformRules::KeepWorldTransform);
	}
}

AVectraCharge::AVectraCharge()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetCullDistanceSquared(FMath::Square(15000.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.08f, 0.25f, 0.18f));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	Light = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Light->SetRelativeLocation(FVector(60.f, 0.f, 30.f));
	Light->SetRelativeScale3D(FVector(0.4f, 0.12f, 0.15f));
	if (SphereMesh.Succeeded())
	{
		Light->SetStaticMesh(SphereMesh.Object);
	}

	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
		Light->SetMaterial(0, ShapeMaterial.Object);
	}
}

void AVectraCharge::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraCharge, ChargeItem);
}

void AVectraCharge::BeginPlay()
{
	Super::BeginPlay();

	const bool bShaped = ChargeItem == TEXT("shaped_charge");
	if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), bShaped ? FLinearColor(0.70f, 0.15f, 0.10f) : FLinearColor(0.55f, 0.45f, 0.20f));
	}

	// placed charges beep while the fuse burns, so defenders can hear where it is
	if (FindStats(ChargeItem))
	{
		VectraSound::SetLoop(LoopSound, true, TEXT("Charge_Fuse_Loop"), RootComponent);
	}

	// blinking red light so defenders can see it ticking
	if (UMaterialInstanceDynamic* LightMID = Light->CreateAndSetMaterialInstanceDynamic(0))
	{
		TWeakObjectPtr<UMaterialInstanceDynamic> WeakMID = LightMID;
		GetWorldTimerManager().SetTimer(BlinkTimer, FTimerDelegate::CreateWeakLambda(this, [WeakMID]()
		{
			static bool bOn = false;
			bOn = !bOn;
			if (WeakMID.IsValid())
			{
				WeakMID->SetVectorParameterValue(TEXT("Color"), bOn ? FLinearColor(1.f, 0.05f, 0.02f) : FLinearColor(0.15f, 0.02f, 0.02f));
			}
		}), 0.4f, true);
	}
}

void AVectraCharge::Arm(const FVectraChargeStats& InStats, AController* InstigatorController)
{
	Stats = InStats;
	PlacedBy = InstigatorController;
	GetWorldTimerManager().SetTimer(FuseTimer, this, &AVectraCharge::Explode, FMath::Max(Stats.Fuse, 0.5f), false);
}

void AVectraCharge::Explode()
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}

	const FVector Centre = GetActorLocation();

	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraChargeBlast), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Centre, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Stats.Radius), Params);

	TSet<AActor*> Done;
	AController* PlacedByController = PlacedBy.Get();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Victim = Overlap.GetActor();
		if (!Victim || Done.Contains(Victim) || !Victim->CanBeDamaged())
		{
			continue;
		}
		Done.Add(Victim);

		if (AShooterCharacter* Player = Cast<AShooterCharacter>(Victim))
		{
			// players: linear falloff to 25% at the edge, on the 100-HP scale
			const float Alpha = FMath::Clamp(FVector::Dist(Centre, Player->GetActorLocation()) / Stats.Radius, 0.f, 1.f);
			const float Damage = Stats.PlayerDamage * FMath::Lerp(1.f, 0.25f, Alpha) * (Player->GetMaxHealth() / 100.f);
			UGameplayStatics::ApplyDamage(Player, Damage, PlacedByController, this, nullptr);
		}
		else
		{
			// building pieces and deployables take the full hit
			UGameplayStatics::ApplyDamage(Victim, Stats.Damage, PlacedByController, this, nullptr);
		}
	}

	// heard across the map: distant boom far away, arrives late (speed of sound)
	VectraSound::Broadcast(this, VectraSound::Make(TEXT("Explo"), ChargeItem), Centre);

	MulticastBoom(Centre, Stats.Radius);
	Destroy();
}

void AVectraCharge::MulticastBoom_Implementation(const FVector& Location, float Radius)
{
	// placeholder flash until Astra adds the explosion VFX and sound
	if (const UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_DedicatedServer)
		{
			DrawDebugSphere(World, Location, Radius, 16, FColor(255, 140, 20), false, 0.6f, 0, 4.f);
		}
	}
}
