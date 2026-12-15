// Vectra - sleeping bags (respawn points) and Patch's respawn beacon

#include "Crafting/VectraSleepingBag.h"
#include "Crafting/VectraPropKit.h"
#include "Building/VectraBuildingSubsystem.h"
#include "World/VectraWorldState.h"
#include "ShooterCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

using C = EVectraPropColor;

namespace
{
	int32 NextBagId = 1;

	int64 NowUnix()
	{
		return FDateTime::UtcNow().ToUnixTimestamp();
	}
}

AVectraSleepingBag::AVectraSleepingBag()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	SetNetUpdateFrequency(1.f);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AVectraSleepingBag::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraSleepingBag, OwnerId);
	DOREPLIFETIME(AVectraSleepingBag, OwnerName);
	DOREPLIFETIME(AVectraSleepingBag, bBeacon);
	DOREPLIFETIME(AVectraSleepingBag, Health);
}

void AVectraSleepingBag::InitDeployed(int32 Variant, const FString& PlacerId)
{
	OwnerId = PlacerId;
}

AVectraSleepingBag* AVectraSleepingBag::SpawnBeacon(AShooterCharacter* Owner, const FTransform& Transform)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || !Owner->HasAuthority())
	{
		return nullptr;
	}

	AVectraSleepingBag* Beacon = World->SpawnActorDeferred<AVectraSleepingBag>(AVectraSleepingBag::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Beacon)
	{
		return nullptr;
	}

	Beacon->bBeacon = true;
	Beacon->OwnerId = UVectraBuildingSubsystem::GetPlayerId(Owner);
	if (const APlayerState* PS = Owner->GetPlayerState())
	{
		Beacon->OwnerName = PS->GetPlayerName();
	}
	Beacon->FinishSpawning(Transform);
	Owner->ClientNotice(TEXT("Respawn beacon placed: your team can wake up here for 3 minutes"));
	return Beacon;
}

void AVectraSleepingBag::BeginPlay()
{
	Super::BeginPlay();

	BuildProp();

	if (HasAuthority())
	{
		BagId = NextBagId++;
		SetCanBeDamaged(true);
		if (bBeacon)
		{
			SetLifeSpan(BeaconLifetime);
		}
	}
}

AVectraSleepingBag* AVectraSleepingBag::FindById(UWorld* World, int32 InBagId)
{
	if (!World || InBagId == 0)
	{
		return nullptr;
	}
	for (TActorIterator<AVectraSleepingBag> It(World); It; ++It)
	{
		if (It->BagId == InBagId && !It->IsActorBeingDestroyed())
		{
			return *It;
		}
	}
	return nullptr;
}

bool AVectraSleepingBag::CanRespawn(const FString& PlayerId) const
{
	if (PlayerId.IsEmpty() || IsActorBeingDestroyed())
	{
		return false;
	}

	if (PlayerId == OwnerId)
	{
		return true;
	}

	// beacons work for the whole team
	const AVectraWorldState* State = AVectraWorldState::Get(this);
	return bBeacon && State && State->AreTeammates(OwnerId, PlayerId);
}

int32 AVectraSleepingBag::GetCooldownLeft() const
{
	return (int32)FMath::Max<int64>(0, ReadyUnix - NowUnix());
}

void AVectraSleepingBag::MarkUsed()
{
	if (bBeacon)
	{
		// one use
		SetLifeSpan(0.5f);
		return;
	}
	ReadyUnix = NowUnix() + (int64)RespawnCooldown;
}

FTransform AVectraSleepingBag::GetSpawnTransform() const
{
	return FTransform(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetActorLocation() + FVector(0.f, 0.f, 110.f));
}

void AVectraSleepingBag::GetRespawnOptions(UWorld* World, const FString& PlayerId, const FVector& From, TArray<FVectraRespawnOption>& Out)
{
	Out.Reset();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AVectraSleepingBag> It(World); It; ++It)
	{
		if (!It->CanRespawn(PlayerId))
		{
			continue;
		}

		FVectraRespawnOption Option;
		Option.BagId = It->BagId;
		Option.ReadyInSeconds = It->GetCooldownLeft();
		Option.DistanceMeters = FMath::RoundToInt(FVector::Dist(From, It->GetActorLocation()) / 100.f);
		Option.Name = It->bBeacon
			? FString::Printf(TEXT("%s's respawn beacon"), *It->OwnerName)
			: FString(TEXT("Sleeping bag"));
		Out.Add(Option);
	}

	Out.Sort([](const FVectraRespawnOption& A, const FVectraRespawnOption& B) { return A.DistanceMeters < B.DistanceMeters; });
}

FText AVectraSleepingBag::GetInteractPrompt() const
{
	if (bBeacon)
	{
		return FText::FromString(FString::Printf(TEXT("%s's respawn beacon"), *OwnerName));
	}
	return FText::FromString(TEXT("Sleeping Bag  -  [E] check / make it yours"));
}

void AVectraSleepingBag::OnInteract(AShooterCharacter* User)
{
	if (!HasAuthority() || !User || bBeacon)
	{
		return;
	}

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(User);
	const AVectraWorldState* State = AVectraWorldState::Get(this);

	// your own bag: tell how long until it works. A teammate's bag: you can take it over (Rust-style "assign")
	if (Id != OwnerId && State && State->AreTeammates(Id, OwnerId))
	{
		OwnerId = Id;
		User->ClientNotice(TEXT("This sleeping bag is now yours"));
		return;
	}

	if (Id != OwnerId)
	{
		User->ClientNotice(TEXT("Someone else's sleeping bag"));
		return;
	}

	const int32 Left = GetCooldownLeft();
	User->ClientNotice(Left > 0 ? FString::Printf(TEXT("Your sleeping bag: ready in %d:%02d"), Left / 60, Left % 60) : FString(TEXT("Your sleeping bag: ready")));
}

bool AVectraSleepingBag::CanPickUp(FText& OutReason) const
{
	if (bBeacon)
	{
		OutReason = FText::FromString(TEXT("Beacons can't be picked up"));
		return false;
	}
	return true;
}

float AVectraSleepingBag::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	const float Taken = VectraDeploy::ScaleDamage(Damage, DamageCauser) * 2.f;   // cloth is flimsy
	Health -= Taken;
	if (Health <= 0.f)
	{
		Destroy();
	}
	return Taken;
}

void AVectraSleepingBag::ScheduleSupportCheck()
{
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SupportTimer, this, &AVectraSleepingBag::CheckSupport, 0.5f, false);
	}
}

void AVectraSleepingBag::CheckSupport()
{
	if (!VectraDeploy::HasSupport(this))
	{
		Destroy();
	}
}

void AVectraSleepingBag::WriteSaveExtra(TArray<FString>& Out) const
{
	Out.Add(OwnerId);
	Out.Add(OwnerName);
	Out.Add(LexToString(ReadyUnix));
}

void AVectraSleepingBag::ReadSaveExtra(const TArray<FString>& In)
{
	if (In.Num() >= 3)
	{
		OwnerId = In[0];
		OwnerName = In[1];
		LexFromString(ReadyUnix, *In[2]);
	}
}

void AVectraSleepingBag::BuildProp()
{
	if (bBeacon)
	{
		FVectraPropKit::AddCollider(this, RootComponent, FVector(0, 0, 40), FVector(40, 40, 80));
		FVectraPropKit K(this, RootComponent, Parts);
		K.Cyl(C::Black, FVector(0, 0, 4), FVector(60, 60, 8));
		K.Cyl(C::Steel, FVector(0, 0, 40), FVector(18, 18, 72));
		K.Cyl(C::LampGlass, FVector(0, 0, 82), FVector(22, 22, 14));
		K.Box(C::Red, FVector(0, 0, 50), FVector(19, 19, 6));
		K.Box(C::Paper, FVector(9.6f, 0, 60), FVector(1, 10, 3));
		K.Box(C::Paper, FVector(9.6f, 0, 60), FVector(1, 3, 10));
		return;
	}

	FVectraPropKit::AddCollider(this, RootComponent, FVector(0, 0, 6), FVector(80, 200, 12));
	FVectraPropKit K(this, RootComponent, Parts);

	// a rolled-out green bag with a pillow end and a stitched seam
	K.Box(C::WoodDark, FVector(0, 0, 1.5f), FVector(84, 206, 3));                  // ground mat
	K.Box(C::Paper, FVector(0, 0, 8), FVector(76, 196, 10));
	K.Box(C::Copper, FVector(0, 10, 13.5f), FVector(74, 170, 2));                   // top layer (tan)
	K.Box(C::Concrete, FVector(0, -84, 14), FVector(58, 26, 10));                    // pillow
	K.Box(C::Black, FVector(37, 10, 13), FVector(2, 170, 1));                        // zip
	for (int32 i = 0; i < 6; ++i)
	{
		K.Box(C::WoodGrey, FVector(0, -60 + i * 28, 14.6f), FVector(74, 2, 0.6f));   // quilting
	}
}
