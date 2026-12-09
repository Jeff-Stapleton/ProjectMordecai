// Project Mordecai — Id-Payload Button (US-079, US-242)

#include "Mordecai/UI/MordecaiTabButton.h"

#include "Components/ButtonSlot.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiTabButton)

namespace MordecaiTabButtonInternal
{
	class SMordecaiTabButton : public SButton
	{
	public:
		DECLARE_DELEGATE_OneParam(FOnFocusCauseDelegate, EFocusCause);

		SLATE_BEGIN_ARGS(SMordecaiTabButton)
			: _ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
			, _ClickMethod(EButtonClickMethod::DownAndUp)
			, _TouchMethod(EButtonTouchMethod::DownAndUp)
			, _PressMethod(EButtonPressMethod::DownAndUp)
			, _IsFocusable(true)
			, _AllowDragDrop(false)
		{}
			SLATE_STYLE_ARGUMENT(FButtonStyle, ButtonStyle)
			SLATE_EVENT(FOnClicked, OnClicked)
			SLATE_EVENT(FSimpleDelegate, OnPressed)
			SLATE_EVENT(FSimpleDelegate, OnReleased)
			SLATE_EVENT(FSimpleDelegate, OnHovered)
			SLATE_EVENT(FSimpleDelegate, OnUnhovered)
			SLATE_EVENT(FSimpleDelegate, OnReceivedFocus)
			SLATE_EVENT(FSimpleDelegate, OnLostFocus)
			SLATE_EVENT(FOnDragDetected, OnSlateButtonDragDetected)
			SLATE_EVENT(FOnDragEnter, OnSlateButtonDragEnter)
			SLATE_EVENT(FOnDragLeave, OnSlateButtonDragLeave)
			SLATE_EVENT(FOnDragOver, OnSlateButtonDragOver)
			SLATE_EVENT(FOnDrop, OnSlateButtonDrop)
			SLATE_EVENT(FOnFocusCauseDelegate, OnFocusReceivedWithCause)
			SLATE_EVENT(FSimpleDelegate, OnMouseDownObserved)
			SLATE_ARGUMENT(EButtonClickMethod::Type, ClickMethod)
			SLATE_ARGUMENT(EButtonTouchMethod::Type, TouchMethod)
			SLATE_ARGUMENT(EButtonPressMethod::Type, PressMethod)
			SLATE_ARGUMENT(bool, IsFocusable)
			SLATE_ARGUMENT(bool, AllowDragDrop)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			OnFocusReceivedWithCause = InArgs._OnFocusReceivedWithCause;
			OnMouseDownObserved = InArgs._OnMouseDownObserved;

			SButton::FArguments BaseArgs;
			BaseArgs.ButtonStyle(InArgs._ButtonStyle)
				.OnClicked(InArgs._OnClicked)
				.OnPressed(InArgs._OnPressed)
				.OnReleased(InArgs._OnReleased)
				.OnHovered(InArgs._OnHovered)
				.OnUnhovered(InArgs._OnUnhovered)
				.OnReceivedFocus(InArgs._OnReceivedFocus)
				.OnLostFocus(InArgs._OnLostFocus)
				.OnSlateButtonDragDetected(InArgs._OnSlateButtonDragDetected)
				.OnSlateButtonDragEnter(InArgs._OnSlateButtonDragEnter)
				.OnSlateButtonDragLeave(InArgs._OnSlateButtonDragLeave)
				.OnSlateButtonDragOver(InArgs._OnSlateButtonDragOver)
				.OnSlateButtonDrop(InArgs._OnSlateButtonDrop)
				.ClickMethod(InArgs._ClickMethod)
				.TouchMethod(InArgs._TouchMethod)
				.PressMethod(InArgs._PressMethod)
				.IsFocusable(InArgs._IsFocusable)
				.AllowDragDrop(InArgs._AllowDragDrop);
			SButton::Construct(BaseArgs);
		}

		virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent) override
		{
			OnFocusReceivedWithCause.ExecuteIfBound(InFocusEvent.GetCause());
			return SButton::OnFocusReceived(MyGeometry, InFocusEvent);
		}

		virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			OnMouseDownObserved.ExecuteIfBound();
			return SButton::OnMouseButtonDown(MyGeometry, MouseEvent);
		}

		void SetVisualTopInset(float InVisualTopInset)
		{
			VisualTopInset = FMath::Max(0.f, InVisualTopInset);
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
			if (VisualTopInset > 0.f)
			{
				const FVector2f LocalSize = AllottedGeometry.GetLocalSize();
				const float Inset = FMath::Min(VisualTopInset, FMath::Max(0.f, LocalSize.Y - 1.f));
				const FGeometry VisualGeometry = AllottedGeometry.MakeChild(
					FVector2f(LocalSize.X, LocalSize.Y - Inset),
					FSlateLayoutTransform(FVector2f(0.f, Inset)));
				return SButton::OnPaint(Args, VisualGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
			}
			return SButton::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
		}

	private:
		FOnFocusCauseDelegate OnFocusReceivedWithCause;
		FSimpleDelegate OnMouseDownObserved;
		float VisualTopInset = 0.f;
	};
}

void UMordecaiTabButton::InitButton(FName InButtonId)
{
	ButtonId = InButtonId;
	InitIsFocusable(true);
	if (!bClickRelayBound)
	{
		OnClicked.AddDynamic(this, &UMordecaiTabButton::HandleClicked);
		bClickRelayBound = true;
	}
}

void UMordecaiTabButton::SetLeadingGlyph(
	UTexture2D* InTexture,
	const FLinearColor& InTint,
	const FVector2D& InSize,
	float InGap)
{
	LeadingGlyphTexture = InTexture;
	LeadingGlyphTint = InTint;
	LeadingGlyphSize = InSize;
	LeadingGlyphGap = InGap;

	LeadingGlyphBrush = FSlateBrush();
	if (LeadingGlyphTexture)
	{
		LeadingGlyphBrush.DrawAs = ESlateBrushDrawType::Image;
		LeadingGlyphBrush.SetResourceObject(LeadingGlyphTexture);
		LeadingGlyphBrush.ImageSize = LeadingGlyphSize;
		LeadingGlyphBrush.Tiling = ESlateBrushTileType::NoTile;
	}

	SyncSlateContentWithGlyph();
}

void UMordecaiTabButton::SetLeadingGlyphTint(const FLinearColor& InTint)
{
	LeadingGlyphTint = InTint;
	if (LeadingGlyphImage.IsValid())
	{
		LeadingGlyphImage->SetColorAndOpacity(LeadingGlyphTint);
	}
}

void UMordecaiTabButton::SetVisualTopInset(float InVisualTopInset)
{
	const float Clamped = FMath::Max(0.f, InVisualTopInset);
	if (FMath::IsNearlyEqual(VisualTopInset, Clamped, 0.01f))
	{
		return;
	}
	VisualTopInset = Clamped;
	if (MyButton.IsValid())
	{
		StaticCastSharedPtr<MordecaiTabButtonInternal::SMordecaiTabButton>(MyButton)->SetVisualTopInset(VisualTopInset);
		MyButton->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

TSharedRef<SWidget> UMordecaiTabButton::RebuildWidget()
{
PRAGMA_DISABLE_DEPRECATION_WARNINGS
	MyButton = SNew(MordecaiTabButtonInternal::SMordecaiTabButton)
		.OnClicked(BIND_UOBJECT_DELEGATE(FOnClicked, SlateHandleClicked))
		.OnPressed(BIND_UOBJECT_DELEGATE(FSimpleDelegate, SlateHandlePressed))
		.OnReleased(BIND_UOBJECT_DELEGATE(FSimpleDelegate, SlateHandleReleased))
		.OnHovered_UObject(this, &ThisClass::SlateHandleHovered)
		.OnUnhovered_UObject(this, &ThisClass::SlateHandleUnhovered)
		.OnReceivedFocus_UObject(this, &ThisClass::SlateHandleOnReceivedFocus)
		.OnLostFocus_UObject(this, &ThisClass::SlateHandleOnLostFocus)
		.OnSlateButtonDragDetected(BIND_UOBJECT_DELEGATE(FOnDragDetected, SlateHandleDragDetected))
		.OnSlateButtonDragEnter(BIND_UOBJECT_DELEGATE(FOnDragEnter, SlateHandleDragEnter))
		.OnSlateButtonDragLeave(BIND_UOBJECT_DELEGATE(FOnDragLeave, SlateHandleDragLeave))
		.OnSlateButtonDragOver(BIND_UOBJECT_DELEGATE(FOnDragOver, SlateHandleDragOver))
		.OnSlateButtonDrop(BIND_UOBJECT_DELEGATE(FOnDrop, SlateHandleDrop))
		.OnFocusReceivedWithCause_UObject(this, &ThisClass::HandleSlateFocusReceivedWithCause)
		.OnMouseDownObserved_UObject(this, &ThisClass::HandleSlateMouseButtonDown)
		.ButtonStyle(&WidgetStyle)
		.ClickMethod(ClickMethod)
		.TouchMethod(TouchMethod)
		.PressMethod(PressMethod)
		.IsFocusable(IsFocusable)
		.AllowDragDrop(bAllowDragDrop);
PRAGMA_ENABLE_DEPRECATION_WARNINGS

	StaticCastSharedPtr<MordecaiTabButtonInternal::SMordecaiTabButton>(MyButton)->SetVisualTopInset(VisualTopInset);
	SyncSlateContentWithGlyph();
	return MyButton.ToSharedRef();
}

void UMordecaiTabButton::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (LeadingGlyphImage.IsValid())
	{
		LeadingGlyphImage->SetImage(&LeadingGlyphBrush);
		LeadingGlyphImage->SetColorAndOpacity(LeadingGlyphTint);
	}
}

void UMordecaiTabButton::ReleaseSlateResources(bool bReleaseChildren)
{
	LeadingGlyphImage.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UMordecaiTabButton::OnSlotAdded(UPanelSlot* InSlot)
{
	Super::OnSlotAdded(InSlot);
	SyncSlateContentWithGlyph();
}

void UMordecaiTabButton::OnSlotRemoved(UPanelSlot* InSlot)
{
	LeadingGlyphImage.Reset();
	Super::OnSlotRemoved(InSlot);
}

void UMordecaiTabButton::HandleClicked()
{
	OnClickedWithId.Broadcast(ButtonId);
}

void UMordecaiTabButton::HandleSlateFocusReceivedWithCause(EFocusCause InCause)
{
	LastFocusCause = InCause;
	OnReceivedFocusWithCause.ExecuteIfBound(ButtonId, InCause);
}

void UMordecaiTabButton::HandleSlateMouseButtonDown()
{
	OnMouseDownWithId.ExecuteIfBound(ButtonId);
}

void UMordecaiTabButton::SyncSlateContentWithGlyph()
{
	if (!MyButton.IsValid())
	{
		return;
	}

	LeadingGlyphImage.Reset();
	if (GetChildrenCount() == 0)
	{
		if (LeadingGlyphTexture)
		{
			MyButton->SetContent(
				SNew(SBox)
				.WidthOverride(LeadingGlyphSize.X)
				.HeightOverride(LeadingGlyphSize.Y)
				[
					SAssignNew(LeadingGlyphImage, SImage)
					.Image(&LeadingGlyphBrush)
					.ColorAndOpacity(LeadingGlyphTint)
				]);
		}
		else
		{
			MyButton->SetContent(SNullWidget::NullWidget);
		}
		return;
	}

	UButtonSlot* ButtonSlot = Cast<UButtonSlot>(GetContentSlot());
	if (ButtonSlot)
	{
		ButtonSlot->BuildSlot(MyButton.ToSharedRef());
	}

	if (!LeadingGlyphTexture)
	{
		return;
	}

	UWidget* ChildWidget = GetChildAt(0);
	if (!ChildWidget)
	{
		return;
	}

	MyButton->SetContent(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.f, 0.f, LeadingGlyphGap, 0.f)
		[
			SNew(SBox)
			.WidthOverride(LeadingGlyphSize.X)
			.HeightOverride(LeadingGlyphSize.Y)
			[
				SAssignNew(LeadingGlyphImage, SImage)
				.Image(&LeadingGlyphBrush)
				.ColorAndOpacity(LeadingGlyphTint)
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			ChildWidget->TakeWidget()
		]);
}
