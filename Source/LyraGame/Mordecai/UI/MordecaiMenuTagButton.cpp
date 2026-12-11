// Project Mordecai — Tin Tally Front-End Menu Tag Button (US-112)

#include "Mordecai/UI/MordecaiMenuTagButton.h"

#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/MordecaiFrontEndPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiMenuTagButton)

namespace
{
	FSlateBrush MakeTagRoundedBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	UTexture2D* LoadLockGlyphTexture()
	{
		return LoadObject<UTexture2D>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_lock.T_UI_Glyph_lock"));
	}
}

UMordecaiMenuTagButton::UMordecaiMenuTagButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	Style = UMordecaiTransparentButtonStyle::StaticClass();
}

bool UMordecaiMenuTagButton::Initialize()
{
	const bool bInitializedNow = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	if (LabelText && !CachedLabelText.IsEmpty())
	{
		LabelText->SetText(CachedLabelText);
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	RefreshVisualState();
	return bInitializedNow;
}

void UMordecaiMenuTagButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	if (LabelText && !CachedLabelText.IsEmpty())
	{
		LabelText->SetText(CachedLabelText);
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	RefreshVisualState();
}

void UMordecaiMenuTagButton::NativeConstruct()
{
	Super::NativeConstruct();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
	RefreshVisualState();
}

void UMordecaiMenuTagButton::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiMenuTagButton::SetLabelText(const FText& InText)
{
	CachedLabelText = InText;
	if (LabelText)
	{
		LabelText->SetText(InText);
	}
}

FText UMordecaiMenuTagButton::GetLabelText() const
{
	return LabelText ? LabelText->GetText() : CachedLabelText;
}

void UMordecaiMenuTagButton::SetUnavailable(bool bInUnavailable)
{
	bIsUnavailable = bInUnavailable;
	SetIsEnabled(!bInUnavailable);
	SetIsFocusable(!bInUnavailable);
	if (bInUnavailable)
	{
		bHasVisualFocus = false;
		bIsHoveredVisual = false;
		bIsPressedVisual = false;
	}
	RefreshVisualState();
}

void UMordecaiMenuTagButton::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiMenuTagButton::SetVisualFocusForPreview(bool bFocused)
{
	bHasVisualFocus = bFocused && !bIsUnavailable;
	RefreshVisualState();
}

bool UMordecaiMenuTagButton::IsConfirmKeyBeforeLabel() const
{
	if (!ContentRow || !ConfirmKey || !LabelText)
	{
		return false;
	}
	const UWidget* KeyChild = ConfirmKeySizeBox
		? static_cast<const UWidget*>(ConfirmKeySizeBox.Get())
		: static_cast<const UWidget*>(ConfirmKey.Get());
	const int32 KeyIndex = ContentRow->GetChildIndex(KeyChild);
	const int32 LabelIndex = ContentRow->GetChildIndex(LabelText);
	return KeyIndex != INDEX_NONE && LabelIndex != INDEX_NONE && KeyIndex < LabelIndex;
}

void UMordecaiMenuTagButton::NativeOnHovered()
{
	Super::NativeOnHovered();
	if (!bIsUnavailable)
	{
		bIsHoveredVisual = true;
		RefreshVisualState();
	}
}

void UMordecaiMenuTagButton::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	bIsHoveredVisual = false;
	bIsPressedVisual = false;
	RefreshVisualState();
}

void UMordecaiMenuTagButton::NativeOnPressed()
{
	Super::NativeOnPressed();
	if (!bIsUnavailable)
	{
		bIsPressedVisual = true;
		RefreshVisualState();
	}
}

void UMordecaiMenuTagButton::NativeOnReleased()
{
	Super::NativeOnReleased();
	bIsPressedVisual = false;
	RefreshVisualState();
}

void UMordecaiMenuTagButton::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	if (!bIsUnavailable)
	{
		bHasVisualFocus = true;
		RefreshVisualState();
		OnFocusReceivedNative.Broadcast(this);
	}
}

void UMordecaiMenuTagButton::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bHasVisualFocus = false;
	bIsPressedVisual = false;
	RefreshVisualState();
}

void UMordecaiMenuTagButton::BuildDefaultLayout()
{
	if (!WidgetTree)
	{
		return;
	}

	USizeBox* RootSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MenuTagSizeBox"));
	RootSize->SetWidthOverride(360.f);
	RootSize->SetHeightOverride(64.f);
	WidgetTree->RootWidget = RootSize;

	TagRootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TagRootCanvas"));
	RootSize->AddChild(TagRootCanvas);

	// Menu print shadow (4px default, 6px hover, 1px pressed, hidden when unavailable)
	PrintShadowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PrintShadowBorder"));
	if (UCanvasPanelSlot* ShadowSlot = TagRootCanvas->AddChildToCanvas(PrintShadowBorder))
	{
		ShadowSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		ShadowSlot->SetOffsets(FMargin(0.f));
		ShadowSlot->SetZOrder(0);
	}

	// Tag body frame (360x64)
	ButtonFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ButtonFrame"));
	ButtonFrame->SetPadding(FMargin(0.f));
	if (UCanvasPanelSlot* FrameSlot = TagRootCanvas->AddChildToCanvas(ButtonFrame))
	{
		FrameSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FrameSlot->SetOffsets(FMargin(0.f));
		FrameSlot->SetZOrder(1);
	}

	// Core focus outer ink keyline + bright focus ring right outside outline (F1)
	FocusOuterInkBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FocusOuterInkBorder"));
	FocusOuterInkBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* OuterInkSlot = TagRootCanvas->AddChildToCanvas(FocusOuterInkBorder))
	{
		OuterInkSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		OuterInkSlot->SetOffsets(FMargin(-8.f));
		OuterInkSlot->SetZOrder(4);
	}

	FocusRingBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FocusRingBorder"));
	FocusRingBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* FocusSlot = TagRootCanvas->AddChildToCanvas(FocusRingBorder))
	{
		FocusSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FocusSlot->SetOffsets(FMargin(-5.f));
		FocusSlot->SetZOrder(5);
	}

	UCanvasPanel* FaceCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FaceCanvas"));
	ButtonFrame->AddChild(FaceCanvas);

	// 5px pressed top sunk lip (keeps Pressed distinct from Focused in High Contrast)
	PressedSunkLip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PressedSunkLip"));
	PressedSunkLip->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* LipSlot = FaceCanvas->AddChildToCanvas(PressedSunkLip))
	{
		LipSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		LipSlot->SetOffsets(FMargin(3.f, 3.f, 3.f, 5.f));
	}

	// Eyelet grommet at centre (22, 32)
	GrommetOuterRing = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GrommetOuterRing"));
	GrommetOuterRing->SetPadding(FMargin(3.f));
	if (UCanvasPanelSlot* GrommetSlot = FaceCanvas->AddChildToCanvas(GrommetOuterRing))
	{
		GrommetSlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
		GrommetSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		GrommetSlot->SetPosition(FVector2D(22.f, 0.f));
		GrommetSlot->SetSize(FVector2D(18.f, 18.f));
	}

	GrommetHole = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GrommetHole"));
	GrommetOuterRing->AddChild(GrommetHole);

	// Thread segment from top edge to eyelet (swings with the tag)
	ThreadImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ThreadImage"));
	if (UCanvasPanelSlot* ThreadSlot = FaceCanvas->AddChildToCanvas(ThreadImage))
	{
		ThreadSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		ThreadSlot->SetPosition(FVector2D(19.f, 0.f));
		ThreadSlot->SetSize(FVector2D(6.f, 26.f));
	}

	// Dashed perforation divider at x = 44 (6px dash / 5px gap per TitleScreen/README.md, V4)
	PerforationDivider = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
		UMordecaiDashedLineWidget::StaticClass(), TEXT("PerforationDivider"));
	PerforationDivider->ConfigureDash(EMordecaiDashShape::VerticalLine, CurrentThemeColors.InkMuted, 2.f, 6.f, 5.f);
	if (UCanvasPanelSlot* PerfSlot = FaceCanvas->AddChildToCanvas(PerforationDivider))
	{
		PerfSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
		PerfSlot->SetOffsets(FMargin(44.f, 10.f, 2.f, 10.f));
	}

	// Content row from x = 60: ConfirmKey BEFORE LabelText, optional LockGlyph on unavailable tags
	ContentRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ContentRow"));
	if (UCanvasPanelSlot* RowSlot = FaceCanvas->AddChildToCanvas(ContentRow))
	{
		RowSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		RowSlot->SetOffsets(FMargin(60.f, 0.f, 16.f, 0.f));
	}

	ConfirmKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
		UMordecaiKeycapWidget::StaticClass(), TEXT("ConfirmKey"));
	ConfirmKey->SetUseCenteredFrontEndPadding(true);
	ConfirmKey->SetKeyBindings(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
	ConfirmKey->SetVisibility(ESlateVisibility::Collapsed);
	ConfirmKeySizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ConfirmKeySizeBox"));
	ConfirmKeySizeBox->SetMinDesiredWidth(32.f);
	ConfirmKeySizeBox->SetHeightOverride(32.f);
	ConfirmKeySizeBox->SetVisibility(ESlateVisibility::Collapsed);
	ConfirmKeySizeBox->AddChild(ConfirmKey);
	if (UHorizontalBoxSlot* KeySlot = ContentRow->AddChildToHorizontalBox(ConfirmKeySizeBox))
	{
		KeySlot->SetVerticalAlignment(VAlign_Center);
		KeySlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	LabelText = WidgetTree->ConstructWidget<UCommonTextBlock>(
		UCommonTextBlock::StaticClass(), TEXT("LabelText"));
	MordecaiUITypography::Apply(LabelText, TEXT("tally_heading"));
	LabelText->SetTextTransformPolicy(ETextTransformPolicy::None);
	if (!CachedLabelText.IsEmpty())
	{
		LabelText->SetText(CachedLabelText);
	}
	if (UHorizontalBoxSlot* LabelSlot = ContentRow->AddChildToHorizontalBox(LabelText))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	LockGlyphImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LockGlyphImage"));
	LockGlyphImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UTexture2D* LockTex = LoadLockGlyphTexture())
	{
		FSlateBrush LockBrush;
		LockBrush.SetResourceObject(LockTex);
		LockBrush.ImageSize = FVector2D(22.f, 22.f);
		LockGlyphImage->SetBrush(LockBrush);
	}
	if (UHorizontalBoxSlot* LockSlot = ContentRow->AddChildToHorizontalBox(LockGlyphImage))
	{
		LockSlot->SetVerticalAlignment(VAlign_Center);
		LockSlot->SetHorizontalAlignment(HAlign_Right);
		LockSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	}

	// Pivot around the eyelet for focused tilt
	SetRenderTransformPivot(FVector2D(22.f / 360.f, 0.5f));
}

void UMordecaiMenuTagButton::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (ConfirmKey)
	{
		ConfirmKey->ApplyExplicitTheme(Theme, Colors);
	}
	RefreshVisualState();
}

void UMordecaiMenuTagButton::RefreshVisualState()
{
	const float OutlineWidth = CurrentTheme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
	const FLinearColor FillColor = bIsUnavailable
		? CurrentThemeColors.Plate
		: (bIsPressedVisual ? CurrentThemeColors.EnamelShade : CurrentThemeColors.Enamel);
	const FLinearColor BorderColor = bIsUnavailable ? CurrentThemeColors.Lip : CurrentThemeColors.Ink;

	if (ButtonFrame)
	{
		ButtonFrame->SetBrush(MakeTagRoundedBrush(FillColor, 10.f, BorderColor, bIsUnavailable ? 2.f : OutlineWidth));
	}

	if (PrintShadowBorder)
	{
		if (bIsUnavailable)
		{
			PrintShadowBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			PrintShadowBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			PrintShadowBorder->SetBrush(MakeTagRoundedBrush(CurrentThemeColors.Ink, 10.f, FLinearColor::Transparent, 0.f));
			const float PrintY = bIsPressedVisual ? 1.f : (bIsHoveredVisual ? 6.f : 4.f);
			PrintShadowBorder->SetRenderTranslation(FVector2D(0.f, PrintY));
		}
	}

	const bool bShowFocus = bHasVisualFocus && !bIsUnavailable;
	if (FocusOuterInkBorder)
	{
		FocusOuterInkBorder->SetVisibility(bShowFocus ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		FocusOuterInkBorder->SetBrush(MakeTagRoundedBrush(
			FLinearColor::Transparent,
			16.f,
			CurrentThemeColors.Ink,
			2.f));
	}
	if (FocusRingBorder)
	{
		FocusRingBorder->SetVisibility(bShowFocus ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		FocusRingBorder->SetBrush(MakeTagRoundedBrush(
			FLinearColor::Transparent,
			14.f,
			CurrentThemeColors.Focus,
			CurrentTheme == EMordecaiUITheme::HighContrast ? 4.f : 3.f));
	}

	if (PressedSunkLip)
	{
		PressedSunkLip->SetVisibility(bIsPressedVisual && !bIsUnavailable
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
		FLinearColor LipColor = CurrentThemeColors.Ink;
		LipColor.A = 0.24f;
		PressedSunkLip->SetBrushColor(LipColor);
	}

	if (GrommetOuterRing)
	{
		GrommetOuterRing->SetBrush(MakeTagRoundedBrush(
			bIsUnavailable ? CurrentThemeColors.Lip : CurrentThemeColors.Rim,
			9.f,
			CurrentThemeColors.Ink,
			2.f));
	}
	if (GrommetHole)
	{
		GrommetHole->SetBrush(MakeTagRoundedBrush(CurrentThemeColors.Well, 6.f, FLinearColor::Transparent, 0.f));
	}
	if (ThreadImage)
	{
		ThreadImage->SetBrush(MakeTagRoundedBrush(CurrentThemeColors.Rim, 1.f, CurrentThemeColors.Ink, 1.f));
	}
	if (PerforationDivider)
	{
		PerforationDivider->SetDashColor(bIsUnavailable ? CurrentThemeColors.Lip : CurrentThemeColors.InkMuted);
	}
	if (LabelText)
	{
		LabelText->SetColorAndOpacity(FSlateColor(bIsUnavailable ? CurrentThemeColors.TextDisabled : CurrentThemeColors.Ink));
	}
	if (ConfirmKey)
	{
		const bool bShowConfirmKey = bHasVisualFocus && !bIsUnavailable;
		const ESlateVisibility ConfirmVis = bShowConfirmKey
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed;
		ConfirmKey->SetVisibility(ConfirmVis);
		if (ConfirmKeySizeBox)
		{
			ConfirmKeySizeBox->SetVisibility(ConfirmVis);
		}
	}
	if (LockGlyphImage)
	{
		LockGlyphImage->SetVisibility(bIsUnavailable ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		LockGlyphImage->SetColorAndOpacity(CurrentThemeColors.TextDisabled);
	}

	// Focused rotates 3 deg about eyelet; hover lifts 2px; pressed sinks 3px
	const float TranslateY = bIsUnavailable ? 0.f : (bIsPressedVisual ? 3.f : (bIsHoveredVisual ? -2.f : 0.f));
	const float Angle = (bHasVisualFocus && !bIsUnavailable) ? 3.f : 0.f;
	SetRenderTranslation(FVector2D(0.f, TranslateY));
	SetRenderTransformAngle(Angle);
}
