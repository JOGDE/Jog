// Vectra - the main menu (front end): no pawn, just the menu on screen

#include "Menu/VectraMenuGameMode.h"
#include "Menu/VectraMenuPlayerController.h"
#include "GameFramework/HUD.h"

AVectraMenuGameMode::AVectraMenuGameMode()
{
	PlayerControllerClass = AVectraMenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = AHUD::StaticClass();
}

void AVectraMenuGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// deliberately not calling Super: that would spawn a pawn
}
