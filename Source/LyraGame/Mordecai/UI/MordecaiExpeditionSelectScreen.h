// Project Mordecai — Tin Tally Expedition Select Screen (US-112)

#pragma once

#include "CoreMinimal.h"
#include "Mordecai/UI/MordecaiExpeditionCard.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "UI/LyraActivatableWidget.h"

#include "MordecaiExpeditionSelectScreen.generated.h"

class UBorder;
class UCanvasPanel;
class UCommonSession_HostSessionRequest;
class UCommonTextBlock;
class UDataTable;
class UHorizontalBox;
class UImage;
class ULyraUserFacingExperienceDefinition;
class UMordecaiBoundActionBar;
class UMordecaiDashedLineWidget;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;
struct FAssetData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMordecaiExpeditionStartRequested, const FMordecaiExpeditionDescriptor&, Descriptor);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMordecaiExpeditionStartRequestedNative, const FMordecaiExpeditionDescriptor&);
DECLARE_MULTICAST_DELEGATE(FOnMordecaiExpeditionBackRequestedNative);

/**
 * UMordecaiExpeditionSelectScreen
 *
 * "Choose an Expedition" screen pushed on UI.Layer.Menu by UMordecaiTitleScreenWidget::PlayButton
 * (ExpeditionSelect/README.md). Lists only Mordecai playlist definitions (/MordecaiCore/), shows
 * the locked Continue/New Game slot (non-focusable), optional dev test cards in non-Shipping builds,
 * and a .tt-empty state when no Mordecai playlist is available. Never exposes Lyra hosting, joining,
 * quickplay, replay, or add-player routes.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiExpeditionSelectScreen : public ULyraActivatableWidget
{
	GENERATED_BODY()

public:
	UMordecaiExpeditionSelectScreen(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	static FText GetHeaderCopy();
	static FText GetKickerCopy();
	static FText GetStartCopy();
	static FText GetMoveCopy();
	static FText GetBackCopy();
	static FText GetEmptyStateCopy();

	/** True only for Mordecai playlist assets under /MordecaiCore/. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	static bool IsMordecaiPlaylistPath(const FString& AssetPath);

	/** Filters candidates to Mordecai front-end playlists (excluding dev-only when bIncludeDevOnly is false). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	static TArray<FMordecaiExpeditionDescriptor> FilterMordecaiPlaylists(
		const TArray<FMordecaiExpeditionDescriptor>& Candidates,
		bool bIncludeDevOnly);

	/** Build a descriptor from a ULyraUserFacingExperienceDefinition without hardcoding any experience IDs. */
	static FMordecaiExpeditionDescriptor MakeDescriptorFromDefinition(
		const ULyraUserFacingExperienceDefinition* Definition,
		const FString& AssetPathOverride = FString(),
		bool bIsDevOnly = false);

	/** Reads dev-only flag from real playlist asset metadata (ExtraArgs / AssetRegistry tag). */
	static bool IsDevOnlyPlaylistAsset(
		const ULyraUserFacingExperienceDefinition* Definition,
		const FAssetData* AssetData = nullptr);

	/** Reads explicit sort order from playlist asset ExtraArgs ("DevSortOrder" / "SortOrder"). */
	static int32 GetPlaylistSortOrder(const ULyraUserFacingExperienceDefinition* Definition);

	/** Build the offline host session request used by the default Start hook (M2 testable). */
	UCommonSession_HostSessionRequest* CreateOfflineSessionRequest(const FMordecaiExpeditionDescriptor& Descriptor) const;

	/** Column navigation (Left/Right between columns; Up/Down inside dev column). */
	void MoveFocusHorizontal(int32 Direction);
	void MoveFocusVerticalInDevColumn(int32 Direction);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	UMordecaiExpeditionCard* GetFocusedCard() const;

	/** Query Asset Manager for cooked Mordecai playlists (/MordecaiCore/) and populate the screen. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void RefreshPlaylistsFromAssetManager();

	/** Populate the screen directly with descriptors (applies Mordecai path & dev-only filtering). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetExpeditions(const TArray<FMordecaiExpeditionDescriptor>& InDescriptors);

	/** Populate with raw unfiltered descriptors for testing/preview of non-asset descriptors. */
	void SetExpeditionsDirect(const TArray<FMordecaiExpeditionDescriptor>& InDescriptors, bool bApplyPathFilter = true);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	const TArray<FMordecaiExpeditionDescriptor>& GetDisplayedExpeditions() const { return DisplayedExpeditions; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	TArray<UMordecaiExpeditionCard*> GetExpeditionCards() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	TArray<UMordecaiExpeditionCard*> GetDevCards() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	TArray<FMordecaiFrontEndActionBinding> GetRegisteredActionBindings() const;

	/** Fire Start for a card descriptor through the overridable hook and delegates. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void TriggerStartForDescriptor(const FMordecaiExpeditionDescriptor& Descriptor);

	/** Return to Title screen (deactivates this screen and broadcasts OnBackRequestedNative). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void TriggerBackToTitle();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsEmptyStateVisible() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsDevColumnVisible() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsLockedSlotFocusable() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	/** Suppress live UCommonSessionSubsystem::HostSession in tests while still firing hooks/delegates. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetSuppressDefaultSessionStart(bool bSuppress) { bSuppressDefaultSessionStart = bSuppress; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool WasDefaultSessionStartAttempted() const { return bDefaultSessionStartAttempted; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool HasStartedExpedition() const { return bHasStartedExpedition; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	const FMordecaiExpeditionDescriptor& GetLastStartedDescriptor() const { return LastStartedDescriptor; }

	/** Last HostSessionRequest constructed by HandleExpeditionStartRequested (F3 real-path inspection). */
	UCommonSession_HostSessionRequest* GetLastHostSessionRequest() const { return LastHostSessionRequest; }

	UCommonTextBlock* GetHeaderTextWidget() const { return HeaderText; }
	UPanelWidget* GetCardRowWidget() const { return CardRow; }
	UPanelWidget* GetDevColumnWidget() const { return DevColumn; }
	UWidget* GetActionBarWidget() const { return ActionBar; }
	UMordecaiBoundActionBar* GetBoundActionBarWidget() const { return BoundActionBar; }
	UMordecaiKeycapWidget* GetHintMoveLeftKeyWidget() const;
	UMordecaiKeycapWidget* GetHintMoveRightKeyWidget() const;
	UMordecaiKeycapWidget* GetHintStartKeyWidget() const;
	UMordecaiKeycapWidget* GetHintBackKeyWidget() const;
	UWidget* GetHeaderTagWidget() const;
	UWidget* GetRailWidget() const;
	UWidget* GetLockedSlotWidget() const;
	UWidget* GetEmptyStateWidget() const;

	UPROPERTY(BlueprintAssignable, Category = "Mordecai|FrontEnd")
	FOnMordecaiExpeditionStartRequested OnExpeditionStartRequested;

	FOnMordecaiExpeditionStartRequestedNative OnExpeditionStartRequestedNative;
	FOnMordecaiExpeditionBackRequestedNative OnBackRequestedNative;

	virtual bool Initialize() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeDestruct() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual bool NativeOnHandleBackAction() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Overridable Start hook carrying the chosen playlist/experience descriptor (US-118 wires live IDs). */
	virtual void HandleExpeditionStartRequested(const FMordecaiExpeditionDescriptor& Descriptor);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> HeaderText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> CardRow;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> DevColumn;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ActionBar;

	UPROPERTY(EditDefaultsOnly, Category = "Mordecai|FrontEnd")
	TSubclassOf<UMordecaiExpeditionCard> ExpeditionCardClass;

private:
	void BuildDefaultLayout();
	void RegisterFrontEndUIActions();
	void ActivateFocusedCard();
	void RebuildCards();
	void RebuildFrontCords();
	void SetFocusedCard(UMordecaiExpeditionCard* Target);
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	TArray<UMordecaiExpeditionCard*> GetAllFocusableCards() const;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> VeilBackground;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HeaderTagBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HeaderGrommetOuter;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HeaderGrommetHole;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDashedLineWidget> HeaderPerforation;

	UPROPERTY(Transient)
	TObjectPtr<UImage> HeaderCordImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> RailImage;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RailCapLeft;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RailCapRight;

	UPROPERTY(Transient)
	TObjectPtr<UImage> LockedFrontCordImage;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> PrimaryFrontCords;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DevCordImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DevCordKnotImage;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> EmptyStateTag;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> EmptyStateText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LockedSlotBorder;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDashedLineWidget> LockedSlotDashedFrame;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LockedStubBand;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LockedGrommetOuter;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LockedGrommetHole;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDashedLineWidget> LockedStubPerforation;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LockedWellBorder;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDashedLineWidget> LockedWellDashedFrame;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LockedKickerText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LockedContinueText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LockedNewGameText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LockedComingSoonTag;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LockedComingSoonText;

	UPROPERTY(Transient)
	TObjectPtr<UImage> LockedBigGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UImage> LockedContinueGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UImage> LockedNewGameGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HintBarPlate;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiBoundActionBar> BoundActionBar;

	/** Strong UPROPERTY reference keeping DT_MordecaiFrontEndActions alive while FUIActionBinding handles reference it. */
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> FrontEndActionsTable;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMordecaiExpeditionCard>> PrimaryCards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMordecaiExpeditionCard>> DevCardWidgets;

	UPROPERTY(Transient)
	TObjectPtr<UCommonSession_HostSessionRequest> LastHostSessionRequest;

	TArray<FMordecaiExpeditionDescriptor> DisplayedExpeditions;
	FMordecaiExpeditionDescriptor LastStartedDescriptor;
	TWeakObjectPtr<UMordecaiExpeditionCard> FocusedCard;
	int32 LastFocusedDevIndex = 0;
	bool bHasStartedExpedition = false;
	bool bSuppressDefaultSessionStart = false;
	bool bDefaultSessionStartAttempted = false;
	bool bHasExplicitExpeditions = false;
	bool bUIActionsRegistered = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
