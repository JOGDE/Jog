// Vectra - main menu built in Slate: play (server browser), skin shop, settings, quit

#include "UI/SVectraMainMenu.h"
#include "Menu/VectraServerBrowserSubsystem.h"
#include "Menu/VectraProfileSubsystem.h"
#include "Menu/VectraPartySubsystem.h"
#include "Cosmetics/VectraSkinTypes.h"
#include "Combat/VectraHeroTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Audio/VectraSound.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"

namespace VectraMenu
{
	static const FSlateBrush* WhiteBrush()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	static FSlateFontInfo Font(const char* Style, int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Style, Size);
	}

	static const FLinearColor Background(0.03f, 0.03f, 0.035f, 1.f);
	static const FLinearColor Panel(0.08f, 0.08f, 0.09f, 0.95f);
	static const FLinearColor Row(0.12f, 0.12f, 0.13f, 1.f);
	static const FLinearColor Dim(0.65f, 0.65f, 0.65f);
	static const FLinearColor Warn(1.f, 0.45f, 0.3f);
	static const FLinearColor Good(0.45f, 0.9f, 0.5f);

	static const int32 FrameCaps[] = { 0, 60, 120, 144, 240 };
	static const TCHAR* QualityNames[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") };
	static const TCHAR* WindowModeNames[] = { TEXT("Fullscreen"), TEXT("Borderless window"), TEXT("Window") };

	static TSharedRef<SWidget> Text(const FString& InText, int32 Size = 12, const char* Style = "Regular", FLinearColor Color = FLinearColor::White)
	{
		return SNew(STextBlock).Font(Font(Style, Size)).ColorAndOpacity(Color).Text(FText::FromString(InText));
	}

	static TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, int32 Size = 12)
	{
		return SNew(SButton)
			.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
			.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
			.ContentPadding(FMargin(12.f, 6.f))
			.OnClicked_Lambda([OnClick]() { if (OnClick) { OnClick(); } return FReply::Handled(); })
			[
				SNew(STextBlock).Font(Font("Bold", Size)).Text(FText::FromString(Label))
			];
	}

	/** "2d 5h ago" since a unix time */
	static FString TimeAgo(int64 Unix)
	{
		if (Unix <= 0)
		{
			return TEXT("-");
		}
		const int64 Seconds = FMath::Max<int64>(0, FDateTime::UtcNow().ToUnixTimestamp() - Unix);
		const int64 Days = Seconds / 86400;
		const int64 Hours = (Seconds % 86400) / 3600;
		const int64 Minutes = (Seconds % 3600) / 60;
		if (Days > 0)
		{
			return FString::Printf(TEXT("%lldd %lldh ago"), Days, Hours);
		}
		if (Hours > 0)
		{
			return FString::Printf(TEXT("%lldh %lldm ago"), Hours, Minutes);
		}
		return Minutes > 0 ? FString::Printf(TEXT("%lldm ago"), Minutes) : FString(TEXT("just now"));
	}

	/** "3d 4h" until a unix time */
	static FString TimeUntil(int64 Unix)
	{
		if (Unix <= 0)
		{
			return TEXT("-");
		}
		const int64 Seconds = Unix - FDateTime::UtcNow().ToUnixTimestamp();
		if (Seconds <= 0)
		{
			return TEXT("wiping");
		}
		const int64 Days = Seconds / 86400;
		const int64 Hours = (Seconds % 86400) / 3600;
		const int64 Minutes = (Seconds % 3600) / 60;
		return Days > 0 ? FString::Printf(TEXT("%lldd %lldh"), Days, Hours) : FString::Printf(TEXT("%lldh %lldm"), Hours, Minutes);
	}
}

// =====================================================================================
//  Frame
// =====================================================================================

void SVectraMainMenu::Construct(const FArguments& InArgs)
{
	using namespace VectraMenu;

	OwningPlayer = InArgs._OwningPlayer;
	Browser = UVectraServerBrowserSubsystem::Get(OwningPlayer.Get());
	Profile = UVectraProfileSubsystem::Get(OwningPlayer.Get());
	Party = UVectraPartySubsystem::Get(OwningPlayer.Get());

	if (Browser.IsValid())
	{
		ErrorMessage = Browser->TakeLastError();
		ServersHandle = Browser->OnServersUpdated.AddSP(this, &SVectraMainMenu::RebuildServerList);
	}
	if (Profile.IsValid())
	{
		ProfileHandle = Profile->OnProfileChanged.AddSP(this, &SVectraMainMenu::RebuildShop);
	}
	if (Party.IsValid())
	{
		PartyHandle = Party->OnPartyChanged.AddSP(this, &SVectraMainMenu::RebuildParty);
	}

	LoadVideoSettings();

	TWeakPtr<SVectraMainMenu> WeakMenu = SharedThis(this);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(Background)
		.Padding(FMargin(40.f, 30.f))
		[
			SNew(SHorizontalBox)

			// ---------- left: title and navigation ----------
			+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 30.f, 0.f))
			[
				SNew(SBox).WidthOverride(260.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 30.f))
					[
						Text(TEXT("VECTRA"), 40, "Bold")
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f)
					[
						MakeNavButton(TEXT("PLAY"), [this]() { ShowPage(Servers); SetBrowserTab(0); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f)
					[
						MakeNavButton(TEXT("PARTY"), [this]() { ShowPage(PartyPage); if (Party.IsValid()) { Party->RefreshFriends(); } RebuildParty(); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f)
					[
						MakeNavButton(TEXT("SKIN SHOP"), [this]() { ShowPage(Shop); RebuildShop(); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f)
					[
						MakeNavButton(TEXT("SETTINGS"), [this]() { LoadVideoSettings(); ShowPage(Settings); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f)
					[
						MakeNavButton(TEXT("QUIT"), [this]() { Quit(); })
					]
					+ SVerticalBox::Slot().FillHeight(1.f)
					[
						SNew(SSpacer)
					]
					// party at a glance (and a nudge when someone invited us)
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
					[
						SNew(STextBlock)
						.Font(Font("Bold", 12))
						.ColorAndOpacity(Good)
						.AutoWrapText(true)
						.Text_Lambda([WeakMenu]()
						{
							TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
							if (!Self.IsValid() || !Self->Party.IsValid())
							{
								return FText::GetEmpty();
							}
							const UVectraPartySubsystem* P = Self->Party.Get();
							if (P->GetInvites().Num() > 0)
							{
								return FText::FromString(FString::Printf(TEXT("%s invited you to a party (PARTY)"), *P->GetInvites().Last().FromName));
							}
							if (P->IsInParty())
							{
								return FText::FromString(FString::Printf(TEXT("In a party of %d%s"), P->GetMemberNames().Num(), P->IsLeader() ? TEXT(" (leader)") : TEXT("")));
							}
							return FText::GetEmpty();
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Font(Font("Bold", 14))
						.ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.3f))
						.Text_Lambda([WeakMenu]()
						{
							TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
							if (!Self.IsValid() || !Self->Profile.IsValid())
							{
								return FText::GetEmpty();
							}
							return FText::FromString(FString::Printf(TEXT("%d %s"), Self->Profile->GetCoins(), *Self->Profile->CurrencyName));
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Font(Font("Regular", 11))
						.ColorAndOpacity(Dim)
						.Text_Lambda([WeakMenu]()
						{
							TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
							return (Self.IsValid() && Self->Profile.IsValid()) ? FText::FromString(Self->Profile->GetPlayerName()) : FText::GetEmpty();
						})
					]
				]
			]

			// ---------- right: the page ----------
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush())
				.BorderBackgroundColor(Panel)
				.Padding(FMargin(24.f))
				[
					SAssignNew(Switcher, SWidgetSwitcher)
					+ SWidgetSwitcher::Slot()[ MakeHomePage() ]
					+ SWidgetSwitcher::Slot()[ MakeServersPage() ]
					+ SWidgetSwitcher::Slot()[ MakeShopPage() ]
					+ SWidgetSwitcher::Slot()[ MakeSettingsPage() ]
					+ SWidgetSwitcher::Slot()[ MakePartyPage() ]
				]
			]
		]
	];

	ShowPage(Home);
}

SVectraMainMenu::~SVectraMainMenu()
{
	if (Browser.IsValid())
	{
		Browser->OnServersUpdated.Remove(ServersHandle);
	}
	if (Profile.IsValid())
	{
		Profile->OnProfileChanged.Remove(ProfileHandle);
	}
	if (Party.IsValid())
	{
		Party->OnPartyChanged.Remove(PartyHandle);
	}
}

UWorld* SVectraMainMenu::GetWorld() const
{
	return OwningPlayer.IsValid() ? OwningPlayer->GetWorld() : nullptr;
}

FReply SVectraMainMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	// Esc goes back to the home page
	if (InKeyEvent.GetKey() == EKeys::Escape && Switcher.IsValid() && Switcher->GetActiveWidgetIndex() != Home)
	{
		ShowPage(Home);
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

TSharedRef<SWidget> SVectraMainMenu::MakeNavButton(const FString& Label, TFunction<void()> OnClick)
{
	return SNew(SButton)
		.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
		.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
		.ContentPadding(FMargin(16.f, 10.f))
		.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[
			SNew(STextBlock).Font(VectraMenu::Font("Bold", 18)).Text(FText::FromString(Label))
		];
}

void SVectraMainMenu::ShowPage(int32 Page)
{
	if (Switcher.IsValid())
	{
		Switcher->SetActiveWidgetIndex(Page);
	}
}

void SVectraMainMenu::Quit()
{
	if (UWorld* World = GetWorld())
	{
		UKismetSystemLibrary::QuitGame(World, OwningPlayer.Get(), EQuitPreference::Quit, false);
	}
}

// =====================================================================================
//  Home
// =====================================================================================

TSharedRef<SWidget> SVectraMainMenu::MakeHomePage()
{
	using namespace VectraMenu;

	TWeakPtr<SVectraMainMenu> WeakMenu = SharedThis(this);

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
		[
			Text(TEXT("Survive. Build. Raid. Wipes every week."), 18, "Bold")
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
		[
			SNew(STextBlock)
			.Font(Font("Bold", 12))
			.ColorAndOpacity(Warn)
			.AutoWrapText(true)
			.Visibility_Lambda([WeakMenu]()
			{
				TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
				return (Self.IsValid() && !Self->ErrorMessage.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Text_Lambda([WeakMenu]()
			{
				TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
				return Self.IsValid() ? FText::FromString(Self->ErrorMessage) : FText::GetEmpty();
			})
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Text(TEXT("PLAY: find a server, connect by address, or host your own.\nSKIN SHOP: skins for every character, bought with coins you earn by playing."), 12, "Regular", Dim)
		];
}

// =====================================================================================
//  Server browser
// =====================================================================================

TSharedRef<SWidget> SVectraMainMenu::MakeServersPage()
{
	using namespace VectraMenu;

	TWeakPtr<SVectraMainMenu> WeakMenu = SharedThis(this);

	auto TabButton = [this, WeakMenu](const FString& Label, int32 Tab)
	{
		return SNew(SButton)
			.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
			.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
			.ContentPadding(FMargin(12.f, 6.f))
			.OnClicked_Lambda([this, Tab]() { SetBrowserTab(Tab); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Font(Font("Bold", 12))
				.ColorAndOpacity_Lambda([WeakMenu, Tab]()
				{
					TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
					return FSlateColor((Self.IsValid() && Self->BrowserTab == Tab) ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor::White);
				})
				.Text(FText::FromString(Label))
			];
	};

	auto Header = [](const FString& Label, float Width)
	{
		return SNew(SBox).WidthOverride(Width)[ Text(Label, 11, "Bold", Dim) ];
	};

	return SNew(SVerticalBox)

		// tabs + refresh
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)[ TabButton(TEXT("ALL SERVERS"), 0) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)[ TabButton(TEXT("PLAYED BEFORE"), 1) ]
			+ SHorizontalBox::Slot().FillWidth(1.f)[ SNew(SSpacer) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)[ Button(TEXT("REFRESH"), [this]() { RefreshServers(); }) ]
		]

		// status line
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(2.f, 0.f, 0.f, 6.f))
		[
			SNew(STextBlock)
			.Font(Font("Regular", 11))
			.ColorAndOpacity(Dim)
			.Text_Lambda([WeakMenu]()
			{
				TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
				return (Self.IsValid() && Self->Browser.IsValid()) ? FText::FromString(Self->Browser->GetStatus()) : FText::GetEmpty();
			})
		]

		// column headers
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(8.f, 0.f, 8.f, 4.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(TEXT("SERVER"), 11, "Bold", Dim) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Header(TEXT("PLAYERS"), 90.f) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Header(TEXT("WIPED"), 110.f) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Header(TEXT("NEXT WIPE"), 100.f) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Header(TEXT("PING"), 60.f) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Header(TEXT(""), 90.f) ]
		]

		// the list
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(ServerList, SVerticalBox)
			]
		]

		// direct connect
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 12.f, 0.f, 0.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				Text(TEXT("Direct connect"), 12, "Bold")
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				SAssignNew(AddressBox, SEditableTextBox)
				.HintText(FText::FromString(TEXT("192.168.1.20:7777")))
				.OnTextCommitted_Lambda([this](const FText& Value, ETextCommit::Type Commit)
				{
					if (Commit == ETextCommit::OnEnter && Browser.IsValid())
					{
						Browser->DirectConnect(Value.ToString());
					}
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Button(TEXT("CONNECT"), [this]()
				{
					if (Browser.IsValid() && AddressBox.IsValid())
					{
						Browser->DirectConnect(AddressBox->GetText().ToString());
					}
				})
			]
		]

		// host
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 8.f, 0.f, 0.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				Text(TEXT("Host a game"), 12, "Bold")
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				SAssignNew(HostNameBox, SEditableTextBox)
				.HintText(FText::FromString(TEXT("Server name")))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 4.f, 0.f))
			[
				Text(TEXT("Max players"), 11, "Regular", Dim)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				SNew(SBox).WidthOverride(70.f)
				[
					SNew(SSpinBox<int32>)
					.MinValue(1).MaxValue(300)
					.Value_Lambda([this]() { return HostMaxPlayers; })
					.OnValueChanged_Lambda([this](int32 Value) { HostMaxPlayers = Value; })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				SNew(SCheckBox)
				.IsChecked_Lambda([this]() { return bHostLan ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bHostLan = State == ECheckBoxState::Checked; })
				[
					Text(TEXT("LAN only"), 11)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Button(TEXT("HOST"), [this]()
				{
					if (Browser.IsValid())
					{
						Browser->HostGame(HostNameBox.IsValid() ? HostNameBox->GetText().ToString() : FString(), HostMaxPlayers, bHostLan);
					}
				})
			]
		];
}

void SVectraMainMenu::SetBrowserTab(int32 Tab)
{
	BrowserTab = Tab;
	RebuildServerList();

	// both tabs show live info (players, wipe), so both search
	RefreshServers();
}

void SVectraMainMenu::RefreshServers()
{
	if (Browser.IsValid())
	{
		Browser->FindServers(false);
	}
}

TSharedRef<SWidget> SVectraMainMenu::MakeServerRow(const FString& Title, const FString& Subtitle, const FVectraServerEntry* Live, TFunction<void()> OnJoin)
{
	using namespace VectraMenu;

	const bool bFull = Live && Live->MaxPlayers > 0 && Live->Players >= Live->MaxPlayers;
	const FString Players = Live ? FString::Printf(TEXT("%d / %d"), Live->Players, Live->MaxPlayers) : FString(TEXT("-"));
	const FString Wiped = Live ? TimeAgo(Live->WipeStartUnix) : FString(TEXT("-"));
	const FString NextWipe = Live ? TimeUntil(Live->WipeEndUnix) : FString(TEXT("-"));
	const FString Ping = Live ? FString::Printf(TEXT("%d"), Live->PingMs) : FString(TEXT("-"));

	return SNew(SBorder)
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(Row)
		.Padding(FMargin(8.f, 4.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Text(Title, 12, "Bold") ]
				+ SVerticalBox::Slot().AutoHeight()[ Text(Subtitle, 10, "Regular", Dim) ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(90.f)[ Text(Players, 11, "Regular", bFull ? Warn : FLinearColor::White) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(110.f)[ Text(Wiped, 11, "Bold", Good) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(100.f)[ Text(NextWipe, 11) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(60.f)[ Text(Ping, 11) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(90.f)
				[
					SNew(SButton)
					.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
					.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
					.IsEnabled(!bFull)
					.HAlign(HAlign_Center)
					.OnClicked_Lambda([OnJoin]() { OnJoin(); return FReply::Handled(); })
					[
						SNew(STextBlock).Font(Font("Bold", 12)).Text(FText::FromString(bFull ? TEXT("FULL") : TEXT("JOIN")))
					]
				]
			]
		];
}

void SVectraMainMenu::RebuildServerList()
{
	using namespace VectraMenu;

	if (!ServerList.IsValid() || !Browser.IsValid())
	{
		return;
	}
	ServerList->ClearChildren();

	const TArray<FVectraServerEntry>& Live = Browser->GetServers();

	// ---------- played before: every server this player joined, newest first ----------
	if (BrowserTab == 1)
	{
		if (!Profile.IsValid() || Profile->GetPlayedServers().Num() == 0)
		{
			ServerList->AddSlot().AutoHeight().Padding(8.f)[ Text(TEXT("Servers you join show up here."), 12, "Regular", Dim) ];
			return;
		}
		for (const FVectraPlayedServer& Played : Profile->GetPlayedServers())
		{
			const FVectraServerEntry* Found = Live.FindByPredicate([&Played](const FVectraServerEntry& E) { return !E.Address.IsEmpty() && E.Address == Played.Address; });
			const FString Title = Found ? Found->Name : (Played.Name.IsEmpty() ? Played.Address : Played.Name);
			const FString Subtitle = FString::Printf(TEXT("%s   -   last played %s%s"), *Played.Address, *TimeAgo(Played.LastJoinedUnix),
				Found ? TEXT("") : TEXT("   -   not found right now"));
			const FString Address = Played.Address;
			const FString Name = Title;
			ServerList->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
			[
				MakeServerRow(Title, Subtitle, Found, [this, Address, Name]() { if (Browser.IsValid()) { Browser->DirectConnect(Address, Name); } })
			];
		}
		return;
	}

	// ---------- all servers: most players first ----------
	for (const FVectraServerEntry& Entry : Live)
	{
		const int32 Index = Entry.ResultIndex;
		const bool bPlayed = Profile.IsValid() && Profile->HasPlayedOn(Entry.Address);
		FString Subtitle = Entry.Map;
		if (Entry.WipeNumber > 0)
		{
			Subtitle += FString::Printf(TEXT("   -   wipe %d"), Entry.WipeNumber);
		}
		if (bPlayed)
		{
			Subtitle += TEXT("   -   played before");
		}
		ServerList->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
		[
			MakeServerRow(Entry.Name, Subtitle, &Entry, [this, Index]() { if (Browser.IsValid()) { Browser->JoinServer(Index); } })
		];
	}
}

// =====================================================================================
//  Skin shop
// =====================================================================================

TSharedRef<SWidget> SVectraMainMenu::MakeShopPage()
{
	using namespace VectraMenu;

	TWeakPtr<SVectraMainMenu> WeakMenu = SharedThis(this);

	TSharedRef<SHorizontalBox> HeroTabs = SNew(SHorizontalBox);
	for (uint8 Hero = VectraHeroes::Vex; Hero < VectraHeroes::Count; ++Hero)
	{
		const VectraHeroes::FHeroInfo& Info = VectraHeroes::Get(Hero);
		HeroTabs->AddSlot().AutoWidth().Padding(2.f)
		[
			SNew(SButton)
			.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
			.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
			.ContentPadding(FMargin(14.f, 6.f))
			.OnClicked_Lambda([this, Hero]() { ShopHero = Hero; ShopMessage.Reset(); RebuildShop(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Font(Font("Bold", 13))
				.ColorAndOpacity_Lambda([WeakMenu, Hero, Color = Info.Color]()
				{
					TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
					return FSlateColor((Self.IsValid() && Self->ShopHero == Hero) ? Color : FLinearColor::White);
				})
				.Text(FText::FromString(FString(Info.Name).ToUpper()))
			]
		];
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 4.f))
		[
			Text(TEXT("SKIN SHOP"), 18, "Bold")
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SNew(STextBlock)
			.Font(Font("Regular", 11))
			.ColorAndOpacity(Dim)
			.Text_Lambda([WeakMenu]()
			{
				TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
				if (!Self.IsValid() || !Self->Profile.IsValid())
				{
					return FText::GetEmpty();
				}
				const UVectraProfileSubsystem* P = Self->Profile.Get();
				return FText::FromString(FString::Printf(TEXT("Earn %s by playing: %d every %d minutes on a server, plus %d for each wipe you play an hour of."),
					*P->CurrencyName, P->CoinsPerPayout, FMath::RoundToInt(P->PayoutMinutes), P->WipeBonusCoins));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			HeroTabs
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(2.f, 0.f, 0.f, 6.f))
		[
			SNew(STextBlock)
			.Font(Font("Bold", 12))
			.ColorAndOpacity(Warn)
			.Text_Lambda([WeakMenu]()
			{
				TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
				return Self.IsValid() ? FText::FromString(Self->ShopMessage) : FText::GetEmpty();
			})
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(ShopList, SVerticalBox)
			]
		];
}

const FSlateBrush* SVectraMainMenu::GetIconBrush(FName SkinId)
{
	if (TSharedPtr<FSlateBrush>* Found = IconBrushes.Find(SkinId))
	{
		return Found->Get();
	}

	const FVectraSkinRow* Skin = VectraSkins::Find(SkinId);
	UTexture2D* Texture = (Skin && !Skin->Icon.IsNull()) ? Skin->Icon.LoadSynchronous() : nullptr;
	if (!Texture)
	{
		IconBrushes.Add(SkinId, nullptr);
		return nullptr;
	}

	IconTextures.Emplace(Texture);
	TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
	Brush->SetResourceObject(Texture);
	Brush->ImageSize = FVector2D(72.f, 72.f);
	IconBrushes.Add(SkinId, Brush);
	return Brush.Get();
}

void SVectraMainMenu::RebuildShop()
{
	using namespace VectraMenu;

	if (!ShopList.IsValid() || !Profile.IsValid())
	{
		return;
	}
	ShopList->ClearChildren();

	const FName Equipped = Profile->GetEquippedSkin(ShopHero);

	for (const TPair<FName, FVectraSkinRow>& Pair : VectraSkins::GetAll())
	{
		const FVectraSkinRow& Skin = Pair.Value;
		const FName Id = Pair.Key;
		if (Skin.Hero != ShopHero || (Skin.bHiddenInShop && !Profile->OwnsSkin(Id)))
		{
			continue;
		}

		const bool bOwned = Profile->OwnsSkin(Id);
		const bool bWearing = Id == Equipped;

		// picture if the art exists, otherwise the placeholder colour
		const FSlateBrush* Icon = GetIconBrush(Id);
		TSharedRef<SWidget> Picture = Icon
			? StaticCastSharedRef<SWidget>(SNew(SImage).Image(Icon))
			: StaticCastSharedRef<SWidget>(SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Skin.Tint));

		FString ActionLabel;
		if (bWearing)
		{
			ActionLabel = TEXT("EQUIPPED");
		}
		else if (bOwned)
		{
			ActionLabel = TEXT("EQUIP");
		}
		else
		{
			ActionLabel = FString::Printf(TEXT("BUY  %d"), Skin.Price);
		}

		ShopList->AddSlot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(Row)
			.Padding(FMargin(8.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 12.f, 0.f))
				[
					SNew(SBox).WidthOverride(72.f).HeightOverride(72.f)[ Picture ]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ Text(Skin.DisplayName.ToString(), 14, "Bold") ]
					+ SVerticalBox::Slot().AutoHeight()[ Text(VectraSkins::GetRarityName(Skin.Rarity).ToString(), 11, "Bold", VectraSkins::GetRarityColor(Skin.Rarity)) ]
					+ SVerticalBox::Slot().AutoHeight()[ Text(Skin.Description.ToString(), 11, "Regular", Dim) ]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(130.f)
					[
						SNew(SButton)
						.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
						.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
						.IsEnabled(!bWearing)
						.HAlign(HAlign_Center)
						.ContentPadding(FMargin(10.f, 8.f))
						.OnClicked_Lambda([this, Id, bOwned]()
						{
							if (!Profile.IsValid())
							{
								return FReply::Handled();
							}
							ShopMessage.Reset();
							if (!bOwned)
							{
								FText Reason;
								if (!Profile->BuySkin(Id, Reason))
								{
									ShopMessage = Reason.ToString();
									return FReply::Handled();
								}
							}
							Profile->EquipSkin(Id);   // buying also puts it on
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Font(Font("Bold", 12)).ColorAndOpacity(bWearing ? Good : FLinearColor::White).Text(FText::FromString(ActionLabel))
						]
					]
				]
			]
		];
	}
}

// =====================================================================================
//  Settings
// =====================================================================================

void SVectraMainMenu::LoadVideoSettings()
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return;
	}

	Resolutions.Reset();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	if (Resolutions.Num() == 0)
	{
		Resolutions.Add(Settings->GetScreenResolution());
	}
	PendingResolutionIndex = Resolutions.IndexOfByKey(Settings->GetScreenResolution());
	if (PendingResolutionIndex == INDEX_NONE)
	{
		PendingResolutionIndex = Resolutions.Add(Settings->GetScreenResolution());
	}

	PendingWindowMode = FMath::Clamp(static_cast<int32>(Settings->GetFullscreenMode()), 0, 2);
	PendingQuality = FMath::Clamp(Settings->GetOverallScalabilityLevel(), 0, 4);   // -1 = custom, shown as Low until changed
	bPendingVSync = Settings->IsVSyncEnabled();

	PendingFrameCapIndex = 0;
	const int32 Cap = FMath::RoundToInt(Settings->GetFrameRateLimit());
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(VectraMenu::FrameCaps)); ++i)
	{
		if (VectraMenu::FrameCaps[i] == Cap)
		{
			PendingFrameCapIndex = i;
		}
	}
}

void SVectraMainMenu::ApplyVideoSettings()
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return;
	}

	Settings->SetFullscreenMode(static_cast<EWindowMode::Type>(PendingWindowMode));
	if (Resolutions.IsValidIndex(PendingResolutionIndex))
	{
		Settings->SetScreenResolution(Resolutions[PendingResolutionIndex]);
	}
	Settings->SetOverallScalabilityLevel(PendingQuality);
	Settings->SetVSyncEnabled(bPendingVSync);
	Settings->SetFrameRateLimit(static_cast<float>(VectraMenu::FrameCaps[PendingFrameCapIndex]));
	Settings->ApplySettings(false);
	Settings->SaveSettings();
}

TSharedRef<SWidget> SVectraMainMenu::MakeSettingsPage()
{
	using namespace VectraMenu;

	// one settings line: label on the left, control on the right
	auto Line = [](const FString& Label, TSharedRef<SWidget> Control)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(220.f)[ Text(Label, 13, "Bold") ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MinDesiredWidth(260.f)[ Control ]
			];
	};

	// a button that steps through values; Label() is its current text
	auto Cycle = [](TFunction<FString()> Label, TFunction<void()> Next)
	{
		return SNew(SButton)
			.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
			.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
			.ContentPadding(FMargin(12.f, 6.f))
			.OnClicked_Lambda([Next]() { Next(); return FReply::Handled(); })
			[
				SNew(STextBlock).Font(Font("Regular", 12)).Text_Lambda([Label]() { return FText::FromString(Label()); })
			];
	};

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))[ Text(TEXT("SETTINGS"), 18, "Bold") ]

			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 4.f))[ Text(TEXT("PLAYER"), 11, "Bold", Dim) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("Name"),
					SAssignNew(PlayerNameBox, SEditableTextBox)
					.Text(FText::FromString(Profile.IsValid() ? Profile->GetPlayerName() : FString()))
					.OnTextCommitted_Lambda([this](const FText& Value, ETextCommit::Type) { if (Profile.IsValid()) { Profile->SetPlayerName(Value.ToString()); } }))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("Mouse sensitivity"),
					SNew(SSpinBox<float>)
					.MinValue(0.1f).MaxValue(5.f).Delta(0.05f)
					.Value_Lambda([this]() { return Profile.IsValid() ? Profile->GetMouseSensitivity() : 1.f; })
					.OnValueCommitted_Lambda([this](float Value, ETextCommit::Type) { if (Profile.IsValid()) { Profile->SetMouseSensitivity(Value); } })
					.OnEndSliderMovement_Lambda([this](float Value) { if (Profile.IsValid()) { Profile->SetMouseSensitivity(Value); } }))
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 16.f, 0.f, 4.f))[ Text(TEXT("VIDEO"), 11, "Bold", Dim) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("Display"), Cycle(
					[this]() { return FString(WindowModeNames[FMath::Clamp(PendingWindowMode, 0, 2)]); },
					[this]() { PendingWindowMode = (PendingWindowMode + 1) % 3; }))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("Resolution"), Cycle(
					[this]() { return Resolutions.IsValidIndex(PendingResolutionIndex) ? FString::Printf(TEXT("%d x %d"), Resolutions[PendingResolutionIndex].X, Resolutions[PendingResolutionIndex].Y) : FString(TEXT("-")); },
					[this]() { if (Resolutions.Num() > 0) { PendingResolutionIndex = (PendingResolutionIndex + 1) % Resolutions.Num(); } }))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("Graphics quality"), Cycle(
					[this]() { return FString(QualityNames[FMath::Clamp(PendingQuality, 0, 4)]); },
					[this]() { PendingQuality = (PendingQuality + 1) % 5; }))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("Frame rate limit"), Cycle(
					[this]() { const int32 Cap = FrameCaps[PendingFrameCapIndex]; return Cap == 0 ? FString(TEXT("Unlimited")) : FString::Printf(TEXT("%d fps"), Cap); },
					[this]() { PendingFrameCapIndex = (PendingFrameCapIndex + 1) % static_cast<int32>(UE_ARRAY_COUNT(FrameCaps)); }))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				Line(TEXT("VSync"),
					SNew(SCheckBox)
					.IsChecked_Lambda([this]() { return bPendingVSync ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bPendingVSync = State == ECheckBoxState::Checked; }))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(4.f, 16.f, 4.f, 4.f)).HAlign(HAlign_Left)
			[
				Button(TEXT("APPLY"), [this]() { ApplyVideoSettings(); })
			]
		];
}

// =====================================================================================
//  Party (Steam friends)
// =====================================================================================

TSharedRef<SWidget> SVectraMainMenu::MakePartyPage()
{
	using namespace VectraMenu;

	TWeakPtr<SVectraMainMenu> WeakMenu = SharedThis(this);

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 4.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				Text(TEXT("PARTY"), 18, "Bold")
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
			[
				Button(TEXT("REFRESH FRIENDS"), [this]() { if (Party.IsValid()) { Party->RefreshFriends(); } })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 4.f))
		[
			Text(TEXT("Invite Steam friends (up to 6). When the party leader joins a server, everyone follows, and you start on the same team."), 11, "Regular", Dim)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(2.f, 0.f, 0.f, 8.f))
		[
			SNew(STextBlock)
			.Font(Font("Bold", 12))
			.ColorAndOpacity(Warn)
			.AutoWrapText(true)
			.Text_Lambda([WeakMenu]()
			{
				TSharedPtr<SVectraMainMenu> Self = WeakMenu.Pin();
				return (Self.IsValid() && Self->Party.IsValid()) ? FText::FromString(Self->Party->GetStatus()) : FText::GetEmpty();
			})
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(PartyList, SVerticalBox)
			]
		];
}

void SVectraMainMenu::RebuildParty()
{
	using namespace VectraMenu;

	if (!PartyList.IsValid())
	{
		return;
	}
	PartyList->ClearChildren();

	UVectraPartySubsystem* P = Party.Get();
	if (!P)
	{
		return;
	}

	auto Heading = [this](const FString& Label)
	{
		PartyList->AddSlot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 4.f))[ Text(Label, 13, "Bold") ];
	};

	auto RowWith = [](TSharedRef<SWidget> Left, TSharedRef<SWidget> Right)
	{
		return SNew(SBorder)
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(Row)
			.Padding(FMargin(8.f, 4.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Left ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Right ]
			];
	};

	if (!P->IsAvailable())
	{
		PartyList->AddSlot().AutoHeight().Padding(8.f)
		[
			Text(TEXT("Friends and parties need Steam: run the game through Steam (they're off in the editor).\nTo test teams without Steam, start two standalone games with -Party=test and join the same server."), 12, "Regular", Dim)
		];
		return;
	}

	// ---------- invites to us ----------
	if (P->GetInvites().Num() > 0)
	{
		Heading(TEXT("INVITES"));
		for (int32 i = 0; i < P->GetInvites().Num(); ++i)
		{
			const int32 Index = i;
			PartyList->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
			[
				RowWith(Text(FString::Printf(TEXT("%s invited you to their party"), *P->GetInvites()[i].FromName), 12, "Bold"),
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)[ Button(TEXT("ACCEPT"), [this, Index]() { if (Party.IsValid()) { Party->AcceptInvite(Index); } }) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)[ Button(TEXT("DECLINE"), [this, Index]() { if (Party.IsValid()) { Party->DeclineInvite(Index); } }) ])
			];
		}
	}

	// ---------- our party ----------
	Heading(TEXT("YOUR PARTY"));
	if (P->IsInParty())
	{
		for (const FString& Name : P->GetMemberNames())
		{
			PartyList->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
			[
				RowWith(Text(Name, 12), SNew(SSpacer))
			];
		}
		PartyList->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT("LEAVE PARTY"), [this]() { if (Party.IsValid()) { Party->LeaveParty(); } }) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FMargin(10.f, 0.f, 0.f, 0.f))
			[
				Text(P->IsLeader() ? TEXT("You lead: join or host a server and the party comes with you.") : TEXT("The leader picks the server: you'll follow them in."), 11, "Regular", Dim)
			]
		];
	}
	else
	{
		PartyList->AddSlot().AutoHeight().Padding(8.f)
		[
			Text(TEXT("You're not in a party. Invite a friend below to start one."), 12, "Regular", Dim)
		];
	}

	// ---------- friends ----------
	Heading(TEXT("STEAM FRIENDS"));
	if (P->GetFriends().Num() == 0)
	{
		PartyList->AddSlot().AutoHeight().Padding(8.f)[ Text(TEXT("No friends loaded yet (REFRESH FRIENDS)."), 12, "Regular", Dim) ];
		return;
	}

	const bool bPartyFull = P->IsInParty() && P->GetMemberNames().Num() >= UVectraPartySubsystem::MaxPartySize;
	for (const FVectraFriend& Friend : P->GetFriends())
	{
		const FString State = Friend.bInParty ? TEXT("in your party") : Friend.bInGame ? TEXT("playing Vectra") : Friend.bOnline ? TEXT("online") : TEXT("offline");
		const FLinearColor StateColor = Friend.bInGame ? Good : Dim;
		const FUniqueNetIdPtr Id = Friend.Id;
		const bool bCanInvite = Friend.bOnline && !Friend.bInParty && !bPartyFull;

		PartyList->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
		[
			RowWith(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Text(Friend.Name, 12, "Bold") ]
				+ SVerticalBox::Slot().AutoHeight()[ Text(State, 10, "Regular", StateColor) ],
				SNew(SBox).WidthOverride(90.f)
				[
					SNew(SButton)
					.PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click")))
					.HoveredSoundOverride(VectraSound::Slate(TEXT("UI_Hover")))
					.IsEnabled(bCanInvite)
					.HAlign(HAlign_Center)
					.OnClicked_Lambda([this, Id]() { if (Party.IsValid()) { Party->InviteFriend(Id); } return FReply::Handled(); })
					[
						SNew(STextBlock).Font(Font("Bold", 12)).Text(FText::FromString(TEXT("INVITE")))
					]
				])
		];
	}
}
