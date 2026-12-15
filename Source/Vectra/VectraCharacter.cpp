// Copyright Epic Games, Inc. All Rights Reserved.
// Vectra: Apex-style movement input, crouch camera and speed FOV added on top of the template.

#include "VectraCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputActionValue.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Movement/VectraMovementComponent.h"
#include "Vectra.h"

AVectraCharacter::AVectraCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UVectraMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// movement tuning lives in UVectraMovementComponent
}

UVectraMovementComponent* AVectraCharacter::GetVectraMovement() const
{
	return Cast<UVectraMovementComponent>(GetCharacterMovement());
}

void AVectraCharacter::BeginPlay()
{
	Super::BeginPlay();

	FirstPersonMeshBaseLocation = FirstPersonMesh->GetRelativeLocation();
	BaseFieldOfView = FirstPersonCameraComponent->FieldOfView;
}

void AVectraCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// camera feel only matters on the screen of the player controlling this character
	if (!IsLocallyControlled())
	{
		return;
	}

	// smooth view drop for crouch and slide (the engine moves the capsule but keeps the mesh in place)
	const float TargetDrop = bIsCrouched ? CrouchViewDrop : 0.f;
	CurrentViewDrop = FMath::Lerp(CurrentViewDrop, TargetDrop, 1.f - FMath::Exp(-FMath::Max(0.f, CrouchViewInterpSpeed) * DeltaSeconds));
	FirstPersonMesh->SetRelativeLocation(FirstPersonMeshBaseLocation - FVector(0.f, 0.f, CurrentViewDrop));

	// a little extra FOV when moving fast
	const float Speed = GetVelocity().Size2D();
	const float Alpha = FMath::Clamp((Speed - SpeedFOVStart) / FMath::Max(SpeedFOVFull - SpeedFOVStart, 1.f), 0.f, 1.f);
	const float TargetFOV = BaseFieldOfView + SpeedFOVBoost * FMath::SmoothStep(0.f, 1.f, Alpha);
	FirstPersonCameraComponent->SetFieldOfView(FMath::Lerp(FirstPersonCameraComponent->FieldOfView, TargetFOV, 1.f - FMath::Exp(-6.f * DeltaSeconds)));
}

bool AVectraCharacter::CanJumpInternal_Implementation() const
{
	// the base class refuses to jump while crouched; Apex lets you slide-jump and crouch-jump
	return JumpIsAllowedInternal();
}

void AVectraCharacter::EnsureVectraInput()
{
	if (!VectraSprintAction)
	{
		VectraSprintAction = NewObject<UInputAction>(this, TEXT("IA_Vectra_Sprint"));
		VectraSprintAction->ValueType = EInputActionValueType::Boolean;
	}

	if (!VectraCrouchAction)
	{
		VectraCrouchAction = NewObject<UInputAction>(this, TEXT("IA_Vectra_Crouch"));
		VectraCrouchAction->ValueType = EInputActionValueType::Boolean;
	}

	if (!VectraMovementContext)
	{
		VectraMovementContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Vectra_Movement"));
		VectraMovementContext->MapKey(VectraSprintAction, EKeys::LeftShift);
		VectraMovementContext->MapKey(VectraSprintAction, EKeys::Gamepad_LeftThumbstick);
		VectraMovementContext->MapKey(VectraCrouchAction, EKeys::LeftControl);
		VectraMovementContext->MapKey(VectraCrouchAction, EKeys::C);
		VectraMovementContext->MapKey(VectraCrouchAction, EKeys::Gamepad_RightThumbstick);
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (!Subsystem->HasMappingContext(VectraMovementContext))
			{
				Subsystem->AddMappingContext(VectraMovementContext, 1);
			}
		}
	}
}

void AVectraCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	EnsureVectraInput();

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AVectraCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AVectraCharacter::DoJumpEnd);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Canceled, this, &AVectraCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AVectraCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AVectraCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AVectraCharacter::LookInput);

		// Sprint and crouch / slide (hold)
		EnhancedInputComponent->BindAction(VectraSprintAction, ETriggerEvent::Started, this, &AVectraCharacter::DoSprintStart);
		EnhancedInputComponent->BindAction(VectraSprintAction, ETriggerEvent::Completed, this, &AVectraCharacter::DoSprintEnd);
		EnhancedInputComponent->BindAction(VectraSprintAction, ETriggerEvent::Canceled, this, &AVectraCharacter::DoSprintEnd);
		EnhancedInputComponent->BindAction(VectraCrouchAction, ETriggerEvent::Started, this, &AVectraCharacter::DoCrouchStart);
		EnhancedInputComponent->BindAction(VectraCrouchAction, ETriggerEvent::Completed, this, &AVectraCharacter::DoCrouchEnd);
		EnhancedInputComponent->BindAction(VectraCrouchAction, ETriggerEvent::Canceled, this, &AVectraCharacter::DoCrouchEnd);
	}
	else
	{
		UE_LOG(LogVectra, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AVectraCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AVectraCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AVectraCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AVectraCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AVectraCharacter::DoJumpStart()
{
	if (UVectraMovementComponent* Move = GetVectraMovement())
	{
		Move->PressJump();
	}

	// pass Jump to the character
	Jump();
}

void AVectraCharacter::DoJumpEnd()
{
	if (UVectraMovementComponent* Move = GetVectraMovement())
	{
		Move->bJumpHeld = false;
	}

	// pass StopJumping to the character
	StopJumping();
}

void AVectraCharacter::DoSprintStart()
{
	if (UVectraMovementComponent* Move = GetVectraMovement())
	{
		Move->bWantsToSprint = true;
	}
}

void AVectraCharacter::DoSprintEnd()
{
	if (UVectraMovementComponent* Move = GetVectraMovement())
	{
		Move->bWantsToSprint = false;
	}
}

void AVectraCharacter::DoCrouchStart()
{
	Crouch();
}

void AVectraCharacter::DoCrouchEnd()
{
	UnCrouch();
}
