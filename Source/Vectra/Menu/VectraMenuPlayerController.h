// Vectra - the main menu's player controller: puts the menu on screen and frees the mouse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "VectraMenuPlayerController.generated.h"

class SVectraMainMenu;
class SWidget;

UCLASS()
class VECTRA_API AVectraMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	TSharedPtr<SVectraMainMenu> Menu;
	TSharedPtr<SWidget> MenuContainer;
};
