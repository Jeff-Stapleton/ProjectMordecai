// Project Mordecai — Tin Tally Front-End Menu Tag Button (US-112)

#include "Mordecai/UI/MordecaiMenuTagButton.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiMenuTagButton)

UMordecaiMenuTagButton::UMordecaiMenuTagButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UMordecaiMenuTagButton::SetLabelText(const FText& InText)
{
	CachedLabelText = InText;
}

FText UMordecaiMenuTagButton::GetLabelText() const
{
	return FText::GetEmpty();
}

void UMordecaiMenuTagButton::SetUnavailable(bool bInUnavailable)
{
	bIsUnavailable = bInUnavailable;
}

void UMordecaiMenuTagButton::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

void UMordecaiMenuTagButton::SetVisualFocusForPreview(bool bFocused)
{
	bHasVisualFocus = bFocused;
}

bool UMordecaiMenuTagButton::IsConfirmKeyBeforeLabel() const
{
	return false;
}

void UMordecaiMenuTagButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
}

void UMordecaiMenuTagButton::NativeConstruct()
{
	Super::NativeConstruct();
}

void UMordecaiMenuTagButton::NativeDestruct()
{
	Super::NativeDestruct();
}

void UMordecaiMenuTagButton::NativeOnHovered()
{
	Super::NativeOnHovered();
}

void UMordecaiMenuTagButton::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
}

void UMordecaiMenuTagButton::NativeOnPressed()
{
	Super::NativeOnPressed();
}

void UMordecaiMenuTagButton::NativeOnReleased()
{
	Super::NativeOnReleased();
}

void UMordecaiMenuTagButton::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
}

void UMordecaiMenuTagButton::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
}

void UMordecaiMenuTagButton::BuildDefaultLayout()
{
}

void UMordecaiMenuTagButton::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

void UMordecaiMenuTagButton::RefreshVisualState()
{
}
