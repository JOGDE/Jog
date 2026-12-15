// Vectra - Phantom Cache: a decoy box that looks exactly like a Small Wooden Box and blows up on raiders who open it

#pragma once

#include "CoreMinimal.h"
#include "Crafting/VectraStorageBox.h"
#include "VectraPhantomCache.generated.h"

/**
 *  Same look, prompt and title as a Small Wooden Box. The placer, their team and anyone on the tool
 *  cupboard here open it like a normal box. Anyone else who opens it sets it off: a blast that hurts
 *  players around it, and whatever bait was inside is destroyed.
 */
UCLASS()
class VECTRA_API AVectraPhantomCache : public AVectraStorageBox
{
	GENERATED_BODY()

public:

	virtual FName GetDeployItem() const override { return FName(TEXT("phantom_cache")); }
	virtual void InitDeployed(int32 Variant, const FString& PlacerId) override;
	virtual void OnInteract(AShooterCharacter* User) override;

protected:

	void Spring();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBoom(const FVector& Location, float Radius);

	bool bSprung = false;
	FTimerHandle SpringTimer;
};
