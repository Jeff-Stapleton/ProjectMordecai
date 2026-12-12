// Project Mordecai — Tin Tally Device-Aware Keycap Widget (US-104)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommonInputTypeEnum.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiKeycapWidget.generated.h"

class UCommonInputSubsystem;
class UImage;
class UOverlay;
class UScaleBox;
class UTextBlock;
class UMordecaiUIThemeSubsystem;

UENUM(BlueprintType)
enum class EMordecaiKeycapAction : uint8
{
	None,
	Interact,
	Inventory,
	Pause,
	Spell1,
	Spell2,
	Spell3,
	Spell4,
	WeaponSwapNext,
	WeaponSwapPrev,
	LightAttack,
	HeavyAttack,
	Block,
	Dodge,
	Jump,
	Sprint
};

/**
 * UMordecaiKeycapWidget
 *
 * CommonInput-driven Tin Tally keycap widget (US-104). Wraps stock CommonInput
 * controller-data glyph art (or Mono text for keyboard keys) inside the Tin Tally
 * keycap frame and states across Keyboard/Mouse, Xbox, and PlayStation.
 * Subscribes reactively to UCommonInputSubsystem (no per-frame polling).
 */
UCLASS()
class LYRAGAME_API UMordecaiKeycapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void SetKeyBindings(FKey InKeyboardMouseKey, FKey InGamepadKey);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void SetAction(EMordecaiKeycapAction InAction);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void SetVisualState(EMordecaiKeycapState InState);

	/** Opt-in centered front-end padding (D7); default false keeps pause/HUD/dialog keycaps pixel-unchanged. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void SetUseCenteredFrontEndPadding(bool bEnable);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool UsesCenteredFrontEndPadding() const { return bUseCenteredFrontEndPadding; }

	UTextBlock* GetKeycapLabelWidget() const { return KeycapLabel; }
	UOverlay* GetKeycapSolidFrameWidget() const { return KeycapSolidFrame; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily InFamily);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void ClearPreviewDeviceFamily();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	EMordecaiKeycapDeviceFamily GetActiveDeviceFamily() const { return ActiveDeviceFamily; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FKey GetActiveKey() const { return ActiveKey; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	EMordecaiKeycapShape GetActiveShape() const { return ActiveShape; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	EMordecaiKeycapState GetEffectiveState() const { return EffectiveState; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool IsBoundForActiveDevice() const { return ActiveKey.IsValid(); }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FText GetDisplayText() const { return CachedDisplayText; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FString GetGlyphAssetPath() const { return CachedGlyphAssetPath; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool HasStockGlyphBrush() const { return bHasStockGlyphBrush; }

	/** Returns the line-height percentage last applied to KeycapLabel (default 1.0 when centered). */
	float GetKeycapLabelLineHeightPercentage() const { return AppliedLabelLineHeightPercentage; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool IsSubscribedToCommonInput() const { return bSubscribedToCommonInput; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FKey GetKeyboardMouseKey() const { return KeyboardMouseKey; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FKey GetGamepadKey() const { return GamepadKey; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	static EMordecaiKeycapDeviceFamily ResolveDeviceFamily(ECommonInputType InputType, FName GamepadName);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	static FName GetCanonicalGamepadName(EMordecaiKeycapDeviceFamily Family);

	static void GetHeroActionKeys(
		EMordecaiKeycapAction Action,
		FKey& OutKeyboardMouseKey,
		FKey& OutGamepadKey);

	static EMordecaiKeycapShape ResolveShapeForKey(
		const FKey& Key,
		EMordecaiKeycapDeviceFamily Family);

	static FText ResolveDisplayTextForKey(
		const FKey& Key,
		EMordecaiKeycapDeviceFamily Family);

	static bool TryResolveStockInputBrush(
		const FKey& Key,
		EMordecaiKeycapDeviceFamily Family,
		FSlateBrush& OutBrush,
		FString& OutAssetPath);

	static FString DeviceFamilyToString(EMordecaiKeycapDeviceFamily Family);
	static FString KeycapStateToString(EMordecaiKeycapState State);
	static FString KeycapShapeToString(EMordecaiKeycapShape Shape);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UOverlay> KeycapSolidFrame;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UOverlay> KeycapUnboundFrame;

	UPROPERTY()
	TObjectPtr<UScaleBox> KeycapGlyphScaleBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> KeycapGlyph;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> KeycapLabel;

private:
	void BuildDefaultLayout();
	void BindCommonInput();
	void UnbindCommonInput();
	void HandleInputMethodChanged(ECommonInputType NewInputType);
	void HandleGamepadChanged(FName NewGamepadName);
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisuals();
	EMordecaiKeycapDeviceFamily ComputeCurrentDeviceFamily() const;

	FKey KeyboardMouseKey;
	FKey GamepadKey;
	EMordecaiKeycapState RequestedState = EMordecaiKeycapState::Normal;
	TOptional<EMordecaiKeycapDeviceFamily> PreviewDeviceFamilyOverride;
	EMordecaiKeycapDeviceFamily ActiveDeviceFamily = EMordecaiKeycapDeviceFamily::KeyboardMouse;
	FKey ActiveKey;
	EMordecaiKeycapShape ActiveShape = EMordecaiKeycapShape::Square;
	EMordecaiKeycapState EffectiveState = EMordecaiKeycapState::Unbound;
	FText CachedDisplayText;
	FString CachedGlyphAssetPath;
	bool bHasStockGlyphBrush = false;
	bool bSubscribedToCommonInput = false;
	bool bUseCenteredFrontEndPadding = false;
	float AppliedLabelLineHeightPercentage = 1.0f;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();

	TWeakObjectPtr<UCommonInputSubsystem> BoundCommonInput;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle InputMethodChangedHandle;
	FDelegateHandle GamepadChangedHandle;
	FDelegateHandle ThemeChangedHandle;
};
