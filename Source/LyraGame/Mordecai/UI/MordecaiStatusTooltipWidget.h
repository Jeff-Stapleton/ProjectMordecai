// Project Mordecai — Tin Tally Status Tooltip Widget (US-109)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Mordecai/StatusEffects/MordecaiStatusEffectTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiStatusTooltipWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UMordecaiUIThemeSubsystem;
class USizeBox;
class UTextBlock;

/**
 * UMordecaiStatusTooltipWidget
 *
 * Non-focusable Tin Tally StatusTooltip (US-109, AC-109.5).
 * Reads FindStatusEffectDisplayData / GetStatusEffectCategory read-only (the
 * same display-name/icon source as StatusChip). Per PM call 2026-12-08:
 * displays DisplayName, polarity/kind, glyph, stacks, and remaining duration
 * only; collapses TaglineText and CounterplayText when no approved data exists
 * (never ships Bleeding's placeholder "X sec").
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiStatusTooltipWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMordecaiStatusTooltipWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	static FText FormatKindLine(EMordecaiStatusDisplayPolarity Polarity, EMordecaiStatusEffectCategory Category);
	static FString ResolveGlyphTexturePath(FName GlyphName);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|StatusTooltip")
	void SetStatus(FGameplayTag InStatusTag, float InRemainingSeconds = 0.f, int32 InStackCount = 0);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|StatusTooltip")
	void ClearStatus();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|StatusTooltip")
	FGameplayTag GetStatusTag() const { return BoundStatusTag; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|StatusTooltip")
	bool IsBuffPolarity() const { return bIsBuff; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|StatusTooltip")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> TooltipGlyph;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TooltipNameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TooltipKindText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TaglineText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeLeftText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> StackPips;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CounterplayText;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisuals();

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> TooltipWidthBox;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TopBuffTab;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TooltipPlate;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BottomDebuffTeeth;

	FGameplayTag BoundStatusTag;
	float RemainingSeconds = 0.f;
	int32 StackCount = 0;
	bool bIsBuff = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
