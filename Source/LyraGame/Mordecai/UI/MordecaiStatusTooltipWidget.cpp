// Project Mordecai — Tin Tally Status Tooltip Widget (US-109)

#include "Mordecai/UI/MordecaiStatusTooltipWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiStatusTooltipWidget)

#define LOCTEXT_NAMESPACE "MordecaiStatusTooltip"

namespace MordecaiStatusTooltipPrivate
{
	constexpr float TooltipWidth = 340.f;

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

	static FLinearColor ResolveGlyphTint(FName Token, const FMordecaiUIThemeColors& Colors, bool bBuff)
	{
		if (bBuff || Token == TEXT("ink"))               return Colors.Ink;
		if (Token == TEXT("dmg-fire"))                   return Colors.DamageFire;
		if (Token == TEXT("dmg-frost"))                  return Colors.DamageFrost;
		if (Token == TEXT("dmg-lightning"))              return Colors.DamageLightning;
		if (Token == TEXT("dmg-poison"))                 return Colors.DamagePoison;
		if (Token == TEXT("dmg-corrosive"))              return Colors.DamageCorrosive;
		if (Token == TEXT("dmg-shadow-edge"))            return Colors.DamageShadowEdge;
		if (Token == TEXT("vital"))                      return Colors.Vital;
		if (Token == TEXT("danger-text"))                return Colors.DangerText;
		return Colors.Text;
	}
}

UMordecaiStatusTooltipWidget::UMordecaiStatusTooltipWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

FText UMordecaiStatusTooltipWidget::FormatKindLine(
	EMordecaiStatusDisplayPolarity Polarity,
	EMordecaiStatusEffectCategory Category)
{
	if (Polarity == EMordecaiStatusDisplayPolarity::Buff)
	{
		return LOCTEXT("KindBuff", "Buff");
	}

	switch (Category)
	{
	case EMordecaiStatusEffectCategory::DoT:           return LOCTEXT("KindDebuffDoT", "Debuff · Damage over time");
	case EMordecaiStatusEffectCategory::Control:       return LOCTEXT("KindDebuffControl", "Debuff · Control");
	case EMordecaiStatusEffectCategory::Environmental: return LOCTEXT("KindDebuffEnv", "Debuff · Environmental");
	case EMordecaiStatusEffectCategory::Debuff:
	default:                                           return LOCTEXT("KindDebuff", "Debuff");
	}
}

FString UMordecaiStatusTooltipWidget::ResolveGlyphTexturePath(FName GlyphName)
{
	if (GlyphName.IsNone())
	{
		return FString();
	}
	const FString Lower = GlyphName.ToString().ToLower();
	return FString::Printf(TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_%s.T_UI_Glyph_%s"), *Lower, *Lower);
}

void UMordecaiStatusTooltipWidget::NativeOnInitialized()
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

void UMordecaiStatusTooltipWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiStatusTooltipWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiStatusTooltipWidget::BuildDefaultLayout()
{
	using namespace MordecaiStatusTooltipPrivate;

	TooltipWidthBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StatusTooltipWidthBox"));
	TooltipWidthBox->SetWidthOverride(TooltipWidth);
	TooltipWidthBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = TooltipWidthBox;

	UVerticalBox* OuterStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatusTooltipOuterStack"));
	TooltipWidthBox->SetContent(OuterStack);

	// Raised top tab (Buff polarity)
	USizeBox* TopTabSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TopBuffTabSize"));
	TopTabSize->SetHeightOverride(6.f);
	TopBuffTab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TopBuffTab"));
	TopBuffTab->SetVisibility(ESlateVisibility::Collapsed);
	TopTabSize->SetContent(TopBuffTab);
	if (UVerticalBoxSlot* TopSlot = OuterStack->AddChildToVerticalBox(TopTabSize))
	{
		TopSlot->SetHorizontalAlignment(HAlign_Fill);
		TopSlot->SetPadding(FMargin(20.f, 0.f, 20.f, 0.f));
	}

	// Main tooltip body plate
	TooltipPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TooltipPlate"));
	TooltipPlate->SetPadding(FMargin(16.f, 14.f, 16.f, 14.f));
	if (UVerticalBoxSlot* PlateSlot = OuterStack->AddChildToVerticalBox(TooltipPlate))
	{
		PlateSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UVerticalBox* BodyStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatusTooltipBody"));
	TooltipPlate->SetContent(BodyStack);

	// Header row: TooltipGlyph + Name + Kind
	UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TooltipHeaderRow"));
	if (UVerticalBoxSlot* HSlot = BodyStack->AddChildToVerticalBox(HeaderRow))
	{
		HSlot->SetHorizontalAlignment(HAlign_Fill);
		HSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	USizeBox* GlyphBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TooltipGlyphSize"));
	GlyphBox->SetWidthOverride(28.f);
	GlyphBox->SetHeightOverride(28.f);
	TooltipGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TooltipGlyph"));
	GlyphBox->SetContent(TooltipGlyph);
	if (UHorizontalBoxSlot* GSlot = HeaderRow->AddChildToHorizontalBox(GlyphBox))
	{
		GSlot->SetVerticalAlignment(VAlign_Center);
		GSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	UVerticalBox* TitleCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TooltipTitleCol"));
	if (UHorizontalBoxSlot* TSlot = HeaderRow->AddChildToHorizontalBox(TitleCol))
	{
		TSlot->SetVerticalAlignment(VAlign_Center);
		TSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	TooltipNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TooltipNameText"));
	MordecaiUITypography::Apply(TooltipNameText, TEXT("ui_title"));
	TitleCol->AddChildToVerticalBox(TooltipNameText);

	TooltipKindText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TooltipKindText"));
	MordecaiUITypography::Apply(TooltipKindText, TEXT("ui_label"));
	TitleCol->AddChildToVerticalBox(TooltipKindText);

	// TaglineText — collapsed when no approved codex data exists (PM call 2026-12-08)
	TaglineText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TaglineText"));
	TaglineText->SetAutoWrapText(true);
	MordecaiUITypography::Apply(TaglineText, TEXT("ui_body"));
	TaglineText->SetVisibility(ESlateVisibility::Collapsed);
	BodyStack->AddChildToVerticalBox(TaglineText);

	// Duration + Stacks row
	UHorizontalBox* MetaRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TooltipMetaRow"));
	if (UVerticalBoxSlot* MSlot = BodyStack->AddChildToVerticalBox(MetaRow))
	{
		MSlot->SetHorizontalAlignment(HAlign_Fill);
		MSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}

	TimeLeftText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TimeLeftText"));
	MordecaiUITypography::Apply(TimeLeftText, TEXT("num_s"));
	if (UHorizontalBoxSlot* TimeSlot = MetaRow->AddChildToHorizontalBox(TimeLeftText))
	{
		TimeSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TimeSlot->SetVerticalAlignment(VAlign_Center);
	}

	StackPips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StackPips"));
	StackPips->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* PipsSlot = MetaRow->AddChildToHorizontalBox(StackPips))
	{
		PipsSlot->SetVerticalAlignment(VAlign_Center);
		PipsSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}

	// CounterplayText — collapsed per PM call 2026-12-08 (Bleeding's "X sec" must NOT ship)
	CounterplayText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CounterplayText"));
	CounterplayText->SetAutoWrapText(true);
	MordecaiUITypography::Apply(CounterplayText, TEXT("ui_label"));
	CounterplayText->SetVisibility(ESlateVisibility::Collapsed);
	BodyStack->AddChildToVerticalBox(CounterplayText);

	// Bottom accent strip (Debuff polarity)
	USizeBox* BottomSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BottomDebuffTeethSize"));
	BottomSize->SetHeightOverride(6.f);
	BottomDebuffTeeth = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BottomDebuffTeeth"));
	BottomDebuffTeeth->SetVisibility(ESlateVisibility::Collapsed);
	BottomSize->SetContent(BottomDebuffTeeth);
	if (UVerticalBoxSlot* BotSlot = OuterStack->AddChildToVerticalBox(BottomSize))
	{
		BotSlot->SetHorizontalAlignment(HAlign_Fill);
		BotSlot->SetPadding(FMargin(12.f, 0.f, 12.f, 0.f));
	}

	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiStatusTooltipWidget::SetStatus(FGameplayTag InStatusTag, float InRemainingSeconds, int32 InStackCount)
{
	BoundStatusTag = InStatusTag;
	RemainingSeconds = FMath::Max(0.f, InRemainingSeconds);
	StackCount = FMath::Max(0, InStackCount);
	RefreshVisuals();
}

void UMordecaiStatusTooltipWidget::ClearStatus()
{
	BoundStatusTag = FGameplayTag();
	RemainingSeconds = 0.f;
	StackCount = 0;
	bIsBuff = false;
	RefreshVisuals();
}

void UMordecaiStatusTooltipWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiStatusTooltipWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	RefreshVisuals();
}

void UMordecaiStatusTooltipWidget::RefreshVisuals()
{
	using namespace MordecaiStatusTooltipPrivate;

	if (!WidgetTree)
	{
		return;
	}

	// PM call 2026-12-08: DisplayName and remaining duration only; no codex tagline, no counterplay text.
	if (TaglineText)
	{
		TaglineText->SetText(FText::GetEmpty());
		TaglineText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CounterplayText)
	{
		CounterplayText->SetText(FText::GetEmpty());
		CounterplayText->SetVisibility(ESlateVisibility::Collapsed);
	}

	const FMordecaiStatusDisplayData* Row = BoundStatusTag.IsValid()
		? FindStatusEffectDisplayData(BoundStatusTag)
		: nullptr;
	if (!Row)
	{
		bIsBuff = false;
		if (TooltipNameText) TooltipNameText->SetText(FText::GetEmpty());
		if (TooltipKindText) TooltipKindText->SetText(FText::GetEmpty());
		if (TimeLeftText) TimeLeftText->SetVisibility(ESlateVisibility::Collapsed);
		if (StackPips)
		{
			StackPips->ClearChildren();
			StackPips->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (TopBuffTab) TopBuffTab->SetVisibility(ESlateVisibility::Collapsed);
		if (BottomDebuffTeeth) BottomDebuffTeeth->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	bIsBuff = (Row->DisplayPolarity == EMordecaiStatusDisplayPolarity::Buff);
	const EMordecaiStatusEffectCategory Category = Row->DisplaySortCategory;
	const float OutlineW = CurrentTheme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	const FLinearColor GroundColor = bIsBuff ? CurrentThemeColors.Enamel : CurrentThemeColors.Plate;
	const FLinearColor RimColor = bIsBuff ? CurrentThemeColors.Buff : CurrentThemeColors.Debuff;
	const FLinearColor PrimaryText = bIsBuff ? CurrentThemeColors.Ink : CurrentThemeColors.Text;
	const FLinearColor MutedText = bIsBuff
		? CurrentThemeColors.InkMuted
		: (CurrentTheme == EMordecaiUITheme::HighContrast ? CurrentThemeColors.Text : CurrentThemeColors.TextMuted);

	if (TooltipPlate)
	{
		TooltipPlate->SetBrush(MakeRoundedBrush(GroundColor, 8.f, RimColor, OutlineW));
	}

	if (TopBuffTab)
	{
		TopBuffTab->SetBrush(MakeRoundedBrush(CurrentThemeColors.Buff, 4.f, CurrentThemeColors.Ink, 1.f));
		TopBuffTab->SetVisibility(bIsBuff ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (BottomDebuffTeeth)
	{
		BottomDebuffTeeth->SetBrush(MakeRoundedBrush(CurrentThemeColors.Debuff, 3.f, CurrentThemeColors.Ink, 1.f));
		BottomDebuffTeeth->SetVisibility(bIsBuff ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	if (TooltipGlyph)
	{
		const FString GlyphPath = ResolveGlyphTexturePath(Row->GlyphName);
		if (UTexture2D* Tex = !GlyphPath.IsEmpty() ? Cast<UTexture2D>(FSoftObjectPath(GlyphPath).TryLoad()) : nullptr)
		{
			TooltipGlyph->SetBrushFromTexture(Tex, false);
			TooltipGlyph->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			TooltipGlyph->SetVisibility(ESlateVisibility::Collapsed);
		}
		TooltipGlyph->SetColorAndOpacity(ResolveGlyphTint(Row->GlyphColorToken, CurrentThemeColors, bIsBuff));
	}

	if (TooltipNameText)
	{
		TooltipNameText->SetText(Row->DisplayName);
		TooltipNameText->SetColorAndOpacity(FSlateColor(PrimaryText));
	}

	if (TooltipKindText)
	{
		TooltipKindText->SetText(FormatKindLine(Row->DisplayPolarity, Category));
		TooltipKindText->SetColorAndOpacity(FSlateColor(MutedText));
	}

	if (TimeLeftText)
	{
		if (RemainingSeconds > 0.f)
		{
			TimeLeftText->SetText(FText::FromString(FString::Printf(TEXT("%.1f s left"), RemainingSeconds)));
			TimeLeftText->SetColorAndOpacity(FSlateColor(PrimaryText));
			TimeLeftText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (!Row->FixedValueText.IsEmpty())
		{
			TimeLeftText->SetText(Row->FixedValueText);
			TimeLeftText->SetColorAndOpacity(FSlateColor(PrimaryText));
			TimeLeftText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			TimeLeftText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (StackPips)
	{
		StackPips->ClearChildren();
		if (Row->MaxVisibleStacks > 0 && StackCount > 0)
		{
			const int32 ClampedStacks = FMath::Clamp(StackCount, 0, Row->MaxVisibleStacks);
			for (int32 i = 0; i < Row->MaxVisibleStacks; ++i)
			{
				const bool bFilled = i < ClampedStacks;
				USizeBox* PipBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				PipBox->SetWidthOverride(10.f);
				PipBox->SetHeightOverride(10.f);
				UBorder* Pip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Pip->SetBrush(MakeRoundedBrush(
					bFilled ? RimColor : FLinearColor::Transparent,
					5.f,
					bFilled ? CurrentThemeColors.Ink : MutedText,
					1.5f));
				PipBox->SetContent(Pip);
				if (UHorizontalBoxSlot* PSlot = StackPips->AddChildToHorizontalBox(PipBox))
				{
					PSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
					PSlot->SetVerticalAlignment(VAlign_Center);
				}
			}
			StackPips->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			StackPips->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

#undef LOCTEXT_NAMESPACE
