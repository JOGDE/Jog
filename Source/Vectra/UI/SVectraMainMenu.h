// Vectra - main menu built in Slate: play (server browser), skin shop, settings, quit

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "UObject/StrongObjectPtr.h"

class APlayerController;
class UVectraServerBrowserSubsystem;
class UVectraProfileSubsystem;
class UVectraPartySubsystem;
class SVerticalBox;
class SWidgetSwitcher;
class SEditableTextBox;
struct FSlateBrush;

/**
 *  Plain and functional on purpose: Astra styles it (fonts, colours, background, skin pictures).
 *  Everything it does goes through UVectraServerBrowserSubsystem and UVectraProfileSubsystem,
 *  so a restyle (or a UMG rebuild) doesn't need to touch the logic.
 *
 *  Pages: 0 home, 1 servers, 2 skin shop, 3 settings, 4 party (Steam friends)
 */
class SVectraMainMenu : public SCompoundWidget
{
public:

	SLATE_BEGIN_ARGS(SVectraMainMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, OwningPlayer)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SVectraMainMenu() override;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:

	enum EPage : int32 { Home = 0, Servers, Shop, Settings, PartyPage };

	TSharedRef<SWidget> MakeNavButton(const FString& Label, TFunction<void()> OnClick);
	TSharedRef<SWidget> MakeHomePage();
	TSharedRef<SWidget> MakeServersPage();
	TSharedRef<SWidget> MakeShopPage();
	TSharedRef<SWidget> MakeSettingsPage();
	TSharedRef<SWidget> MakePartyPage();

	/** Party page: invites, members, friends */
	void RebuildParty();

	void ShowPage(int32 Page);

	/** Server browser: 0 all servers, 1 played before */
	void SetBrowserTab(int32 Tab);
	void RefreshServers();
	void RebuildServerList();

	/** One line of the list. Live = what the server advertises right now (null if not found) */
	TSharedRef<SWidget> MakeServerRow(const FString& Title, const FString& Subtitle, const struct FVectraServerEntry* Live, TFunction<void()> OnJoin);

	/** Skin shop */
	void RebuildShop();
	const FSlateBrush* GetIconBrush(FName SkinId);

	void Quit();

	UWorld* GetWorld() const;

	TWeakObjectPtr<APlayerController> OwningPlayer;
	TWeakObjectPtr<UVectraServerBrowserSubsystem> Browser;
	TWeakObjectPtr<UVectraProfileSubsystem> Profile;
	TWeakObjectPtr<UVectraPartySubsystem> Party;

	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SVerticalBox> ServerList;
	TSharedPtr<SVerticalBox> ShopList;
	TSharedPtr<SVerticalBox> PartyList;
	TSharedPtr<SEditableTextBox> AddressBox;
	TSharedPtr<SEditableTextBox> HostNameBox;
	TSharedPtr<SEditableTextBox> PlayerNameBox;

	int32 BrowserTab = 0;
	int32 HostMaxPlayers = 50;
	bool bHostLan = true;

	uint8 ShopHero = 1;
	FString ShopMessage;

	/** Error from the last disconnect, shown on the home page */
	FString ErrorMessage;

	/** Settings page: values waiting for Apply */
	int32 PendingWindowMode = 0;
	int32 PendingResolutionIndex = 0;
	int32 PendingQuality = 3;
	int32 PendingFrameCapIndex = 0;
	bool bPendingVSync = false;
	TArray<FIntPoint> Resolutions;
	void LoadVideoSettings();
	void ApplyVideoSettings();

	/** Shop pictures, kept alive while the menu is up */
	TMap<FName, TSharedPtr<FSlateBrush>> IconBrushes;
	TArray<TStrongObjectPtr<UObject>> IconTextures;

	FDelegateHandle ServersHandle;
	FDelegateHandle ProfileHandle;
	FDelegateHandle PartyHandle;
};
