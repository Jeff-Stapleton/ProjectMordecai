// Project Mordecai — Same-Frame Tab Chrome Panel (US-250 / issue #251)

#pragma once

#include "CoreMinimal.h"
#include "Components/PanelWidget.h"

#include "MordecaiTabChromePanel.generated.h"

class SMordecaiTabChromePanel;
class UMordecaiTabButton;

/**
 * UMordecaiTabChromePanel
 *
 * Lightweight UMG/Slate panel hosting the pause shell's TabBar alongside its
 * SelectedTabJoinBridge and TabFocusRing overlays. Inside OnArrangeChildren,
 * it arranges TabBar first, reads the live current-frame FGeometry of the
 * active and focused UMordecaiTabButton children, and immediately arranges
 * SelectedTabJoinBridge and TabFocusRing in that same single Slate pass.
 *
 * This eliminates the one-frame layout lag caused by positioning canvas slots
 * from previous-frame GetCachedGeometry() values in NativeTick (issue #251).
 */
UCLASS()
class LYRAGAME_API UMordecaiTabChromePanel : public UPanelWidget
{
	GENERATED_BODY()

public:
	void SetChromeWidgets(UWidget* InTabBar, UWidget* InJoinBridge, UWidget* InFocusRing);

	/** Updates active/focused tab button targets and chrome metrics; returns true if anything changed. */
	bool SetChromeTargets(
		UMordecaiTabButton* InActiveButton,
		UMordecaiTabButton* InFocusButton,
		float InOutlineWidth,
		float InFocusRingOutset);

	// UWidget interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	// UPanelWidget interface
	virtual UClass* GetSlotClass() const override;
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void SyncSlateChildren();

	TSharedPtr<SMordecaiTabChromePanel> MyPanel;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> TabBarWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> JoinBridgeWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> FocusRingWidget;

	TWeakObjectPtr<UMordecaiTabButton> ActiveTabButton;
	TWeakObjectPtr<UMordecaiTabButton> FocusRingButton;
	float OutlineWidth = 3.f;
	float FocusRingOutset = 5.f;
	float CachedActiveVisualInset = 0.f;
	float CachedFocusVisualInset = 0.f;
};
