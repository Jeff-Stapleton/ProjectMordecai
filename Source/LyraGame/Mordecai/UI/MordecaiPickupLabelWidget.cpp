// Project Mordecai — Tin Tally World Pickup Label Widget (US-110)

#include "Mordecai/UI/MordecaiPickupLabelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTallyWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Styling/SlateBrush.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiPickupLabelWidget)

namespace MordecaiPickupLabelPrivate
{
	static const TCHAR* UnknownGlyphPath =
		TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_unknown.T_UI_Glyph_unknown");

	static FSlateBrush MakeBoxBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& OutlineColor = FLinearColor::Transparent,
		float OutlineWidth = 0.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}
}

void UMordecaiPickupLabelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultContent();
	}
	RefreshPresentation();
}

void UMordecaiPickupLabelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this, BoundThemeSubsystem, ThemeChangedHandle,
		this, &UMordecaiPickupLabelWidget::ApplyTheme);
}

void UMordecaiPickupLabelWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiPickupLabelWidget::BuildDefaultContent()
{
	OuterColumn = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("PickupLabelColumn"));
	OuterColumn->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = OuterColumn;

	// --- Focus ring wrapper (visible only in Focused state) ---
	FocusRing = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("FocusRing"));
	FocusRing->SetPadding(FMargin(3.f));
	if (UVerticalBoxSlot* RingSlot = OuterColumn->AddChildToVerticalBox(FocusRing))
	{
		RingSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// Print shadow behind enamel tag
	ShadowBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("TagShadow"));
	ShadowBorder->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	FocusRing->SetContent(ShadowBorder);

	// Fixed-height wrapper (30 Far, 36 Near, 44 Focused)
	TagHeightBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("TagHeightBox"));
	TagHeightBox->SetHeightOverride(36.f);
	ShadowBorder->SetContent(TagHeightBox);

	// Enamel tag body
	TagBody = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("TagBody"));
	TagBody->SetPadding(FMargin(0.f));
	TagHeightBox->SetContent(TagBody);

	UHorizontalBox* TagRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("TagRow"));
	TagBody->SetContent(TagRow);

	// Left rarity band + brass grommet eyelet
	BandSizeBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("BandSizeBox"));
	BandSizeBox->SetWidthOverride(10.f);
	if (UHorizontalBoxSlot* BandSlot = TagRow->AddChildToHorizontalBox(BandSizeBox))
	{
		BandSlot->SetVerticalAlignment(VAlign_Fill);
	}

	RarityBand = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("RarityBand"));
	RarityBand->SetPadding(FMargin(0.f));
	BandSizeBox->SetContent(RarityBand);

	UOverlay* GrommetOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("GrommetOverlay"));
	RarityBand->SetContent(GrommetOverlay);

	USizeBox* GrommetOuterSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("GrommetOuterSize"));
	GrommetOuterSize->SetWidthOverride(6.f);
	GrommetOuterSize->SetHeightOverride(6.f);
	if (UOverlaySlot* GSlot = GrommetOverlay->AddChildToOverlay(GrommetOuterSize))
	{
		GSlot->SetHorizontalAlignment(HAlign_Center);
		GSlot->SetVerticalAlignment(VAlign_Center);
	}
	GrommetOuter = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GrommetOuter"));
	GrommetOuter->SetPadding(FMargin(1.5f));
	GrommetOuterSize->SetContent(GrommetOuter);

	GrommetInner = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GrommetInner"));
	GrommetOuter->SetContent(GrommetInner);

	// Content row inside enamel body
	UHorizontalBox* ContentRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ContentRow"));
	if (UHorizontalBoxSlot* ContentSlot = TagRow->AddChildToHorizontalBox(ContentRow))
	{
		ContentSlot->SetVerticalAlignment(VAlign_Center);
		ContentSlot->SetPadding(FMargin(8.f, 0.f, 10.f, 0.f));
	}

	// Rarity tally socket (D1 allow-list: RarityBadge)
	RaritySocket = CreateWidget<UMordecaiTallyWidget>(
		this, UMordecaiTallyWidget::StaticClass(), TEXT("RaritySocket"));
	if (RaritySocket)
	{
		RaritySocket->SetUsage(EMordecaiTallyUsage::RarityBadge);
		RaritySocket->SetRarityTier(CurrentRarity);
		RaritySocket->SetCountAndMax(GetTallyCountForRarity(CurrentRarity), 5);
		if (UHorizontalBoxSlot* SockSlot = ContentRow->AddChildToHorizontalBox(RaritySocket))
		{
			SockSlot->SetVerticalAlignment(VAlign_Center);
			SockSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		}
	}

	// Unidentified question mark glyph (shown only when bUnidentified)
	UnknownMark = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("UnknownMark"));
	UnknownMark->SetDesiredSizeOverride(FVector2D(16.f, 16.f));
	if (UTexture2D* UnknownTex = LoadObject<UTexture2D>(nullptr, MordecaiPickupLabelPrivate::UnknownGlyphPath))
	{
		UnknownMark->SetBrushFromTexture(UnknownTex);
	}
	UnknownMark->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* UnkSlot = ContentRow->AddChildToHorizontalBox(UnknownMark))
	{
		UnkSlot->SetVerticalAlignment(VAlign_Center);
		UnkSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
	}

	// Identification-aware display name
	NameText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("NameText"));
	MordecaiUITypography::Apply(NameText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* NameSlot = ContentRow->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Interact keycap (device-aware, visible only in Focused state)
	InteractKey = CreateWidget<UMordecaiKeycapWidget>(
		this, UMordecaiKeycapWidget::StaticClass(), TEXT("InteractKey"));
	if (InteractKey)
	{
		InteractKey->SetAction(EMordecaiKeycapAction::Interact);
		InteractKey->SetVisibility(ESlateVisibility::Collapsed);
		if (UHorizontalBoxSlot* KeySlot = ContentRow->AddChildToHorizontalBox(InteractKey))
		{
			KeySlot->SetVerticalAlignment(VAlign_Center);
			KeySlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
	}

	// Cord tail below tag pointing down to the world item (outside the tag)
	CordSizeBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("CordSizeBox"));
	CordSizeBox->SetWidthOverride(3.f);
	CordSizeBox->SetHeightOverride(30.f);
	if (UVerticalBoxSlot* CordSlot = OuterColumn->AddChildToVerticalBox(CordSizeBox))
	{
		CordSlot->SetHorizontalAlignment(HAlign_Center);
	}
	CordLine = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("CordLine"));
	CordSizeBox->SetContent(CordLine);
}

FString UMordecaiPickupLabelWidget::GetStateName(EMordecaiPickupLabelState State)
{
	switch (State)
	{
	case EMordecaiPickupLabelState::Far:     return TEXT("far");
	case EMordecaiPickupLabelState::Focused: return TEXT("focused");
	case EMordecaiPickupLabelState::Near:
	default:                                 return TEXT("near");
	}
}

int32 UMordecaiPickupLabelWidget::GetTallyCountForRarity(EMordecaiItemRarity Rarity)
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Green:  return 1;
	case EMordecaiItemRarity::Blue:   return 2;
	case EMordecaiItemRarity::Purple: return 3;
	case EMordecaiItemRarity::Red:    return 4;
	case EMordecaiItemRarity::Gold:   return 5;
	case EMordecaiItemRarity::Common:
	default:                          return 0;
	}
}

FLinearColor UMordecaiPickupLabelWidget::GetRarityBandColor(
	EMordecaiItemRarity Rarity,
	const FMordecaiUIThemeColors& Colors)
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Green:  return Colors.RarityGreen;
	case EMordecaiItemRarity::Blue:   return Colors.RarityBlue;
	case EMordecaiItemRarity::Purple: return Colors.RarityPurple;
	case EMordecaiItemRarity::Red:    return Colors.RarityRed;
	case EMordecaiItemRarity::Gold:   return Colors.RarityGold;
	case EMordecaiItemRarity::Common:
	default:                          return Colors.RarityCommon;
	}
}

FText UMordecaiPickupLabelWidget::GetDisplayNameText() const
{
	if (NameText && !NameText->GetText().IsEmpty())
	{
		return NameText->GetText();
	}
	return CachedDisplayName;
}

void UMordecaiPickupLabelWidget::ConfigureItem(
	const FText& InDisplayName,
	EMordecaiItemRarity InRarity,
	bool bInUnidentified)
{
	CachedDisplayName = InDisplayName;
	CurrentRarity = InRarity;
	bUnidentified = bInUnidentified;

	if (NameText)
	{
		NameText->SetText(CachedDisplayName);
	}
	if (RaritySocket)
	{
		RaritySocket->SetUsage(EMordecaiTallyUsage::RarityBadge);
		RaritySocket->SetRarityTier(CurrentRarity);
		RaritySocket->SetCountAndMax(GetTallyCountForRarity(CurrentRarity), 5);
	}

	RefreshPresentation();
}

void UMordecaiPickupLabelWidget::SetLabelState(EMordecaiPickupLabelState NewState)
{
	if (CurrentState == NewState)
	{
		return;
	}
	CurrentState = NewState;
	RefreshPresentation();
}

void UMordecaiPickupLabelWidget::ApplyTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentColors = Colors;
	RefreshPresentation();
}

void UMordecaiPickupLabelWidget::RefreshPresentation()
{
	using namespace MordecaiPickupLabelPrivate;

	const bool bHC = (CurrentTheme == EMordecaiUITheme::HighContrast);
	const bool bFar = (CurrentState == EMordecaiPickupLabelState::Far);
	const bool bFocused = (CurrentState == EMordecaiPickupLabelState::Focused);
	const float InkWidth = bHC ? 4.f : 3.f;
	const FLinearColor RarityColor = GetRarityBandColor(CurrentRarity, CurrentColors);

	// Tag dimensions per PickupLabel card: Far 30h, Near 36h, Focused 44h
	if (TagHeightBox)
	{
		TagHeightBox->SetHeightOverride(bFocused ? 44.f : (bFar ? 30.f : 36.f));
	}
	if (BandSizeBox)
	{
		BandSizeBox->SetWidthOverride(bFar ? 14.f : (bFocused ? 12.f : 10.f));
	}
	if (CordSizeBox)
	{
		CordSizeBox->SetHeightOverride(bFocused ? 40.f : (bFar ? 18.f : 30.f));
	}

	if (FocusRing)
	{
		FocusRing->SetPadding(FMargin(bFocused ? 3.f : 0.f));
		FocusRing->SetBrush(bFocused
			? MakeBoxBrush(FLinearColor::Transparent, 9.f, CurrentColors.Focus, 3.f)
			: MakeBoxBrush(FLinearColor::Transparent, 0.f));
	}

	if (ShadowBorder)
	{
		ShadowBorder->SetBrush(MakeBoxBrush(CurrentColors.Ink, 7.f));
	}

	if (TagBody)
	{
		TagBody->SetBrush(MakeBoxBrush(CurrentColors.Enamel, 6.f, CurrentColors.Ink, InkWidth));
	}

	if (RarityBand)
	{
		RarityBand->SetBrush(MakeBoxBrush(RarityColor, 3.f, CurrentColors.Ink, 1.5f));
	}

	if (GrommetOuter)
	{
		GrommetOuter->SetBrush(MakeBoxBrush(CurrentColors.Rim, 3.f, CurrentColors.Ink, 1.f));
	}
	if (GrommetInner)
	{
		GrommetInner->SetBrush(MakeBoxBrush(CurrentColors.Ink, 2.f));
	}

	if (CordLine)
	{
		CordLine->SetBrush(MakeBoxBrush(CurrentColors.Lip, 1.f, CurrentColors.Ink, 0.75f));
	}

	if (UnknownMark)
	{
		UnknownMark->SetColorAndOpacity(CurrentColors.Ink);
		UnknownMark->SetVisibility((!bFar && bUnidentified)
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	if (NameText)
	{
		NameText->SetText(CachedDisplayName);
		NameText->SetColorAndOpacity(FSlateColor(CurrentColors.Ink));
		FSlateFontInfo Font = NameText->GetFont();
		Font.Size = bFocused ? 14 : 12;
		NameText->SetFont(Font);
		NameText->SetVisibility(bFar
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible);
	}

	if (InteractKey)
	{
		InteractKey->SetVisibility(bFocused
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
	}
}
