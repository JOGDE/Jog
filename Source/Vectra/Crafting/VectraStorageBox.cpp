// Vectra - small and large wooden storage boxes: lockable, pick up with the hammer when empty

#include "Crafting/VectraStorageBox.h"
#include "Audio/VectraSound.h"
#include "Crafting/VectraPropKit.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

using C = EVectraPropColor;

AVectraStorageBox::AVectraStorageBox()
{
	ContainerType = EVectraContainerType::Storage;
	bDestroyWhenEmpty = false;
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	SetNetUpdateFrequency(2.f);

	// the crate cube root stays as an invisible anchor; colliders and shapes hang off it
	Mesh->SetVisibility(false);
	Mesh->SetHiddenInGame(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Inventory->NumSlots = SmallSlots;

	Art = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Art"));
	Art->SetupAttachment(RootComponent);
	Art->SetVisibility(false);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVectraStorageBox::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVectraStorageBox, BoxSize);
	DOREPLIFETIME(AVectraStorageBox, Health);
	DOREPLIFETIME(AVectraStorageBox, LockVisual);
}

void AVectraStorageBox::InitDeployed(int32 Variant, const FString& PlacerId)
{
	BoxSize = Variant != 0 ? 1 : 0;
	Inventory->NumSlots = IsLarge() ? LargeSlots : SmallSlots;
	Health = GetDeployMaxHealth();
	if (!PlacerId.IsEmpty())
	{
		OwnerId = PlacerId;
	}
}

FText AVectraStorageBox::GetContainerTitle() const
{
	return FText::FromString(IsLarge() ? TEXT("Large Wooden Box") : TEXT("Small Wooden Box"));
}

FText AVectraStorageBox::GetInteractPrompt() const
{
	FString Text = FString::Printf(TEXT("[E] Open %s"), *GetContainerTitle().ToString());
	switch (LockVisual)
	{
	case 1: Text += TEXT("  (key lock)  [L] lock menu"); break;
	case 2: Text += TEXT("  (code lock, open)  [L] lock menu"); break;
	case 3: Text += TEXT("  (code lock, locked)  [L] lock menu"); break;
	default: break;
	}
	return FText::FromString(Text);
}

void AVectraStorageBox::OnInteract(AShooterCharacter* User)
{
	if (!User || !HasAuthority())
	{
		return;
	}

	if (!VectraLocks::CanPass(Lock, User))
	{
		if (Lock.Type == VectraLocks::Code)
		{
			User->ClientOpenLockPanel(this, false);
		}
		else
		{
			User->ClientNotice(TEXT("It's locked: you need the key"));
		}
		return;
	}

	User->StartLooting(this);
}

// =====================================================================================
//  Locks
// =====================================================================================

void AVectraStorageBox::OnLockChanged()
{
	LockVisual = VectraLocks::GetVisual(Lock);
	OnRep_LockVisual();
	ForceNetUpdate();
}

void AVectraStorageBox::OnRep_LockVisual()
{
	const FVector Front = IsLarge() ? FVector(33.f, 0.f, 40.f) : FVector(23.f, 0.f, 22.f);
	VectraLocks::UpdateLockMesh(this, RootComponent, LockMesh, Front, LockVisual);
}

bool AVectraStorageBox::CanAttachLock(const AShooterCharacter* User, FString& OutReason) const
{
	const UVectraBuildingSubsystem* Buildings = GetWorld() ? GetWorld()->GetSubsystem<UVectraBuildingSubsystem>() : nullptr;
	if (Buildings && Buildings->IsBuildingBlocked(GetActorLocation(), UVectraBuildingSubsystem::GetPlayerId(User)))
	{
		OutReason = TEXT("Building blocked: someone else's tool cupboard");
		return false;
	}
	return true;
}

// =====================================================================================
//  Deployable
// =====================================================================================

bool AVectraStorageBox::CanPickUp(FText& OutReason) const
{
	if (Lock.HasLock())
	{
		OutReason = FText::FromString(TEXT("Take the lock off first (L)"));
		return false;
	}
	if (GetInventory() && !GetInventory()->IsEmpty())
	{
		OutReason = FText::FromString(TEXT("Empty the box first"));
		return false;
	}
	return true;
}

float AVectraStorageBox::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	const float Taken = VectraDeploy::ScaleDamage(Damage, DamageCauser);
	Health -= Taken;
	if (Health <= 0.f)
	{
		Break();
	}
	return Taken;
}

void AVectraStorageBox::Break()
{
	VectraSound::Broadcast(this, TEXT("Build_Collapse_Wood"), GetActorLocation());
	VectraDeploy::DropContents(this, GetInventory(), GetContainerTitle().ToString());
	Destroy();
}

void AVectraStorageBox::ScheduleSupportCheck()
{
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(SupportTimer, this, &AVectraStorageBox::CheckSupport, 0.5f, false);
	}
}

void AVectraStorageBox::CheckSupport()
{
	if (!VectraDeploy::HasSupport(this))
	{
		Break();
	}
}

// =====================================================================================
//  Look: plank box with metal corners (small) or a long chest with a hinged lid (large)
// =====================================================================================

void AVectraStorageBox::ApplyLook()
{
	if (bPropBuilt)
	{
		return;
	}
	bPropBuilt = true;

	const FVector Size = IsLarge() ? FVector(64.f, 110.f, 60.f) : FVector(44.f, 64.f, 36.f);
	FVectraPropKit::AddCollider(this, RootComponent, FVector(0, 0, Size.Z * 0.5f), Size);

	if (UStaticMesh* ArtModel = ArtMesh.LoadSynchronous())
	{
		Art->SetStaticMesh(ArtModel);
		Art->SetVisibility(true);
		return;
	}

	FVectraPropKit K(this, RootComponent, Parts);

	// body: horizontal planks on every side
	const int32 Rows = IsLarge() ? 5 : 3;
	const float RowH = Size.Z / Rows;
	for (int32 i = 0; i < Rows; ++i)
	{
		const float Z = RowH * (i + 0.5f);
		const C Wood = (i % 2) ? C::WoodGrey : C::Wood;
		K.Box(Wood, FVector(Size.X * 0.5f - 1.5f, 0, Z), FVector(3, Size.Y, RowH - 1.f));
		K.Box(Wood, FVector(-Size.X * 0.5f + 1.5f, 0, Z), FVector(3, Size.Y, RowH - 1.f));
		K.Box(Wood, FVector(0, Size.Y * 0.5f - 1.5f, Z), FVector(Size.X - 6.f, 3, RowH - 1.f));
		K.Box(Wood, FVector(0, -Size.Y * 0.5f + 1.5f, Z), FVector(Size.X - 6.f, 3, RowH - 1.f));
	}
	K.Box(C::WoodDark, FVector(0, 0, 1.5f), FVector(Size.X - 2.f, Size.Y - 2.f, 3.f));     // floor

	// lid
	K.Box(C::WoodDark, FVector(0, 0, Size.Z + 2.f), FVector(Size.X + 2.f, Size.Y + 2.f, 4.f));
	K.Box(C::Wood, FVector(0, 0, Size.Z + 4.5f), FVector(Size.X - 6.f, Size.Y - 6.f, 1.f));

	// metal corner brackets and straps
	for (const float SX : { -1.f, 1.f })
	{
		for (const float SY : { -1.f, 1.f })
		{
			K.Box(C::Rust, FVector(SX * (Size.X * 0.5f - 1.f), SY * (Size.Y * 0.5f - 1.f), Size.Z * 0.5f), FVector(5, 5, Size.Z + 2.f));
		}
	}
	for (const float Y : { -Size.Y * 0.3f, Size.Y * 0.3f })
	{
		K.Box(C::RustDark, FVector(Size.X * 0.5f + 0.6f, Y, Size.Z * 0.5f), FVector(1.f, 6.f, Size.Z));
		K.Box(C::RustDark, FVector(0, Y, Size.Z + 4.6f), FVector(Size.X + 3.f, 6.f, 1.f));
	}

	// handles on the short sides
	for (const float SY : { -1.f, 1.f })
	{
		K.Box(C::Black, FVector(0, SY * (Size.Y * 0.5f + 2.f), Size.Z * 0.65f), FVector(16.f, 2.f, 3.f));
	}

	if (IsLarge())
	{
		// hinges at the back
		for (const float Y : { -Size.Y * 0.35f, Size.Y * 0.35f })
		{
			K.Cyl(C::Steel, FVector(-Size.X * 0.5f - 1.f, Y, Size.Z), FVector(4.f, 4.f, 12.f), FRotator(0, 0, 90));
		}
	}

	OnRep_LockVisual();
}
