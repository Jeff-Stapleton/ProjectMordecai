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

	static const TCHAR* TallyAtlasPath =
		TEXT("/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas.T_UI_TallyAtlas");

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

	static FSlateBrush MakeSolidBrush(const FLinearColor& Fill)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.TintColor = FSlateColor(Fill);
		return Brush;
	}

	static FSlateBrush MakeAsymBoxBrush(
		const FLinearColor& Fill,
		const FVector4& CornerRadii,
		const FLinearColor& OutlineColor = FLinearColor::Transparent,
		float OutlineWidth = 0.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = CornerRadii;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	static FSlateBrush MakeNoDrawBrush()
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		return Brush;
	}

	/**
	 * Configures compact, centered rarity tally brushes by tightly cropping each
	 * frame's active strokes in T_UI_TallyAtlas (384x128: six 64x128 cells with
	 * upright strokes at local x = 12, 24, 36, 48, y = 14..114).
	 */
	static void ConfigureRarityTallyBrushes(UMordecaiTallyWidget* Tally, bool bFar)
	{
		if (!Tally)
		{
			return;
		}
		UTexture2D* Atlas = LoadObject<UTexture2D>(nullptr, TallyAtlasPath);
		const float IconH = bFar ? 16.f : 18.f;

		TArray<FSlateBrush> BundleFrames;
		BundleFrames.SetNum(6);
		// Frame 0 (Common): hollow circle ring in White so UMordecaiTallyWidget tints it to RarityCommon.
		{
			const float RingPx = bFar ? 14.f : 16.f;
			FSlateBrush CommonRing;
			CommonRing.DrawAs = ESlateBrushDrawType::RoundedBox;
			CommonRing.TintColor = FSlateColor(FLinearColor::Transparent);
			CommonRing.ImageSize = FVector2D(RingPx, RingPx);
			CommonRing.OutlineSettings.CornerRadii = FVector4(RingPx * 0.5f, RingPx * 0.5f, RingPx * 0.5f, RingPx * 0.5f);
			CommonRing.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			CommonRing.OutlineSettings.Color = FSlateColor(FLinearColor::White);
			CommonRing.OutlineSettings.Width = 2.5f;
			CommonRing.OutlineSettings.bUseBrushTransparency = false;
			BundleFrames[0] = CommonRing;
		}
		struct FTightStrokeCrop { float LocalX0; float LocalX1; float WidthScale; };
		static const FTightStrokeCrop Crops[5] = {
			{ 7.f, 17.f, 0.34f }, // 1 stroke centered at x=12 (~5-6px wide)
			{ 7.f, 29.f, 0.68f }, // 2 strokes x=12,24 (~11-12px wide)
			{ 7.f, 41.f, 1.00f }, // 3 strokes x=12,24,36 (~16-18px wide)
			{ 7.f, 53.f, 1.32f }, // 4 strokes x=12,24,36,48 (~21-24px wide)
			{ 2.f, 62.f, 1.62f }, // 5 crossed strokes x=3..61 (~26-29px wide)
		};
		for (int32 Frame = 1; Frame <= 5; ++Frame)
		{
			const FTightStrokeCrop& C = Crops[Frame - 1];
			const float CellLeft = static_cast<float>(Frame * 64);
			FSlateBrush Slice;
			Slice.SetResourceObject(Atlas);
			Slice.DrawAs = ESlateBrushDrawType::Image;
			Slice.ImageSize = FVector2D(FMath::RoundToFloat(IconH * C.WidthScale), IconH);
			Slice.SetUVRegion(FBox2D(
				FVector2D((CellLeft + C.LocalX0) / 384.f, 12.f / 128.f),
				FVector2D((CellLeft + C.LocalX1) / 384.f, 116.f / 128.f)));
			BundleFrames[Frame] = Slice;
		}

		TArray<FSlateBrush> GhostFrames;
		GhostFrames.SetNum(6);
		for (FSlateBrush& Ghost : GhostFrames)
		{
			Ghost.DrawAs = ESlateBrushDrawType::NoDrawType;
			Ghost.ImageSize = FVector2D::ZeroVector;
		}
		FSlateBrush NoCapDot;
		NoCapDot.DrawAs = ESlateBrushDrawType::NoDrawType;
		NoCapDot.ImageSize = FVector2D::ZeroVector;

		Tally->SetFrameBrushes(BundleFrames, GhostFrames, NoCapDot);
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

	// --- Focus keyline + ring wrapper (visible only in Focused state: 2px Ink keyline around 3px Focus ring) ---
	FocusOuterInk = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("FocusOuterInk"));
	FocusOuterInk->SetPadding(FMargin(0.f));
	if (UVerticalBoxSlot* OuterSlot = OuterColumn->AddChildToVerticalBox(FocusOuterInk))
	{
		OuterSlot->SetHorizontalAlignment(HAlign_Left);
	}

	FocusRing = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("FocusRing"));
	FocusRing->SetPadding(FMargin(0.f));
	FocusOuterInk->SetContent(FocusRing);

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
	TagBody->SetPadding(FMargin(3.f));
	TagHeightBox->SetContent(TagBody);

	UHorizontalBox* TagRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("TagRow"));
	TagBody->SetContent(TagRow);

	// Left rarity band (22px Near, 24px Focused, 18px Far) + grommet eyelet + 2px ink seam
	BandSizeBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("BandSizeBox"));
	BandSizeBox->SetWidthOverride(22.f);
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

	GrommetOuterSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("GrommetOuterSize"));
	GrommetOuterSize->SetWidthOverride(16.f);
	GrommetOuterSize->SetHeightOverride(16.f);
	if (UOverlaySlot* GSlot = GrommetOverlay->AddChildToOverlay(GrommetOuterSize))
	{
		GSlot->SetHorizontalAlignment(HAlign_Center);
		GSlot->SetVerticalAlignment(VAlign_Center);
	}
	// 3-layer concentric ring pin head: Ink rim -> EnamelShade ring -> Well hole
	GrommetOuter = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GrommetOuter"));
	GrommetOuter->SetPadding(FMargin(2.f));
	GrommetOuterSize->SetContent(GrommetOuter);

	GrommetRing = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GrommetRing"));
	GrommetRing->SetPadding(FMargin(2.f));
	GrommetOuter->SetContent(GrommetRing);

	GrommetInner = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GrommetInner"));
	GrommetRing->SetContent(GrommetInner);

	USizeBox* SeamBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("BandSeamBox"));
	SeamBox->SetWidthOverride(2.f);
	BandSeam = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("BandSeam"));
	SeamBox->SetContent(BandSeam);
	if (UHorizontalBoxSlot* SeamSlot = TagRow->AddChildToHorizontalBox(SeamBox))
	{
		SeamSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Content row inside enamel body: [InteractKey (Focused, LEFT)] -> [RarityChipBorder(RaritySocket)] -> [UnknownMark] -> [NameText]
	ContentRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ContentRow"));
	if (UHorizontalBoxSlot* ContentSlot = TagRow->AddChildToHorizontalBox(ContentRow))
	{
		ContentSlot->SetVerticalAlignment(VAlign_Center);
		ContentSlot->SetPadding(FMargin(8.f, 0.f, 12.f, 0.f));
	}

	// 1. Interact keycap (device-aware, 32x32 tt-key--sm, on the LEFT per PickupLabel card, visible only in Focused state)
	InteractKeyBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("InteractKeyBox"));
	InteractKeyBox->SetWidthOverride(32.f);
	InteractKeyBox->SetHeightOverride(32.f);
	InteractKeyBox->SetVisibility(ESlateVisibility::Collapsed);
	InteractKey = CreateWidget<UMordecaiKeycapWidget>(
		this, UMordecaiKeycapWidget::StaticClass(), TEXT("InteractKey"));
	if (InteractKey)
	{
		InteractKey->SetAction(EMordecaiKeycapAction::Interact);
		InteractKey->SetVisibility(ESlateVisibility::Collapsed);
		InteractKeyBox->SetContent(InteractKey);
	}
	if (UHorizontalBoxSlot* KeySlot = ContentRow->AddChildToHorizontalBox(InteractKeyBox))
	{
		KeySlot->SetVerticalAlignment(VAlign_Center);
		KeySlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	// 2. Dark Ink rarity chip wrapping the rarity tally socket (D1 allow-list: RarityBadge)
	RarityChipSizeBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("RarityChipSizeBox"));
	RarityChipSizeBox->SetMinDesiredWidth(26.f);
	RarityChipSizeBox->SetMinDesiredHeight(26.f);
	RarityChipBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("RarityChipBorder"));
	RarityChipBorder->SetPadding(FMargin(4.f, 3.f));
	RarityChipBorder->SetHorizontalAlignment(HAlign_Center);
	RarityChipBorder->SetVerticalAlignment(VAlign_Center);
	RarityChipBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	RaritySocket = CreateWidget<UMordecaiTallyWidget>(
		this, UMordecaiTallyWidget::StaticClass(), TEXT("RaritySocket"));
	if (RaritySocket)
	{
		RaritySocket->SetUsage(EMordecaiTallyUsage::RarityBadge);
		RaritySocket->SetRarityTier(CurrentRarity);
		RaritySocket->SetCountAndMax(GetTallyCountForRarity(CurrentRarity), 5);
		MordecaiPickupLabelPrivate::ConfigureRarityTallyBrushes(RaritySocket, /*bFar=*/false);
		RarityChipBorder->SetContent(RaritySocket);
	}
	RarityChipSizeBox->SetContent(RarityChipBorder);
	if (UHorizontalBoxSlot* SockSlot = ContentRow->AddChildToHorizontalBox(RarityChipSizeBox))
	{
		SockSlot->SetVerticalAlignment(VAlign_Center);
		SockSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	// 3. Unidentified question mark glyph (20x20, shown only when !bFar && bUnidentified)
	UnknownMark = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("UnknownMark"));
	{
		FSlateBrush UnknownBrush;
		UnknownBrush.DrawAs = ESlateBrushDrawType::Image;
		UnknownBrush.ImageSize = FVector2D(20.f, 20.f);
		if (UTexture2D* UnknownTex = LoadObject<UTexture2D>(nullptr, MordecaiPickupLabelPrivate::UnknownGlyphPath))
		{
			UnknownBrush.SetResourceObject(UnknownTex);
		}
		UnknownMark->SetBrush(UnknownBrush);
	}
	UnknownMark->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* UnkSlot = ContentRow->AddChildToHorizontalBox(UnknownMark))
	{
		UnkSlot->SetVerticalAlignment(VAlign_Center);
		UnkSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	}

	// 4. Identification-aware display name (15 pt ui_label per PickupLabel card)
	NameText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("NameText"));
	MordecaiUITypography::Apply(NameText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* NameSlot = ContentRow->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Cord tail below tag pointing down to the world item (4px Rim core + 1px Ink sides, under left eyelet)
	CordSizeBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("CordSizeBox"));
	CordSizeBox->SetWidthOverride(6.f);
	CordSizeBox->SetHeightOverride(30.f);
	if (UVerticalBoxSlot* CordSlot = OuterColumn->AddChildToVerticalBox(CordSizeBox))
	{
		CordSlot->SetHorizontalAlignment(HAlign_Left);
		CordSlot->SetPadding(FMargin(11.f, 0.f, 0.f, 0.f));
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
	const float BandW = bFocused ? 24.f : (bFar ? 18.f : 22.f);
	const FLinearColor RarityColor = GetRarityBandColor(CurrentRarity, CurrentColors);

	// Tag dimensions per PickupLabel.css: interior 30 Far / 36 Near / 44 Focused + 2*InkWidth outer ink outline
	if (TagHeightBox)
	{
		TagHeightBox->SetHeightOverride((bFocused ? 44.f : (bFar ? 30.f : 36.f)) + 2.f * InkWidth);
	}
	if (BandSizeBox)
	{
		BandSizeBox->SetWidthOverride(BandW);
	}
	if (CordSizeBox)
	{
		CordSizeBox->SetWidthOverride(6.f);
		CordSizeBox->SetHeightOverride(bFocused ? 40.f : (bFar ? 18.f : 30.f));
		if (UVerticalBoxSlot* CordSlot = Cast<UVerticalBoxSlot>(CordSizeBox->Slot))
		{
			const float FocusInset = bFocused ? 5.f : 0.f;
			CordSlot->SetPadding(FMargin(FocusInset + InkWidth + BandW * 0.5f - 3.f, 0.f, 0.f, 0.f));
		}
	}

	if (FocusOuterInk)
	{
		FocusOuterInk->SetPadding(FMargin(bFocused ? 2.f : 0.f));
		FocusOuterInk->SetBrush(bFocused
			? MakeAsymBoxBrush(CurrentColors.Ink, FVector4(8.f, 14.f, 14.f, 8.f))
			: MakeNoDrawBrush());
	}
	if (FocusRing)
	{
		FocusRing->SetPadding(FMargin(bFocused ? 3.f : 0.f));
		FocusRing->SetBrush(bFocused
			? MakeAsymBoxBrush(CurrentColors.Focus, FVector4(6.f, 12.f, 12.f, 6.f))
			: MakeNoDrawBrush());
	}

	if (ShadowBorder)
	{
		if (bFocused)
		{
			// Remove heavy dark bottom band inside the focused card's white focus ring.
			ShadowBorder->SetPadding(FMargin(0.f));
			ShadowBorder->SetBrush(MakeNoDrawBrush());
		}
		else
		{
			ShadowBorder->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
			FLinearColor PrintShadow = CurrentColors.Ink;
			PrintShadow.A = bHC ? 1.f : 0.45f;
			ShadowBorder->SetBrush(MakeAsymBoxBrush(PrintShadow, FVector4(4.f, 10.f, 10.f, 4.f)));
		}
	}

	if (TagBody)
	{
		TagBody->SetPadding(FMargin(InkWidth));
		TagBody->SetBrush(MakeAsymBoxBrush(
			CurrentColors.Enamel, FVector4(4.f, 10.f, 10.f, 4.f), CurrentColors.Ink, InkWidth));
	}

	if (RarityBand)
	{
		RarityBand->SetBrush(MakeAsymBoxBrush(RarityColor, FVector4(2.f, 0.f, 0.f, 2.f)));
	}
	if (BandSeam)
	{
		BandSeam->SetBrush(MakeSolidBrush(CurrentColors.Ink));
	}

	const float GrommetOuterRingPx = bFar ? 14.f : 16.f;
	const float GrommetMiddlePx = GrommetOuterRingPx - 4.f;
	const float GrommetHolePx = GrommetOuterRingPx - 8.f;
	if (GrommetOuterSize)
	{
		GrommetOuterSize->SetWidthOverride(GrommetOuterRingPx);
		GrommetOuterSize->SetHeightOverride(GrommetOuterRingPx);
	}
	if (GrommetOuter)
	{
		GrommetOuter->SetPadding(FMargin(2.f));
		GrommetOuter->SetBrush(MakeBoxBrush(CurrentColors.Ink, GrommetOuterRingPx * 0.5f));
	}
	if (GrommetRing)
	{
		GrommetRing->SetPadding(FMargin(2.f));
		GrommetRing->SetBrush(MakeBoxBrush(CurrentColors.EnamelShade, GrommetMiddlePx * 0.5f));
	}
	if (GrommetInner)
	{
		GrommetInner->SetBrush(MakeBoxBrush(CurrentColors.Well, GrommetHolePx * 0.5f));
	}

	if (ContentRow)
	{
		if (UHorizontalBoxSlot* ContentSlot = Cast<UHorizontalBoxSlot>(ContentRow->Slot))
		{
			ContentSlot->SetPadding(bFar
				? FMargin(5.f, 0.f, 5.f, 0.f)
				: (bFocused ? FMargin(8.f, 0.f, 14.f, 0.f) : FMargin(8.f, 0.f, 12.f, 0.f)));
		}
	}

	if (RarityChipSizeBox)
	{
		const float MinSquarePx = bFar ? 22.f : 26.f;
		RarityChipSizeBox->SetMinDesiredWidth(MinSquarePx);
		RarityChipSizeBox->SetMinDesiredHeight(MinSquarePx);
		if (UHorizontalBoxSlot* SockSlot = Cast<UHorizontalBoxSlot>(RarityChipSizeBox->Slot))
		{
			SockSlot->SetPadding(bFar ? FMargin(0.f) : FMargin(0.f, 0.f, 8.f, 0.f));
		}
	}
	if (RarityChipBorder)
	{
		RarityChipBorder->SetPadding(bFar ? FMargin(3.f, 2.f) : FMargin(4.f, 3.f));
		RarityChipBorder->SetHorizontalAlignment(HAlign_Center);
		RarityChipBorder->SetVerticalAlignment(VAlign_Center);
		RarityChipBorder->SetBrush(MakeBoxBrush(CurrentColors.Ink, 6.f));
		RarityChipBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (RaritySocket)
	{
		RaritySocket->SetUsage(EMordecaiTallyUsage::RarityBadge);
		RaritySocket->SetRarityTier(CurrentRarity);
		RaritySocket->SetCountAndMax(GetTallyCountForRarity(CurrentRarity), 5);
		ConfigureRarityTallyBrushes(RaritySocket, bFar);
	}

	if (CordLine)
	{
		CordLine->SetBrush(MakeBoxBrush(CurrentColors.Rim, 1.f, CurrentColors.Ink, 1.f));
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
		Font.Size = 15.f;
		NameText->SetFont(Font);
		NameText->SetVisibility(bFar
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible);
	}

	if (InteractKeyBox)
	{
		InteractKeyBox->SetVisibility(bFocused
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (InteractKey)
	{
		InteractKey->SetVisibility(bFocused
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
	}
}
