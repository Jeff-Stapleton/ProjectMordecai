// Project Mordecai — Death Screen Widget (US-062 / US-109 Tin Tally World-voice restyle)

#include "Mordecai/UI/MordecaiDeathScreenWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiDeathScreenWidget)

namespace MordecaiDeathScreen
{
	static const TCHAR* const DeathMessage = TEXT("You Died");
	constexpr float PlateWidth = 600.f;
	constexpr float SealSize = 132.f;
	constexpr float CountdownBoxWidth = 72.f;
	constexpr float KillCountBoxWidth = 190.f;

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
}

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

UMordecaiDeathScreenWidget::UMordecaiDeathScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// GameAndMenu so respawn flow is not blocked by modal input capture
	InputConfig = ELyraWidgetInputMode::GameAndMenu;

	// Death is a menu-like overlay: release the gameplay cursor lock and show the normal cursor.
	// The combat HUD reapplies its gameplay lock when it becomes active after respawn.
	GameMouseCaptureMode = EMouseCaptureMode::NoCapture;
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UMordecaiDeathScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Pushed by class, the widget has no designer tree: build one, or the screen is blank (US-086)
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultContent();
	}

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiDeathScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiDeathScreenWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiDeathScreenWidget::BuildDefaultContent()
{
	using namespace MordecaiDeathScreen;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	// An overlay: clicks go through to the game view
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;

	// World-voice death veil (Colors.VeilDeath)
	BackgroundDim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BackgroundDim"));
	BackgroundDim->SetBrushColor(CurrentThemeColors.VeilDeath);
	if (UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(BackgroundDim))
	{
		DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		DimSlot->SetOffsets(FMargin(0.f));
	}

	// Centered 600px Tin Tally menu plate with Banner foe inlay mat
	USizeBox* PlateSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DeathPlateSize"));
	PlateSize->SetWidthOverride(PlateWidth);
	if (UCanvasPanelSlot* PlateSlot = Root->AddChildToCanvas(PlateSize))
	{
		PlateSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		PlateSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PlateSlot->SetAutoSize(true);
	}

	const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
		CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme);
	DeathPlateOverlay = FMordecaiUIPrimitiveBuilder::Build(WidgetTree, PlateSpec, TEXT("DeathPlateOverlay"));
	PlateSize->SetContent(DeathPlateOverlay);

	// Banner foe inlay mat: 2px lip outside, 36px left/right ends, 14px top/bottom rails, 2px ink inside
	InlayMatOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InlayMatOuter"));
	InlayMatOuter->SetPadding(FMargin(2.f));
	if (UOverlaySlot* MatOuterSlot = DeathPlateOverlay->AddChildToOverlay(InlayMatOuter))
	{
		MatOuterSlot->SetHorizontalAlignment(HAlign_Fill);
		MatOuterSlot->SetVerticalAlignment(VAlign_Fill);
		MatOuterSlot->SetPadding(FMargin(10.f));
	}

	InlayMatFill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InlayMatFill"));
	InlayMatFill->SetPadding(FMargin(36.f, 14.f, 36.f, 14.f));
	InlayMatOuter->SetContent(InlayMatFill);

	InnerPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
	InnerPanel->SetPadding(FMargin(32.f, 28.f, 32.f, 28.f));
	InlayMatFill->SetContent(InnerPanel);

	// Centered vertical stack: ONLY DeathText, CountdownText, KillCountText (no extra TextBlocks)
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MessageColumn"));
	InnerPanel->SetContent(Column);

	DeathText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DeathText"));
	DeathText->SetJustification(ETextJustify::Center);
	DeathText->SetTextTransformPolicy(ETextTransformPolicy::ToUpper);
	MordecaiUITypography::Apply(DeathText, TEXT("world_title"));
	DeathText->SetText(FText::FromString(DeathMessage));
	if (UVerticalBoxSlot* DeathSlot = Column->AddChildToVerticalBox(DeathText))
	{
		DeathSlot->SetHorizontalAlignment(HAlign_Center);
		DeathSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	// .tt-divider
	USizeBox* DividerSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DeathDividerSize"));
	DividerSize->SetWidthOverride(360.f);
	DividerSize->SetHeightOverride(2.f);
	DeathDivider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DeathDivider"));
	DividerSize->SetContent(DeathDivider);
	if (UVerticalBoxSlot* DivSlot = Column->AddChildToVerticalBox(DividerSize))
	{
		DivSlot->SetHorizontalAlignment(HAlign_Center);
		DivSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
	}

	// 132px circular seal countdown ring with progress band + inner ring + 72px CountdownText box
	CountdownSealSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CountdownSealSize"));
	CountdownSealSize->SetWidthOverride(SealSize);
	CountdownSealSize->SetHeightOverride(SealSize);
	if (UVerticalBoxSlot* SealSlot = Column->AddChildToVerticalBox(CountdownSealSize))
	{
		SealSlot->SetHorizontalAlignment(HAlign_Center);
		SealSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	}

	UOverlay* SealOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CountdownSealOverlay"));
	CountdownSealSize->SetContent(SealOverlay);

	CountdownRingOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CountdownRingOuter"));
	if (UOverlaySlot* OuterSlot = SealOverlay->AddChildToOverlay(CountdownRingOuter))
	{
		OuterSlot->SetHorizontalAlignment(HAlign_Fill);
		OuterSlot->SetVerticalAlignment(VAlign_Fill);
	}

	CountdownRingProgress = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CountdownRingProgress"));
	if (UOverlaySlot* ProgSlot = SealOverlay->AddChildToOverlay(CountdownRingProgress))
	{
		ProgSlot->SetHorizontalAlignment(HAlign_Fill);
		ProgSlot->SetVerticalAlignment(VAlign_Fill);
		ProgSlot->SetPadding(FMargin(6.f));
	}

	CountdownRingInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CountdownRingInner"));
	if (UOverlaySlot* InnerSlot = SealOverlay->AddChildToOverlay(CountdownRingInner))
	{
		InnerSlot->SetHorizontalAlignment(HAlign_Fill);
		InnerSlot->SetVerticalAlignment(VAlign_Fill);
		InnerSlot->SetPadding(FMargin(14.f));
	}

	USizeBox* CountdownBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CountdownBox"));
	CountdownBox->SetWidthOverride(CountdownBoxWidth);
	CountdownText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CountdownText"));
	CountdownText->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(CountdownText, TEXT("num_xl"));
	CountdownBox->SetContent(CountdownText);
	if (UOverlaySlot* CountSlot = SealOverlay->AddChildToOverlay(CountdownBox))
	{
		CountSlot->SetHorizontalAlignment(HAlign_Center);
		CountSlot->SetVerticalAlignment(VAlign_Center);
	}

	// KillCountText in 190px box
	USizeBox* KillBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("KillCountBox"));
	KillBox->SetWidthOverride(KillCountBoxWidth);
	KillCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("KillCountText"));
	KillCountText->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(KillCountText, TEXT("num_l"));
	KillBox->SetContent(KillCountText);
	if (UVerticalBoxSlot* KillSlot = Column->AddChildToVerticalBox(KillBox))
	{
		KillSlot->SetHorizontalAlignment(HAlign_Center);
	}

	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiDeathScreenWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiDeathScreenWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	using namespace MordecaiDeathScreen;

	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 2.f;

	if (BackgroundDim)
	{
		BackgroundDim->SetBrushColor(Colors.VeilDeath);
	}

	if (DeathPlateOverlay)
	{
		const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
			Colors, EMordecaiUIPrintDepth::Menu, Theme);
		FMordecaiUIPrimitiveBuilder::Apply(DeathPlateOverlay, PlateSpec);
	}

	if (InlayMatOuter)
	{
		InlayMatOuter->SetBrush(MakeRoundedBrush(FLinearColor::Transparent, 10.f, Colors.Lip, 2.f));
	}

	if (InlayMatFill)
	{
		InlayMatFill->SetBrush(MakeRoundedBrush(Colors.Foe, 8.f, Colors.Ink, OutlineW));
	}

	if (InnerPanel)
	{
		InnerPanel->SetBrush(MakeRoundedBrush(Colors.Plate, 8.f, Colors.Ink, OutlineW));
	}

	if (DeathDivider)
	{
		DeathDivider->SetBrushColor(Theme == EMordecaiUITheme::HighContrast ? Colors.Lip : Colors.Ink);
	}

	if (CountdownRingOuter)
	{
		CountdownRingOuter->SetBrush(MakeRoundedBrush(Colors.PlateRaised, SealSize * 0.5f, Colors.Ink, OutlineW + 1.f));
	}

	if (CountdownRingProgress)
	{
		const float Ratio = GetCountdownProgress();
		const FLinearColor RingColor = Ratio > 0.f ? Colors.Foe : Colors.Rim;
		CountdownRingProgress->SetBrush(MakeRoundedBrush(FLinearColor::Transparent, (SealSize - 12.f) * 0.5f, RingColor, 6.f));
	}

	if (CountdownRingInner)
	{
		CountdownRingInner->SetBrush(MakeRoundedBrush(Colors.Plate, (SealSize - 28.f) * 0.5f, Colors.Lip, 2.f));
	}

	if (DeathText)
	{
		DeathText->SetColorAndOpacity(FSlateColor(Colors.DangerText));
	}

	if (CountdownText)
	{
		CountdownText->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	if (KillCountText)
	{
		KillCountText->SetColorAndOpacity(FSlateColor(
			Theme == EMordecaiUITheme::HighContrast ? Colors.Text : Colors.TextMuted));
	}
}

// ---------------------------------------------------------------------------
// Static Helpers
// ---------------------------------------------------------------------------

FString UMordecaiDeathScreenWidget::FormatRespawnCountdown(float TimeRemaining)
{
	if (TimeRemaining <= 0.f)
	{
		return FString();
	}
	const int32 CeilSeconds = FMath::CeilToInt32(TimeRemaining);
	return FString::Printf(TEXT("%d"), CeilSeconds);
}

FString UMordecaiDeathScreenWidget::FormatKillCount(int32 Kills)
{
	return FString::Printf(TEXT("Kills: %d"), Kills);
}

// ---------------------------------------------------------------------------
// Instance Methods
// ---------------------------------------------------------------------------

void UMordecaiDeathScreenWidget::InitializeDeathScreen(float RespawnDelay, int32 KillCount)
{
	TotalRespawnTime = FMath::Max(0.f, RespawnDelay);
	RemainingRespawnTime = RespawnDelay;
	CachedKillCount = KillCount;

	if (DeathText)
	{
		DeathText->SetText(FText::FromString(MordecaiDeathScreen::DeathMessage));
	}

	if (KillCountText)
	{
		KillCountText->SetText(FText::FromString(FormatKillCount(CachedKillCount)));
	}

	UpdateCountdownDisplay();
}

float UMordecaiDeathScreenWidget::GetCountdownProgress() const
{
	if (TotalRespawnTime <= KINDA_SMALL_NUMBER)
	{
		return RemainingRespawnTime > 0.f ? 1.f : 0.f;
	}
	return FMath::Clamp(RemainingRespawnTime / TotalRespawnTime, 0.f, 1.f);
}

// ---------------------------------------------------------------------------
// Tick — countdown
// ---------------------------------------------------------------------------

void UMordecaiDeathScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickCountdown(InDeltaTime);
}

void UMordecaiDeathScreenWidget::TickCountdown(float DeltaSeconds)
{
	// The respawn is a world timer, which stops while the game is paused (the pause menu opens while dead): so does
	// the countdown, which Slate ticks on regardless
	const UWorld* World = GetWorld();
	if (RemainingRespawnTime <= 0.f || (World && World->IsPaused()))
	{
		return;
	}

	RemainingRespawnTime -= DeltaSeconds;
	UpdateCountdownDisplay();
}

void UMordecaiDeathScreenWidget::UpdateCountdownDisplay()
{
	if (CountdownText)
	{
		CountdownText->SetText(FText::FromString(FormatRespawnCountdown(RemainingRespawnTime)));
	}

	if (CountdownRingProgress)
	{
		const float Ratio = GetCountdownProgress();
		const FLinearColor RingColor = Ratio > 0.f ? CurrentThemeColors.Foe : CurrentThemeColors.Rim;
		CountdownRingProgress->SetBrush(MordecaiDeathScreen::MakeRoundedBrush(
			FLinearColor::Transparent,
			(MordecaiDeathScreen::SealSize - 12.f) * 0.5f,
			RingColor,
			6.f));
	}
}
