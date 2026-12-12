// Project Mordecai — Pickup Prompt Widget (US-079, US-104)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommonInputTypeEnum.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiPickupPromptWidget.generated.h"

class AMordecaiItemPickup;
class UCommonInputSubsystem;
class UMordecaiKeycapWidget;
class UMordecaiPauseMenuSubsystem;
class UMordecaiPickupInteractionComponent;
class UTextBlock;
class UWidget;
class UMordecaiUIThemeSubsystem;

/**
 * UMordecaiPickupPromptWidget
 *
 * Player-assist prompts (US-079, US-104):
 *   - Leading device-aware Interact keycap + "Pick up <item>" label while a
 *     pickup is focused (identification-aware name).
 *   - Leading device-aware Hint keycap + "Inventory" on keyboard/mouse, or
 *     stock Start/Menu glyph + "Menu" on gamepad (Decision #5; never draws a
 *     gamepad cap labelled "Inventory").
 *
 * Binds reactively to UMordecaiPickupInteractionComponent and
 * UCommonInputSubsystem; no per-frame polling.
 */
UCLASS()
class LYRAGAME_API UMordecaiPickupPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// --- Prompt composition (pure, testable) ---

	/** "Pick up <item name>" (keycap renders separately). */
	static FText MakePromptText(const FText& ItemDisplayName);

	/** "Inventory" — the default keyboard/mouse persistent assist hint label. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	static FText GetInventoryHintText();

	/** Device-aware hint label: "Inventory" on KBM, "Menu" on gamepad (Decision #5). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	static FText GetInventoryHintTextForDevice(EMordecaiKeycapDeviceFamily DeviceFamily);

	// --- Binding lifecycle ---

	UFUNCTION(BlueprintCallable, Category = "Mordecai|PickupPrompt")
	void BindToInteraction(UMordecaiPickupInteractionComponent* Interaction);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|PickupPrompt")
	void Unbind();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	bool IsBoundToInteraction() const { return BoundInteraction.IsValid(); }

	// --- State ---

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	FText GetPromptText() const { return CachedPromptText; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	bool IsPromptVisible() const { return bPromptVisible && !bSuppressedByPauseMenu; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	bool IsSuppressedByPauseMenu() const { return bSuppressedByPauseMenu; }

	void BindToPauseMenu(UMordecaiPauseMenuSubsystem* PauseMenuSubsystem);
	void UnbindPauseMenu();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	FText GetActiveInventoryHintText() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	UMordecaiKeycapWidget* GetInteractKeycap() const { return InteractKeycap; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|PickupPrompt")
	UMordecaiKeycapWidget* GetHintKeycap() const { return HintKeycap; }

	/** Drives the real shipped prompt for deterministic gallery fixtures. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PickupPrompt")
	void SetGalleryPreviewPrompt(const FText& Prompt);

	/** Overrides the device family for deterministic gallery fixtures. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|PickupPrompt")
	void SetGalleryPreviewDeviceFamily(EMordecaiKeycapDeviceFamily DeviceFamily);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|PickupPrompt")
	void ClearGalleryPreviewDeviceFamily();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Prompt line ("Pick up ..."), collapsed while nothing is focused. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptText;

	/** Persistent "Inventory" (KBM) / "Menu" (gamepad) hint label. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> InventoryHintText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PromptTag;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InteractKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PromptSocket;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HintPill;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HintKey;

private:
	UFUNCTION()
	void HandleFocusedPickupChanged(AMordecaiItemPickup* FocusedPickup, const FText& ItemDisplayName);

	void BuildDefaultLayout();
	void BindCommonInput();
	void UnbindCommonInput();
	void HandlePauseMenuOpenChanged(bool bIsOpen);
	void HandleInputMethodChanged(ECommonInputType NewInputType);
	void HandleGamepadChanged(FName NewGamepadName);
	EMordecaiKeycapDeviceFamily ComputeCurrentDeviceFamily() const;
	void RefreshVisuals();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> InteractKeycap;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> HintKeycap;

	TWeakObjectPtr<UMordecaiPickupInteractionComponent> BoundInteraction;
	TWeakObjectPtr<UCommonInputSubsystem> BoundCommonInput;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	TWeakObjectPtr<UMordecaiPauseMenuSubsystem> BoundPauseMenuSubsystem;
	FDelegateHandle InputMethodChangedHandle;
	FDelegateHandle GamepadChangedHandle;
	FDelegateHandle ThemeChangedHandle;
	FDelegateHandle PauseMenuOpenChangedHandle;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TOptional<EMordecaiKeycapDeviceFamily> PreviewDeviceFamilyOverride;
	EMordecaiKeycapDeviceFamily ActiveDeviceFamily = EMordecaiKeycapDeviceFamily::KeyboardMouse;
	FText CachedPromptText;
	bool bPromptVisible = false;
	bool bSuppressedByPauseMenu = false;
};
