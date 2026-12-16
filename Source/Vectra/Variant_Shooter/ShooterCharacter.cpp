// Copyright Epic Games, Inc. All Rights Reserved.
// Vectra: multiplayer weapons/health and smooth patterned recoil.

#include "ShooterCharacter.h"
#include "Audio/VectraSound.h"
#include "Audio/VectraFootstepComponent.h"
#include "Combat/VectraCharge.h"
#include "Combat/VectraRaidTypes.h"
#include "Combat/VectraShieldTypes.h"
#include "Combat/VectraAttachmentTypes.h"
#include "Combat/VectraGunTricks.h"
#include "Defense/VectraAutoSentry.h"
#include "World/VectraEventManager.h"
#include "World/VectraCargoAirship.h"
#include "ShooterWeapon.h"
#include "Vectra.h"
#include "EnhancedInputComponent.h"
#include "Components/InputComponent.h"
#include "Components/PawnNoiseEmitterComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "ShooterGameMode.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SWeakWidget.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraInteractable.h"
#include "Inventory/VectraLootContainer.h"
#include "Inventory/VectraWorldItem.h"
#include "Building/VectraBuildComponent.h"
#include "Gathering/VectraGatherComponent.h"
#include "Crafting/VectraCraftingComponent.h"
#include "Survival/VectraSurvivalComponent.h"
#include "Crafting/VectraFurnace.h"
#include "Crafting/VectraStorageBox.h"
#include "UI/SVectraGameHUD.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerState.h"
#include "Combat/VectraAbilityComponent.h"
#include "Cosmetics/VectraCosmeticsComponent.h"
#include "Menu/VectraProfileSubsystem.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Combat/VectraReconDrone.h"
#include "Crafting/VectraArcShredder.h"
#include "Combat/VectraGunTypes.h"
#include "Combat/VectraHeroTypes.h"
#include "Building/VectraLock.h"
#include "Building/VectraBuildingPiece.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Crafting/VectraSleepingBag.h"
#include "Movement/VectraMovementComponent.h"
#include "World/VectraWorldState.h"
#include "World/VectraSaveSubsystem.h"
#include "ShooterPlayerController.h"
#include "ShooterProjectile.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

AShooterCharacter::AShooterCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// create the noise emitter component
	PawnNoiseEmitter = CreateDefaultSubobject<UPawnNoiseEmitterComponent>(TEXT("Pawn Noise Emitter"));

	// configure movement
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 600.0f, 0.0f);

	// inventory: 6 hotbar + 30 backpack
	Inventory = CreateDefaultSubobject<UVectraInventoryComponent>(TEXT("Inventory"));
	Inventory->NumSlots = 36;

	BuildComponent = CreateDefaultSubobject<UVectraBuildComponent>(TEXT("BuildComponent"));
	GatherComponent = CreateDefaultSubobject<UVectraGatherComponent>(TEXT("GatherComponent"));
	CraftingComponent = CreateDefaultSubobject<UVectraCraftingComponent>(TEXT("CraftingComponent"));
	SurvivalComponent = CreateDefaultSubobject<UVectraSurvivalComponent>(TEXT("SurvivalComponent"));
	AbilityComponent = CreateDefaultSubobject<UVectraAbilityComponent>(TEXT("AbilityComponent"));
	CosmeticsComponent = CreateDefaultSubobject<UVectraCosmeticsComponent>(TEXT("CosmeticsComponent"));
	FootstepComponent = CreateDefaultSubobject<UVectraFootstepComponent>(TEXT("FootstepComponent"));

	// head, chest, legs
	WearInventory = CreateDefaultSubobject<UVectraInventoryComponent>(TEXT("WearInventory"));
	WearInventory->NumSlots = 3;

	// 300 players: others hear about you within 400 m, at up to 30 updates a second
	SetNetCullDistanceSquared(FMath::Square(40000.f));
	SetNetUpdateFrequency(30.f);
	SetMinNetUpdateFrequency(10.f);
}

void AShooterCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AShooterCharacter, CurrentHP);
	DOREPLIFETIME(AShooterCharacter, CurrentWeapon);
	DOREPLIFETIME_CONDITION(AShooterCharacter, OwnedWeapons, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterCharacter, LootingContainer, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterCharacter, SelectedHotbarSlot, COND_OwnerOnly);
	DOREPLIFETIME(AShooterCharacter, bDowned);
	DOREPLIFETIME(AShooterCharacter, DownedHealth);
	DOREPLIFETIME(AShooterCharacter, ReviveProgress);
	DOREPLIFETIME(AShooterCharacter, FinishProgress);
	DOREPLIFETIME(AShooterCharacter, ReviveKind);
	DOREPLIFETIME(AShooterCharacter, bBeingFinished);
	DOREPLIFETIME(AShooterCharacter, BleedOutSeconds);
	DOREPLIFETIME(AShooterCharacter, HelpTarget);
	DOREPLIFETIME(AShooterCharacter, bHelpIsFinish);
	DOREPLIFETIME_CONDITION(AShooterCharacter, RespawnOptions, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterCharacter, PendingInviteFrom, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterCharacter, TeamPings, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterCharacter, TeammateSpots, COND_OwnerOnly);
	DOREPLIFETIME(AShooterCharacter, bSleeping);
	DOREPLIFETIME(AShooterCharacter, SleeperName);
}

void AShooterCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// start at full HP everywhere. This runs before replicated values arrive on clients,
	// so the server's value (e.g. a late joiner seeing someone already hurt) still wins
	CurrentHP = MaxHP;
}

void AShooterCharacter::BeginPlay()
{
	Super::BeginPlay();

	// update the HUD
	OnDamaged.Broadcast(1.0f);

	// guns follow the inventory: moving one out of your inventory takes it out of your hands
	if (HasAuthority() && Inventory)
	{
		Inventory->OnInventoryChanged.AddUObject(this, &AShooterCharacter::RefreshEquippedWeapon);
	}
}

void AShooterCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the respawn timer
	GetWorld()->GetTimerManager().ClearTimer(RespawnTimer);

	// leaving or respawning: a drone we were flying goes too
	if (HasAuthority())
	{
		if (AVectraReconDrone* Drone = PilotedDrone.Get())
		{
			Drone->EndDrone();
		}
	}

	// give the mouse back and remove our HUD
	if (bInventoryOpen)
	{
		SetInventoryOpen(false);
	}

	DestroyGameHUD();
}

void AShooterCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && bDowned)
	{
		TickDowned(DeltaSeconds);
	}

	// server: close the container if we walked away, died, or it's gone
	if (HasAuthority() && LootingContainer)
	{
		if (!IsValid(LootingContainer) || IsDead() ||
			FVector::DistSquared(LootingContainer->GetActorLocation(), GetActorLocation()) > FMath::Square(MaxLootDistance))
		{
			StopLooting();
		}
	}

	// local player: HUD and "what am I looking at"
	if (IsLocallyControlled() && IsPlayerControlled())
	{
		if (!GameHUD.IsValid())
		{
			CreateGameHUD();
		}

		TickAimZoom();

		// first person arms animation for the current weapon
		if (CurrentWeapon && GetFirstPersonMesh()->GetAnimClass() != CurrentWeapon->GetFirstPersonAnimInstanceClass())
		{
			GetFirstPersonMesh()->SetAnimInstanceClass(CurrentWeapon->GetFirstPersonAnimInstanceClass());
		}

		// let go of E automatically when the one we're holding on got up, died or is out of reach
		if (AShooterCharacter* Held = LocalHoldTarget.Get())
		{
			const bool bStillValid = !IsDead() && Held->IsDowned() && !Held->IsDead() &&
				(Held == this || (!IsDowned() && FVector::DistSquared(Held->GetActorLocation(), GetActorLocation()) < FMath::Square(300.0f)));
			if (!bStillValid)
			{
				DoInteractReleased();
			}
		}

		InteractTraceCooldown -= DeltaSeconds;
		if (InteractTraceCooldown <= 0.0f)
		{
			InteractTraceCooldown = 0.1f;
			UpdateInteractFocus();
		}

		// the keypad closes when you walk away from its door or box
		if (LockPanelTarget.IsValid() && FVector::DistSquared(LockPanelTarget->GetActorLocation(), GetActorLocation()) > FMath::Square(450.f))
		{
			CloseLockPanel();
		}
		else if (!LockPanelTarget.IsValid() && bLockPanelSetMode)
		{
			CloseLockPanel();
		}

		// the drone is gone (shot down, out of range of the network): back to the body
		if (bPilotingDrone && !PilotedDrone.IsValid())
		{
			SetPilotedDrone(nullptr);
		}

		// old scan markers fade out
		const double Now = GetWorld()->GetTimeSeconds();
		Markers.RemoveAll([Now](const FVectraMarker& M) { return M.Expires < Now; });

		RefreshMouseMode();
	}

	// apply recoil smoothly over a few frames instead of snapping the view
	if (!PendingRecoil.IsNearlyZero(0.0001f))
	{
		const float Alpha = FMath::Min(1.0f, DeltaSeconds * RecoilApplySpeed);
		const FVector2D Step = PendingRecoil * Alpha;
		PendingRecoil -= Step;

		if (AController* PawnController = GetController())
		{
			FRotator Rotation = PawnController->GetControlRotation();
			Rotation.Pitch += Step.Y;
			Rotation.Yaw += Step.X;
			PawnController->SetControlRotation(Rotation);
		}
	}
}

void AShooterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// base class handles move, aim and jump inputs
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Firing
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &AShooterCharacter::DoStartFiring);
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &AShooterCharacter::DoStopFiring);

		// Switch weapon
		EnhancedInputComponent->BindAction(SwitchWeaponAction, ETriggerEvent::Triggered, this, &AShooterCharacter::DoSwitchWeapon);

		// Looting
		EnsureInventoryInput();
		EnhancedInputComponent->BindAction(VectraInteractAction, ETriggerEvent::Started, this, &AShooterCharacter::DoInteract);
		EnhancedInputComponent->BindAction(VectraInteractAction, ETriggerEvent::Completed, this, &AShooterCharacter::DoInteractReleased);
		EnhancedInputComponent->BindAction(VectraInventoryAction, ETriggerEvent::Started, this, &AShooterCharacter::DoToggleInventory);

		for (int32 i = 0; i < VectraHotbarActions.Num(); ++i)
		{
			EnhancedInputComponent->BindAction(VectraHotbarActions[i], ETriggerEvent::Started, this, &AShooterCharacter::DoSelectHotbar, i);
		}

		// Building
		EnhancedInputComponent->BindAction(VectraBuildCycleAction, ETriggerEvent::Started, this, &AShooterCharacter::DoBuildCycle);
		EnhancedInputComponent->BindAction(VectraBuildCycleAction, ETriggerEvent::Completed, this, &AShooterCharacter::DoAimReleased);
		EnhancedInputComponent->BindAction(VectraBuildRotateAction, ETriggerEvent::Started, this, &AShooterCharacter::DoBuildRotate);

		// Characters, locks and teams
		EnhancedInputComponent->BindAction(VectraTacticalAction, ETriggerEvent::Started, this, &AShooterCharacter::DoTactical);
		EnhancedInputComponent->BindAction(VectraUltimateAction, ETriggerEvent::Started, this, &AShooterCharacter::DoUltimate);
		EnhancedInputComponent->BindAction(VectraHeroSelectAction, ETriggerEvent::Started, this, &AShooterCharacter::DoHeroSelect);
		EnhancedInputComponent->BindAction(VectraLockMenuAction, ETriggerEvent::Started, this, &AShooterCharacter::DoLockMenu);
		EnhancedInputComponent->BindAction(VectraTeamInviteAction, ETriggerEvent::Started, this, &AShooterCharacter::DoTeamInvite);
		EnhancedInputComponent->BindAction(VectraMapAction, ETriggerEvent::Started, this, &AShooterCharacter::DoMap);
		EnhancedInputComponent->BindAction(VectraPauseAction, ETriggerEvent::Started, this, &AShooterCharacter::DoPauseMenu);
	}

}

float AShooterCharacter::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// damage is decided by the server only
	if (!HasAuthority())
	{
		return 0.0f;
	}

	// ignore if already dead
	if (CurrentHP <= 0.0f)
	{
		return 0.0f;
	}

	// armor, headshots and character passives
	LastHitRegion = 1;
	Damage = ModifyIncomingDamage(Damage, DamageEvent, DamageCauser);
	const float ShieldBefore = WearInventory ? VectraShields::GetShield(WearInventory) : 0.0f;
	LastDamageTime = GetWorld()->GetTimeSeconds();

	// the gun's trick (burn, arc, pierce, HUD scramble, harpoon pull)
	if (const AShooterProjectile* Bullet = Cast<AShooterProjectile>(DamageCauser))
	{
		// the line from the shooter through us (for the Rail-Spike pierce). The point event's ShotDirection
		// is the flipped surface normal of the capsule, which points down when the bolt hits high, and the
		// bolt has already stopped, so neither carries the real flight direction
		FVector ShotDirection = FVector::ZeroVector;
		if (const APawn* ShooterPawn = EventInstigator ? EventInstigator->GetPawn() : nullptr)
		{
			ShotDirection = GetActorLocation() - ShooterPawn->GetActorLocation();
		}
		if (ShotDirection.IsNearlyZero() && DamageEvent.IsOfType(FPointDamageEvent::ClassID))
		{
			ShotDirection = static_cast<const FPointDamageEvent&>(DamageEvent).ShotDirection;
		}
		VectraGunTricks::OnPlayerHit(this, Bullet->GetSourceGun(), Damage, EventInstigator, DamageCauser, ShotDirection);
	}

	// already down: hits drain the bleed-out pool (100-HP scale)
	if (bDowned)
	{
		DownedHealth -= Damage * 100.0f / MaxHP;
		const bool bFinished = DownedHealth <= 0.0f;
		PlayHitSounds(Damage, 0.0f, EventInstigator, DamageCauser, false, bFinished);
		if (bFinished)
		{
			UE_LOG(LogVectra, Log, TEXT("Downed: %s killed while down"), *GetName());
			CurrentHP = 0.0f;
			Die();
		}
		return Damage;
	}

	// the shield on your chest piece soaks it up first; only the overflow reaches health
	if (WearInventory && MaxHP > 0.0f)
	{
		const float HPScale = MaxHP / 100.0f;
		Damage = VectraShields::AbsorbDamage(WearInventory, Damage / HPScale) * HPScale;
		if (Damage <= 0.0f)
		{
			PlayHitSounds(0.0f, ShieldBefore, EventInstigator, DamageCauser, false, false);
			return 0.0f;
		}
	}

	// Reduce HP
	CurrentHP -= Damage;

	// Have we depleted HP? Players on a team go down first, everyone else dies
	if (CurrentHP <= 0.0f)
	{
		const bool bDown = ShouldGoDowned();
		PlayHitSounds(Damage, ShieldBefore, EventInstigator, DamageCauser, bDown, !bDown);
		if (bDown)
		{
			EnterDowned();
		}
		else
		{
			Die();
		}
	}
	else
	{
		PlayHitSounds(Damage, ShieldBefore, EventInstigator, DamageCauser, false, false);
	}

	// update the HUD (clients do this in OnRep_CurrentHP)
	OnDamaged.Broadcast(FMath::Max(0.0f, CurrentHP / MaxHP));

	return Damage;
}

void AShooterCharacter::OnRep_CurrentHP()
{
	OnDamaged.Broadcast(FMath::Max(0.0f, CurrentHP / MaxHP));

	if (CurrentHP <= 0.0f && !bDeathHandled)
	{
		bDeathHandled = true;

		if (bInventoryOpen)
		{
			SetInventoryOpen(false);
		}
		bHeroSelectOpen = false;
		bMapOpen = false;
		TechTreeLevel = 0;
		CloseLockPanel();
		bRespawnRequested = false;

		OnBulletCountUpdated.Broadcast(0, 0);
		BP_OnDeath();
	}
}

void AShooterCharacter::DoAim(float Yaw, float Pitch)
{
	// only route inputs if the character is not dead
	if (!IsDead())
	{
		// mouse sensitivity from the main menu's settings (look input is local only)
		const UVectraProfileSubsystem* Profile = IsLocallyControlled() ? UVectraProfileSubsystem::Get(this) : nullptr;
		const float Sensitivity = Profile ? Profile->GetMouseSensitivity() : 1.f;
		Super::DoAim(Yaw * Sensitivity, Pitch * Sensitivity);
	}
}

void AShooterCharacter::DoMove(float Right, float Forward)
{
	// flying the drone: WASD moves it, the body stays put
	if (bPilotingDrone)
	{
		if (AVectraReconDrone* Drone = PilotedDrone.Get())
		{
			Drone->AddMoveInput(Right, Forward);
		}
		return;
	}

	// holding E on a downed player (or picking yourself up): stand still, like Apex
	if (IsHoldingRevive())
	{
		return;
	}

	// only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoMove(Right, Forward);
	}
}

void AShooterCharacter::DoJumpStart()
{
	if (bPilotingDrone)
	{
		if (AVectraReconDrone* Drone = PilotedDrone.Get())
		{
			Drone->SetAscending(true);
		}
		return;
	}

	// only route inputs if the character is not dead (and not kneeling over someone)
	if (!IsDead() && !IsHoldingRevive())
	{
		Super::DoJumpStart();
	}
}

void AShooterCharacter::DoJumpEnd()
{
	if (bPilotingDrone)
	{
		if (AVectraReconDrone* Drone = PilotedDrone.Get())
		{
			Drone->SetAscending(false);
		}
		return;
	}

	// only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoJumpEnd();
	}
}

void AShooterCharacter::DoStartFiring()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || IsDowned() || IsAnyWindowOpen() || IsHoldingRevive())
	{
		return;
	}

	// holding a key lock or code lock: put it on the door / box you're looking at
	if (TryAttachHeldLock())
	{
		return;
	}

	// building plan / hammer use the click instead of a gun
	if (BuildComponent && BuildComponent->HandlePrimary())
	{
		return;
	}

	// bandages, syringes, food and water
	if (SurvivalComponent && SurvivalComponent->HandlePrimary())
	{
		return;
	}

	// breach and shaped charges: stick it where we're looking
	if (AVectraCharge::HandlePrimary(this))
	{
		return;
	}

	// thrown explosives and the rocket launcher
	if (VectraRaid::HandlePrimary(this))
	{
		return;
	}

	// rock / hatchet / pickaxe: hold to keep swinging
	if (GatherComponent && GatherComponent->HandlePrimaryPressed())
	{
		return;
	}

	if (!CurrentWeapon)
	{
		return;
	}

	// run the fire loop here for instant recoil and animation...
	CurrentWeapon->StartFiring();

	// ...and on the server, which spawns the real bullets
	if (!HasAuthority())
	{
		ServerStartFiring();
	}
}

void AShooterCharacter::DoStopFiring()
{
	if (GatherComponent)
	{
		GatherComponent->HandlePrimaryReleased();
	}

	if (!CurrentWeapon)
	{
		return;
	}

	CurrentWeapon->StopFiring();

	if (!HasAuthority())
	{
		ServerStopFiring();
	}
}

void AShooterCharacter::ServerStartFiring_Implementation()
{
	if (CurrentWeapon && !IsDead())
	{
		CurrentWeapon->StartFiring();
	}
}

void AShooterCharacter::ServerStopFiring_Implementation()
{
	if (CurrentWeapon)
	{
		CurrentWeapon->StopFiring();
	}
}

void AShooterCharacter::DoSwitchWeapon()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || !Inventory)
	{
		return;
	}

	// jump to the next hotbar slot that holds a gun
	for (int32 Step = 1; Step <= 6; ++Step)
	{
		const int32 Slot = (FMath::Max(SelectedHotbarSlot, 0) + Step) % 6;
		if (VectraItems::IsWeapon(Inventory->GetSlot(Slot).ItemId))
		{
			if (Slot != SelectedHotbarSlot)
			{
				DoSelectHotbar(Slot);
			}
			return;
		}
	}
}

void AShooterCharacter::ServerSwitchWeapon_Implementation()
{
	if (!IsDead())
	{
		SwitchToNextWeapon();
	}
}

void AShooterCharacter::SwitchToNextWeapon()
{
	// ensure we have at least two weapons two switch between
	if (OwnedWeapons.Num() <= 1 || !CurrentWeapon)
	{
		return;
	}

	// deactivate the old weapon
	CurrentWeapon->DeactivateWeapon();

	// pick the next weapon, wrapping around
	const int32 WeaponIndex = (OwnedWeapons.Find(CurrentWeapon) + 1) % OwnedWeapons.Num();

	// set the new weapon as current
	CurrentWeapon = OwnedWeapons[WeaponIndex];

	// activate the new weapon
	CurrentWeapon->ActivateWeapon();
}

void AShooterCharacter::OnRep_CurrentWeapon()
{
	// clients: mirror what the server's ActivateWeapon / DeactivateWeapon did
	if (LastSeenWeapon.IsValid() && LastSeenWeapon.Get() != CurrentWeapon.Get())
	{
		LastSeenWeapon->StopFiring();
	}

	LastSeenWeapon = CurrentWeapon.Get();

	if (CurrentWeapon)
	{
		OnWeaponActivated(CurrentWeapon);
	}
	else
	{
		OnBulletCountUpdated.Broadcast(0, 0);
	}
}

void AShooterCharacter::AttachWeaponMeshes(AShooterWeapon* Weapon)
{
	const FAttachmentTransformRules AttachmentRule(EAttachmentRule::SnapToTarget, false);

	// attach the weapon actor
	Weapon->AttachToActor(this, AttachmentRule);

	// attach the weapon meshes
	Weapon->GetFirstPersonMesh()->AttachToComponent(GetFirstPersonMesh(), AttachmentRule, FirstPersonWeaponSocket);
	Weapon->GetThirdPersonMesh()->AttachToComponent(GetMesh(), AttachmentRule, ThirdPersonWeaponSocket);

}

void AShooterCharacter::PlayFiringMontage(UAnimMontage* Montage)
{
	// stub
}

void AShooterCharacter::AddWeaponRecoil(FVector2D Kick)
{
	// queued and applied over the next few frames in Tick
	PendingRecoil += Kick;
}

void AShooterCharacter::UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize)
{
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmo);
}

FVector AShooterCharacter::GetWeaponTargetLocation()
{
	// trace ahead from the camera along the aim rotation.
	// GetBaseAimRotation uses the controller's rotation, which is also correct on the server
	FHitResult OutHit;

	const FVector Start = GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + (GetBaseAimRotation().Vector() * MaxAimDistance);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, QueryParams);

	// return either the impact point or the trace end
	return OutHit.bBlockingHit ? OutHit.ImpactPoint : OutHit.TraceEnd;
}

void AShooterCharacter::AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass)
{
	// weapons are given out by the server only
	if (!HasAuthority())
	{
		return;
	}

	// guns that exist as items go into the inventory (hotbar first)
	const FName ItemId = VectraItems::FindItemForWeaponClass(WeaponClass);
	if (!ItemId.IsNone() && Inventory)
	{
		int32 Leftover = Inventory->AddItem(ItemId, 1, 0, 5);
		if (Leftover > 0)
		{
			Leftover = Inventory->AddItem(ItemId, 1);
		}

		// nothing in your hands yet: equip it
		if (Leftover <= 0 && !CurrentWeapon)
		{
			for (int32 Slot = 0; Slot < 6; ++Slot)
			{
				if (Inventory->GetSlot(Slot).ItemId == ItemId)
				{
					SelectHotbarSlot(Slot);
					break;
				}
			}
		}

		return;
	}

	// do we already own this weapon?
	AShooterWeapon* OwnedWeapon = FindWeaponOfType(WeaponClass);

	if (!OwnedWeapon)
	{
		// spawn the new weapon
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Instigator = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.TransformScaleMethod = ESpawnActorScaleMethod::MultiplyWithRoot;

		AShooterWeapon* AddedWeapon = GetWorld()->SpawnActor<AShooterWeapon>(WeaponClass, GetActorTransform(), SpawnParams);

		if (AddedWeapon)
		{
			// add the weapon to the owned list
			OwnedWeapons.Add(AddedWeapon);

			// if we have an existing weapon, deactivate it
			if (CurrentWeapon)
			{
				CurrentWeapon->DeactivateWeapon();
			}

			// switch to the new weapon
			CurrentWeapon = AddedWeapon;
			CurrentWeapon->ActivateWeapon();
		}
	}
}

void AShooterCharacter::OnWeaponActivated(AShooterWeapon* Weapon)
{
	// update the bullet counter
	OnBulletCountUpdated.Broadcast(Weapon->GetMagazineSize(), Weapon->GetBulletCount());

	// set the character mesh AnimInstances. The first person arms only exist for the player
	// controlling this character (their anim graph needs a controller); Tick catches the
	// case where we learn we're locally controlled after the weapon arrives
	if (IsLocallyControlled())
	{
		GetFirstPersonMesh()->SetAnimInstanceClass(Weapon->GetFirstPersonAnimInstanceClass());
	}
	GetMesh()->SetAnimInstanceClass(Weapon->GetThirdPersonAnimInstanceClass());
}

void AShooterCharacter::OnWeaponDeactivated(AShooterWeapon* Weapon)
{
	// unused
}

void AShooterCharacter::OnSemiWeaponRefire()
{
	// unused
}

AShooterWeapon* AShooterCharacter::FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const
{
	// check each owned weapon
	for (AShooterWeapon* Weapon : OwnedWeapons)
	{
		if (Weapon && Weapon->IsA(WeaponClass))
		{
			return Weapon;
		}
	}

	// weapon not found
	return nullptr;

}

void AShooterCharacter::Die()
{
	// the body got hit hard: the drone drops and you're back in your body
	if (AVectraReconDrone* Drone = PilotedDrone.Get())
	{
		Drone->EndDrone();
	}

	// make sure everyone sees us dead, even when we bled out while downed
	CurrentHP = FMath::Min(CurrentHP, 0.0f);
	StopHelping();
	if (bDowned)
	{
		ClearReviver();
		ClearFinisher();
		bDowned = false;
		OnRep_Downed();
	}

	VectraSound::Broadcast(this, TEXT("Body_Death"), GetActorLocation());

	// drop everything in a loot bag and close any open container
	StopLooting();
	SpawnDeathBag();

	// whatever was saved for us is gone with our body
	if (UVectraSaveSubsystem* Save = GetWorld()->GetSubsystem<UVectraSaveSubsystem>())
	{
		Save->ForgetPlayer(UVectraBuildingSubsystem::GetPlayerId(this));
	}

	if (bInventoryOpen)
	{
		SetInventoryOpen(false);
	}

	// deactivate the weapon
	if (IsValid(CurrentWeapon))
	{
		CurrentWeapon->DeactivateWeapon();
	}

	// increment the team score
	if (AShooterGameMode* GM = Cast<AShooterGameMode>(GetWorld()->GetAuthGameMode()))
	{
		GM->IncrementTeamScore(TeamByte);
	}

	// grant the death tag to the character
	Tags.Add(DeathTag);

	// stop character movement
	GetCharacterMovement()->StopMovementImmediately();

	// disable controls
	DisableInput(nullptr);

	// reset the bullet counter UI
	OnBulletCountUpdated.Broadcast(0, 0);

	// call the BP handler
	bDeathHandled = true;
	BP_OnDeath();

	// players pick where to wake up on the death screen (a sleeping bag or the beach);
	// with no bags, or for anything that isn't a player, respawn on the timer as before
	DeathTime = GetWorld()->GetTimeSeconds();
	bRespawnChosen = false;
	RespawnOptions.Reset();
	if (IsPlayerControlled())
	{
		AVectraSleepingBag::GetRespawnOptions(GetWorld(), UVectraBuildingSubsystem::GetPlayerId(this), GetActorLocation(), RespawnOptions);
	}

	if (RespawnOptions.Num() == 0)
	{
		BeginRespawn(0);
	}
	ForceNetUpdate();

	// the listen-server host doesn't get OnRep_CurrentHP for itself
	if (IsLocallyControlled())
	{
		bHeroSelectOpen = false;
		bMapOpen = false;
		TechTreeLevel = 0;
		CloseLockPanel();
		bRespawnRequested = false;
	}
}

void AShooterCharacter::BeginRespawn(int32 BagId)
{
	if (!HasAuthority() || bRespawnChosen)
	{
		return;
	}
	bRespawnChosen = true;

	if (AShooterPlayerController* PC = Cast<AShooterPlayerController>(GetController()))
	{
		PC->SetPendingRespawnBag(BagId);
	}

	// still wait out the respawn time since death
	const float Delay = FMath::Max(0.1f, float(DeathTime + RespawnTime - GetWorld()->GetTimeSeconds()));
	GetWorld()->GetTimerManager().SetTimer(RespawnTimer, this, &AShooterCharacter::OnRespawn, Delay, false);
}

void AShooterCharacter::RequestRespawn(int32 BagId)
{
	if (bRespawnRequested || !IsDead())
	{
		return;
	}
	bRespawnRequested = true;
	ServerChooseRespawn(BagId);
}

void AShooterCharacter::ServerChooseRespawn_Implementation(int32 BagId)
{
	if (!IsDead())
	{
		return;
	}

	// only bags we were offered
	if (BagId != 0 && !RespawnOptions.ContainsByPredicate([BagId](const FVectraRespawnOption& O) { return O.BagId == BagId; }))
	{
		BagId = 0;
	}

	BeginRespawn(BagId);
}

void AShooterCharacter::OnRespawn()
{
	// destroy the character to force the PC to respawn
	Destroy();
}

bool AShooterCharacter::IsDead() const
{
	// the character is dead if their current HP drops to zero
	return CurrentHP <= 0.0f;
}

// =====================================================================================
//  Vectra: looting
// =====================================================================================

void AShooterCharacter::EnsureInventoryInput()
{
	if (!VectraInteractAction)
	{
		VectraInteractAction = NewObject<UInputAction>(this, TEXT("IA_Vectra_Interact"));
		VectraInteractAction->ValueType = EInputActionValueType::Boolean;
	}

	if (!VectraInventoryAction)
	{
		VectraInventoryAction = NewObject<UInputAction>(this, TEXT("IA_Vectra_Inventory"));
		VectraInventoryAction->ValueType = EInputActionValueType::Boolean;
	}

	if (!VectraBuildCycleAction)
	{
		VectraBuildCycleAction = NewObject<UInputAction>(this, TEXT("IA_Vectra_BuildCycle"));
		VectraBuildCycleAction->ValueType = EInputActionValueType::Boolean;
	}

	if (!VectraBuildRotateAction)
	{
		VectraBuildRotateAction = NewObject<UInputAction>(this, TEXT("IA_Vectra_BuildRotate"));
		VectraBuildRotateAction->ValueType = EInputActionValueType::Boolean;
	}

	auto MakeAction = [this](UInputAction*& Action, const TCHAR* Name)
	{
		if (!Action)
		{
			Action = NewObject<UInputAction>(this, Name);
			Action->ValueType = EInputActionValueType::Boolean;
		}
	};
	MakeAction(VectraTacticalAction, TEXT("IA_Vectra_Tactical"));
	MakeAction(VectraUltimateAction, TEXT("IA_Vectra_Ultimate"));
	MakeAction(VectraHeroSelectAction, TEXT("IA_Vectra_HeroSelect"));
	MakeAction(VectraLockMenuAction, TEXT("IA_Vectra_LockMenu"));
	MakeAction(VectraTeamInviteAction, TEXT("IA_Vectra_TeamInvite"));
	MakeAction(VectraMapAction, TEXT("IA_Vectra_Map"));
	MakeAction(VectraPauseAction, TEXT("IA_Vectra_Pause"));

	if (VectraHotbarActions.Num() == 0)
	{
		for (int32 i = 0; i < 6; ++i)
		{
			UInputAction* Action = NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_Vectra_Hotbar%d"), i + 1));
			Action->ValueType = EInputActionValueType::Boolean;
			VectraHotbarActions.Add(Action);
		}
	}

	if (!VectraInventoryContext)
	{
		VectraInventoryContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Vectra_Inventory"));
		VectraInventoryContext->MapKey(VectraInteractAction, EKeys::E);
		VectraInventoryContext->MapKey(VectraInteractAction, EKeys::Gamepad_FaceButton_Left);
		VectraInventoryContext->MapKey(VectraInventoryAction, EKeys::Tab);
		VectraInventoryContext->MapKey(VectraInventoryAction, EKeys::I);
		VectraInventoryContext->MapKey(VectraInventoryAction, EKeys::Gamepad_Special_Right);
		// Q is the tactical ability now; with a building plan in hand it still cycles pieces (see DoTactical)
		VectraInventoryContext->MapKey(VectraBuildCycleAction, EKeys::RightMouseButton);
		VectraInventoryContext->MapKey(VectraBuildRotateAction, EKeys::R);
		VectraInventoryContext->MapKey(VectraTacticalAction, EKeys::Q);
		VectraInventoryContext->MapKey(VectraUltimateAction, EKeys::Z);
		VectraInventoryContext->MapKey(VectraHeroSelectAction, EKeys::H);
		VectraInventoryContext->MapKey(VectraLockMenuAction, EKeys::L);
		VectraInventoryContext->MapKey(VectraTeamInviteAction, EKeys::T);
		VectraInventoryContext->MapKey(VectraMapAction, EKeys::M);
		VectraInventoryContext->MapKey(VectraPauseAction, EKeys::Escape);
		VectraInventoryContext->MapKey(VectraPauseAction, EKeys::F10);
		VectraInventoryContext->MapKey(VectraPauseAction, EKeys::Gamepad_Special_Left);

		const FKey HotbarKeys[6] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
		for (int32 i = 0; i < VectraHotbarActions.Num(); ++i)
		{
			VectraInventoryContext->MapKey(VectraHotbarActions[i], HotbarKeys[i]);
		}
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (!Subsystem->HasMappingContext(VectraInventoryContext))
			{
				Subsystem->AddMappingContext(VectraInventoryContext, 1);
			}
		}
	}
}

void AShooterCharacter::CreateGameHUD()
{
	UWorld* World = GetWorld();
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Viewport || GameHUD.IsValid())
	{
		return;
	}

	SAssignNew(GameHUD, SVectraGameHUD).Character(this);
	GameHUDContainer = SNew(SWeakWidget).PossiblyNullContent(GameHUD);
	Viewport->AddViewportWidgetContent(GameHUDContainer.ToSharedRef(), 5);
}

void AShooterCharacter::DestroyGameHUD()
{
	if (GameHUDContainer.IsValid())
	{
		UWorld* World = GetWorld();
		if (UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(GameHUDContainer.ToSharedRef());
		}
	}

	GameHUDContainer.Reset();
	GameHUD.Reset();
}

AActor* AShooterCharacter::TraceForInteractable() const
{
	const FVector Start = GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + GetBaseAimRotation().Vector() * InteractTraceDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraInteract), false, this);

	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return nullptr;
	}

	AActor* HitActor = Hit.GetActor();
	const IVectraInteractable* Interactable = Cast<IVectraInteractable>(HitActor);
	if (!Interactable || Hit.Distance > Interactable->GetInteractRange())
	{
		return nullptr;
	}

	return HitActor;
}

void AShooterCharacter::UpdateInteractFocus()
{
	AActor* Target = (IsDead() || bInventoryOpen) ? nullptr : TraceForInteractable();
	FocusedInteractable = Target;

	const IVectraInteractable* Interactable = Cast<IVectraInteractable>(Target);
	InteractPromptText = Interactable ? Interactable->GetInteractPrompt() : FText::GetEmpty();

	// a downed player in front of you can be picked up (or finished); a sleeping one shows their name
	FocusedDowned = nullptr;
	if (AShooterCharacter* Held = LocalHoldTarget.Get())
	{
		if (Held != this)
		{
			FocusedDowned = Held;
		}
		return;
	}
	if (!Target && !IsDead() && !IsDowned() && !bInventoryOpen)
	{
		const FVector View = GetPawnViewLocation();
		const FVector Dir = GetBaseAimRotation().Vector();
		for (TActorIterator<AShooterCharacter> It(GetWorld()); It; ++It)
		{
			AShooterCharacter* Other = *It;
			if (Other == this || Other->IsDead() || !(Other->IsDowned() || Other->IsSleeping()))
			{
				continue;
			}

			const FVector To = Other->GetActorLocation() - View;
			if (To.SizeSquared() < FMath::Square(260.0f) && FVector::DotProduct(To.GetSafeNormal(), Dir) > 0.6f)
			{
				const APlayerState* PS = Other->GetPlayerState();
				const FString OtherName = PS ? PS->GetPlayerName() : (Other->SleeperName.IsEmpty() ? FString(TEXT("player")) : Other->SleeperName);
				if (Other->IsDowned())
				{
					FocusedDowned = Other;
					InteractPromptText = FText::FromString(AreTeammates(this, Other)
						? FString::Printf(TEXT("[Hold E] Pick up %s"), *OtherName)
						: FString::Printf(TEXT("[Hold E] Finish %s"), *OtherName));
				}
				else
				{
					InteractPromptText = FText::FromString(FString::Printf(TEXT("Sleeping: %s"), *OtherName));
				}
				break;
			}
		}
	}
}

void AShooterCharacter::DoInteract()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead())
	{
		return;
	}

	// E again closes the workbench tech tree
	if (TechTreeLevel > 0)
	{
		CloseTechTree();
		return;
	}

	// E while looting closes the container
	if (bInventoryOpen && LootingContainer)
	{
		SetInventoryOpen(false);
		return;
	}

	// downed: hold E to pick yourself up with a Quantum Suture Kit
	if (IsDowned())
	{
		if (HasSutureKit())
		{
			LocalHoldTarget = this;
			ServerStartRevive(this);
		}
		return;
	}

	if (FocusedInteractable.IsValid())
	{
		ServerInteract(FocusedInteractable.Get());
	}
	else if (FocusedDowned.IsValid())
	{
		// hold E: teammates get picked up, enemies get finished
		LocalHoldTarget = FocusedDowned;
		DoStopFiring();
		ServerStartRevive(FocusedDowned.Get());
	}
}

void AShooterCharacter::DoInteractReleased()
{
	if (LocalHoldTarget.IsValid())
	{
		LocalHoldTarget = nullptr;
		ServerStopRevive();
	}
}

void AShooterCharacter::DoToggleInventory()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || IsDowned())
	{
		return;
	}

	// Tab also closes the keypad, the character select and the map
	if (LockPanelTarget.IsValid() || bHeroSelectOpen || bMapOpen || TechTreeLevel > 0)
	{
		CloseLockPanel();
		bHeroSelectOpen = false;
		bMapOpen = false;
		TechTreeLevel = 0;
		RefreshMouseMode();
		return;
	}

	SetInventoryOpen(!bInventoryOpen);
}

void AShooterCharacter::SetInventoryOpen(bool bOpen)
{
	if (bInventoryOpen == bOpen)
	{
		return;
	}

	bInventoryOpen = bOpen;
	if (IsLocallyControlled())
	{
		VectraSound::Play2D(this, bOpen ? TEXT("UI_Inventory_Open") : TEXT("UI_Inventory_Close"));
	}

	if (bOpen)
	{
		// don't keep shooting with the window open
		DoStopFiring();
	}

	RefreshMouseMode();

	if (!bOpen)
	{
		// closing the window also closes whatever we were looting
		if (LootingContainer)
		{
			if (HasAuthority())
			{
				StopLooting();
			}
			else
			{
				ServerStopLooting();
			}
		}
	}
}

void AShooterCharacter::OnRep_LootingContainer()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (LootingContainer)
	{
		// opening a container shows your inventory next to it
		SetInventoryOpen(true);
	}
	else if (bInventoryOpen)
	{
		SetInventoryOpen(false);
	}
}

void AShooterCharacter::StartLooting(AActor* Container)
{
	if (!HasAuthority() || !Container || IsDead() || IsDowned())
	{
		return;
	}

	LootingContainer = Container;
	VectraSound::Broadcast(this, GetContainerSound(Container, true), Container->GetActorLocation());

	// the server doesn't get OnRep for its own players
	OnRep_LootingContainer();
}

void AShooterCharacter::StopLooting()
{
	if (!HasAuthority() || !LootingContainer)
	{
		return;
	}

	if (const FName Close = GetContainerSound(LootingContainer, false); !Close.IsNone())
	{
		VectraSound::Broadcast(this, Close, LootingContainer->GetActorLocation());
	}
	LootingContainer = nullptr;
	OnRep_LootingContainer();
}

void AShooterCharacter::ServerStopLooting_Implementation()
{
	StopLooting();
}

void AShooterCharacter::ServerInteract_Implementation(AActor* Target)
{
	IVectraInteractable* Interactable = Cast<IVectraInteractable>(Target);
	if (!Interactable || IsDead())
	{
		return;
	}

	// don't trust the client's reach
	const float MaxRange = Interactable->GetInteractRange() + 150.0f;
	if (FVector::DistSquared(Target->GetActorLocation(), GetPawnViewLocation()) > FMath::Square(MaxRange))
	{
		return;
	}

	Interactable->OnInteract(this);
}

bool AShooterCharacter::CanAccessInventory(const UVectraInventoryComponent* InInventory) const
{
	if (!InInventory)
	{
		return false;
	}

	if (InInventory == Inventory || InInventory == WearInventory)
	{
		return true;
	}

	return LootingContainer && InInventory == GetLootingInventory();
}

void AShooterCharacter::HandleInventorySlotClicked(UVectraInventoryComponent* SlotInventory, int32 Index, bool bRightClick)
{
	if (!SlotInventory || IsDead() || SlotInventory->GetSlot(Index).IsEmpty())
	{
		return;
	}

	VectraSound::Play2D(this, bRightClick ? TEXT("UI_Item_Drop") : TEXT("UI_Item_Move"));

	if (bRightClick)
	{
		ServerDropSlot(SlotInventory, Index);
		return;
	}

	UVectraInventoryComponent* ContainerInventory = GetLootingInventory();

	// worn armor: click to take it off
	if (SlotInventory == WearInventory)
	{
		ServerUnequipArmor(Index);
		return;
	}

	if (SlotInventory == Inventory)
	{
		// armor goes on when you click it (unless you're moving things into a box)
		if (!ContainerInventory && VectraArmor::Find(SlotInventory->GetSlot(Index).ItemId))
		{
			ServerEquipArmor(Index);
		}
		// an attachment goes on the gun in your hand
		else if (!ContainerInventory && VectraAttachments::Find(SlotInventory->GetSlot(Index).ItemId))
		{
			ServerFitAttachment(Index);
		}
		else if (ContainerInventory)
		{
			// you -> container
			ServerTransferSlot(Inventory, Index, ContainerInventory);
		}
		else
		{
			// hotbar <-> backpack
			ServerMoveWithinInventory(Index);
		}
	}
	else if (SlotInventory == ContainerInventory)
	{
		// container -> you
		ServerTransferSlot(ContainerInventory, Index, Inventory);
	}
}

void AShooterCharacter::ServerTransferSlot_Implementation(UVectraInventoryComponent* From, int32 Index, UVectraInventoryComponent* To)
{
	if (IsDead() || From == To || !CanAccessInventory(From) || !CanAccessInventory(To))
	{
		return;
	}

	// the auto-sentry only takes a gun and that gun's ammo
	if (AVectraAutoSentry* Sentry = Cast<AVectraAutoSentry>(To->GetOwner()))
	{
		Sentry->AcceptFrom(this, From, Index);
		return;
	}

	UVectraInventoryComponent::TransferSlot(From, Index, To);
}

void AShooterCharacter::ServerMoveWithinInventory_Implementation(int32 Index)
{
	static constexpr int32 HotbarSlots = 6;

	if (IsDead() || !Inventory || !Inventory->IsValidSlot(Index))
	{
		return;
	}

	if (Index < HotbarSlots)
	{
		UVectraInventoryComponent::TransferSlot(Inventory, Index, Inventory, HotbarSlots, -1);
	}
	else
	{
		UVectraInventoryComponent::TransferSlot(Inventory, Index, Inventory, 0, HotbarSlots - 1);
	}
}

void AShooterCharacter::ServerDropSlot_Implementation(UVectraInventoryComponent* From, int32 Index)
{
	if (IsDead() || !CanAccessInventory(From))
	{
		return;
	}

	const FVectraItemStack Stack = From->TakeSlot(Index);
	if (Stack.IsEmpty())
	{
		return;
	}

	const FVector Forward = GetBaseAimRotation().Vector();
	const FVector SpawnLocation = GetPawnViewLocation() + Forward * 60.0f;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AVectraWorldItem* Dropped = GetWorld()->SpawnActor<AVectraWorldItem>(AVectraWorldItem::StaticClass(), SpawnLocation, FRotator::ZeroRotator, Params))
	{
		Dropped->SetStack(Stack);
		Dropped->GetMesh()->AddImpulse(Forward * 250.0f + FVector(0.0f, 0.0f, 100.0f), NAME_None, true);
		VectraSound::Broadcast(this, TEXT("Item_Drop"), SpawnLocation);
	}
	else
	{
		// couldn't drop it: put it back
		From->AddItem(Stack.ItemId, Stack.Quantity);
	}
}

void AShooterCharacter::SpawnDeathBag()
{
	if (!HasAuthority() || !Inventory || (Inventory->IsEmpty() && (!WearInventory || WearInventory->IsEmpty())))
	{
		return;
	}

	const FTransform BagTransform(FRotator(0.0f, GetActorRotation().Yaw, 0.0f), GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 20.0f));

	AVectraLootContainer* Bag = GetWorld()->SpawnActorDeferred<AVectraLootContainer>(AVectraLootContainer::StaticClass(), BagTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Bag)
	{
		return;
	}

	Bag->ContainerType = EVectraContainerType::DeathBag;

	if (const APlayerState* PS = GetPlayerState())
	{
		Bag->OwnerName = PS->GetPlayerName();
	}

	Bag->FinishSpawning(BagTransform);

	// everything you carried and wore
	TArray<FVectraItemStack> Everything = Inventory->GetSlots();
	if (WearInventory)
	{
		Everything.Append(WearInventory->GetSlots());
		WearInventory->ClearAll();
	}
	Bag->FillFromStacks(Everything);

	Inventory->ClearAll();
}

// =====================================================================================
//  Vectra: guns as hotbar items
// =====================================================================================

void AShooterCharacter::DoSelectHotbar(int32 Slot)
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || IsDowned())
	{
		return;
	}

	if (IsLocallyControlled())
	{
		VectraSound::Play2D(this, TEXT("UI_Hotbar"));
	}

	// stop the local fire loop right away; the server sends back what's in our hands
	if (CurrentWeapon)
	{
		CurrentWeapon->StopFiring();
	}

	ServerSelectHotbarSlot(Slot);
}

void AShooterCharacter::ServerSelectHotbarSlot_Implementation(int32 Slot)
{
	if (!IsDead())
	{
		SelectHotbarSlot(Slot);
	}
}

void AShooterCharacter::SelectHotbarSlot(int32 Slot)
{
	if (!HasAuthority())
	{
		return;
	}

	Slot = FMath::Clamp(Slot, -1, 5);

	// pressing the slot you already have out puts it away
	SelectedHotbarSlot = (Slot == SelectedHotbarSlot) ? -1 : Slot;

	RefreshEquippedWeapon();
}

void AShooterCharacter::RefreshEquippedWeapon()
{
	if (!HasAuthority() || !Inventory)
	{
		return;
	}

	// 1) guns that left the inventory (moved to a crate, dropped, died) leave your hands too
	for (int32 i = OwnedWeapons.Num() - 1; i >= 0; --i)
	{
		AShooterWeapon* Weapon = OwnedWeapons[i];
		if (!IsValid(Weapon))
		{
			OwnedWeapons.RemoveAt(i);
			continue;
		}

		// several gun items share one weapon Blueprint: the weapon knows which item it is
		const FName ItemId = !Weapon->GetGunItem().IsNone() ? Weapon->GetGunItem() : VectraItems::FindItemForWeaponClass(Weapon->GetClass());
		if (!ItemId.IsNone() && Inventory->CountItem(ItemId) <= 0 && Weapon != CurrentWeapon)
		{
			if (Weapon == CurrentWeapon)
			{
				HolsterWeapon();
			}

			OwnedWeapons.RemoveAt(i);
			Weapon->Destroy();
		}
	}

	// 2) hold whatever gun is in the selected hotbar slot
	UClass* WantedClass = nullptr;
	FName WantedItem = NAME_None;
	if (SelectedHotbarSlot >= 0 && SelectedHotbarSlot < 6 && !IsDowned())
	{
		WantedItem = Inventory->GetSlot(SelectedHotbarSlot).ItemId;
		WantedClass = VectraItems::LoadWeaponClass(WantedItem);
	}

	if (WantedClass && WantedClass->IsChildOf(AShooterWeapon::StaticClass()))
	{
		const int32 WantedMods = Inventory->GetSlot(SelectedHotbarSlot).Mods;
		const bool bSwitching = !CurrentWeapon || CurrentWeapon->GetClass() != WantedClass || EquippedSlot != SelectedHotbarSlot || CurrentWeapon->GetGunItem() != WantedItem
			|| CurrentWeapon->GetGunMods() != WantedMods;
		if (!CurrentWeapon || CurrentWeapon->GetClass() != WantedClass)
		{
			EquipWeaponClass(WantedClass);
		}

		// the gun's rounds live with the item in that slot
		if (CurrentWeapon && bSwitching)
		{
			GetWorldTimerManager().ClearTimer(ReloadTimer);
			CurrentWeapon->SetReloading(false);
			EquippedSlot = SelectedHotbarSlot;
			CurrentWeapon->ApplyGunStats(WantedItem, WantedMods);   // magazine, fire rate, damage and recoil pattern of this gun, plus its attachments
			VectraSound::Broadcast(this, VectraSound::Make(TEXT("Gun"), WantedItem, TEXT("Equip")), GetActorLocation());
			CurrentWeapon->SetInventoryAmmo(Inventory->GetSlot(SelectedHotbarSlot).Loaded);
		}
	}
	else if (CurrentWeapon && !VectraItems::FindItemForWeaponClass(CurrentWeapon->GetClass()).IsNone())
	{
		HolsterWeapon();
	}

	// a holstered gun whose item left the inventory goes away now
	for (int32 i = OwnedWeapons.Num() - 1; i >= 0; --i)
	{
		AShooterWeapon* Weapon = OwnedWeapons[i];
		if (IsValid(Weapon) && Weapon != CurrentWeapon && !Weapon->GetGunItem().IsNone() && Inventory->CountItem(Weapon->GetGunItem()) <= 0 &&
			!VectraItems::FindItemForWeaponClass(Weapon->GetClass()).IsNone())
		{
			// another item may still use this Blueprint: keep it if so
			bool bStillUsed = false;
			for (const FVectraItemStack& Stack : Inventory->GetSlots())
			{
				if (!Stack.IsEmpty() && VectraItems::LoadWeaponClass(Stack.ItemId) == Weapon->GetClass())
				{
					bStillUsed = true;
					break;
				}
			}
			if (!bStillUsed)
			{
				OwnedWeapons.RemoveAt(i);
				Weapon->Destroy();
			}
		}
	}
}

void AShooterCharacter::EquipWeaponClass(UClass* WeaponClass)
{
	if (!HasAuthority() || !WeaponClass)
	{
		return;
	}

	AShooterWeapon* Weapon = FindWeaponOfType(WeaponClass);

	if (!Weapon)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Instigator = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.TransformScaleMethod = ESpawnActorScaleMethod::MultiplyWithRoot;

		Weapon = GetWorld()->SpawnActor<AShooterWeapon>(WeaponClass, GetActorTransform(), SpawnParams);
		if (!Weapon)
		{
			return;
		}

		OwnedWeapons.Add(Weapon);
	}

	if (CurrentWeapon && CurrentWeapon != Weapon)
	{
		CurrentWeapon->DeactivateWeapon();
	}

	CurrentWeapon = Weapon;
	CurrentWeapon->ActivateWeapon();
}

void AShooterCharacter::HolsterWeapon()
{
	if (!HasAuthority() || !CurrentWeapon)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(ReloadTimer);
	CurrentWeapon->SetReloading(false);
	CurrentWeapon->DeactivateWeapon();
	CurrentWeapon = nullptr;
	EquippedSlot = -1;
	OnBulletCountUpdated.Broadcast(0, 0);
}

// =====================================================================================
//  Vectra: building
// =====================================================================================

void AShooterCharacter::DoBuildCycle()
{
	if (bPilotingDrone)
	{
		return;
	}

	// right mouse with a gun out aims down the sight (attachments set the zoom)
	if (CurrentWeapon && !bInventoryOpen && !IsDead() && !IsDowned())
	{
		bAimHeld = true;
		return;
	}

	if (BuildComponent && !bInventoryOpen)
	{
		BuildComponent->HandleCycle();
	}
}

void AShooterCharacter::DoAimReleased()
{
	bAimHeld = false;
}

void AShooterCharacter::TickAimZoom()
{
	const bool bAiming = bAimHeld && CurrentWeapon && !bInventoryOpen && !IsDead() && !IsDowned();
	if (!bAiming)
	{
		bAimHeld = false;
	}

	// iron sights give a little zoom; a sight or scope gives its own. AVectraCharacter::Tick applies it to the camera
	CameraZoom = bAiming ? FMath::Max(1.15f, CurrentWeapon->GetAimZoom()) : 1.0f;
}

void AShooterCharacter::DoBuildRotate()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (bInventoryOpen)
	{
		return;
	}

	// R rotates while holding a building plan or deployable, otherwise it reloads
	if (BuildComponent && BuildComponent->HandleRotate())
	{
		return;
	}

	DoReload();
}

// =====================================================================================
//  Vectra: ammo and reloading
// =====================================================================================

static FName GetWeaponAmmo(const AShooterWeapon* Weapon)
{
	if (!Weapon)
	{
		return NAME_None;
	}
	const FName Item = !Weapon->GetGunItem().IsNone() ? Weapon->GetGunItem() : VectraItems::FindItemForWeaponClass(Weapon->GetClass());
	return VectraItems::GetAmmoItem(Item);
}

void AShooterCharacter::DoReload()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (CurrentWeapon && !IsDowned() && CurrentWeapon->UsesInventoryAmmo() && !CurrentWeapon->IsReloading() && !IsDead())
	{
		ServerReload();
	}
}

void AShooterCharacter::ServerReload_Implementation()
{
	if (!CurrentWeapon || !Inventory || IsDead() || CurrentWeapon->IsReloading() || !CurrentWeapon->UsesInventoryAmmo())
	{
		return;
	}

	if (CurrentWeapon->GetBulletCount() >= CurrentWeapon->GetMagazineSize())
	{
		return;
	}

	const FName Ammo = GetWeaponAmmo(CurrentWeapon);
	if (Ammo.IsNone() || Inventory->CountItem(Ammo) <= 0)
	{
		ClientNotice(FString::Printf(TEXT("No %s"), *VectraItems::GetDisplayName(Ammo).ToString()));
		return;
	}

	CurrentWeapon->StopFiring();
	CurrentWeapon->SetReloading(true);
	VectraSound::Broadcast(this, VectraSound::Make(TEXT("Gun"), CurrentWeapon->GetGunItem(), TEXT("ReloadStart")), GetActorLocation());
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &AShooterCharacter::FinishReload, CurrentWeapon->GetReloadTime(), false);
}

void AShooterCharacter::FinishReload()
{
	if (!CurrentWeapon || !Inventory)
	{
		return;
	}

	CurrentWeapon->SetReloading(false);

	const FName Ammo = GetWeaponAmmo(CurrentWeapon);
	const int32 Need = CurrentWeapon->GetMagazineSize() - CurrentWeapon->GetBulletCount();
	const int32 Take = FMath::Min(Need, Inventory->CountItem(Ammo));
	if (Take <= 0)
	{
		return;
	}

	Inventory->RemoveItem(Ammo, Take);
	CurrentWeapon->SetBullets(CurrentWeapon->GetBulletCount() + Take);
	VectraSound::Broadcast(this, VectraSound::Make(TEXT("Gun"), CurrentWeapon->GetGunItem(), TEXT("ReloadEnd")), GetActorLocation());
	OnWeaponAmmoChanged(CurrentWeapon, CurrentWeapon->GetBulletCount());
}

void AShooterCharacter::OnWeaponAmmoChanged(AShooterWeapon* Weapon, int32 Loaded)
{
	if (HasAuthority() && Inventory && Weapon == CurrentWeapon && EquippedSlot >= 0 &&
		VectraItems::LoadWeaponClass(Inventory->GetSlot(EquippedSlot).ItemId) == Weapon->GetClass())
	{
		Inventory->SetLoaded(EquippedSlot, Loaded);
	}
}

void AShooterCharacter::OnWeaponEmpty(AShooterWeapon* Weapon)
{
	// pulling the trigger on an empty gun starts a reload
	if (IsLocallyControlled())
	{
		DoReload();
	}
}

void AShooterCharacter::ClientSetRooted_Implementation(float Seconds)
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp || HasAuthority())
	{
		return;
	}

	MoveComp->StopMovementImmediately();
	MoveComp->DisableMovement();
	TWeakObjectPtr<UCharacterMovementComponent> WeakMove = MoveComp;
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakMove]()
	{
		if (WeakMove.IsValid() && WeakMove->MovementMode == MOVE_None)
		{
			WeakMove->SetMovementMode(MOVE_Walking);
		}
	}), Seconds, false);
}

void AShooterCharacter::ClientHudDisrupted_Implementation(float Seconds)
{
	if (const UWorld* World = GetWorld())
	{
		HudDisruptedUntil = FMath::Max(HudDisruptedUntil, World->GetTimeSeconds() + Seconds);
		ClientNotice(TEXT("HUD scrambled!"));
	}
}

bool AShooterCharacter::IsHudDisrupted() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < HudDisruptedUntil;
}

void AShooterCharacter::ApplySpeedBoost(float Multiplier, float Seconds)
{
	if (!HasAuthority())
	{
		return;
	}
	SetSpeedBoostLocal(Multiplier, Seconds);
	if (!IsLocallyControlled())
	{
		ClientSpeedBoost(Multiplier, Seconds);
	}
}

void AShooterCharacter::ClientSpeedBoost_Implementation(float Multiplier, float Seconds)
{
	SetSpeedBoostLocal(Multiplier, Seconds);
}

void AShooterCharacter::SetSpeedBoostLocal(float Multiplier, float Seconds)
{
	UVectraMovementComponent* Move = Cast<UVectraMovementComponent>(GetCharacterMovement());
	if (!Move)
	{
		return;
	}
	Move->SpeedBoost = FMath::Max(1.0f, Multiplier);
	TWeakObjectPtr<UVectraMovementComponent> WeakMove = Move;
	GetWorldTimerManager().SetTimer(SpeedBoostTimer, FTimerDelegate::CreateWeakLambda(this, [WeakMove]()
	{
		if (WeakMove.IsValid())
		{
			WeakMove->SpeedBoost = 1.0f;
		}
	}), FMath::Max(0.1f, Seconds), false);
}

void AShooterCharacter::ServerFitAttachment_Implementation(int32 Index)
{
	VectraAttachments::ServerAttach(this, Index);
}

void AShooterCharacter::ServerRemoveAttachment_Implementation(int32 ModSlot)
{
	VectraAttachments::ServerDetach(this, ModSlot);
}

void AShooterCharacter::ServerUseRaidItem_Implementation()
{
	VectraRaid::ServerUse(this);
}

void AShooterCharacter::ServerPlaceCharge_Implementation()
{
	AVectraCharge::ServerPlace(this);
}

void AShooterCharacter::ClientNotice_Implementation(const FString& Message)
{
	FGatherFeedEntry Entry;
	Entry.Message = Message;
	Entry.Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	GatherFeed.Add(Entry);
	while (GatherFeed.Num() > 5)
	{
		GatherFeed.RemoveAt(0);
	}
}

FText AShooterCharacter::GetAmmoText() const
{
	if (!CurrentWeapon || !CurrentWeapon->UsesInventoryAmmo() || !Inventory)
	{
		return FText::GetEmpty();
	}

	const FName Ammo = GetWeaponAmmo(CurrentWeapon);
	FString Text = FString::Printf(TEXT("%d / %d    %d %s"), CurrentWeapon->GetBulletCount(), CurrentWeapon->GetMagazineSize(),
		Inventory->CountItem(Ammo), *VectraItems::GetDisplayName(Ammo).ToString());
	if (CurrentWeapon->IsReloading())
	{
		Text += TEXT("\nReloading...");
	}
	else if (CurrentWeapon->GetBulletCount() == 0)
	{
		Text += TEXT("\nPress R to reload");
	}
	return FText::FromString(Text);
}

void AShooterCharacter::VectraGiveResources()
{
	ServerGiveResources();
}

void AShooterCharacter::VectraGiveRaidKit()
{
	ServerGiveRaidKit();
}

void AShooterCharacter::ServerGiveRaidKit_Implementation()
{
	if (!Inventory)
	{
		return;
	}

	// everything from the raid update, for testing (drop what you don't need: the backpack is 36 slots)
	static const TCHAR* Kit[][2] = {
		{ TEXT("slag_flask"), TEXT("5") }, { TEXT("blast_pack"), TEXT("5") }, { TEXT("pyre_shaft"), TEXT("6") },
		{ TEXT("apex_launcher"), TEXT("1") }, { TEXT("apex_rocket"), TEXT("3") },
		{ TEXT("slab_wall"), TEXT("3") }, { TEXT("siege_gate"), TEXT("1") },
		{ TEXT("spike_mat"), TEXT("2") }, { TEXT("jaw_snare"), TEXT("2") }, { TEXT("shock_cap_mine"), TEXT("2") },
		{ TEXT("trip_trigger"), TEXT("1") }, { TEXT("sentinel_sentry"), TEXT("1") }, { TEXT("resonance_alarm"), TEXT("1") },
		{ TEXT("phantom_cache"), TEXT("1") }, { TEXT("buzzsaw_45"), TEXT("1") }, { TEXT("pistol_ammo"), TEXT("128") },
		{ TEXT("shotgun_shells"), TEXT("32") }, { TEXT("metal_fragments"), TEXT("1000") }, { TEXT("hq_metal"), TEXT("100") },
	};
	for (const auto& Row : Kit)
	{
		Inventory->AddItem(FName(Row[0]), FCString::Atoi(Row[1]));
	}
}

void AShooterCharacter::VectraCargoEvent()
{
	ServerStartCargoEvent();
}

void AShooterCharacter::ServerStartCargoEvent_Implementation()
{
	if (AVectraEventManager* Events = AVectraEventManager::Get(this))
	{
		if (!Events->StartEvent(AVectraCargoAirship::StaticClass()))
		{
			ClientNotice(TEXT("Cargo airship: no flat open landing spot on this map"));
		}
	}
}

void AShooterCharacter::ServerGiveResources_Implementation()
{
	if (!Inventory)
	{
		return;
	}

	Inventory->AddItem(TEXT("wood"), 5000);
	Inventory->AddItem(TEXT("stone"), 5000);
	Inventory->AddItem(TEXT("metal_fragments"), 3000);
	Inventory->AddItem(TEXT("hq_metal"), 300);
	Inventory->AddItem(TEXT("cloth"), 500);
	Inventory->AddItem(TEXT("scrap"), 300);
	Inventory->AddItem(TEXT("metal_ore"), 300);
	Inventory->AddItem(TEXT("sulfur_ore"), 300);
	Inventory->AddItem(TEXT("workbench1"), 1);
	Inventory->AddItem(TEXT("furnace"), 1);
	Inventory->AddItem(TEXT("apex_47"), 1);
	Inventory->AddItem(TEXT("rifle_ap"), 90);
	Inventory->AddItem(TEXT("rifle_ammo"), 120);
	Inventory->AddItem(TEXT("pistol_ammo"), 60);
	Inventory->AddItem(TEXT("shotgun_shells"), 32);
	Inventory->AddItem(TEXT("small_box"), 1);
	Inventory->AddItem(TEXT("sleeping_bag"), 1);
	Inventory->AddItem(TEXT("code_lock"), 1);
	Inventory->AddItem(TEXT("key_lock"), 1);
	Inventory->AddItem(TEXT("bandage"), 3);
	Inventory->AddItem(TEXT("medical_syringe"), 2);
	Inventory->AddItem(TEXT("breach_charge"), 4);
	Inventory->AddItem(TEXT("shaped_charge"), 2);
	Inventory->AddItem(TEXT("chip_mk1"), 1);
	Inventory->AddItem(TEXT("chip_mk2"), 1);
	Inventory->AddItem(TEXT("chip_mk3"), 1);
	Inventory->AddItem(TEXT("drop_signal"), 1);
	Inventory->AddItem(TEXT("road_sign_vest"), 1);
	Inventory->AddItem(TEXT("wood_helmet"), 1);
}

void AShooterCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (CraftingComponent && NewController && NewController->IsPlayerController())
	{
		CraftingComponent->LoadBlueprints();
	}

	// starter kit: building plan, hammer and a rock on the hotbar (gather everything else)
	if (!bGaveStarterKit && Inventory && NewController && NewController->IsPlayerController())
	{
		bGaveStarterKit = true;
		Inventory->AddItem(UVectraBuildComponent::BuildingPlanItem, 1, 0, 5);
		Inventory->AddItem(UVectraBuildComponent::HammerItem, 1, 0, 5);
		Inventory->AddItem(TEXT("rock"), 1, 0, 5);
	}

	if (NewController && NewController->IsPlayerController())
	{
		// the character this player picked lives in the world state (it survives respawns)
		SyncHeroFromWorldState();

		// back from a disconnect or a server restart: put them where they were, with what they had
		// (a body that slept in the world already has all of that)
		UVectraSaveSubsystem* Save = GetWorld()->GetSubsystem<UVectraSaveSubsystem>();
		if (Save && !bWokeFromSleep)
		{
			Save->RestorePlayer(this);
		}
		bWokeFromSleep = false;

		// an invite that arrived while dead still shows
		if (const AVectraWorldState* State = AVectraWorldState::Get(this))
		{
			PendingInviteFrom = State->GetPendingInviter(UVectraBuildingSubsystem::GetPlayerId(this));
			TeamPings = State->GetPingsFor(UVectraBuildingSubsystem::GetPlayerId(this));
		}
	}
}

// =====================================================================================
//  Vectra: gathering feedback
// =====================================================================================

void AShooterCharacter::ClientGatherFeedback_Implementation(FName ItemId, int32 Amount)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// stack repeated hits of the same item into one line
	if (GatherFeed.Num() > 0 && GatherFeed.Last().Message.IsEmpty() && GatherFeed.Last().ItemId == ItemId && Now - GatherFeed.Last().Time < 2.5)
	{
		GatherFeed.Last().Amount += Amount;
		GatherFeed.Last().Time = Now;
	}
	else
	{
		FGatherFeedEntry Entry;
		Entry.ItemId = ItemId;
		Entry.Amount = Amount;
		Entry.Time = Now;
		GatherFeed.Add(Entry);
	}

	while (GatherFeed.Num() > 5)
	{
		GatherFeed.RemoveAt(0);
	}
}

FText AShooterCharacter::GetGatherFeedText() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FString Out;
	for (const FGatherFeedEntry& Entry : GatherFeed)
	{
		if (Now - Entry.Time > 3.0)
		{
			continue;
		}

		const FString Line = !Entry.Message.IsEmpty() ? Entry.Message
			: Entry.ItemId.IsNone()
			? FString(TEXT("Inventory full"))
			: FString::Printf(TEXT("+%d %s"), Entry.Amount, *VectraItems::GetDisplayName(Entry.ItemId).ToString());
		Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + Line;
	}
	return FText::FromString(Out);
}

void AShooterCharacter::DropItemAtFeet(FName ItemId, int32 Amount)
{
	if (!HasAuthority() || ItemId.IsNone() || Amount <= 0)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Location = GetActorLocation() + GetActorForwardVector() * 60.f;
	if (AVectraWorldItem* Dropped = GetWorld()->SpawnActor<AVectraWorldItem>(AVectraWorldItem::StaticClass(), Location, FRotator::ZeroRotator, Params))
	{
		FVectraItemStack Stack;
		Stack.ItemId = ItemId;
		Stack.Quantity = Amount;
		Dropped->SetStack(Stack);
	}
}

void AShooterCharacter::ServerToggleFurnace_Implementation()
{
	// the same button runs the Arc-Shredder
	if (AVectraArcShredder* Shredder = Cast<AVectraArcShredder>(LootingContainer))
	{
		if (IsDead())
		{
			return;
		}
		const bool bTurnOn = !Shredder->IsSwitchedOn();
		if (!Shredder->SetSwitchedOn(bTurnOn) && bTurnOn)
		{
			ClientNotice(TEXT("Put guns, armor, tools or components in the top row first"));
		}
		return;
	}

	AVectraFurnace* Furnace = Cast<AVectraFurnace>(LootingContainer);
	if (!Furnace || IsDead())
	{
		return;
	}

	const bool bTurnOn = !Furnace->IsSwitchedOn();
	Furnace->SetSwitchedOn(bTurnOn);
	if (bTurnOn && !Furnace->IsSwitchedOn())
	{
		ClientNotice(TEXT("Put wood in the furnace first"));
	}
}

void AShooterCharacter::Heal(float Amount)
{
	if (!HasAuthority() || IsDead() || IsDowned() || Amount <= 0.0f)
	{
		return;
	}

	CurrentHP = FMath::Min(MaxHP, CurrentHP + Amount);
	OnDamaged.Broadcast(FMath::Max(0.0f, CurrentHP / MaxHP));
}

void AShooterCharacter::TakeStarvationDamage(float Amount)
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}

	CurrentHP -= Amount;
	LastDamageTime = GetWorld()->GetTimeSeconds();
	if (CurrentHP <= 0.0f)
	{
		Die();
	}
	OnDamaged.Broadcast(FMath::Max(0.0f, CurrentHP / MaxHP));
}

float AShooterCharacter::GetTimeSinceDamaged() const
{
	return GetWorld() ? float(GetWorld()->GetTimeSeconds() - LastDamageTime) : 100.0f;
}

void AShooterCharacter::SetHealthDirect(float Value)
{
	if (HasAuthority())
	{
		CurrentHP = FMath::Clamp(Value, 1.0f, MaxHP);
		OnDamaged.Broadcast(CurrentHP / MaxHP);
	}
}

// =====================================================================================
//  Vectra: downed / revive
// =====================================================================================

const FName AShooterCharacter::SutureKitItem(TEXT("suture_kit"));

namespace VectraDowned
{
	/** Test helper: 1 = anyone goes down (no team needed) and nobody bleeds out just because their team is down */
	static TAutoConsoleVariable<int32> CVarDownedTest(
		TEXT("Vectra.DownedTest"), 0,
		TEXT("1 = every player gets knocked down instead of dying, even without a team (for testing revives/finishers)"));

	/** Apex-style numbers (seconds, 100-HP scale) */
	static constexpr float BaseBleedOutSeconds = 30.0f;
	static constexpr float BleedOutStepSeconds = 10.0f;   // each quick re-knock bleeds out this much sooner
	static constexpr float MinBleedOutSeconds = 10.0f;
	static constexpr double QuickReknockWindow = 90.0;    // knocked again this soon after being picked up counts as "quick"
	static constexpr float TeammateReviveSeconds = 5.0f;
	static constexpr float SelfReviveSeconds = 8.0f;      // Quantum Suture Kit
	static constexpr float SutureKitReviveBonus = 1.5f;   // a reviver carrying a Suture Kit picks you up this much faster
	static constexpr float FinishSeconds = 3.0f;
	static constexpr float ReviveHealthFraction = 0.3f;   // back up with 30 HP of 100
	static constexpr float HelpRange = 300.0f;            // cm; let go if further than this
}

bool AShooterCharacter::AreTeammates(const AShooterCharacter* A, const AShooterCharacter* B)
{
	if (!A || !B)
	{
		return false;
	}
	if (A == B)
	{
		return true;
	}

	const AVectraWorldState* World = AVectraWorldState::Get(A);
	const FString IdA = UVectraBuildingSubsystem::GetPlayerId(A);
	const FString IdB = UVectraBuildingSubsystem::GetPlayerId(B);
	const FVectraTeam* Team = World ? World->FindTeamOf(IdA) : nullptr;
	return Team && !IdB.IsEmpty() && Team->Find(IdB) != nullptr;
}

bool AShooterCharacter::HasSutureKit() const
{
	return Inventory && Inventory->CountItem(SutureKitItem) > 0;
}

bool AShooterCharacter::HasStandingTeammate() const
{
	const AVectraWorldState* World = AVectraWorldState::Get(this);
	const FVectraTeam* Team = World ? World->FindTeamOf(UVectraBuildingSubsystem::GetPlayerId(this)) : nullptr;
	if (!Team || Team->Members.Num() < 2)
	{
		return false;
	}

	for (TActorIterator<AShooterCharacter> It(GetWorld()); It; ++It)
	{
		const AShooterCharacter* Mate = *It;
		if (Mate == this || Mate->IsDead() || Mate->IsDowned() || Mate->IsSleeping() || !Mate->IsPlayerControlled())
		{
			continue;
		}
		if (Team->Find(UVectraBuildingSubsystem::GetPlayerId(Mate)))
		{
			return true;
		}
	}
	return false;
}

bool AShooterCharacter::ShouldGoDowned() const
{
	// players get knocked down only if someone can pick them up: a teammate still standing,
	// or a Quantum Suture Kit in their own pockets. Otherwise a lethal hit kills, like before
	if (!IsPlayerControlled() || bDowned)
	{
		return false;
	}

	return HasStandingTeammate() || HasSutureKit() || VectraDowned::CVarDownedTest.GetValueOnGameThread() != 0;
}

void AShooterCharacter::EnterDowned()
{
	// the body got hit hard: the drone drops and you're back in your body
	if (AVectraReconDrone* Drone = PilotedDrone.Get())
	{
		Drone->EndDrone();
	}

	// we were picking someone up (or finishing them): that stops
	StopHelping();

	// knocked again soon after being picked up: you bleed out faster each time (30 -> 20 -> 10 s)
	const double Now = GetWorld()->GetTimeSeconds();
	QuickDownCount = (Now - LastRevivedTime < VectraDowned::QuickReknockWindow) ? QuickDownCount + 1 : 0;
	BleedOutSeconds = FMath::Max(VectraDowned::MinBleedOutSeconds, VectraDowned::BaseBleedOutSeconds - VectraDowned::BleedOutStepSeconds * QuickDownCount);

	bDowned = true;
	DownedHealth = 100.0f;
	ReviveProgress = 0.0f;
	FinishProgress = 0.0f;
	ReviveKind = 0;
	bBeingFinished = false;
	Reviver = nullptr;
	Finisher = nullptr;
	CurrentHP = 1.0f;
	NextTeamCheckTime = Now + 1.0;
	UE_LOG(LogVectra, Log, TEXT("Downed: %s knocked down, bleed-out %.0f s (quick re-knock %d)"), *GetName(), BleedOutSeconds, QuickDownCount);

	StopLooting();
	HolsterWeapon();
	OnRep_Downed();
	OnRep_DownedAction();
	ForceNetUpdate();

	if (HasSutureKit())
	{
		ClientNotice(TEXT("You're down! Hold E to use your Quantum Suture Kit"));
	}
	else
	{
		ClientNotice(TEXT("You're down! A teammate can pick you up"));
	}
}

void AShooterCharacter::OnRep_Downed()
{
	if (UVectraMovementComponent* Move = Cast<UVectraMovementComponent>(GetCharacterMovement()))
	{
		// crawl: slow and no jumping (the movement component reads this)
		Move->DownedSpeedCap = bDowned ? 120.0f : 0.0f;
	}

	if (bDowned && IsLocallyControlled())
	{
		DoStopFiring();
		if (bInventoryOpen)
		{
			SetInventoryOpen(false);
		}
		CloseLockPanel();
		bHeroSelectOpen = false;
		bMapOpen = false;
		TechTreeLevel = 0;
	}

	// got up or died: we're no longer holding E on ourselves
	if (!bDowned && LocalHoldTarget.Get() == this)
	{
		LocalHoldTarget = nullptr;
	}

	BP_OnDownedChanged(bDowned);
}

void AShooterCharacter::OnRep_DownedAction()
{
	BP_OnDownedActionChanged(ReviveKind, bBeingFinished);
}

void AShooterCharacter::OnRep_HelpTarget()
{
	BP_OnHelpingDownedChanged(HelpTarget, bHelpIsFinish);
}

void AShooterCharacter::SetHelpTarget(AShooterCharacter* Target, bool bFinish)
{
	if (HelpTarget == Target && bHelpIsFinish == bFinish)
	{
		return;
	}
	HelpTarget = Target;
	bHelpIsFinish = Target ? bFinish : false;
	OnRep_HelpTarget();
	ForceNetUpdate();
}

void AShooterCharacter::ClearReviver()
{
	if (!HasAuthority())
	{
		return;
	}

	AShooterCharacter* Helper = Reviver.Get();
	Reviver = nullptr;
	ReviveProgress = 0.0f;
	if (ReviveKind != 0)
	{
		ReviveKind = 0;
		OnRep_DownedAction();
	}
	if (Helper && Helper != this && Helper->HelpTarget == this)
	{
		Helper->SetHelpTarget(nullptr, false);
	}
}

void AShooterCharacter::ClearFinisher()
{
	if (!HasAuthority())
	{
		return;
	}

	AShooterCharacter* Helper = Finisher.Get();
	Finisher = nullptr;
	FinishProgress = 0.0f;
	if (bBeingFinished)
	{
		bBeingFinished = false;
		OnRep_DownedAction();
	}
	if (Helper && Helper->HelpTarget == this)
	{
		Helper->SetHelpTarget(nullptr, false);
	}
}

void AShooterCharacter::StopHelping()
{
	if (!HasAuthority())
	{
		return;
	}

	// picking ourselves up with a Suture Kit
	if (Reviver.Get() == this)
	{
		ClearReviver();
	}

	if (AShooterCharacter* Target = HelpTarget)
	{
		if (Target->Reviver.Get() == this)
		{
			Target->ClearReviver();
		}
		if (Target->Finisher.Get() == this)
		{
			Target->ClearFinisher();
		}
	}
	SetHelpTarget(nullptr, false);
}

void AShooterCharacter::TickDowned(float DeltaSeconds)
{
	if (!bDowned || IsDead())
	{
		return;
	}

	const float RangeSq = FMath::Square(VectraDowned::HelpRange);

	// an enemy holding E on us: when the bar fills, we're done
	if (Finisher.IsValid() || bBeingFinished)
	{
		AShooterCharacter* Killer = Finisher.Get();
		const bool bFinishing = Killer && !Killer->IsDead() && !Killer->IsDowned() && !Killer->IsSleeping() &&
			FVector::DistSquared(Killer->GetActorLocation(), GetActorLocation()) < RangeSq;
		if (bFinishing)
		{
			FinishProgress = FMath::Min(1.0f, FinishProgress + DeltaSeconds / VectraDowned::FinishSeconds);
			if (FinishProgress >= 1.0f)
			{
				const APlayerState* PS = GetPlayerState();
				Killer->ClientNotice(FString::Printf(TEXT("You finished %s"), PS ? *PS->GetPlayerName() : TEXT("them")));
				ClientNotice(TEXT("You were finished off"));
				UE_LOG(LogVectra, Log, TEXT("Downed: %s was finished by %s"), *GetName(), *Killer->GetName());
				CurrentHP = 0.0f;
				Die();
				return;
			}
		}
		else
		{
			ClearFinisher();
		}
	}

	// someone (or our own Suture Kit) picking us up: the bleed-out pauses
	AShooterCharacter* Helper = Reviver.Get();
	bool bHelping = false;
	float ReviveSeconds = VectraDowned::TeammateReviveSeconds;
	if (Helper == this)
	{
		bHelping = HasSutureKit();
		ReviveSeconds = VectraDowned::SelfReviveSeconds;
	}
	else if (Helper)
	{
		bHelping = !Helper->IsDead() && !Helper->IsDowned() && !Helper->IsSleeping() &&
			FVector::DistSquared(Helper->GetActorLocation(), GetActorLocation()) < RangeSq;
		if (Helper->HasSutureKit())
		{
			ReviveSeconds /= VectraDowned::SutureKitReviveBonus;
		}
	}

	if (bHelping)
	{
		// Patch picks people up twice as fast (and himself too)
		ReviveSeconds /= FMath::Max(0.1f, UVectraAbilityComponent::GetReviveSpeedMultiplier(Helper));
		ReviveProgress = FMath::Min(1.0f, ReviveProgress + DeltaSeconds / ReviveSeconds);
		if (ReviveProgress >= 1.0f)
		{
			FinishRevive();
		}
		return;
	}

	// let go or walked away: start over
	if (Helper || ReviveProgress > 0.0f || ReviveKind != 0)
	{
		ClearReviver();
	}

	// nobody left standing to pick us up, and no kit of our own: the team is wiped, like Apex
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextTeamCheckTime)
	{
		NextTeamCheckTime = Now + 1.0;
		if (!HasStandingTeammate() && !HasSutureKit() && VectraDowned::CVarDownedTest.GetValueOnGameThread() == 0)
		{
			ClientNotice(TEXT("Nobody is left to pick you up"));
			UE_LOG(LogVectra, Log, TEXT("Downed: %s died, no teammate left standing"), *GetName());
			CurrentHP = 0.0f;
			Die();
			return;
		}
	}

	DownedHealth -= DeltaSeconds * (100.0f / FMath::Max(1.0f, BleedOutSeconds));
	if (DownedHealth <= 0.0f)
	{
		UE_LOG(LogVectra, Log, TEXT("Downed: %s bled out (%.0f s bleed-out)"), *GetName(), BleedOutSeconds);
		CurrentHP = 0.0f;
		Die();
	}
}

void AShooterCharacter::FinishRevive()
{
	AShooterCharacter* Helper = Reviver.Get();
	if (Helper == this)
	{
		// the Suture Kit is used up
		if (Inventory)
		{
			Inventory->RemoveItem(SutureKitItem, 1);
		}
		ClientNotice(TEXT("You patched yourself up"));
	}
	else if (Helper)
	{
		const APlayerState* PS = GetPlayerState();
		Helper->ClientNotice(FString::Printf(TEXT("You picked up %s"), PS ? *PS->GetPlayerName() : TEXT("your teammate")));
	}

	UE_LOG(LogVectra, Log, TEXT("Downed: %s picked up by %s"), *GetName(), Helper ? *Helper->GetName() : TEXT("nobody"));
	VectraSound::Broadcast(this, TEXT("Heal_Revived"), GetActorLocation());
	ClearReviver();
	ClearFinisher();

	bDowned = false;
	DownedHealth = 0.0f;
	LastRevivedTime = GetWorld()->GetTimeSeconds();
	CurrentHP = MaxHP * VectraDowned::ReviveHealthFraction;
	OnRep_Downed();
	OnDamaged.Broadcast(CurrentHP / MaxHP);
	ForceNetUpdate();
}

void AShooterCharacter::ServerStartRevive_Implementation(AShooterCharacter* Target)
{
	if (!Target || !Target->IsDowned() || Target->IsDead() || IsDead())
	{
		return;
	}

	// downed, holding E: Quantum Suture Kit
	if (Target == this)
	{
		if (!HasSutureKit())
		{
			ClientNotice(TEXT("You need a Quantum Suture Kit to get up on your own"));
			return;
		}
		if (Reviver.IsValid())
		{
			return;
		}
		Reviver = this;
		VectraSound::Broadcast(this, TEXT("Heal_Revive_Start"), GetActorLocation());
		ReviveProgress = 0.0f;
		ReviveKind = 2;
		OnRep_DownedAction();
		ForceNetUpdate();
		ClientNotice(TEXT("Using your Quantum Suture Kit... keep holding E"));
		return;
	}

	if (IsDowned() || FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(VectraDowned::HelpRange))
	{
		return;
	}

	// already holding E on someone else: let go of them first
	if (HelpTarget && HelpTarget != Target)
	{
		StopHelping();
	}

	if (AreTeammates(this, Target))
	{
		// teammates pick you up
		if (Target->Reviver.IsValid())
		{
			if (Target->Reviver.Get() != this)
			{
				ClientNotice(TEXT("Someone is already picking them up"));
			}
			return;
		}
		Target->Reviver = this;
		VectraSound::Broadcast(Target, TEXT("Heal_Revive_Start"), Target->GetActorLocation());
		Target->ReviveProgress = 0.0f;
		Target->ReviveKind = 1;
		Target->OnRep_DownedAction();
		Target->ForceNetUpdate();
		SetHelpTarget(Target, false);
		ClientNotice(TEXT("Picking up... keep holding E"));
	}
	else
	{
		// enemies finish you off
		if (Target->Finisher.IsValid())
		{
			return;
		}
		Target->Finisher = this;
		VectraSound::Broadcast(Target, TEXT("Body_Finisher_Start"), Target->GetActorLocation());
		Target->FinishProgress = 0.0f;
		Target->bBeingFinished = true;
		Target->OnRep_DownedAction();
		Target->ForceNetUpdate();
		SetHelpTarget(Target, true);
		Target->ClientNotice(TEXT("An enemy is finishing you!"));
	}
}

void AShooterCharacter::ServerStopRevive_Implementation()
{
	StopHelping();
}

// =====================================================================================
//  Vectra: armor, headshots, passives
// =====================================================================================

float AShooterCharacter::ModifyIncomingDamage(float Damage, FDamageEvent const& DamageEvent, AActor* DamageCauser)
{
	if (Damage <= 0.0f)
	{
		return Damage;
	}

	const AShooterProjectile* Projectile = Cast<AShooterProjectile>(DamageCauser);
	const bool bExplosive = VectraDamage::IsExplosive(DamageCauser);
	const bool bBullet = Projectile && !bExplosive;
	const bool bMelee = !Projectile && DamageCauser && DamageCauser->IsA<AShooterCharacter>();

	// which part of the body got hit (bullets only)
	int32 Region = 1; // 0 head, 1 chest, 2 legs
	if (bBullet && DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		const FString Bone = Point.HitInfo.BoneName.ToString().ToLower();
		if (Bone.Contains(TEXT("head")) || Bone.Contains(TEXT("neck")))
		{
			Region = 0;
		}
		else if (Bone.Contains(TEXT("thigh")) || Bone.Contains(TEXT("calf")) || Bone.Contains(TEXT("foot")) || Bone.Contains(TEXT("ball")))
		{
			Region = 2;
		}
		else if (Bone.IsEmpty())
		{
			// capsule hit: guess from height
			const float Z = Point.HitInfo.ImpactPoint.Z - GetActorLocation().Z;
			const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Region = Z > Half * 0.7f ? 0 : (Z < -Half * 0.2f ? 2 : 1);
		}
	}

	LastHitRegion = bBullet ? static_cast<uint8>(Region) : 1;

	// headshots hurt twice as much
	if (bBullet && Region == 0)
	{
		Damage *= 2.0f;
	}

	// armor: every worn piece that covers this hit chips in
	float Reduction = 0.0f;
	if (WearInventory)
	{
		for (int32 i = 0; i < WearInventory->GetSlots().Num(); ++i)
		{
			const FVectraArmorStats* Armor = VectraArmor::Find(WearInventory->GetSlot(i).ItemId);
			if (!Armor)
			{
				continue;
			}

			if (bExplosive)
			{
				Reduction += Armor->ExplosionReduction / 3.0f;
			}
			else if (bMelee)
			{
				Reduction += Armor->MeleeReduction / 3.0f;
			}
			else if (bBullet)
			{
				const bool bCovers = Armor->HeadOnly ? Region == 0 : Armor->WearSlot == Region;
				if (bCovers)
				{
					Reduction += Armor->BulletReduction;
				}
			}
			else
			{
				Reduction += Armor->BulletReduction / 3.0f;
			}
		}
	}
	Damage *= 1.0f - FMath::Clamp(Reduction, 0.0f, 0.8f);

	// Bulwark takes less from explosions
	if (bExplosive)
	{
		Damage *= UVectraAbilityComponent::GetExplosionDamageMultiplier(this);
	}

	return Damage;
}

void AShooterCharacter::ServerEquipArmor_Implementation(int32 Index)
{
	if (IsDead() || IsDowned() || !Inventory || !WearInventory)
	{
		return;
	}

	FVectraItemStack Stack = Inventory->GetSlot(Index);
	const FVectraArmorStats* Armor = VectraArmor::Find(Stack.ItemId);
	if (!Armor || !WearInventory->IsValidSlot(Armor->WearSlot))
	{
		return;
	}

	// swap with whatever is already worn there. Armor doesn't stack, so the two pieces just trade
	// places, and each keeps its own Loaded value (a chest piece's shield charge stays with it)
	const FVectraItemStack Worn = WearInventory->GetSlot(Armor->WearSlot);
	FVectraItemStack One(Stack.ItemId, 1);
	One.Loaded = Stack.Loaded;
	WearInventory->SetSlot(Armor->WearSlot, One);

	Stack.Quantity -= 1;
	if (Stack.Quantity <= 0)
	{
		Inventory->SetSlot(Index, Worn.IsEmpty() ? FVectraItemStack() : Worn);
		return;
	}
	Inventory->SetSlot(Index, Stack);

	if (!Worn.IsEmpty())
	{
		const int32 Left = Inventory->AddItem(Worn.ItemId, Worn.Quantity);
		if (Left > 0)
		{
			DropItemAtFeet(Worn.ItemId, Left);
		}
	}
}

void AShooterCharacter::ServerUnequipArmor_Implementation(int32 WearIndex)
{
	if (IsDead() || !Inventory || !WearInventory || !WearInventory->IsValidSlot(WearIndex))
	{
		return;
	}

	const FVectraItemStack Worn = WearInventory->GetSlot(WearIndex);
	if (Worn.IsEmpty())
	{
		return;
	}

	// single pieces move as they are, so a chest piece keeps its shield charge
	if (Worn.Quantity == 1)
	{
		if (!UVectraInventoryComponent::TransferSlot(WearInventory, WearIndex, Inventory))
		{
			ClientNotice(TEXT("Inventory full"));
		}
		return;
	}

	const int32 Left = Inventory->AddItem(Worn.ItemId, Worn.Quantity);
	if (Left >= Worn.Quantity)
	{
		ClientNotice(TEXT("Inventory full"));
		return;
	}

	FVectraItemStack Rest = Worn;
	Rest.Quantity = Left;
	if (Left <= 0)
	{
		Rest.Clear();
	}
	WearInventory->SetSlot(WearIndex, Rest);
}

// =====================================================================================
//  Vectra: locks
// =====================================================================================

AActor* AShooterCharacter::TraceForLockable(float Distance) const
{
	const FVector Start = GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + GetBaseAimRotation().Vector() * Distance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraLockTrace), false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Cast<IVectraLockable>(Hit.GetActor()))
	{
		return Hit.GetActor();
	}
	return nullptr;
}

bool AShooterCharacter::TryAttachHeldLock()
{
	if (!Inventory || SelectedHotbarSlot < 0)
	{
		return false;
	}

	const FName Held = Inventory->GetSlot(SelectedHotbarSlot).ItemId;
	if (Held != TEXT("key_lock") && Held != TEXT("code_lock"))
	{
		return false;
	}

	if (AActor* Target = TraceForLockable(300.0f))
	{
		ServerLockAction(Target, VectraLocks::Attach, FString());
	}
	else
	{
		ClientNotice_Implementation(TEXT("Look at a door or a storage box to put the lock on"));
	}
	return true;
}

void AShooterCharacter::DoLockMenu()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || IsDowned())
	{
		return;
	}

	if (LockPanelTarget.IsValid())
	{
		CloseLockPanel();
		return;
	}

	AActor* Target = TraceForLockable(300.0f);
	const IVectraLockable* Lockable = Cast<IVectraLockable>(Target);
	if (!Lockable || Lockable->GetLockVisual() == 0)
	{
		ClientNotice_Implementation(TEXT("Look at a door or box with a lock on it"));
		return;
	}

	OpenLockPanel(Target, false);
}

void AShooterCharacter::OpenLockPanel(AActor* Target, bool bSetCode)
{
	if (!Target || IsDead())
	{
		return;
	}

	if (bInventoryOpen)
	{
		SetInventoryOpen(false);
	}
	bHeroSelectOpen = false;
	bMapOpen = false;
	TechTreeLevel = 0;
	DoStopFiring();

	LockPanelTarget = Target;
	bLockPanelSetMode = bSetCode;
	RefreshMouseMode();
}

void AShooterCharacter::CloseLockPanel()
{
	LockPanelTarget = nullptr;
	bLockPanelSetMode = false;
	RefreshMouseMode();
}

void AShooterCharacter::ClientOpenLockPanel_Implementation(AActor* Target, bool bSetCode)
{
	OpenLockPanel(Target, bSetCode);
}

void AShooterCharacter::ServerLockAction_Implementation(AActor* Target, uint8 Action, const FString& Code)
{
	if (IsDowned())
	{
		return;
	}
	VectraLocks::HandleAction(Target, this, Action, Code.Left(8));
}

// =====================================================================================
//  Vectra: teams
// =====================================================================================

void AShooterCharacter::DoTeamInvite()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || IsDowned())
	{
		return;
	}

	// the player you're looking at, within 5 m
	const FVector Start = GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + GetBaseAimRotation().Vector() * 500.0f;

	FCollisionObjectQueryParams Objects(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraInviteTrace), false, this);
	FHitResult Hit;
	AShooterCharacter* Target = nullptr;
	if (GetWorld()->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity, Objects, FCollisionShape::MakeSphere(20.0f), Params))
	{
		Target = Cast<AShooterCharacter>(Hit.GetActor());
	}

	if (!Target || Target->IsDead() || !Target->IsPlayerControlled())
	{
		ClientNotice_Implementation(TEXT("Look at a player (within 5 m) and press T to invite them"));
		return;
	}

	ServerTeamInvite(Target);
}

void AShooterCharacter::ServerTeamInvite_Implementation(AShooterCharacter* Target)
{
	if (!Target || IsDead() || FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(700.0f))
	{
		return;
	}

	if (AVectraWorldState* World = AVectraWorldState::Get(this))
	{
		FString Message;
		World->Invite(this, Target, Message);
		if (!Message.IsEmpty())
		{
			ClientNotice(Message);
		}
	}
}

void AShooterCharacter::ServerTeamAccept_Implementation()
{
	if (AVectraWorldState* World = AVectraWorldState::Get(this))
	{
		FString Message;
		World->AcceptInvite(this, Message);
		if (!Message.IsEmpty())
		{
			ClientNotice(Message);
		}
	}
}

void AShooterCharacter::ServerTeamDecline_Implementation()
{
	if (AVectraWorldState* World = AVectraWorldState::Get(this))
	{
		World->DeclineInvite(this);
	}
}

void AShooterCharacter::ServerTeamLeave_Implementation()
{
	if (AVectraWorldState* World = AVectraWorldState::Get(this))
	{
		World->LeaveTeam(this);
	}
}

void AShooterCharacter::ServerCupboardAction_Implementation(uint8 Action)
{
	AVectraBuildingPiece* Cupboard = Cast<AVectraBuildingPiece>(LootingContainer);
	UVectraBuildingSubsystem* Buildings = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>();
	if (!Cupboard || !Buildings || IsDead())
	{
		return;
	}

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(this);
	if (!Buildings->IsAuthorizedOnCupboard(Cupboard, Id))
	{
		return;
	}

	if (Action == 0)
	{
		Cupboard->SetAuthorized(Id, false);
		ClientNotice(TEXT("You took yourself off the tool cupboard"));
		StopLooting();
	}
	else if (Action == 1)
	{
		Cupboard->ClearAuthorized();
		ClientNotice(TEXT("Tool cupboard list cleared"));
		StopLooting();
	}
}

// =====================================================================================
//  Vectra: characters and abilities
// =====================================================================================

void AShooterCharacter::DoTactical()
{
	UE_LOG(LogVectra, Log, TEXT("Input: Q (dead %d, downed %d, window %d, drone %d)"), (int32)IsDead(), (int32)IsDowned(), (int32)IsAnyWindowOpen(), (int32)bPilotingDrone);

	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead() || IsDowned() || IsAnyWindowOpen() || IsHoldingRevive())
	{
		return;
	}

	if (AbilityComponent)
	{
		if (AbilityComponent->GetHero() == VectraHeroes::None)
		{
			ClientNotice_Implementation(TEXT("Pick a character first"));
			SetHeroSelectOpen(true);
			return;
		}
		AbilityComponent->UseTactical();
	}
}

void AShooterCharacter::DoUltimate()
{
	UE_LOG(LogVectra, Log, TEXT("Input: Z (dead %d, downed %d, window %d, drone %d)"), (int32)IsDead(), (int32)IsDowned(), (int32)IsAnyWindowOpen(), (int32)bPilotingDrone);

	// Z again while flying the drone: back to your body
	if (bPilotingDrone)
	{
		if (AVectraReconDrone* Drone = PilotedDrone.Get())
		{
			Drone->RequestExit();
		}
		return;
	}

	if (IsDead() || IsDowned() || IsAnyWindowOpen() || !AbilityComponent)
	{
		return;
	}

	if (AbilityComponent->GetHero() == VectraHeroes::None)
	{
		ClientNotice_Implementation(TEXT("Pick a character first"));
		SetHeroSelectOpen(true);
		return;
	}
	AbilityComponent->UseUltimate();
}

void AShooterCharacter::DoPauseMenu()
{
	// Esc first closes whatever window is open, Rust-style; with nothing open it's the pause menu
	if (!bPauseMenuOpen && (bInventoryOpen || bHeroSelectOpen || bMapOpen || LockPanelTarget.IsValid()))
	{
		if (bInventoryOpen)
		{
			SetInventoryOpen(false);
		}
		if (bMapOpen)
		{
			SetMapOpen(false);
		}
		CloseLockPanel();
		bHeroSelectOpen = false;
		RefreshMouseMode();
		return;
	}
	SetPauseMenuOpen(!bPauseMenuOpen);
}

void AShooterCharacter::SetPauseMenuOpen(bool bOpen)
{
	// the game keeps running behind it (it's multiplayer); you just stop shooting
	if (bOpen)
	{
		DoStopFiring();
	}
	if (bPauseMenuOpen != bOpen)
	{
		VectraSound::Play2D(this, bOpen ? TEXT("UI_Panel_Open") : TEXT("UI_Panel_Close"));
	}
	bPauseMenuOpen = bOpen;
	RefreshMouseMode();
}

void AShooterCharacter::LeaveServer()
{
	bPauseMenuOpen = false;
	if (UVectraProfileSubsystem* Profile = UVectraProfileSubsystem::Get(this))
	{
		Profile->Save();
	}

	// "disconnect" sends a client back to the main menu (the default map); a host stops its server.
	// Logging off alive leaves a sleeper, same as closing the game.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->ConsoleCommand(TEXT("disconnect"));
	}
}

void AShooterCharacter::DoHeroSelect()
{
	if (bPilotingDrone)
	{
		return;
	}

	if (IsDead())
	{
		return;
	}
	SetHeroSelectOpen(!bHeroSelectOpen);
}

void AShooterCharacter::SetHeroSelectOpen(bool bOpen)
{
	if (bOpen)
	{
		if (bInventoryOpen)
		{
			SetInventoryOpen(false);
		}
		CloseLockPanel();
		DoStopFiring();
	}
	if (bHeroSelectOpen != bOpen && IsLocallyControlled())
	{
		VectraSound::Play2D(this, bOpen ? TEXT("UI_Panel_Open") : TEXT("UI_Panel_Close"));
	}
	bHeroSelectOpen = bOpen;
	if (bOpen)
	{
		bMapOpen = false;
		TechTreeLevel = 0;
	}
	RefreshMouseMode();
}

void AShooterCharacter::DoMap()
{
	if (bPilotingDrone || IsDead())
	{
		return;
	}
	SetMapOpen(!bMapOpen);
}

void AShooterCharacter::ClientOpenTechTree_Implementation(int32 BenchLevel)
{
	if (IsDead() || bPilotingDrone)
	{
		return;
	}
	if (bInventoryOpen)
	{
		SetInventoryOpen(false);
	}
	CloseLockPanel();
	bHeroSelectOpen = false;
	bMapOpen = false;
	DoStopFiring();
	TechTreeLevel = FMath::Clamp(BenchLevel, 1, 3);
	VectraSound::Play2D(this, TEXT("UI_Panel_Open"));
	RefreshMouseMode();
}

void AShooterCharacter::CloseTechTree()
{
	TechTreeLevel = 0;
	RefreshMouseMode();
}

void AShooterCharacter::SetMapOpen(bool bOpen)
{
	if (bOpen)
	{
		if (bInventoryOpen)
		{
			SetInventoryOpen(false);
		}
		CloseLockPanel();
		bHeroSelectOpen = false;
		TechTreeLevel = 0;
		DoStopFiring();
	}
	if (bMapOpen != bOpen && IsLocallyControlled())
	{
		VectraSound::Play2D(this, bOpen ? TEXT("UI_Map_Open") : TEXT("UI_Map_Close"));
	}
	bMapOpen = bOpen;
	RefreshMouseMode();
}

void AShooterCharacter::SetTeammateSpots(const TArray<FVectraTeammateSpot>& InSpots)
{
	if (HasAuthority())
	{
		TeammateSpots = InSpots;
	}
}

void AShooterCharacter::SetTeamPings(const TArray<FVectraMapPing>& InPings)
{
	if (HasAuthority())
	{
		TeamPings = InPings;
	}
}

void AShooterCharacter::ServerAddPing_Implementation(FVector_NetQuantize Location, uint8 Kind)
{
	if (AVectraWorldState* State = AVectraWorldState::Get(this))
	{
		State->AddPing(this, Location, Kind);
	}
}

void AShooterCharacter::ServerRemovePing_Implementation(int32 PingId)
{
	if (AVectraWorldState* State = AVectraWorldState::Get(this))
	{
		State->RemovePing(this, PingId);
	}
}

void AShooterCharacter::ServerPickHero_Implementation(uint8 Hero)
{
	if (IsDead() || IsDowned())
	{
		return;
	}

	if (AVectraWorldState* World = AVectraWorldState::Get(this))
	{
		FString Message;
		World->SetHero(UVectraBuildingSubsystem::GetPlayerId(this), Hero, Message);
		if (!Message.IsEmpty())
		{
			ClientNotice(Message);
		}
	}
}

void AShooterCharacter::SyncHeroFromWorldState()
{
	if (!HasAuthority() || !AbilityComponent)
	{
		return;
	}

	if (const AVectraWorldState* World = AVectraWorldState::Get(this))
	{
		const uint8 Hero = World->GetHero(UVectraBuildingSubsystem::GetPlayerId(this));
		if (Hero != AbilityComponent->GetHero())
		{
			AbilityComponent->SetHero(Hero);
		}
	}
}

void AShooterCharacter::ClientShowMarkers_Implementation(const TArray<FVector_NetQuantize>& Locations, uint8 Kind, float Duration)
{
	const double Expires = GetWorld()->GetTimeSeconds() + Duration;
	for (const FVector_NetQuantize& Location : Locations)
	{
		FVectraMarker Marker;
		Marker.Location = Location;
		Marker.Kind = Kind;
		Marker.Expires = Expires;
		Markers.Add(Marker);
	}

	// keep the list small
	if (Markers.Num() > 64)
	{
		Markers.RemoveAt(0, Markers.Num() - 64);
	}
}

void AShooterCharacter::GetActiveMarkers(TArray<TPair<FVector, uint8>>& Out) const
{
	Out.Reset();
	for (const FVectraMarker& Marker : Markers)
	{
		Out.Emplace(Marker.Location, Marker.Kind);
	}
}

// =====================================================================================
//  Vectra: windows and the mouse
// =====================================================================================

bool AShooterCharacter::IsAnyWindowOpen() const
{
	if (bInventoryOpen || bHeroSelectOpen || bMapOpen || bPauseMenuOpen || LockPanelTarget.IsValid() || TechTreeLevel > 0)
	{
		return true;
	}

	// the death screen, while we still have to pick where to wake up
	return IsDead() && RespawnOptions.Num() > 0 && !bRespawnRequested;
}

void AShooterCharacter::RefreshMouseMode()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	const bool bWantUI = IsAnyWindowOpen();
	if (bWantUI == bMouseModeUI)
	{
		return;
	}
	bMouseModeUI = bWantUI;

	PC->SetShowMouseCursor(bWantUI);
	if (bWantUI)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetIgnoreLookInput(true);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->ResetIgnoreLookInput();
	}
}

AVectraLootContainer* AShooterCharacter::GetLootingContainer() const
{
	return Cast<AVectraLootContainer>(LootingContainer);
}

UVectraInventoryComponent* AShooterCharacter::GetLootingInventory() const
{
	if (!LootingContainer)
	{
		return nullptr;
	}

	if (const AVectraLootContainer* Container = Cast<AVectraLootContainer>(LootingContainer))
	{
		return Container->GetInventory();
	}

	if (const AVectraBuildingPiece* Piece = Cast<AVectraBuildingPiece>(LootingContainer))
	{
		return Piece->GetUpkeepInventory();
	}

	return LootingContainer->FindComponentByClass<UVectraInventoryComponent>();
}

FText AShooterCharacter::GetLootingTitle() const
{
	if (!LootingContainer)
	{
		return FText::GetEmpty();
	}

	if (const AVectraBuildingPiece* Piece = Cast<AVectraBuildingPiece>(LootingContainer))
	{
		if (UVectraBuildingSubsystem* Buildings = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>())
		{
			return FText::FromString(FString::Printf(TEXT("TOOL CUPBOARD\n%s"), *Buildings->DescribeUpkeep(Piece->BuildingId)));
		}
		return FText::FromString(TEXT("TOOL CUPBOARD"));
	}

	if (const AVectraLootContainer* Container = Cast<AVectraLootContainer>(LootingContainer))
	{
		return Container->GetContainerTitle();
	}

	return FText::FromString(TEXT("CONTAINER"));
}

// =====================================================================================
//  Vectra: Warden's recon drone, dev cheats
// =====================================================================================

void AShooterCharacter::SetPilotedDrone(AVectraReconDrone* Drone)
{
	APlayerController* PC = Cast<APlayerController>(GetController());

	if (Drone)
	{
		if (bPilotingDrone && PilotedDrone.Get() == Drone)
		{
			return;
		}

		PilotedDrone = Drone;
		bPilotingDrone = true;

		// the body stops turning with the mouse; the mouse now steers the drone
		bUseControllerRotationYaw = false;
		if (PC)
		{
			PrePilotRotation = PC->GetControlRotation();
			// the server's view target also decides what gets sent to this player, so set it there too
			PC->SetViewTargetWithBlend(Drone, 0.25f);
		}

		if (IsLocallyControlled())
		{
			DoStopFiring();
			if (bInventoryOpen)
			{
				SetInventoryOpen(false);
			}
			CloseLockPanel();
			bHeroSelectOpen = false;
			bMapOpen = false;
			TechTreeLevel = 0;
		}
		if (HasAuthority())
		{
			StopLooting();
		}
		return;
	}

	if (!bPilotingDrone)
	{
		return;
	}

	bPilotingDrone = false;
	PilotedDrone = nullptr;
	bUseControllerRotationYaw = true;

	if (PC)
	{
		if (IsLocallyControlled())
		{
			// look the way you were looking before you took off
			PC->SetControlRotation(PrePilotRotation);
		}
		PC->SetViewTargetWithBlend(this, 0.25f);
	}
}

void AShooterCharacter::VectraHero(int32 Hero)
{
	if (!VectraHeroes::IsValid(static_cast<uint8>(Hero)))
	{
		ClientNotice_Implementation(TEXT("VectraHero 1 Vex, 2 Warden, 3 Bulwark, 4 Patch, 5 Forge"));
		return;
	}
	ServerPickHero(static_cast<uint8>(Hero));
}

void AShooterCharacter::VectraCooldowns()
{
	ServerDevResetCooldowns();
}

void AShooterCharacter::ServerDevResetCooldowns_Implementation()
{
#if !UE_BUILD_SHIPPING
	if (AbilityComponent)
	{
		AbilityComponent->DevResetCooldowns();
		ClientNotice(TEXT("Abilities ready"));
	}
#endif
}

// =====================================================================================
//  Vectra: sleepers
// =====================================================================================

void AShooterCharacter::EnterSleep(const FString& InPlayerId, const FString& InPlayerName)
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}

	// we were holding E on someone: let go
	StopHelping();

	SleeperId = InPlayerId;
	SleeperName = InPlayerName;
	bSleeping = true;
	bGaveStarterKit = true;   // waking up doesn't hand out a second kit

	// logging off while downed doesn't save you: you die on the spot, like a killed sleeper
	// (no combat-logging; the sleeper id above makes Die() forget the save we just captured)
	if (bDowned)
	{
		CurrentHP = 0.0f;
		Die();
		return;
	}

	// let go of anything that needs a player
	if (AVectraReconDrone* Drone = PilotedDrone.Get())
	{
		Drone->EndDrone();
	}
	StopLooting();

	// no controller from here on: keep the body falling/landing, and lie low until the art is in
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bRunPhysicsWithNoController = true;
		Move->StopMovementImmediately();
	}
	Crouch();

	OnRep_Sleeping();
	ForceNetUpdate();
}

void AShooterCharacter::WakeUp()
{
	if (!HasAuthority() || !bSleeping)
	{
		return;
	}

	bSleeping = false;
	bWokeFromSleep = true;
	SleeperId.Reset();
	SleeperName.Reset();
	UnCrouch();
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bRunPhysicsWithNoController = false;
	}

	OnRep_Sleeping();
	ForceNetUpdate();
}

void AShooterCharacter::OnRep_Sleeping()
{
	BP_OnSleepingChanged(bSleeping);
}

AShooterCharacter* AShooterCharacter::FindSleeper(const UWorld* World, const FString& PlayerId)
{
	if (!World || PlayerId.IsEmpty())
	{
		return nullptr;
	}

	for (TActorIterator<AShooterCharacter> It(World); It; ++It)
	{
		if (It->bSleeping && !It->IsDead() && !It->IsActorBeingDestroyed() && It->SleeperId == PlayerId)
		{
			return *It;
		}
	}
	return nullptr;
}

void AShooterCharacter::PlayHitSounds(float HealthDamage, float ShieldBefore, AController* By, AActor* Causer, bool bWentDown, bool bKilled)
{
	const FVector At = GetActorLocation();
	const bool bHead = LastHitRegion == 0;
	const bool bBullet = Cast<AShooterProjectile>(Causer) != nullptr && !VectraDamage::IsExplosive(Causer);
	const float ShieldAfter = WearInventory ? VectraShields::GetShield(WearInventory) : 0.0f;
	const bool bShieldHit = ShieldBefore > ShieldAfter + 0.01f;
	const bool bShieldBroke = bShieldHit && ShieldAfter <= 0.01f;

	// what everyone nearby hears from the body
	if (bShieldBroke)
	{
		VectraSound::Broadcast(this, TEXT("Shield_Break"), At);
	}
	else if (bShieldHit)
	{
		VectraSound::Broadcast(this, TEXT("Shield_Hit"), At);
	}
	if (HealthDamage > 0.0f)
	{
		if (bBullet)
		{
			VectraSound::Broadcast(this, bHead ? TEXT("Impact_Head") : TEXT("Impact_Flesh"), At + FVector(0.f, 0.f, bHead ? 60.f : 0.f));
		}
		if (!bKilled && !bWentDown)
		{
			VectraSound::Broadcast(this, TEXT("Body_Hurt"), At);
		}
	}
	if (bWentDown)
	{
		VectraSound::Broadcast(this, TEXT("Body_Downed"), At);
	}

	// the shooter's hit marker (2D, only they hear it)
	const APawn* Shooter = By ? By->GetPawn() : nullptr;
	if (Shooter && Shooter != this)
	{
		FName Marker = TEXT("Hit_Marker");
		if (bKilled)
		{
			Marker = TEXT("Hit_Kill");
		}
		else if (bWentDown)
		{
			Marker = TEXT("Hit_Downed");
		}
		else if (bShieldBroke)
		{
			Marker = TEXT("Hit_ShieldBreak");
		}
		else if (bHead && HealthDamage > 0.0f)
		{
			Marker = TEXT("Hit_Headshot");
		}
		else if (bShieldHit && HealthDamage <= 0.0f)
		{
			Marker = TEXT("Hit_Shield");
		}
		VectraSound::SendTo(Cast<APlayerController>(By), Marker);
	}

	// the victim: a thump so you know you're taking damage even without seeing it
	if (HealthDamage > 0.0f || bShieldHit)
	{
		VectraSound::SendTo(Cast<APlayerController>(GetController()), bShieldHit && HealthDamage <= 0.0f ? TEXT("Hit_TakenShield") : TEXT("Hit_Taken"));
	}
}

FName AShooterCharacter::GetContainerSound(const AActor* Container, bool bOpen)
{
	if (Cast<AVectraStorageBox>(Container))
	{
		return bOpen ? TEXT("Box_Open") : TEXT("Box_Close");
	}
	if (Cast<AVectraFurnace>(Container))
	{
		return bOpen ? TEXT("Furnace_Open") : TEXT("Furnace_Close");
	}
	if (const AVectraLootContainer* Loot = Cast<AVectraLootContainer>(Container))
	{
		switch (Loot->ContainerType)
		{
		case EVectraContainerType::DeathBag:     return bOpen ? FName(TEXT("Loot_Open_Bag")) : FName();
		case EVectraContainerType::MilitaryCrate:
		case EVectraContainerType::EliteCrate:
		case EVectraContainerType::LockedCrate:
		case EVectraContainerType::AirdropCrate: return bOpen ? TEXT("Loot_Open_Military") : TEXT("Loot_Close_Military");
		default:                                 return bOpen ? TEXT("Loot_Open_Crate") : TEXT("Loot_Close_Crate");
		}
	}
	return bOpen ? TEXT("Loot_Open") : TEXT("Loot_Close");
}
