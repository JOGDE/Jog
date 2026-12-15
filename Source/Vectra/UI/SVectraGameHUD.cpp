// Vectra - on-screen HUD built in Slate: hotbar, interact prompt, inventory + loot window

#include "UI/SVectraGameHUD.h"
#include "ShooterCharacter.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraLootContainer.h"
#include "Building/VectraBuildComponent.h"
#include "Crafting/VectraCraftingComponent.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Crafting/VectraFurnace.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

namespace VectraHUD
{
	static constexpr int32 HotbarSlots = 6;
	static constexpr int32 PlayerSlots = 36;
	static constexpr int32 Columns = 6;
	static constexpr float SlotSize = 66.f;

	static const FSlateBrush* WhiteBrush()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	static FSlateFontInfo Font(const char* Style, int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Style, Size);
	}

	static const FLinearColor PanelColor(0.02f, 0.02f, 0.02f, 0.72f);
	static const FLinearColor EmptySlotColor(0.10f, 0.10f, 0.10f, 0.80f);
}

void SVectraGameHUD::Construct(const FArguments& InArgs)
{
	using namespace VectraHUD;

	Character = InArgs._Character;

	HotbarGrid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	BackpackGrid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	ContainerGrid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));

	auto IsOpen = [this]() { return Character.IsValid() && Character->IsInventoryOpen(); };

	// ---------- crafting list (built once; every row reads live state)
	TSharedRef<SScrollBox> CraftList = SNew(SScrollBox);
	{
		const TArray<FVectraRecipe>& Recipes = VectraCrafting::GetRecipes();
		FString LastCategory;
		for (int32 i = 0; i < Recipes.Num(); ++i)
		{
			const FVectraRecipe& Recipe = Recipes[i];
			if (Recipe.Category != LastCategory)
			{
				LastCategory = Recipe.Category;
				CraftList->AddSlot()
				.Padding(FMargin(2.f, 8.f, 2.f, 2.f))
				[
					SNew(STextBlock)
					.Font(Font("Bold", 11))
					.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.4f))
					.Text(FText::FromString(Recipe.Category.ToUpper()))
				];
			}

			FString Title = VectraItems::GetDisplayName(Recipe.Output).ToString();
			if (Recipe.OutputAmount > 1)
			{
				Title += FString::Printf(TEXT(" x%d"), Recipe.OutputAmount);
			}
			if (Recipe.Workbench > 0)
			{
				Title += FString::Printf(TEXT("   [Workbench %d]"), Recipe.Workbench);
			}
			if (Recipe.BlueprintScrap > 0)
			{
				Title += TEXT("   (blueprint)");
			}
			const FString Cost = VectraCrafting::DescribeCost(Recipe) + FString::Printf(TEXT("   (%.0fs)"), Recipe.Seconds);

			CraftList->AddSlot()
			.Padding(FMargin(2.f, 1.f))
			[
				SNew(SButton)
				.ButtonColorAndOpacity_Lambda([this, i]()
				{
					const UVectraCraftingComponent* Craft = Character.IsValid() ? Character->GetCraftingComponent() : nullptr;
					const bool bCan = Craft && Craft->GetBlockReason(i).IsEmpty();
					const bool bLocked = Craft && !Craft->IsKnown(i);
					return FSlateColor(bLocked ? FLinearColor(0.18f, 0.25f, 0.45f, 0.85f)
						: bCan ? FLinearColor(0.25f, 0.45f, 0.25f, 0.9f) : FLinearColor(0.2f, 0.2f, 0.2f, 0.8f));
				})
				.OnClicked_Lambda([this, i]()
				{
					if (UVectraCraftingComponent* Craft = Character.IsValid() ? Character->GetCraftingComponent() : nullptr)
					{
						Craft->RequestCraft(i);
					}
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font("Bold", 11)).Text(FText::FromString(Title))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font("Regular", 9)).ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f)).Text(FText::FromString(Cost))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Font(Font("Regular", 9))
						.ColorAndOpacity(FLinearColor(1.f, 0.45f, 0.35f))
						.Visibility_Lambda([this, i]()
						{
							const UVectraCraftingComponent* Craft = Character.IsValid() ? Character->GetCraftingComponent() : nullptr;
							return (Craft && !Craft->GetBlockReason(i).IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed;
						})
						.Text_Lambda([this, i]()
						{
							const UVectraCraftingComponent* Craft = Character.IsValid() ? Character->GetCraftingComponent() : nullptr;
							return Craft ? Craft->GetBlockReason(i) : FText::GetEmpty();
						})
					]
				]
			];
		}
	}

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)

		// ---------- interact prompt ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.f, 140.f, 0.f, 0.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 16))
			.ShadowOffset(FVector2D(1.f, 1.f))
			.Text_Lambda([this, IsOpen]()
			{
				return (Character.IsValid() && !IsOpen()) ? Character->GetInteractPromptText() : FText::GetEmpty();
			})
		]

		// ---------- ammo ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 40.f, 40.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 18))
			.Justification(ETextJustify::Right)
			.ShadowOffset(FVector2D(1.f, 1.f))
			.Text_Lambda([this]()
			{
				return Character.IsValid() ? Character->GetAmmoText() : FText::GetEmpty();
			})
		]

		// ---------- gathering feed ("+12 Wood") ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 40.f, 140.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 16))
			.Justification(ETextJustify::Right)
			.ShadowOffset(FVector2D(1.f, 1.f))
			.ColorAndOpacity(FLinearColor(0.85f, 1.f, 0.75f))
			.Text_Lambda([this]()
			{
				return Character.IsValid() ? Character->GetGatherFeedText() : FText::GetEmpty();
			})
		]

		// ---------- build tool prompt (building plan / hammer) ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 110.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 14))
			.Justification(ETextJustify::Center)
			.ShadowOffset(FVector2D(1.f, 1.f))
			.ColorAndOpacity_Lambda([this]()
			{
				const UVectraBuildComponent* Build = Character.IsValid() ? Character->GetBuildComponent() : nullptr;
				return FSlateColor((Build && Build->IsPromptError()) ? FLinearColor(1.f, 0.35f, 0.3f) : FLinearColor(0.95f, 0.95f, 0.9f));
			})
			.Text_Lambda([this, IsOpen]()
			{
				const UVectraBuildComponent* Build = Character.IsValid() ? Character->GetBuildComponent() : nullptr;
				return (Build && !IsOpen()) ? Build->GetPromptText() : FText::GetEmpty();
			})
		]

		// ---------- inventory / loot window ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 130.f))
		[
			SNew(SBorder)
			.Visibility_Lambda([IsOpen]() { return IsOpen() ? EVisibility::Visible : EVisibility::Collapsed; })
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(PanelColor)
			.Padding(FMargin(16.f))
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SHorizontalBox)

					// your backpack
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 0.f, 0.f, 8.f))
						[
							SNew(STextBlock)
							.Font(Font("Bold", 14))
							.Text(FText::FromString(TEXT("INVENTORY")))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							BackpackGrid.ToSharedRef()
						]
					]

					// the container you're looting
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(FMargin(36.f, 0.f, 0.f, 0.f))
					[
						SNew(SVerticalBox)
						.Visibility_Lambda([this]() { return GetContainerInventory() ? EVisibility::Visible : EVisibility::Collapsed; })
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 0.f, 0.f, 8.f))
						[
							SNew(STextBlock)
							.Font(Font("Bold", 14))
							.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.4f))
							.Text_Lambda([this]()
							{
								const AVectraLootContainer* Container = Character.IsValid() ? Character->GetLootingContainer() : nullptr;
								return Container ? Container->GetContainerTitle() : FText::GetEmpty();
							})
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							ContainerGrid.ToSharedRef()
						]
						// furnace on/off
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Left)
						.Padding(FMargin(3.f, 8.f, 0.f, 0.f))
						[
							SNew(SButton)
							.Visibility_Lambda([this]()
							{
								return (Character.IsValid() && Cast<AVectraFurnace>(Character->GetLootingContainer())) ? EVisibility::Visible : EVisibility::Collapsed;
							})
							.ButtonColorAndOpacity_Lambda([this]()
							{
								const AVectraFurnace* Furnace = Character.IsValid() ? Cast<AVectraFurnace>(Character->GetLootingContainer()) : nullptr;
								return FSlateColor((Furnace && Furnace->IsSwitchedOn()) ? FLinearColor(0.7f, 0.25f, 0.1f) : FLinearColor(0.25f, 0.45f, 0.25f));
							})
							.OnClicked_Lambda([this]()
							{
								if (Character.IsValid())
								{
									Character->ServerToggleFurnace();
								}
								return FReply::Handled();
							})
							[
								SNew(STextBlock)
								.Font(Font("Bold", 12))
								.Text_Lambda([this]()
								{
									const AVectraFurnace* Furnace = Character.IsValid() ? Cast<AVectraFurnace>(Character->GetLootingContainer()) : nullptr;
									return FText::FromString((Furnace && Furnace->IsSwitchedOn()) ? TEXT("  Turn Off  ") : TEXT("  Turn On  "));
								})
							]
						]
					]

					// crafting (when not looting something)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(FMargin(36.f, 0.f, 0.f, 0.f))
					[
						SNew(SVerticalBox)
						.Visibility_Lambda([this]() { return GetContainerInventory() ? EVisibility::Collapsed : EVisibility::Visible; })
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 0.f, 0.f, 4.f))
						[
							SNew(STextBlock)
							.Font(Font("Bold", 14))
							.Text(FText::FromString(TEXT("CRAFTING")))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 0.f, 0.f, 4.f))
						[
							SNew(STextBlock)
							.Font(Font("Regular", 10))
							.ColorAndOpacity(FLinearColor(0.6f, 1.f, 0.6f))
							.Text_Lambda([this]()
							{
								const UVectraCraftingComponent* Craft = Character.IsValid() ? Character->GetCraftingComponent() : nullptr;
								if (!Craft)
								{
									return FText::GetEmpty();
								}
								const FText Queue = Craft->GetQueueText();
								const int32 Bench = Craft->GetNearbyWorkbenchLevel();
								const FString BenchText = Bench > 0 ? FString::Printf(TEXT("Workbench Level %d nearby"), Bench) : FString(TEXT("No workbench nearby"));
								return FText::FromString(Queue.IsEmpty() ? BenchText : Queue.ToString() + TEXT("\n") + BenchText);
							})
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SBox)
							.WidthOverride(330.f)
							.HeightOverride(420.f)
							[
								CraftList
							]
						]
					]
				]

				// controls hint
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(3.f, 12.f, 0.f, 0.f))
				[
					SNew(STextBlock)
					.Font(Font("Regular", 10))
					.ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
					.Text(FText::FromString(TEXT("Left-click: move   |   Right-click: drop   |   Click a recipe to craft   |   Tab: close")))
				]
			]
		]

		// ---------- hotbar ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 24.f))
		[
			SNew(SBorder)
			.Visibility_Lambda([IsOpen]() { return IsOpen() ? EVisibility::Visible : EVisibility::HitTestInvisible; })
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.35f))
			.Padding(FMargin(6.f))
			[
				HotbarGrid.ToSharedRef()
			]
		]
	];
}

UVectraInventoryComponent* SVectraGameHUD::GetPlayerInventory() const
{
	return Character.IsValid() ? Character->GetInventory() : nullptr;
}

UVectraInventoryComponent* SVectraGameHUD::GetContainerInventory() const
{
	if (!Character.IsValid())
	{
		return nullptr;
	}

	const AVectraLootContainer* Container = Character->GetLootingContainer();
	return Container ? Container->GetInventory() : nullptr;
}

void SVectraGameHUD::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	using namespace VectraHUD;

	// player grids: build once the inventory exists
	UVectraInventoryComponent* PlayerInventory = GetPlayerInventory();
	if (PlayerInventory != BuiltPlayerInventory.Get())
	{
		BuiltPlayerInventory = PlayerInventory;
		FillGrid(HotbarGrid, PlayerInventory, 0, HotbarSlots - 1, HotbarSlots, SlotSize, true);
		FillGrid(BackpackGrid, PlayerInventory, HotbarSlots, PlayerSlots - 1, Columns, SlotSize, false);
	}

	// container grid: rebuild when we start looting something else
	UVectraInventoryComponent* ContainerInventory = GetContainerInventory();
	const int32 ContainerSlots = ContainerInventory ? ContainerInventory->GetSlots().Num() : -1;
	if (ContainerInventory != BuiltContainerInventory.Get() || ContainerSlots != BuiltContainerSlots)
	{
		RebuildContainerGrid();
	}
}

void SVectraGameHUD::RebuildContainerGrid()
{
	using namespace VectraHUD;

	UVectraInventoryComponent* ContainerInventory = GetContainerInventory();
	BuiltContainerInventory = ContainerInventory;
	BuiltContainerSlots = ContainerInventory ? ContainerInventory->GetSlots().Num() : -1;

	FillGrid(ContainerGrid, ContainerInventory, 0, BuiltContainerSlots - 1, Columns, SlotSize, false);
}

void SVectraGameHUD::FillGrid(TSharedPtr<SUniformGridPanel> Grid, UVectraInventoryComponent* Inventory, int32 First, int32 Last, int32 Columns, float Size, bool bShowNumbers)
{
	if (!Grid.IsValid())
	{
		return;
	}

	Grid->ClearChildren();

	if (!Inventory || Last < First)
	{
		return;
	}

	const TWeakObjectPtr<UVectraInventoryComponent> WeakInventory(Inventory);

	for (int32 Index = First; Index <= Last; ++Index)
	{
		const int32 Local = Index - First;
		Grid->AddSlot(Local % Columns, Local / Columns)
		[
			MakeSlot(WeakInventory, Index, Size, bShowNumbers)
		];
	}
}

TSharedRef<SWidget> SVectraGameHUD::MakeSlot(TWeakObjectPtr<UVectraInventoryComponent> Inventory, int32 Index, float Size, bool bShowNumber)
{
	using namespace VectraHUD;

	auto GetStack = [Inventory, Index]()
	{
		return Inventory.IsValid() ? Inventory->GetSlot(Index) : FVectraItemStack();
	};

	return SNew(SBox)
		.WidthOverride(Size)
		.HeightOverride(Size)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush())
			.Padding(FMargin(4.f, 3.f))
			.BorderBackgroundColor_Lambda([this, GetStack, Index, bShowNumber]()
			{
				const FVectraItemStack Stack = GetStack();
				FLinearColor Color = Stack.IsEmpty() ? EmptySlotColor : VectraItems::GetColor(Stack.ItemId) * 0.6f;
				Color.A = 0.95f;

				// the hotbar slot in your hands is lit up
				const bool bSelected = bShowNumber && Character.IsValid() && Character->GetSelectedHotbarSlot() == Index;
				if (bSelected)
				{
					Color = FLinearColor::LerpUsingHSV(Color, FLinearColor(0.95f, 0.75f, 0.25f, 1.f), 0.55f);
				}

				return FSlateColor(Color);
			})
			.OnMouseButtonDown_Lambda([this, Inventory, Index](const FGeometry&, const FPointerEvent& MouseEvent)
			{
				if (Character.IsValid() && Inventory.IsValid())
				{
					const bool bRightClick = MouseEvent.GetEffectingButton() == EKeys::RightMouseButton;
					Character->HandleInventorySlotClicked(Inventory.Get(), Index, bRightClick);
				}
				return FReply::Handled();
			})
			[
				SNew(SOverlay)

				// hotbar number
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Top)
				[
					SNew(STextBlock)
					.Visibility(bShowNumber ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
					.Font(Font("Bold", 8))
					.ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.6f))
					.Text(FText::AsNumber(Index + 1))
				]

				// item name
				+ SOverlay::Slot()
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Visibility(EVisibility::HitTestInvisible)
					.Font(Font("Bold", 8))
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
					.ShadowOffset(FVector2D(1.f, 1.f))
					.Text_Lambda([GetStack]()
					{
						const FVectraItemStack Stack = GetStack();
						return Stack.IsEmpty() ? FText::GetEmpty() : VectraItems::GetDisplayName(Stack.ItemId);
					})
				]

				// quantity
				+ SOverlay::Slot()
				.HAlign(HAlign_Right)
				.VAlign(VAlign_Bottom)
				[
					SNew(STextBlock)
					.Visibility(EVisibility::HitTestInvisible)
					.Font(Font("Bold", 10))
					.ShadowOffset(FVector2D(1.f, 1.f))
					.Text_Lambda([GetStack]()
					{
						const FVectraItemStack Stack = GetStack();
						return (Stack.IsEmpty() || Stack.Quantity <= 1) ? FText::GetEmpty() : FText::FromString(FString::Printf(TEXT("x%d"), Stack.Quantity));
					})
				]
			]
		];
}
