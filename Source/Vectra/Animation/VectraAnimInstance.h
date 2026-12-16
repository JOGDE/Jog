// Vectra - C++ base for the character anim Blueprints: movement, lean, sway and held-item values

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Inventory/VectraHeldItemTypes.h"
#include "VectraAnimInstance.generated.h"

/**
 *  Reparent the first-person arms and third-person body anim Blueprints to this class (Class Settings >
 *  Parent Class) and read these values in the AnimGraph. Everything is worked out in C++ each frame and
 *  smoothed, so the graph can plug them straight into blend spaces, Transform (Modify) Bone and Two Bone IK.
 *  It only reads gameplay state; it never changes movement.
 */
UCLASS()
class VECTRA_API UVectraAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	// ---------------------------------------------------------------- movement

	/** Ground speed (cm/s) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	float Speed = 0.f;

	/** Movement direction relative to where the body faces, -180..180 (0 forward, 90 right) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	float Direction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsMoving = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsSprinting = false;

	/** 0 walking .. 1 full sprint, eased in and out (blend the sprint pose with this, not the bool) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	float SprintAlpha = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsCrouched = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsSliding = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsMantling = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsInAir = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	bool bIsDowned = false;

	/** Vertical speed (cm/s), for jump / fall / land blends */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	float VerticalSpeed = 0.f;

	/** Look up / down, -90..90 */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Movement")
	float AimPitch = 0.f;

	// ---------------------------------------------------------------- feel

	/** Body lean in degrees (+ right), from turning and strafing at speed. Roll the spine / pelvis by it */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Feel")
	float LeanAngle = 0.f;

	/** Walk / sprint bob for the arms in component space (cm). Faster and bigger when sprinting */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Feel")
	FVector BobOffset = FVector::ZeroVector;

	/** Arms lag behind the view when you turn (degrees: Pitch, Yaw, Roll) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Feel")
	FRotator SwayRotation = FRotator::ZeroRotator;

	/** Seconds since landing (big right after a landing: drive a landing dip with it) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Feel")
	float TimeSinceLanded = 10.f;

	/** How hard the last landing was, 0..1 */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Feel")
	float LandingStrength = 0.f;

	// ---------------------------------------------------------------- held item

	/** True when this is the first-person arms mesh */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	bool bIsFirstPerson = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	EVectraGripStyle GripStyle = EVectraGripStyle::None;

	/** Something non-gun is in the right hand */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	bool bHoldingItem = false;

	/** A gun is out */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	bool bHoldingGun = false;

	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	bool bTwoHandedGrip = false;

	/** 0..1: weight for a Two Bone IK on the left arm (eases in when a two-handed item comes out) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	float LeftHandIKAlpha = 0.f;

	/** Where the left hand goes on a two-handed item, in this mesh's component space */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	FTransform LeftHandIKTransform = FTransform::Identity;

	/** 0..1..0 during a tool swing / throw / eat (for an additive swing pose until real montages exist) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	float UseAlpha = 0.f;

	/** 0 ready .. 1 lowered, while a gun or item is being drawn or put away (drive the arms down with it) */
	UPROPERTY(BlueprintReadOnly, Category="Vectra|Held Item")
	float LoweredAlpha = 0.f;

	// ---------------------------------------------------------------- tuning

	/** Speed where SprintAlpha starts and reaches 1 */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float SprintBlendStartSpeed = 450.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float SprintBlendFullSpeed = 650.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float SprintBlendInterpSpeed = 6.f;

	/** Most lean, degrees */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float MaxLean = 12.f;

	/** Lean per degree/second of turning at full speed */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float LeanPerTurnRate = 0.04f;

	/** Lean per 100 cm/s of sideways speed */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float LeanPerStrafe = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float LeanInterpSpeed = 5.f;

	/** Bob size (cm) walking and sprinting, and steps per metre */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float WalkBobAmount = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float SprintBobAmount = 1.6f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float StepsPerMetre = 1.4f;

	/** Sway degrees per degree of view turn this frame, and the cap */
	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float SwayPerDegree = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float MaxSway = 5.f;

	UPROPERTY(EditDefaultsOnly, Category="Vectra|Tuning")
	float SwayInterpSpeed = 8.f;

private:

	float LastYaw = 0.f;
	FRotator LastView = FRotator::ZeroRotator;
	float BobPhase = 0.f;
	float BobWeight = 0.f;
	bool bWasInAir = false;
	float LastFallSpeed = 0.f;
	bool bHasLast = false;
};
