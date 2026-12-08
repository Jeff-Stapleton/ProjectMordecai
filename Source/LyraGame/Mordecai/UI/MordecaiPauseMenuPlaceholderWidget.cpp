// Project Mordecai — Pause Menu Placeholder Widget (US-069, US-108 .tt-empty style)

#include "Mordecai/UI/MordecaiPauseMenuPlaceholderWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiPauseMenuPlaceholderWidget)

UMordecaiPauseMenuPlaceholderWidget::UMordecaiPauseMenuPlaceholderWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UMordecaiPauseMenuPlaceholderWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultContent();
	}
}

void UMordecaiPauseMenuPlaceholderWidget::NativeConstruct()
{
	Super::NativeConstruct();

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&UMordecaiPauseMenuPlaceholderWidget::ApplyTheme);
}

void UMordecaiPauseMenuPlaceholderWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiPauseMenuPlaceholderWidget::BuildDefaultContent()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// Single Tin Tally enamel-tag empty state (.tt-empty, D8): enamel fill, ink text, no eyelet/dot.
	EmptyStateTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EmptyStateTag"));
	EmptyStateTag->SetPadding(FMargin(28.f, 14.f, 28.f, 14.f));
	if (UOverlaySlot* TagSlot = Root->AddChildToOverlay(EmptyStateTag))
	{
		TagSlot->SetHorizontalAlignment(HAlign_Center);
		TagSlot->SetVerticalAlignment(VAlign_Center);
	}

	PlaceholderText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PlaceholderText"));
	PlaceholderText->SetText(FText::FromString(TEXT("Coming Soon")));
	PlaceholderText->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(PlaceholderText, TEXT("ui_title"));
	EmptyStateTag->SetContent(PlaceholderText);

	if (UMordecaiUIThemeSubsystem* ThemeSubsystem = UMordecaiUIThemeSubsystem::ResolveForWidget(this))
	{
		ApplyTheme(ThemeSubsystem->GetActiveTheme(), ThemeSubsystem->GetActiveColors());
	}
	else
	{
		ApplyTheme(EMordecaiUITheme::Diorama, FMordecaiUIThemeColors::MakeDiorama());
	}
}

void UMordecaiPauseMenuPlaceholderWidget::ApplyTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	if (EmptyStateTag)
	{
		const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
		FSlateBrush TagBrush;
		TagBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
		TagBrush.TintColor = FSlateColor(FLinearColor::White);
		TagBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(10.f), FSlateColor(Colors.Ink), OutlineW);
		EmptyStateTag->SetBrush(TagBrush);
		EmptyStateTag->SetBrushColor(Colors.Enamel);
	}

	if (PlaceholderText)
	{
		PlaceholderText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}
}
