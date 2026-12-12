// Project Mordecai — Tin Tally Title Screen Widget (US-112)

#pragma once

#include "CoreMinimal.h"
#include "Messaging/CommonMessagingSubsystem.h"
#include "Mordecai/UI/MordecaiExpeditionCard.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "UI/LyraActivatableWidget.h"

#include "MordecaiTitleScreenWidget.generated.h"

class UBorder;
class UCommonTextBlock;
class UDataTable;
class UHorizontalBox;
class UImage;
class UMordecaiBoundActionBar;
class UMordecaiConfirmationDialog;
class UMordecaiExpeditionSelectScreen;
class UMordecaiKeycapWidget;
class UMordecaiMenuTagButton;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class UPrimaryGameLayout;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMordecaiTitleExpeditionScreenOpenedNative, UMordecaiExpeditionSelectScreen*);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMordecaiTitleQuitDialogOpenedNative, UMordecaiConfirmationDialog*);
DECLARE_MULTICAST_DELEGATE(FOnMordecaiTitleQuitConfirmedNative);

/**
 * UMordecaiTitleScreenWidget
 *
 * Native Tin Tally front-end title screen (TitleScreen/README.md).
 * Riveted wordmark plate, rail + threaded menu tags (Play, Options, Credits, Quit),
 * device-aware hint bar, and hidden-by-default dev version stamp.
 * Play opens UMordecaiExpeditionSelectScreen; Options & Credits are disabled and non-focusable
 * until US-113+ (never routing to Lyra); Quit and Back open US-109's UMordecaiConfirmationDialog
 * with the safe default focused.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiTitleScreenWidget : public ULyraActivatableWidget
{
	GENERATED_BODY()

public:
	UMordecaiTitleScreenWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	static FText GetTitleCopy();
	static FText GetTaglineCopy();
	static FText GetPlayCopy();
	static FText GetOptionsCopy();
	static FText GetCreditsCopy();
	static FText GetQuitCopy();
	static FText GetMoveHintCopy();
	static FText GetSelectHintCopy();
	static FText GetQuitDialogTitleCopy();
	static FText GetQuitDialogBodyCopy();

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void HandlePlayClicked();

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void HandleQuitRequested();

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void TriggerBackAction();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	TArray<UMordecaiMenuTagButton*> GetMenuButtons() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	TArray<FMordecaiFrontEndActionBinding> GetRegisteredActionBindings() const;

	UMordecaiMenuTagButton* GetPlayButton() const { return PlayButton; }
	UMordecaiMenuTagButton* GetOptionsButton() const { return OptionsButton; }
	UMordecaiMenuTagButton* GetCreditsButton() const { return CreditsButton; }
	UMordecaiMenuTagButton* GetQuitButton() const { return QuitButton; }

	UCommonTextBlock* GetTitleTextWidget() const { return TitleText; }
	UCommonTextBlock* GetTaglineTextWidget() const { return TaglineText; }
	UImage* GetSealImageWidget() const { return SealImage; }
	UImage* GetTitleRuleWidget() const { return TitleRule; }
	UImage* GetRailImageWidget() const { return RailImage; }
	UImage* GetCordImageWidget() const { return CordImage; }
	UImage* GetCordKnotImageWidget() const { return CordKnotImage; }
	UCommonTextBlock* GetVersionTextWidget() const { return VersionText; }
	UWidget* GetActionBarWidget() const { return ActionBar; }
	UMordecaiBoundActionBar* GetBoundActionBarWidget() const { return BoundActionBar; }
	UMordecaiKeycapWidget* GetHintMoveUpKeyWidget() const;
	UMordecaiKeycapWidget* GetHintMoveDownKeyWidget() const;
	UMordecaiKeycapWidget* GetHintSelectKeyWidget() const;
	UWidget* GetWordmarkPlateWidget() const;
	UWidget* GetVersionStampWidget() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	UMordecaiExpeditionSelectScreen* GetActiveExpeditionScreen() const { return ActiveExpeditionScreen.Get(); }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	UMordecaiConfirmationDialog* GetActiveQuitDialog() const { return ActiveQuitDialog.Get(); }

	TSubclassOf<UMordecaiExpeditionSelectScreen> GetExpeditionSelectScreenClass() const { return ExpeditionSelectScreenClass; }
	TSubclassOf<UMordecaiConfirmationDialog> GetQuitDialogClass() const { return QuitDialogClass; }

	/** Attach a UPrimaryGameLayout for headless tests without a CommonLocalPlayer UI policy. */
	void SetTestPrimaryLayout(UPrimaryGameLayout* InLayout);

	/** Suppress process termination on Quit confirmation in automated tests. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetSuppressProcessQuit(bool bSuppress) { bSuppressProcessQuit = bSuppress; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool WasQuitExecuted() const { return bQuitExecuted; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	int32 GetQuitDialogOpenCount() const { return QuitDialogOpenCount; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsVersionStampVisible() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	/** Move vertical focus among enabled focusable menu tags (no wrap). */
	UMordecaiMenuTagButton* MoveFocusVertical(int32 Direction);

	FOnMordecaiTitleExpeditionScreenOpenedNative OnExpeditionScreenOpenedNative;
	FOnMordecaiTitleQuitDialogOpenedNative OnQuitDialogOpenedNative;
	FOnMordecaiTitleQuitConfirmedNative OnQuitConfirmedNative;

	virtual bool Initialize() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual bool NativeOnHandleBackAction() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	virtual UMordecaiExpeditionSelectScreen* OpenExpeditionSelect();
	virtual UMordecaiConfirmationDialog* OpenQuitConfirmationDialog();
	virtual void ExecuteQuitGame();

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiMenuTagButton> PlayButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiMenuTagButton> OptionsButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiMenuTagButton> CreditsButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiMenuTagButton> QuitButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> TaglineText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> SealImage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> TitleRule;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> RailImage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> CordImage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> CordKnotImage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> VersionText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ActionBar;

	UPROPERTY(EditDefaultsOnly, Category = "Mordecai|FrontEnd")
	TSubclassOf<UMordecaiExpeditionSelectScreen> ExpeditionSelectScreenClass;

	UPROPERTY(EditDefaultsOnly, Category = "Mordecai|FrontEnd")
	TSubclassOf<UMordecaiConfirmationDialog> QuitDialogClass;

private:
	void BuildDefaultLayout();
	void WireButtons();
	void RegisterFrontEndUIActions();
	void ActivateFocusedButton();
	void HandleMenuTagFocusReceived(UMordecaiMenuTagButton* Button);
	void SetFocusedButton(UMordecaiMenuTagButton* Target, bool bSetKeyboardFocus);
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	UPrimaryGameLayout* ResolvePrimaryLayout() const;
	void HandleQuitDialogResult(ECommonMessagingResult Result);
	void HandleExpeditionScreenBack();

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> WordmarkPlateOverlay;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PlateRivets;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> SealDiscBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> SealInnerRingBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RailCapLeft;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RailCapRight;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CordGapSegments;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> VersionStampPlate;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> VersionDevWell;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> VersionDevLabel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HintBarPlate;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiBoundActionBar> BoundActionBar;

	/** Strong UPROPERTY reference keeping DT_MordecaiFrontEndActions alive while FUIActionBinding handles reference it. */
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> FrontEndActionsTable;

	TWeakObjectPtr<UPrimaryGameLayout> TestPrimaryLayout;
	TWeakObjectPtr<UMordecaiExpeditionSelectScreen> ActiveExpeditionScreen;
	TWeakObjectPtr<UMordecaiConfirmationDialog> ActiveQuitDialog;
	TWeakObjectPtr<UMordecaiMenuTagButton> FocusedButton;
	TWeakObjectPtr<UMordecaiMenuTagButton> PreDialogFocusedButton;

	bool bButtonsWired = false;
	bool bUIActionsRegistered = false;
	bool bSuppressProcessQuit = false;
	bool bQuitExecuted = false;
	bool bForcePlayFocusOnNextActivate = false;
	int32 QuitDialogOpenCount = 0;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
