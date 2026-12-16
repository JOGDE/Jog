// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Cosmetics/VectraSkinTypes.h"
#include "ShooterPlayerController.generated.h"

class UInputMappingContext;
class AShooterCharacter;
class UShooterBulletCounterUI;

/**
 *  Simple PlayerController for a first person shooter game
 *  Manages input mappings
 *  Respawns the player pawn when it's destroyed
 */
UCLASS(abstract, config="Game")
class VECTRA_API AShooterPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input mapping contexts for this player */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Character class to respawn when the possessed pawn is destroyed */
	UPROPERTY(EditAnywhere, Category="Shooter|Respawn")
	TSubclassOf<AShooterCharacter> CharacterClass;

	/** Type of bullet counter UI widget to spawn */
	UPROPERTY(EditAnywhere, Category="Shooter|UI")
	TSubclassOf<UShooterBulletCounterUI> BulletCounterUIClass;

	/** Tag to grant the possessed pawn to flag it as the player */
	UPROPERTY(EditAnywhere, Category="Shooter|Player")
	FName PlayerPawnTag = FName("Player");

	/** Pointer to the bullet counter UI widget */
	UPROPERTY()
	TObjectPtr<UShooterBulletCounterUI> BulletCounterUI;

protected:

	/** Gameplay Initialization */
	virtual void BeginPlay() override;

	/** Initialize input bindings */
	virtual void SetupInputComponent() override;

	/** Pawn initialization (server) */
	virtual void OnPossess(APawn* InPawn) override;

	/** Pawn initialization (owning client) */
	virtual void AcknowledgePossession(APawn* InPawn) override;

	/** Hooks the HUD up to the pawn's delegates */
	void BindPawnHUD(APawn* InPawn);

	/** Called if the possessed pawn is destroyed */
	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedActor);

	/** Called when the bullet count on the possessed pawn is updated */
	UFUNCTION()
	void OnBulletCountUpdated(int32 MagazineSize, int32 Bullets);

	/** Called when the possessed pawn is damaged */
	UFUNCTION()
	void OnPawnDamaged(float LifePercent);

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	/** Server: sleeping bag / beacon picked on the death screen (0 = random beach) */
	int32 PendingRespawnBagId = 0;

	/** Server: the skins this player wears (sent by their client from the local profile) */
	TArray<FVectraEquippedSkin> EquippedSkins;

	/** Client -> server: my skins, once when I join (the shop is only in the main menu) */
	UFUNCTION(Server, Reliable)
	void ServerSetEquippedSkins(const TArray<FVectraEquippedSkin>& Skins);

	/** Server: dresses the body we control in our skins */
	void ApplySkinsToPawn(APawn* InPawn);

public:

	/** Server: the player is leaving; their body is saved so they wake up there when they come back */
	virtual void PawnLeavingGame() override;

	/** Server: where the next respawn happens (0 = random beach) */
	void SetPendingRespawnBag(int32 BagId) { PendingRespawnBagId = BagId; }

	/** Server -> this player: a sound happened close enough to hear (VectraSound::Broadcast). Volume/pitch/range packed in bytes */
	UFUNCTION(Client, Unreliable)
	void ClientHearSound(FName Cue, FVector_NetQuantize Location, uint8 VolumeQ, uint8 PitchQ, uint8 RangeQ);
};
