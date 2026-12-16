// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Shooter/ShooterPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"
#include "ShooterCharacter.h"
#include "ShooterBulletCounterUI.h"
#include "Crafting/VectraSleepingBag.h"
#include "World/VectraSaveSubsystem.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Vectra.h"
#include "Cosmetics/VectraCosmeticsComponent.h"
#include "Menu/VectraProfileSubsystem.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Audio/VectraSound.h"

void AShooterPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController())
	{
		// tell the server which skins we wear (from the profile saved on this PC)
		if (const UVectraProfileSubsystem* Profile = UVectraProfileSubsystem::Get(this))
		{
			ServerSetEquippedSkins(Profile->GetEquippedList());
		}

		if (ShouldUseTouchControls())
		{
			// spawn the mobile controls widget
			MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

			if (MobileControlsWidget)
			{
				// add the controls to the player screen
				MobileControlsWidget->AddToPlayerScreen(0);

			} else {

				UE_LOG(LogVectra, Error, TEXT("Could not spawn mobile controls widget."));

			}
		}

		// create the bullet counter widget and add it to the screen
		BulletCounterUI = CreateWidget<UShooterBulletCounterUI>(this, BulletCounterUIClass);

		if (BulletCounterUI)
		{
			BulletCounterUI->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogVectra, Error, TEXT("Could not spawn bullet counter widget."));

		}
		
	}
}

void AShooterPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// add the input mapping contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

void AShooterPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// subscribe to the pawn's OnDestroyed delegate
	InPawn->OnDestroyed.AddUniqueDynamic(this, &AShooterPlayerController::OnPawnDestroyed);

	// is this a shooter character?
	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(InPawn))
	{
		// add the player tag
		ShooterCharacter->Tags.AddUnique(PlayerPawnTag);
	}

	ApplySkinsToPawn(InPawn);

	BindPawnHUD(InPawn);
}

void AShooterPlayerController::ServerSetEquippedSkins_Implementation(const TArray<FVectraEquippedSkin>& Skins)
{
	// one entry per character at most; anything else is junk
	if (Skins.Num() > 16)
	{
		return;
	}
	EquippedSkins = Skins;
	ApplySkinsToPawn(GetPawn());
}

void AShooterPlayerController::ApplySkinsToPawn(APawn* InPawn)
{
	if (!HasAuthority() || !InPawn)
	{
		return;
	}
	if (UVectraCosmeticsComponent* Cosmetics = InPawn->FindComponentByClass<UVectraCosmeticsComponent>())
	{
		Cosmetics->SetEquippedSkins(EquippedSkins);
	}
}

void AShooterPlayerController::AcknowledgePossession(APawn* InPawn)
{
	Super::AcknowledgePossession(InPawn);

	BindPawnHUD(InPawn);
}

void AShooterPlayerController::BindPawnHUD(APawn* InPawn)
{
	// only the player looking at this screen has a HUD
	if (!IsLocalController())
	{
		return;
	}

	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(InPawn))
	{
		// add the player tag
		ShooterCharacter->Tags.AddUnique(PlayerPawnTag);

		// subscribe to the pawn's delegates
		ShooterCharacter->OnBulletCountUpdated.AddUniqueDynamic(this, &AShooterPlayerController::OnBulletCountUpdated);
		ShooterCharacter->OnDamaged.AddUniqueDynamic(this, &AShooterPlayerController::OnPawnDamaged);

		// force update the life bar
		ShooterCharacter->OnDamaged.Broadcast(1.0f);
	}
}

void AShooterPlayerController::OnPawnDestroyed(AActor* DestroyedActor)
{
	// reset the bullet counter HUD
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_UpdateBulletCounter(0, 0);
	}

	// leaving the game or travelling to the next wipe: no new body
	if (!HasAuthority() || IsActorBeingDestroyed() || !GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// a sleeping bag / beacon picked on the death screen
	const int32 BagId = PendingRespawnBagId;
	PendingRespawnBagId = 0;
	if (BagId != 0)
	{
		AVectraSleepingBag* Bag = AVectraSleepingBag::FindById(GetWorld(), BagId);
		const FString PlayerId = UVectraBuildingSubsystem::GetPlayerIdFromState(PlayerState);
		if (Bag && Bag->CanRespawn(PlayerId))
		{
			const FTransform SpawnTransform = Bag->GetSpawnTransform();
			if (AShooterCharacter* RespawnedCharacter = GetWorld()->SpawnActor<AShooterCharacter>(CharacterClass, SpawnTransform, SpawnParams))
			{
				Bag->MarkUsed();
				Possess(RespawnedCharacter);
				return;
			}
		}
	}

	// find the player start (the beach)
	TArray<AActor*> ActorList;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), APlayerStart::StaticClass(), ActorList);

	if (ActorList.Num() > 0)
	{
		// select a random player start
		AActor* RandomPlayerStart = ActorList[FMath::RandRange(0, ActorList.Num() - 1)];

		// spawn a character at the player start
		const FTransform SpawnTransform = RandomPlayerStart->GetActorTransform();

		if (AShooterCharacter* RespawnedCharacter = GetWorld()->SpawnActor<AShooterCharacter>(CharacterClass, SpawnTransform, SpawnParams))
		{
			// possess the character
			Possess(RespawnedCharacter);
		}
	}
}

void AShooterPlayerController::OnBulletCountUpdated(int32 MagazineSize, int32 Bullets)
{
	// update the UI
	if (BulletCounterUI)
	{
		BulletCounterUI->BP_UpdateBulletCounter(MagazineSize, Bullets);
	}
}

void AShooterPlayerController::OnPawnDamaged(float LifePercent)
{
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_Damaged(LifePercent);
	}
}

bool AShooterPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AShooterPlayerController::PawnLeavingGame()
{
	UWorld* World = GetWorld();
	AShooterCharacter* LeavingCharacter = Cast<AShooterCharacter>(GetPawn());
	if (LeavingCharacter && World)
	{
		if (UVectraSaveSubsystem* Save = World->GetSubsystem<UVectraSaveSubsystem>())
		{
			Save->CapturePlayer(LeavingCharacter);
		}

		// Rust-style: logging off alive leaves your body asleep where you stood
		// (not when the whole world is going away: server shutdown, wipe, end of PIE)
		if (HasAuthority() && !World->bIsTearingDown && !LeavingCharacter->IsDead() && !LeavingCharacter->IsActorBeingDestroyed())
		{
			const FString LeavingId = UVectraBuildingSubsystem::GetPlayerIdFromState(PlayerState);
			const FString LeavingName = PlayerState ? PlayerState->GetPlayerName() : FString();
			if (!LeavingId.IsEmpty())
			{
				LeavingCharacter->OnDestroyed.RemoveDynamic(this, &AShooterPlayerController::OnPawnDestroyed);
				UnPossess();
				LeavingCharacter->EnterSleep(LeavingId, LeavingName);
				return;
			}
		}
	}

	Super::PawnLeavingGame();
}

void AShooterPlayerController::ClientHearSound_Implementation(FName Cue, FVector_NetQuantize Location, uint8 VolumeQ, uint8 PitchQ, uint8 RangeQ)
{
	VectraSound::ReceiveFromServer(this, Cue, Location, VolumeQ, PitchQ, RangeQ);
}
