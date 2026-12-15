// Vectra - Apex-style character movement (networked, client-predicted)

#include "Movement/VectraMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/RootMotionSource.h"

// =====================================================================================
//  Saved move / prediction data
// =====================================================================================

void UVectraMovementComponent::FSavedMove_Vectra::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = false;
	bSavedJumpHeld = false;
	bSavedBounce = false;
	StartState = {};
}

uint8 UVectraMovementComponent::FSavedMove_Vectra::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();

	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_0;
	}

	if (bSavedJumpHeld)
	{
		Result |= FLAG_Custom_1;
	}

	if (bSavedBounce)
	{
		Result |= FLAG_Custom_2;
	}
	return Result;
}

bool UVectraMovementComponent::FSavedMove_Vectra::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_Vectra* Other = static_cast<const FSavedMove_Vectra*>(NewMove.Get());

	if (bSavedBounce || Other->bSavedBounce || StartState.BounceWindow > 0.f ||
		StartState.bLandingSlide || Other->StartState.bLandingSlide ||
		bSavedWantsToSprint != Other->bSavedWantsToSprint || bSavedJumpHeld != Other->bSavedJumpHeld)
	{
		return false;
	}

	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void UVectraMovementComponent::FSavedMove_Vectra::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

	if (const UVectraMovementComponent* Move = Cast<UVectraMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsToSprint = Move->bWantsToSprint;
		bSavedJumpHeld = Move->bJumpHeld;
		bSavedBounce = Move->bBouncePressed;
		StartState = Move->State;
	}
}

void UVectraMovementComponent::FSavedMove_Vectra::CombineWith(const FSavedMove_Character* OldMove, ACharacter* C, APlayerController* PC, const FVector& OldStartLocation)
{
	Super::CombineWith(OldMove, C, PC, OldStartLocation);
	// The engine rewinds location and velocity. Rewind our timers by the same amount.
	StartState = static_cast<const FSavedMove_Vectra*>(OldMove)->StartState;
	CastChecked<UVectraMovementComponent>(C->GetCharacterMovement())->State = StartState;
}

void UVectraMovementComponent::FSavedMove_Vectra::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);

	if (UVectraMovementComponent* Move = Cast<UVectraMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bWantsToSprint = bSavedWantsToSprint;
		Move->bJumpHeld = bSavedJumpHeld;
		Move->bBouncePressed = bSavedBounce;
		Move->State = StartState;
	}
}

UVectraMovementComponent::FNetworkPredictionData_Client_Vectra::FNetworkPredictionData_Client_Vectra(const UCharacterMovementComponent& ClientMovement)
	: Super(ClientMovement)
{
}

FSavedMovePtr UVectraMovementComponent::FNetworkPredictionData_Client_Vectra::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_Vectra());
}

FNetworkPredictionData_Client* UVectraMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UVectraMovementComponent* MutableThis = const_cast<UVectraMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Vectra(*this);
		MutableThis->ClientPredictionData->MaxSmoothNetUpdateDist = 92.f;
		MutableThis->ClientPredictionData->NoSmoothNetUpdateDist = 140.f;
	}

	return ClientPredictionData;
}

bool UVectraMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	// Replaying old flags must not replace a new button press or release this frame.
	TGuardValue<bool> SprintGuard(bWantsToSprint, bWantsToSprint);
	TGuardValue<bool> JumpGuard(bJumpHeld, bJumpHeld);
	TGuardValue<bool> BounceGuard(bBouncePressed, bBouncePressed);
	return Super::ClientUpdatePositionAfterServerUpdate();
}

void UVectraMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bJumpHeld = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bBouncePressed = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
}

// =====================================================================================
//  Setup / queries
// =====================================================================================

UVectraMovementComponent::UVectraMovementComponent()
{
	// snappy Apex-like ground feel
	MaxWalkSpeed = RunSpeed;
	MaxWalkSpeedCrouched = CrouchSpeed;
	MaxAcceleration = 3000.f;
	GroundFriction = 8.f;
	BrakingDecelerationWalking = 2000.f;

	// jumping and air
	JumpZVelocity = 520.f;
	GravityScale = 1.25f;

	// the terrain generator keeps every slope under ~40 deg, so the whole map can be walked;
	// 48 deg leaves margin for bumps and building ramps
	SetWalkableFloorAngle(48.f);
	MaxStepHeight = 50.f;
	AirControl = 1.f;
	BrakingDecelerationFalling = 0.f;
	FallingLateralFriction = 0.f;

	// crouching
	NavAgentProps.bCanCrouch = true;
	bCanWalkOffLedgesWhenCrouching = true;
	SetCrouchedHalfHeight(55.f);
}

bool UVectraMovementComponent::IsSliding() const
{
	return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(EVectraMoveMode::Slide);
}

bool UVectraMovementComponent::IsSprinting() const
{
	if (!bWantsToSprint || IsCrouching() || !UpdatedComponent)
	{
		return false;
	}

	// only sprint while pushing mostly forward
	const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	return FVector::DotProduct(Acceleration.GetSafeNormal2D(), Forward) > 0.5f;
}

float UVectraMovementComponent::GetMaxSpeed() const
{
	if (IsSliding())
	{
		return SlideMaxSpeed;
	}

	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
		if (IsCrouching())
		{
			return CrouchSpeed;
		}
		return IsSprinting() ? SprintSpeed : RunSpeed;

	case MOVE_Falling:
		// used as the "wish speed" for air strafing
		return IsSprinting() ? SprintSpeed : RunSpeed;

	default:
		return Super::GetMaxSpeed();
	}
}

float UVectraMovementComponent::GetMaxBrakingDeceleration() const
{
	return IsSliding() ? 0.f : Super::GetMaxBrakingDeceleration();
}

bool UVectraMovementComponent::IsMovingOnGround() const
{
	return Super::IsMovingOnGround() || (UpdatedComponent && IsSliding());
}

bool UVectraMovementComponent::CanCrouchInCurrentState() const
{
	return Super::CanCrouchInCurrentState() || IsSliding();
}

void UVectraMovementComponent::PressJump()
{
	if (!bJumpHeld && IsFalling())
	{
		bBouncePressed = true;
	}
	bJumpHeld = true;
}

bool UVectraMovementComponent::DoJump(bool bReplayingMoves, float DeltaTime)
{
	const bool bSlideJump = IsSliding();
	if (!Super::DoJump(bReplayingMoves, DeltaTime))
	{
		return false;
	}
	if (bSlideJump)
	{
		const bool bEarly = State.SlideLockLeft > 0.f && Velocity.Size2D() > SlideCarrySpeed;
		const float Speed = FMath::Min(MaxAirSpeed, bEarly ?
			FMath::Min(float(Velocity.Size2D()), SprintSpeed) : float(Velocity.Size2D()) + SlideJumpBoost);
		const FVector Carry = Velocity.GetSafeNormal2D() * Speed;
		Velocity.X = Carry.X;
		Velocity.Y = Carry.Y;
	}
	return true;
}

bool UVectraMovementComponent::TryWallBounce()
{
	if (!IsJumpAllowed() || HasAnimRootMotion() || CurrentRootMotion.HasOverrideVelocity() ||
		Velocity.Z < -850.f || Velocity.Z > 350.f)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const FVector Facing = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraWall), false, CharacterOwner);
	FHitResult Hit;
	// Sweep a sphere at chest height. A glancing contact should not depend on camera yaw.
	if (!GetWorld()->SweepSingleByProfile(Hit, Center, Center + Facing * (WallReach + 3.f),
		FQuat::Identity, Capsule->GetCollisionProfileName(), FCollisionShape::MakeSphere(Radius - 2.f), Params)
		|| Hit.bStartPenetrating || FMath::Abs(Hit.ImpactNormal.Z) > 0.2f ||
		!Hit.GetComponent() || Hit.GetComponent()->Mobility != EComponentMobility::Static)
	{
		return false;
	}

	const FVector Normal = Hit.ImpactNormal.GetSafeNormal2D();
	if (FVector::DotProduct(Facing, -Normal) < 0.70f || FVector::DotProduct(Velocity, Normal) > 25.f)
	{
		return false;
	}

	// Keep the incoming tangent. The server computes both the wall and the impulse.
	const FVector Tangent = FVector::VectorPlaneProject(FVector(Velocity.X, Velocity.Y, 0), Normal);
	Velocity = (Tangent + Normal * WallPushSpeed).GetClampedToMaxSize(MaxAirSpeed);
	Velocity.Z = WallRiseSpeed;
	State.bBounced = true;
	State.BounceWindow = 0.f;
	State.MantleCooldownLeft = 0.25f;
	return true;
}

bool UVectraMovementComponent::CanAttemptJump() const
{
	// the engine blocks jumping while crouch is held; Apex doesn't (slide-jump, crouch-jump)
	return IsJumpAllowed() && (IsMovingOnGround() || IsFalling());
}

// =====================================================================================
//  Per-move state update
// =====================================================================================

void UVectraMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
		return;
	}

	if (bBouncePressed && IsFalling() && !State.bBounced)
	{
		State.BounceWindow = WallInputWindow;
	}
	bBouncePressed = false;
	if (IsMovingOnGround())
	{
		State.bBounced = false;
		State.BounceWindow = 0.f;
	}
	State.SlideLockLeft = FMath::Max(0.f, State.SlideLockLeft - DeltaSeconds);
	// timers run in simulated time so the client and server agree on them
	State.SlideBoostCooldownLeft = FMath::Max(0.f, State.SlideBoostCooldownLeft - DeltaSeconds);
	State.BhopGraceLeft = FMath::Max(0.f, State.BhopGraceLeft - DeltaSeconds);
	State.MantleCooldownLeft = FMath::Max(0.f, State.MantleCooldownLeft - DeltaSeconds);

	// base class handles crouch / uncrouch
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	// slide in / out
	if (MovementMode == MOVE_Walking && bWantsToCrouch && CanEnterSlide())
	{
		EnterSlide();
	}
	else if (IsSliding() && !bWantsToCrouch)
	{
		ExitSlide();
	}

	State.bLandingSlide = false;
	if (State.BounceWindow > 0.f && IsFalling() && !State.bBounced && TryWallBounce())
	{
		return;
	}
	State.BounceWindow = FMath::Max(0.f, State.BounceWindow - DeltaSeconds);

	// mantle
	if (IsMantling())
	{
		TickMantle();
	}
	else if (State.MantleCooldownLeft <= 0.f && State.BounceWindow <= 0.f && IsFalling() && bJumpHeld)
	{
		TryStartMantle();
	}
}

void UVectraMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	if (IsSliding())
	{
		// Stand up towards the ceiling instead of growing down through the floor.
		bCrouchMaintainsBaseLocation = true;
	}

	// if something knocked us out of a mantle (teleport, death...), forget it
	if (MantlePhase != 0 && MovementMode != MOVE_Flying)
	{
		MantlePhase = 0;
		RemoveRootMotionSourceByID(MantleRootMotionID);
	}
}

void UVectraMovementComponent::ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations)
{
	// Open grace before the remaining simulation step can brake horizontal velocity.
	State.BhopGraceLeft = BhopGraceTime;
	State.bBounced = false;
	State.BounceWindow = 0.f;
	State.bLandingSlide = bWantsToCrouch && Velocity.Z < -250.f;
	Super::ProcessLanded(Hit, RemainingTime, Iterations);
}

// =====================================================================================
//  Velocity: air strafing and bunny-hop grace
// =====================================================================================

FVector UVectraMovementComponent::GetFallingLateralAcceleration(float DeltaTime)
{
	// full input in the air; the air-strafe math below limits what it can do
	return FVector(Acceleration.X, Acceleration.Y, 0.f);
}

void UVectraMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	const bool bRootMotion = HasAnimRootMotion() || CurrentRootMotion.HasOverrideVelocity();

	if (IsFalling() && !bFluid && !bRootMotion)
	{
		// Source/Quake-style air acceleration. The caller has zeroed Velocity.Z for us.
		const FVector WishDir = Acceleration.GetSafeNormal2D();

		if (!WishDir.IsNearlyZero())
		{
			const float InputScale = FMath::Clamp(Acceleration.Size2D() / FMath::Max(GetMaxAcceleration(), 1.f), 0.f, 1.f);
			const float WishSpeed = GetMaxSpeed() * InputScale;
			const float CappedWishSpeed = FMath::Min(WishSpeed, AirStrafeSpeedCap);
			const float CurrentSpeed = FVector::DotProduct(FVector(Velocity.X, Velocity.Y, 0.f), WishDir);
			const float AddSpeed = CappedWishSpeed - CurrentSpeed;

			if (AddSpeed > 0.f)
			{
				const float AccelSpeed = FMath::Min(AirAccelerate * WishSpeed * DeltaTime, AddSpeed);
				Velocity += WishDir * AccelSpeed;
			}
		}

		// keep strafing from snowballing forever
		FVector Horizontal(Velocity.X, Velocity.Y, 0.f);
		if (Horizontal.SizeSquared() > FMath::Square(MaxAirSpeed))
		{
			Horizontal = Horizontal.GetSafeNormal() * MaxAirSpeed;
			Velocity.X = Horizontal.X;
			Velocity.Y = Horizontal.Y;
		}

		return;
	}

	// A short run-to-sprint ramp without delaying the first step or changing the
	// input vector that prediction packs. Keep partial stick input proportional.
	const bool bRamp = MovementMode == MOVE_Walking && IsSprinting() && !bRootMotion;
	const FVector Input = Acceleration;
	if (bRamp && DeltaTime > MIN_TICK_TIME && !Input.IsNearlyZero())
	{
		const float BeforeRun = FMath::Clamp((RunSpeed - float(Velocity.Size2D())) / float(Input.Size()), 0.f, DeltaTime);
		const float Ratio = FMath::Min(1.f, SprintAcceleration / FMath::Max(GetMaxAcceleration(), 1.f));
		Acceleration *= FMath::Lerp(Ratio, 1.f, BeforeRun / DeltaTime);
	}

	if (State.BhopGraceLeft > 0.f && MovementMode == MOVE_Walking && !bRootMotion)
	{
		// right after landing: no friction, no braking, so a quick re-jump keeps your speed
		Friction = 0.f;
		BrakingDeceleration = 0.f;
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
	Acceleration = Input;
}

// =====================================================================================
//  Slide
// =====================================================================================

bool UVectraMovementComponent::FindSlideSurface(FHitResult& OutHit) const
{
	if (!CharacterOwner || !UpdatedComponent)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + 25.f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraSlideSurface), false, CharacterOwner);

	const bool bHit = GetWorld()->LineTraceSingleByProfile(OutHit, Start, End, Capsule->GetCollisionProfileName(), Params);
	return bHit && OutHit.ImpactNormal.Z >= GetWalkableFloorZ();
}

bool UVectraMovementComponent::CanEnterSlide() const
{
	FHitResult Surface;
	return Velocity.SizeSquared2D() >= FMath::Square(State.bLandingSlide ? LandingSlideSpeed : SlideMinEntrySpeed) && FindSlideSurface(Surface);
}

void UVectraMovementComponent::EnterSlide()
{
	if (State.SlideBoostCooldownLeft <= 0.f)
	{
		Velocity += Velocity.GetSafeNormal2D() * SlideBoost;
		State.SlideBoostCooldownLeft = SlideBoostCooldown;
		State.SlideLockLeft = SlideCarryTime;
	}

	SetMovementMode(MOVE_Custom, static_cast<uint8>(EVectraMoveMode::Slide));
}

void UVectraMovementComponent::ExitSlide()
{
	SetMovementMode(MOVE_Walking);
}

void UVectraMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (CustomMovementMode == static_cast<uint8>(EVectraMoveMode::Slide))
	{
		PhysSlide(DeltaTime, Iterations);
		return;
	}

	Super::PhysCustom(DeltaTime, Iterations);
}

void UVectraMovementComponent::PhysSlide(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	FHitResult Surface;
	if (!FindSlideSurface(Surface))
	{
		// slid off a ledge
		SetMovementMode(MOVE_Falling);
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}

	if (!bWantsToCrouch || Velocity.SizeSquared2D() < FMath::Square(SlideExitSpeed))
	{
		ExitSlide();
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}

	const FVector Normal = Surface.ImpactNormal;

	// slopes: downhill speeds you up, uphill slows you down
	const FVector Gravity(0.f, 0.f, GetGravityZ());
	Velocity += FVector::VectorPlaneProject(Gravity, Normal) * SlideGravityScale * DeltaTime;

	// steering: only sideways relative to the slide direction
	const FVector SlideDir = Velocity.GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, SlideDir);
	const float SteerInput = FMath::Clamp(float(FVector::DotProduct(Acceleration, Side)) / FMath::Max(GetMaxAcceleration(), 1.f), -1.f, 1.f);
	Velocity += Side * SteerInput * SlideSteerAccel * DeltaTime;

	// constant friction
	const float Speed = Velocity.Size();
	if (Speed > KINDA_SMALL_NUMBER)
	{
		const float NewSpeed = FMath::Max(Speed - SlideFriction * DeltaTime, 0.f);
		Velocity *= NewSpeed / Speed;
	}

	Velocity = FVector::VectorPlaneProject(Velocity, Normal).GetClampedToMaxSize(SlideMaxSpeed);

	// move
	Iterations++;
	bJustTeleported = false;

	const FVector OldLocation = UpdatedComponent->GetComponentLocation();
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	const FVector Delta = Velocity * DeltaTime;

	FHitResult Hit(1.f);
	SafeMoveUpdatedComponent(Delta, Rotation, true, Hit);

	if (Hit.Time < 1.f)
	{
		HandleImpact(Hit, DeltaTime, Delta);
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}

	// Ground snapping is positional correction, not extra downhill momentum.
	const FVector SweptDelta = UpdatedComponent->GetComponentLocation() - OldLocation;
	// stay glued to the ground over small bumps and crests
	FHitResult After;
	if (FindSlideSurface(After))
	{
		const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const float Gap = After.Distance - HalfHeight;
		if (Gap > 1.f)
		{
			FHitResult SnapHit;
			SafeMoveUpdatedComponent(FVector(0.f, 0.f, -(Gap - 0.5f)), Rotation, true, SnapHit);
		}
	}
	else
	{
		SetMovementMode(MOVE_Falling);
	}

	if (!bJustTeleported)
	{
		Velocity = (SweptDelta / DeltaTime).GetClampedToMaxSize(SlideMaxSpeed);
	}
}

// =====================================================================================
//  Mantle
// =====================================================================================

bool UVectraMovementComponent::TryStartMantle()
{
	if (!CharacterOwner || !UpdatedComponent)
	{
		return false;
	}

	const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();

	// must be pushing toward the ledge
	if (FVector::DotProduct(Acceleration.GetSafeNormal2D(), Forward) < 0.5f)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FName Profile = Capsule->GetCollisionProfileName();
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float FeetZ = Location.Z - HalfHeight;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraMantle), false, CharacterOwner);
	UWorld* World = GetWorld();

	// 1) a steep wall right in front of us
	FHitResult WallHit;
	// A chest-height ray misses a low lip just as the player reaches the jump apex.
	const FVector Probe(Location.X, Location.Y, FeetZ + FMath::Min(HalfHeight, MantleMinHeight - 1.f));
	if (!World->LineTraceSingleByProfile(WallHit, Probe, Probe + Forward * (Radius + MantleReach), Profile, Params))
	{
		return false;
	}

	if (WallHit.bStartPenetrating || FMath::Abs(WallHit.ImpactNormal.Z) > 0.4f)
	{
		return false;
	}

	// 2) walkable top of the ledge, within reach
	const FVector Into = -WallHit.ImpactNormal.GetSafeNormal2D();
	const FVector Above = WallHit.ImpactPoint + Into * (Radius + 5.f);
	const FVector DownStart(Above.X, Above.Y, FeetZ + MantleMaxHeight + 5.f);
	const FVector DownEnd(Above.X, Above.Y, FeetZ + MantleMinHeight);

	FHitResult LedgeHit;
	if (!World->LineTraceSingleByProfile(LedgeHit, DownStart, DownEnd, Profile, Params) || LedgeHit.bStartPenetrating || !IsWalkable(LedgeHit))
	{
		return false;
	}

	// 3) room to stand on the ledge, and room to climb straight up first
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const FVector Target = LedgeHit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 2.f);
	const FVector UpPoint(Location.X, Location.Y, Target.Z);

	if (LedgeHit.ImpactPoint.Z > FeetZ + MantleMaxHeight ||
		World->SweepTestByProfile(Location, UpPoint, FQuat::Identity, Profile, Shape, Params) ||
		World->SweepTestByProfile(UpPoint, Target, FQuat::Identity, Profile, Shape, Params) ||
		World->OverlapBlockingTestByProfile(Target, FQuat::Identity, Profile, Shape, Params) ||
		World->OverlapBlockingTestByProfile(UpPoint, FQuat::Identity, Profile, Shape, Params))
	{
		return false;
	}

	// climb up
	TSharedPtr<FRootMotionSource_MoveToForce> Up = MakeShared<FRootMotionSource_MoveToForce>();
	// These sources are created inside the current predicted move. Start now on
	// both peers instead of deferring by a frame to the end-of-move timestamp.
	Up->StartTime = 0.f;
	Up->InstanceName = TEXT("VectraMantleUp");
	Up->AccumulateMode = ERootMotionAccumulateMode::Override;
	Up->Duration = MantleUpTime;
	Up->StartLocation = Location;
	Up->TargetLocation = UpPoint;
	Up->bRestrictSpeedToExpected = true;
	Up->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Up->FinishVelocityParams.SetVelocity = FVector::ZeroVector;

	Velocity = FVector::ZeroVector;
	MantleTarget = Target;
	MantlePhase = 1;
	SetMovementMode(MOVE_Flying);
	MantleRootMotionID = ApplyRootMotionSource(Up);

	return true;
}

void UVectraMovementComponent::TickMantle()
{
	const TSharedPtr<FRootMotionSource> Current = GetRootMotionSourceByID(MantleRootMotionID);
	const bool bPhaseDone = !Current.IsValid() || Current->Status.HasFlag(ERootMotionSourceStatusFlags::Finished);

	if (!bPhaseDone)
	{
		return;
	}

	if (Current.IsValid())
	{
		RemoveRootMotionSourceByID(MantleRootMotionID);
	}

	// A moving obstacle can still interrupt either phase after the initial checks.
	const FVector Here = UpdatedComponent->GetComponentLocation();
	if ((MantlePhase == 1 && Here.Z < MantleTarget.Z - 5.f) ||
		(MantlePhase == 2 && FVector::DistSquared(Here, MantleTarget) > FMath::Square(10.f)))
	{
		MantlePhase = 0;
		State.MantleCooldownLeft = 0.3f;
		SetMovementMode(MOVE_Falling);
		return;
	}

	if (MantlePhase == 1)
	{
		// step over onto the ledge
		const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();

		TSharedPtr<FRootMotionSource_MoveToForce> Over = MakeShared<FRootMotionSource_MoveToForce>();
		Over->StartTime = 0.f;
		Over->InstanceName = TEXT("VectraMantleOver");
		Over->AccumulateMode = ERootMotionAccumulateMode::Override;
		Over->Duration = MantleOverTime;
		Over->StartLocation = UpdatedComponent->GetComponentLocation();
		Over->TargetLocation = MantleTarget;
		Over->bRestrictSpeedToExpected = true;
		Over->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
		Over->FinishVelocityParams.SetVelocity = Forward * (RunSpeed * 0.6f);

		MantlePhase = 2;
		MantleRootMotionID = ApplyRootMotionSource(Over);
	}
	else
	{
		MantlePhase = 0;
		State.MantleCooldownLeft = 0.3f;
		SetMovementMode(MOVE_Walking);
	}
}
