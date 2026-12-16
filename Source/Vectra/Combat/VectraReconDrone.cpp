// Vectra - Warden's ultimate: a recon drone the player flies while their body stands still

#include "Combat/VectraReconDrone.h"
#include "Audio/VectraSound.h"
#include "Combat/VectraAbilityComponent.h"
#include "Crafting/VectraPropKit.h"
#include "Building/VectraBuildingSubsystem.h"
#include "ShooterCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

using C = EVectraPropColor;

AVectraReconDrone::AVectraReconDrone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(20.f);
	SetNetCullDistanceSquared(FMath::Square(20000.f));

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(32.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);       // players don't bump it around
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Collision);
	Camera->SetRelativeLocation(FVector(20.f, 0.f, -6.f));
	Camera->FieldOfView = 95.f;
}

void AVectraReconDrone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraReconDrone, Pilot);
	DOREPLIFETIME(AVectraReconDrone, Health);
	DOREPLIFETIME(AVectraReconDrone, EndServerTime);
}

AVectraReconDrone* AVectraReconDrone::SpawnFor(AShooterCharacter* InPilot, const FVector& Location, const FRotator& Rotation)
{
	UWorld* World = InPilot ? InPilot->GetWorld() : nullptr;
	if (!World || !InPilot->HasAuthority())
	{
		return nullptr;
	}

	const FTransform Transform(Rotation, Location);
	AVectraReconDrone* Drone = World->SpawnActorDeferred<AVectraReconDrone>(AVectraReconDrone::StaticClass(), Transform, InPilot, InPilot, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Drone)
	{
		return nullptr;
	}

	Drone->Pilot = InPilot;
	Drone->EndServerTime = Drone->GetServerTime() + Lifetime;
	Drone->FinishSpawning(Transform);
	return Drone;
}

float AVectraReconDrone::GetServerTime() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.f);
}

float AVectraReconDrone::GetTimeLeft() const
{
	return FMath::Max(0.f, EndServerTime - GetServerTime());
}

bool AVectraReconDrone::IsPilotedHere() const
{
	return Pilot && Pilot->IsLocallyControlled();
}

void AVectraReconDrone::BeginPlay()
{
	Super::BeginPlay();

	// placeholder look (Astra owns the real model): a small quad-copter with a blue eye
	FVectraPropKit K(this, Collision, Parts);
	K.Box(C::Steel, FVector::ZeroVector, FVector(36.f, 36.f, 12.f));
	K.Box(C::LampGlass, FVector(18.f, 0.f, -4.f), FVector(8.f, 14.f, 8.f));
	for (const FVector2D& Arm : { FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
	{
		const FVector Tip(Arm.X * 30.f, Arm.Y * 30.f, 4.f);
		K.Box(C::Black, Tip * 0.5f, FVector(36.f, 4.f, 3.f), FRotator(0.f, Arm.X * Arm.Y > 0 ? 45.f : -45.f, 0.f));
		K.Cyl(C::Black, Tip, FVector(26.f, 26.f, 1.5f));
	}
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		VectraSound::SetLoop(RotorLoop, true, TEXT("Drone_Hover_Loop"), RootComponent);
	}

	if (HasAuthority())
	{
		const float Life = FMath::Max(1.f, EndServerTime - GetServerTime());
		GetWorldTimerManager().SetTimer(EndTimer, this, &AVectraReconDrone::EndDrone, Life, false);
		GetWorldTimerManager().SetTimer(PingTimer, this, &AVectraReconDrone::Ping, PingInterval, true, 0.5f);
		LastServerMoveTime = GetWorld()->GetTimeSeconds();
	}

	// the pilot's body hands its controls (and camera) to the drone, on the server and on the pilot's machine
	if (Pilot && (HasAuthority() || Pilot->IsLocallyControlled()))
	{
		Pilot->SetPilotedDrone(this);
	}
}

void AVectraReconDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Pilot && Pilot->GetPilotedDrone() == this)
	{
		Pilot->SetPilotedDrone(nullptr);
	}
	Super::EndPlay(EndPlayReason);
}

void AVectraReconDrone::AddMoveInput(float Right, float Forward)
{
	MoveInput.X = FMath::Clamp(MoveInput.X + Right, -1.f, 1.f);
	MoveInput.Y = FMath::Clamp(MoveInput.Y + Forward, -1.f, 1.f);
}

bool AVectraReconDrone::IsAllowedAt(const FVector& Location) const
{
	if (!Pilot)
	{
		return false;
	}

	if (FVector::DistSquared(Location, Pilot->GetActorLocation()) > FMath::Square(MaxRange))
	{
		return false;
	}

	// Jonah's rule: no ability gets into someone else's base
	const UVectraBuildingSubsystem* Buildings = GetWorld() ? GetWorld()->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
	return !Buildings || !Buildings->IsBuildingBlocked(Location, UVectraBuildingSubsystem::GetPlayerId(Pilot));
}

void AVectraReconDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsPilotedHere() || bEnded)
	{
		return;
	}

	const AController* Controller = Pilot->GetController();
	const FRotator View = Controller ? Controller->GetControlRotation() : GetActorRotation();

	// fly toward where you look; Space goes straight up
	const FRotationMatrix Basis(View);
	FVector Dir = Basis.GetUnitAxis(EAxis::X) * MoveInput.Y + Basis.GetUnitAxis(EAxis::Y) * MoveInput.X;
	if (bAscend)
	{
		Dir.Z += 1.f;
	}
	Dir = Dir.GetClampedToMaxSize(1.f);
	MoveInput = FVector2D::ZeroVector;   // input arrives again every frame while a key is held

	const FVector Target = GetActorLocation() + Dir * Speed * DeltaSeconds;
	if (!Dir.IsNearlyZero() && IsAllowedAt(Target))
	{
		SetActorLocationAndRotation(Target, View, true);
	}
	else
	{
		SetActorRotation(View);
	}

	SendTimer -= DeltaSeconds;
	if (SendTimer <= 0.f)
	{
		SendTimer = 1.f / 15.f;
		if (!HasAuthority())
		{
			ServerMoveDrone(GetActorLocation(), View);
		}
	}
}

void AVectraReconDrone::ServerMoveDrone_Implementation(FVector_NetQuantize10 NewLocation, FRotator NewRotation)
{
	if (bEnded)
	{
		return;
	}

	// don't trust the client: no faster than the drone flies, no further than its range
	const double Now = GetWorld()->GetTimeSeconds();
	const float Allowed = Speed * float(Now - LastServerMoveTime + 0.25) * 1.5f + 50.f;
	LastServerMoveTime = Now;

	FVector Target = NewLocation;
	const FVector Step = Target - GetActorLocation();
	if (Step.Size() > Allowed)
	{
		Target = GetActorLocation() + Step.GetSafeNormal() * Allowed;
	}

	if (IsAllowedAt(Target))
	{
		SetActorLocationAndRotation(Target, NewRotation, true);
	}
	else
	{
		SetActorRotation(NewRotation);
	}
}

void AVectraReconDrone::PostNetReceiveLocationAndRotation()
{
	// the pilot flies it locally; only everyone else follows the server
	if (IsPilotedHere())
	{
		return;
	}
	Super::PostNetReceiveLocationAndRotation();
}

void AVectraReconDrone::RequestExit()
{
	if (HasAuthority())
	{
		EndDrone();
	}
	else
	{
		ServerExit();
	}
}

void AVectraReconDrone::ServerExit_Implementation()
{
	EndDrone();
}

void AVectraReconDrone::Ping()
{
	if (Pilot && !bEnded)
	{
		UVectraAbilityComponent::ScanForTeam(Pilot, GetActorLocation(), PingRadius, 2, PingInterval + 0.5f);
		VectraSound::Broadcast(this, TEXT("Drone_Ping"), GetActorLocation());
	}
}

void AVectraReconDrone::EndDrone()
{
	if (!HasAuthority() || bEnded)
	{
		return;
	}
	bEnded = true;

	GetWorldTimerManager().ClearTimer(PingTimer);
	GetWorldTimerManager().ClearTimer(EndTimer);
	VectraSound::Broadcast(this, TEXT("Drone_End"), GetActorLocation());

	if (Pilot && Pilot->GetPilotedDrone() == this)
	{
		Pilot->SetPilotedDrone(nullptr);
	}
	Destroy();
}

float AVectraReconDrone::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bEnded || Damage <= 0.f)
	{
		return 0.f;
	}

	Health -= Damage;
	if (Health <= 0.f)
	{
		if (Pilot)
		{
			Pilot->ClientNotice(TEXT("Your drone was shot down"));
		}
		EndDrone();
	}
	return Damage;
}
