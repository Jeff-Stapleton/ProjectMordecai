// Project Mordecai — Tin Tally Confirmation & Error Dialog (US-109) [RED stub]

#include "Mordecai/UI/MordecaiConfirmationDialog.h"
#include "Mordecai/UI/MordecaiDialogButton.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiConfirmationDialog)

UMordecaiConfirmationDialog::UMordecaiConfirmationDialog()
{
}

FText UMordecaiConfirmationDialog::GetFallbackErrorBody() { return FText::GetEmpty(); }
void UMordecaiConfirmationDialog::SetupDialog(UCommonGameDialogDescriptor* Descriptor, FCommonMessagingResultDelegate ResultCallback) { Super::SetupDialog(Descriptor, ResultCallback); }
void UMordecaiConfirmationDialog::KillDialog() { Super::KillDialog(); }
void UMordecaiConfirmationDialog::SetIsErrorDialog(bool bInIsError) { bIsErrorDialog = bInIsError; }
void UMordecaiConfirmationDialog::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
TArray<UMordecaiDialogButton*> UMordecaiConfirmationDialog::GetOrderedButtons() const { return {}; }
FText UMordecaiConfirmationDialog::GetDisplayedTitle() const { return FText::GetEmpty(); }
FText UMordecaiConfirmationDialog::GetDisplayedBody() const { return FText::GetEmpty(); }
void UMordecaiConfirmationDialog::TriggerSafeCancel() {}
void UMordecaiConfirmationDialog::NativeOnInitialized() { Super::NativeOnInitialized(); }
void UMordecaiConfirmationDialog::NativeConstruct() { Super::NativeConstruct(); }
void UMordecaiConfirmationDialog::NativeDestruct() { Super::NativeDestruct(); }
UWidget* UMordecaiConfirmationDialog::NativeGetDesiredFocusTarget() const { return nullptr; }
TOptional<FUIInputConfig> UMordecaiConfirmationDialog::GetDesiredInputConfig() const { return Super::GetDesiredInputConfig(); }
bool UMordecaiConfirmationDialog::NativeOnHandleBackAction() { return false; }
FReply UMordecaiConfirmationDialog::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) { return Super::NativeOnKeyDown(InGeometry, InKeyEvent); }
void UMordecaiConfirmationDialog::CloseConfirmationWindow(ECommonMessagingResult Result) {}
FEventReply UMordecaiConfirmationDialog::HandleTapToCloseZoneMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent) { return FEventReply(false); }
void UMordecaiConfirmationDialog::BuildDefaultLayout() {}
void UMordecaiConfirmationDialog::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) {}
void UMordecaiConfirmationDialog::RefreshErrorBandVisibility() {}
void UMordecaiConfirmationDialog::FocusAdjacentButton(int32 Direction) {}

UMordecaiErrorDialog::UMordecaiErrorDialog()
{
}
