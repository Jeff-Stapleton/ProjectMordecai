// Project Mordecai — Tin Tally Controller Disconnected Screen & Monitor (US-109) [RED stub]

#include "Mordecai/UI/MordecaiControllerDisconnectedScreen.h"
#include "PrimaryGameLayout.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiControllerDisconnectedScreen)

UMordecaiControllerDisconnectedScreen::UMordecaiControllerDisconnectedScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UMordecaiControllerDisconnectedScreen::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
FText UMordecaiControllerDisconnectedScreen::GetTitleText() const { return FText::GetEmpty(); }
FText UMordecaiControllerDisconnectedScreen::GetBodyText() const { return FText::GetEmpty(); }
void UMordecaiControllerDisconnectedScreen::NativeOnInitialized() { Super::NativeOnInitialized(); }
void UMordecaiControllerDisconnectedScreen::NativeConstruct() { Super::NativeConstruct(); }
void UMordecaiControllerDisconnectedScreen::NativeDestruct() { Super::NativeDestruct(); }
TOptional<FUIInputConfig> UMordecaiControllerDisconnectedScreen::GetDesiredInputConfig() const { return Super::GetDesiredInputConfig(); }
void UMordecaiControllerDisconnectedScreen::BuildDefaultLayout() {}
void UMordecaiControllerDisconnectedScreen::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) {}

void UMordecaiControllerDisconnectSubsystem::Initialize(FSubsystemCollectionBase& Collection) { Super::Initialize(Collection); }
void UMordecaiControllerDisconnectSubsystem::Deinitialize() { Super::Deinitialize(); }
void UMordecaiControllerDisconnectSubsystem::SetLayoutOverrideForTest(UPrimaryGameLayout* InLayout) { LayoutOverride = InLayout; }
void UMordecaiControllerDisconnectSubsystem::HandleInputTypeChangedForTest(ECommonInputType NewInputType, FInputDeviceId ActiveGamepadId) {}
void UMordecaiControllerDisconnectSubsystem::HandleDeviceConnectionChangedForTest(EInputDeviceConnectionState NewState, FInputDeviceId DeviceId, bool bIsGamepad) {}
void UMordecaiControllerDisconnectSubsystem::BindCommonInput() {}
void UMordecaiControllerDisconnectSubsystem::HandleInputMethodChanged(ECommonInputType NewInputType) {}
void UMordecaiControllerDisconnectSubsystem::HandleInputDeviceConnectionChanged(EInputDeviceConnectionState NewState, FPlatformUserId PlatformUserId, FInputDeviceId DeviceId) {}
void UMordecaiControllerDisconnectSubsystem::ShowDisconnectScreen() {}
void UMordecaiControllerDisconnectSubsystem::HideDisconnectScreen() {}
UPrimaryGameLayout* UMordecaiControllerDisconnectSubsystem::ResolveLayout() const { return nullptr; }
