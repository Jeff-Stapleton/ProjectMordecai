// Project Mordecai — Pause Menu Widget (US-069, US-108 Tin Tally Pause Shell)

#pragma once

#include "CoreMinimal.h"
#include "CommonInputTypeEnum.h"
#include "UI/LyraActivatableWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiPauseMenuWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UCommonInputSubsystem;
class UHorizontalBox;
class UOverlay;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UUserWidget;
class UMordecaiKeycapWidget;
class UMordecaiPauseMenuSubsystem;
class UMordecaiTabButton;
class UMordecaiTabChromePanel;
class UMordecaiUIThemeSubsystem;
struct FBindUIActionArgs;

/**
 * UMordecaiPauseMenuWidget
 *
 * Tabbed pause menu using Lyra's CommonUI stack on UI.Layer.Menu.
 * Activated by the subsystem, switches input to Menu mode,
 * and provides a tab registration API for content tabs.
 *
 * Real content registered: Character (US-066/US-093), Skills (US-067/US-093),
 * Feats (US-068/US-093), Inventory (US-071/US-079). Settings stays exact
 * "Coming Soon" (.tt-empty) pending US-113.
 *
 * Tin Tally PauseShell (US-108): programmatic fallback tree renders the
 * documented 1920x1080 boxes — full-screen veil over the real HUD on
 * UI.Layer.Game (never hidden or redrawn), hanging enamel "Paused" nameplate
 * with light strings, 56 px folder TabBar with enamel selected tab and
 * open-bottom focus ring, 1000x584 plate with 948x540 content box at
 * (486, 298), device-aware US-104 keycap footer hint bar, and optional empty
 * spike shell (ticket history belongs to US-114).
 *
 * CommonUI pools this widget (US-094, issue #28): a reopen reuses the same
 * instance without NativeOnInitialized, after the close released its Slate
 * tree (the content's NativeDestruct unbinds it). So the active tab's content
 * is rebound to the current pawn on every activation and unbound on every
 * deactivation.
 *
 * Menu input mode blocks every key without a CommonUI UI action binding
 * (US-095, issues #23 and #32). NativeOnInitialized registers LB / RB tab
 * switching and press-arm / release-close bindings for I, Escape, Start and
 * gamepad B before CommonUI's default back handler is added in NativeConstruct.
 */
UCLASS()
class LYRAGAME_API UMordecaiPauseMenuWidget : public ULyraActivatableWidget
{
	GENERATED_BODY()

public:
	UMordecaiPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

	/**
	 * Populate default tabs and register the real content widgets
	 * (character sheet, skills, feats, inventory). Called from NativeOnInitialized;
	 * public so headless tests can drive it on a NewObject'd widget.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PauseMenu")
	void InitializeTabs();

	/** Register or replace a tab's content widget class. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PauseMenu")
	void RegisterTab(FName TabId, FText TabDisplayName, TSubclassOf<UUserWidget> ContentWidgetClass);

	/** Remove a tab entirely. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PauseMenu")
	void UnregisterTab(FName TabId);

	/** Get the currently active tab ID. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PauseMenu")
	FName GetActiveTabId() const;

	/** Switch to a specific tab. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PauseMenu")
	void SetActiveTab(FName TabId);

	/** Number of registered tabs. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PauseMenu")
	int32 GetTabCount() const;

	/** Switch to the previous tab in tab-bar order, wrapping from the first to the last (LB, US-095). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PauseMenu")
	void SelectPreviousTab();

	/** Switch to the next tab in tab-bar order, wrapping from the last to the first (RB, US-095). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PauseMenu")
	void SelectNextTab();

	/**
	 * The CommonUI UI action bindings NativeOnInitialized registers: LB/RB tab switching, I close-on-release, and
	 * held-safe Escape/B/Start close handling. Public so headless tests can create exactly these bindings: Tier 1 has
	 * no CommonUI action router.
	 */
	TArray<FBindUIActionArgs> MakeUIActionBindingArgs();

	/** Action names (the UI action tag names) of the bindings registered with the CommonUI action router; empty without one. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PauseMenu")
	TArray<FName> GetUIActionBindingNames() const;

	/** The instantiated content widget for the active tab (null headless). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PauseMenu")
	UUserWidget* GetCurrentContentWidget() const { return CurrentContentWidget; }

	/** Direct access to the tab data model (for subsystem/tests). */
	FMordecaiPauseMenuTabModel& GetTabModel() { return TabModel; }
	const FMordecaiPauseMenuTabModel& GetTabModel() const { return TabModel; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	// --- Programmatic fallback layout bindings (US-079 / US-108) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> TabBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> TabContentBorder;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UOverlay> TitlePlate;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKeycapWidget> PrevTabKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKeycapWidget> NextTabKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UOverlay> FooterBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> SpikePanel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> SpikeList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> SpikeBase;

private:
	UFUNCTION()
	void HandleTabButtonClicked(FName TabId);

	UFUNCTION()
	void HandleTabButtonHovered();

	UFUNCTION()
	void HandleTabButtonVisualStateChanged();

	/** I pressed in the open menu: arm the close (US-095). */
	void HandleInventoryPressed();

	/** I released: close the menu the way the back action does, if an I press in this open menu armed it (US-095). */
	void HandleInventoryReleased();

	/** Escape or Start pressed while this menu owns input: arm its release to close (#178). */
	void HandlePauseClosePressed();

	/** Close on an armed Escape/Start release (#178). */
	void HandlePauseCloseReleased();

	/** Gamepad B pressed while this menu owns input: arm its release before the engine back handler runs (#178). */
	void HandleBackClosePressed();

	/** Close on an armed gamepad B release (#178). */
	void HandleBackCloseReleased();

	void InitDefaultTabs();
	void EnsureDefaultLayout();
	bool DoesTabBarMatchModel() const;
	void RebuildTabBar();
	void RefreshTabBarStyles();
	void RebuildContentArea();

	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void BindCommonInput();
	void UnbindCommonInput();
	void HandleInputMethodChanged(ECommonInputType NewInputType);
	void RefreshDevicePromptVisibility(ECommonInputType InputType);
	void ApplyTabFocusRingStyle();
	void HandleTabButtonFocusReceived(FName TabId, EFocusCause FocusCause);
	void HandleTabButtonFocusLost(FName TabId);
	void HandleTabButtonMouseDown(FName TabId);
	UMordecaiTabButton* FindTabButton(FName TabId) const;
	UMordecaiTabButton* ResolveFocusedTabButton() const;
	UMordecaiTabButton* ResolveFocusRingTargetButton() const;
	int32 ResolveOwningSlateUserIndex() const;
	bool MoveFocusToTab(FName TabId);
	UTexture2D* ResolveTabGlyphTexture(FName TabId);
	bool SyncTabChromeGeometry();

	/** Wire known content widget types to the owning player's data sources. */
	void BindTabContent(UUserWidget* ContentWidget);

	/** Drop a content widget's data-source subscriptions (its last drawn state stays). */
	void UnbindTabContent(UUserWidget* ContentWidget);

	FMordecaiPauseMenuTabModel TabModel;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> CurrentContentWidget;

	// --- Tin Tally shell widgets (owned by programmatic fallback layout) ---

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BackgroundDim;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> NameplateStringLeft;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> NameplateStringRight;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TitlePlatePrint;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TitlePlateOutline;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TitlePlateFoot;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TitlePlateFace;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GrommetInkBorders;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GrommetRingBorders;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GrommetHoleBorders;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> ContentPlateChrome;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiTabChromePanel> TabChromePanel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> SelectedTabJoinBridge;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> TabFocusRing;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TabFocusRingKeyline;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TabFocusRingStroke;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> FooterPlateChrome;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> FooterBackKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FooterBackLabel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FooterDivider;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> FooterCloseGroup;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> FooterCloseKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FooterCloseLabel;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> FooterTabsGroup;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> FooterTabsPrevKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FooterTabsSlash;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> FooterTabsNextKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FooterTabsLabel;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> SpikeHeadPlate;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpikeKickerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpikeSubText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> SpikeRod;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> LoadedTabGlyphs;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	FDelegateHandle ThemeChangedHandle;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;

	FDelegateHandle InputMethodChangedHandle;
	TWeakObjectPtr<UCommonInputSubsystem> BoundCommonInputSubsystem;
	ECommonInputType CurrentInputType = ECommonInputType::MouseAndKeyboard;
	FName FocusedTabId = NAME_None;

	/** True when the focus ring should show (:focus-visible): menu open via keyboard/gamepad, keyboard/gamepad focus; cleared on mouse focus/click. */
	bool bFocusVisible = false;

	/** True when the most recent focus/click interaction was pointer-driven (S2: governs SetDirectly focus visibility). */
	bool bLastInputWasPointer = false;

	/** True while hover styling is allowed; suppressed on open and keyboard/gamepad navigation until real pointer motion/hover resumes. */
	bool bPointerHoverEnabled = false;

	/** An I press reached this open menu; its release closes it. Reset on every activation and deactivation. */
	bool bInventoryCloseArmed = false;

	/** An Escape/Start press reached this open menu; its release closes it. */
	bool bPauseCloseArmed = false;

	/** A gamepad B press reached this open menu; separate so another close key's release cannot use its arm. */
	bool bBackCloseArmed = false;
};
