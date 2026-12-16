// Copyright Epic Games, Inc. All Rights Reserved.
// Vectra: Apex-style movement input, crouch camera and speed FOV added on top of the template.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "VectraCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UVectraMovementComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  First person character with Apex-style movement (see UVectraMovementComponent)
 */
UCLASS(abstract)
class AVectraCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

	/** Sprint (hold). Created in code if left empty: Left Shift */
	UPROPERTY(EditAnywhere, Category ="Input|Vectra")
	UInputAction* VectraSprintAction;

	/** Crouch / slide (hold). Created in code if left empty: Left Ctrl and C */
	UPROPERTY(EditAnywhere, Category ="Input|Vectra")
	UInputAction* VectraCrouchAction;

	/** Mapping context for the movement actions above, built in code */
	UPROPERTY(Transient)
	UInputMappingContext* VectraMovementContext;

	/** How far the view drops when crouching or sliding */
	UPROPERTY(EditAnywhere, Category="Camera|Vectra", meta=(Units="cm"))
	float CrouchViewDrop = 45.f;

	/** How fast the view moves to its crouch / stand height */
	UPROPERTY(EditAnywhere, Category="Camera|Vectra")
	float CrouchViewInterpSpeed = 14.f;

	/** Extra field of view at high speed */
	UPROPERTY(EditAnywhere, Category="Camera|Vectra", meta=(Units="Degrees"))
	float SpeedFOVBoost = 8.f;

	/** Speed where the FOV boost starts and where it is at full strength */
	UPROPERTY(EditAnywhere, Category="Camera|Vectra", meta=(Units="cm/s"))
	float SpeedFOVStart = 500.f;

	UPROPERTY(EditAnywhere, Category="Camera|Vectra", meta=(Units="cm/s"))
	float SpeedFOVFull = 1000.f;

public:
	AVectraCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	/** Allow jumping while crouched (slide-jump, crouch-jump) */
	virtual bool CanJumpInternal_Implementation() const override;

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoCrouchStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoCrouchEnd();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

private:

	/** Builds the sprint / crouch actions and their key mappings if the Blueprint didn't supply them */
	void EnsureVectraInput();

	float CurrentViewDrop = 0.f;
	FVector FirstPersonMeshBaseLocation = FVector::ZeroVector;
	float BaseFieldOfView = 90.f;

public:

	/** Set by gameplay code each frame on the local player: field of view is divided by this (1 = normal, 3 = a 3x scope) */
	float CameraZoom = 1.f;

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns the Vectra movement component */
	UFUNCTION(BlueprintPure, Category="Movement")
	UVectraMovementComponent* GetVectraMovement() const;
};
