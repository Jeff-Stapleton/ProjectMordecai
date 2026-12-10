// Project Mordecai — Tin Tally Expedition Card (US-112)

#include "Mordecai/UI/MordecaiExpeditionCard.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiExpeditionCard)

UMordecaiExpeditionCard::UMordecaiExpeditionCard(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UMordecaiExpeditionCard::SetExpeditionDescriptor(const FMordecaiExpeditionDescriptor& InDescriptor)
{
	Descriptor = InDescriptor;
}

void UMordecaiExpeditionCard::SetCompactDevCard(bool bInCompactDevCard)
{
	bCompactDevCard = bInCompactDevCard;
}

void UMordecaiExpeditionCard::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

void UMordecaiExpeditionCard::SetVisualFocusForPreview(bool bFocused)
{
	bHasVisualFocus = bFocused;
}

FText UMordecaiExpeditionCard::GetTileTitleText() const
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionCard::GetTileSubTitleText() const
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionCard::GetTileDescriptionText() const
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionCard::GetKickerText() const
{
	return FText::GetEmpty();
}

void UMordecaiExpeditionCard::ActivateCard()
{
}

void UMordecaiExpeditionCard::NativeOnInitialized()
{
	Super::NativeOnInitialized();
}

void UMordecaiExpeditionCard::NativeConstruct()
{
	Super::NativeConstruct();
}

void UMordecaiExpeditionCard::NativeDestruct()
{
	Super::NativeDestruct();
}

void UMordecaiExpeditionCard::NativeOnClicked()
{
	Super::NativeOnClicked();
}

void UMordecaiExpeditionCard::NativeOnHovered()
{
	Super::NativeOnHovered();
}

void UMordecaiExpeditionCard::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
}

void UMordecaiExpeditionCard::NativeOnPressed()
{
	Super::NativeOnPressed();
}

void UMordecaiExpeditionCard::NativeOnReleased()
{
	Super::NativeOnReleased();
}

void UMordecaiExpeditionCard::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
}

void UMordecaiExpeditionCard::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
}

void UMordecaiExpeditionCard::BuildDefaultLayout()
{
}

void UMordecaiExpeditionCard::RebuildCardContent()
{
}

void UMordecaiExpeditionCard::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

void UMordecaiExpeditionCard::RefreshVisualState()
{
}
