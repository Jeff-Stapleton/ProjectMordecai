// Project Mordecai — Combat HUD Root Widget (US-052, US-055, US-061)

#pragma once

#include "CoreMinimal.h"
#include "UI/LyraActivatableWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiCombatHUDWidget.generated.h"

class UAbilitySystemComponent;
class UUserWidget;
class UWidget;
class UMordecaiHealthBarWidget;
class UMordecaiStaminaBarWidget;
class UMordecaiPostureBarWidget;
class UMordecaiSpellPointsBarWidget;
class UMordecaiStatusEffectBarWidget;
class UMordecaiSpellCooldownWidget;
class UMordecaiComboCounterWidget;
class UMordecaiCombatFeedbackWidget;
class UMordecaiKillCounterWidget;
class UMordecaiPickupPromptWidget;
class UMordecaiEquippedWeaponWidget;
class UMordecaiEquipmentComponent;
class UMordecaiPickupInteractionComponent;
class UMordecaiDamagePopComponent;
class UMordecaiDamagePopWidget;
class UMordecaiSpellDataAsset;
class UIndicatorLayer;
class UCanvasPanel;
class UOverlay;
class UBorder;
class UMordecaiUIThemeSubsystem;
struct FOnAttributeChangeData;

/**
 * UMordecaiCombatHUDWidget
 *
 * Activatable CommonUI root that hosts all combat UI elements:
 * Health bar, Stamina bar, Posture bar, Spell Points bar,
 * Status Effect bar, and Spell Cooldown widgets.
 *
 * Call BindToASC() to wire all child widgets to the player's ASC.
 * The UMG Blueprint will lay out the children in this container.
 */
UCLASS()
class LYRAGAME_API UMordecaiCombatHUDWidget : public ULyraActivatableWidget
{
	GENERATED_BODY()

public:
	/** A persistent HUD must keep Enhanced Input routed to gameplay while it is the active CommonUI leaf. */
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	/** Pure cursor policy shared by tick and Tier 1 tests. */
	static bool ShouldShowAimReticle(
		bool bHUDActive,
		bool bMouseAndKeyboard,
		bool bGamePaused);

	/** Bind all child combat widgets to an AbilitySystemComponent. (AC-052.5, AC-055.10) */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	void BindToASC(UAbilitySystemComponent* ASC);

	/** Bind cooldown widgets A-D to spell loadout slots 0-3 after the abilities are granted. */
	void BindSpellCooldownSlots(
		UAbilitySystemComponent* ASC,
		const TArray<TObjectPtr<UMordecaiSpellDataAsset>>& SpellDataAssets);

	/** Bind the loadout plate to the local pawn's equipment state. */
	void BindToEquipmentComponent(UMordecaiEquipmentComponent* Equipment);

	/** Bind pickup/inventory assist prompts to the local pawn. */
	void BindToInteraction(UMordecaiPickupInteractionComponent* Interaction);

	/** Bind the preallocated 20-widget DamageNumber pool to the player's damage pop component (US-110). */
	void BindToDamagePopComponent(UMordecaiDamagePopComponent* InDamagePopComponent);

	/** Returns the number of preallocated UMordecaiDamagePopWidget instances owned by DamagePopCanvas. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	int32 GetDamagePopPoolCount() const { return DamagePopPool.Num(); }

	/** Returns the DamagePopCanvas layer inside the combat HUD root (US-110). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	UCanvasPanel* GetDamagePopCanvas() const { return DamagePopCanvas; }

	/** Returns the number of non-null child widget slots (for smoke test verification). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	int32 GetBoundChildCount() const;

	/** Pickup/inventory assist prompts (US-079). May be null if a BP layout omits the slot. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	UMordecaiPickupPromptWidget* GetPickupPrompt() const { return PickupPrompt; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	UMordecaiEquippedWeaponWidget* GetEquippedWeaponWidget() const { return EquippedWeaponWidget; }

	/** Reflection-safe widget lookup used by PIE integration checks and designer diagnostics. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	UWidget* GetNamedWidget(UUserWidget* Owner, FName WidgetName) const;

	/** Applies the design system's 32px or 96px edge margin without moving centre lanes. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	void SetHUDMargin(float InMargin);

	/** Boss/banner width that clears the left HUD column at the active margin. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	float GetTopCenterSafeWidth() const;

	/** Applies Normal (0), Large (1), or XL (2) callout text without moving the combo lane. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	void SetCombatTextSize(int32 TextSizeIndex);

	/** Deterministic low-health rim step used by tick and visual tests. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	void UpdateLowHealthRimForTime(float TimeSeconds);

	/**
	 * Clamps a center-aligned (0.5, 0.5) damage pop position below every overlapping
	 * enemy tag bounding box so no part of the pop covers any enemy's health gauge.
	 */
	static FVector2D ClampPopPositionBelowTags(
		FVector2D PopCenter,
		const FVector2D& PopSize,
		const TArray<FBox2D>& TagRects,
		float ClearancePx = 8.f);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Full-screen projection surface for Lyra IndicatorSystem descriptors (US-092). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UIndicatorLayer> IndicatorLayer;

	/** Full-screen HitTestInvisible canvas owning the preallocated 20-widget DamageNumber pool (US-110). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> DamagePopCanvas;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UOverlay> GaugePlate;

	// --- Core Resource Bars (US-052) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiHealthBarWidget> HealthBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiStaminaBarWidget> StaminaBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiPostureBarWidget> PostureBar;

	// --- Spell HUD (US-055) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiSpellPointsBarWidget> SpellPointsBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiStatusEffectBarWidget> StatusEffectBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiSpellCooldownWidget> SpellCooldownA;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiSpellCooldownWidget> SpellCooldownB;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiSpellCooldownWidget> SpellCooldownC;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiSpellCooldownWidget> SpellCooldownD;

	// --- Combat Feedback (US-061) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiComboCounterWidget> ComboCounter;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiCombatFeedbackWidget> CombatFeedback;

	// --- Kill Counter (US-063) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKillCounterWidget> KillCounter;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UOverlay> TallyRailHead;

	// --- Pickup / Inventory Assist Prompts (US-079) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiPickupPromptWidget> PickupPrompt;

	// --- Loadout Plate (US-091 / D20) ---

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiEquippedWeaponWidget> EquippedWeaponWidget;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> LowHealthFrame;

	/** Screenshot-visible reticle that follows the live OS cursor without participating in hit testing. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> AimCursorRoot;

private:
	void BuildDefaultLayout();
	void BuildDamagePopPool(UCanvasPanel* Root);
	void UpdateDamagePops(float NowSeconds);
	void BuildLowHealthFrame(UCanvasPanel* Root);
	void BuildAimCursor(UCanvasPanel* Root);
	void UpdateAimCursor();
	void OnHUDHealthChanged(const FOnAttributeChangeData& Data);
	void OnHUDMaxHealthChanged(const FOnAttributeChangeData& Data);
	void UpdateLowHealthFrame();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	static constexpr int32 DamagePopPoolCapacity = 20;

	UPROPERTY()
	TArray<TObjectPtr<UMordecaiDamagePopWidget>> DamagePopPool;

	TArray<uint64> DamagePopSlotSequenceIds;
	TWeakObjectPtr<UMordecaiDamagePopComponent> BoundDamagePopComponent;
	bool bDamagePopThemeDirty = true;

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TObjectPtr<UBorder> CachedGaugeRim;
	bool bRimStepInitialized = false;
	bool bLastRimVitalStep = false;
	TWeakObjectPtr<UMordecaiEquipmentComponent> BoundEquipment;
	TWeakObjectPtr<UMordecaiPickupInteractionComponent> BoundInteraction;
	float HUDMargin = 32.f;
	float CachedHUDHealth = 100.f;
	float CachedHUDMaxHealth = 100.f;
};
