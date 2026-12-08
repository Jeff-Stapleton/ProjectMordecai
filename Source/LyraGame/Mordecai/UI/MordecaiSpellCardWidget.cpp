// Project Mordecai — Tin Tally Spell Card Widget (US-109) [RED stub]

#include "Mordecai/UI/MordecaiSpellCardWidget.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiSpellCardWidget)

UMordecaiSpellCardWidget::UMordecaiSpellCardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FText UMordecaiSpellCardWidget::FormatTargetingType(EMordecaiSpellTargetingType Type) { return FText::GetEmpty(); }
FText UMordecaiSpellCardWidget::FormatMovementPolicy(EMordecaiMovementPolicy Policy) { return FText::GetEmpty(); }
void UMordecaiSpellCardWidget::SetSpellData(const UMordecaiSpellDataAsset* InSpellData) { BoundSpellData = InSpellData; }
void UMordecaiSpellCardWidget::ClearSpell() { BoundSpellData.Reset(); }
void UMordecaiSpellCardWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
void UMordecaiSpellCardWidget::NativeOnInitialized() { Super::NativeOnInitialized(); }
void UMordecaiSpellCardWidget::NativeConstruct() { Super::NativeConstruct(); }
void UMordecaiSpellCardWidget::NativeDestruct() { Super::NativeDestruct(); }
void UMordecaiSpellCardWidget::BuildDefaultLayout() {}
void UMordecaiSpellCardWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) {}
void UMordecaiSpellCardWidget::RefreshVisuals() {}
