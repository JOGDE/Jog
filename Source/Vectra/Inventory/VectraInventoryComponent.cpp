// Vectra - replicated slot inventory (players, crates, death bags)

#include "Inventory/VectraInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Actor.h"

UVectraInventoryComponent::UVectraInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UVectraInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	// size the slot array everywhere so UI can index it before the first replication arrives
	if (Slots.Num() != NumSlots)
	{
		Slots.SetNum(NumSlots);
	}
}

void UVectraInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UVectraInventoryComponent, Slots);
}

void UVectraInventoryComponent::OnRep_Slots()
{
	OnInventoryChanged.Broadcast();
}

void UVectraInventoryComponent::NotifyChanged()
{
	// the server doesn't get OnRep, so broadcast for a listen-server host's UI
	OnInventoryChanged.Broadcast();
}

FVectraItemStack UVectraInventoryComponent::GetSlot(int32 Index) const
{
	return Slots.IsValidIndex(Index) ? Slots[Index] : FVectraItemStack();
}

int32 UVectraInventoryComponent::CountItem(FName ItemId) const
{
	int32 Count = 0;
	for (const FVectraItemStack& Stack : Slots)
	{
		if (Stack.ItemId == ItemId)
		{
			Count += Stack.Quantity;
		}
	}
	return Count;
}

bool UVectraInventoryComponent::IsEmpty() const
{
	for (const FVectraItemStack& Stack : Slots)
	{
		if (!Stack.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

int32 UVectraInventoryComponent::AddItem(FName ItemId, int32 Quantity, int32 FirstSlot, int32 LastSlot)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || ItemId.IsNone() || Quantity <= 0)
	{
		return Quantity;
	}

	if (Slots.Num() != NumSlots)
	{
		Slots.SetNum(NumSlots);
	}

	FirstSlot = FMath::Clamp(FirstSlot, 0, Slots.Num() - 1);
	LastSlot = (LastSlot < 0) ? Slots.Num() - 1 : FMath::Clamp(LastSlot, FirstSlot, Slots.Num() - 1);

	const int32 MaxStack = VectraItems::GetMaxStack(ItemId);
	int32 Remaining = Quantity;

	// 1) top up existing stacks
	for (int32 i = FirstSlot; i <= LastSlot && Remaining > 0; ++i)
	{
		FVectraItemStack& Stack = Slots[i];
		if (Stack.ItemId == ItemId && Stack.Quantity < MaxStack)
		{
			const int32 Moved = FMath::Min(Remaining, MaxStack - Stack.Quantity);
			Stack.Quantity += Moved;
			Remaining -= Moved;
		}
	}

	// 2) fill empty slots
	for (int32 i = FirstSlot; i <= LastSlot && Remaining > 0; ++i)
	{
		FVectraItemStack& Stack = Slots[i];
		if (Stack.IsEmpty())
		{
			const int32 Moved = FMath::Min(Remaining, MaxStack);
			Stack = FVectraItemStack(ItemId, Moved);
			Remaining -= Moved;
		}
	}

	if (Remaining != Quantity)
	{
		NotifyChanged();
	}

	return Remaining;
}

int32 UVectraInventoryComponent::RemoveItem(FName ItemId, int32 Quantity)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Quantity <= 0)
	{
		return 0;
	}

	int32 Removed = 0;

	// take from the end so the hotbar (front) is used last
	for (int32 i = Slots.Num() - 1; i >= 0 && Removed < Quantity; --i)
	{
		FVectraItemStack& Stack = Slots[i];
		if (Stack.ItemId == ItemId)
		{
			const int32 Take = FMath::Min(Stack.Quantity, Quantity - Removed);
			Stack.Quantity -= Take;
			Removed += Take;

			if (Stack.Quantity <= 0)
			{
				Stack.Clear();
			}
		}
	}

	if (Removed > 0)
	{
		NotifyChanged();
	}

	return Removed;
}

FVectraItemStack UVectraInventoryComponent::TakeSlot(int32 Index)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Slots.IsValidIndex(Index))
	{
		return FVectraItemStack();
	}

	const FVectraItemStack Taken = Slots[Index];
	Slots[Index].Clear();

	if (!Taken.IsEmpty())
	{
		NotifyChanged();
	}

	return Taken;
}

void UVectraInventoryComponent::SetSlot(int32 Index, const FVectraItemStack& Stack)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Slots.IsValidIndex(Index))
	{
		return;
	}

	Slots[Index] = Stack;
	if (Slots[Index].Quantity <= 0)
	{
		Slots[Index].Clear();
	}

	NotifyChanged();
}

void UVectraInventoryComponent::ClearAll()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	for (FVectraItemStack& Stack : Slots)
	{
		Stack.Clear();
	}

	NotifyChanged();
}

bool UVectraInventoryComponent::TransferSlot(UVectraInventoryComponent* From, int32 FromIndex, UVectraInventoryComponent* To, int32 ToFirstSlot, int32 ToLastSlot)
{
	if (!From || !To || !From->IsValidSlot(FromIndex) || !From->GetOwner() || !From->GetOwner()->HasAuthority())
	{
		return false;
	}

	const FVectraItemStack Source = From->Slots[FromIndex];
	if (Source.IsEmpty())
	{
		return false;
	}

	// take it out first so moving within the same inventory can't double-count
	From->Slots[FromIndex].Clear();

	// single items (guns, tools) move as they are, so a gun keeps the rounds loaded in it
	if (Source.Quantity == 1 && VectraItems::GetMaxStack(Source.ItemId) == 1)
	{
		const int32 Last = (ToLastSlot < 0) ? To->Slots.Num() - 1 : FMath::Min(ToLastSlot, To->Slots.Num() - 1);
		for (int32 i = FMath::Max(0, ToFirstSlot); i <= Last; ++i)
		{
			if (To->Slots[i].IsEmpty())
			{
				To->Slots[i] = Source;
				To->NotifyChanged();
				if (From != To)
				{
					From->NotifyChanged();
				}
				return true;
			}
		}

		From->Slots[FromIndex] = Source;   // nowhere to go
		return false;
	}

	const int32 Leftover = To->AddItem(Source.ItemId, Source.Quantity, ToFirstSlot, ToLastSlot);

	if (Leftover > 0)
	{
		// whatever didn't fit goes back. If it went into the same inventory, the slot may have been refilled
		if (From->Slots[FromIndex].IsEmpty())
		{
			From->Slots[FromIndex] = FVectraItemStack(Source.ItemId, Leftover);
		}
		else
		{
			From->AddItem(Source.ItemId, Leftover);
		}
	}

	From->NotifyChanged();

	return Leftover < Source.Quantity;
}

void UVectraInventoryComponent::SetLoaded(int32 Index, int32 Loaded)
{
	if (Slots.IsValidIndex(Index) && Slots[Index].Loaded != Loaded)
	{
		Slots[Index].Loaded = Loaded;
	}
}
