// Project Mordecai — Tin Tally Spell Card Widget (US-109)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Mordecai/Magic/MordecaiSpellTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiSpellCardWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UMordecaiSpellDataAsset;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class USizeBox;
class UTextBlock;
class UVerticalBox;

/**
 * UMordecaiSpellCardWidget
 *
 * Non-focusable Tin Tally SpellCard (US-109, AC-109.4).
 * Renders static fields from UMordecaiSpellDataAsset only (no live cooldown
 * state, no added fields on UMordecaiSpellDataAsset; PM call 2026-12-08).
 * Shows BasePower when > 0, falls back SpellRoleText to "Spell", and visibly
 * collapses undecided DescriptionText / SpellIcon slots rather than fabricating copy.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiSpellCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMordecaiSpellCardWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	static FText FormatTargetingType(EMordecaiSpellTargetingType Type);
	static FText FormatMovementPolicy(EMordecaiMovementPolicy Policy);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|SpellCard")
	void SetSpellData(const UMordecaiSpellDataAsset* InSpellData);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|SpellCard")
	void ClearSpell();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|SpellCard")
	const UMordecaiSpellDataAsset* GetSpellData() const { return BoundSpellData.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|SpellCard")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> SpellBand;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> CostPips;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpellBandText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> SpellIcon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpellNameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpellRoleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> StatList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> EffectList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionText;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisuals();

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> CardWidthBox;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> CardTagOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> StatStripBorder;

	TWeakObjectPtr<const UMordecaiSpellDataAsset> BoundSpellData;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
