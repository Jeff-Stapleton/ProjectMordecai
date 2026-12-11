// Project Mordecai — Tin Tally Expedition Card (US-112)

#include "Mordecai/UI/MordecaiExpeditionCard.h"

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
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/MordecaiFrontEndPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiExpeditionCard)

#define LOCTEXT_NAMESPACE "MordecaiExpeditionCard"

namespace
{
	FSlateBrush MakeCardRoundedBrushRadii(
		const FLinearColor& Fill,
		const FVector4& CornerRadii,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = CornerRadii;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	FSlateBrush MakeCardRoundedBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		return MakeCardRoundedBrushRadii(Fill, FVector4(Radius, Radius, Radius, Radius), Outline, OutlineWidth);
	}
}

UMordecaiExpeditionCard::UMordecaiExpeditionCard(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	Style = UMordecaiTransparentButtonStyle::StaticClass();
}

bool UMordecaiExpeditionCard::Initialize()
{
	const bool bInitializedNow = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	if (!bClickWired)
	{
		bClickWired = true;
		OnClicked().AddUObject(this, &UMordecaiExpeditionCard::ActivateCard);
	}
	RebuildCardContent();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	return bInitializedNow;
}

void UMordecaiExpeditionCard::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	if (!bClickWired)
	{
		bClickWired = true;
		OnClicked().AddUObject(this, &UMordecaiExpeditionCard::ActivateCard);
	}
	RebuildCardContent();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiExpeditionCard::NativeConstruct()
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
	RebuildCardContent();
	RefreshVisualState();
}

void UMordecaiExpeditionCard::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiExpeditionCard::SetExpeditionDescriptor(const FMordecaiExpeditionDescriptor& InDescriptor)
{
	Descriptor = InDescriptor;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	RebuildCardContent();
	RefreshVisualState();
}

void UMordecaiExpeditionCard::SetCompactDevCard(bool bInCompactDevCard)
{
	if (bCompactDevCard != bInCompactDevCard)
	{
		bCompactDevCard = bInCompactDevCard;
		if (WidgetTree)
		{
			WidgetTree->RootWidget = nullptr;
			BuildDefaultLayout();
			RebuildCardContent();
			RefreshVisualState();
		}
	}
}

void UMordecaiExpeditionCard::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiExpeditionCard::SetVisualFocusForPreview(bool bFocused)
{
	bHasVisualFocus = bFocused;
	RefreshVisualState();
}

FText UMordecaiExpeditionCard::GetTileTitleText() const
{
	return TileTitleText ? TileTitleText->GetText() : Descriptor.TileTitle;
}

FText UMordecaiExpeditionCard::GetTileSubTitleText() const
{
	return TileSubTitleText ? TileSubTitleText->GetText() : Descriptor.TileSubTitle;
}

FText UMordecaiExpeditionCard::GetTileDescriptionText() const
{
	return TileDescriptionText ? TileDescriptionText->GetText() : Descriptor.TileDescription;
}

FText UMordecaiExpeditionCard::GetKickerText() const
{
	return KickerText ? KickerText->GetText() : LOCTEXT("ExpeditionKicker", "EXPEDITION");
}

void UMordecaiExpeditionCard::ActivateCard()
{
	OnExpeditionCardClicked.Broadcast(Descriptor);
}

void UMordecaiExpeditionCard::NativeOnClicked()
{
	Super::NativeOnClicked();
	// OnClicked() delegate invokes ActivateCard() once for both real Slate clicks and programmatic OnClicked broadcasts (F3).
}

void UMordecaiExpeditionCard::NativeOnHovered()
{
	Super::NativeOnHovered();
	bIsHoveredVisual = true;
	RefreshVisualState();
}

void UMordecaiExpeditionCard::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	bIsHoveredVisual = false;
	bIsPressedVisual = false;
	RefreshVisualState();
}

void UMordecaiExpeditionCard::NativeOnPressed()
{
	Super::NativeOnPressed();
	bIsPressedVisual = true;
	RefreshVisualState();
}

void UMordecaiExpeditionCard::NativeOnReleased()
{
	Super::NativeOnReleased();
	bIsPressedVisual = false;
	RefreshVisualState();
}

void UMordecaiExpeditionCard::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bHasVisualFocus = true;
	RefreshVisualState();
}

void UMordecaiExpeditionCard::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bHasVisualFocus = false;
	bIsPressedVisual = false;
	RefreshVisualState();
}

void UMordecaiExpeditionCard::BuildDefaultLayout()
{
	if (!WidgetTree)
	{
		return;
	}

	const float CardWidth = bCompactDevCard ? 560.f : 600.f;
	const float CardHeight = bCompactDevCard ? 272.f : 604.f;

	USizeBox* RootSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardSizeBox"));
	RootSize->SetWidthOverride(CardWidth);
	RootSize->SetHeightOverride(CardHeight);
	WidgetTree->RootWidget = RootSize;

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CardRootCanvas"));
	RootSize->AddChild(RootCanvas);

	PrintShadowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PrintShadowBorder"));
	if (UCanvasPanelSlot* ShadowSlot = RootCanvas->AddChildToCanvas(PrintShadowBorder))
	{
		ShadowSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		ShadowSlot->SetOffsets(FMargin(0.f));
		ShadowSlot->SetZOrder(0);
	}

	CardFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CardFrame"));
	CardFrame->SetPadding(FMargin(3.f));
	if (UCanvasPanelSlot* FrameSlot = RootCanvas->AddChildToCanvas(CardFrame))
	{
		FrameSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FrameSlot->SetOffsets(FMargin(0.f));
		FrameSlot->SetZOrder(1);
	}

	FocusOuterInkBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FocusOuterInkBorder"));
	FocusOuterInkBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* OuterInkSlot = RootCanvas->AddChildToCanvas(FocusOuterInkBorder))
	{
		OuterInkSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		OuterInkSlot->SetOffsets(FMargin(-9.f));
		OuterInkSlot->SetZOrder(4);
	}

	FocusRingBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FocusRingBorder"));
	FocusRingBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* FocusSlot = RootCanvas->AddChildToCanvas(FocusRingBorder))
	{
		FocusSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FocusSlot->SetOffsets(FMargin(-6.f));
		FocusSlot->SetZOrder(5);
	}

	if (!bCompactDevCard)
	{
		// Large vertical playlist tag (600 x 604)
		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LargeCardColumn"));
		CardFrame->AddChild(VBox);

		// 56px StubBand with top-center grommet and left "EXPEDITION" kicker
		StubBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StubBand"));
		StubBand->SetPadding(FMargin(0.f));
		if (UVerticalBoxSlot* StubSlot = VBox->AddChildToVerticalBox(StubBand))
		{
			StubSlot->SetHorizontalAlignment(HAlign_Fill);
		}
		USizeBox* StubSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StubSize"));
		StubSize->SetHeightOverride(56.f);
		StubBand->AddChild(StubSize);

		UCanvasPanel* StubCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("StubCanvas"));
		StubSize->AddChild(StubCanvas);

		KickerText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("KickerText"));
		MordecaiUITypography::Apply(KickerText, TEXT("kicker"));
		KickerText->SetText(LOCTEXT("ExpeditionKicker", "EXPEDITION"));
		if (UCanvasPanelSlot* KickerSlot = StubCanvas->AddChildToCanvas(KickerText))
		{
			KickerSlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
			KickerSlot->SetAlignment(FVector2D(0.f, 0.5f));
			KickerSlot->SetPosition(FVector2D(24.f, 0.f));
			KickerSlot->SetAutoSize(true);
		}

		GrommetOuterRing = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GrommetOuterRing"));
		GrommetOuterRing->SetPadding(FMargin(3.f));
		if (UCanvasPanelSlot* GSlot = StubCanvas->AddChildToCanvas(GrommetOuterRing))
		{
			GSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			GSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			GSlot->SetSize(FVector2D(18.f, 18.f));
		}
		GrommetHole = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GrommetHole"));
		GrommetOuterRing->AddChild(GrommetHole);

		// Horizontal dashed perforation under the 56px stub (7px dash / 6px gap, V4)
		PerforationRule = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
			UMordecaiDashedLineWidget::StaticClass(), TEXT("PerforationRule"));
		PerforationRule->ConfigureDash(EMordecaiDashShape::HorizontalLine, CurrentThemeColors.InkMuted, 2.f, 7.f, 6.f, 12.f);
		USizeBox* PerfSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PerfSize"));
		PerfSize->SetHeightOverride(2.f);
		PerfSize->AddChild(PerforationRule);
		VBox->AddChildToVerticalBox(PerfSize);

		// Body container: Thumbnail (552 x 284) + Title + SubTitle + Description
		UVerticalBox* BodyBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CardBody"));
		if (UVerticalBoxSlot* BodySlot = VBox->AddChildToVerticalBox(BodyBox))
		{
			BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			BodySlot->SetPadding(FMargin(24.f, 18.f, 24.f, 12.f));
		}

		USizeBox* ThumbSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ThumbnailSize"));
		ThumbSize->SetWidthOverride(552.f);
		ThumbSize->SetHeightOverride(284.f);
		BodyBox->AddChildToVerticalBox(ThumbSize);

		ThumbnailFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ThumbnailFrame"));
		ThumbnailFrame->SetPadding(FMargin(2.f));
		ThumbSize->AddChild(ThumbnailFrame);

		TileIconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TileIconImage"));
		ThumbnailFrame->AddChild(TileIconImage);

		TileTitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TileTitleText"));
		MordecaiUITypography::Apply(TileTitleText, TEXT("tally_title"));
		if (UVerticalBoxSlot* TitleSlot = BodyBox->AddChildToVerticalBox(TileTitleText))
		{
			TitleSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 2.f));
		}

		TileSubTitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TileSubTitleText"));
		MordecaiUITypography::Apply(TileSubTitleText, TEXT("ui_title"));
		if (UVerticalBoxSlot* SubSlot = BodyBox->AddChildToVerticalBox(TileSubTitleText))
		{
			SubSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}

		TileDescriptionText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TileDescriptionText"));
		MordecaiUITypography::Apply(TileDescriptionText, TEXT("ui_body"));
		TileDescriptionText->SetAutoWrapText(true);
		BodyBox->AddChildToVerticalBox(TileDescriptionText);

		// 60px FooterBand with right-aligned [Enter] Start hint
		FooterBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FooterBand"));
		FooterBand->SetPadding(FMargin(24.f, 0.f, 24.f, 0.f));
		USizeBox* FooterSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FooterSize"));
		FooterSize->SetHeightOverride(60.f);
		FooterSize->AddChild(FooterBand);
		VBox->AddChildToVerticalBox(FooterSize);

		UHorizontalBox* StartHintRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StartHint"));
		StartHint = StartHintRow;
		FooterBand->SetHorizontalAlignment(HAlign_Right);
		FooterBand->SetVerticalAlignment(VAlign_Center);
		FooterBand->AddChild(StartHintRow);

		StartHintKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
			UMordecaiKeycapWidget::StaticClass(), TEXT("StartHintKey"));
		StartHintKey->SetUseCenteredFrontEndPadding(true);
		StartHintKey->SetKeyBindings(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
		USizeBox* StartKeyBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StartHintKeyBox"));
		StartKeyBox->SetWidthOverride(74.f);
		StartKeyBox->SetHeightOverride(32.f);
		StartKeyBox->AddChild(StartHintKey);
		if (UHorizontalBoxSlot* KeySlot = StartHintRow->AddChildToHorizontalBox(StartKeyBox))
		{
			KeySlot->SetVerticalAlignment(VAlign_Center);
			KeySlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}

		StartHintLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(
			UCommonTextBlock::StaticClass(), TEXT("StartHintLabel"));
		MordecaiUITypography::Apply(StartHintLabel, TEXT("ui_label"));
		StartHintLabel->SetText(LOCTEXT("StartAction", "Start"));
		if (UHorizontalBoxSlot* LabelSlot = StartHintRow->AddChildToHorizontalBox(StartHintLabel))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		SetRenderTransformPivot(FVector2D(0.5f, 28.f / 604.f));
	}
	else
	{
		// Compact horizontal dev card (560 x 272)
		UCanvasPanel* DevCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DevCardCanvas"));
		CardFrame->AddChild(DevCanvas);

		// Left stub grommet at x=22, thread from top edge, perforation at x=44
		GrommetOuterRing = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GrommetOuterRing"));
		GrommetOuterRing->SetPadding(FMargin(3.f));
		if (UCanvasPanelSlot* GSlot = DevCanvas->AddChildToCanvas(GrommetOuterRing))
		{
			GSlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
			GSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			GSlot->SetPosition(FVector2D(22.f, 0.f));
			GSlot->SetSize(FVector2D(18.f, 18.f));
		}
		GrommetHole = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GrommetHole"));
		GrommetOuterRing->AddChild(GrommetHole);

		ThreadImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ThreadImage"));
		if (UCanvasPanelSlot* TSlot = DevCanvas->AddChildToCanvas(ThreadImage))
		{
			TSlot->SetPosition(FVector2D(19.f, 0.f));
			TSlot->SetSize(FVector2D(6.f, 128.f));
		}

		// Vertical dashed perforation at x = 44 (7px dash / 6px gap, V4)
		PerforationRule = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
			UMordecaiDashedLineWidget::StaticClass(), TEXT("PerforationRule"));
		PerforationRule->ConfigureDash(EMordecaiDashShape::VerticalLine, CurrentThemeColors.InkMuted, 2.f, 7.f, 6.f);
		if (UCanvasPanelSlot* PSlot = DevCanvas->AddChildToCanvas(PerforationRule))
		{
			PSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
			PSlot->SetOffsets(FMargin(44.f, 12.f, 2.f, 12.f));
		}

		UHorizontalBox* DevRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DevRow"));
		if (UCanvasPanelSlot* RowSlot = DevCanvas->AddChildToCanvas(DevRow))
		{
			RowSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			RowSlot->SetOffsets(FMargin(60.f, 24.f, 20.f, 24.f));
		}

		USizeBox* ThumbSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ThumbnailSize"));
		ThumbSize->SetWidthOverride(176.f);
		ThumbSize->SetHeightOverride(224.f);
		if (UHorizontalBoxSlot* TSlot = DevRow->AddChildToHorizontalBox(ThumbSize))
		{
			TSlot->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
		}

		ThumbnailFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ThumbnailFrame"));
		ThumbnailFrame->SetPadding(FMargin(2.f));
		ThumbSize->AddChild(ThumbnailFrame);

		TileIconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TileIconImage"));
		ThumbnailFrame->AddChild(TileIconImage);

		UVerticalBox* TextCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DevTextCol"));
		if (UHorizontalBoxSlot* ColSlot = DevRow->AddChildToHorizontalBox(TextCol))
		{
			ColSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ColSlot->SetVerticalAlignment(VAlign_Top);
		}

		UHorizontalBox* MetaRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DevMetaRow"));
		TextCol->AddChildToVerticalBox(MetaRow);

		DevPillBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DevPillBorder"));
		DevPillBorder->SetPadding(FMargin(10.f, 2.f));
		if (UHorizontalBoxSlot* PillSlot = MetaRow->AddChildToHorizontalBox(DevPillBorder))
		{
			PillSlot->SetVerticalAlignment(VAlign_Center);
			PillSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}

		DevPillLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("DevPillLabel"));
		MordecaiUITypography::Apply(DevPillLabel, TEXT("ui_label"));
		DevPillLabel->SetText(LOCTEXT("DevBadge", "Dev"));
		DevPillBorder->AddChild(DevPillLabel);

		KickerText = DevPillLabel;

		TileSubTitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TileSubTitleText"));
		MordecaiUITypography::Apply(TileSubTitleText, TEXT("ui_label"));
		if (UHorizontalBoxSlot* SubSlot = MetaRow->AddChildToHorizontalBox(TileSubTitleText))
		{
			SubSlot->SetVerticalAlignment(VAlign_Center);
		}

		TileTitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TileTitleText"));
		MordecaiUITypography::Apply(TileTitleText, TEXT("ui_title"));
		if (UVerticalBoxSlot* TitleSlot = TextCol->AddChildToVerticalBox(TileTitleText))
		{
			TitleSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 6.f));
		}

		TileDescriptionText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TileDescriptionText"));
		MordecaiUITypography::Apply(TileDescriptionText, TEXT("ui_body"));
		TileDescriptionText->SetAutoWrapText(true);
		TextCol->AddChildToVerticalBox(TileDescriptionText);

		// Compact dev card start hint at bottom of text column
		UHorizontalBox* StartHintRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StartHint"));
		StartHint = StartHintRow;
		if (UVerticalBoxSlot* HintSlot = TextCol->AddChildToVerticalBox(StartHintRow))
		{
			HintSlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
		}

		StartHintKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
			UMordecaiKeycapWidget::StaticClass(), TEXT("StartHintKey"));
		StartHintKey->SetUseCenteredFrontEndPadding(true);
		StartHintKey->SetKeyBindings(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
		USizeBox* DevStartKeyBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DevStartHintKeyBox"));
		DevStartKeyBox->SetWidthOverride(74.f);
		DevStartKeyBox->SetHeightOverride(32.f);
		DevStartKeyBox->AddChild(StartHintKey);
		if (UHorizontalBoxSlot* KeySlot = StartHintRow->AddChildToHorizontalBox(DevStartKeyBox))
		{
			KeySlot->SetVerticalAlignment(VAlign_Center);
			KeySlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}

		StartHintLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(
			UCommonTextBlock::StaticClass(), TEXT("StartHintLabel"));
		MordecaiUITypography::Apply(StartHintLabel, TEXT("ui_label"));
		StartHintLabel->SetText(LOCTEXT("StartAction", "Start"));
		if (UHorizontalBoxSlot* LabelSlot = StartHintRow->AddChildToHorizontalBox(StartHintLabel))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		SetRenderTransformPivot(FVector2D(22.f / 560.f, 0.5f));
	}
}

void UMordecaiExpeditionCard::RebuildCardContent()
{
	if (TileTitleText)
	{
		TileTitleText->SetText(Descriptor.TileTitle);
	}
	if (TileSubTitleText)
	{
		TileSubTitleText->SetText(Descriptor.TileSubTitle);
	}
	if (TileDescriptionText)
	{
		TileDescriptionText->SetText(Descriptor.TileDescription);
	}
	if (KickerText && !bCompactDevCard)
	{
		KickerText->SetText(LOCTEXT("ExpeditionKicker", "EXPEDITION"));
	}
	if (TileIconImage)
	{
		if (Descriptor.TileIcon)
		{
			FSlateBrush IconBrush;
			IconBrush.SetResourceObject(Descriptor.TileIcon);
			IconBrush.DrawAs = ESlateBrushDrawType::Image;
			TileIconImage->SetBrush(IconBrush);
			TileIconImage->SetColorAndOpacity(FLinearColor::White);
		}
		else
		{
			// Theme-invariant world stand-in blockout fill (High Contrast never recolours thumbnails, V6)
			const FMordecaiUIThemeColors WorldPalette = FMordecaiUIThemeColors::MakeDiorama();
			FSlateBrush StandInBrush = MakeCardRoundedBrush(
				WorldPalette.WorldBlockout,
				6.f,
				WorldPalette.WorldBlockoutLine,
				2.f);
			TileIconImage->SetBrush(StandInBrush);
			TileIconImage->SetColorAndOpacity(FLinearColor::White);
		}
	}
}

void UMordecaiExpeditionCard::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (StartHintKey)
	{
		StartHintKey->ApplyExplicitTheme(Theme, Colors);
	}
	RefreshVisualState();
}

void UMordecaiExpeditionCard::RefreshVisualState()
{
	const float OutlineWidth = CurrentTheme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
	const float ThumbRingWidth = CurrentTheme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	if (CardFrame)
	{
		const FLinearColor Face = bIsPressedVisual ? CurrentThemeColors.EnamelShade : CurrentThemeColors.Enamel;
		// Inset interior bands by the frame outline so StubBand/FooterBand never overhang rounded card corners when rotated.
		CardFrame->SetPadding(FMargin(OutlineWidth));
		CardFrame->SetBrush(MakeCardRoundedBrush(Face, 12.f, CurrentThemeColors.Ink, OutlineWidth));
	}
	if (PrintShadowBorder)
	{
		PrintShadowBorder->SetBrush(MakeCardRoundedBrush(CurrentThemeColors.Ink, 12.f, FLinearColor::Transparent, 0.f));
		const float BasePrint = bCompactDevCard ? 4.f : 6.f;
		const float PrintY = bIsPressedVisual ? 1.f : (bIsHoveredVisual ? BasePrint + 2.f : BasePrint);
		PrintShadowBorder->SetRenderTranslation(FVector2D(0.f, PrintY));
	}
	if (FocusOuterInkBorder)
	{
		FocusOuterInkBorder->SetVisibility(bHasVisualFocus ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		FocusOuterInkBorder->SetBrush(MakeCardRoundedBrush(
			FLinearColor::Transparent,
			18.f,
			CurrentThemeColors.Ink,
			2.f));
	}
	if (FocusRingBorder)
	{
		FocusRingBorder->SetVisibility(bHasVisualFocus ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		FocusRingBorder->SetBrush(MakeCardRoundedBrush(
			FLinearColor::Transparent,
			16.f,
			CurrentThemeColors.Focus,
			CurrentTheme == EMordecaiUITheme::HighContrast ? 4.f : 3.f));
	}
	const float InnerRadius = FMath::Max(4.f, 12.f - OutlineWidth);
	if (StubBand)
	{
		StubBand->SetBrush(MakeCardRoundedBrushRadii(
			CurrentThemeColors.EnamelShade,
			FVector4(InnerRadius, InnerRadius, 0.f, 0.f),
			FLinearColor::Transparent,
			0.f));
	}
	if (FooterBand)
	{
		FooterBand->SetBrush(MakeCardRoundedBrushRadii(
			CurrentThemeColors.EnamelShade,
			FVector4(0.f, 0.f, InnerRadius, InnerRadius),
			FLinearColor::Transparent,
			0.f));
	}
	if (PerforationRule)
	{
		PerforationRule->SetDashColor(CurrentThemeColors.InkMuted);
	}
	if (ThumbnailFrame)
	{
		// High Contrast thickens the ink frame without recolouring the level art thumbnail
		ThumbnailFrame->SetBrush(MakeCardRoundedBrush(
			FLinearColor::Transparent,
			8.f,
			CurrentThemeColors.Ink,
			ThumbRingWidth));
	}
	if (GrommetOuterRing)
	{
		GrommetOuterRing->SetBrush(MakeCardRoundedBrush(
			bCompactDevCard ? CurrentThemeColors.Rim : CurrentThemeColors.Enamel,
			9.f,
			CurrentThemeColors.Ink,
			2.f));
	}
	if (GrommetHole)
	{
		GrommetHole->SetBrush(MakeCardRoundedBrush(CurrentThemeColors.Well, 6.f, FLinearColor::Transparent, 0.f));
	}
	if (ThreadImage)
	{
		ThreadImage->SetBrush(MakeCardRoundedBrush(CurrentThemeColors.Rim, 1.f, CurrentThemeColors.Ink, 1.f));
	}
	if (DevPillBorder)
	{
		DevPillBorder->SetBrush(MakeCardRoundedBrush(CurrentThemeColors.Well, 6.f, CurrentThemeColors.Ink, 2.f));
	}
	if (DevPillLabel)
	{
		DevPillLabel->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
	}
	if (KickerText && KickerText != DevPillLabel)
	{
		KickerText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
	}
	if (TileTitleText)
	{
		TileTitleText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}
	if (TileSubTitleText)
	{
		TileSubTitleText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
	}
	if (TileDescriptionText)
	{
		TileDescriptionText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}
	if (StartHintLabel)
	{
		StartHintLabel->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}
	if (StartHint)
	{
		StartHint->SetVisibility(bHasVisualFocus ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	const float TranslateY = bIsPressedVisual ? 3.f : (bIsHoveredVisual ? -2.f : 0.f);
	const float Angle = bHasVisualFocus ? 1.f : 0.f;
	SetRenderTranslation(FVector2D(0.f, TranslateY));
	SetRenderTransformAngle(Angle);
}

#undef LOCTEXT_NAMESPACE
