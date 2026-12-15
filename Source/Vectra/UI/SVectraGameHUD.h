// Vectra - on-screen HUD built in Slate: hotbar, interact prompt, inventory + loot window

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AShooterCharacter;
class UVectraInventoryComponent;
class SUniformGridPanel;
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

private:

	/** Builds one slot box bound live to an inventory slot */
	TSharedRef<SWidget> MakeSlot(TWeakObjectPtr<UVectraInventoryComponent> Inventory, int32 Index, float Size, bool bShowNumber);

	/** Fills a grid with slots [First, Last] */
	void FillGrid(TSharedPtr<SUniformGridPanel> Grid, UVectraInventoryComponent* Inventory, int32 First, int32 Last, int32 Columns, float Size, bool bShowNumbers);

	/** Rebuilds the container side when we start looting something else */
	void RebuildContainerGrid();

	UVectraInventoryComponent* GetPlayerInventory() const;
	UVectraInventoryComponent* GetContainerInventory() const;

	TWeakObjectPtr<AShooterCharacter> Character;

	TSharedPtr<SUniformGridPanel> HotbarGrid;
	TSharedPtr<SUniformGridPanel> BackpackGrid;
	TSharedPtr<SUniformGridPanel> ContainerGrid;

	/** What the player grids were last built for (rebuilt after a respawn swaps inventories) */
	TWeakObjectPtr<UVectraInventoryComponent> BuiltPlayerInventory;

	/** What the container grid was last built for */
	TWeakObjectPtr<UVectraInventoryComponent> BuiltContainerInventory;
	int32 BuiltContainerSlots = -1;
};
