// Project Mordecai — Tin Tally Status Tooltip Widget (US-109) [RED stub]

#include "Mordecai/UI/MordecaiStatusTooltipWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiStatusTooltipWidget)

UMordecaiStatusTooltipWidget::UMordecaiStatusTooltipWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FText UMordecaiStatusTooltipWidget::FormatKindLine(EMordecaiStatusDisplayPolarity Polarity, EMordecaiStatusEffectCategory Category) { return FText::GetEmpty(); }
FString UMordecaiStatusTooltipWidget::ResolveGlyphTexturePath(FName GlyphName) { return FString(); }
void UMordecaiStatusTooltipWidget::SetStatus(FGameplayTag InStatusTag, float InRemainingSeconds, int32 InStackCount) { BoundStatusTag = InStatusTag; RemainingSeconds = InRemainingSeconds; StackCount = InStackCount; }
void UMordecaiStatusTooltipWidget::ClearStatus() { BoundStatusTag = FGameplayTag(); }
void UMordecaiStatusTooltipWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) { CurrentTheme = Theme; CurrentThemeColors = Colors; }
void UMordecaiStatusTooltipWidget::NativeOnInitialized() { Super::NativeOnInitialized(); }
void UMordecaiStatusTooltipWidget::NativeConstruct() { Super::NativeConstruct(); }
void UMordecaiStatusTooltipWidget::NativeDestruct() { Super::NativeDestruct(); }
void UMordecaiStatusTooltipWidget::BuildDefaultLayout() {}
void UMordecaiStatusTooltipWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors) {}
void UMordecaiStatusTooltipWidget::RefreshVisuals() {}
