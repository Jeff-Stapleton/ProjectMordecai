// Project Mordecai — Tin Tally Spell Card Widget (US-109)

#include "Mordecai/UI/MordecaiSpellCardWidget.h"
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
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiSpellCardWidget)

#define LOCTEXT_NAMESPACE "MordecaiSpellCard"

namespace MordecaiSpellCardPrivate
{
	constexpr float CardWidth = 384.f;
	constexpr float BandHeight = 48.f;
	constexpr int32 MaxVisualPips = 10;

	static FSlateBrush MakeRoundedBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius), FSlateColor(Outline), OutlineWidth);
		return Brush;
	}

	/** Clean enamel card primitive (Print + Outline + Face) with NO mid-card grommet. */
	static FMordecaiUIPrimitiveSpec MakeEnamelCardSpec(
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUIPrintDepth PrintDepth,
		EMordecaiUITheme Theme)
	{
		const bool bHC = Theme == EMordecaiUITheme::HighContrast;
		const float Shift = bHC ? 1.f : 0.f;
		const float OuterR = 13.f + Shift;
		const float FaceR = 10.f;
		const float PrintY = PrintDepth == EMordecaiUIPrintDepth::Menu ? 6.f : 4.f;
		FLinearColor PrintCol = Colors.Ink;
		PrintCol.A = bHC ? 1.f : 0.55f;

		auto MakeLayer = [](FName Name, const FLinearColor& Fill, float Radius, const FMargin& Pad = FMargin(0.f), const FVector2D& Trans = FVector2D::ZeroVector)
		{
			FMordecaiUIPrimitiveLayer L;
			L.Name = Name;
			L.Brush = MakeRoundedBrush(Fill, Radius, FLinearColor::Transparent, 0.f);
			L.Padding = Pad;
			L.Translation = Trans;
			return L;
		};

		FMordecaiUIPrimitiveSpec Spec;
		Spec.OuterOutlineWidth = bHC ? 4.f : 3.f;
		Spec.Layers = {
			MakeLayer(TEXT("Print"), PrintCol, OuterR, FMargin(0.f), FVector2D(0.f, PrintY)),
			MakeLayer(TEXT("Outline"), Colors.Ink, OuterR),
			MakeLayer(TEXT("Face"), Colors.Enamel, FaceR, FMargin(3.f + Shift))
		};
		return Spec;
	}

	static FString FormatMetersClean(float RangeUu)
	{
		const float Meters = RangeUu / 100.f;
		const float Rounded = FMath::RoundToFloat(Meters);
		if (FMath::IsNearlyEqual(Meters, Rounded, 0.05f))
		{
			return FString::Printf(TEXT("%.0f m"), Rounded);
		}
		return FString::Printf(TEXT("%.1f m"), Meters);
	}
}

UMordecaiSpellCardWidget::UMordecaiSpellCardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

FText UMordecaiSpellCardWidget::FormatTargetingType(EMordecaiSpellTargetingType Type)
{
	switch (Type)
	{
	case EMordecaiSpellTargetingType::Self:           return LOCTEXT("TargetSelf", "Self");
	case EMordecaiSpellTargetingType::MeleeArc:       return LOCTEXT("TargetMeleeArc", "Melee Arc");
	case EMordecaiSpellTargetingType::Cone:           return LOCTEXT("TargetCone", "Cone");
	case EMordecaiSpellTargetingType::Circle:         return LOCTEXT("TargetCircle", "Area");
	case EMordecaiSpellTargetingType::Line:           return LOCTEXT("TargetLine", "Line");
	case EMordecaiSpellTargetingType::Projectile:     return LOCTEXT("TargetProjectile", "Projectile");
	case EMordecaiSpellTargetingType::Dash:           return LOCTEXT("TargetDash", "Dash");
	case EMordecaiSpellTargetingType::PersistentArea: return LOCTEXT("TargetPersistentArea", "Zone");
	default:                                          return LOCTEXT("TargetSelf", "Self");
	}
}

FText UMordecaiSpellCardWidget::FormatMovementPolicy(EMordecaiMovementPolicy Policy)
{
	switch (Policy)
	{
	case EMordecaiMovementPolicy::FreeMove:         return LOCTEXT("MoveFree", "Free");
	case EMordecaiMovementPolicy::SlowWhileCasting: return LOCTEXT("MoveSlowed", "Slowed");
	case EMordecaiMovementPolicy::RootWhileCasting: return LOCTEXT("MoveRooted", "Rooted");
	default:                                        return LOCTEXT("MoveFree", "Free");
	}
}

void UMordecaiSpellCardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);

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
}

void UMordecaiSpellCardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiSpellCardWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiSpellCardWidget::BuildDefaultLayout()
{
	using namespace MordecaiSpellCardPrivate;

	CardWidthBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SpellCardWidthBox"));
	CardWidthBox->SetWidthOverride(CardWidth);
	CardWidthBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = CardWidthBox;

	const FMordecaiUIPrimitiveSpec CardSpec = MakeEnamelCardSpec(
		CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme);
	CardTagOverlay = FMordecaiUIPrimitiveBuilder::Build(WidgetTree, CardSpec, TEXT("SpellCardTagOverlay"));
	CardWidthBox->SetContent(CardTagOverlay);

	UVerticalBox* CardStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SpellCardStack"));
	if (UOverlaySlot* StackSlot = CardTagOverlay->AddChildToOverlay(CardStack))
	{
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Fill);
		StackSlot->SetPadding(FMargin(4.f));
	}

	// 48px SpellBand with CostPips + SpellBandText
	USizeBox* BandSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SpellBandSize"));
	BandSize->SetHeightOverride(BandHeight);
	SpellBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpellBand"));
	SpellBand->SetPadding(FMargin(16.f, 0.f, 16.f, 0.f));
	SpellBand->SetVerticalAlignment(VAlign_Center);
	BandSize->SetContent(SpellBand);
	if (UVerticalBoxSlot* BandSlot = CardStack->AddChildToVerticalBox(BandSize))
	{
		BandSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UHorizontalBox* BandRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SpellBandRow"));
	SpellBand->SetContent(BandRow);

	CostPips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CostPips"));
	if (UHorizontalBoxSlot* PipsSlot = BandRow->AddChildToHorizontalBox(CostPips))
	{
		PipsSlot->SetVerticalAlignment(VAlign_Center);
		PipsSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	SpellBandText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpellBandText"));
	SpellBandText->SetTextTransformPolicy(ETextTransformPolicy::ToUpper);
	MordecaiUITypography::Apply(SpellBandText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* TextSlot = BandRow->AddChildToHorizontalBox(SpellBandText))
	{
		TextSlot->SetVerticalAlignment(VAlign_Center);
		TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Inner body
	UBorder* BodyWrap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpellCardBodyWrap"));
	FSlateBrush NoDraw;
	NoDraw.DrawAs = ESlateBrushDrawType::NoDrawType;
	BodyWrap->SetBrush(NoDraw);
	BodyWrap->SetPadding(FMargin(18.f, 14.f, 18.f, 16.f));
	if (UVerticalBoxSlot* BodySlot = CardStack->AddChildToVerticalBox(BodyWrap))
	{
		BodySlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UVerticalBox* BodyStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SpellCardBodyStack"));
	BodyWrap->SetContent(BodyStack);

	// Header row: SpellIcon (collapsed — no Icon field on UMordecaiSpellDataAsset) + Name + Role ("Spell")
	UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SpellHeaderRow"));
	if (UVerticalBoxSlot* HSlot = BodyStack->AddChildToVerticalBox(HeaderRow))
	{
		HSlot->SetHorizontalAlignment(HAlign_Fill);
		HSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	SpellIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SpellIcon"));
	SpellIcon->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* IconSlot = HeaderRow->AddChildToHorizontalBox(SpellIcon))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	UVerticalBox* TitleCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SpellTitleCol"));
	if (UHorizontalBoxSlot* TSlot = HeaderRow->AddChildToHorizontalBox(TitleCol))
	{
		TSlot->SetVerticalAlignment(VAlign_Center);
		TSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	SpellNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpellNameText"));
	SpellNameText->SetAutoWrapText(true);
	MordecaiUITypography::Apply(SpellNameText, TEXT("ui_title"));
	TitleCol->AddChildToVerticalBox(SpellNameText);

	SpellRoleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpellRoleText"));
	SpellRoleText->SetText(LOCTEXT("DefaultSpellRole", "Spell"));
	MordecaiUITypography::Apply(SpellRoleText, TEXT("ui_label"));
	TitleCol->AddChildToVerticalBox(SpellRoleText);

	// StatList inside enamel-shade strip
	StatStripBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpellStatStripBorder"));
	StatStripBorder->SetPadding(FMargin(12.f, 8.f, 12.f, 8.f));
	StatList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatList"));
	StatStripBorder->SetContent(StatList);
	if (UVerticalBoxSlot* StatSlot = BodyStack->AddChildToVerticalBox(StatStripBorder))
	{
		StatSlot->SetHorizontalAlignment(HAlign_Fill);
		StatSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	// EffectList (truthful tags from available fields only; collapsed when none)
	EffectList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EffectList"));
	EffectList->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* EffSlot = BodyStack->AddChildToVerticalBox(EffectList))
	{
		EffSlot->SetHorizontalAlignment(HAlign_Fill);
		EffSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	// DescriptionText — collapsed per PM call (no Description field on UMordecaiSpellDataAsset)
	DescriptionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DescriptionText"));
	DescriptionText->SetAutoWrapText(true);
	MordecaiUITypography::Apply(DescriptionText, TEXT("ui_body"));
	DescriptionText->SetVisibility(ESlateVisibility::Collapsed);
	BodyStack->AddChildToVerticalBox(DescriptionText);

	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiSpellCardWidget::SetSpellData(const UMordecaiSpellDataAsset* InSpellData)
{
	BoundSpellData = InSpellData;
	RefreshVisuals();
}

void UMordecaiSpellCardWidget::ClearSpell()
{
	BoundSpellData.Reset();
	RefreshVisuals();
}

void UMordecaiSpellCardWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiSpellCardWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (CardTagOverlay)
	{
		const FMordecaiUIPrimitiveSpec CardSpec = MordecaiSpellCardPrivate::MakeEnamelCardSpec(
			Colors, EMordecaiUIPrintDepth::Menu, Theme);
		FMordecaiUIPrimitiveBuilder::Apply(CardTagOverlay, CardSpec);
	}
	RefreshVisuals();
}

void UMordecaiSpellCardWidget::RefreshVisuals()
{
	using namespace MordecaiSpellCardPrivate;

	if (!WidgetTree)
	{
		return;
	}

	const float OutlineW = CurrentTheme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	// Undecided Icon & Description always remain collapsed (PM call 2026-12-08: do not add fields to UMordecaiSpellDataAsset).
	if (SpellIcon)
	{
		SpellIcon->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (DescriptionText)
	{
		DescriptionText->SetText(FText::GetEmpty());
		DescriptionText->SetVisibility(ESlateVisibility::Collapsed);
	}

	const UMordecaiSpellDataAsset* Spell = BoundSpellData.Get();
	if (!Spell)
	{
		if (CostPips) CostPips->ClearChildren();
		if (SpellBandText) SpellBandText->SetText(LOCTEXT("SpellBandEmpty", "SPELL"));
		if (SpellNameText) SpellNameText->SetText(FText::GetEmpty());
		if (SpellRoleText) SpellRoleText->SetText(LOCTEXT("DefaultSpellRole", "Spell"));
		if (StatList) StatList->ClearChildren();
		if (StatStripBorder) StatStripBorder->SetVisibility(ESlateVisibility::Collapsed);
		if (EffectList)
		{
			EffectList->ClearChildren();
			EffectList->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	// SpellBand & CostPips
	if (SpellBand)
	{
		SpellBand->SetBrush(MakeRoundedBrush(CurrentThemeColors.SpellPoints, 6.f, CurrentThemeColors.Ink, OutlineW));
	}

	const int32 Cost = FMath::Max(0, Spell->SpellPointCost);
	if (CostPips)
	{
		CostPips->ClearChildren();
		const int32 PipCount = FMath::Min(Cost, MaxVisualPips);
		for (int32 i = 0; i < PipCount; ++i)
		{
			USizeBox* PipSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			PipSize->SetWidthOverride(10.f);
			PipSize->SetHeightOverride(10.f);
			UBorder* Pip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Pip->SetBrush(MakeRoundedBrush(CurrentThemeColors.Enamel, 5.f, CurrentThemeColors.Ink, 1.5f));
			PipSize->SetContent(Pip);
			if (UHorizontalBoxSlot* PSlot = CostPips->AddChildToHorizontalBox(PipSize))
			{
				PSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
				PSlot->SetVerticalAlignment(VAlign_Center);
			}
		}
		CostPips->SetVisibility(PipCount > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (SpellBandText)
	{
		const FText BandText = Cost > 0
			? FText::Format(LOCTEXT("SpellBandCostFmt", "SPELL · {0} SP"), FText::AsNumber(Cost))
			: LOCTEXT("SpellBandFree", "SPELL · FREE");
		SpellBandText->SetText(BandText);
		SpellBandText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
	}

	// Name & Role ("Spell" fallback per PM call)
	if (SpellNameText)
	{
		const FText Name = !Spell->DisplayName.IsEmpty()
			? Spell->DisplayName
			: FText::FromName(Spell->SpellId);
		SpellNameText->SetText(Name);
		SpellNameText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}

	if (SpellRoleText)
	{
		SpellRoleText->SetText(LOCTEXT("DefaultSpellRole", "Spell"));
		SpellRoleText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
	}

	// StatList — strictly available static fields from UMordecaiSpellDataAsset (no live cooldown state)
	if (StatList && StatStripBorder)
	{
		StatList->ClearChildren();
		StatStripBorder->SetBrush(MakeRoundedBrush(CurrentThemeColors.EnamelShade, 6.f, CurrentThemeColors.Ink, 1.f));

		auto AddStatRow = [this](const FText& Label, const FText& Value)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

			UTextBlock* LText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			LText->SetText(Label);
			MordecaiUITypography::Apply(LText, TEXT("ui_label"));
			LText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
			if (UHorizontalBoxSlot* LSlot = Row->AddChildToHorizontalBox(LText))
			{
				FSlateChildSize LabelSize(ESlateSizeRule::Fill);
				LabelSize.Value = 0.42f;
				LSlot->SetSize(LabelSize);
				LSlot->SetHorizontalAlignment(HAlign_Left);
				LSlot->SetVerticalAlignment(VAlign_Center);
			}

			UTextBlock* VText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			VText->SetText(Value);
			VText->SetJustification(ETextJustify::Right);
			VText->SetAutoWrapText(true);
			MordecaiUITypography::Apply(VText, TEXT("num_s"));
			VText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
			if (UHorizontalBoxSlot* VSlot = Row->AddChildToHorizontalBox(VText))
			{
				FSlateChildSize ValSize(ESlateSizeRule::Fill);
				ValSize.Value = 0.58f;
				VSlot->SetSize(ValSize);
				VSlot->SetHorizontalAlignment(HAlign_Right);
				VSlot->SetVerticalAlignment(VAlign_Center);
				VSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
			}

			if (UVerticalBoxSlot* RSlot = StatList->AddChildToVerticalBox(Row))
			{
				RSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 2.f));
			}
		};

		AddStatRow(LOCTEXT("StatCost", "Cost"),
			Cost > 0
				? FText::Format(LOCTEXT("CostValFmt", "{0} SP"), FText::AsNumber(Cost))
				: LOCTEXT("CostFree", "Free"));

		AddStatRow(LOCTEXT("StatCooldown", "Cooldown"),
			Spell->CooldownDuration > 0.f
				? FText::FromString(FString::Printf(TEXT("%.1f s"), Spell->CooldownDuration))
				: LOCTEXT("CooldownNone", "None"));

		const float TotalCastTime = FMath::Max(0.f, Spell->WindupTime) + FMath::Max(0.f, Spell->CastTime);
		AddStatRow(LOCTEXT("StatCastTime", "Cast Time"),
			TotalCastTime > KINDA_SMALL_NUMBER
				? FText::FromString(FString::Printf(TEXT("%.2f s"), TotalCastTime))
				: LOCTEXT("CastInstant", "Instant"));

		FText TargetVal = FormatTargetingType(Spell->TargetingType);
		if (Spell->TargetingType != EMordecaiSpellTargetingType::Self && Spell->Range > 0.f)
		{
			TargetVal = FText::FromString(FString::Printf(TEXT("%s, %s"), *TargetVal.ToString(), *FormatMetersClean(Spell->Range)));
		}
		AddStatRow(LOCTEXT("StatTargeting", "Targeting"), TargetVal);

		AddStatRow(LOCTEXT("StatMovement", "Movement"), FormatMovementPolicy(Spell->MovementPolicy));

		if (Spell->BasePower > 0.f)
		{
			AddStatRow(LOCTEXT("StatBasePower", "Base Power"),
				FText::FromString(FString::Printf(TEXT("%.0f"), Spell->BasePower)));
		}

		if (Spell->BuffDuration > 0.f)
		{
			AddStatRow(LOCTEXT("StatDuration", "Duration"),
				FText::FromString(FString::Printf(TEXT("%.1f s"), Spell->BuffDuration)));
		}

		StatStripBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	// EffectList: only factual boolean from SpellDataAsset, no fabricated copy
	if (EffectList)
	{
		EffectList->ClearChildren();
		if (Spell->bInterruptible)
		{
			UTextBlock* IntLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			IntLine->SetText(LOCTEXT("InterruptibleNote", "Interruptible during windup"));
			MordecaiUITypography::Apply(IntLine, TEXT("ui_label"));
			IntLine->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
			EffectList->AddChildToVerticalBox(IntLine);
			EffectList->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			EffectList->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

#undef LOCTEXT_NAMESPACE
