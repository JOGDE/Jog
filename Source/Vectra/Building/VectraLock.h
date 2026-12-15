// Vectra - key locks and code locks for doors and storage boxes

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "VectraLock.generated.h"

class AShooterCharacter;
class UStaticMeshComponent;
class USceneComponent;

/** Server-side lock state. The code and the authorized list never leave the server */
USTRUCT()
struct FVectraLockState
{
	GENERATED_BODY()

	/** 0 = no lock, 1 = key lock, 2 = code lock */
	UPROPERTY()
	uint8 Type = 0;

	UPROPERTY()
	bool bLocked = false;

	UPROPERTY()
	int32 KeyId = 0;

	UPROPERTY()
	FString Code;

	UPROPERTY()
	FString OwnerId;

	UPROPERTY()
	TArray<FString> Authorized;

	bool HasLock() const { return Type != 0; }
};

namespace VectraLocks
{
	enum : uint8 { None = 0, Key = 1, Code = 2 };

	/** What the lock looks like on clients: 0 none, 1 key lock, 2 code lock open (green), 3 code lock shut (red) */
	VECTRA_API uint8 GetVisual(const FVectraLockState& Lock);

	enum EAction : uint8
	{
		Attach = 0,      // put the held lock on it
		SubmitCode,      // try a code
		SetCode,         // change the code (authorized only)
		ToggleLocked,    // lock / unlock (authorized or key holder)
		Remove,          // take the lock off (authorized or key holder, lock is returned)
		MakeKey,         // craft another key for a key lock (75 wood)
	};

	/** Server: may this player get through? */
	VECTRA_API bool CanPass(const FVectraLockState& Lock, const AShooterCharacter* User);

	/** Server: is this player on the lock's list (or the owner's team, or holding the key)? */
	VECTRA_API bool IsAuthorized(const FVectraLockState& Lock, const AShooterCharacter* User);

	/** Server: runs a lock action from a player */
	VECTRA_API void HandleAction(AActor* Target, AShooterCharacter* User, uint8 Action, const FString& Code);

	/** Every machine: shows / hides the little lock box */
	VECTRA_API void UpdateLockMesh(AActor* Owner, USceneComponent* Parent, UStaticMeshComponent*& InOutMesh, const FVector& RelativeLocation, uint8 Visual);
}

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UVectraLockable : public UInterface
{
	GENERATED_BODY()
};

/** Doors and storage boxes */
class VECTRA_API IVectraLockable
{
	GENERATED_BODY()

public:

	virtual FVectraLockState& GetLockState() = 0;
	virtual const FVectraLockState& GetLockStateConst() const = 0;

	/** Server: the lock changed (update the replicated visual) */
	virtual void OnLockChanged() = 0;

	/** Server: may this player put a lock on it? */
	virtual bool CanAttachLock(const AShooterCharacter* User, FString& OutReason) const = 0;

	/** Every machine: what the lock looks like (see VectraLocks::GetVisual), for prompts and the keypad */
	virtual uint8 GetLockVisual() const = 0;
};
