// Project Mordecai — Same-Frame Tab Chrome Panel (US-250 / issue #251)

#include "Mordecai/UI/MordecaiTabChromePanel.h"

#include "Components/PanelSlot.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Children.h"
#include "Mordecai/UI/MordecaiTabButton.h"
#include "Widgets/SPanel.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiTabChromePanel)

class SMordecaiTabChromePanel : public SPanel
{
public:
	class FSlot : public TSlotBase<FSlot>
	{
	public:
		FSlot() : TSlotBase<FSlot>() {}

		SLATE_SLOT_BEGIN_ARGS(FSlot, TSlotBase<FSlot>)
		SLATE_SLOT_END_ARGS()
		using TSlotBase<FSlot>::Construct;
	};

	SLATE_BEGIN_ARGS(SMordecaiTabChromePanel) {}
	SLATE_END_ARGS()

	SMordecaiTabChromePanel()
		: Children(this)
	{
	}

	void Construct(const FArguments& InArgs)
	{
		(void)InArgs;
		SetCanTick(false);
	}

	void SetChromeWidgets(
		const TSharedPtr<SWidget>& InTabBar,
		const TSharedPtr<SWidget>& InJoinBridge,
		const TSharedPtr<SWidget>& InFocusRing)
	{
		TabBarWidget = InTabBar;
		JoinBridgeWidget = InJoinBridge;
		FocusRingWidget = InFocusRing;

		Children.Empty();
		auto AddIfValid = [this](const TSharedPtr<SWidget>& Widget)
		{
			if (Widget.IsValid())
			{
				TPanelChildren<FSlot>::FScopedWidgetSlotArguments SlotArgs(
					MakeUnique<FSlot>(), Children, INDEX_NONE);
				SlotArgs[Widget.ToSharedRef()];
			}
		};
		AddIfValid(InTabBar);
		AddIfValid(InJoinBridge);
		AddIfValid(InFocusRing);
		Invalidate(EInvalidateWidgetReason::Layout);
	}

	void SetChromeTargets(
		UMordecaiTabButton* InActiveButton,
		UMordecaiTabButton* InFocusButton,
		float InOutlineWidth,
		float InFocusRingOutset)
	{
		ActiveTabButton = InActiveButton;
		FocusRingButton = InFocusButton;
		OutlineWidth = InOutlineWidth;
		FocusRingOutset = InFocusRingOutset;
		Invalidate(EInvalidateWidgetReason::Layout);
	}

	virtual FChildren* GetChildren() override
	{
		return &Children;
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		(void)LayoutScaleMultiplier;
		if (const TSharedPtr<SWidget> TabBar = TabBarWidget.Pin())
		{
			if (TabBar->GetVisibility() != EVisibility::Collapsed)
			{
				return TabBar->GetDesiredSize();
			}
		}
		return FVector2D::ZeroVector;
	}

	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override
	{
		const TSharedPtr<SWidget> TabBar = TabBarWidget.Pin();
		if (!TabBar.IsValid())
		{
			return;
		}

		const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
		if (LocalSize.X <= 1.f || LocalSize.Y <= 1.f)
		{
			return;
		}

		// Arrange TabBar horizontally centered and vertically filled, matching UOverlaySlot(HAlign_Center, VAlign_Fill).
		const EVisibility TabBarVis = TabBar->GetVisibility();
		const float DesiredW = FMath::Min(TabBar->GetDesiredSize().X, LocalSize.X);
		const float OffsetX = 0.5f * (LocalSize.X - DesiredW);
		const FGeometry TabBarGeo = AllottedGeometry.MakeChild(
			FVector2D(DesiredW, LocalSize.Y),
			FSlateLayoutTransform(FVector2D(OffsetX, 0.f)));
		if (ArrangedChildren.Accepts(TabBarVis))
		{
			ArrangedChildren.AddWidget(TabBarVis, FArrangedWidget(TabBar.ToSharedRef(), TabBarGeo));
		}

		// Arrange TabBar's children right now to read each button's exact current-frame FGeometry.
		FArrangedChildren TabBarChildren(EVisibility::Visible);
		TabBar->ArrangeChildren(TabBarGeo, TabBarChildren);

		auto ComputeButtonLocalRect = [&AllottedGeometry, &TabBarChildren](
			const UMordecaiTabButton* Button,
			FVector2D& OutTL,
			FVector2D& OutSize) -> bool
		{
			if (!Button)
			{
				return false;
			}
			const TSharedPtr<SWidget> BtnSlate = Button->GetCachedWidget();
			if (!BtnSlate.IsValid())
			{
				return false;
			}
			for (int32 Index = 0; Index < TabBarChildren.Num(); ++Index)
			{
				const FArrangedWidget& Arranged = TabBarChildren[Index];
				if (Arranged.Widget == BtnSlate)
				{
					const FGeometry& BtnGeo = Arranged.Geometry;
					if (BtnGeo.GetLocalSize().X <= 1.f || BtnGeo.GetLocalSize().Y <= 1.f)
					{
						return false;
					}
					const FVector2D RawTL = AllottedGeometry.AbsoluteToLocal(BtnGeo.LocalToAbsolute(FVector2D::ZeroVector));
					const FVector2D RawBR = AllottedGeometry.AbsoluteToLocal(BtnGeo.LocalToAbsolute(BtnGeo.GetLocalSize()));
					const float VisualInset = FMath::Max(0.f, Button->GetVisualTopInset());
					const float Height = FMath::Max(0.f, RawBR.Y - RawTL.Y);
					const float ClampedInset = FMath::Min(VisualInset, FMath::Max(0.f, Height - 1.f));
					OutTL = FVector2D(RawTL.X, RawTL.Y + ClampedInset);
					OutSize = FVector2D(FMath::Max(0.f, RawBR.X - RawTL.X), FMath::Max(0.f, Height - ClampedInset));
					return OutSize.X > 1.f && OutSize.Y > 1.f;
				}
			}
			return false;
		};

		// Selected tab enamel join bridge: erases both the button's bottom outline and the plate's top outline.
		if (const TSharedPtr<SWidget> JoinBridge = JoinBridgeWidget.Pin())
		{
			const EVisibility BridgeVis = JoinBridge->GetVisibility();
			if (ArrangedChildren.Accepts(BridgeVis))
			{
				FVector2D ActiveTL = FVector2D::ZeroVector;
				FVector2D ActiveSize = FVector2D::ZeroVector;
				if (ComputeButtonLocalRect(ActiveTabButton.Get(), ActiveTL, ActiveSize))
				{
					const FVector2D BridgePos(
						ActiveTL.X + OutlineWidth,
						ActiveTL.Y + ActiveSize.Y - OutlineWidth - 1.f);
					const FVector2D BridgeSize(
						FMath::Max(0.f, ActiveSize.X - 2.f * OutlineWidth),
						2.f * OutlineWidth + 1.f);
					if (BridgeSize.X > 1.f)
					{
						ArrangedChildren.AddWidget(
							BridgeVis,
							AllottedGeometry.MakeChild(JoinBridge.ToSharedRef(), BridgePos, BridgeSize));
					}
				}
			}
		}

		// Open-bottom focus ring (.tt-focus--own): wraps the focused tab by FocusRingOutset on L/T/R and flush at bottom.
		if (const TSharedPtr<SWidget> FocusRing = FocusRingWidget.Pin())
		{
			const EVisibility RingVis = FocusRing->GetVisibility();
			if (ArrangedChildren.Accepts(RingVis))
			{
				FVector2D FocusTL = FVector2D::ZeroVector;
				FVector2D FocusSize = FVector2D::ZeroVector;
				if (ComputeButtonLocalRect(FocusRingButton.Get(), FocusTL, FocusSize))
				{
					const FVector2D RingPos(
						FocusTL.X - FocusRingOutset,
						FocusTL.Y - FocusRingOutset);
					const FVector2D RingSize(
						FocusSize.X + 2.f * FocusRingOutset,
						FocusSize.Y + FocusRingOutset);
					ArrangedChildren.AddWidget(
						RingVis,
						AllottedGeometry.MakeChild(FocusRing.ToSharedRef(), RingPos, RingSize));
				}
			}
		}
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		FArrangedChildren ArrangedChildren(EVisibility::Visible);
		ArrangeChildren(AllottedGeometry, ArrangedChildren);

		int32 MaxLayerId = LayerId;
		const bool bForwardedEnabled = ShouldBeEnabled(bParentEnabled);
		const FPaintArgs NewArgs = Args.WithNewParent(this);

		for (int32 ChildIndex = 0; ChildIndex < ArrangedChildren.Num(); ++ChildIndex)
		{
			const FArrangedWidget& CurWidget = ArrangedChildren[ChildIndex];
			if (!IsChildWidgetCulled(MyCullingRect, CurWidget))
			{
				// Paint JoinBridge and FocusRing strictly above TabBar so they overlay the tab outlines.
				const int32 ChildBaseLayer = (ChildIndex == 0) ? LayerId : (MaxLayerId + 1);
				const int32 CurWidgetsMaxLayerId = CurWidget.Widget->Paint(
					NewArgs,
					CurWidget.Geometry,
					MyCullingRect,
					OutDrawElements,
					ChildBaseLayer,
					InWidgetStyle,
					bForwardedEnabled);
				MaxLayerId = FMath::Max(MaxLayerId, CurWidgetsMaxLayerId);
			}
		}
		return MaxLayerId;
	}

private:
	TPanelChildren<FSlot> Children;
	TWeakPtr<SWidget> TabBarWidget;
	TWeakPtr<SWidget> JoinBridgeWidget;
	TWeakPtr<SWidget> FocusRingWidget;
	TWeakObjectPtr<UMordecaiTabButton> ActiveTabButton;
	TWeakObjectPtr<UMordecaiTabButton> FocusRingButton;
	float OutlineWidth = 3.f;
	float FocusRingOutset = 5.f;
};

void UMordecaiTabChromePanel::SetChromeWidgets(UWidget* InTabBar, UWidget* InJoinBridge, UWidget* InFocusRing)
{
	TabBarWidget = InTabBar;
	JoinBridgeWidget = InJoinBridge;
	FocusRingWidget = InFocusRing;
	SyncSlateChildren();
}

bool UMordecaiTabChromePanel::SetChromeTargets(
	UMordecaiTabButton* InActiveButton,
	UMordecaiTabButton* InFocusButton,
	float InOutlineWidth,
	float InFocusRingOutset)
{
	const float ActiveInset = InActiveButton ? FMath::Max(0.f, InActiveButton->GetVisualTopInset()) : 0.f;
	const float FocusInset = InFocusButton ? FMath::Max(0.f, InFocusButton->GetVisualTopInset()) : 0.f;

	const bool bChanged =
		ActiveTabButton.Get() != InActiveButton
		|| FocusRingButton.Get() != InFocusButton
		|| !FMath::IsNearlyEqual(OutlineWidth, InOutlineWidth, 0.01f)
		|| !FMath::IsNearlyEqual(FocusRingOutset, InFocusRingOutset, 0.01f)
		|| !FMath::IsNearlyEqual(CachedActiveVisualInset, ActiveInset, 0.01f)
		|| !FMath::IsNearlyEqual(CachedFocusVisualInset, FocusInset, 0.01f);

	ActiveTabButton = InActiveButton;
	FocusRingButton = InFocusButton;
	OutlineWidth = InOutlineWidth;
	FocusRingOutset = InFocusRingOutset;
	CachedActiveVisualInset = ActiveInset;
	CachedFocusVisualInset = FocusInset;

	if (MyPanel.IsValid() && bChanged)
	{
		MyPanel->SetChromeTargets(InActiveButton, InFocusButton, InOutlineWidth, InFocusRingOutset);
	}
	return bChanged;
}

UClass* UMordecaiTabChromePanel::GetSlotClass() const
{
	return UPanelSlot::StaticClass();
}

void UMordecaiTabChromePanel::OnSlotAdded(UPanelSlot* InSlot)
{
	Super::OnSlotAdded(InSlot);
	SyncSlateChildren();
}

void UMordecaiTabChromePanel::OnSlotRemoved(UPanelSlot* InSlot)
{
	Super::OnSlotRemoved(InSlot);
	SyncSlateChildren();
}

TSharedRef<SWidget> UMordecaiTabChromePanel::RebuildWidget()
{
	MyPanel = SNew(SMordecaiTabChromePanel);
	SyncSlateChildren();
	MyPanel->SetChromeTargets(ActiveTabButton.Get(), FocusRingButton.Get(), OutlineWidth, FocusRingOutset);
	return MyPanel.ToSharedRef();
}

void UMordecaiTabChromePanel::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (MyPanel.IsValid())
	{
		MyPanel->SetChromeTargets(ActiveTabButton.Get(), FocusRingButton.Get(), OutlineWidth, FocusRingOutset);
	}
}

void UMordecaiTabChromePanel::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyPanel.Reset();
}

void UMordecaiTabChromePanel::SyncSlateChildren()
{
	if (!MyPanel.IsValid())
	{
		return;
	}
	const TSharedPtr<SWidget> TabBarSlate = TabBarWidget ? TabBarWidget->TakeWidget().ToSharedPtr() : nullptr;
	const TSharedPtr<SWidget> BridgeSlate = JoinBridgeWidget ? JoinBridgeWidget->TakeWidget().ToSharedPtr() : nullptr;
	const TSharedPtr<SWidget> RingSlate = FocusRingWidget ? FocusRingWidget->TakeWidget().ToSharedPtr() : nullptr;
	MyPanel->SetChromeWidgets(TabBarSlate, BridgeSlate, RingSlate);
}
