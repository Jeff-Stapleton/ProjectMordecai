// Project Mordecai — Tin Tally Front-End Menu Tag Button (US-112)

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiMenuTagButton.generated.h"

class UBorder;
class UCanvasPanel;
class UCommonTextBlock;
class UHorizontalBox;
class UImage;
class UMordecaiDashedLineWidget;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;
class USizeBox;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMordecaiMenuTagFocusReceivedNative, UMordecaiMenuTagButton*);

/**
 * UMordecaiMenuTagButton
 *
 * Hanging enamel menu tag button for the Tin Tally title screen (TitleScreen/README.md).
 * Exposes BindWidgetOptional LabelText (UCommonTextBlock), ConfirmKey (UMordecaiKeycapWidget,
 * placed before LabelText and collapsed unless focused), and ThreadImage (top-edge cord segment).
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiMenuTagButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UMordecaiMenuTagButton(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetLabelText(const FText& InText);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	FText GetLabelText() const;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetActionId(FName InActionId) { ActionId = InActionId; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	FName GetActionId() const { return ActionId; }

	/** Mark this button unavailable (disabled, non-focusable, dashed lip styling, never fires). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetUnavailable(bool bInUnavailable);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsUnavailable() const { return bIsUnavailable; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetVisualFocusForPreview(bool bFocused);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool HasVisualFocus() const { return bHasVisualFocus; }

	UCommonTextBlock* GetLabelWidget() const { return LabelText; }
	UMordecaiKeycapWidget* GetConfirmKeyWidget() const { return ConfirmKey; }
	UImage* GetThreadWidget() const { return ThreadImage; }
	UBorder* GetButtonFrameWidget() const { return ButtonFrame; }
	UBorder* GetFocusRingWidget() const { return FocusRingBorder; }

	/** True when ConfirmKey sits before LabelText in the button's horizontal content row. */
	bool IsConfirmKeyBeforeLabel() const;

	FOnMordecaiMenuTagFocusReceivedNative OnFocusReceivedNative;

	virtual bool Initialize() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnPressed() override;
	virtual void NativeOnReleased() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> LabelText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKeycapWidget> ConfirmKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ThreadImage;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisualState();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> TagRootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PrintShadowBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FocusOuterInkBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FocusRingBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ButtonFrame;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PressedSunkLip;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDashedLineWidget> PerforationDivider;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> GrommetOuterRing;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> GrommetHole;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ContentRow;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> ConfirmKeySizeBox;

	UPROPERTY(Transient)
	TObjectPtr<UImage> LockGlyphImage;

	FName ActionId;
	FText CachedLabelText;
	bool bIsUnavailable = false;
	bool bHasVisualFocus = false;
	bool bIsHoveredVisual = false;
	bool bIsPressedVisual = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
