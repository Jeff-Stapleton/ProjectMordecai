// Project Mordecai — Tin Tally Confirmation & Error Dialog (US-109)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Messaging/CommonGameDialog.h"
#include "Messaging/CommonMessagingSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiConfirmationDialog.generated.h"

class UBorder;
class UCommonBorder;
class UCommonRichTextBlock;
class UCommonTextBlock;
class UDynamicEntryBox;
class UHorizontalBox;
class UImage;
class UMordecaiDialogButton;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class UTextBlock;

/**
 * UMordecaiConfirmationDialog
 *
 * Tin Tally replacement for Lyra's confirmation and error dialogs (US-109, AC-109.2).
 * Pushed on UI.Layer.Modal by ULyraUIMessaging. Preserves the Lyra confirmation
 * bindings (Text_Title, RichText_Description, EntryBox_Buttons, Border_TapToCloseZone,
 * CancelAction), places risky actions left and safe actions right, defaults focus to
 * the safe action, and wires real keyboard/gamepad focus + back handling.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiConfirmationDialog : public UCommonGameDialog
{
	GENERATED_BODY()

public:
	UMordecaiConfirmationDialog();

	static FText GetFallbackErrorBody();

	virtual void SetupDialog(UCommonGameDialogDescriptor* Descriptor, FCommonMessagingResultDelegate ResultCallback) override;
	virtual void KillDialog() override;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void SetIsErrorDialog(bool bInIsError);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	bool IsErrorDialog() const { return bIsErrorDialog; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	UMordecaiDialogButton* GetSafeDefaultButton() const { return SafeDefaultButton; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	TArray<UMordecaiDialogButton*> GetOrderedButtons() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	FText GetDisplayedTitle() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	FText GetDisplayedBody() const;

	const UWidget* GetDialogPlateWidget() const;
	const UWidget* GetHintBarWidget() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void TriggerSafeCancel();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual bool NativeOnHandleBackAction() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	virtual void CloseConfirmationWindow(ECommonMessagingResult Result);

	UPROPERTY(EditDefaultsOnly, Category = "Mordecai|Dialog")
	bool bIsErrorDialog = false;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> Text_Title;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonRichTextBlock> RichText_Description;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UDynamicEntryBox> EntryBox_Buttons;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonBorder> Border_TapToCloseZone;

	UPROPERTY(EditDefaultsOnly, meta = (RowType = "/Script/CommonUI.CommonInputActionDataBase"), Category = "Mordecai|Dialog")
	FDataTableRowHandle CancelAction;

private:
	UFUNCTION()
	FEventReply HandleTapToCloseZoneMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent);

	UFUNCTION()
	FEventReply HandlePlateHitShieldMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent);

	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshErrorBandVisibility();
	void FocusAdjacentButton(int32 Direction);

	FCommonMessagingResultDelegate OnResultCallback;
	ECommonMessagingResult SafeCancelResult = ECommonMessagingResult::Declined;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDialogButton> SafeDefaultButton;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMordecaiDialogButton>> OrderedButtons;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PlateHitShield;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> DialogPlateOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ErrorBand;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ErrorBandGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ErrorBandLabel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HeaderStamp;

	UPROPERTY(Transient)
	TObjectPtr<UImage> HeaderStampGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DialogDivider;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HintBar;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> HintMoveLeftKey;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> HintMoveRightKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintMoveLabel;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> HintSelectKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintSelectLabel;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};

/** Error-styled dialog class registered for ULyraUIMessaging::ErrorDialogClass. */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiErrorDialog : public UMordecaiConfirmationDialog
{
	GENERATED_BODY()

public:
	UMordecaiErrorDialog();
};
