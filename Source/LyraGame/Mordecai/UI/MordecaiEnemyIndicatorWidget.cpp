// Project Mordecai — Tin Tally Enemy Tag Indicator Widget (US-064, US-092, US-110)

#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CapsuleComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiPostureSystem.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/StatusEffects/MordecaiStatusEffectTypes.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorComponent.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Styling/SlateBrush.h"
#include "UI/IndicatorSystem/IndicatorDescriptor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiEnemyIndicatorWidget)

namespace MordecaiEnemyTagPrivate
{
	static constexpr float TrailHoldSeconds = 0.35f;
	static constexpr float TrailDrainPerSecond = 1.f / 0.45f;
	static constexpr int32 MaxVisibleStatusTokens = 3;
	static constexpr float StatusTokenSizePx = 30.f;

	static const TCHAR* PatternFillMaterialPath =
		TEXT("/MordecaiCore/UI/TinTally/Materials/M_UI_PatternFill.M_UI_PatternFill");

	static const TCHAR* SummonGlyphPath =
		TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_summon.T_UI_Glyph_summon");

	static FSlateBrush MakeRoundedBrush(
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

	static FSlateBrush MakeAsymRoundedBrush(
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

	static FSlateBrush MakePillBrush(
		const FLinearColor& Fill,
		const FLinearColor& OutlineColor = FLinearColor::Transparent,
		float OutlineWidth = 0.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	static FSlateBrush MakeSolidBrush(const FLinearColor& Color)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.TintColor = FSlateColor(Color);
		return Brush;
	}

	static FSlateBrush MakeNoDrawBrush()
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		return Brush;
	}

	/**
	 * Rasterizes a 2x-supersampled swallowtail ribbon wing matching EnemyTag.css:23-29
	 * (notched V-tail at the outer edge, Ink border, Rim interior fill, transparent outside).
	 */
	static UTexture2D* CreateSwallowtailTexture(
		UObject* Outer,
		bool bLeftWing,
		const FLinearColor& FillColor,
		const FLinearColor& InkColor,
		float InkWidthPx)
	{
		constexpr int32 W = 48; // 24 design px @ 2x
		constexpr int32 H = 52; // 26 design px @ 2x
		UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->SRGB = true;
		Tex->Filter = TF_Bilinear;
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;

		const FColor FillPx = FillColor.ToFColor(true);
		const FColor InkPx = InkColor.ToFColor(true);
		const FColor ClearPx(0, 0, 0, 0);

		const float Wf = static_cast<float>(W);
		const float Hf = static_cast<float>(H);
		const float HalfH = Hf * 0.5f;
		const float NotchDepth = Wf * 0.44f;
		const float Border = FMath::Clamp(InkWidthPx * 2.f, 4.f, 10.f);
		const float NotchLen = FMath::Sqrt(NotchDepth * NotchDepth + HalfH * HalfH);
		const float EdgeNormalScale = NotchLen / FMath::Max(1.f, HalfH);

		FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
		FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		if (Pixels)
		{
			for (int32 y = 0; y < H; ++y)
			{
				const float py = static_cast<float>(y) + 0.5f;
				const float dyFromMid = FMath::Abs(py - HalfH);
				const float NotchX = NotchDepth * (1.f - dyFromMid / HalfH);
				for (int32 x = 0; x < W; ++x)
				{
					const float lx = bLeftWing ? (static_cast<float>(x) + 0.5f) : (Wf - (static_cast<float>(x) + 0.5f));
					if (lx < NotchX)
					{
						Pixels[y * W + x] = ClearPx;
						continue;
					}
					const float DistTop = py;
					const float DistBot = Hf - py;
					const float DistNotch = (lx - NotchX) / EdgeNormalScale;
					const float MinDist = FMath::Min3(DistTop, DistBot, DistNotch);
					Pixels[y * W + x] = (MinDist < Border) ? InkPx : FillPx;
				}
			}
			Mip.BulkData.Unlock();
		}
		Tex->UpdateResource();
		return Tex;
	}

	struct FSwallowtailCacheKey
	{
		bool bLeftWing = false;
		uint32 FillRGBA = 0;
		uint32 InkRGBA = 0;
		int32 InkWidthTenths = 30;

		bool operator==(const FSwallowtailCacheKey& Other) const
		{
			return bLeftWing == Other.bLeftWing
				&& FillRGBA == Other.FillRGBA
				&& InkRGBA == Other.InkRGBA
				&& InkWidthTenths == Other.InkWidthTenths;
		}
	};

	static uint32 GetTypeHash(const FSwallowtailCacheKey& Key)
	{
		uint32 H = ::GetTypeHash(Key.bLeftWing);
		H = HashCombine(H, ::GetTypeHash(Key.FillRGBA));
		H = HashCombine(H, ::GetTypeHash(Key.InkRGBA));
		return HashCombine(H, ::GetTypeHash(Key.InkWidthTenths));
	}

	static UTexture2D* GetOrCreateSwallowtailTexture(
		bool bLeftWing,
		const FLinearColor& FillColor,
		const FLinearColor& InkColor,
		float InkWidthPx)
	{
		static TMap<FSwallowtailCacheKey, TWeakObjectPtr<UTexture2D>> Cache;
		const FSwallowtailCacheKey Key{
			bLeftWing,
			FillColor.ToFColor(true).DWColor(),
			InkColor.ToFColor(true).DWColor(),
			FMath::RoundToInt(InkWidthPx * 10.f)
		};
		if (const TWeakObjectPtr<UTexture2D>* Found = Cache.Find(Key))
		{
			if (UTexture2D* Existing = Found->Get())
			{
				return Existing;
			}
		}
		UTexture2D* Created = CreateSwallowtailTexture(GetTransientPackage(), bLeftWing, FillColor, InkColor, InkWidthPx);
		if (Created)
		{
			Cache.Add(Key, Created);
		}
		return Created;
	}

	struct FCriticalBracketsCacheKey
	{
		uint32 GoodColor;
		uint32 InkColor;
		int32 InkWidthTenths;
		int32 WidthPx;
		int32 HeightPx;
		bool operator==(const FCriticalBracketsCacheKey& Other) const
		{
			return GoodColor == Other.GoodColor
				&& InkColor == Other.InkColor
				&& InkWidthTenths == Other.InkWidthTenths
				&& WidthPx == Other.WidthPx
				&& HeightPx == Other.HeightPx;
		}
	};

	static uint32 GetTypeHash(const FCriticalBracketsCacheKey& Key)
	{
		uint32 H = HashCombine(::GetTypeHash(Key.GoodColor), ::GetTypeHash(Key.InkColor));
		H = HashCombine(H, ::GetTypeHash(Key.InkWidthTenths));
		H = HashCombine(H, ::GetTypeHash(Key.WidthPx));
		return HashCombine(H, ::GetTypeHash(Key.HeightPx));
	}

	/**
	 * Rasterizes a 4-corner L-bracket overlay matching EnemyTag/README.md:19 and EnemyTag.css:79-86
	 * (four 20x20 px corners, 5 px Good strokes with a 2 px Ink edge, transparent interior)
	 * sized to frame the enemy's projected bounds + 12 px without distorting corner proportions.
	 */
	static UTexture2D* GetOrCreateCriticalBracketsTexture(
		const FLinearColor& GoodColor,
		const FLinearColor& InkColor,
		float InkWidthPx,
		float TargetWidthPx,
		float TargetHeightPx)
	{
		static TMap<FCriticalBracketsCacheKey, TWeakObjectPtr<UTexture2D>> Cache;
		const int32 QuantizedW = FMath::Clamp(FMath::RoundToInt(TargetWidthPx / 4.f) * 4, 48, 512);
		const int32 QuantizedH = FMath::Clamp(FMath::RoundToInt(TargetHeightPx / 4.f) * 4, 48, 512);
		const FCriticalBracketsCacheKey Key{
			GoodColor.ToFColor(true).DWColor(),
			InkColor.ToFColor(true).DWColor(),
			FMath::RoundToInt(InkWidthPx * 10.f),
			QuantizedW,
			QuantizedH
		};
		if (const TWeakObjectPtr<UTexture2D>* Found = Cache.Find(Key))
		{
			if (UTexture2D* Existing = Found->Get())
			{
				return Existing;
			}
		}

		// 2x supersampled for crisp corner edges matching the target bounds
		const int32 W = QuantizedW * 2;
		const int32 H = QuantizedH * 2;
		UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->SRGB = true;
		Tex->Filter = TF_Bilinear;
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;

		const FColor GoodPx = GoodColor.ToFColor(true);
		const FColor InkPx = InkColor.ToFColor(true);
		const FColor ClearPx(0, 0, 0, 0);

		const int32 InkPad = FMath::Clamp(FMath::RoundToInt(InkWidthPx), 2, 4);
		const int32 Border2x = InkPad * 2;
		const int32 ArmLen = 40;   // 20 px corner @ 2x
		const int32 ArmThick = 10; // 5 px stroke @ 2x

		FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
		FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		if (Pixels)
		{
			for (int32 y = 0; y < H; ++y)
			{
				const int32 fy = FMath::Min(y, H - 1 - y);
				for (int32 x = 0; x < W; ++x)
				{
					const int32 fx = FMath::Min(x, W - 1 - x);
					const bool bInGoodH = (fx >= Border2x && fx < Border2x + ArmLen && fy >= Border2x && fy < Border2x + ArmThick);
					const bool bInGoodV = (fx >= Border2x && fx < Border2x + ArmThick && fy >= Border2x && fy < Border2x + ArmLen);
					const bool bInInkH = (fx >= 0 && fx < Border2x + ArmLen + Border2x && fy >= 0 && fy < Border2x + ArmThick + Border2x);
					const bool bInInkV = (fx >= 0 && fx < Border2x + ArmThick + Border2x && fy >= 0 && fy < Border2x + ArmLen + Border2x);
					if (bInGoodH || bInGoodV)
					{
						Pixels[y * W + x] = GoodPx;
					}
					else if (bInInkH || bInInkV)
					{
						Pixels[y * W + x] = InkPx;
					}
					else
					{
						Pixels[y * W + x] = ClearPx;
					}
				}
			}
			Mip.BulkData.Unlock();
		}
		Tex->UpdateResource();
		Cache.Add(Key, Tex);
		return Tex;
	}

	static TArray<FGameplayTag> GetTrackedStatusTags()
	{
		return {
			MordecaiGameplayTags::Status_Burning,
			MordecaiGameplayTags::Status_Bleeding,
			MordecaiGameplayTags::Status_Poisoned,
			MordecaiGameplayTags::Status_Frostbitten,
			MordecaiGameplayTags::Status_Shocked,
			MordecaiGameplayTags::Status_Weakened,
			MordecaiGameplayTags::Status_Brittle,
			MordecaiGameplayTags::Status_Silenced,
			MordecaiGameplayTags::Status_Rooted,
			MordecaiGameplayTags::Status_Blinded,
			MordecaiGameplayTags::Status_Fear,
			MordecaiGameplayTags::Status_Cursed,
			MordecaiGameplayTags::Status_Exposed,
			MordecaiGameplayTags::Status_Corroded,
			MordecaiGameplayTags::Status_Drenched,
			MordecaiGameplayTags::Status_Focused,
		};
	}
}

// ---------------------------------------------------------------------------
// Static Color Constant (AC-064.8, AC-110.1 — Tin Tally Diorama Foe)
// ---------------------------------------------------------------------------

const FLinearColor UMordecaiEnemyIndicatorWidget::HealthColorRed =
	FMordecaiUIThemeColors::MakeDiorama().Foe;

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (!HealthProgressBar && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultContent();
	}
	RefreshThemeVisuals();
}

void UMordecaiEnemyIndicatorWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&UMordecaiEnemyIndicatorWidget::ApplyTheme);
}

void UMordecaiEnemyIndicatorWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	UnbindFromASC();
	Super::NativeDestruct();
}

void UMordecaiEnemyIndicatorWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (bFreezePreviewState)
	{
		return;
	}

	if (IsCriticalWindowActive())
	{
		UpdateProjectedCriticalBounds(MyGeometry);
	}

	const float TargetPercent = (CachedMaxHealth > 0.f)
		? FMath::Clamp(CachedHealth / CachedMaxHealth, 0.f, 1.f)
		: 0.f;

	if (TrailPercent > TargetPercent)
	{
		if (TrailHoldRemaining > 0.f)
		{
			TrailHoldRemaining = FMath::Max(0.f, TrailHoldRemaining - InDeltaTime);
		}
		else
		{
			TrailPercent = FMath::Max(
				TargetPercent,
				TrailPercent - MordecaiEnemyTagPrivate::TrailDrainPerSecond * InDeltaTime);
			if (HealthTrailBar)
			{
				HealthTrailBar->SetPercent(TrailPercent);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Native Tin Tally EnemyTag Layout (AC-110.1)
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorWidget::BuildDefaultContent()
{
	using namespace MordecaiEnemyTagPrivate;

	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("RootOverlay"));
	RootOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = RootOverlay;

	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	TagColumn = Root;
	if (UOverlaySlot* TagSlot = RootOverlay->AddChildToOverlay(Root))
	{
		TagSlot->SetHorizontalAlignment(HAlign_Center);
		TagSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	// --- Row 1: Optional Miniboss ribbon wings + Rounded NamePill (with TierMarks INSIDE) ---
	HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("HeaderRow"));
	if (UVerticalBoxSlot* HeaderSlot = Root->AddChildToVerticalBox(HeaderRow))
	{
		HeaderSlot->SetHorizontalAlignment(HAlign_Center);
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	USizeBox* LeftRibbonSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("MinibossRibbonLeftSize"));
	LeftRibbonSize->SetWidthOverride(24.f);
	LeftRibbonSize->SetHeightOverride(26.f);
	MinibossRibbonLeft = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("MinibossRibbonLeft"));
	MinibossRibbonLeft->SetVisibility(ESlateVisibility::Collapsed);
	LeftRibbonSize->SetContent(MinibossRibbonLeft);
	if (UHorizontalBoxSlot* LSlot = HeaderRow->AddChildToHorizontalBox(LeftRibbonSize))
	{
		LSlot->SetVerticalAlignment(VAlign_Center);
		LSlot->SetPadding(FMargin(0.f, 0.f, -6.f, 0.f));
	}

	NamePillInkBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("NamePillInkBorder"));
	NamePillInkBorder->SetPadding(FMargin(3.f, 3.f, 3.f, 6.f));
	NamePillInkBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* PillSlot = HeaderRow->AddChildToHorizontalBox(NamePillInkBorder))
	{
		PillSlot->SetHorizontalAlignment(HAlign_Center);
		PillSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* NamePillSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("NamePillSize"));
	NamePillSize->SetHeightOverride(32.f);
	NamePillInkBorder->SetContent(NamePillSize);

	NamePill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NamePill"));
	NamePill->SetPadding(FMargin(12.f, 2.f, 12.f, 2.f));
	NamePill->SetVisibility(ESlateVisibility::Collapsed);
	NamePillSize->SetContent(NamePill);

	NamePillRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("NamePillRow"));
	NamePill->SetContent(NamePillRow);

	// Tier diamonds / summon glyph live INSIDE NamePill, left of NameText (EnemyTag.css)
	TierMarks = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("TierMarks"));
	TierMarks->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* MarksSlot = NamePillRow->AddChildToHorizontalBox(TierMarks))
	{
		MarksSlot->SetHorizontalAlignment(HAlign_Center);
		MarksSlot->SetVerticalAlignment(VAlign_Center);
		MarksSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NameText"));
	NameText->SetText(FText::GetEmpty());
	MordecaiUITypography::Apply(NameText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* NameSlot = NamePillRow->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* RightRibbonSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("MinibossRibbonRightSize"));
	RightRibbonSize->SetWidthOverride(24.f);
	RightRibbonSize->SetHeightOverride(26.f);
	MinibossRibbonRight = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("MinibossRibbonRight"));
	MinibossRibbonRight->SetVisibility(ESlateVisibility::Collapsed);
	RightRibbonSize->SetContent(MinibossRibbonRight);
	if (UHorizontalBoxSlot* RSlot = HeaderRow->AddChildToHorizontalBox(RightRibbonSize))
	{
		RSlot->SetVerticalAlignment(VAlign_Center);
		RSlot->SetPadding(FMargin(-6.f, 0.f, 0.f, 0.f));
	}

	// --- Row 2: [FarTierMarks (Far LOD only)] + 150px/112px Dual-Edged Gauge (Health + Posture) ---
	UHorizontalBox* GaugeRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("GaugeRow"));
	if (UVerticalBoxSlot* GaugeRowSlot = Root->AddChildToVerticalBox(GaugeRow))
	{
		GaugeRowSlot->SetHorizontalAlignment(HAlign_Center);
	}

	FarTierMarks = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("FarTierMarks"));
	FarTierMarks->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* FarMarksSlot = GaugeRow->AddChildToHorizontalBox(FarTierMarks))
	{
		FarMarksSlot->SetVerticalAlignment(VAlign_Center);
		FarMarksSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	HealthBarSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("HealthBarSize"));
	HealthBarSize->SetWidthOverride(NearGaugeWidthPx);
	HealthBarSize->SetHeightOverride(34.f);
	if (UHorizontalBoxSlot* BarSlot = GaugeRow->AddChildToHorizontalBox(HealthBarSize))
	{
		BarSlot->SetVerticalAlignment(VAlign_Center);
	}

	UOverlay* GaugeOuterOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("GaugeOuterOverlay"));
	HealthBarSize->AddChild(GaugeOuterOverlay);

	GaugeInkBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GaugeInkBorder"));
	GaugeInkBorder->SetPadding(FMargin(3.f, 3.f, 3.f, 6.f));
	if (UOverlaySlot* InkSlot = GaugeOuterOverlay->AddChildToOverlay(GaugeInkBorder))
	{
		InkSlot->SetHorizontalAlignment(HAlign_Fill);
		InkSlot->SetVerticalAlignment(VAlign_Fill);
	}

	GaugeRimBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GaugeRimBorder"));
	GaugeRimBorder->SetPadding(FMargin(2.f));
	GaugeInkBorder->SetContent(GaugeRimBorder);

	GaugeInnerInk = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GaugeInnerInk"));
	GaugeInnerInk->SetPadding(FMargin(2.f));
	GaugeRimBorder->SetContent(GaugeInnerInk);

	GaugeWellBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GaugeWellBorder"));
	GaugeWellBorder->SetPadding(FMargin(0.f));
	GaugeInnerInk->SetContent(GaugeWellBorder);

	UVerticalBox* LanesBox = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("GaugeLanes"));
	GaugeWellBorder->SetContent(LanesBox);

	// Health lane (10px tall, 2px Lip well outline per EnemyTag.css:45 + _core.css:263): VitalTrail + Foe Fill + 25% Critical notch
	USizeBox* HealthLaneSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("HealthLaneSize"));
	HealthLaneSize->SetHeightOverride(10.f);
	if (UVerticalBoxSlot* HSlot = LanesBox->AddChildToVerticalBox(HealthLaneSize))
	{
		HSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	HealthLaneBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("HealthLaneBorder"));
	HealthLaneBorder->SetPadding(FMargin(2.f));
	HealthLaneSize->AddChild(HealthLaneBorder);

	UOverlay* HealthOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("HealthOverlay"));
	HealthLaneBorder->SetContent(HealthOverlay);

	HealthTrailBar = WidgetTree->ConstructWidget<UProgressBar>(
		UProgressBar::StaticClass(), TEXT("HealthTrailBar"));
	HealthTrailBar->SetPercent(1.0f);
	if (UOverlaySlot* TrailSlot = HealthOverlay->AddChildToOverlay(HealthTrailBar))
	{
		TrailSlot->SetHorizontalAlignment(HAlign_Fill);
		TrailSlot->SetVerticalAlignment(VAlign_Fill);
	}

	HealthProgressBar = WidgetTree->ConstructWidget<UProgressBar>(
		UProgressBar::StaticClass(), TEXT("HealthProgressBar"));
	HealthProgressBar->SetPercent(1.0f);
	HealthProgressBar->SetFillColorAndOpacity(HealthColorRed);
	if (UOverlaySlot* FillSlot = HealthOverlay->AddChildToOverlay(HealthProgressBar))
	{
		FillSlot->SetHorizontalAlignment(HAlign_Fill);
		FillSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 2px ink tick at 25% health
	CriticalNotch = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("CriticalNotch"));
	USizeBox* NotchBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("CriticalNotchBox"));
	NotchBox->SetWidthOverride(2.f);
	NotchBox->AddChild(CriticalNotch);
	if (UOverlaySlot* NotchSlot = HealthOverlay->AddChildToOverlay(NotchBox))
	{
		NotchSlot->SetHorizontalAlignment(HAlign_Left);
		NotchSlot->SetVerticalAlignment(VAlign_Fill);
		NotchSlot->SetPadding(FMargin(34.f, 0.f, 0.f, 0.f)); // 25% of 136px inner lane
	}

	// 2px ink gap between health and posture lanes
	LaneGap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LaneGap"));
	USizeBox* GapSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LaneGapSize"));
	GapSize->SetHeightOverride(2.f);
	GapSize->AddChild(LaneGap);
	if (UVerticalBoxSlot* GapSlot = LanesBox->AddChildToVerticalBox(GapSize))
	{
		GapSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	// Posture lane (5px tall, 1px Lip well outline; opens to 8px with diagonal stripes during PostureBroken / KnockedDown)
	PostureLaneSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("PostureLaneSize"));
	PostureLaneSize->SetHeightOverride(5.f);
	if (UVerticalBoxSlot* PSlot = LanesBox->AddChildToVerticalBox(PostureLaneSize))
	{
		PSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	PostureLaneBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("PostureLaneBorder"));
	PostureLaneBorder->SetPadding(FMargin(1.f));
	PostureLaneSize->AddChild(PostureLaneBorder);

	UOverlay* PostureOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("PostureOverlay"));
	PostureLaneBorder->SetContent(PostureOverlay);

	PostureProgressBar = WidgetTree->ConstructWidget<UProgressBar>(
		UProgressBar::StaticClass(), TEXT("PostureProgressBar"));
	PostureProgressBar->SetPercent(1.0f);
	if (UOverlaySlot* PBarSlot = PostureOverlay->AddChildToOverlay(PostureProgressBar))
	{
		PBarSlot->SetHorizontalAlignment(HAlign_Fill);
		PBarSlot->SetVerticalAlignment(VAlign_Fill);
	}

	PostureStripeOverlay = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("PostureStripeOverlay"));
	PostureStripeOverlay->SetVisibility(ESlateVisibility::Collapsed);
	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, PatternFillMaterialPath))
	{
		PostureStripeMID = UMaterialInstanceDynamic::Create(BaseMat, this);
		if (PostureStripeMID)
		{
			// T_UI_Hatch16 is natively +45 deg (/); rotating by PI/2 yields -45 deg (\) diagonal hatching
			// matching EnemyTag.css:51 instead of vertical ticks from +45 deg (PI/4).
			PostureStripeMID->SetScalarParameterValue(TEXT("Angle"), HALF_PI);
			PostureStripeMID->SetScalarParameterValue(TEXT("Period"), 10.f);
			PostureStripeMID->SetScalarParameterValue(TEXT("LineWidth"), 1.0f);
			PostureStripeOverlay->SetBrushFromMaterial(PostureStripeMID);
		}
	}
	if (UOverlaySlot* StripeSlot = PostureOverlay->AddChildToOverlay(PostureStripeOverlay))
	{
		StripeSlot->SetHorizontalAlignment(HAlign_Fill);
		StripeSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// --- Row 3: StateChip ("Broken" ui_label + "×1.5" monospace num_s / "Down" + "×2.0") ---
	StateChip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StateChip"));
	StateChip->SetPadding(FMargin(10.f, 3.f, 10.f, 3.f));
	StateChip->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* ChipSlot = Root->AddChildToVerticalBox(StateChip))
	{
		ChipSlot->SetHorizontalAlignment(HAlign_Center);
		ChipSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}

	UHorizontalBox* StateChipRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("StateChipRow"));
	StateChip->SetContent(StateChipRow);

	StateText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StateText"));
	StateText->SetText(FText::GetEmpty());
	MordecaiUITypography::Apply(StateText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* LabelSlot = StateChipRow->AddChildToHorizontalBox(StateText))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	StateMultiplierText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("StateMultiplierText"));
	StateMultiplierText->SetText(FText::GetEmpty());
	MordecaiUITypography::Apply(StateMultiplierText, TEXT("num_s"));
	{
		FSlateFontInfo MultFont = StateMultiplierText->GetFont();
		MultFont.TypefaceFontName = TEXT("Bold");
		StateMultiplierText->SetFont(MultFont);
	}
	if (UHorizontalBoxSlot* MultSlot = StateChipRow->AddChildToHorizontalBox(StateMultiplierText))
	{
		MultSlot->SetVerticalAlignment(VAlign_Center);
		MultSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	}

	// --- Row 4: StatusIconContainer (max 3 sorted 30px tokens + "+N" overflow) ---
	StatusIconContainer = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("StatusIconContainer"));
	if (UVerticalBoxSlot* IconSlot = Root->AddChildToVerticalBox(StatusIconContainer))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}

	// --- Critical window overlay anchored at bottom-centre of the tag (zero layout size impact) ---
	// CriticalBrackets frames the enemy's projected screen bounds + 12 px (EnemyTag README:19),
	// and RiposteTag sits to the right of the brackets, vertically centred (EnemyTag README:20).
	CriticalAnchorBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("CriticalAnchorBox"));
	CriticalAnchorBox->SetWidthOverride(0.f);
	CriticalAnchorBox->SetHeightOverride(0.f);
	CriticalAnchorBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UOverlaySlot* AnchorSlot = RootOverlay->AddChildToOverlay(CriticalAnchorBox))
	{
		AnchorSlot->SetHorizontalAlignment(HAlign_Center);
		AnchorSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	CriticalOverlayCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("CriticalOverlayCanvas"));
	CriticalOverlayCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	CriticalAnchorBox->SetContent(CriticalOverlayCanvas);

	UBorder* BracketsBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("CriticalBrackets"));
	BracketsBorder->SetVisibility(ESlateVisibility::Collapsed);
	CriticalBrackets = BracketsBorder;
	if (UCanvasPanelSlot* BracketSlot = CriticalOverlayCanvas->AddChildToCanvas(BracketsBorder))
	{
		BracketSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		BracketSlot->SetAutoSize(false);
	}

	// Riposte cue tag (plain rounded-rectangle Enamel tag, 40px high, Ink outline + rounded-square mouse/RT icon per EnemyTag.css:87)
	UBorder* RiposteBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("RiposteTag"));
	RiposteBorder->SetPadding(FMargin(4.f, 4.f, 12.f, 4.f));
	RiposteBorder->SetVisibility(ESlateVisibility::Collapsed);
	USizeBox* RiposteHeightBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("RiposteHeightBox"));
	RiposteHeightBox->SetHeightOverride(32.f);
	UHorizontalBox* RiposteRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("RiposteRow"));
	USizeBox* RiposteKeyBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("RiposteKeyBox"));
	RiposteKeyBox->SetWidthOverride(32.f);
	RiposteKeyBox->SetHeightOverride(32.f);
	RiposteKeycap = CreateWidget<UMordecaiKeycapWidget>(
		this, UMordecaiKeycapWidget::StaticClass(), TEXT("RiposteKeycap"));
	if (RiposteKeycap)
	{
		RiposteKeycap->SetAction(EMordecaiKeycapAction::LightAttack);
		RiposteKeyBox->SetContent(RiposteKeycap);
	}
	if (UHorizontalBoxSlot* KeySlot = RiposteRow->AddChildToHorizontalBox(RiposteKeyBox))
	{
		KeySlot->SetVerticalAlignment(VAlign_Center);
		KeySlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}
	RiposteText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("RiposteText"));
	RiposteText->SetText(FText::FromString(TEXT("Riposte")));
	MordecaiUITypography::Apply(RiposteText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* TextSlot = RiposteRow->AddChildToHorizontalBox(RiposteText))
	{
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}
	RiposteHeightBox->SetContent(RiposteRow);
	RiposteBorder->SetContent(RiposteHeightBox);
	RiposteTag = RiposteBorder;
	if (UCanvasPanelSlot* RiposteSlot = CriticalOverlayCanvas->AddChildToCanvas(RiposteBorder))
	{
		RiposteSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		RiposteSlot->SetAlignment(FVector2D(0.f, 0.5f));
		RiposteSlot->SetAutoSize(true);
	}

	ApplyCriticalWindowBounds(PreviewEnemyBounds);
}

// ---------------------------------------------------------------------------
// IIndicatorWidgetInterface (AC-064.5, AC-064.6, AC-110.1, AC-110.2)
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorWidget::BindIndicator_Implementation(UIndicatorDescriptor* Indicator)
{
	// Always clear prior bindings/tokens/trail first so a revived or recycled widget never
	// retains stale pre-death values (AC-110.2 / US-092 / #81).
	UnbindFromASC();

	if (!Indicator)
	{
		return;
	}

	UObject* DataObj = Indicator->GetDataObject();
	if (!DataObj)
	{
		return;
	}

	BoundEnemy = Cast<AActor>(DataObj);
	StaggerMultiplier = 1.5f;
	KnockDownMultiplier = 2.0f;

	if (AMordecaiEnemyCharacter* Enemy = Cast<AMordecaiEnemyCharacter>(DataObj))
	{
		EnemyTier = Enemy->EnemyTier;
		EnemyDisplayName = Enemy->EnemyDisplayName;
		bFreezePreviewState = false;

		if (UMordecaiPostureSystem* PostureSys = Enemy->GetPostureSystem())
		{
			StaggerMultiplier = PostureSys->StaggeredDamageMultiplier;
			KnockDownMultiplier = PostureSys->KnockDownDamageMultiplier;
		}

		if (UMordecaiEnemyIndicatorComponent* Comp =
			Enemy->FindComponentByClass<UMordecaiEnemyIndicatorComponent>())
		{
			BoundIndicatorComponent = Comp;
			bIsFarLOD = Comp->IsCurrentlyFar();
			Comp->RegisterBoundWidget(this);
		}
	}

	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(DataObj))
	{
		if (UAbilitySystemComponent* ASC = ASI->GetAbilitySystemComponent())
		{
			BindToASC(ASC);
		}
	}

	UpdateHeaderDisplay();
	UpdateHealthDisplay(/*bSnapTrail=*/true);
	UpdatePostureDisplay();
	RebuildStatusTokens();
	UpdateLODVisibility();
	RefreshThemeVisuals();
}

void UMordecaiEnemyIndicatorWidget::UnbindIndicator_Implementation(const UIndicatorDescriptor* Indicator)
{
	(void)Indicator;
	UnbindFromASC();
}

// ---------------------------------------------------------------------------
// ASC Binding
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorWidget::BindToASC(UAbilitySystemComponent* ASC)
{
	if (!ASC)
	{
		return;
	}

	BoundASC = ASC;

	ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute())
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnHealthChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetMaxHealthAttribute())
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnMaxHealthChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetPostureAttribute())
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnPostureChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetMaxPostureAttribute())
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnMaxPostureChanged);

	ASC->RegisterGameplayTagEvent(MordecaiGameplayTags::State_PostureBroken, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnPostureStateTagChanged);
	ASC->RegisterGameplayTagEvent(MordecaiGameplayTags::State_KnockedDown, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnPostureStateTagChanged);
	ASC->RegisterGameplayTagEvent(MordecaiGameplayTags::State_Parried, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnPostureStateTagChanged);

	bool bFound = false;
	CachedHealth = ASC->GetGameplayAttributeValue(UMordecaiAttributeSet::GetHealthAttribute(), bFound);
	if (!bFound) { CachedHealth = 0.f; }

	CachedMaxHealth = ASC->GetGameplayAttributeValue(UMordecaiAttributeSet::GetMaxHealthAttribute(), bFound);
	if (!bFound) { CachedMaxHealth = 0.f; }

	CachedPosture = ASC->GetGameplayAttributeValue(UMordecaiAttributeSet::GetPostureAttribute(), bFound);
	if (!bFound) { CachedPosture = 0.f; }

	CachedMaxPosture = ASC->GetGameplayAttributeValue(UMordecaiAttributeSet::GetMaxPostureAttribute(), bFound);
	if (!bFound) { CachedMaxPosture = 0.f; }

	bPostureBroken = ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken);
	bKnockedDown = ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_KnockedDown);
	bParried = ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Parried);

	ActiveStatusTags.Reset();
	for (const FGameplayTag& Tag : MordecaiEnemyTagPrivate::GetTrackedStatusTags())
	{
		ASC->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UMordecaiEnemyIndicatorWidget::OnStatusTagChanged);
		if (ASC->HasMatchingGameplayTag(Tag))
		{
			ActiveStatusTags.AddUnique(Tag);
		}
	}

	UpdateHealthDisplay(/*bSnapTrail=*/true);
	UpdatePostureDisplay();
	RebuildStatusTokens();
}

void UMordecaiEnemyIndicatorWidget::UnbindFromASC()
{
	if (UMordecaiEnemyIndicatorComponent* Comp = BoundIndicatorComponent.Get())
	{
		Comp->UnregisterBoundWidget(this);
	}
	BoundIndicatorComponent.Reset();

	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute())
			.RemoveAll(this);
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetMaxHealthAttribute())
			.RemoveAll(this);
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetPostureAttribute())
			.RemoveAll(this);
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetMaxPostureAttribute())
			.RemoveAll(this);

		ASC->RegisterGameplayTagEvent(MordecaiGameplayTags::State_PostureBroken, EGameplayTagEventType::NewOrRemoved)
			.RemoveAll(this);
		ASC->RegisterGameplayTagEvent(MordecaiGameplayTags::State_KnockedDown, EGameplayTagEventType::NewOrRemoved)
			.RemoveAll(this);
		ASC->RegisterGameplayTagEvent(MordecaiGameplayTags::State_Parried, EGameplayTagEventType::NewOrRemoved)
			.RemoveAll(this);

		for (const FGameplayTag& Tag : MordecaiEnemyTagPrivate::GetTrackedStatusTags())
		{
			ASC->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
				.RemoveAll(this);
		}
	}

	BoundASC.Reset();
	BoundEnemy.Reset();
	bPostureBroken = false;
	bKnockedDown = false;
	bParried = false;
	TrailHoldRemaining = 0.f;
	ActiveStatusTags.Reset();

	if (StatusIconContainer)
	{
		StatusIconContainer->ClearChildren();
	}
	if (StateChip)
	{
		StateChip->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CriticalBrackets)
	{
		CriticalBrackets->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (RiposteTag)
	{
		RiposteTag->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------
// Attribute & Tag Callbacks
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorWidget::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	const float OldPercent = (CachedMaxHealth > 0.f)
		? FMath::Clamp(CachedHealth / CachedMaxHealth, 0.f, 1.f)
		: 0.f;
	CachedHealth = Data.NewValue;
	const float NewPercent = (CachedMaxHealth > 0.f)
		? FMath::Clamp(CachedHealth / CachedMaxHealth, 0.f, 1.f)
		: 0.f;

	if (NewPercent < OldPercent)
	{
		TrailPercent = FMath::Max(TrailPercent, OldPercent);
		TrailHoldRemaining = MordecaiEnemyTagPrivate::TrailHoldSeconds;
	}
	else if (NewPercent >= OldPercent)
	{
		TrailPercent = NewPercent;
		TrailHoldRemaining = 0.f;
	}
	UpdateHealthDisplay(/*bSnapTrail=*/false);
}

void UMordecaiEnemyIndicatorWidget::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
	CachedMaxHealth = Data.NewValue;
	UpdateHealthDisplay(/*bSnapTrail=*/true);
}

void UMordecaiEnemyIndicatorWidget::OnPostureChanged(const FOnAttributeChangeData& Data)
{
	CachedPosture = Data.NewValue;
	UpdatePostureDisplay();
}

void UMordecaiEnemyIndicatorWidget::OnMaxPostureChanged(const FOnAttributeChangeData& Data)
{
	CachedMaxPosture = Data.NewValue;
	UpdatePostureDisplay();
}

void UMordecaiEnemyIndicatorWidget::OnPostureStateTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (Tag == MordecaiGameplayTags::State_PostureBroken)
	{
		bPostureBroken = NewCount > 0;
	}
	else if (Tag == MordecaiGameplayTags::State_KnockedDown)
	{
		bKnockedDown = NewCount > 0;
	}
	else if (Tag == MordecaiGameplayTags::State_Parried)
	{
		bParried = NewCount > 0;
	}
	UpdatePostureDisplay();
}

void UMordecaiEnemyIndicatorWidget::OnStatusTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		ActiveStatusTags.AddUnique(Tag);
	}
	else
	{
		ActiveStatusTags.Remove(Tag);
	}
	RebuildStatusTokens();
}

// ---------------------------------------------------------------------------
// Visual Updates
// ---------------------------------------------------------------------------

FLinearColor UMordecaiEnemyIndicatorWidget::CalcHealthBarColor(float /*HealthPercent*/)
{
	return HealthColorRed;
}

void UMordecaiEnemyIndicatorWidget::SetFarLOD(bool bInFarLOD)
{
	if (bIsFarLOD == bInFarLOD)
	{
		return;
	}
	bIsFarLOD = bInFarLOD;
	UpdateLODVisibility();
}

bool UMordecaiEnemyIndicatorWidget::IsCriticalBracketsVisible() const
{
	if (!CriticalBrackets)
	{
		return false;
	}
	const ESlateVisibility Vis = CriticalBrackets->GetVisibility();
	return Vis != ESlateVisibility::Collapsed && Vis != ESlateVisibility::Hidden;
}

bool UMordecaiEnemyIndicatorWidget::IsRiposteTagVisible() const
{
	if (!RiposteTag)
	{
		return false;
	}
	const ESlateVisibility Vis = RiposteTag->GetVisibility();
	return Vis != ESlateVisibility::Collapsed && Vis != ESlateVisibility::Hidden;
}

bool UMordecaiEnemyIndicatorWidget::IsTagColumnVisible() const
{
	if (!TagColumn)
	{
		return false;
	}
	const ESlateVisibility Vis = TagColumn->GetVisibility();
	return Vis != ESlateVisibility::Collapsed && Vis != ESlateVisibility::Hidden;
}

void UMordecaiEnemyIndicatorWidget::UpdateHealthDisplay(bool bSnapTrail)
{
	const float Percent = (CachedMaxHealth > 0.f)
		? FMath::Clamp(CachedHealth / CachedMaxHealth, 0.f, 1.f)
		: 0.f;

	if (bSnapTrail)
	{
		TrailPercent = Percent;
		TrailHoldRemaining = 0.f;
	}

	if (HealthProgressBar)
	{
		HealthProgressBar->SetPercent(Percent);
		HealthProgressBar->SetFillColorAndOpacity(CurrentThemeColors.Foe);
	}
	if (HealthTrailBar)
	{
		HealthTrailBar->SetPercent(FMath::Max(Percent, TrailPercent));
		HealthTrailBar->SetFillColorAndOpacity(CurrentThemeColors.VitalTrail);
	}
	UpdateCriticalWindowVisibility();
}

void UMordecaiEnemyIndicatorWidget::UpdatePostureDisplay()
{
	const float Percent = (CachedMaxPosture > 0.f)
		? FMath::Clamp(CachedPosture / CachedMaxPosture, 0.f, 1.f)
		: 0.f;
	const bool bVulnerable = bKnockedDown || bPostureBroken;
	const bool bHC = (CurrentTheme == EMordecaiUITheme::HighContrast);
	const float ExtraInkH = bHC ? 2.f : 0.f;

	if (PostureProgressBar)
	{
		PostureProgressBar->SetPercent(bVulnerable ? 0.f : Percent);
		PostureProgressBar->SetFillColorAndOpacity(CurrentThemeColors.Posture);
	}
	if (PostureLaneSize)
	{
		PostureLaneSize->SetHeightOverride(bVulnerable ? 8.f : 5.f);
	}
	if (PostureStripeOverlay)
	{
		PostureStripeOverlay->SetVisibility(
			(bVulnerable && !bIsFarLOD) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (StateChip)
	{
		const bool bShowChip = bVulnerable && !bIsFarLOD;
		StateChip->SetVisibility(bShowChip ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bShowChip)
		{
			const float Mult = bKnockedDown ? KnockDownMultiplier : StaggerMultiplier;
			if (StateText)
			{
				StateText->SetText(FText::FromString(bKnockedDown ? TEXT("Down") : TEXT("Broken")));
			}
			if (StateMultiplierText)
			{
				StateMultiplierText->SetText(FText::FromString(FString::Printf(TEXT("\u00D7%.1f"), Mult)));
			}
		}
	}
	if (HealthBarSize && !bIsFarLOD)
	{
		HealthBarSize->SetHeightOverride((bVulnerable ? 37.f : 34.f) + ExtraInkH);
	}
	UpdateCriticalWindowVisibility();
}

bool UMordecaiEnemyIndicatorWidget::IsCriticalWindowActive() const
{
	return (bPostureBroken || bKnockedDown || bParried)
		&& !bIsFarLOD
		&& (!bFreezePreviewState || bShowCriticalWindowInPreview);
}

void UMordecaiEnemyIndicatorWidget::UpdateCriticalWindowVisibility()
{
	const bool bShowCritWindow = IsCriticalWindowActive();
	const ESlateVisibility CritVis = bShowCritWindow
		? ESlateVisibility::HitTestInvisible
		: ESlateVisibility::Collapsed;
	if (CriticalBrackets)
	{
		CriticalBrackets->SetVisibility(CritVis);
	}
	if (RiposteTag)
	{
		RiposteTag->SetVisibility(CritVis);
	}
	if (bShowCritWindow)
	{
		if (bFreezePreviewState)
		{
			ApplyCriticalWindowBounds(PreviewEnemyBounds);
		}
		else
		{
			UpdateProjectedCriticalBounds(GetCachedGeometry());
		}
	}
}

void UMordecaiEnemyIndicatorWidget::SetPreviewEnemyBounds(const FBox2D& BoundsRelativeToAnchor)
{
	PreviewEnemyBounds = BoundsRelativeToAnchor;
	ApplyCriticalWindowBounds(PreviewEnemyBounds);
}

void UMordecaiEnemyIndicatorWidget::SetMarketingCritWindowOnly(bool bInCritWindowOnly)
{
	bMarketingCritWindowOnly = bInCritWindowOnly;
	if (TagColumn)
	{
		TagColumn->SetVisibility(bMarketingCritWindowOnly
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible);
	}
}

void UMordecaiEnemyIndicatorWidget::ApplyCriticalWindowBounds(
	const FBox2D& EnemyBoundsRelativeToAnchor,
	float PaddingLocalPx)
{
	const float Pad = FMath::Max(0.f, PaddingLocalPx);
	FVector2D BMin = EnemyBoundsRelativeToAnchor.Min - FVector2D(Pad, Pad);
	FVector2D BMax = EnemyBoundsRelativeToAnchor.Max + FVector2D(Pad, Pad);
	const FVector2D Center = (BMin + BMax) * 0.5f;
	const FVector2D Size(
		FMath::Max(48.f, BMax.X - BMin.X),
		FMath::Max(48.f, BMax.Y - BMin.Y));
	BMin = Center - Size * 0.5f;
	BMax = Center + Size * 0.5f;

	if (CriticalBrackets)
	{
		if (UCanvasPanelSlot* BracketSlot = Cast<UCanvasPanelSlot>(CriticalBrackets->Slot))
		{
			BracketSlot->SetPosition(BMin);
			BracketSlot->SetSize(Size);
		}
	}

	LastBracketsSizePx = Size;
	RefreshCriticalBracketsBrush(Size);

	if (RiposteTag)
	{
		if (UCanvasPanelSlot* RiposteSlot = Cast<UCanvasPanelSlot>(RiposteTag->Slot))
		{
			RiposteSlot->SetAlignment(FVector2D(0.f, 0.5f));
			RiposteSlot->SetPosition(FVector2D(BMax.X + RiposteTagGapPx, Center.Y));
		}
	}
}

bool UMordecaiEnemyIndicatorWidget::ComputeProjectedEnemyBoundsScreenRect(FBox2D& OutViewportRect) const
{
	const AActor* Enemy = BoundEnemy.Get();
	APlayerController* PC = GetOwningPlayer();
	if (!PC && Enemy && Enemy->GetWorld())
	{
		PC = Enemy->GetWorld()->GetFirstPlayerController();
	}
	if (!Enemy || !PC)
	{
		if (bFreezePreviewState && CriticalAnchorBox)
		{
			const FGeometry AnchorGeo = CriticalAnchorBox->GetCachedGeometry();
			if (AnchorGeo.Scale > KINDA_SMALL_NUMBER && GetCachedGeometry().GetLocalSize().SizeSquared() > 0.f)
			{
				const FVector2D AnchorAbsPos = FVector2D(AnchorGeo.GetAbsolutePosition());
				OutViewportRect = FBox2D(
					AnchorAbsPos + PreviewEnemyBounds.Min * AnchorGeo.Scale,
					AnchorAbsPos + PreviewEnemyBounds.Max * AnchorGeo.Scale);
				return true;
			}
		}
		return false;
	}

	FVector Origin = Enemy->GetActorLocation();
	FVector Extent(34.f, 34.f, 88.f);
	if (const ACharacter* Char = Cast<ACharacter>(Enemy))
	{
		if (const UCapsuleComponent* Capsule = Char->GetCapsuleComponent())
		{
			Origin = Capsule->GetComponentLocation();
			const float Radius = FMath::Max(Capsule->GetScaledCapsuleRadius(), 20.f);
			const float HalfHeight = FMath::Max(Capsule->GetScaledCapsuleHalfHeight(), 40.f);
			Extent = FVector(Radius, Radius, HalfHeight);
		}
	}
	else
	{
		FVector BoundsOrigin, BoundsExtent;
		Enemy->GetActorBounds(/*bOnlyCollidingComponents=*/true, BoundsOrigin, BoundsExtent);
		if (BoundsExtent.SizeSquared() > 1.f)
		{
			Origin = BoundsOrigin;
			Extent = BoundsExtent;
		}
	}

	FBox2D Projected(ForceInit);
	bool bAnyProjected = false;
	for (int32 CornerIdx = 0; CornerIdx < 8; ++CornerIdx)
	{
		const FVector Corner(
			Origin.X + ((CornerIdx & 1) ? Extent.X : -Extent.X),
			Origin.Y + ((CornerIdx & 2) ? Extent.Y : -Extent.Y),
			Origin.Z + ((CornerIdx & 4) ? Extent.Z : -Extent.Z));
		FVector2D ScreenPt;
		if (UGameplayStatics::ProjectWorldToScreen(PC, Corner, ScreenPt, /*bPlayerViewportRelative=*/true))
		{
			Projected += ScreenPt;
			bAnyProjected = true;
		}
	}
	if (!bAnyProjected || !Projected.bIsValid)
	{
		return false;
	}
	OutViewportRect = Projected;
	return true;
}

void UMordecaiEnemyIndicatorWidget::UpdateProjectedCriticalBounds(const FGeometry& MyGeometry)
{
	const AActor* Enemy = BoundEnemy.Get();
	APlayerController* PC = GetOwningPlayer();
	if (!PC && Enemy && Enemy->GetWorld())
	{
		PC = Enemy->GetWorld()->GetFirstPlayerController();
	}
	if (!Enemy || !PC)
	{
		return;
	}

	FBox2D EnemyViewportRect(ForceInit);
	if (!ComputeProjectedEnemyBoundsScreenRect(EnemyViewportRect))
	{
		return;
	}

	const float AnchorZOffset = BoundIndicatorComponent.IsValid()
		? BoundIndicatorComponent->IndicatorHeightOffset
		: 120.f;
	const USceneComponent* RootComp = Enemy->GetRootComponent();
	const FVector AnchorWorld = (RootComp ? RootComp->GetComponentLocation() : Enemy->GetActorLocation())
		+ FVector(0.f, 0.f, AnchorZOffset);
	FVector2D AnchorViewportPt;
	if (!UGameplayStatics::ProjectWorldToScreen(PC, AnchorWorld, AnchorViewportPt, /*bPlayerViewportRelative=*/true))
	{
		return;
	}

	const float Scale = (MyGeometry.Scale > KINDA_SMALL_NUMBER && MyGeometry.GetLocalSize().SizeSquared() > 0.f)
		? MyGeometry.Scale
		: FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);

	FVector2D ViewportSize(1920.f, 1080.f);
	if (const UWorld* World = GetWorld())
	{
		if (const UGameViewportClient* GVC = World->GetGameViewport())
		{
			GVC->GetViewportSize(ViewportSize);
		}
	}
	if (ViewportSize.Y <= KINDA_SMALL_NUMBER)
	{
		ViewportSize = FVector2D(1920.f, 1080.f);
	}
	const float PadViewportPx = ComputeScaledCriticalBracketsPaddingPx(ViewportSize.Y);
	const float PadLocalPx = PadViewportPx / Scale;

	const FBox2D RelBounds(
		(EnemyViewportRect.Min - AnchorViewportPt) / Scale,
		(EnemyViewportRect.Max - AnchorViewportPt) / Scale);
	ApplyCriticalWindowBounds(RelBounds, PadLocalPx);
}

void UMordecaiEnemyIndicatorWidget::RefreshCriticalBracketsBrush(const FVector2D& BracketsSizePx)
{
	using namespace MordecaiEnemyTagPrivate;

	if (UBorder* BracketsBorder = Cast<UBorder>(CriticalBrackets))
	{
		const float InkWidth = (CurrentTheme == EMordecaiUITheme::HighContrast) ? 3.f : 2.f;
		CriticalBracketsTex = GetOrCreateCriticalBracketsTexture(
			CurrentThemeColors.Good, CurrentThemeColors.Ink, InkWidth,
			BracketsSizePx.X, BracketsSizePx.Y);
		FSlateBrush BracketsBrush;
		BracketsBrush.SetResourceObject(CriticalBracketsTex);
		BracketsBrush.DrawAs = ESlateBrushDrawType::Image;
		BracketsBrush.ImageSize = BracketsSizePx;
		BracketsBorder->SetBrush(BracketsBrush);
	}
}

void UMordecaiEnemyIndicatorWidget::UpdateHeaderDisplay()
{
	using namespace MordecaiEnemyTagPrivate;

	auto PopulateMarks = [this](UHorizontalBox* TargetBox, bool bIncludeSummon)
	{
		if (!TargetBox || !WidgetTree)
		{
			return;
		}
		TargetBox->ClearChildren();
		if (bIncludeSummon && EnemyTier == EMordecaiEnemyTier::Summon)
		{
			UImage* SummonIcon = WidgetTree->ConstructWidget<UImage>(
				UImage::StaticClass(), NAME_None);
			FSlateBrush SummonBrush;
			SummonBrush.DrawAs = ESlateBrushDrawType::Image;
			SummonBrush.ImageSize = FVector2D(20.f, 20.f);
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, SummonGlyphPath))
			{
				SummonBrush.SetResourceObject(Tex);
			}
			SummonIcon->SetBrush(SummonBrush);
			SummonIcon->SetColorAndOpacity(CurrentThemeColors.TextMuted);
			if (UHorizontalBoxSlot* HSlot = TargetBox->AddChildToHorizontalBox(SummonIcon))
			{
				HSlot->SetVerticalAlignment(VAlign_Center);
			}
			TargetBox->SetVisibility(ESlateVisibility::HitTestInvisible);
			return;
		}

		int32 DiamondCount = 0;
		switch (EnemyTier)
		{
		case EMordecaiEnemyTier::Elite:    DiamondCount = 1; break;
		case EMordecaiEnemyTier::Champion: DiamondCount = 2; break;
		case EMordecaiEnemyTier::Miniboss: DiamondCount = 3; break;
		default:                           DiamondCount = 0; break;
		}
		for (int32 i = 0; i < DiamondCount; ++i)
		{
			USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Box->SetWidthOverride(11.f);
			Box->SetHeightOverride(11.f);
			UBorder* Diamond = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Diamond->SetBrush(MakeRoundedBrush(
				CurrentThemeColors.Good, 1.f, CurrentThemeColors.Ink, 2.f));
			Diamond->SetRenderTransformAngle(45.f);
			Box->AddChild(Diamond);
			if (UHorizontalBoxSlot* HSlot = TargetBox->AddChildToHorizontalBox(Box))
			{
				HSlot->SetVerticalAlignment(VAlign_Center);
				HSlot->SetPadding(FMargin(3.f, 0.f, 3.f, 0.f));
			}
		}
		TargetBox->SetVisibility(
			DiamondCount > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	};

	PopulateMarks(TierMarks, /*bIncludeSummon=*/true);
	if (FarTierMarks)
	{
		if (bIsFarLOD)
		{
			PopulateMarks(FarTierMarks, /*bIncludeSummon=*/false);
		}
		else
		{
			FarTierMarks->ClearChildren();
			FarTierMarks->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const bool bHasName = !EnemyDisplayName.IsEmpty();
	const bool bShowPill = !bIsFarLOD && (bHasName || EnemyTier != EMordecaiEnemyTier::Basic);
	if (NameText)
	{
		NameText->SetText(bHasName ? EnemyDisplayName : FText::GetEmpty());
		NameText->SetVisibility(bHasName ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (NamePillInkBorder)
	{
		NamePillInkBorder->SetVisibility(bShowPill ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (NamePill)
	{
		NamePill->SetVisibility(bShowPill ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	const bool bShowRibbon = !bIsFarLOD && (EnemyTier == EMordecaiEnemyTier::Miniboss);
	const ESlateVisibility RibbonVis = bShowRibbon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (MinibossRibbonLeft)
	{
		MinibossRibbonLeft->SetVisibility(RibbonVis);
	}
	if (MinibossRibbonRight)
	{
		MinibossRibbonRight->SetVisibility(RibbonVis);
	}
	if (HeaderRow)
	{
		HeaderRow->SetVisibility(bShowPill ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UMordecaiEnemyIndicatorWidget::UpdateLODVisibility()
{
	const bool bHC = (CurrentTheme == EMordecaiUITheme::HighContrast);
	const float ExtraInkH = bHC ? 2.f : 0.f;
	if (HealthBarSize)
	{
		HealthBarSize->SetWidthOverride(bIsFarLOD ? FarGaugeWidthPx : NearGaugeWidthPx);
		HealthBarSize->SetHeightOverride(
			(bIsFarLOD ? 27.f : ((bKnockedDown || bPostureBroken) ? 37.f : 34.f)) + ExtraInkH);
	}
	UpdateHeaderDisplay();
	if (LaneGap)
	{
		if (UWidget* GapParent = LaneGap->GetParent())
		{
			GapParent->SetVisibility(bIsFarLOD ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	}
	if (PostureLaneSize)
	{
		PostureLaneSize->SetVisibility(bIsFarLOD ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (PostureProgressBar)
	{
		PostureProgressBar->SetVisibility(bIsFarLOD ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (StatusIconContainer)
	{
		const bool bShowStatuses = !bIsFarLOD && ActiveStatusTags.Num() > 0;
		StatusIconContainer->SetVisibility(
			bShowStatuses ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	UpdateHealthDisplay(/*bSnapTrail=*/false);
	UpdatePostureDisplay();
}

int32 UMordecaiEnemyIndicatorWidget::GetStatusSortRank(const FGameplayTag& Tag)
{
	// Control > DoT > Debuff > Environmental > Buff
	switch (GetStatusEffectCategory(Tag))
	{
	case EMordecaiStatusEffectCategory::Control:       return 0;
	case EMordecaiStatusEffectCategory::DoT:           return 1;
	case EMordecaiStatusEffectCategory::Debuff:        return 2;
	case EMordecaiStatusEffectCategory::Environmental: return 3;
	case EMordecaiStatusEffectCategory::Buff:          return 4;
	default:                                           return 5;
	}
}

UTexture2D* UMordecaiEnemyIndicatorWidget::LoadStatusGlyphTexture(const FGameplayTag& Tag)
{
	if (const FMordecaiStatusDisplayData* Data = FindStatusEffectDisplayData(Tag))
	{
		if (!Data->GlyphName.IsNone())
		{
			const FString GlyphStr = Data->GlyphName.ToString();
			const FString AssetPath = FString::Printf(
				TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_%s.T_UI_Glyph_%s"),
				*GlyphStr, *GlyphStr);
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *AssetPath))
			{
				return Tex;
			}
		}
	}
	return nullptr;
}

void UMordecaiEnemyIndicatorWidget::RebuildStatusTokens()
{
	using namespace MordecaiEnemyTagPrivate;

	if (!StatusIconContainer || !WidgetTree)
	{
		return;
	}

	StatusIconContainer->ClearChildren();

	if (ActiveStatusTags.Num() == 0)
	{
		StatusIconContainer->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	TArray<FGameplayTag> SortedTags = ActiveStatusTags;
	SortedTags.Sort([](const FGameplayTag& A, const FGameplayTag& B)
	{
		const int32 RankA = GetStatusSortRank(A);
		const int32 RankB = GetStatusSortRank(B);
		if (RankA != RankB)
		{
			return RankA < RankB;
		}
		return A.GetTagName().LexicalLess(B.GetTagName());
	});

	const int32 VisibleCount = FMath::Min(SortedTags.Num(), MaxVisibleStatusTokens);
	const int32 OverflowCount = SortedTags.Num() - VisibleCount;
	const float InkWidth = (CurrentTheme == EMordecaiUITheme::HighContrast) ? 3.f : 2.f;

	for (int32 i = 0; i < VisibleCount; ++i)
	{
		const FGameplayTag& StatusTag = SortedTags[i];
		const bool bIsBuff = GetStatusEffectCategory(StatusTag) == EMordecaiStatusEffectCategory::Buff;

		USizeBox* DiscSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		DiscSize->SetWidthOverride(StatusTokenSizePx);
		DiscSize->SetHeightOverride(StatusTokenSizePx);

		UBorder* OuterDisc = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		OuterDisc->SetPadding(FMargin(2.f));
		OuterDisc->SetBrush(MakeRoundedBrush(
			bIsBuff ? CurrentThemeColors.Enamel : CurrentThemeColors.Plate,
			StatusTokenSizePx * 0.5f,
			bIsBuff ? CurrentThemeColors.Buff : CurrentThemeColors.Debuff,
			InkWidth));
		DiscSize->AddChild(OuterDisc);

		UImage* IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		UTexture2D* Tex = nullptr;
		if (const TSoftObjectPtr<UTexture2D>* OverrideTex = StatusIconMap.Find(StatusTag))
		{
			Tex = OverrideTex->LoadSynchronous();
		}
		if (!Tex)
		{
			Tex = LoadStatusGlyphTexture(StatusTag);
		}
		FSlateBrush IconBrush;
		IconBrush.DrawAs = ESlateBrushDrawType::Image;
		IconBrush.ImageSize = FVector2D(18.f, 18.f);
		if (Tex)
		{
			IconBrush.SetResourceObject(Tex);
		}
		IconImage->SetBrush(IconBrush);
		IconImage->SetColorAndOpacity(bIsBuff ? CurrentThemeColors.Ink : CurrentThemeColors.Text);
		OuterDisc->SetContent(IconImage);

		if (UHorizontalBoxSlot* HSlot = StatusIconContainer->AddChildToHorizontalBox(DiscSize))
		{
			HSlot->SetHorizontalAlignment(HAlign_Center);
			HSlot->SetVerticalAlignment(VAlign_Center);
			HSlot->SetPadding(FMargin(2.f, 0.f, 2.f, 0.f));
		}
	}

	if (OverflowCount > 0)
	{
		UBorder* OverflowChip = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), NAME_None);
		OverflowChip->SetPadding(FMargin(5.f, 2.f, 5.f, 2.f));
		OverflowChip->SetBrush(MakeRoundedBrush(
			CurrentThemeColors.Plate, 10.f, CurrentThemeColors.Ink, InkWidth));

		UTextBlock* OverflowText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), NAME_None);
		OverflowText->SetText(FText::FromString(FString::Printf(TEXT("+%d"), OverflowCount)));
		MordecaiUITypography::Apply(OverflowText, TEXT("ui_label"));
		OverflowText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
		OverflowChip->SetContent(OverflowText);

		if (UHorizontalBoxSlot* HSlot = StatusIconContainer->AddChildToHorizontalBox(OverflowChip))
		{
			HSlot->SetHorizontalAlignment(HAlign_Center);
			HSlot->SetVerticalAlignment(VAlign_Center);
			HSlot->SetPadding(FMargin(2.f, 0.f, 2.f, 0.f));
		}
	}

	StatusIconContainer->SetVisibility(
		bIsFarLOD ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UMordecaiEnemyIndicatorWidget::ApplyTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	RefreshThemeVisuals();
}

void UMordecaiEnemyIndicatorWidget::RefreshThemeVisuals()
{
	using namespace MordecaiEnemyTagPrivate;

	const float InkWidth = (CurrentTheme == EMordecaiUITheme::HighContrast) ? 4.f : 3.f;

	if (NamePillInkBorder)
	{
		NamePillInkBorder->SetPadding(FMargin(InkWidth, InkWidth, InkWidth, InkWidth + 3.f));
		NamePillInkBorder->SetBrush(MakeRoundedBrush(CurrentThemeColors.Ink, 19.f));
	}
	if (NamePill)
	{
		FLinearColor PillFill = CurrentThemeColors.Plate;
		FLinearColor TextColor = CurrentThemeColors.Text;
		if (EnemyTier == EMordecaiEnemyTier::Summon)
		{
			PillFill = FMath::Lerp(CurrentThemeColors.Plate, CurrentThemeColors.Rim, 0.18f);
			NamePill->SetPadding(FMargin(8.f, 2.f, 12.f, 2.f));
		}
		else
		{
			NamePill->SetPadding(FMargin(12.f, 2.f, 12.f, 2.f));
		}
		NamePill->SetBrush(MakeRoundedBrush(PillFill, 16.f, CurrentThemeColors.Rim, 2.f));
		if (NameText)
		{
			NameText->SetColorAndOpacity(FSlateColor(TextColor));
		}
	}
	if (MinibossRibbonLeft)
	{
		MinibossRibbonLeftTex = GetOrCreateSwallowtailTexture(
			/*bLeftWing=*/true, CurrentThemeColors.Rim, CurrentThemeColors.Ink, InkWidth);
		FSlateBrush LeftBrush;
		LeftBrush.SetResourceObject(MinibossRibbonLeftTex);
		LeftBrush.DrawAs = ESlateBrushDrawType::Image;
		LeftBrush.ImageSize = FVector2D(24.f, 26.f);
		MinibossRibbonLeft->SetBrush(LeftBrush);
	}
	if (MinibossRibbonRight)
	{
		MinibossRibbonRightTex = GetOrCreateSwallowtailTexture(
			/*bLeftWing=*/false, CurrentThemeColors.Rim, CurrentThemeColors.Ink, InkWidth);
		FSlateBrush RightBrush;
		RightBrush.SetResourceObject(MinibossRibbonRightTex);
		RightBrush.DrawAs = ESlateBrushDrawType::Image;
		RightBrush.ImageSize = FVector2D(24.f, 26.f);
		MinibossRibbonRight->SetBrush(RightBrush);
	}

	if (GaugeInkBorder)
	{
		GaugeInkBorder->SetPadding(FMargin(InkWidth, InkWidth, InkWidth, InkWidth + 3.f));
		GaugeInkBorder->SetBrush(MakeRoundedBrush(CurrentThemeColors.Ink, 10.f));
	}
	if (GaugeRimBorder)
	{
		GaugeRimBorder->SetPadding(FMargin(2.f));
		GaugeRimBorder->SetBrush(MakeRoundedBrush(CurrentThemeColors.Ink, 8.f, CurrentThemeColors.Rim, 2.f));
	}
	if (GaugeInnerInk)
	{
		GaugeInnerInk->SetPadding(FMargin(2.f));
		GaugeInnerInk->SetBrush(MakeRoundedBrush(CurrentThemeColors.Ink, 6.f));
	}
	if (GaugeWellBorder)
	{
		GaugeWellBorder->SetBrush(MakeSolidBrush(CurrentThemeColors.Ink));
	}
	if (HealthLaneBorder)
	{
		HealthLaneBorder->SetPadding(FMargin(2.f));
		HealthLaneBorder->SetBrush(MakeRoundedBrush(
			CurrentThemeColors.Well, 4.f, CurrentThemeColors.Lip, 2.f));
	}
	if (PostureLaneBorder)
	{
		PostureLaneBorder->SetPadding(FMargin(1.f));
		PostureLaneBorder->SetBrush(MakeRoundedBrush(
			CurrentThemeColors.Well, 2.f, CurrentThemeColors.Lip, 1.f));
	}
	if (HealthTrailBar)
	{
		FProgressBarStyle Style = HealthTrailBar->GetWidgetStyle();
		Style.BackgroundImage = MakeSolidBrush(FLinearColor::Transparent);
		Style.FillImage = MakeSolidBrush(FLinearColor::White);
		HealthTrailBar->SetWidgetStyle(Style);
		HealthTrailBar->SetFillColorAndOpacity(CurrentThemeColors.VitalTrail);
	}
	if (HealthProgressBar)
	{
		FProgressBarStyle Style = HealthProgressBar->GetWidgetStyle();
		Style.BackgroundImage = MakeSolidBrush(FLinearColor::Transparent);
		Style.FillImage = MakeSolidBrush(FLinearColor::White);
		HealthProgressBar->SetWidgetStyle(Style);
		HealthProgressBar->SetFillColorAndOpacity(CurrentThemeColors.Foe);
	}
	if (CriticalNotch)
	{
		CriticalNotch->SetBrush(MakeSolidBrush(CurrentThemeColors.Ink));
	}
	RefreshCriticalBracketsBrush(LastBracketsSizePx);
	if (LaneGap)
	{
		LaneGap->SetBrush(MakeSolidBrush(CurrentThemeColors.Ink));
	}
	if (PostureProgressBar)
	{
		FProgressBarStyle Style = PostureProgressBar->GetWidgetStyle();
		Style.BackgroundImage = MakeSolidBrush(FLinearColor::Transparent);
		Style.FillImage = MakeSolidBrush(FLinearColor::White);
		PostureProgressBar->SetWidgetStyle(Style);
		PostureProgressBar->SetFillColorAndOpacity(CurrentThemeColors.Posture);
	}
	if (PostureStripeMID)
	{
		PostureStripeMID->SetVectorParameterValue(TEXT("Base"), CurrentThemeColors.Good);
		PostureStripeMID->SetVectorParameterValue(TEXT("Line"), CurrentThemeColors.Ink);
	}
	if (StateChip)
	{
		StateChip->SetBrush(MakePillBrush(
			CurrentThemeColors.Good, CurrentThemeColors.Ink, InkWidth));
	}
	if (StateText)
	{
		StateText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}
	if (StateMultiplierText)
	{
		StateMultiplierText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}
	if (UBorder* RiposteBorder = Cast<UBorder>(RiposteTag))
	{
		RiposteBorder->SetBrush(MakeAsymRoundedBrush(
			CurrentThemeColors.Enamel, FVector4(4.f, 10.f, 10.f, 4.f), CurrentThemeColors.Ink, InkWidth));
	}
	if (RiposteKeycap)
	{
		RiposteKeycap->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
	}
	if (RiposteText)
	{
		RiposteText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	}

	UpdateHeaderDisplay();
	RebuildStatusTokens();
}

void UMordecaiEnemyIndicatorWidget::ConfigurePreviewState(
	EMordecaiEnemyTier InTier,
	const FText& InDisplayName,
	float InHealthPercent,
	float InTrailPercent,
	float InPosturePercent,
	bool bInPostureBroken,
	bool bInKnockedDown,
	const TArray<FGameplayTag>& InStatuses,
	bool bInFarLOD,
	EMordecaiUITheme InTheme,
	bool bInShowCriticalWindow,
	bool bInParried)
{
	CurrentTheme = InTheme;
	CurrentThemeColors = (InTheme == EMordecaiUITheme::HighContrast)
		? FMordecaiUIThemeColors::MakeHighContrast()
		: FMordecaiUIThemeColors::MakeDiorama();

	EnemyTier = InTier;
	EnemyDisplayName = InDisplayName;
	CachedMaxHealth = 100.f;
	CachedHealth = FMath::Clamp(InHealthPercent, 0.f, 1.f) * 100.f;
	TrailPercent = FMath::Clamp(InTrailPercent, 0.f, 1.f);
	TrailHoldRemaining = 0.f;
	CachedMaxPosture = 100.f;
	CachedPosture = FMath::Clamp(InPosturePercent, 0.f, 1.f) * 100.f;
	bPostureBroken = bInPostureBroken;
	bKnockedDown = bInKnockedDown;
	bParried = bInParried;
	bIsFarLOD = bInFarLOD;
	bFreezePreviewState = true;
	bShowCriticalWindowInPreview = bInShowCriticalWindow;
	ActiveStatusTags = InStatuses;

	if (RiposteKeycap)
	{
		RiposteKeycap->SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily::KeyboardMouse);
	}

	UpdateHeaderDisplay();
	UpdateHealthDisplay(/*bSnapTrail=*/false);
	UpdatePostureDisplay();
	RebuildStatusTokens();
	UpdateLODVisibility();
	RefreshThemeVisuals();
}
