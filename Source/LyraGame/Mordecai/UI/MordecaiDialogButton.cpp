// Project Mordecai — Tin Tally Dialog Button (US-109) [RED stub]

#include "Mordecai/UI/MordecaiDialogButton.h"
#include "CommonTextBlock.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiDialogButton)

UMordecaiDialogButton::UMordecaiDialogButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UMordecaiDialogButton::NativeOnInitialized() { Super::NativeOnInitialized(); }
void UMordecaiDialogButton::NativeConstruct() { Super::NativeConstruct(); }
void UMordecaiDialogButton::NativeDestruct() { Super::NativeDestruct(); }
void UMordecaiDialogButton::NativeOnHovered() { Super::NativeOnHovered(); }
void UMordecaiDialogButton::NativeOnUnhovered() { Super::NativeOnUnhovered(); }
void UMordecaiDialogButton::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) { Super::NativeOnAddedToFocusPath(InFocusEvent); }
void UMordecaiDialogButton::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) { Super::NativeOnRemovedFromFocusPath(InFocusEvent); }

void UMordecaiDialogButton::SetButtonText(const FText& InText) { CachedLabelText = InText; }
FText UMordecaiDialogButton::GetButtonText() const { return CachedLabelText; }
void UMordecaiDialogButton::SetPrimaryStyle(bool bInIsPrimary) { bIsPrimaryStyle = bInIsPrimary; }
void UMordecaiDialogButton::SetLeadingBackKeycapVisible(bool bVisible) { bShowLeadingBackKeycap = bVisible; }
void UMordecaiDialogButton::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
void UMordecaiDialogButton::BuildDefaultLayout() {}
void UMordecaiDialogButton::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
void UMordecaiDialogButton::RefreshVisualState() {}
