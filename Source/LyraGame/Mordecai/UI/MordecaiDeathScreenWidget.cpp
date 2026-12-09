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
#include "Framework/Application/SlateApplication.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiDeathScreenWidget)

// ---------------------------------------------------------------------------
// SMordecaiCountdownRing & UMordecaiCountdownRingWidget
// ---------------------------------------------------------------------------

class SMordecaiCountdownRing : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMordecaiCountdownRing)
		: _Progress(1.f)
		, _Theme(EMordecaiUITheme::Diorama)
		, _Colors(FMordecaiUIThemeColors::MakeDiorama())
	{}
		SLATE_ARGUMENT(float, Progress)
		SLATE_ARGUMENT(EMordecaiUITheme, Theme)
		SLATE_ARGUMENT(FMordecaiUIThemeColors, Colors)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Progress = FMath::Clamp(InArgs._Progress, 0.f, 1.f);
		Theme = InArgs._Theme;
		Colors = InArgs._Colors;
	}

	void SetProgress(float InProgress)
	{
		const float Clamped = FMath::Clamp(InProgress, 0.f, 1.f);
		if (!FMath::IsNearlyEqual(Progress, Clamped, 1e-4f))
		{
			Progress = Clamped;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
	}

	void SetTheme(EMordecaiUITheme InTheme, const FMordecaiUIThemeColors& InColors)
	{
		Theme = InTheme;
		Colors = InColors;
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(132.f, 132.f);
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
		if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}

		const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		if (!WhiteBrush)
		{
			return LayerId;
		}
		const FSlateResourceHandle ResourceHandle =
			FSlateApplication::Get().GetRenderer()->GetResourceHandle(*WhiteBrush);

		const FVector2f Size = AllottedGeometry.GetLocalSize();
		const float Diameter = FMath::Min(Size.X, Size.Y);
		if (Diameter <= 2.f)
		{
			return LayerId;
		}

		const FVector2f Center(Size.X * 0.5f, Size.Y * 0.5f);
		const float OuterR = Diameter * 0.5f;
		const float Scale = Diameter / 132.f;
		const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();

		TArray<FSlateVertex> Verts;
		TArray<SlateIndex> Indices;
		Verts.Reserve(1024);
		Indices.Reserve(2048);

		auto AddDisc = [&Verts, &Indices, &Transform](
			const FVector2f& InCenter,
			float Radius,
			int32 Segments,
			const FLinearColor& LinearColor)
		{
			if (Radius <= 0.f || Segments < 3 || LinearColor.A <= 0.f)
			{
				return;
			}
			const FColor Col = LinearColor.ToFColor(true);
			const SlateIndex BaseIdx = static_cast<SlateIndex>(Verts.Num());
			Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, InCenter, FVector2f(0.5f, 0.5f), Col));
			for (int32 i = 0; i <= Segments; ++i)
			{
				const float Angle = (static_cast<float>(i) / static_cast<float>(Segments)) * UE_TWO_PI;
				const FVector2f Pt(InCenter.X + FMath::Cos(Angle) * Radius, InCenter.Y + FMath::Sin(Angle) * Radius);
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Pt, FVector2f(0.5f, 0.5f), Col));
			}
			for (int32 i = 0; i < Segments; ++i)
			{
				Indices.Add(BaseIdx);
				Indices.Add(BaseIdx + 1 + i);
				Indices.Add(BaseIdx + 2 + i);
			}
		};

		auto AddRingArc = [&Verts, &Indices, &Transform](
			const FVector2f& InCenter,
			float InnerR,
			float OuterRad,
			float StartRad,
			float EndRad,
			int32 Segments,
			const FLinearColor& LinearColor)
		{
			if (OuterRad <= InnerR || Segments < 1 || LinearColor.A <= 0.f)
			{
				return;
			}
			const FColor Col = LinearColor.ToFColor(true);
			const SlateIndex BaseIdx = static_cast<SlateIndex>(Verts.Num());
			for (int32 i = 0; i <= Segments; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(Segments);
				const float Angle = FMath::Lerp(StartRad, EndRad, T);
				const float C = FMath::Cos(Angle);
				const float S = FMath::Sin(Angle);
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform, FVector2f(InCenter.X + C * InnerR, InCenter.Y + S * InnerR), FVector2f(0.5f, 0.5f), Col));
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform, FVector2f(InCenter.X + C * OuterRad, InCenter.Y + S * OuterRad), FVector2f(0.5f, 0.5f), Col));
			}
			for (int32 i = 0; i < Segments; ++i)
			{
				const SlateIndex I0 = BaseIdx + i * 2;
				Indices.Add(I0);
				Indices.Add(I0 + 1);
				Indices.Add(I0 + 3);
				Indices.Add(I0);
				Indices.Add(I0 + 3);
				Indices.Add(I0 + 2);
			}
		};

		const bool bHC = Theme == EMordecaiUITheme::HighContrast;
		const float OuterOutlineW = (bHC ? 4.f : 3.f) * Scale;
		const float LipW = 2.f * Scale;
		const float BandW = 7.f * Scale;
		const float InnerInkW = 2.f * Scale;

		// 1. HUD print shadow (Colors.Ink, 4px drop)
		FLinearColor PrintCol = Colors.Ink;
		PrintCol.A = bHC ? 1.f : 0.55f;
		AddDisc(Center + FVector2f(0.f, 4.f * Scale), OuterR, 64, PrintCol);

		// 2. Outer 3px (4px HC) ink ring
		AddDisc(Center, OuterR, 64, Colors.Ink);

		// 3. 2px lip edge
		const float LipOuter = OuterR - OuterOutlineW;
		const float BandOuter = LipOuter - LipW;
		AddRingArc(Center, BandOuter, LipOuter, 0.f, UE_TWO_PI, 64, Colors.Lip);

		// 4. 7px progress band: well for spent, rim for remaining (12 o'clock clockwise, retreating anticlockwise)
		const float BandInner = BandOuter - BandW;
		AddRingArc(Center, BandInner, BandOuter, 0.f, UE_TWO_PI, 64, Colors.Well);
		if (Progress > 0.001f)
		{
			const float StartRad = -UE_HALF_PI;
			const float EndRad = StartRad + Progress * UE_TWO_PI;
			const int32 ArcSegs = FMath::Max(6, FMath::CeilToInt(64.f * Progress));
			AddRingArc(Center, BandInner, BandOuter, StartRad, EndRad, ArcSegs, Colors.Rim);
		}

		// 5. 2px inner ink ring + well center disc
		const float WellR = BandInner - InnerInkW;
		AddRingArc(Center, WellR, BandInner, 0.f, UE_TWO_PI, 64, Colors.Ink);
		AddDisc(Center, WellR, 64, Colors.Well);

		// 6. 2px dashed lip ring 18px in from outer edge
		const float DashOuter = FMath::Max(4.f, OuterR - 18.f * Scale);
		const float DashInner = FMath::Max(2.f, DashOuter - 2.f * Scale);
		constexpr int32 NumDashes = 24;
		const float Step = UE_TWO_PI / static_cast<float>(NumDashes);
		for (int32 i = 0; i < NumDashes; ++i)
		{
			const float A0 = -UE_HALF_PI + static_cast<float>(i) * Step;
			const float A1 = A0 + Step * 0.52f;
			AddRingArc(Center, DashInner, DashOuter, A0, A1, 2, Colors.Lip);
		}

		FSlateDrawElement::MakeCustomVerts(
			OutDrawElements,
			LayerId,
			ResourceHandle,
			Verts,
			Indices,
			nullptr,
			0,
			0);

		return LayerId;
	}

private:
	float Progress = 1.f;
	EMordecaiUITheme Theme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors Colors = FMordecaiUIThemeColors::MakeDiorama();
};

void UMordecaiCountdownRingWidget::SetProgress(float InProgress)
{
	Progress = FMath::Clamp(InProgress, 0.f, 1.f);
	if (MyRingWidget.IsValid())
	{
		MyRingWidget->SetProgress(Progress);
	}
}

void UMordecaiCountdownRingWidget::SetTheme(EMordecaiUITheme InTheme, const FMordecaiUIThemeColors& InColors)
{
	Theme = InTheme;
	Colors = InColors;
	if (MyRingWidget.IsValid())
	{
		MyRingWidget->SetTheme(Theme, Colors);
	}
}

void UMordecaiCountdownRingWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyRingWidget.Reset();
}

TSharedRef<SWidget> UMordecaiCountdownRingWidget::RebuildWidget()
{
	MyRingWidget = SNew(SMordecaiCountdownRing)
		.Progress(Progress)
		.Theme(Theme)
		.Colors(Colors);
	return MyRingWidget.ToSharedRef();
}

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

	CountdownRing = WidgetTree->ConstructWidget<UMordecaiCountdownRingWidget>(
		UMordecaiCountdownRingWidget::StaticClass(), TEXT("CountdownRing"));
	if (UOverlaySlot* RingSlot = SealOverlay->AddChildToOverlay(CountdownRing))
	{
		RingSlot->SetHorizontalAlignment(HAlign_Fill);
		RingSlot->SetVerticalAlignment(VAlign_Fill);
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
		FLinearColor DividerColor = Colors.Rim;
		DividerColor.A = 0.5f;
		DeathDivider->SetBrushColor(DividerColor);
	}

	if (CountdownRing)
	{
		CountdownRing->SetTheme(Theme, Colors);
		CountdownRing->SetProgress(GetCountdownProgress());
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
		KillCountText->SetColorAndOpacity(FSlateColor(Colors.Text));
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
	const UWorld* World = GetWorld();
	LastTickWorldTime = World ? World->GetTimeSeconds() : -1.0;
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
	const UWorld* World = GetWorld();
	if (World)
	{
		if (World->IsPaused())
		{
			LastTickWorldTime = World->GetTimeSeconds();
			return;
		}
		const double Now = World->GetTimeSeconds();
		const float Elapsed = (LastTickWorldTime >= 0.0)
			? FMath::Max(0.f, static_cast<float>(Now - LastTickWorldTime))
			: 0.f;
		LastTickWorldTime = Now;
		if (Elapsed > 0.f)
		{
			TickCountdown(Elapsed);
		}
		return;
	}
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

	if (CountdownRing)
	{
		CountdownRing->SetProgress(GetCountdownProgress());
	}
}
