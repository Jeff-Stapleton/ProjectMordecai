// Project Mordecai — Tin Tally Damage Number Pop Widget (US-110)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiDamagePopWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UTexture2D;

/**
 * UMordecaiDamagePopWidget
 *
 * Preallocated Tin Tally damage/healing pop widget owned inside
 * UMordecaiCombatHUDWidget::DamagePopCanvas (pool of 20; never constructed per hit).
 *
 * Implements the DamageNumber design card:
 *   - Integer digits ("14", "+40", "42!", "Immune") in pop font with ink outline & print shadow
 *   - No type glyph for Physical / Slash / Pierce / Blunt / untagged (D15)
 *   - 22x22 stamp for typed elemental/magical damage, heal, block, immune, weakness/resisted
 *   - Shadow inverted face + DamageShadowEdge outline + ink halo keyline
 *   - Radiant bright face + Good outline + ink halo keyline
 *   - Critical starburst backing (existing cooked T_UI_Badge_FeatLegendary) + 45px digits + "!"
 *
 * See: US-110, AC-110.3, AC-110.4, #219
 */
UCLASS()
class LYRAGAME_API UMordecaiDamagePopWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Apply a pop entry and active theme in-place (zero allocations). */
	void ApplyPopEntry(
		const FMordecaiDamagePopEntry& Entry,
		EMordecaiUITheme Theme,
		const FMordecaiUIThemeColors& Colors);

	/**
	 * Set fade alpha cleanly over the last 300ms without Slate turning digits grey:
	 * enables bSeparateFillAlpha on the ink outline and scales shadow alpha with Alpha.
	 */
	void SetFadeAlpha(float Alpha);

	/** Additive per-pop sequence id from FMordecaiDamagePopEntry (0 when collapsed/idle). */
	uint64 GetActiveSequenceId() const { return ActiveSequenceId; }
	void ClearActiveSequenceId() { ActiveSequenceId = 0; }

	/** Pure formatting rules for Tier 1 testing & deterministic display. */
	static FString FormatDisplayText(const FMordecaiDamagePopEntry& Entry);

	/** Returns the Tin Tally glyph asset suffix (e.g. "fire", "shadow") or empty for Physical/untagged (D15). */
	static FString GetTypeGlyphName(const FGameplayTag& DamageTypeTag);

	/** True iff this damage tag displays a type glyph stamp (always false for Physical/subtypes per D15). */
	static bool ShouldShowTypeGlyph(const FGameplayTag& DamageTypeTag);

	/** Direct accessors for tests & numerical verification. */
	UTextBlock* GetDigitsText() const { return DigitsText; }
	UTextBlock* GetHaloText() const { return HaloText; }
	UBorder* GetStampBorder() const { return StampBorder; }
	UImage* GetTypeGlyphImage() const { return TypeGlyphImage; }
	UImage* GetModifierGlyphImage() const { return ModifierGlyphImage; }
	UOverlay* GetBurstContainer() const { return BurstContainer; }

protected:
	virtual void NativeOnInitialized() override;

private:
	void BuildDefaultContent();
	static UTexture2D* LoadGlyph(const FString& GlyphName);

	UPROPERTY()
	TObjectPtr<UHorizontalBox> RootRow;

	UPROPERTY()
	TObjectPtr<UOverlay> DigitsOverlay;

	UPROPERTY()
	TObjectPtr<UOverlay> BurstContainer;

	UPROPERTY()
	TObjectPtr<UImage> BurstInkImage;

	UPROPERTY()
	TObjectPtr<UImage> BurstFaceImage;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> StarburstTexture;

	UPROPERTY()
	TObjectPtr<UTextBlock> HaloText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DigitsText;

	UPROPERTY()
	TObjectPtr<USizeBox> StampSizeBox;

	UPROPERTY()
	TObjectPtr<UBorder> StampOuterInk;

	UPROPERTY()
	TObjectPtr<UBorder> StampBorder;

	UPROPERTY()
	TObjectPtr<UImage> TypeGlyphImage;

	UPROPERTY()
	TObjectPtr<UImage> ModifierGlyphImage;

	FLinearColor CachedInkColor = FMordecaiUIThemeColors::MakeDiorama().Ink;
	bool bCachedUseHaloShadow = false;
	uint64 ActiveSequenceId = 0;
};
