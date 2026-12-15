// Vectra - Apex-style character movement (networked, client-predicted)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "VectraMovementComponent.generated.h"

class AVectraCharacter;

/** Custom movement modes used with MOVE_Custom */
UENUM(BlueprintType)
enum class EVectraMoveMode : uint8
{
	None  = 0 UMETA(Hidden),
	Slide = 1 UMETA(DisplayName = "Slide"),
};

/**
 *  Apex-style movement on top of the standard character movement component.
 *
 *  - Sprint (hold), only while moving forward
 *  - Slide: crouch while sprinting. Entry boost on a cooldown, low friction, speeds up down slopes
 *  - Timed slide-jumps carry momentum. Press jump again near a wall to rebound once per flight.
 *  - Air strafing: Source/Quake-style air acceleration, so turning while strafing carves speed
 *  - Bunny-hop grace: no ground friction for a moment after landing, so a well-timed jump keeps speed
 *  - Mantle: hold jump into a ledge while airborne to climb onto it
 *
 *  Sprint, held jump and a rebound press travel in saved move flags.
 *  The local simulation and the server each check the geometry.
 */
UCLASS()
class VECTRA_API UVectraMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

	// Initial state of a predicted move. Never accept timers or contact normals from a client.
	struct FTraversalState
	{
		float SlideBoostCooldownLeft = 0.f;
		float BhopGraceLeft = 0.f;
		float MantleCooldownLeft = 0.f;
		float SlideLockLeft = 0.f;
		bool bLandingSlide = false;
		float BounceWindow = 0.f;
		bool bBounced = false;
	};

	/** Saved move carrying Vectra's extra input state */
	class FSavedMove_Vectra : public FSavedMove_Character
	{
	public:
		typedef FSavedMove_Character Super;

		uint8 bSavedWantsToSprint : 1;
		uint8 bSavedJumpHeld : 1;
		uint8 bSavedBounce : 1;
		FTraversalState StartState;
		virtual void CombineWith(const FSavedMove_Character* OldMove, ACharacter* C, APlayerController* PC, const FVector& OldStartLocation) override;

		virtual void Clear() override;
		virtual uint8 GetCompressedFlags() const override;
		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
		virtual void PrepMoveFor(ACharacter* C) override;
	};

	class FNetworkPredictionData_Client_Vectra : public FNetworkPredictionData_Client_Character
	{
	public:
		typedef FNetworkPredictionData_Client_Character Super;

		FNetworkPredictionData_Client_Vectra(const UCharacterMovementComponent& ClientMovement);
		virtual FSavedMovePtr AllocateNewMove() override;
	};

public:

	UVectraMovementComponent();

	// ---------- Tunables ----------

	/** Normal running speed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Speeds", meta=(Units="cm/s"))
	float RunSpeed = 450.f;

	/** Sprint speed (only while moving mostly forward) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Speeds", meta=(Units="cm/s"))
	float SprintSpeed = 680.f;

	/** Crouch-walk speed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Speeds", meta=(Units="cm/s"))
	float CrouchSpeed = 240.f;

	/** Minimum ground speed needed to start a slide */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideMinEntrySpeed = 520.f;

	/** Slide ends when speed drops below this */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideExitSpeed = 300.f;

	/** Speed added when a slide starts (if the boost is off cooldown) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideBoost = 300.f;

	/** Seconds before another slide gets the entry boost */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="s"))
	float SlideBoostCooldown = 2.0f;

	/** Constant deceleration while sliding on flat ground */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideFriction = 380.f;

	/** How strongly slopes speed you up or slow you down while sliding (1 = full gravity) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide")
	float SlideGravityScale = 1.4f;

	/** Sideways steering acceleration while sliding */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideSteerAccel = 450.f;

	/** Extra horizontal speed when you jump out of a slide (0 = just keep your momentum) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideJumpBoost = 60.f;

	/** Hard cap on slide speed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Slide", meta=(Units="cm/s"))
	float SlideMaxSpeed = 1500.f;

	/** A fast boosted slide needs a short glide before full carry into the jump. */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Slide", meta=(ClampMin="0", ClampMax="0.4"))
	float SlideCarryTime = 0.24f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Slide", meta=(ClampMin="0"))
	float SlideCarrySpeed = 890.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Slide", meta=(ClampMin="0"))
	float LandingSlideSpeed = 320.f;

	/** Air acceleration (Quake "sv_airaccelerate" style) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Air")
	float AirAccelerate = 12.f;

	/** Max speed that can be added toward any one direction while airborne. Low = Apex/Source feel */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Air", meta=(Units="cm/s"))
	float AirStrafeSpeedCap = 75.f;

	/** Absolute cap on horizontal air speed so strafing can't snowball forever */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Air", meta=(Units="cm/s"))
	float MaxAirSpeed = 1200.f;

	/** Time after landing with no ground friction (bunny-hop window) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Air", meta=(Units="s"))
	float BhopGraceTime = 0.12f;

	/** Highest ledge (above your feet) you can mantle onto */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Mantle", meta=(Units="cm"))
	float MantleMaxHeight = 190.f;

	/** Lowest ledge (above your feet) that counts as a mantle rather than a step */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Mantle", meta=(Units="cm"))
	float MantleMinHeight = 50.f;

	/** How far ahead to look for a wall to mantle */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Mantle", meta=(Units="cm"))
	float MantleReach = 60.f;

	/** Duration of the climb-up and step-over phases */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Mantle", meta=(Units="s"))
	float MantleUpTime = 0.28f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vectra|Mantle", meta=(Units="s"))
	float MantleOverTime = 0.12f;

	/** Acceleration above run speed. Initial movement keeps its quick response. */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Speeds", meta=(ClampMin="1"))
	float SprintAcceleration = 1400.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Wall", meta=(ClampMin="0", ClampMax="35"))
	float WallReach = 18.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Wall", meta=(ClampMin="0", ClampMax="0.2"))
	float WallInputWindow = 0.09f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Wall", meta=(ClampMin="0"))
	float WallPushSpeed = 520.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Wall", meta=(ClampMin="0"))
	float WallRiseSpeed = 435.f;

	void PressJump();

	// ---------- Input state (set by the character, sent in saved moves) ----------

	bool bWantsToSprint = false;
	bool bJumpHeld = false;

	// ---------- Queries ----------

	UFUNCTION(BlueprintPure, Category="Vectra")
	bool IsSliding() const;

	UFUNCTION(BlueprintPure, Category="Vectra")
	bool IsSprinting() const;

	UFUNCTION(BlueprintPure, Category="Vectra")
	bool IsMantling() const { return MantlePhase != 0; }

	// ---------- UCharacterMovementComponent ----------

	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;
	virtual float GetMaxSpeed() const override;
	virtual float GetMaxBrakingDeceleration() const override;
	virtual bool IsMovingOnGround() const override;
	virtual bool CanCrouchInCurrentState() const override;
	virtual bool CanAttemptJump() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual FVector GetFallingLateralAcceleration(float DeltaTime) override;

protected:

	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations) override;

private:

	// slide
	bool CanEnterSlide() const;
	void EnterSlide();
	void ExitSlide();
	void PhysSlide(float DeltaTime, int32 Iterations);
	bool FindSlideSurface(FHitResult& OutHit) const;

	// mantle
	bool TryStartMantle();
	void TickMantle();

	bool TryWallBounce();
	bool bBouncePressed = false;
	FTraversalState State;

	/** 0 = not mantling, 1 = climbing up, 2 = stepping over the ledge */
	uint8 MantlePhase = 0;
	uint16 MantleRootMotionID = 0;
	FVector MantleTarget = FVector::ZeroVector;
};
