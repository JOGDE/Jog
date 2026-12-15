// Vectra - things the player can use with the interact key

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "VectraInteractable.generated.h"

class AShooterCharacter;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UVectraInteractable : public UInterface
{
	GENERATED_BODY()
};

class VECTRA_API IVectraInteractable
{
	GENERATED_BODY()

public:

	/** Text shown when looking at this, e.g. "Open Crate" */
	virtual FText GetInteractPrompt() const = 0;

	/** Runs on the server when a player presses interact on this */
	virtual void OnInteract(AShooterCharacter* User) = 0;

	/** Max distance from the player's eyes */
	virtual float GetInteractRange() const { return 250.f; }
};
