// Vectra - the main menu's player controller: puts the menu on screen and frees the mouse

#include "Menu/VectraMenuPlayerController.h"
#include "Menu/VectraServerBrowserSubsystem.h"
#include "UI/SVectraMainMenu.h"
#include "Camera/CameraActor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Widgets/SWeakWidget.h"

void AVectraMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	// back in the menu: we're not in anyone's session any more
	if (UVectraServerBrowserSubsystem* Browser = UVectraServerBrowserSubsystem::Get(this))
	{
		Browser->LeaveSession();
	}

	// look through the map's menu camera if it has one
	ACameraActor* Camera = nullptr;
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (!Camera || It->ActorHasTag(TEXT("MenuCamera")))
		{
			Camera = *It;
		}
	}
	if (Camera)
	{
		SetViewTarget(Camera);
	}

	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Viewport)
	{
		SAssignNew(Menu, SVectraMainMenu).OwningPlayer(this);
		MenuContainer = SNew(SWeakWidget).PossiblyNullContent(Menu);
		Viewport->AddViewportWidgetContent(MenuContainer.ToSharedRef(), 10);
	}

	FInputModeUIOnly Mode;
	if (Menu.IsValid())
	{
		Mode.SetWidgetToFocus(Menu);
	}
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
}

void AVectraMenuPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MenuContainer.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(MenuContainer.ToSharedRef());
		}
	}
	MenuContainer.Reset();
	Menu.Reset();

	Super::EndPlay(EndPlayReason);
}
