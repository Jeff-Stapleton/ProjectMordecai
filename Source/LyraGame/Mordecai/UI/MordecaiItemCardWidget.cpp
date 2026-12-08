// Project Mordecai — Tin Tally Item Card Widget (US-109) [RED stub]

#include "Mordecai/UI/MordecaiItemCardWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiItemCardWidget)

UMordecaiItemCardWidget::UMordecaiItemCardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FText UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity Rarity) { return FText::GetEmpty(); }
int32 UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity Rarity) { return -1; }
FText UMordecaiItemCardWidget::GetItemTypeDisplayName(EMordecaiItemType Type) { return FText::GetEmpty(); }
FLinearColor UMordecaiItemCardWidget::GetRarityColorForTheme(EMordecaiItemRarity Rarity, const FMordecaiUIThemeColors& Colors) { return FLinearColor::Black; }
FMordecaiItemCardData UMordecaiItemCardWidget::BuildCardDataFromInstance(const FMordecaiItemInstance& Instance, const UMordecaiWeaponDataAsset* CandidateWeapon, const UMordecaiWeaponDataAsset* EquippedWeaponForCompare) { return FMordecaiItemCardData(); }
FMordecaiItemCardData UMordecaiItemCardWidget::BuildCardDataFromDefinition(const UMordecaiItemDefinition* Def, bool bIsIdentified, bool bIsEquipped, int32 Quantity, const UMordecaiWeaponDataAsset* CandidateWeapon, const UMordecaiWeaponDataAsset* EquippedWeaponForCompare) { return FMordecaiItemCardData(); }
void UMordecaiItemCardWidget::SetItemData(const FMordecaiItemCardData& InData) { CardData = InData; }
void UMordecaiItemCardWidget::SetItemInstance(const FMordecaiItemInstance& Instance, const UMordecaiWeaponDataAsset* CandidateWeapon, const UMordecaiWeaponDataAsset* EquippedWeaponForCompare) {}
void UMordecaiItemCardWidget::ClearItem() { bHasItem = false; }
void UMordecaiItemCardWidget::SetCompactMode(bool bInCompact) { bCompactMode = bInCompact; }
void UMordecaiItemCardWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
void UMordecaiItemCardWidget::NativeOnInitialized() { Super::NativeOnInitialized(); }
void UMordecaiItemCardWidget::NativeConstruct() { Super::NativeConstruct(); }
void UMordecaiItemCardWidget::NativeDestruct() { Super::NativeDestruct(); }
void UMordecaiItemCardWidget::BuildDefaultLayout() {}
void UMordecaiItemCardWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) {}
void UMordecaiItemCardWidget::RefreshVisuals() {}
