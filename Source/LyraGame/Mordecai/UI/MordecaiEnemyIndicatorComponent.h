// Project Mordecai — Enemy Indicator Component (US-064, US-110)

#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "MordecaiEnemyIndicatorComponent.generated.h"

class UIndicatorDescriptor;
class ULyraIndicatorManagerComponent;
class UMordecaiEnemyIndicatorWidget;

/**
 * UMordecaiEnemyIndicatorComponent
 *
 * Attached to enemy characters. Manages registration/unregistration of a
 * Tin Tally world-space EnemyTag indicator with Lyra's IndicatorSystem.
 *
 * Registration:
 *   - Every non-Boss living enemy requests its indicator from BeginPlay.
 *   - Boss-tier enemies use BossBar rather than EnemyTag (US-110).
 *   - Damage and aggro notifications remain idempotent retry triggers.
 *   - Arena reset replaces the descriptor so its widget reads current attributes.
 *
 * Distance-based LOD and visibility:
 *   - Indicator enters far LOD beyond IndicatorFarThreshold (default 1400 cm).
 *   - Indicator is hidden beyond IndicatorVisibilityRange (default 2000 cm).
 *   - Checked on a low-frequency timer (every 0.25s).
 *
 * See: US-064, US-092, US-110
 */
UCLASS(BlueprintType, meta = (BlueprintSpawnableComponent))
class LYRAGAME_API UMordecaiEnemyIndicatorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMordecaiEnemyIndicatorComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	// --- Configuration ---

	/** Z offset above enemy for indicator placement (AC-064.2, AC-110.1). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Indicator")
	float IndicatorHeightOffset = 120.0f;

	/** Distance beyond which EnemyTag simplifies to its far LOD (tier marks + 112px health lane). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Indicator")
	float IndicatorFarThreshold = 1400.0f;

	/** Maximum distance from player for indicator visibility (AC-064.4). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Indicator")
	float IndicatorVisibilityRange = 2000.0f;

	/** Widget class for the enemy indicator. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Indicator")
	TSoftClassPtr<UMordecaiEnemyIndicatorWidget> IndicatorWidgetClass;

	// --- Registration Retries / Lifecycle ---

	/** Called when the enemy takes damage. Idempotently retries registration (AC-064.2). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	void NotifyDamageReceived();

	/** Called when the enemy enters aggro range. Idempotently retries registration (AC-064.2). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	void NotifyAggroActivated();

	/** Called after arena reset restores the enemy. Re-registers and refreshes its indicator. */
	void NotifyArenaReset();

	/** Called when the enemy dies. Unregisters indicator (AC-064.3). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	void NotifyDeath();

	// --- Queries ---

	/** Returns true if the indicator is currently registered with the IndicatorSystem. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	bool IsIndicatorRegistered() const { return bIndicatorRegistered; }

	/** Returns true when indicator registration is suppressed for marketing captures (false for shipped Tin Tally tags). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	bool IsSuppressedForMarketingCapture() const { return bSuppressedForMarketingCapture; }

	/** Returns true if the given distance is within IndicatorVisibilityRange (AC-064.4). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Indicator")
	bool IsWithinVisibilityRange(float Distance) const;

	/** Returns true if the given distance triggers the simplified far EnemyTag LOD. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Indicator")
	bool IsFarDistance(float Distance) const;

	/** Returns whether the indicator is currently in far LOD. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Indicator")
	bool IsCurrentlyFar() const { return bIsCurrentlyFar; }

	/** Bound widget registration so distance LOD updates push immediately to the live widget. */
	void RegisterBoundWidget(UMordecaiEnemyIndicatorWidget* Widget);
	void UnregisterBoundWidget(UMordecaiEnemyIndicatorWidget* Widget);
	UMordecaiEnemyIndicatorWidget* GetBoundWidget() const { return BoundWidget.Get(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool ShouldUseEnemyTag() const;
	void RegisterIndicator();
	void UnregisterIndicator();
	void UpdateVisibility();

	/** Find the local player's IndicatorManagerComponent. */
	ULyraIndicatorManagerComponent* FindIndicatorManager() const;

	UPROPERTY()
	TObjectPtr<UIndicatorDescriptor> ActiveDescriptor;

	TWeakObjectPtr<UMordecaiEnemyIndicatorWidget> BoundWidget;

	FTimerHandle VisibilityTimerHandle;
	bool bIndicatorRequested = false;
	bool bIndicatorRegistered = false;
	bool bSuppressedForMarketingCapture = false;
	bool bMarketingCritWindowOnly = false;
	bool bIsCurrentlyFar = false;
};
