// Project Mordecai — Loading Screen Widget (issue #39 / US-112 Tin Tally restyle)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/DataTable.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiLoadingScreenWidget.generated.h"

class UBorder;
class UMordecaiKeycapWidget;
class UMordecaiTallyWidget;
class UMordecaiUIThemeSubsystem;
class USizeBox;
class UTextBlock;

/** Row type for optional DT_LoadingTips DataTable (LoadingScreen/README.md). */
USTRUCT(BlueprintType)
struct LYRAGAME_API FMordecaiLoadingTipRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Loading")
	FKey KBMKey;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Loading")
	FKey GamepadKey;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Loading")
	FText TipText;
};

/**
 * UMordecaiLoadingScreenWidget
 *
 * The game's Tin Tally loading screen. Config/DefaultGame.ini sets CommonLoadingScreenSettings.LoadingScreenWidget
 * to this class. Builds its own tree in Initialize() so no-local-player boot never renders a blank screen.
 * Preserves Background, TitleText, StatusText, and adds BindWidgetOptional TallyThrobber, TipBorder, TipKey, TipText.
 * Logs "MordecaiLoadingScreen: shown" each time it goes on screen (playtest_boot.py checks for it).
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiLoadingScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The large line: the game's name ("Project Mordecai", displayed ToUpper as "PROJECT MORDECAI"). */
	static FText GetTitleText();

	/** The line under the title ("Loading..."). */
	static FText GetStatusText();

	/** The tip strip label ("Tip"). */
	static FText GetTipLabelCopy();

	/** Built-in plain-voice curated loading tips from LoadingScreen/README.md. */
	static TArray<FMordecaiLoadingTipRow> GetDefaultLoadingTips();

	/** The class ULoadingScreenManager shows: CommonLoadingScreenSettings.LoadingScreenWidget, loaded. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	static TSubclassOf<UUserWidget> GetConfiguredLoadingScreenWidgetClass();

	virtual bool Initialize() override;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void SetTip(const FText& InTipText, FKey InKBMKey = FKey(), FKey InGamepadKey = FKey());

	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void ClearTip();

	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void SelectNextRandomTip();

	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void SelectNextRandomTipForDevice(EMordecaiKeycapDeviceFamily DeviceFamily);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void SetLoadingTipsTable(UDataTable* InTable);

	static void ResetLastTipForTest();

	/** Deterministic step for the Tin Tally throbber loop (also driven by NativeTick). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void AdvanceThrobber(float DeltaSeconds);

	/** Freeze NativeTick throbber advancement for deterministic gallery frame captures. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void SetThrobberPausedForPreview(bool bPaused) { bThrobberPausedForPreview = bPaused; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|UI")
	int32 GetThrobberFrameIndex() const { return ThrobberFrameIndex; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|UI")
	bool IsTipStripVisible() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UBorder* GetBackgroundWidget() const { return Background; }
	UTextBlock* GetTitleTextWidget() const { return TitleText; }
	UTextBlock* GetStatusTextWidget() const { return StatusText; }
	UMordecaiTallyWidget* GetTallyThrobberWidget() const { return TallyThrobber; }
	UBorder* GetTipBorderWidget() const { return TipBorder; }
	UTextBlock* GetTipLabelWidget() const { return TipLabelText; }
	UMordecaiKeycapWidget* GetTipKeyWidget() const { return TipKey; }
	UTextBlock* GetTipTextWidget() const { return TipText; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiTallyWidget> TallyThrobber;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> TipBorder;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKeycapWidget> TipKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TipText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TipLabelText;

	UPROPERTY(EditDefaultsOnly, Category = "Mordecai|UI")
	TObjectPtr<UDataTable> LoadingTipsTable;

private:
	/** An opaque full-screen background, wordmark, status row with throbber, and tip strip. */
	void BuildDefaultContent();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void ConfigureThrobberAtlas();
	void UpdateThrobberDisplay();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TipDivider;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> TipKeySizeBox;

	float ThrobberElapsedSeconds = 0.f;
	int32 ThrobberFrameIndex = 0;
	bool bThrobberPausedForPreview = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
