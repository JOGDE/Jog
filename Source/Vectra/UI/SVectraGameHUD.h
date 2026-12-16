// Vectra - on-screen HUD built in Slate: hotbar, interact prompt, inventory + loot window

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AShooterCharacter;
class APlayerController;
class UVectraInventoryComponent;
class SUniformGridPanel;
class SVerticalBox;
class STextBlock;

/**
 *  Placeholder UI (coloured squares with names) until we have icons.
 *  - Hotbar: always visible at the bottom (slots 1-6)
 *  - Interact prompt: centre of the screen
 *  - Inventory (Tab): backpack + hotbar, and the open container next to it when looting
 *
 *  Left click:  quick-move (container <-> you, or hotbar <-> backpack)
 *  Right click: drop the stack on the ground
 */
class SVectraGameHUD : public SCompoundWidget
{
public:

	SLATE_BEGIN_ARGS(SVectraGameHUD) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AShooterCharacter>, Character)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	/** Draws scan / drone / sense markers over the world */
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	/** Builds one slot box bound live to an inventory slot */
	TSharedRef<SWidget> MakeSlot(TWeakObjectPtr<UVectraInventoryComponent> Inventory, int32 Index, float Size, bool bShowNumber);

	/** Fills a grid with slots [First, Last] */
	void FillGrid(TSharedPtr<SUniformGridPanel> Grid, UVectraInventoryComponent* Inventory, int32 First, int32 Last, int32 Columns, float Size, bool bShowNumbers);

	/** Rebuilds the container side when we start looting something else */
	void RebuildContainerGrid();

	/** Health / food / water, downed and revive bars, wipe timer, abilities (bottom left) */
	TSharedRef<SWidget> MakeStatusPanel();

	/** Four buttons for the held gun's attachment slots (click one to take that attachment off) */
	TSharedRef<SWidget> MakeAttachmentRow();

	/** Your team and team invites (top left) */
	TSharedRef<SWidget> MakeTeamPanel();

	/** Code lock / key lock keypad (centre) */
	TSharedRef<SWidget> MakeKeypad();

	/** Pick one of the five characters (centre) */
	TSharedRef<SWidget> MakeHeroSelect();

	/** Workbench tech tree (E on a workbench): one column per branch, learn in order */
	TSharedRef<SWidget> MakeTechTree();

	/** Esc: resume / leave server / quit (centre) */
	TSharedRef<SWidget> MakePauseMenu();

	/** Pick a sleeping bag or the beach (centre) */
	TSharedRef<SWidget> MakeDeathScreen();

	/** Rebuilds the bag list on the death screen */
	void RebuildDeathList();

	/** Compass strip at the top of the screen (north = top of the map, -Y in the world) */
	int32 PaintCompass(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, float ViewYaw) const;

	/** Hit markers, floating damage numbers and the shield-break flash */
	int32 PaintHitFeedback(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, APlayerController* PC) const;

	/** Sends a keypad button to the server */
	void KeypadAction(uint8 Action);

	UVectraInventoryComponent* GetPlayerInventory() const;
	UVectraInventoryComponent* GetContainerInventory() const;

	TWeakObjectPtr<AShooterCharacter> Character;

	TSharedPtr<SUniformGridPanel> HotbarGrid;
	TSharedPtr<SUniformGridPanel> BackpackGrid;
	TSharedPtr<SUniformGridPanel> ContainerGrid;
	TSharedPtr<SUniformGridPanel> WearGrid;
	TSharedPtr<SVerticalBox> DeathList;

	/** Digits typed on the keypad */
	FString KeypadEntry;

	/** Death screen: the option list we built, and when we saw it (to count cooldowns down) */
	int32 BuiltDeathSignature = -1;
	double DeathListTime = 0.0;

	/** What the player grids were last built for (rebuilt after a respawn swaps inventories) */
	TWeakObjectPtr<UVectraInventoryComponent> BuiltPlayerInventory;
	TWeakObjectPtr<UVectraInventoryComponent> BuiltWearInventory;

	/** What the container grid was last built for */
	TWeakObjectPtr<UVectraInventoryComponent> BuiltContainerInventory;
	int32 BuiltContainerSlots = -1;
};
