// Vectra - C++ base for the character anim Blueprints: movement, lean, sway and held-item values

#include "Animation/VectraAnimInstance.h"
#include "Inventory/VectraHeldItemComponent.h"
#include "Movement/VectraMovementComponent.h"
#include "ShooterCharacter.h"
#include "ShooterWeapon.h"
#include "Components/SkeletalMeshComponent.h"

void UVectraAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	bHasLast = false;
}

void UVectraAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	AShooterCharacter* Character = Cast<AShooterCharacter>(TryGetPawnOwner());
	if (!Character || DeltaSeconds <= 0.f)
	{
		return;
	}

	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	bIsFirstPerson = Mesh && Mesh == Character->GetFirstPersonMesh();

	// ---------- movement (read only) ----------
	const FVector Velocity = Character->GetVelocity();
	const FRotator BodyRot = Character->GetActorRotation();
	Speed = Velocity.Size2D();
	bIsMoving = Speed > 10.f;
	VerticalSpeed = Velocity.Z;

	const FVector LocalVel = BodyRot.UnrotateVector(FVector(Velocity.X, Velocity.Y, 0.f));
	Direction = bIsMoving ? FMath::RadiansToDegrees(FMath::Atan2(LocalVel.Y, LocalVel.X)) : 0.f;

	const UVectraMovementComponent* Move = Character->GetVectraMovement();
	bIsSprinting = Move && Move->IsSprinting();
	bIsSliding = Move && Move->IsSliding();
	bIsMantling = Move && Move->IsMantling();
	bIsInAir = Move ? Move->IsFalling() : false;
	bIsCrouched = Character->bIsCrouched;
	bIsDowned = Character->IsDowned();
	AimPitch = FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch);

	// sprint blend: eases with speed so starting and stopping a sprint isn't a pose snap
	const float SprintTarget = (bIsSprinting && !bIsInAir && !bIsSliding)
		? FMath::Clamp((Speed - SprintBlendStartSpeed) / FMath::Max(SprintBlendFullSpeed - SprintBlendStartSpeed, 1.f), 0.f, 1.f) : 0.f;
	SprintAlpha = FMath::FInterpTo(SprintAlpha, SprintTarget, DeltaSeconds, SprintBlendInterpSpeed);

	// ---------- lean into turns and strafes ----------
	const float Yaw = BodyRot.Yaw;
	const float TurnRate = bHasLast ? FRotator::NormalizeAxis(Yaw - LastYaw) / DeltaSeconds : 0.f;
	LastYaw = Yaw;
	const float SpeedWeight = FMath::Clamp(Speed / 600.f, 0.f, 1.f);
	const float LeanTarget = bIsInAir ? 0.f
		: FMath::Clamp((TurnRate * LeanPerTurnRate + LocalVel.Y / 100.f * LeanPerStrafe) * SpeedWeight, -MaxLean, MaxLean);
	LeanAngle = FMath::FInterpTo(LeanAngle, LeanTarget, DeltaSeconds, LeanInterpSpeed);

	// ---------- bob: a figure-eight that follows the steps ----------
	const bool bGrounded = !bIsInAir && !bIsSliding && !bIsMantling;
	BobWeight = FMath::FInterpTo(BobWeight, (bGrounded && bIsMoving) ? 1.f : 0.f, DeltaSeconds, 8.f);
	BobPhase = FMath::Fmod(BobPhase + Speed / 100.f * StepsPerMetre * DeltaSeconds * PI, 2.f * PI);
	const float BobAmount = FMath::Lerp(WalkBobAmount, SprintBobAmount, SprintAlpha) * BobWeight;
	BobOffset = FVector(0.f, FMath::Sin(BobPhase) * BobAmount, -FMath::Abs(FMath::Cos(BobPhase)) * BobAmount);

	// ---------- sway: the arms trail the view a little ----------
	const FRotator View = Character->GetBaseAimRotation();
	FRotator Target = FRotator::ZeroRotator;
	if (bHasLast)
	{
		const float DPitch = FRotator::NormalizeAxis(View.Pitch - LastView.Pitch);
		const float DYaw = FRotator::NormalizeAxis(View.Yaw - LastView.Yaw);
		Target.Pitch = FMath::Clamp(-DPitch * SwayPerDegree, -MaxSway, MaxSway);
		Target.Yaw = FMath::Clamp(-DYaw * SwayPerDegree, -MaxSway, MaxSway);
		Target.Roll = FMath::Clamp(-DYaw * SwayPerDegree * 0.5f, -MaxSway, MaxSway) + LeanAngle * 0.3f;
	}
	LastView = View;
	SwayRotation = FMath::RInterpTo(SwayRotation, Target, DeltaSeconds, SwayInterpSpeed);

	// ---------- landing ----------
	if (bIsInAir)
	{
		LastFallSpeed = FMath::Min(LastFallSpeed, VerticalSpeed);
	}
	else if (bWasInAir)
	{
		LandingStrength = FMath::Clamp(-LastFallSpeed / 1200.f, 0.f, 1.f);
		TimeSinceLanded = 0.f;
		LastFallSpeed = 0.f;
	}
	TimeSinceLanded += DeltaSeconds;
	bWasInAir = bIsInAir;
	bHasLast = true;

	// ---------- held item ----------
	bHoldingGun = Character->GetCurrentWeapon() != nullptr;
	const UVectraHeldItemComponent* Held = Character->GetHeldItemComponent();
	GripStyle = (Held && !bHoldingGun) ? Held->GetGripStyle() : (bHoldingGun ? EVectraGripStyle::Gun : EVectraGripStyle::None);
	bHoldingItem = GripStyle != EVectraGripStyle::None && GripStyle != EVectraGripStyle::Gun;
	bTwoHandedGrip = bHoldingItem && Held->IsTwoHanded();
	UseAlpha = (bHoldingItem && Held) ? Held->GetUseAlpha() : 0.f;
	LoweredAlpha = bHoldingGun ? Character->GetCurrentWeapon()->GetLoweredAlpha() : ((bHoldingItem && Held) ? Held->GetLoweredAlpha() : 0.f);

	FTransform LeftWorld;
	const bool bLeftTarget = bTwoHandedGrip && !bIsDowned && Held->GetLeftHandTarget(bIsFirstPerson, LeftWorld);
	if (bLeftTarget && Mesh)
	{
		LeftHandIKTransform = LeftWorld.GetRelativeTransform(Mesh->GetComponentTransform());
	}
	LeftHandIKAlpha = FMath::FInterpTo(LeftHandIKAlpha, bLeftTarget ? 1.f : 0.f, DeltaSeconds, 10.f);
}
