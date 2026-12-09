// Project Mordecai — Tin Tally Item Card Widget (US-109)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Mordecai/Items/MordecaiItemInstance.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/Weapons/MordecaiWeaponTypes.h"

#include "MordecaiItemCardWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UMordecaiItemDefinition;
class UMordecaiUIThemeSubsystem;
class UMordecaiWeaponDataAsset;
class UOverlay;
class USizeBox;
class UTextBlock;
class UVerticalBox;

UENUM(BlueprintType)
enum class EMordecaiStatDeltaDirection : uint8
{
	None = 0,
	Better,
	Worse
};

USTRUCT(BlueprintType)
struct FMordecaiItemCardStatRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	FText Label;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	FText ValueText;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	FText DeltaText;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	EMordecaiStatDeltaDirection DeltaDirection = EMordecaiStatDeltaDirection::None;
};

USTRUCT(BlueprintType)
struct FMordecaiItemCardData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	EMordecaiItemRarity Rarity = EMordecaiItemRarity::Common;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	EMordecaiItemType ItemType = EMordecaiItemType::Material;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	FText SubtypeLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	int32 Quantity = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	bool bShowQuantity = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	bool bIsUnidentified = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	bool bShowPartialInfoBeforeIdentify = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	bool bIsEquipped = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	TArray<FMordecaiItemCardStatRow> Stats;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	TArray<FText> Effects;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|ItemCard")
	FText Description;
};

/**
 * UMordecaiItemCardWidget
 *
 * Non-focusable Tin Tally ItemCard (US-109, AC-109.3).
 * Renders decided inventory fields, rarity word + badge + color, comparison
 * redundancy (arrow glyph + sign + non-stamina color), Equipped pill (never
 * "[equipped]"), unidentified state, and hides blocked Equip/Use actions (D24 / N22).
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiItemCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMordecaiItemCardWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	static FText GetRarityDisplayName(EMordecaiItemRarity Rarity);
	static int32 GetRarityBadgeStrokes(EMordecaiItemRarity Rarity);
	static FText GetItemTypeDisplayName(EMordecaiItemType Type);
	static FLinearColor GetRarityColorForTheme(EMordecaiItemRarity Rarity, const FMordecaiUIThemeColors& Colors);

	static FMordecaiItemCardData BuildCardDataFromInstance(
		const FMordecaiItemInstance& Instance,
		const UMordecaiWeaponDataAsset* CandidateWeapon = nullptr,
		const UMordecaiWeaponDataAsset* EquippedWeaponForCompare = nullptr);

	static FMordecaiItemCardData BuildCardDataFromDefinition(
		const UMordecaiItemDefinition* Def,
		bool bIsIdentified = true,
		bool bIsEquipped = false,
		int32 Quantity = 1,
		const UMordecaiWeaponDataAsset* CandidateWeapon = nullptr,
		const UMordecaiWeaponDataAsset* EquippedWeaponForCompare = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|ItemCard")
	void SetItemData(const FMordecaiItemCardData& InData);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|ItemCard")
	void SetItemInstance(
		const FMordecaiItemInstance& Instance,
		const UMordecaiWeaponDataAsset* CandidateWeapon = nullptr,
		const UMordecaiWeaponDataAsset* EquippedWeaponForCompare = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|ItemCard")
	void ClearItem();

	UFUNCTION(BlueprintCallable, Category = "Mordecai|ItemCard")
	void SetCompactMode(bool bInCompact);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|ItemCard")
	bool IsCompactMode() const { return bCompactMode; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|ItemCard")
	bool HasItem() const { return bHasItem; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|ItemCard")
	const FMordecaiItemCardData& GetCardData() const { return CardData; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|ItemCard")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	const UWidget* GetCardContainerWidget() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> RarityBand;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RarityBandText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> RarityBadge;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ItemNameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ItemTypeText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> UnidentifiedNote;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> StatList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> EffectList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> ActionBar;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisuals();

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> CardWidthBox;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> CardTagOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> EquippedPill;

	UPROPERTY(Transient)
	TObjectPtr<UImage> EquippedPillIcon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EquippedPillText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> UnidentifiedStamp;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> UnidentifiedStampText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> UnidentifiedNoteRow;

	UPROPERTY(Transient)
	TObjectPtr<UImage> UnidentifiedNoteIcon;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> StatStripBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EmptyCardText;

	FMordecaiItemCardData CardData;
	bool bHasItem = false;
	bool bCompactMode = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
