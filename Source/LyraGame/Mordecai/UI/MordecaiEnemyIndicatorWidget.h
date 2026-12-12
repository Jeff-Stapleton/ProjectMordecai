// Project Mordecai — Tin Tally Enemy Tag Indicator Widget (US-064, US-092, US-110)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "UI/IndicatorSystem/IActorIndicatorWidget.h"

#include "MordecaiEnemyIndicatorWidget.generated.h"

class UAbilitySystemComponent;
class UBorder;
class UCanvasPanel;
class UIndicatorDescriptor;
class UMaterialInstanceDynamic;
class UMordecaiEnemyIndicatorComponent;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class UProgressBar;
class USizeBox;
class UTextBlock;
class UHorizontalBox;
class UImage;
class UTexture2D;
class UVerticalBox;
struct FOnAttributeChangeData;

/**
 * UMordecaiEnemyIndicatorWidget
 *
 * World-space Tin Tally EnemyTag widget rendered via Lyra's IndicatorSystem.
 * Preserves NameText, HealthProgressBar, and StatusIconContainer while adding
 * Tin Tally tier diamonds, dual-edged 150px health+posture gauge, damage trail,
 * posture-broken/knockdown state chip, sorted status tokens (max 3 + overflow),
 * far LOD simplification, and live Diorama / High Contrast theme retinting.
 *
 * See: US-064, US-092, US-110
 */
UCLASS()
class LYRAGAME_API UMordecaiEnemyIndicatorWidget : public UUserWidget, public IIndicatorWidgetInterface
{
	GENERATED_BODY()

public:
	// --- IIndicatorWidgetInterface ---

	virtual void BindIndicator_Implementation(UIndicatorDescriptor* Indicator) override;
	virtual void UnbindIndicator_Implementation(const UIndicatorDescriptor* Indicator) override;

	// --- Health Bar Color (AC-064.8, AC-110.1) ---

	/** Return the stable foe-red enemy-health color. The percentage is accepted for binding compatibility. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	static FLinearColor CalcHealthBarColor(float HealthPercent);

	/** The single Tin Tally foe enemy-health color, used at every health percentage. */
	static const FLinearColor HealthColorRed;

	/** Standard Tin Tally EnemyTag widths (150px near, 112px far). */
	static constexpr float NearGaugeWidthPx = 150.f;
	static constexpr float FarGaugeWidthPx = 112.f;

	/** Padding around the enemy's projected bounds for the critical brackets (EnemyTag README:19). */
	static constexpr float CriticalBracketsPaddingPx = 12.f;

	/** Scaled viewport-pixel padding for critical brackets: +12 design px scaled by viewport height / 1080. */
	static float ComputeScaledCriticalBracketsPaddingPx(float ViewportHeightPx)
	{
		return CriticalBracketsPaddingPx * (ViewportHeightPx / 1080.f);
	}

	/** Gap between the right edge of CriticalBrackets and the Riposte tag (EnemyTag preview). */
	static constexpr float RiposteTagGapPx = 10.f;

	// --- Status Icon Configuration (AC-064.7) ---

	/** Maps status tags to icon textures. Missing textures fall back to Tin Tally status glyphs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Indicator")
	TMap<FGameplayTag, TSoftObjectPtr<UTexture2D>> StatusIconMap;

	/** Enemy display name shown in the name pill when non-empty. Never falls back to internal actor GetName(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Indicator")
	FText EnemyDisplayName;

	/** Enemy encounter tier driving diamond marks / Summon styling / Miniboss ribbon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Indicator")
	EMordecaiEnemyTier EnemyTier = EMordecaiEnemyTier::Basic;

	/** Toggle simplified far LOD (tier marks + 112px health lane only). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	void SetFarLOD(bool bInFarLOD);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Indicator")
	bool IsFarLOD() const { return bIsFarLOD; }

	/** Current bound enemy actor (for HUD damage-pop overlap avoidance). */
	AActor* GetBoundEnemyActor() const { return BoundEnemy.Get(); }

	/** True when the critical-window corner brackets are currently visible (for bridge telemetry & tests). */
	bool IsCriticalBracketsVisible() const;

	/** True when the Riposte prompt tag is currently visible (for bridge telemetry & tests). */
	bool IsRiposteTagVisible() const;

	/** True when the main enemy tag column (name/gauge/state/status) is visible (false in -MordecaiMarketingShowCritWindow). */
	bool IsTagColumnVisible() const;

	/** Sub-widgets for bridge geometry inspection & tests. */
	UWidget* GetCriticalBracketsWidget() const { return CriticalBrackets; }
	UWidget* GetRiposteTagWidget() const { return RiposteTag; }

	/** Set preview enemy bounds relative to the tag's bottom-centre anchor (gallery / Tier 1 tests). */
	void SetPreviewEnemyBounds(const FBox2D& BoundsRelativeToAnchor);

	/** Compute the bound enemy's projected screen-space bounds in viewport pixels. */
	bool ComputeProjectedEnemyBoundsScreenRect(FBox2D& OutViewportRect) const;

	/** Restrict display to critical-window overlay only (used by -MordecaiMarketingShowCritWindow). */
	void SetMarketingCritWindowOnly(bool bInCritWindowOnly);

	/** Deterministic preview setup for Tin Tally gallery and Tier 1 tests. */
	void ConfigurePreviewState(
		EMordecaiEnemyTier InTier,
		const FText& InDisplayName,
		float HealthPercent,
		float TrailPercent,
		float PosturePercent,
		bool bInPostureBroken,
		bool bInKnockedDown,
		const TArray<FGameplayTag>& InStatuses,
		bool bInFarLOD,
		EMordecaiUITheme InTheme,
		bool bInShowCriticalWindow = true,
		bool bInParried = false);

	/** Direct theme override for headless tests / gallery sheets. */
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// --- Preserved Bindings (AC-110.1) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> StatusIconContainer;

	// --- Tin Tally EnemyTag Bindings (AC-110.1) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> TierMarks;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PostureProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> StateChip;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StateText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> CriticalBrackets;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> RiposteTag;

private:
	void BuildDefaultContent();
	void BindToASC(UAbilitySystemComponent* ASC);
	void UnbindFromASC();

	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void OnMaxHealthChanged(const FOnAttributeChangeData& Data);
	void OnPostureChanged(const FOnAttributeChangeData& Data);
	void OnMaxPostureChanged(const FOnAttributeChangeData& Data);
	void OnPostureStateTagChanged(const FGameplayTag Tag, int32 NewCount);
	void OnStatusTagChanged(const FGameplayTag Tag, int32 NewCount);

	void UpdateHealthDisplay(bool bSnapTrail = false);
	void UpdatePostureDisplay();
	void UpdateCriticalWindowVisibility();
	void ApplyCriticalWindowBounds(const FBox2D& EnemyBoundsRelativeToAnchor, float PaddingLocalPx = CriticalBracketsPaddingPx);
	void UpdateProjectedCriticalBounds(const FGeometry& MyGeometry);
	void RefreshCriticalBracketsBrush(const FVector2D& BracketsSizePx);
	bool IsCriticalWindowActive() const;
	void UpdateHeaderDisplay();
	void UpdateLODVisibility();
	void RebuildStatusTokens();
	void RefreshThemeVisuals();

	static int32 GetStatusSortRank(const FGameplayTag& Tag);
	static UTexture2D* LoadStatusGlyphTexture(const FGameplayTag& Tag);

	// Owned native sub-widgets for Tin Tally layout & live theme retinting
	UPROPERTY()
	TObjectPtr<UVerticalBox> TagColumn;

	UPROPERTY()
	TObjectPtr<USizeBox> CriticalAnchorBox;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> CriticalOverlayCanvas;

	UPROPERTY()
	TObjectPtr<UHorizontalBox> HeaderRow;

	UPROPERTY()
	TObjectPtr<UImage> MinibossRibbonLeft;

	UPROPERTY()
	TObjectPtr<UImage> MinibossRibbonRight;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MinibossRibbonLeftTex;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MinibossRibbonRightTex;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CriticalBracketsTex;

	UPROPERTY()
	TObjectPtr<UMordecaiKeycapWidget> RiposteKeycap;

	UPROPERTY()
	TObjectPtr<UTextBlock> RiposteText;

	UPROPERTY()
	TObjectPtr<UBorder> NamePillInkBorder;

	UPROPERTY()
	TObjectPtr<UBorder> NamePill;

	UPROPERTY()
	TObjectPtr<UHorizontalBox> NamePillRow;

	UPROPERTY()
	TObjectPtr<UHorizontalBox> FarTierMarks;

	UPROPERTY()
	TObjectPtr<USizeBox> HealthBarSize;

	UPROPERTY()
	TObjectPtr<UBorder> GaugeInkBorder;

	UPROPERTY()
	TObjectPtr<UBorder> GaugeRimBorder;

	UPROPERTY()
	TObjectPtr<UBorder> GaugeInnerInk;

	UPROPERTY()
	TObjectPtr<UBorder> GaugeWellBorder;

	UPROPERTY()
	TObjectPtr<UBorder> HealthLaneBorder;

	UPROPERTY()
	TObjectPtr<UBorder> PostureLaneBorder;

	UPROPERTY()
	TObjectPtr<UTextBlock> StateMultiplierText;

	UPROPERTY()
	TObjectPtr<UProgressBar> HealthTrailBar;

	UPROPERTY()
	TObjectPtr<UBorder> CriticalNotch;

	UPROPERTY()
	TObjectPtr<UBorder> LaneGap;

	UPROPERTY()
	TObjectPtr<USizeBox> PostureLaneSize;

	UPROPERTY()
	TObjectPtr<UImage> PostureStripeOverlay;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PostureStripeMID;

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	TWeakObjectPtr<AActor> BoundEnemy;
	TWeakObjectPtr<UMordecaiEnemyIndicatorComponent> BoundIndicatorComponent;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();

	float CachedHealth = 100.f;
	float CachedMaxHealth = 100.f;
	float TrailPercent = 1.f;
	float TrailHoldRemaining = 0.f;

	float CachedPosture = 100.f;
	float CachedMaxPosture = 100.f;
	float StaggerMultiplier = 1.5f;
	float KnockDownMultiplier = 2.0f;
	bool bPostureBroken = false;
	bool bKnockedDown = false;
	bool bParried = false;
	bool bIsFarLOD = false;
	bool bFreezePreviewState = false;
	bool bShowCriticalWindowInPreview = true;
	bool bMarketingCritWindowOnly = false;
	FBox2D PreviewEnemyBounds = FBox2D(FVector2D(-38.f, 14.f), FVector2D(38.f, 116.f));
	FVector2D LastBracketsSizePx = FVector2D(100.f, 126.f);

	/** Active status tags sorted on rebuild. */
	TArray<FGameplayTag> ActiveStatusTags;
};
