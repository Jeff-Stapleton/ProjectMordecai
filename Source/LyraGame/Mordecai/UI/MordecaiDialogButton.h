// Project Mordecai — Tin Tally Dialog Button (US-109)

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiDialogButton.generated.h"

class UBorder;
class UCommonTextBlock;
class UHorizontalBox;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;

/**
 * UMordecaiDialogButton
 *
 * Concrete UCommonButtonBase used inside UMordecaiConfirmationDialog and
 * UMordecaiControllerDisconnectedScreen. Exposes an inspectable UCommonTextBlock
 * label (ButtonLabel) and optional leading UMordecaiKeycapWidget.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiDialogButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UMordecaiDialogButton(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void SetButtonText(const FText& InText);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	FText GetButtonText() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void SetPrimaryStyle(bool bInIsPrimary);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	bool IsPrimaryStyle() const { return bIsPrimaryStyle; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void SetActionId(FName InActionId) { ActionId = InActionId; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	FName GetActionId() const { return ActionId; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void SetLeadingBackKeycapVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UCommonTextBlock* GetLabelWidget() const { return ButtonLabel; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> ButtonLabel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKeycapWidget> LeadingKeycap;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisualState();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ButtonFrame;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FocusRingBorder;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ContentRow;

	FName ActionId;
	FText CachedLabelText;
	bool bIsPrimaryStyle = false;
	bool bShowLeadingBackKeycap = false;
	bool bHasKeyboardFocus = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
