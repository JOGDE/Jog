// Vectra - footsteps and movement sounds (see header)

#include "Audio/VectraFootstepComponent.h"
#include "Audio/VectraSound.h"
#include "Audio/VectraSoundSettings.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/World.h"
#include "Movement/VectraMovementComponent.h"
#include "Building/VectraBuildingPiece.h"
#include "Gathering/VectraResourceSubsystem.h"

UVectraFootstepComponent::UVectraFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(false);
}

void UVectraFootstepComponent::BeginPlay()
{
	Super::BeginPlay();

	// no ears on a dedicated server
	if (IsRunningDedicatedServer() || (GetWorld() && GetWorld()->GetNetMode() == NM_DedicatedServer))
	{
		SetComponentTickEnabled(false);
	}
}

void UVectraFootstepComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SlideLoop)
	{
		SlideLoop->Stop();
		SlideLoop = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

FName UVectraFootstepComponent::GetSurfaceAt(const UObject* WorldContext, const FHitResult& Hit)
{
	static const TCHAR* Words[] = { TEXT("Grass"), TEXT("Dirt"), TEXT("Gravel"), TEXT("Rock"), TEXT("Sand"), TEXT("Snow"), TEXT("Wood"), TEXT("Metal"), TEXT("Concrete"), TEXT("Water"), TEXT("Flesh") };

	// 1) a physical material (Astra's materials can set these): settings map, or a surface word in its name
	if (const UPhysicalMaterial* PM = Hit.PhysMaterial.Get())
	{
		const FString PMName = PM->GetName();
		if (const FName* Mapped = GetDefault<UVectraSoundSettings>()->SurfaceTypeToFootstep.Find(FName(*PMName)))
		{
			return *Mapped;
		}
		for (const TCHAR* W : Words)
		{
			if (PMName.Contains(W))
			{
				return FName(W);
			}
		}
		if (PMName.Contains(TEXT("Stone")))
		{
			return TEXT("Rock");
		}
	}

	// 2) building pieces: by grade
	const AActor* HitActor = Hit.GetActor();
	if (const AVectraBuildingPiece* Piece = Cast<AVectraBuildingPiece>(HitActor))
	{
		switch (Piece->Grade)
		{
		case EVectraBuildGrade::Twig:
		case EVectraBuildGrade::Wood:  return TEXT("Wood");
		case EVectraBuildGrade::Stone: return TEXT("Concrete");
		default:                       return TEXT("Metal");
		}
	}

	// 3) characters
	if (HitActor && HitActor->IsA<ACharacter>())
	{
		return TEXT("Flesh");
	}

	// 4) the ground: by biome (jungle grass, desert sand, snow, volcanic gravel); other props read as concrete
	const bool bTerrain = !HitActor || HitActor->GetClass()->GetName().Contains(TEXT("Landscape"));
	if (!bTerrain)
	{
		return TEXT("Concrete");
	}

	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (UVectraResourceSubsystem* Resources = World ? World->GetSubsystem<UVectraResourceSubsystem>() : nullptr)
	{
		switch (Resources->GetBiomeAtLazy(Hit.ImpactPoint))
		{
		case TEXT('j'): return TEXT("Grass");
		case TEXT('d'): return TEXT("Sand");
		case TEXT('s'): return TEXT("Snow");
		case TEXT('v'): return TEXT("Gravel");
		case TEXT('w'): return TEXT("Sand");
		default: break;
		}
	}
	return TEXT("Dirt");
}

FName UVectraFootstepComponent::TraceSurface(FVector& OutFoot) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Start = Character->GetActorLocation();
	const FVector End = Start - FVector(0.f, 0.f, HalfHeight + 60.f);
	OutFoot = Start - FVector(0.f, 0.f, HalfHeight);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraFootstep), false, Character);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return TEXT("Dirt");
	}
	OutFoot = Hit.ImpactPoint;
	return GetSurfaceAt(this, Hit);
}

void UVectraFootstepComponent::PlayStep(FName Gait, float Volume, float RangeScale)
{
	FVector Foot;
	const FName Surface = TraceSurface(Foot);
	VectraSound::Play(this, VectraSound::Make(TEXT("Foot"), Surface, *Gait.ToString()), Foot, Volume, 1.f, RangeScale);
}

void UVectraFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move || Character->IsHidden())
	{
		return;
	}

	// far from the listener: nothing to hear
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		if (FVector::DistSquared(Camera->GetCameraLocation(), Character->GetActorLocation()) > FMath::Square(MaxListenDistance))
		{
			bWasOnGround = Move->IsMovingOnGround();
			StrideDistance = 0.f;
			VectraSound::SetLoop(SlideLoop, false, NAME_None, nullptr);
			return;
		}
	}

	const UVectraMovementComponent* VMove = Cast<UVectraMovementComponent>(Move);
	const bool bLocal = Character->IsLocallyControlled();
	const float OwnScale = bLocal ? GetDefault<UVectraSoundSettings>()->OwnFootstepVolume : 1.f;

	const FVector Velocity = Character->GetVelocity();
	const float Speed = Velocity.Size2D();
	const bool bOnGround = Move->IsMovingOnGround();
	const bool bSliding = VMove && VMove->IsSliding();
	const bool bMantling = VMove && VMove->IsMantling();
	const bool bCrouched = Character->bIsCrouched && !bSliding;

	// swimming strokes
	if (Move->IsSwimming())
	{
		SwimTimer -= DeltaTime;
		if (SwimTimer <= 0.f && Speed > 50.f)
		{
			SwimTimer = 0.9f;
			VectraSound::Play(this, TEXT("Move_Swim"), Character->GetActorLocation(), OwnScale);
		}
		bWasOnGround = false;
		return;
	}

	// landing: louder the harder you hit
	if (bOnGround && !bWasOnGround && LastAirVelocityZ < -300.f)
	{
		FVector Foot;
		const FName Surface = TraceSurface(Foot);
		const float Impact = FMath::GetMappedRangeValueClamped(FVector2D(300.f, 1400.f), FVector2D(0.45f, 1.3f), -LastAirVelocityZ);
		VectraSound::Play(this, VectraSound::Make(TEXT("Move_Land"), Surface), Foot, Impact * OwnScale);
		StrideDistance = 0.f;
	}

	// jump
	if (!bOnGround && bWasOnGround && Velocity.Z > 250.f && !bMantling)
	{
		VectraSound::Play(this, TEXT("Move_Jump"), Character->GetActorLocation(), OwnScale);
	}

	// mantle (climbing onto a ledge)
	if (bMantling && !bWasMantling)
	{
		VectraSound::Play(this, TEXT("Move_Mantle"), Character->GetActorLocation(), OwnScale);
	}

	// slide: a whoosh as it starts, then a scrape that fades with speed
	if (bSliding && !bWasSliding)
	{
		VectraSound::Play(this, TEXT("Move_Slide_Start"), Character->GetActorLocation(), OwnScale);
	}
	const bool bSlideLoop = bSliding && Speed > 150.f;
	VectraSound::SetLoop(SlideLoop, bSlideLoop, TEXT("Move_Slide_Loop"), Character->GetRootComponent(),
		OwnScale * FMath::GetMappedRangeValueClamped(FVector2D(150.f, 1000.f), FVector2D(0.3f, 1.f), Speed));

	// footsteps: one per stride; longer strides and louder steps the faster you go
	if (bOnGround && !bSliding && !bMantling && Speed > 60.f)
	{
		FName Gait = TEXT("Walk");
		float Stride = 150.f;
		float Volume = 0.8f;
		float Range = 1.f;
		if (bCrouched)
		{
			Stride = 115.f;
			Volume = 0.35f;
			Range = 0.45f;
		}
		else if (Speed > 520.f)
		{
			Gait = TEXT("Sprint");
			Stride = 235.f;
			Volume = 1.15f;
			Range = 1.25f;
		}
		else if (Speed > 260.f)
		{
			Gait = TEXT("Run");
			Stride = 190.f;
			Volume = 1.f;
		}

		StrideDistance += Speed * DeltaTime;
		if (StrideDistance >= Stride)
		{
			StrideDistance = FMath::Fmod(StrideDistance, Stride);
			PlayStep(Gait, Volume * OwnScale, Range);
		}
	}
	else if (!bOnGround)
	{
		// first step after landing comes quickly
		StrideDistance = 100.f;
	}

	LastAirVelocityZ = bOnGround ? 0.f : Velocity.Z;
	bWasOnGround = bOnGround;
	bWasSliding = bSliding;
	bWasMantling = bMantling;
}
