// Project Mordecai — Death Screen Widget (US-062 / US-109 Tin Tally World-voice restyle)

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "UI/LyraActivatableWidget.h"
#include "GameplayTagContainer.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiDeathScreenWidget.generated.h"

class UAbilitySystemComponent;
class UBorder;
class UMordecaiCountdownRingWidget;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class USizeBox;
class UTextBlock;

/**
 * UMordecaiCountdownRingWidget
 *
 * Circular Tin Tally seal countdown ring (DeathScreen/README.md).
 * Draws the outer print shadow, ink outline, lip edge, 7px progress band
 * (rim over well, retreating anticlockwise back to 12 o'clock), inner ink ring,
 * well disc, and 2px dashed inner lip ring using Slate custom vertices without
 * allocating brushes per tick.
 */
UCLASS()
class LYRAGAME_API UMordecaiCountdownRingWidget : public UWidget
{
	GENERATED_BODY()

public:
	void SetProgress(float InProgress);
	float GetProgress() const { return Progress; }

	void SetTheme(EMordecaiUITheme InTheme, const FMordecaiUIThemeColors& InColors);

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	float Progress = 1.f;
	EMordecaiUITheme Theme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors Colors = FMordecaiUIThemeColors::MakeDiorama();
	TSharedPtr<class SMordecaiCountdownRing> MyRingWidget;
};

/**
 * UMordecaiDeathScreenWidget
 *
 * Full-screen Tin Tally World-voice death overlay using CommonUI activatable widget stack.
 * Pushed to UI.Layer.Game on player death by the player controller's
 * UMordecaiDeathScreenComponent (US-086). Shows exact "You Died", the respawn
 * countdown inside a 132px circular seal ring, and the session kill count. Removed on respawn.
 *
 * Pushed by class, it has no designer tree: it builds its own (BuildDefaultContent).
 * Uses GameAndMenu input mode so respawn flow is not blocked.
 * Arena death only (PM call 2026-12-08): no respawn button, no campaign death.
 */
UCLASS()
class LYRAGAME_API UMordecaiDeathScreenWidget : public ULyraActivatableWidget
{
	GENERATED_BODY()

public:
	UMordecaiDeathScreenWidget(const FObjectInitializer& ObjectInitializer);

	/** Format respawn countdown. Rounds up to nearest integer. Empty if <= 0. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	static FString FormatRespawnCountdown(float TimeRemaining);

	/** Format kill count for display on death screen. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	static FString FormatKillCount(int32 Kills);

	/** Initialize the death screen with respawn delay and kill count. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	void InitializeDeathScreen(float RespawnDelay, int32 KillCount);

	/** Count the respawn countdown down by DeltaSeconds, except while the game is paused. NativeTick calls it. */
	void TickCountdown(float DeltaSeconds);

	/** Remaining countdown ratio in [0, 1] for progress ring presentation and tests. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|HUD")
	float GetCountdownProgress() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|HUD")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DeathText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountdownText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> KillCountText;

private:
	/** The tree for a class without one: Tin Tally World-voice death overlay with exact copy (US-086 / US-109). */
	void BuildDefaultContent();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void UpdateCountdownDisplay();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BackgroundDim;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> DeathPlateOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> InlayMatOuter;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> InlayMatFill;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> InnerPanel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DeathDivider;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> CountdownSealSize;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiCountdownRingWidget> CountdownRing;

	float TotalRespawnTime = 0.f;
	float RemainingRespawnTime = 0.f;
	double LastTickWorldTime = -1.0;
	int32 CachedKillCount = 0;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
