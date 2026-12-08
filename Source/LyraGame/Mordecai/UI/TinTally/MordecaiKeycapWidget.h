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

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily InFamily);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Keycap")
	void ClearPreviewDeviceFamily();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	EMordecaiKeycapDeviceFamily GetActiveDeviceFamily() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FKey GetActiveKey() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	EMordecaiKeycapShape GetActiveShape() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	EMordecaiKeycapState GetEffectiveState() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool IsBoundForActiveDevice() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FText GetDisplayText() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	FString GetGlyphAssetPath() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool HasStockGlyphBrush() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Keycap")
	bool IsSubscribedToCommonInput() const;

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
	TObjectPtr<UOverlay> KeycapFrame;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> KeycapGlyph;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> KeycapLabel;

private:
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
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();

	TWeakObjectPtr<UCommonInputSubsystem> BoundCommonInput;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle InputMethodChangedHandle;
	FDelegateHandle GamepadChangedHandle;
	FDelegateHandle ThemeChangedHandle;
};
