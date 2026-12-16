// Vectra - key locks and code locks for doors and storage boxes

#include "Building/VectraLock.h"
#include "Audio/VectraSound.h"
#include "Building/VectraBuildingSubsystem.h"
#include "World/VectraWorldState.h"
#include "Inventory/VectraInventoryComponent.h"
#include "ShooterCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"

uint8 VectraLocks::GetVisual(const FVectraLockState& Lock)
{
	switch (Lock.Type)
	{
	case Key:  return 1;
	case Code: return Lock.bLocked ? 3 : 2;
	default:   return 0;
	}
}

static bool HasKey(const AShooterCharacter* User, int32 KeyId)
{
	const UVectraInventoryComponent* Inventory = User ? User->GetInventory() : nullptr;
	if (!Inventory || KeyId == 0)
	{
		return false;
	}
	for (const FVectraItemStack& Stack : Inventory->GetSlots())
	{
		if (Stack.ItemId == TEXT("door_key") && Stack.Loaded == KeyId)
		{
			return true;
		}
	}
	return false;
}

bool VectraLocks::IsAuthorized(const FVectraLockState& Lock, const AShooterCharacter* User)
{
	if (!User || !Lock.HasLock())
	{
		return true;
	}

	if (Lock.Type == Key)
	{
		return HasKey(User, Lock.KeyId);
	}

	const FString Id = UVectraBuildingSubsystem::GetPlayerId(User);
	if (Lock.Authorized.Contains(Id))
	{
		return true;
	}

	// the owner's team is always let in
	const AVectraWorldState* State = AVectraWorldState::Get(User);
	return State && State->AreTeammates(Lock.OwnerId, Id);
}

bool VectraLocks::CanPass(const FVectraLockState& Lock, const AShooterCharacter* User)
{
	if (!Lock.HasLock() || !Lock.bLocked)
	{
		return true;
	}
	return IsAuthorized(Lock, User);
}

static bool IsValidCode(const FString& Code)
{
	if (Code.Len() != 4)
	{
		return false;
	}
	for (const TCHAR C : Code)
	{
		if (C < '0' || C > '9')
		{
			return false;
		}
	}
	return true;
}

void VectraLocks::HandleAction(AActor* Target, AShooterCharacter* User, uint8 Action, const FString& Code)
{
	IVectraLockable* Lockable = Cast<IVectraLockable>(Target);
	if (!Lockable || !User || User->IsDead() || !User->GetInventory())
	{
		return;
	}

	if (FVector::Dist(Target->GetActorLocation(), User->GetPawnViewLocation()) > 400.f)
	{
		return;
	}

	FVectraLockState& Lock = Lockable->GetLockState();
	const FString Id = UVectraBuildingSubsystem::GetPlayerId(User);
	UVectraInventoryComponent* Inventory = User->GetInventory();

	switch (Action)
	{
	case Attach:
	{
		if (Lock.HasLock())
		{
			User->ClientNotice(TEXT("It already has a lock"));
			return;
		}

		FString Reason;
		if (!Lockable->CanAttachLock(User, Reason))
		{
			User->ClientNotice(Reason);
			return;
		}

		const int32 Slot = User->GetSelectedHotbarSlot();
		const FName Held = Slot >= 0 ? Inventory->GetSlot(Slot).ItemId : NAME_None;
		if (Held != TEXT("key_lock") && Held != TEXT("code_lock"))
		{
			return;
		}

		Inventory->RemoveItem(Held, 1);
		VectraSound::Broadcast(Target, TEXT("Lock_Attach"), Target->GetActorLocation());
		Lock = FVectraLockState();
		Lock.OwnerId = Id;
		Lock.Authorized.Add(Id);

		if (Held == TEXT("key_lock"))
		{
			Lock.Type = Key;
			Lock.bLocked = true;
			Lock.KeyId = FMath::RandRange(1, MAX_int32 - 1);

			FVectraItemStack KeyStack(TEXT("door_key"), 1);
			KeyStack.Loaded = Lock.KeyId;
			bool bPlaced = false;
			for (int32 i = 0; i < Inventory->GetSlots().Num(); ++i)
			{
				if (Inventory->GetSlot(i).IsEmpty())
				{
					Inventory->SetSlot(i, KeyStack);
					bPlaced = true;
					break;
				}
			}
			User->ClientNotice(bPlaced ? TEXT("Key lock placed: you got the key") : TEXT("Key lock placed, but your inventory was full (no key!)"));
		}
		else
		{
			Lock.Type = VectraLocks::Code;
			Lock.bLocked = false;
			User->ClientNotice(TEXT("Code lock placed: set a 4 digit code"));
			User->ClientOpenLockPanel(Target, true);
		}
		break;
	}

	case SubmitCode:
	{
		if (Lock.Type != VectraLocks::Code)
		{
			return;
		}
		if (!Lock.Code.IsEmpty() && Code == Lock.Code)
		{
			Lock.Authorized.AddUnique(Id);
			User->ClientNotice(TEXT("Code accepted"));
			VectraSound::Broadcast(Target, TEXT("Lock_Code_Accept"), Target->GetActorLocation());
		}
		else
		{
			User->ClientNotice(TEXT("Wrong code"));
			VectraSound::Broadcast(Target, TEXT("Lock_Code_Wrong"), Target->GetActorLocation());
			// a little zap so codes can't be brute forced for free
			User->TakeStarvationDamage(User->GetMaxHealth() * 0.05f);
		}
		break;
	}

	case SetCode:
	{
		if (Lock.Type != VectraLocks::Code || !IsAuthorized(Lock, User))
		{
			User->ClientNotice(TEXT("You're not authorized on this lock"));
			return;
		}
		if (!IsValidCode(Code))
		{
			User->ClientNotice(TEXT("Codes are 4 digits"));
			return;
		}
		Lock.Code = Code;
		Lock.bLocked = true;
		// a new code throws everyone else off
		Lock.Authorized.Reset();
		Lock.Authorized.Add(Id);
		User->ClientNotice(TEXT("Code set and locked"));
		VectraSound::Broadcast(Target, TEXT("Lock_Code_Set"), Target->GetActorLocation());
		break;
	}

	case ToggleLocked:
	{
		if (!Lock.HasLock() || !IsAuthorized(Lock, User))
		{
			User->ClientNotice(TEXT("You're not authorized on this lock"));
			return;
		}
		if (Lock.Type == VectraLocks::Code && Lock.Code.IsEmpty())
		{
			User->ClientNotice(TEXT("Set a code first"));
			return;
		}
		Lock.bLocked = !Lock.bLocked;
		User->ClientNotice(Lock.bLocked ? TEXT("Locked") : TEXT("Unlocked"));
		VectraSound::Broadcast(Target, Lock.bLocked ? TEXT("Lock_Lock") : TEXT("Lock_Unlock"), Target->GetActorLocation());
		break;
	}

	case Remove:
	{
		if (!Lock.HasLock() || !IsAuthorized(Lock, User))
		{
			User->ClientNotice(TEXT("You're not authorized on this lock"));
			return;
		}
		const FName Item = Lock.Type == Key ? FName(TEXT("key_lock")) : FName(TEXT("code_lock"));
		Inventory->AddItem(Item, 1);
		Lock = FVectraLockState();
		User->ClientNotice(TEXT("Lock removed"));
		VectraSound::Broadcast(Target, TEXT("Lock_Remove"), Target->GetActorLocation());
		break;
	}

	case MakeKey:
	{
		if (Lock.Type != Key || !IsAuthorized(Lock, User))
		{
			User->ClientNotice(TEXT("You need the key to copy it"));
			return;
		}
		if (Inventory->CountItem(TEXT("wood")) < 75)
		{
			User->ClientNotice(TEXT("A key costs 75 Wood"));
			return;
		}
		Inventory->RemoveItem(TEXT("wood"), 75);
		FVectraItemStack KeyStack(TEXT("door_key"), 1);
		KeyStack.Loaded = Lock.KeyId;
		for (int32 i = 0; i < Inventory->GetSlots().Num(); ++i)
		{
			if (Inventory->GetSlot(i).IsEmpty())
			{
				Inventory->SetSlot(i, KeyStack);
				User->ClientNotice(TEXT("Made a key"));
				VectraSound::Broadcast(Target, TEXT("Lock_Key_Made"), Target->GetActorLocation());
				break;
			}
		}
		break;
	}

	default:
		return;
	}

	Lockable->OnLockChanged();
}

void VectraLocks::UpdateLockMesh(AActor* Owner, USceneComponent* Parent, UStaticMeshComponent*& InOutMesh, const FVector& RelativeLocation, uint8 Visual)
{
	if (!Owner || !Parent)
	{
		return;
	}

	if (Visual == 0)
	{
		if (InOutMesh)
		{
			InOutMesh->SetVisibility(false);
		}
		return;
	}

	if (!InOutMesh)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		InOutMesh = NewObject<UStaticMeshComponent>(Owner);
		InOutMesh->SetStaticMesh(Cube);
		InOutMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		InOutMesh->SetupAttachment(Parent);
		InOutMesh->RegisterComponent();
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			InOutMesh->SetMaterial(0, UMaterialInstanceDynamic::Create(Base, Owner));
		}
	}

	InOutMesh->SetRelativeLocation(RelativeLocation);
	InOutMesh->SetRelativeScale3D(Visual == 1 ? FVector(0.06f, 0.16f, 0.10f) : FVector(0.06f, 0.16f, 0.20f));
	InOutMesh->SetVisibility(true);

	const FLinearColor Color = Visual == 1 ? FLinearColor(0.6f, 0.5f, 0.2f)
		: Visual == 2 ? FLinearColor(0.15f, 0.7f, 0.2f)
		: FLinearColor(0.8f, 0.12f, 0.1f);
	if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(InOutMesh->GetMaterial(0)))
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
