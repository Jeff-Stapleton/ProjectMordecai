// Project Mordecai — Id-Payload Button (US-079, US-242)

#pragma once

#include "Components/Button.h"
#include "Input/Events.h"
#include "Styling/SlateBrush.h"

#include "MordecaiTabButton.generated.h"

class SImage;
class UTexture2D;

/** OnClicked with the button's id attached — solves UButton's payload-less click. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMordecaiTabButtonClicked,
	FName, ButtonId);

/** Native focus delegate carrying the Slate EFocusCause so callers can honor :focus-visible. */
DECLARE_DELEGATE_TwoParams(FOnMordecaiTabButtonFocusWithCause, FName, EFocusCause);

/** Native mouse-down delegate carrying the button id so callers can dismiss keyboard focus rings on pointer click. */
DECLARE_DELEGATE_OneParam(FOnMordecaiTabButtonMouseDown, FName);

/**
 * UMordecaiTabButton
 *
 * UButton carrying an FName id, re-broadcast on click via OnClickedWithId.
 * Also supports an optional Slate-level leading glyph icon (keeping any UMG
 * UTextBlock child as the sole direct UMG child so bridge FirstTextChild
 * queries stay intact) and focus-cause / mouse-down hooks for :focus-visible.
 */
UCLASS()
class LYRAGAME_API UMordecaiTabButton : public UButton
{
	GENERATED_BODY()

public:
	/** Assign the id and hook the click relay. Call once after ConstructWidget. */
	void InitButton(FName InButtonId);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|UI")
	FName GetButtonId() const { return ButtonId; }

	/** Set an optional leading glyph texture rendered inside the Slate button beside its UMG child. */
	void SetLeadingGlyph(
		UTexture2D* InTexture,
		const FLinearColor& InTint = FLinearColor::White,
		const FVector2D& InSize = FVector2D(24.f, 24.f),
		float InGap = 8.f);

	/** Update the tint of the leading glyph without rebuilding the Slate content wrapper. */
	void SetLeadingGlyphTint(const FLinearColor& InTint);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|UI")
	UTexture2D* GetLeadingGlyphTexture() const { return LeadingGlyphTexture; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|UI")
	FLinearColor GetLeadingGlyphTint() const { return LeadingGlyphTint; }

	EFocusCause GetLastFocusCause() const { return LastFocusCause; }

	/**
	 * Visual-only top inset applied during Slate paint (press sink) without shrinking the slot's
	 * layout geometry or hit-test rect (S1: hover-press at top edge must not drop the click).
	 */
	void SetVisualTopInset(float InVisualTopInset);
	float GetVisualTopInset() const { return VisualTopInset; }

	UPROPERTY(BlueprintAssignable, Category = "Mordecai|UI")
	FOnMordecaiTabButtonClicked OnClickedWithId;

	FOnMordecaiTabButtonFocusWithCause OnReceivedFocusWithCause;
	FOnMordecaiTabButtonMouseDown OnMouseDownWithId;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;

private:
	UFUNCTION()
	void HandleClicked();

	void HandleSlateFocusReceivedWithCause(EFocusCause InCause);
	void HandleSlateMouseButtonDown();
	void SyncSlateContentWithGlyph();

	UPROPERTY()
	FName ButtonId;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Mordecai|UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> LeadingGlyphTexture;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Mordecai|UI", meta = (AllowPrivateAccess = "true"))
	FLinearColor LeadingGlyphTint = FLinearColor::White;

	FVector2D LeadingGlyphSize = FVector2D(24.f, 24.f);
	float LeadingGlyphGap = 8.f;
	FSlateBrush LeadingGlyphBrush;
	TSharedPtr<SImage> LeadingGlyphImage;

	EFocusCause LastFocusCause = EFocusCause::OtherWidgetLostFocus;
	float VisualTopInset = 0.f;
	bool bClickRelayBound = false;
};
