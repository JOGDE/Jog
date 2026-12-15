// Vectra - the main menu (front end): no pawn, just the menu on screen

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "VectraMenuGameMode.generated.h"

/**
 *  Game mode of the main menu map (Lvl_MainMenu, set in its World Settings by
 *  Tools/Menu/vectra_make_menu_map.py). Nobody gets a body; the controller shows the menu.
 *  If the map has a CameraActor (tag it "MenuCamera" when there are several) the menu looks through it.
 */
UCLASS()
class VECTRA_API AVectraMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AVectraMenuGameMode();

	/** No pawn in the menu */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
};
