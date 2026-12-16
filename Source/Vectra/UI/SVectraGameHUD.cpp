// Vectra - on-screen HUD built in Slate: hotbar, interact prompt, inventory + loot window

#include "UI/SVectraGameHUD.h"
#include "ShooterCharacter.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraLootContainer.h"
#include "Building/VectraBuildComponent.h"
#include "Crafting/VectraCraftingComponent.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Crafting/VectraFurnace.h"
#include "Crafting/VectraArcShredder.h"
#include "Crafting/VectraSleepingBag.h"
#include "Survival/VectraSurvivalComponent.h"
#include "Combat/VectraAbilityComponent.h"
#include "Combat/VectraHeroTypes.h"
#include "Combat/VectraShieldTypes.h"
#include "Combat/VectraAttachmentTypes.h"
#include "Building/VectraLock.h"
#include "Building/VectraBuildingPiece.h"
#include "Building/VectraBuildingSubsystem.h"
#include "World/VectraWorldState.h"
#include "World/VectraEventManager.h"
#include "World/VectraServerEvent.h"
#include "EngineUtils.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "UI/SVectraMapPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Defense/VectraAutoSentry.h"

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
	WearGrid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	DeathList = SNew(SVerticalBox);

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

		// ---------- server event banner ("CARGO AIRSHIP INBOUND...") ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 90.f, 0.f, 0.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 20))
			.Justification(ETextJustify::Center)
			.ShadowOffset(FVector2D(2.f, 2.f))
			.ColorAndOpacity(FLinearColor(1.f, 0.62f, 0.15f))
			.Text_Lambda([this]()
			{
				const AVectraEventManager* Events = Character.IsValid() ? AVectraEventManager::Get(Character.Get()) : nullptr;
				return Events ? FText::FromString(Events->GetBannerText()) : FText::GetEmpty();
			})
		]

		// ---------- running events (status line under the banner) ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 128.f, 0.f, 0.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 13))
			.Justification(ETextJustify::Center)
			.ShadowOffset(FVector2D(1.f, 1.f))
			.ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.55f))
			.Text_Lambda([this]()
			{
				FString Lines;
				if (Character.IsValid() && Character->GetWorld())
				{
					for (TActorIterator<AVectraServerEvent> It(Character->GetWorld()); It; ++It)
					{
						const FString Status = It->GetStatusText();
						if (Status.IsEmpty())
						{
							continue;
						}
						if (!Lines.IsEmpty())
						{
							Lines += TEXT("\n");
						}
						Lines += Status;
						if (It->HasMarker())
						{
							Lines += FString::Printf(TEXT("   (%d m)"), FMath::RoundToInt(FVector::Dist(Character->GetActorLocation(), It->GetMarkerLocation()) / 100.f));
						}
					}
				}
				return FText::FromString(Lines);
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
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 10.f, 0.f, 4.f))
						[
							SNew(STextBlock)
							.Font(Font("Bold", 11))
							.Text(FText::FromString(TEXT("WORN  (head / chest / legs)  -  click armor to wear it, click here to take it off")))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							WearGrid.ToSharedRef()
						]

						// attachments on the gun in your hand
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 10.f, 0.f, 4.f))
						[
							SNew(STextBlock)
							.Font(Font("Bold", 11))
							.Text_Lambda([this]()
							{
								const UVectraInventoryComponent* Inv = Character.IsValid() ? Character->GetInventory() : nullptr;
								const int32 Held = Character.IsValid() ? Character->GetSelectedHotbarSlot() : INDEX_NONE;
								const FName Gun = (Inv && Inv->IsValidSlot(Held)) ? Inv->GetSlot(Held).ItemId : NAME_None;
								if (!VectraItems::IsWeapon(Gun))
								{
									return FText::FromString(TEXT("ATTACHMENTS  -  hold a gun to see its slots"));
								}
								return FText::FromString(FString::Printf(TEXT("ATTACHMENTS on %s  -  click an attachment to fit it, click a slot to take it off"),
									*VectraItems::GetDisplayName(Gun).ToString()));
							})
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							MakeAttachmentRow()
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
								return Character.IsValid() ? Character->GetLootingTitle() : FText::GetEmpty();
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
								return (Character.IsValid() && (Cast<AVectraFurnace>(Character->GetLootingContainer()) || Cast<AVectraArcShredder>(Character->GetLootingContainer()))) ? EVisibility::Visible : EVisibility::Collapsed;
							})
							.ButtonColorAndOpacity_Lambda([this]()
							{
								const AVectraFurnace* Furnace = Character.IsValid() ? Cast<AVectraFurnace>(Character->GetLootingContainer()) : nullptr;
								const AVectraArcShredder* Shredder = Character.IsValid() ? Cast<AVectraArcShredder>(Character->GetLootingContainer()) : nullptr;
								const bool bOn = (Furnace && Furnace->IsSwitchedOn()) || (Shredder && Shredder->IsSwitchedOn());
								return FSlateColor(bOn ? FLinearColor(0.7f, 0.25f, 0.1f) : FLinearColor(0.25f, 0.45f, 0.25f));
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
									const AVectraArcShredder* Shredder = Character.IsValid() ? Cast<AVectraArcShredder>(Character->GetLootingContainer()) : nullptr;
									const bool bOn = (Furnace && Furnace->IsSwitchedOn()) || (Shredder && Shredder->IsSwitchedOn());
									return FText::FromString(bOn ? TEXT("  Turn Off  ") : TEXT("  Turn On  "));
								})
							]
						]
						// tool cupboard: take yourself off / clear the list
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Left)
						.Padding(FMargin(3.f, 8.f, 0.f, 0.f))
						[
							SNew(SHorizontalBox)
							.Visibility_Lambda([this]()
							{
								return (Character.IsValid() && Cast<AVectraBuildingPiece>(Character->GetLootingActor())) ? EVisibility::Visible : EVisibility::Collapsed;
							})
							+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
							[
								SNew(SButton)
								.OnClicked_Lambda([this]() { if (Character.IsValid()) { Character->ServerCupboardAction(0); } return FReply::Handled(); })
								[
									SNew(STextBlock).Font(Font("Bold", 11)).Text(FText::FromString(TEXT("  Deauthorize me  ")))
								]
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SButton)
								.ButtonColorAndOpacity(FLinearColor(0.6f, 0.2f, 0.15f))
								.OnClicked_Lambda([this]() { if (Character.IsValid()) { Character->ServerCupboardAction(1); } return FReply::Handled(); })
								[
									SNew(STextBlock).Font(Font("Bold", 11)).Text(FText::FromString(TEXT("  Clear everyone  ")))
								]
							]
						]
						// tool cupboard: Core Registry raid log
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 10.f, 0.f, 0.f))
						[
							SNew(STextBlock)
							.Font(Font("Regular", 10))
							.ColorAndOpacity(FLinearColor(0.55f, 1.f, 0.6f))
							.WrapTextAt(420.f)
							.Visibility_Lambda([this]()
							{
								return (Character.IsValid() && Cast<AVectraBuildingPiece>(Character->GetLootingActor())) ? EVisibility::Visible : EVisibility::Collapsed;
							})
							.Text_Lambda([this]()
							{
								const AVectraBuildingPiece* Cupboard = Character.IsValid() ? Cast<AVectraBuildingPiece>(Character->GetLootingActor()) : nullptr;
								if (!Cupboard)
								{
									return FText::GetEmpty();
								}
								FString Text = TEXT("CORE REGISTRY  -  raid log");
								if (Cupboard->RaidLog.Num() == 0)
								{
									Text += TEXT("\nNo damage recorded");
								}
								for (const FString& Line : Cupboard->RaidLog)
								{
									Text += TEXT("\n") + Line;
								}
								return FText::FromString(Text);
							})
						]
						// auto-sentry / shotgun trap: what goes where
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(3.f, 8.f, 0.f, 0.f))
						[
							SNew(STextBlock)
							.Font(Font("Regular", 10))
							.ColorAndOpacity(FLinearColor(0.8f, 0.85f, 1.f))
							.WrapTextAt(420.f)
							.Visibility_Lambda([this]()
							{
								return (Character.IsValid() && Cast<AVectraAutoSentry>(Character->GetLootingActor())) ? EVisibility::Visible : EVisibility::Collapsed;
							})
							.Text_Lambda([this]()
							{
								const AVectraAutoSentry* Sentry = Character.IsValid() ? Cast<AVectraAutoSentry>(Character->GetLootingActor()) : nullptr;
								return Sentry ? FText::FromString(Sentry->GetLoadoutHelp()) : FText::GetEmpty();
							})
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
								const FString BenchText = Bench > 0 ? FString::Printf(TEXT("%s nearby"), *VectraCrafting::GetBenchName(Bench)) : FString(TEXT("No workbench nearby"));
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

		// ---------- status: health, food, water, abilities, wipe ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(30.f, 0.f, 0.f, 30.f))
		[
			MakeStatusPanel()
		]

		// ---------- team ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(30.f, 30.f, 0.f, 0.f))
		[
			MakeTeamPanel()
		]

		// ---------- downed / reviving (centre) ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.f, 0.f, 0.f, 160.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font("Bold", 20))
			.Justification(ETextJustify::Center)
			.ShadowOffset(FVector2D(1.f, 1.f))
			.ColorAndOpacity(FLinearColor(1.f, 0.35f, 0.3f))
			.Text_Lambda([this]()
			{
				if (!Character.IsValid())
				{
					return FText::GetEmpty();
				}
				if (Character->IsDowned())
				{
					FString Line;
					const float Revive = Character->GetReviveProgress();
					const int32 Bleed = FMath::RoundToInt(Character->GetDownedHealthPercent() * 100.f);
					const int32 SecondsLeft = FMath::CeilToInt(Character->GetDownedHealthPercent() * Character->GetBleedOutSeconds());
					if (Revive > 0.f)
					{
						Line = Character->IsSelfReviving()
							? FString::Printf(TEXT("PATCHING YOURSELF UP  %d%%"), FMath::RoundToInt(Revive * 100.f))
							: FString::Printf(TEXT("BEING PICKED UP  %d%%"), FMath::RoundToInt(Revive * 100.f));
					}
					else if (Character->HasSutureKitLocal())
					{
						Line = FString::Printf(TEXT("DOWNED  -  bleeding out %d%% (%ds)\n[Hold E] Quantum Suture Kit"), Bleed, SecondsLeft);
					}
					else
					{
						Line = FString::Printf(TEXT("DOWNED  -  bleeding out %d%% (%ds)\nWait for a teammate"), Bleed, SecondsLeft);
					}
					if (Character->IsBeingFinished())
					{
						Line += FString::Printf(TEXT("\nBEING FINISHED  %d%%"), FMath::RoundToInt(Character->GetFinishProgress() * 100.f));
					}
					return FText::FromString(Line);
				}
				if (const AShooterCharacter* Target = Character->GetLocalHoldTarget())
				{
					const bool bMate = AShooterCharacter::AreTeammates(Character.Get(), Target);
					const float Progress = bMate ? Target->GetReviveProgress() : Target->GetFinishProgress();
					return FText::FromString(bMate
						? FString::Printf(TEXT("Picking up  %d%%"), FMath::RoundToInt(Progress * 100.f))
						: FString::Printf(TEXT("Finishing  %d%%"), FMath::RoundToInt(Progress * 100.f)));
				}
				return FText::GetEmpty();
			})
		]

		// ---------- keypad ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakeKeypad()
		]

		// ---------- character select ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakeHeroSelect()
		]

		// ---------- workbench tech tree ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakeTechTree()
		]

		// ---------- death screen ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakeDeathScreen()
		]

		// ---------- pause menu ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakePauseMenu()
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

		// ---------- map (M), on top of everything ----------
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SVectraMapPanel)
			.Character(Character)
			.Visibility_Lambda([this]() { return Character.IsValid() && Character->IsMapOpen() ? EVisibility::Visible : EVisibility::Collapsed; })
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

	return Character->GetLootingInventory();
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

	UVectraInventoryComponent* WearInventory = Character.IsValid() ? Character->GetWearInventory() : nullptr;
	if (WearInventory != BuiltWearInventory.Get())
	{
		BuiltWearInventory = WearInventory;
		FillGrid(WearGrid, WearInventory, 0, WearInventory ? WearInventory->GetSlots().Num() - 1 : -1, 3, SlotSize, false);
	}

	// death screen: rebuild the bag list when a new one arrives
	int32 DeathSignature = -1;
	if (Character.IsValid() && Character->IsDead())
	{
		DeathSignature = Character->GetRespawnOptions().Num();
		for (const FVectraRespawnOption& Option : Character->GetRespawnOptions())
		{
			DeathSignature = DeathSignature * 31 + Option.BagId;
		}
	}
	if (DeathSignature != BuiltDeathSignature)
	{
		BuiltDeathSignature = DeathSignature;
		DeathListTime = FPlatformTime::Seconds();
		RebuildDeathList();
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

				// rarity strip along the bottom: white / blue / purple / gold / red (Jonah's loot tiers)
				+ SOverlay::Slot()
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Bottom)
				[
					SNew(SBox)
					.HeightOverride(3.f)
					.Visibility_Lambda([GetStack]()
					{
						const FVectraItemStack Stack = GetStack();
						return (!Stack.IsEmpty() && VectraItems::GetRarity(Stack.ItemId) >= 0) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
					})
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush())
						.BorderBackgroundColor_Lambda([GetStack]()
						{
							return FSlateColor(VectraItems::GetRarityColor(VectraItems::GetRarity(GetStack().ItemId)));
						})
					]
				]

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

// =====================================================================================
//  Status, team, keypad, character select, death screen
// =====================================================================================

namespace VectraHUD
{
	/** A thin coloured bar with a label */
	static TSharedRef<SWidget> MakeBar(TFunction<float()> GetPercent, FLinearColor Color, TFunction<FText()> GetLabel)
	{
		return SNew(SBox)
			.WidthOverride(240.f)
			.HeightOverride(20.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f))
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				[
					SNew(SBox)
					.WidthOverride_Lambda([GetPercent]() { return FOptionalSize(240.f * FMath::Clamp(GetPercent(), 0.f, 1.f)); })
					[
						SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Color)
					]
				]
				+ SOverlay::Slot()
				.VAlign(VAlign_Center)
				.Padding(FMargin(6.f, 0.f))
				[
					SNew(STextBlock)
					.Font(Font("Bold", 10))
					.ShadowOffset(FVector2D(1.f, 1.f))
					.Text_Lambda([GetLabel]() { return GetLabel(); })
				]
			];
	}

	static FString MyId(const AShooterCharacter* Character)
	{
		return UVectraBuildingSubsystem::GetPlayerId(Character);
	}
}

TSharedRef<SWidget> SVectraGameHUD::MakeAttachmentRow()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	auto HeldGun = [Weak]() -> FVectraItemStack
	{
		const UVectraInventoryComponent* Inv = Weak.IsValid() ? Weak->GetInventory() : nullptr;
		const int32 Held = Weak.IsValid() ? Weak->GetSelectedHotbarSlot() : INDEX_NONE;
		const FVectraItemStack Stack = (Inv && Inv->IsValidSlot(Held)) ? Inv->GetSlot(Held) : FVectraItemStack();
		return VectraItems::IsWeapon(Stack.ItemId) ? Stack : FVectraItemStack();
	};

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 ModSlot = 0; ModSlot < VectraAttachments::NumSlots; ++ModSlot)
	{
		Row->AddSlot()
		.AutoWidth()
		.Padding(FMargin(3.f))
		[
			SNew(SBox)
			.WidthOverride(118.f)
			.HeightOverride(52.f)
			[
				SNew(SButton)
				.IsEnabled_Lambda([HeldGun]() { return !HeldGun().IsEmpty(); })
				.ButtonColorAndOpacity_Lambda([HeldGun, ModSlot]()
				{
					const FVectraItemStack Gun = HeldGun();
					const FName Fitted = VectraAttachments::GetFitted(Gun.Mods, ModSlot);
					return FSlateColor(Fitted.IsNone() ? EmptySlotColor : VectraItems::GetColor(Fitted));
				})
				.OnClicked_Lambda([Weak, ModSlot]()
				{
					if (Weak.IsValid())
					{
						Weak->ServerRemoveAttachment(ModSlot);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Font(Font("Regular", 9))
					.AutoWrapText(true)
					.Text_Lambda([HeldGun, ModSlot]()
					{
						const FVectraItemStack Gun = HeldGun();
						const FName Fitted = VectraAttachments::GetFitted(Gun.Mods, ModSlot);
						const FString SlotName = VectraAttachments::GetSlotName(ModSlot);
						if (Fitted.IsNone())
						{
							return FText::FromString(SlotName + TEXT("\n(empty)"));
						}
						return FText::FromString(SlotName + TEXT("\n") + VectraItems::GetDisplayName(Fitted).ToString());
					})
				]
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SVectraGameHUD::MakeStatusPanel()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	auto Survival = [Weak]() { return Weak.IsValid() ? Weak->GetSurvivalComponent() : nullptr; };

	return SNew(SVerticalBox)
		.Visibility_Lambda([Weak]() { return (Weak.IsValid() && !Weak->IsDead()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })

		// wipe countdown
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 6.f))
		[
			SNew(STextBlock)
			.Font(Font("Bold", 11))
			.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.4f))
			.ShadowOffset(FVector2D(1.f, 1.f))
			.Text_Lambda([Weak]()
			{
				const AVectraWorldState* State = Weak.IsValid() ? AVectraWorldState::Get(Weak.Get()) : nullptr;
				return State ? FText::FromString(State->GetWipeCountdownText()) : FText::GetEmpty();
			})
		]

		// character and ability cooldowns
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SNew(STextBlock)
			.Font(Font("Bold", 12))
			.ShadowOffset(FVector2D(1.f, 1.f))
			.Text_Lambda([Weak]()
			{
				const UVectraAbilityComponent* Abilities = Weak.IsValid() ? Weak->GetAbilityComponent() : nullptr;
				return Abilities ? Abilities->GetHudText() : FText::GetEmpty();
			})
		]

		// shield (only while wearing a chest piece that holds one)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			SNew(SBox)
			.Visibility_Lambda([Weak]()
			{
				return (Weak.IsValid() && !Weak->IsDowned() && VectraShields::GetMaxShield(Weak->GetWearInventory()) > 0.f) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				MakeBar([Weak]()
					{
						const UVectraInventoryComponent* Wear = Weak.IsValid() ? Weak->GetWearInventory() : nullptr;
						return VectraShields::GetShield(Wear) / FMath::Max(1.f, VectraShields::GetMaxShield(Wear));
					},
					FLinearColor(0.35f, 0.65f, 1.0f, 0.9f),
					[Weak]()
					{
						const UVectraInventoryComponent* Wear = Weak.IsValid() ? Weak->GetWearInventory() : nullptr;
						return FText::FromString(FString::Printf(TEXT("Shield  %d / %d"),
							FMath::CeilToInt(VectraShields::GetShield(Wear)), FMath::RoundToInt(VectraShields::GetMaxShield(Wear))));
					})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			MakeBar([Weak]() { return Weak.IsValid() ? Weak->GetHealth() / FMath::Max(1.f, Weak->GetMaxHealth()) : 0.f; },
				FLinearColor(0.55f, 0.75f, 0.25f, 0.9f),
				[Weak]()
				{
					if (!Weak.IsValid())
					{
						return FText::GetEmpty();
					}
					if (Weak->IsDowned())
					{
						return FText::FromString(FString::Printf(TEXT("DOWNED  %d%%"), FMath::RoundToInt(Weak->GetDownedHealthPercent() * 100.f)));
					}
					// shown on the 100-health scale, like Rust
					return FText::FromString(FString::Printf(TEXT("Health  %d"), FMath::CeilToInt(100.f * Weak->GetHealth() / FMath::Max(1.f, Weak->GetMaxHealth()))));
				})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			MakeBar([Survival]() { const UVectraSurvivalComponent* S = Survival(); return S ? S->GetCalories() / UVectraSurvivalComponent::MaxCalories : 0.f; },
				FLinearColor(0.85f, 0.55f, 0.2f, 0.9f),
				[Survival]() { const UVectraSurvivalComponent* S = Survival(); return FText::FromString(FString::Printf(TEXT("Food  %d"), S ? FMath::RoundToInt(S->GetCalories()) : 0)); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			MakeBar([Survival]() { const UVectraSurvivalComponent* S = Survival(); return S ? S->GetWater() / UVectraSurvivalComponent::MaxWater : 0.f; },
				FLinearColor(0.25f, 0.55f, 0.9f, 0.9f),
				[Survival]() { const UVectraSurvivalComponent* S = Survival(); return FText::FromString(FString::Printf(TEXT("Water  %d"), S ? FMath::RoundToInt(S->GetWater()) : 0)); })
		];
}

TSharedRef<SWidget> SVectraGameHUD::MakeTeamPanel()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	auto Clickable = [Weak]() { return (Weak.IsValid() && Weak->IsAnyWindowOpen()) ? EVisibility::Visible : EVisibility::HitTestInvisible; };

	return SNew(SVerticalBox)
		.Visibility_Lambda([Weak, Clickable]() { return (Weak.IsValid() && !Weak->IsDead()) ? Clickable() : EVisibility::Collapsed; })

		// team list
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(STextBlock)
			.Font(Font("Bold", 11))
			.ShadowOffset(FVector2D(1.f, 1.f))
			.Text_Lambda([Weak]()
			{
				const AVectraWorldState* State = Weak.IsValid() ? AVectraWorldState::Get(Weak.Get()) : nullptr;
				const FVectraTeam* Team = State ? State->FindTeamOf(MyId(Weak.Get())) : nullptr;
				if (!Team)
				{
					return FText::FromString(TEXT("Solo  -  look at a player and press T to invite them"));
				}
				FString Text = FString::Printf(TEXT("TEAM (%d/%d)"), Team->Members.Num(), AVectraWorldState::MaxTeamSize);
				for (const FVectraTeamMember& Member : Team->Members)
				{
					const FString Hero = VectraHeroes::IsValid(Member.Hero) ? VectraHeroes::Get(Member.Hero).Name : TEXT("no character");
					Text += FString::Printf(TEXT("\n%s%s  -  %s"), Member.Id == Team->Leader ? TEXT("* ") : TEXT("  "), *Member.Name, *Hero);
				}
				return FText::FromString(Text);
			})
		]

		// leave
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Left)
		.Padding(FMargin(0.f, 4.f))
		[
			SNew(SButton)
			.Visibility_Lambda([Weak]()
			{
				const AVectraWorldState* State = Weak.IsValid() ? AVectraWorldState::Get(Weak.Get()) : nullptr;
				return (Weak.IsValid() && Weak->IsInventoryOpen() && State && State->FindTeamOf(MyId(Weak.Get()))) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.OnClicked_Lambda([Weak]() { if (Weak.IsValid()) { Weak->ServerTeamLeave(); } return FReply::Handled(); })
			[
				SNew(STextBlock).Font(Font("Bold", 10)).Text(FText::FromString(TEXT("  Leave team  ")))
			]
		]

		// invite
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 6.f))
		[
			SNew(SBorder)
			.Visibility_Lambda([Weak]() { return (Weak.IsValid() && !Weak->PendingInviteFrom.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed; })
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(PanelColor)
			.Padding(FMargin(8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(Font("Bold", 11))
					.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.4f))
					.Text_Lambda([Weak]()
					{
						return FText::FromString(Weak.IsValid() ? FString::Printf(TEXT("%s invited you to their team\n(open your inventory to answer)"), *Weak->PendingInviteFrom) : FString());
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 0.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
					[
						SNew(SButton)
						.ButtonColorAndOpacity(FLinearColor(0.25f, 0.45f, 0.25f))
						.OnClicked_Lambda([Weak]() { if (Weak.IsValid()) { Weak->ServerTeamAccept(); } return FReply::Handled(); })
						[
							SNew(STextBlock).Font(Font("Bold", 11)).Text(FText::FromString(TEXT("  Accept  ")))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton)
						.OnClicked_Lambda([Weak]() { if (Weak.IsValid()) { Weak->ServerTeamDecline(); } return FReply::Handled(); })
						[
							SNew(STextBlock).Font(Font("Bold", 11)).Text(FText::FromString(TEXT("  Decline  ")))
						]
					]
				]
			]
		];
}

void SVectraGameHUD::KeypadAction(uint8 Action)
{
	if (!Character.IsValid())
	{
		return;
	}

	if (AActor* Target = Character->GetLockPanelTarget())
	{
		Character->ServerLockAction(Target, Action, KeypadEntry);
	}
	KeypadEntry.Reset();

	// a code went in: the window's job is done
	if (Action == VectraLocks::SubmitCode || Action == VectraLocks::SetCode || Action == VectraLocks::Remove)
	{
		Character->CloseLockPanel();
	}
}

TSharedRef<SWidget> SVectraGameHUD::MakeKeypad()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	auto LockVisual = [Weak]() -> uint8
	{
		const IVectraLockable* Lockable = Weak.IsValid() ? Cast<IVectraLockable>(Weak->GetLockPanelTarget()) : nullptr;
		return Lockable ? Lockable->GetLockVisual() : 0;
	};
	auto IsCodeLock = [LockVisual]() { return LockVisual() >= 2; };

	TSharedRef<SUniformGridPanel> Digits = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	const TCHAR* Keys[12] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"), TEXT("C"), TEXT("0"), TEXT("<") };
	for (int32 i = 0; i < 12; ++i)
	{
		const FString Key = Keys[i];
		Digits->AddSlot(i % 3, i / 3)
		[
			SNew(SBox).WidthOverride(56.f).HeightOverride(48.f)
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnClicked_Lambda([this, Key]()
				{
					if (Key == TEXT("C"))
					{
						KeypadEntry.Reset();
					}
					else if (Key == TEXT("<"))
					{
						KeypadEntry.LeftChopInline(1);
					}
					else if (KeypadEntry.Len() < 4)
					{
						KeypadEntry += Key;
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(Font("Bold", 16)).Text(FText::FromString(Key))
				]
			]
		];
	}

	auto Button = [](const TCHAR* Label, TFunction<void()> OnClick, TFunction<EVisibility()> GetVisibility) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.Visibility_Lambda([GetVisibility]() { return GetVisibility(); })
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Font(Font("Bold", 11)).Justification(ETextJustify::Center).Text(FText::FromString(Label))
			];
	};
	auto Always = []() { return EVisibility::Visible; };
	auto OnlyCode = [IsCodeLock]() { return IsCodeLock() ? EVisibility::Visible : EVisibility::Collapsed; };
	auto OnlyKey = [LockVisual]() { return LockVisual() == 1 ? EVisibility::Visible : EVisibility::Collapsed; };
	auto NotSetMode = [Weak]() { return (Weak.IsValid() && !Weak->IsLockPanelSetMode()) ? EVisibility::Visible : EVisibility::Collapsed; };

	return SNew(SBorder)
		.Visibility_Lambda([Weak]() { return (Weak.IsValid() && Weak->GetLockPanelTarget()) ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(PanelColor)
		.Padding(FMargin(16.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
			[
				SNew(STextBlock)
				.Font(Font("Bold", 14))
				.Text_Lambda([Weak, LockVisual]()
				{
					if (Weak.IsValid() && Weak->IsLockPanelSetMode())
					{
						return FText::FromString(TEXT("CODE LOCK  -  pick a 4 digit code"));
					}
					switch (LockVisual())
					{
					case 1:  return FText::FromString(TEXT("KEY LOCK"));
					case 2:  return FText::FromString(TEXT("CODE LOCK  (unlocked)"));
					case 3:  return FText::FromString(TEXT("CODE LOCK  (locked)"));
					default: return FText::FromString(TEXT("NO LOCK"));
					}
				})
			]
			// the code typed so far
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 8.f))
			[
				SNew(STextBlock)
				.Visibility_Lambda([IsCodeLock, Weak]() { return (IsCodeLock() || (Weak.IsValid() && Weak->IsLockPanelSetMode())) ? EVisibility::Visible : EVisibility::Collapsed; })
				.Font(Font("Bold", 24))
				.Text_Lambda([this]()
				{
					FString Shown = KeypadEntry;
					while (Shown.Len() < 4)
					{
						Shown += TEXT("_");
					}
					return FText::FromString(Shown);
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox)
				.Visibility_Lambda([IsCodeLock, Weak]() { return (IsCodeLock() || (Weak.IsValid() && Weak->IsLockPanelSetMode())) ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					Digits
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 0.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
				[
					Button(TEXT("Enter code"), [this]() { KeypadAction(VectraLocks::SubmitCode); },
						[OnlyCode, NotSetMode]() { return (OnlyCode() == EVisibility::Visible && NotSetMode() == EVisibility::Visible) ? EVisibility::Visible : EVisibility::Collapsed; })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
				[
					Button(TEXT("Set this as the code"), [this]() { KeypadAction(VectraLocks::SetCode); }, OnlyCode)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
				[
					Button(TEXT("Lock / unlock"), [this]() { KeypadAction(VectraLocks::ToggleLocked); }, NotSetMode)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
				[
					Button(TEXT("Make a key (75 wood)"), [this]() { KeypadAction(VectraLocks::MakeKey); }, OnlyKey)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
				[
					Button(TEXT("Take the lock off"), [this]() { KeypadAction(VectraLocks::Remove); }, NotSetMode)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f))
				[
					Button(TEXT("Close"), [this]() { KeypadEntry.Reset(); if (Character.IsValid()) { Character->CloseLockPanel(); } }, Always)
				]
			]
		];
}

TSharedRef<SWidget> SVectraGameHUD::MakeHeroSelect()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	auto IsTaken = [Weak](uint8 Hero)
	{
		const AVectraWorldState* State = Weak.IsValid() ? AVectraWorldState::Get(Weak.Get()) : nullptr;
		const FString Id = MyId(Weak.Get());
		const FVectraTeam* Team = State ? State->FindTeamOf(Id) : nullptr;
		return Team && Team->Members.ContainsByPredicate([Hero, &Id](const FVectraTeamMember& M) { return M.Hero == Hero && M.Id != Id; });
	};

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (uint8 Hero = VectraHeroes::None + 1; Hero < VectraHeroes::Count; ++Hero)
	{
		const VectraHeroes::FHeroInfo& Info = VectraHeroes::Get(Hero);
		const FString Body = FString::Printf(TEXT("%s\n\n[Q] %s\n[Z] %s\n\nPassive: %s"), Info.Role, Info.Tactical, Info.Ultimate, Info.Passive);

		Row->AddSlot()
		.AutoWidth()
		.Padding(FMargin(4.f))
		[
			SNew(SBox)
			.WidthOverride(190.f)
			.HeightOverride(260.f)
			[
				SNew(SButton)
				.IsEnabled_Lambda([IsTaken, Hero]() { return !IsTaken(Hero); })
				.ButtonColorAndOpacity_Lambda([Weak, Hero, Info]()
				{
					const UVectraAbilityComponent* Abilities = Weak.IsValid() ? Weak->GetAbilityComponent() : nullptr;
					const bool bMine = Abilities && Abilities->GetHero() == Hero;
					return FSlateColor(bMine ? Info.Color : Info.Color * 0.45f);
				})
				.OnClicked_Lambda([Weak, Hero]()
				{
					if (Weak.IsValid())
					{
						Weak->ServerPickHero(Hero);
						Weak->SetHeroSelectOpen(false);
					}
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font("Bold", 16)).Text(FText::FromString(FString(Info.Name).ToUpper()))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Font(Font("Regular", 10))
						.AutoWrapText(true)
						.Text(FText::FromString(Body))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 0.f))
					[
						SNew(STextBlock)
						.Font(Font("Bold", 10))
						.ColorAndOpacity(FLinearColor(1.f, 0.4f, 0.3f))
						.Visibility_Lambda([IsTaken, Hero]() { return IsTaken(Hero) ? EVisibility::Visible : EVisibility::Collapsed; })
						.Text(FText::FromString(TEXT("A teammate plays this")))
					]
				]
			]
		];
	}

	return SNew(SBorder)
		.Visibility_Lambda([Weak]() { return (Weak.IsValid() && Weak->IsHeroSelectOpen() && !Weak->IsDead()) ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(PanelColor)
		.Padding(FMargin(16.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(4.f, 0.f, 0.f, 8.f))
			[
				SNew(STextBlock).Font(Font("Bold", 16)).Text(FText::FromString(TEXT("PICK YOUR CHARACTER  (one of each per team)   -   H to close")))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				Row
			]
		];
}

TSharedRef<SWidget> SVectraGameHUD::MakeTechTree()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	const TArray<FVectraRecipe>& Recipes = VectraCrafting::GetRecipes();

	auto Crafting = [Weak]() -> UVectraCraftingComponent*
	{
		return Weak.IsValid() ? Weak->GetCraftingComponent() : nullptr;
	};

	TSharedRef<SVerticalBox> Trees = SNew(SVerticalBox);
	for (int32 Level = 1; Level <= 3; ++Level)
	{
		TArray<TPair<FString, TArray<int32>>> Branches;
		VectraCrafting::GetTechTree(Level, Branches);

		TSharedRef<SHorizontalBox> TreeColumns = SNew(SHorizontalBox);
		for (const TPair<FString, TArray<int32>>& Branch : Branches)
		{
			TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
			Column->AddSlot().AutoHeight().Padding(FMargin(2.f, 0.f, 2.f, 6.f))
			[
				SNew(STextBlock).Font(Font("Bold", 13)).Text(FText::FromString(Branch.Key.ToUpper()))
			];

			for (const int32 Index : Branch.Value)
			{
				const FVectraRecipe& Node = Recipes[Index];
				const FString NodeName = VectraItems::GetDisplayName(Node.Output).ToString();
				const int32 Needed = VectraCrafting::GetPrerequisite(Index);
				const int32 Price = Node.BlueprintScrap;

				// 0 learned, 1 can learn now, 2 next but can't afford, 3 locked behind the one before
				auto State = [Crafting, Weak, Index, Needed, Price]() -> int32
				{
					const UVectraCraftingComponent* Craft = Crafting();
					if (!Craft)
					{
						return 3;
					}
					if (Craft->IsKnown(Index))
					{
						return 0;
					}
					if (Needed != INDEX_NONE && !Craft->IsKnown(Needed))
					{
						return 3;
					}
					const int32 Have = (Weak.IsValid() && Weak->GetInventory()) ? Weak->GetInventory()->CountItem(TEXT("scrap")) : 0;
					return Have >= Price ? 1 : 2;
				};

				const FString NeededName = Needed != INDEX_NONE ? VectraItems::GetDisplayName(Recipes[Needed].Output).ToString() : FString();
				Column->AddSlot().AutoHeight().Padding(FMargin(2.f))
				[
					SNew(SBox)
					.WidthOverride(170.f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity_Lambda([State]()
						{
							switch (State())
							{
							case 0:  return FSlateColor(FLinearColor(0.20f, 0.50f, 0.22f));
							case 1:  return FSlateColor(FLinearColor(0.75f, 0.55f, 0.12f));
							case 2:  return FSlateColor(FLinearColor(0.40f, 0.32f, 0.12f));
							default: return FSlateColor(FLinearColor(0.18f, 0.18f, 0.18f));
							}
						})
						.OnClicked_Lambda([Crafting, Index, State]()
						{
							if (UVectraCraftingComponent* Craft = Crafting())
							{
								if (State() == 1)
								{
									Craft->RequestCraft(Index);   // unknown blueprint = learn it
								}
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock)
							.Font(Font("Regular", 10))
							.AutoWrapText(true)
							.Text_Lambda([State, NodeName, NeededName, Price]()
							{
								switch (State())
								{
								case 0:  return FText::FromString(FString::Printf(TEXT("%s\nLearned"), *NodeName));
								case 1:  return FText::FromString(FString::Printf(TEXT("%s\nLearn: %d Flux-Core"), *NodeName, Price));
								case 2:  return FText::FromString(FString::Printf(TEXT("%s\nNeeds %d Flux-Core"), *NodeName, Price));
								default: return FText::FromString(FString::Printf(TEXT("%s\nAfter %s"), *NodeName, *NeededName));
								}
							})
						]
					]
				];
			}

			TreeColumns->AddSlot().AutoWidth().Padding(FMargin(4.f, 0.f))
			[
				Column
			];
		}

		Trees->AddSlot().AutoHeight()
		[
			SNew(SBox)
			.Visibility_Lambda([Weak, Level]() { return (Weak.IsValid() && Weak->GetTechTreeLevel() == Level) ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				TreeColumns
			]
		];
	}

	return SNew(SBorder)
		.Visibility_Lambda([Weak]() { return (Weak.IsValid() && Weak->GetTechTreeLevel() > 0 && !Weak->IsDead()) ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(PanelColor)
		.Padding(FMargin(16.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(4.f, 0.f, 0.f, 4.f))
			[
				SNew(STextBlock)
				.Font(Font("Bold", 16))
				.Text_Lambda([Weak]()
				{
					const int32 Have = (Weak.IsValid() && Weak->GetInventory()) ? Weak->GetInventory()->CountItem(TEXT("scrap")) : 0;
					return FText::FromString(FString::Printf(TEXT("%s TECH TREE   -   %d Flux-Core   -   E or Tab to close"),
						*VectraCrafting::GetBenchName(Weak.IsValid() ? Weak->GetTechTreeLevel() : 1).ToUpper(), Have));
				})
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(4.f, 0.f, 0.f, 10.f))
			[
				SNew(STextBlock)
				.Font(Font("Regular", 11))
				.ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
				.Text(FText::FromString(TEXT("Each column is a branch: learn from the top down, in whichever branch you want first. Gold = ready to learn, green = learned, grey = learn the one above first.")))
			]
			// the Kinetic Forge tree now holds every epic and legendary gun, so let it scroll
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox)
				.MaxDesiredHeight(640.f)
				[
					SNew(SScrollBox)
					.Orientation(Orient_Vertical)
					+ SScrollBox::Slot()
					[
						SNew(SScrollBox)
						.Orientation(Orient_Horizontal)
						+ SScrollBox::Slot()
						[
							Trees
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> SVectraGameHUD::MakePauseMenu()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;

	auto MenuButton = [](const TCHAR* Label, TFunction<void()> OnClick)
	{
		return SNew(SButton)
			.HAlign(HAlign_Center)
			.ContentPadding(FMargin(20.f, 10.f))
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Font(Font("Bold", 16)).Text(FText::FromString(Label))
			];
	};

	return SNew(SBorder)
		.Visibility_Lambda([Weak]() { return (Weak.IsValid() && Weak->IsPauseMenuOpen()) ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(PanelColor)
		.Padding(FMargin(24.f))
		[
			SNew(SBox).WidthOverride(320.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 14.f))
				[
					SNew(STextBlock).Font(Font("Bold", 22)).Text(FText::FromString(TEXT("VECTRA")))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(3.f)
				[
					MenuButton(TEXT("RESUME"), [Weak]() { if (Weak.IsValid()) { Weak->SetPauseMenuOpen(false); } })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(3.f)
				[
					MenuButton(TEXT("LEAVE SERVER"), [Weak]() { if (Weak.IsValid()) { Weak->LeaveServer(); } })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(3.f)
				[
					MenuButton(TEXT("QUIT GAME"), [Weak]()
					{
						if (Weak.IsValid())
						{
							UKismetSystemLibrary::QuitGame(Weak.Get(), Cast<APlayerController>(Weak->GetController()), EQuitPreference::Quit, false);
						}
					})
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 12.f, 0.f, 0.f))
				[
					SNew(STextBlock).Font(Font("Regular", 10)).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
					.Text(FText::FromString(TEXT("The game keeps going while this is open. Leaving alive leaves you asleep in the world.")))
					.AutoWrapText(true)
				]
			]
		];
}

TSharedRef<SWidget> SVectraGameHUD::MakeDeathScreen()
{
	using namespace VectraHUD;

	TWeakObjectPtr<AShooterCharacter> Weak = Character;

	return SNew(SBorder)
		.Visibility_Lambda([Weak]()
		{
			return (Weak.IsValid() && Weak->IsDead() && Weak->GetRespawnOptions().Num() > 0 && !Weak->HasRequestedRespawn()) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(FLinearColor(0.08f, 0.f, 0.f, 0.8f))
		.Padding(FMargin(20.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 10.f))
			[
				SNew(STextBlock).Font(Font("Bold", 22)).Text(FText::FromString(TEXT("YOU DIED  -  where do you want to wake up?")))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				DeathList.ToSharedRef()
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 0.f))
			[
				SNew(SButton)
				.OnClicked_Lambda([Weak]() { if (Weak.IsValid()) { Weak->RequestRespawn(0); } return FReply::Handled(); })
				[
					SNew(STextBlock).Font(Font("Bold", 14)).Text(FText::FromString(TEXT("  Random beach  ")))
				]
			]
		];
}

void SVectraGameHUD::RebuildDeathList()
{
	using namespace VectraHUD;

	if (!DeathList.IsValid())
	{
		return;
	}
	DeathList->ClearChildren();

	if (!Character.IsValid() || !Character->IsDead())
	{
		return;
	}

	TWeakObjectPtr<AShooterCharacter> Weak = Character;
	for (const FVectraRespawnOption& Option : Character->GetRespawnOptions())
	{
		const double ReadyAt = DeathListTime + Option.ReadyInSeconds;
		const int32 BagId = Option.BagId;
		const FString Name = Option.Name;
		const int32 Distance = Option.DistanceMeters;

		DeathList->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 2.f))
		[
			SNew(SButton)
			.IsEnabled_Lambda([ReadyAt]() { return FPlatformTime::Seconds() >= ReadyAt; })
			.OnClicked_Lambda([Weak, BagId]() { if (Weak.IsValid()) { Weak->RequestRespawn(BagId); } return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Font(Font("Bold", 13))
				.Text_Lambda([Name, Distance, ReadyAt]()
				{
					const int32 Left = FMath::CeilToInt(ReadyAt - FPlatformTime::Seconds());
					const FString Status = Left > 0 ? FString::Printf(TEXT("ready in %d:%02d"), Left / 60, Left % 60) : FString(TEXT("ready"));
					return FText::FromString(FString::Printf(TEXT("  %s   %d m   %s  "), *Name, Distance, *Status));
				})
			]
		];
	}
}

int32 SVectraGameHUD::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	if (!Character.IsValid())
	{
		return Layer;
	}

	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC)
	{
		return Layer;
	}

	// building plan wheel goes on top of the world markers but is drawn first so a Jolt-X hit can't hide it
	if (UVectraBuildComponent* Build = Character->GetBuildComponent())
	{
		if (Build->IsWheelOpen())
		{
			Layer = PaintBuildWheel(AllottedGeometry, OutDrawElements, Layer);
		}
	}

	// Jolt-X hit: compass and markers are scrambled (static stripes until Astra makes a real effect)
	if (Character->IsHudDisrupted())
	{
		++Layer;
		const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
		const int32 Stripes = 14;
		const double Seed = FPlatformTime::Seconds() * 30.0;
		for (int32 i = 0; i < Stripes; ++i)
		{
			const float Y = Size.Y * FMath::Frac(float(i) / Stripes + float(FMath::Frac(Seed * 0.37 + i * 0.13)) * 0.05f);
			FSlateDrawElement::MakeBox(
				OutDrawElements,
				Layer,
				AllottedGeometry.ToPaintGeometry(FVector2f(Size.X, 3.f), FSlateLayoutTransform(FVector2f(0.f, Y))),
				VectraHUD::WhiteBrush(),
				ESlateDrawEffect::None,
				FLinearColor(0.5f, 0.8f, 1.f, 0.18f));
		}
		return Layer;
	}

	// server events (cargo airship landing spot): an orange square you can see from anywhere
	++Layer;
	for (TActorIterator<AVectraServerEvent> It(Character->GetWorld()); It; ++It)
	{
		FVector2D Screen;
		if (!It->HasMarker() || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, It->GetMarkerLocation() + FVector(0.f, 0.f, 600.f), Screen, false))
		{
			continue;
		}

		const float Size = 18.f;
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(FVector2f(float(Screen.X) - Size * 0.5f, float(Screen.Y) - Size * 0.5f))),
			VectraHUD::WhiteBrush(),
			ESlateDrawEffect::None,
			FLinearColor(1.f, 0.55f, 0.05f, 0.9f));
	}

	// the camera's yaw, so it also follows Warden's drone
	const float ViewYaw = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Yaw : PC->GetControlRotation().Yaw;
	if (!Character->IsMapOpen())
	{
		Layer = PaintCompass(AllottedGeometry, OutDrawElements, Layer, ViewYaw);
	}

	TArray<TPair<FVector, uint8>> Markers;
	Character->GetActiveMarkers(Markers);
	if (Markers.Num() == 0)
	{
		return Layer;
	}

	++Layer;
	for (const TPair<FVector, uint8>& Marker : Markers)
	{
		FVector2D Screen;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Marker.Key + FVector(0.f, 0.f, 60.f), Screen, false))
		{
			continue;
		}

		// 0 heat scan (red), 1 Warden's sense (orange), 2 recon drone (yellow)
		const FLinearColor Color = Marker.Value == 0 ? FLinearColor(1.f, 0.15f, 0.1f, 0.9f)
			: Marker.Value == 1 ? FLinearColor(1.f, 0.55f, 0.1f, 0.8f) : FLinearColor(1.f, 0.9f, 0.2f, 0.85f);
		const float Size = 14.f;

		FSlateDrawElement::MakeBox(
			OutDrawElements,
			Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(FVector2f(float(Screen.X) - Size * 0.5f, float(Screen.Y) - Size * 0.5f))),
			VectraHUD::WhiteBrush(),
			ESlateDrawEffect::None,
			Color);
	}
	return Layer;
}

int32 SVectraGameHUD::PaintCompass(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, float ViewYaw) const
{
	using namespace VectraHUD;

	// north is the top of the map (world -Y, like the editor's top view), so yaw -90 = 0°, yaw 0 (+X) = 90° east
	const float Bearing = FMath::Fmod(FMath::Fmod(ViewYaw + 90.f, 360.f) + 360.f, 360.f);

	const float StripWidth = 640.f;
	const float StripHeight = 34.f;
	const float StripTop = 14.f;
	const float DegreesShown = 120.f;
	const float PixelsPerDegree = StripWidth / DegreesShown;
	const float CentreX = float(AllottedGeometry.GetLocalSize().X) * 0.5f;
	const float LeftX = CentreX - StripWidth * 0.5f;

	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateFontInfo CardinalFont = Font("Bold", 13);
	const FSlateFontInfo NumberFont = Font("Regular", 9);
	const FSlateFontInfo ReadoutFont = Font("Bold", 12);
	const FLinearColor TickColor(1.f, 1.f, 1.f, 0.75f);
	const FLinearColor NorthColor(1.f, 0.35f, 0.25f, 1.f);

	auto DrawBox = [&](int32 InLayer, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, InLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
			WhiteBrush(), ESlateDrawEffect::None, Color);
	};
	auto DrawCentredText = [&](int32 InLayer, const FString& Text, const FSlateFontInfo& TextFont, float X, float Y, const FLinearColor& Color)
	{
		const FVector2D TextSize = Measure->Measure(Text, TextFont);
		FSlateDrawElement::MakeText(OutDrawElements, InLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(float(TextSize.X), float(TextSize.Y)), FSlateLayoutTransform(FVector2f(X - float(TextSize.X) * 0.5f, Y))),
			Text, TextFont, ESlateDrawEffect::None, Color);
	};

	// background
	const int32 BackLayer = LayerId + 1;
	DrawBox(BackLayer, LeftX, StripTop, StripWidth, StripHeight, PanelColor);

	// ticks every 5°, labels every 15°
	const int32 MarkLayer = LayerId + 2;
	const int32 FirstMark = FMath::CeilToInt((Bearing - DegreesShown * 0.5f) / 5.f) * 5;
	const int32 LastMark = FMath::FloorToInt((Bearing + DegreesShown * 0.5f) / 5.f) * 5;
	for (int32 Mark = FirstMark; Mark <= LastMark; Mark += 5)
	{
		const float X = CentreX + (float(Mark) - Bearing) * PixelsPerDegree;
		const int32 Deg = ((Mark % 360) + 360) % 360;

		// fade towards the ends of the strip
		const float Fade = 1.f - FMath::Clamp(FMath::Abs(X - CentreX) / (StripWidth * 0.5f), 0.f, 1.f) * 0.7f;

		if (Deg % 15 != 0)
		{
			DrawBox(MarkLayer, X - 0.5f, StripTop + StripHeight - 7.f, 1.f, 6.f, TickColor * FLinearColor(1.f, 1.f, 1.f, Fade));
			continue;
		}

		const bool bCardinal = Deg % 45 == 0;
		const FLinearColor Color = (Deg == 0 ? NorthColor : FLinearColor::White) * FLinearColor(1.f, 1.f, 1.f, Fade);
		DrawBox(MarkLayer, X - 1.f, StripTop + StripHeight - (bCardinal ? 11.f : 9.f), 2.f, bCardinal ? 10.f : 8.f, Color);

		static const TCHAR* Names[8] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		if (bCardinal)
		{
			DrawCentredText(MarkLayer, Names[Deg / 45], CardinalFont, X, StripTop + 2.f, Color);
		}
		else
		{
			DrawCentredText(MarkLayer, FString::FromInt(Deg), NumberFont, X, StripTop + 5.f, Color);
		}
	}

	// team pings and the base, at their direction from the camera (or your body)
	{
		FVector From = Character->GetActorLocation();
		if (const APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			if (PC->PlayerCameraManager)
			{
				From = PC->PlayerCameraManager->GetCameraLocation();
			}
		}
		for (const FVectraMapPing& Ping : Character->GetTeamPings())
		{
			const FVector To = FVector(Ping.Location) - From;
			if (To.SizeSquared2D() < 1.f)
			{
				continue;
			}
			const float PingBearing = SVectraMapPanel::BearingOf(FMath::RadiansToDegrees(FMath::Atan2(float(To.Y), float(To.X))));
			const float Delta = FMath::FindDeltaAngleDegrees(Bearing, PingBearing);
			if (FMath::Abs(Delta) > DegreesShown * 0.5f)
			{
				continue;
			}
			const float X = CentreX + Delta * PixelsPerDegree;
			const bool bBase = Ping.Kind == 1;
			const FLinearColor PingTint = bBase ? FLinearColor(0.3f, 0.85f, 1.f, 1.f) : FLinearColor(1.f, 0.85f, 0.2f, 1.f);
			const float Box = bBase ? 10.f : 8.f;
			DrawBox(MarkLayer, X - Box * 0.5f, StripTop + StripHeight - Box - 1.f, Box, Box, PingTint);
			DrawCentredText(MarkLayer, FString::Printf(TEXT("%s %dm"), bBase ? TEXT("Base") : TEXT(""), FMath::RoundToInt(float(To.Size2D()) / 100.f)).TrimStart(),
				NumberFont, X, StripTop + StripHeight + 24.f, PingTint);
		}
	}

	// centre pointer and the exact heading under the strip
	const int32 TopLayer = LayerId + 3;
	DrawBox(TopLayer, CentreX - 1.f, StripTop - 4.f, 2.f, StripHeight + 4.f, FLinearColor(1.f, 0.85f, 0.2f, 1.f));
	const int32 Heading = FMath::RoundToInt(Bearing) % 360;
	DrawBox(BackLayer, CentreX - 26.f, StripTop + StripHeight + 2.f, 52.f, 20.f, PanelColor);
	DrawCentredText(TopLayer, FString::Printf(TEXT("%03d\u00B0"), Heading), ReadoutFont, CentreX, StripTop + StripHeight + 3.f, FLinearColor::White);

	return TopLayer;
}

int32 SVectraGameHUD::PaintBuildWheel(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	using namespace VectraHUD;

	const UVectraBuildComponent* Build = Character.IsValid() ? Character->GetBuildComponent() : nullptr;
	if (!Build)
	{
		return LayerId;
	}

	const TArray<EVectraPieceType>& Order = UVectraBuildComponent::GetPieceOrder();
	const int32 Count = Order.Num();
	const int32 Hover = Build->GetWheelHover();
	const int32 Current = Build->GetPieceIndex();

	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f Centre = Size * 0.5f;
	const float Radius = FMath::Min(330.f, FMath::Min(Size.X, Size.Y) * 0.38f);
	const float TileW = 118.f;
	const float TileH = 56.f;

	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateFontInfo NameFont = Font("Bold", 10);
	const FSlateFontInfo SmallFont = Font("Regular", 9);
	const FSlateFontInfo TitleFont = Font("Bold", 15);

	const int32 BackLayer = LayerId + 1;
	const int32 TileLayer = LayerId + 2;
	const int32 TextLayer = LayerId + 3;

	auto DrawBox = [&](int32 InLayer, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, InLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
			WhiteBrush(), ESlateDrawEffect::None, Color);
	};
	auto DrawCentredText = [&](int32 InLayer, const FString& Text, const FSlateFontInfo& TextFont, float X, float Y, const FLinearColor& Color)
	{
		const FVector2D TextSize = Measure->Measure(Text, TextFont);
		FSlateDrawElement::MakeText(OutDrawElements, InLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(float(TextSize.X), float(TextSize.Y)), FSlateLayoutTransform(FVector2f(X - float(TextSize.X) * 0.5f, Y))),
			Text, TextFont, ESlateDrawEffect::None, Color);
	};

	// splits a name onto two lines when it doesn't fit the tile
	auto WrapName = [&](const FString& Name) -> FString
	{
		if (Measure->Measure(Name, NameFont).X <= TileW - 8.f)
		{
			return Name;
		}
		int32 Best = INDEX_NONE;
		for (int32 i = 0; i < Name.Len(); ++i)
		{
			if (Name[i] == TEXT(' ') && (Best == INDEX_NONE || FMath::Abs(i - Name.Len() / 2) < FMath::Abs(Best - Name.Len() / 2)))
			{
				Best = i;
			}
		}
		return Best == INDEX_NONE ? Name : Name.Left(Best) + TEXT("\n") + Name.Mid(Best + 1);
	};

	// colour strip per kind of piece (placeholder until Astra styles it, #17)
	auto GroupColor = [](EVectraPieceType Type) -> FLinearColor
	{
		switch (Type)
		{
		case EVectraPieceType::Foundation:
		case EVectraPieceType::Floor:
		case EVectraPieceType::FloorFrame:
		case EVectraPieceType::Roof:
		case EVectraPieceType::Stairs:
			return FLinearColor(0.25f, 0.55f, 0.95f, 1.f);   // floors and levels
		case EVectraPieceType::Door:
		case EVectraPieceType::DoubleDoor:
		case EVectraPieceType::GarageDoor:
		case EVectraPieceType::WindowBars:
			return FLinearColor(0.95f, 0.55f, 0.15f, 1.f);   // doors and defences
		case EVectraPieceType::ToolCupboard:
			return FLinearColor(0.35f, 0.85f, 0.40f, 1.f);   // base claim
		default:
			return FLinearColor(0.75f, 0.75f, 0.75f, 1.f);   // walls
		}
	};

	// dim the world behind the wheel
	DrawBox(BackLayer, 0.f, 0.f, Size.X, Size.Y, FLinearColor(0.f, 0.f, 0.f, 0.35f));

	const float Step = 2.f * PI / Count;
	for (int32 i = 0; i < Count; ++i)
	{
		const EVectraPieceType Type = Order[i];
		const float Angle = Step * i;   // 0 = top, clockwise
		const FVector2f TileCentre = Centre + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius;
		const float X = TileCentre.X - TileW * 0.5f;
		const float Y = TileCentre.Y - TileH * 0.5f;

		bool bAffordable = false;
		Build->GetPieceCostText(Type, bAffordable);

		const bool bHover = i == Hover;
		const bool bCurrent = i == Current;
		const float Grow = bHover ? 6.f : 0.f;

		const FLinearColor TileColor = bHover ? FLinearColor(0.85f, 0.65f, 0.15f, 0.95f)
			: bCurrent ? FLinearColor(0.18f, 0.32f, 0.20f, 0.90f) : PanelColor;
		DrawBox(TileLayer, X - Grow, Y - Grow, TileW + Grow * 2.f, TileH + Grow * 2.f, TileColor);
		DrawBox(TileLayer, X - Grow, Y - Grow, 5.f, TileH + Grow * 2.f, GroupColor(Type));

		const FString Name = WrapName(VectraBuild::GetPieceName(Type).ToString());
		const FLinearColor NameColor = bHover ? FLinearColor::Black : (bAffordable ? FLinearColor::White : FLinearColor(1.f, 0.45f, 0.4f, 1.f));
		const float NameH = float(Measure->Measure(Name, NameFont).Y);
		DrawCentredText(TextLayer, Name, NameFont, TileCentre.X + 2.f, TileCentre.Y - NameH * 0.5f - (bCurrent ? 6.f : 0.f), NameColor);
		if (bCurrent)
		{
			DrawCentredText(TextLayer, TEXT("in hand"), SmallFont, TileCentre.X + 2.f, TileCentre.Y + NameH * 0.5f - 4.f, bHover ? FLinearColor::Black : FLinearColor(0.6f, 1.f, 0.6f, 1.f));
		}
	}

	// centre: the hovered piece and its cost
	const float Inner = 125.f;
	DrawBox(TileLayer, Centre.X - Inner, Centre.Y - 44.f, Inner * 2.f, 88.f, PanelColor);

	const int32 Shown = Hover != INDEX_NONE ? Hover : Current;
	if (Order.IsValidIndex(Shown))
	{
		bool bAffordable = false;
		const FString Cost = Build->GetPieceCostText(Order[Shown], bAffordable);
		DrawCentredText(TextLayer, VectraBuild::GetPieceName(Order[Shown]).ToString(), TitleFont, Centre.X, Centre.Y - 38.f, FLinearColor::White);
		DrawCentredText(TextLayer, Cost, SmallFont, Centre.X, Centre.Y - 10.f, bAffordable ? FLinearColor(0.8f, 0.8f, 0.8f, 1.f) : FLinearColor(1.f, 0.45f, 0.4f, 1.f));
	}
	DrawCentredText(TextLayer, Hover != INDEX_NONE ? TEXT("Release to pick") : TEXT("Move the mouse to a piece"), SmallFont, Centre.X, Centre.Y + 18.f, FLinearColor(1.f, 0.85f, 0.2f, 1.f));

	// pointer dot
	const FVector2D Pointer = Build->GetWheelPointer();
	const FVector2f Dot = Centre + FVector2f(float(Pointer.X), -float(Pointer.Y)) * (Radius - TileH);
	DrawBox(TextLayer, Dot.X - 5.f, Dot.Y - 5.f, 10.f, 10.f, FLinearColor(1.f, 0.85f, 0.2f, 1.f));

	return TextLayer;
}
