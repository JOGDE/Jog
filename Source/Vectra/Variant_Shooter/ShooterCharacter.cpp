// Copyright Epic Games, Inc. All Rights Reserved.
// Vectra: multiplayer weapons/health and smooth patterned recoil.

#include "ShooterCharacter.h"
#include "ShooterWeapon.h"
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
#include "UI/SVectraGameHUD.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerState.h"
#include "Combat/VectraAbilityComponent.h"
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
	DOREPLIFETIME_CONDITION(AShooterCharacter, RespawnOptions, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AShooterCharacter, PendingInviteFrom, COND_OwnerOnly);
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

		// first person arms animation for the current weapon
		if (CurrentWeapon && GetFirstPersonMesh()->GetAnimClass() != CurrentWeapon->GetFirstPersonAnimInstanceClass())
		{
			GetFirstPersonMesh()->SetAnimInstanceClass(CurrentWeapon->GetFirstPersonAnimInstanceClass());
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
		EnhancedInputComponent->BindAction(VectraInventoryAction, ETriggerEvent::Started, this, &AShooterCharacter::DoToggleInventory);

		for (int32 i = 0; i < VectraHotbarActions.Num(); ++i)
		{
			EnhancedInputComponent->BindAction(VectraHotbarActions[i], ETriggerEvent::Started, this, &AShooterCharacter::DoSelectHotbar, i);
		}

		// Building
		EnhancedInputComponent->BindAction(VectraBuildCycleAction, ETriggerEvent::Started, this, &AShooterCharacter::DoBuildCycle);
		EnhancedInputComponent->BindAction(VectraBuildRotateAction, ETriggerEvent::Started, this, &AShooterCharacter::DoBuildRotate);

		// Characters, locks and teams
		EnhancedInputComponent->BindAction(VectraTacticalAction, ETriggerEvent::Started, this, &AShooterCharacter::DoTactical);
		EnhancedInputComponent->BindAction(VectraUltimateAction, ETriggerEvent::Started, this, &AShooterCharacter::DoUltimate);
		EnhancedInputComponent->BindAction(VectraHeroSelectAction, ETriggerEvent::Started, this, &AShooterCharacter::DoHeroSelect);
		EnhancedInputComponent->BindAction(VectraLockMenuAction, ETriggerEvent::Started, this, &AShooterCharacter::DoLockMenu);
		EnhancedInputComponent->BindAction(VectraTeamInviteAction, ETriggerEvent::Started, this, &AShooterCharacter::DoTeamInvite);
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
	Damage = ModifyIncomingDamage(Damage, DamageEvent, DamageCauser);
	LastDamageTime = GetWorld()->GetTimeSeconds();

	// already down: hits drain the bleed-out pool (100-HP scale)
	if (bDowned)
	{
		DownedHealth -= Damage * 100.0f / MaxHP;
		if (DownedHealth <= 0.0f)
		{
			CurrentHP = 0.0f;
			Die();
		}
		return Damage;
	}

	// Reduce HP
	CurrentHP -= Damage;

	// Have we depleted HP? Players on a team go down first, everyone else dies
	if (CurrentHP <= 0.0f)
	{
		if (ShouldGoDowned())
		{
			EnterDowned();
		}
		else
		{
			Die();
		}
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
		Super::DoAim(Yaw, Pitch);
	}
}

void AShooterCharacter::DoMove(float Right, float Forward)
{
	// only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoMove(Right, Forward);
	}
}

void AShooterCharacter::DoJumpStart()
{
	// only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoJumpStart();
	}
}

void AShooterCharacter::DoJumpEnd()
{
	// only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoJumpEnd();
	}
}

void AShooterCharacter::DoStartFiring()
{
	if (IsDead() || IsDowned() || IsAnyWindowOpen())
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
	// make sure everyone sees us dead, even when we bled out while downed
	CurrentHP = FMath::Min(CurrentHP, 0.0f);
	if (bDowned)
	{
		bDowned = false;
		Reviver = nullptr;
		ReviveProgress = 0.0f;
		OnRep_Downed();
	}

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
		VectraInventoryContext->MapKey(VectraBuildCycleAction, EKeys::Q);
		VectraInventoryContext->MapKey(VectraBuildCycleAction, EKeys::RightMouseButton);
		VectraInventoryContext->MapKey(VectraBuildRotateAction, EKeys::R);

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

	// a downed player in front of you can be picked up
	FocusedDowned = nullptr;
	if (!Target && !IsDead() && !IsDowned() && !bInventoryOpen)
	{
		const FVector View = GetPawnViewLocation();
		const FVector Dir = GetBaseAimRotation().Vector();
		for (TActorIterator<AShooterCharacter> It(GetWorld()); It; ++It)
		{
			AShooterCharacter* Other = *It;
			if (Other == this || !Other->IsDowned())
			{
				continue;
			}

			const FVector To = Other->GetActorLocation() - View;
			if (To.SizeSquared() < FMath::Square(260.0f) && FVector::DotProduct(To.GetSafeNormal(), Dir) > 0.6f)
			{
				FocusedDowned = Other;
				const APlayerState* PS = Other->GetPlayerState();
				InteractPromptText = FText::FromString(FString::Printf(TEXT("[E] Pick up %s  (stay close)"), PS ? *PS->GetPlayerName() : TEXT("player")));
				break;
			}
		}
	}
}

void AShooterCharacter::DoInteract()
{
	if (IsDead())
	{
		return;
	}

	// E while looting closes the container
	if (bInventoryOpen && LootingContainer)
	{
		SetInventoryOpen(false);
		return;
	}

	if (IsDowned())
	{
		return;
	}

	if (FocusedInteractable.IsValid())
	{
		ServerInteract(FocusedInteractable.Get());
	}
	else if (FocusedDowned.IsValid())
	{
		ServerStartRevive(FocusedDowned.Get());
	}
}

void AShooterCharacter::DoToggleInventory()
{
	if (IsDead() || IsDowned())
	{
		return;
	}

	// Tab also closes the keypad and the character select
	if (LockPanelTarget.IsValid() || bHeroSelectOpen)
	{
		CloseLockPanel();
		bHeroSelectOpen = false;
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

	// the server doesn't get OnRep for its own players
	OnRep_LootingContainer();
}

void AShooterCharacter::StopLooting()
{
	if (!HasAuthority() || !LootingContainer)
	{
		return;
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
	if (IsDead() || IsDowned())
	{
		return;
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
		const bool bSwitching = !CurrentWeapon || CurrentWeapon->GetClass() != WantedClass || EquippedSlot != SelectedHotbarSlot || CurrentWeapon->GetGunItem() != WantedItem;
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
			CurrentWeapon->ApplyGunStats(WantedItem);   // magazine, fire rate, damage and recoil pattern of this gun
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
	if (BuildComponent && !bInventoryOpen)
	{
		BuildComponent->HandleCycle();
	}
}

void AShooterCharacter::DoBuildRotate()
{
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
	Inventory->AddItem(TEXT("rifle"), 1);
	Inventory->AddItem(TEXT("rifle_ammo"), 120);
	Inventory->AddItem(TEXT("pistol_ammo"), 60);
	Inventory->AddItem(TEXT("shotgun_shells"), 32);
	Inventory->AddItem(TEXT("small_box"), 1);
	Inventory->AddItem(TEXT("sleeping_bag"), 1);
	Inventory->AddItem(TEXT("code_lock"), 1);
	Inventory->AddItem(TEXT("key_lock"), 1);
	Inventory->AddItem(TEXT("bandage"), 3);
	Inventory->AddItem(TEXT("medical_syringe"), 2);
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
		if (UVectraSaveSubsystem* Save = GetWorld()->GetSubsystem<UVectraSaveSubsystem>())
		{
			Save->RestorePlayer(this);
		}

		// an invite that arrived while dead still shows
		if (const AVectraWorldState* State = AVectraWorldState::Get(this))
		{
			PendingInviteFrom = State->GetPendingInviter(UVectraBuildingSubsystem::GetPlayerId(this));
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
