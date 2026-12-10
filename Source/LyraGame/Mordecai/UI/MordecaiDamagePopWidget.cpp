// Project Mordecai — Tin Tally Damage Number Pop Widget (US-110)

#include "Mordecai/UI/MordecaiDamagePopWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Styling/SlateBrush.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiDamagePopWidget)

namespace MordecaiDamagePopPrivate
{
	static const TCHAR* CritStarburstPath =
		TEXT("/MordecaiCore/UI/TinTally/Textures/Badges/T_UI_Badge_FeatLegendary.T_UI_Badge_FeatLegendary");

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
	static UTexture2D* CreateTwelvePointStarburstTexture(UObject* Outer)
	{
		constexpr int32 Size = 192; // 96 design px @ 2x
		UTexture2D* Tex = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->SRGB = true;
		Tex->Filter = TF_Bilinear;
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;

		constexpr int32 NumSpikes = 12;
		const float Half = static_cast<float>(Size) * 0.5f;
		const float OuterR = Half - 2.f;
		const float InnerR = OuterR * 0.62f;
		const float Sector = TWO_PI / static_cast<float>(NumSpikes);
		const float HalfSector = Sector * 0.5f;

		FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
		FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		if (Pixels)
		{
			for (int32 y = 0; y < Size; ++y)
			{
				const float dy = (static_cast<float>(y) + 0.5f) - Half;
				for (int32 x = 0; x < Size; ++x)
				{
					const float dx = (static_cast<float>(x) + 0.5f) - Half;
					const float R = FMath::Sqrt(dx * dx + dy * dy);
					float Angle = FMath::Atan2(dy, dx) + HALF_PI; // spike 0 points straight up
					if (Angle < 0.f)
					{
						Angle += TWO_PI;
					}
					const float Local = FMath::Fmod(Angle, Sector);
					const float Phi = FMath::Abs(Local - HalfSector); // 0 at valley, HalfSector at peak
					// Exact straight-edge polar equation between inner vertex (InnerR, 0) and outer vertex (OuterR, HalfSector)
					const float EdgeR = (InnerR * OuterR * FMath::Sin(HalfSector))
						/ FMath::Max(1e-4f, InnerR * FMath::Sin(Phi) + OuterR * FMath::Sin(HalfSector - Phi));
					const float Coverage = FMath::Clamp(EdgeR - R + 0.5f, 0.f, 1.f);
					const uint8 Alpha = static_cast<uint8>(FMath::RoundToInt(Coverage * 255.f));
					Pixels[y * Size + x] = FColor(255, 255, 255, Alpha);
				}
			}
			Mip.BulkData.Unlock();
		}
		Tex->UpdateResource();
		return Tex;
	}

	static UTexture2D* GetOrCreateSharedStarburstTexture()
	{
		static TWeakObjectPtr<UTexture2D> CachedStarburst;
		if (UTexture2D* Existing = CachedStarburst.Get())
		{
			return Existing;
		}
		UTexture2D* Created = CreateTwelvePointStarburstTexture(GetTransientPackage());
		if (Created)
		{
			CachedStarburst = Created;
		}
		return Created;
	}
}

void UMordecaiDamagePopWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::Collapsed);

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultContent();
	}
}

void UMordecaiDamagePopWidget::BuildDefaultContent()
{
	RootRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("DamagePopRow"));
	RootRow->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = RootRow;

	// --- Digits + Optional Starburst + Optional Halo ---
	DigitsOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("DigitsOverlay"));
	if (UHorizontalBoxSlot* RowSlot = RootRow->AddChildToHorizontalBox(DigitsOverlay))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Center);
		RowSlot->SetVerticalAlignment(VAlign_Center);
	}

	BurstContainer = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("BurstContainer"));
	BurstContainer->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* BurstSlot = DigitsOverlay->AddChildToOverlay(BurstContainer))
	{
		BurstSlot->SetHorizontalAlignment(HAlign_Center);
		BurstSlot->SetVerticalAlignment(VAlign_Center);
	}

	StarburstTexture = MordecaiDamagePopPrivate::GetOrCreateSharedStarburstTexture();
	if (!StarburstTexture)
	{
		StarburstTexture = LoadObject<UTexture2D>(nullptr, MordecaiDamagePopPrivate::CritStarburstPath);
	}

	USizeBox* BurstInkSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("BurstInkSize"));
	BurstInkSize->SetWidthOverride(96.f);
	BurstInkSize->SetHeightOverride(96.f);
	BurstInkImage = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("BurstInkImage"));
	{
		FSlateBrush InkBurstBrush;
		InkBurstBrush.SetResourceObject(StarburstTexture);
		InkBurstBrush.DrawAs = ESlateBrushDrawType::Image;
		InkBurstBrush.ImageSize = FVector2D(96.f, 96.f);
		BurstInkImage->SetBrush(InkBurstBrush);
	}
	BurstInkSize->SetContent(BurstInkImage);
	if (UOverlaySlot* InkSlot = BurstContainer->AddChildToOverlay(BurstInkSize))
	{
		InkSlot->SetHorizontalAlignment(HAlign_Center);
		InkSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* BurstFaceSize = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("BurstFaceSize"));
	BurstFaceSize->SetWidthOverride(84.f);
	BurstFaceSize->SetHeightOverride(84.f);
	BurstFaceImage = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("BurstFaceImage"));
	{
		FSlateBrush FaceBurstBrush;
		FaceBurstBrush.SetResourceObject(StarburstTexture);
		FaceBurstBrush.DrawAs = ESlateBrushDrawType::Image;
		FaceBurstBrush.ImageSize = FVector2D(84.f, 84.f);
		BurstFaceImage->SetBrush(FaceBurstBrush);
	}
	BurstFaceSize->SetContent(BurstFaceImage);
	if (UOverlaySlot* FaceSlot = BurstContainer->AddChildToOverlay(BurstFaceSize))
	{
		FaceSlot->SetHorizontalAlignment(HAlign_Center);
		FaceSlot->SetVerticalAlignment(VAlign_Center);
	}

	HaloText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("HaloText"));
	HaloText->SetVisibility(ESlateVisibility::Collapsed);
	MordecaiUITypography::Apply(HaloText, TEXT("pop"));
	if (UOverlaySlot* HaloSlot = DigitsOverlay->AddChildToOverlay(HaloText))
	{
		HaloSlot->SetHorizontalAlignment(HAlign_Center);
		HaloSlot->SetVerticalAlignment(VAlign_Center);
	}

	DigitsText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("DigitsText"));
	MordecaiUITypography::Apply(DigitsText, TEXT("pop"));
	if (UOverlaySlot* TextSlot = DigitsOverlay->AddChildToOverlay(DigitsText))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}

	// --- Optional 22x22 Type / Modifier Stamp (30px capsule height normal, 26px blocked per DamageNumber.css) ---
	StampSizeBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("StampSizeBox"));
	StampSizeBox->SetHeightOverride(30.f);
	StampSizeBox->SetMinDesiredWidth(30.f);
	StampSizeBox->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* StampSlot = RootRow->AddChildToHorizontalBox(StampSizeBox))
	{
		StampSlot->SetHorizontalAlignment(HAlign_Center);
		StampSlot->SetVerticalAlignment(VAlign_Center);
		StampSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
	}

	StampOuterInk = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("StampOuterInk"));
	StampOuterInk->SetPadding(FMargin(0.f));
	StampOuterInk->SetVisibility(ESlateVisibility::Collapsed);
	StampSizeBox->SetContent(StampOuterInk);

	StampBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("StampBorder"));
	StampBorder->SetPadding(FMargin(3.f));
	StampOuterInk->SetContent(StampBorder);

	UHorizontalBox* StampIcons = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("StampIcons"));
	StampBorder->SetContent(StampIcons);

	TypeGlyphImage = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("TypeGlyphImage"));
	TypeGlyphImage->SetDesiredSizeOverride(FVector2D(22.f, 22.f));
	TypeGlyphImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* TSlot = StampIcons->AddChildToHorizontalBox(TypeGlyphImage))
	{
		TSlot->SetVerticalAlignment(VAlign_Center);
	}

	ModifierGlyphImage = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("ModifierGlyphImage"));
	ModifierGlyphImage->SetDesiredSizeOverride(FVector2D(22.f, 22.f));
	ModifierGlyphImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* MSlot = StampIcons->AddChildToHorizontalBox(ModifierGlyphImage))
	{
		MSlot->SetVerticalAlignment(VAlign_Center);
		MSlot->SetPadding(FMargin(1.f, 0.f, 0.f, 0.f));
	}
}

FString UMordecaiDamagePopWidget::FormatDisplayText(const FMordecaiDamagePopEntry& Entry)
{
	if (Entry.bImmune)
	{
		return TEXT("Immune");
	}
	const int32 AbsAmount = FMath::Abs(Entry.DamageAmount);
	if (Entry.bIsHealing)
	{
		return FString::Printf(TEXT("+%d"), AbsAmount);
	}
	if (Entry.bIsCritical && !Entry.bBlocked)
	{
		return FString::Printf(TEXT("%d!"), AbsAmount);
	}
	return FString::Printf(TEXT("%d"), AbsAmount);
}

FString UMordecaiDamagePopWidget::GetTypeGlyphName(const FGameplayTag& DamageTypeTag)
{
	if (!DamageTypeTag.IsValid())
	{
		return FString();
	}
	// D15: Physical and its subtypes (Slash/Pierce/Blunt) show NO type glyph.
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Physical))
	{
		return FString();
	}
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Fire))      return TEXT("fire");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Frost))     return TEXT("frost");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Lightning)) return TEXT("lightning");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Poison))    return TEXT("poison");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Corrosive)) return TEXT("corrosive");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Arcane))    return TEXT("arcane");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Shadow))    return TEXT("shadow");
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Radiant))   return TEXT("radiant");
	return FString();
}

bool UMordecaiDamagePopWidget::ShouldShowTypeGlyph(const FGameplayTag& DamageTypeTag)
{
	return !GetTypeGlyphName(DamageTypeTag).IsEmpty();
}

UTexture2D* UMordecaiDamagePopWidget::LoadGlyph(const FString& GlyphName)
{
	if (GlyphName.IsEmpty())
	{
		return nullptr;
	}
	const FString Path = FString::Printf(
		TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_%s.T_UI_Glyph_%s"),
		*GlyphName, *GlyphName);
	return LoadObject<UTexture2D>(nullptr, *Path);
}

void UMordecaiDamagePopWidget::ApplyPopEntry(
	const FMordecaiDamagePopEntry& Entry,
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	using namespace MordecaiDamagePopPrivate;

	const bool bHC = (Theme == EMordecaiUITheme::HighContrast);
	const bool bIsCrit = Entry.bIsCritical && !Entry.bBlocked && !Entry.bIsHealing && !Entry.bImmune;
	const bool bIsShadow = !Entry.bIsHealing && !Entry.bImmune
		&& Entry.DamageTypeTag.IsValid()
		&& Entry.DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Shadow);
	const bool bIsRadiant = !Entry.bIsHealing && !Entry.bImmune
		&& Entry.DamageTypeTag.IsValid()
		&& Entry.DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Radiant);

	const FString TextStr = FormatDisplayText(Entry);
	const FText DisplayText = FText::FromString(TextStr);

	// Font point size: normal 22.5pt (30px), crit 34pt (45px), blocked/immune 18pt (24px)
	const float FontSizePt = bIsCrit ? 34.f : ((Entry.bBlocked || Entry.bImmune) ? 18.f : 22.5f);

	// Resolve damage-type color from active theme, honoring explicit custom Entry.Color overrides
	// (DamageTypeColors / HealingColor overrides that differ from Diorama defaults and White).
	const FMordecaiUIThemeColors DioramaDefaults = FMordecaiUIThemeColors::MakeDiorama();
	const FLinearColor DefaultDioramaTypeColor = Entry.bIsHealing
		? DioramaDefaults.Heal
		: UMordecaiDamagePopComponent::GetThemeColorForDamageType(Entry.DamageTypeTag, DioramaDefaults);
	const bool bHasCustomColor = (Entry.Color.A > 0.f)
		&& !Entry.Color.Equals(FLinearColor::White, 0.01f)
		&& !Entry.Color.Equals(DefaultDioramaTypeColor, 0.01f);

	const FLinearColor TypeColor = bHasCustomColor
		? Entry.Color
		: (Entry.bIsHealing
			? Colors.Heal
			: UMordecaiDamagePopComponent::GetThemeColorForDamageType(Entry.DamageTypeTag, Colors));

	// Blocked keeps its damage-type face color (at 80% size); only Immune mutes digits to TextMuted.
	const FLinearColor FaceColor = Entry.bImmune ? Colors.TextMuted : TypeColor;

	const int32 BaseOutlineSize = bHC ? 4 : 3;
	const int32 HaloOutlineSize = BaseOutlineSize + 2;

	if (DigitsText)
	{
		DigitsText->SetText(DisplayText);
		FSlateFontInfo Font = DigitsText->GetFont();
		Font.Size = FMath::RoundToInt(FontSizePt);
		// Shadow keeps full BaseOutlineSize (3 / 4 HC) in DamageShadowEdge; Radiant uses a 2px Good halo.
		Font.OutlineSettings.OutlineSize = bIsRadiant ? 2 : BaseOutlineSize;
		Font.OutlineSettings.OutlineColor = bIsShadow
			? Colors.DamageShadowEdge
			: (bIsRadiant ? Colors.Good : Colors.Ink);
		DigitsText->SetFont(Font);
		DigitsText->SetColorAndOpacity(FSlateColor(FaceColor));
		// Shadow and Radiant move the (0,3) ink print shadow onto HaloText so it sits behind the outer keyline.
		DigitsText->SetShadowOffset((bIsShadow || bIsRadiant) ? FVector2D::ZeroVector : FVector2D(0.f, 3.f));
		DigitsText->SetShadowColorAndOpacity(Colors.Ink);
	}

	if (HaloText)
	{
		if (bIsShadow || bIsRadiant)
		{
			HaloText->SetText(DisplayText);
			FSlateFontInfo HaloFont = DigitsText ? DigitsText->GetFont() : HaloText->GetFont();
			HaloFont.Size = FMath::RoundToInt(FontSizePt);
			HaloFont.OutlineSettings.OutlineSize = HaloOutlineSize;
			HaloFont.OutlineSettings.OutlineColor = Colors.Ink;
			HaloText->SetFont(HaloFont);
			HaloText->SetColorAndOpacity(FSlateColor(Colors.Ink));
			HaloText->SetShadowOffset(FVector2D(0.f, 3.f));
			HaloText->SetShadowColorAndOpacity(Colors.Ink);
			HaloText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			HaloText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (BurstContainer)
	{
		BurstContainer->SetVisibility(bIsCrit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bIsCrit)
		{
			if (BurstInkImage)  { BurstInkImage->SetColorAndOpacity(Colors.Ink); }
			if (BurstFaceImage) { BurstFaceImage->SetColorAndOpacity(Colors.Good); }
		}
	}

	// --- Stamp: type glyph (never Physical per D15; Immune preserves attempted type glyph) + optional modifier glyph ---
	const FString TypeGlyphName = Entry.bIsHealing
		? FString(TEXT("heal"))
		: GetTypeGlyphName(Entry.DamageTypeTag);

	FString ModifierGlyphName;
	if (Entry.bImmune)
	{
		ModifierGlyphName = TEXT("immune");
	}
	else if (Entry.bBlocked)
	{
		ModifierGlyphName = TEXT("block");
	}
	else if (Entry.ResistanceSign > 0)
	{
		ModifierGlyphName = TEXT("arrow_up");
	}
	else if (Entry.ResistanceSign < 0)
	{
		ModifierGlyphName = TEXT("arrow_down");
	}

	const bool bShowType = !TypeGlyphName.IsEmpty();
	const bool bShowMod = !ModifierGlyphName.IsEmpty();
	const bool bShowStamp = bShowType || bShowMod;
	const float GlyphPx = Entry.bBlocked ? 20.f : 22.f;

	if (TypeGlyphImage)
	{
		if (bShowType)
		{
			if (UTexture2D* Tex = LoadGlyph(TypeGlyphName))
			{
				TypeGlyphImage->SetBrushFromTexture(Tex, /*bMatchSize=*/false);
			}
			FSlateBrush Brush = TypeGlyphImage->GetBrush();
			Brush.ImageSize = FVector2D(GlyphPx, GlyphPx);
			TypeGlyphImage->SetBrush(Brush);
			TypeGlyphImage->SetDesiredSizeOverride(FVector2D(GlyphPx, GlyphPx));
			// Ink capsule carries type-colored glyph; inverted Shadow stamp carries DamageShadow glyph on DamageShadowEdge fill.
			TypeGlyphImage->SetColorAndOpacity(bIsShadow ? Colors.DamageShadow : TypeColor);
			TypeGlyphImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			TypeGlyphImage->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (ModifierGlyphImage)
	{
		if (bShowMod)
		{
			if (UTexture2D* Tex = LoadGlyph(ModifierGlyphName))
			{
				ModifierGlyphImage->SetBrushFromTexture(Tex, /*bMatchSize=*/false);
			}
			FSlateBrush Brush = ModifierGlyphImage->GetBrush();
			Brush.ImageSize = FVector2D(GlyphPx, GlyphPx);
			ModifierGlyphImage->SetBrush(Brush);
			ModifierGlyphImage->SetDesiredSizeOverride(FVector2D(GlyphPx, GlyphPx));
			ModifierGlyphImage->SetColorAndOpacity(bIsShadow ? Colors.DamageShadow : Colors.Text);
			ModifierGlyphImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			ModifierGlyphImage->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (StampOuterInk && StampBorder)
	{
		if (bShowStamp)
		{
			const float CapsuleHeight = Entry.bBlocked ? 26.f : 30.f;
			const float CapsuleRadius = CapsuleHeight * 0.5f;
			if (StampSizeBox)
			{
				StampSizeBox->SetHeightOverride(CapsuleHeight);
				StampSizeBox->SetMinDesiredWidth(CapsuleHeight);
				StampSizeBox->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			StampOuterInk->SetPadding(FMargin(0.f));
			StampOuterInk->SetBrush(MakeRoundedBrush(FLinearColor::Transparent, CapsuleRadius));
			StampBorder->SetPadding(FMargin(4.f, 0.f, 4.f, 0.f));
			if (bIsShadow)
			{
				// Shadow inverted stamp: DamageShadowEdge fill with 2px Ink keyline.
				StampBorder->SetBrush(MakeRoundedBrush(
					Colors.DamageShadowEdge, CapsuleRadius, Colors.Ink, 2.f));
			}
			else if (bIsRadiant)
			{
				// Radiant stamp: Ink capsule with 2px Good halo inset.
				StampBorder->SetBrush(MakeRoundedBrush(
					Colors.Ink, CapsuleRadius, Colors.Good, 2.f));
			}
			else
			{
				// Standard stamp: solid Ink pill capsule (DamageNumber.css: background var(--ink), color var(--dmg)).
				StampBorder->SetBrush(MakeRoundedBrush(
					Colors.Ink, CapsuleRadius));
			}
			StampOuterInk->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			if (StampSizeBox)
			{
				StampSizeBox->SetVisibility(ESlateVisibility::Collapsed);
			}
			StampOuterInk->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	ActiveSequenceId = Entry.SequenceId;
	CachedInkColor = Colors.Ink;
	bCachedUseHaloShadow = (bIsShadow || bIsRadiant);
	SetFadeAlpha(1.f);
}

void UMordecaiDamagePopWidget::SetFadeAlpha(float Alpha)
{
	const float ClampedAlpha = FMath::Clamp(Alpha, 0.f, 1.f);
	const bool bFading = (ClampedAlpha < 0.999f);
	SetRenderOpacity(ClampedAlpha);

	if (DigitsText)
	{
		FSlateFontInfo Font = DigitsText->GetFont();
		if (Font.OutlineSettings.bSeparateFillAlpha != bFading)
		{
			Font.OutlineSettings.bSeparateFillAlpha = bFading;
			DigitsText->SetFont(Font);
		}
		FLinearColor ShadowColor = CachedInkColor;
		ShadowColor.A = CachedInkColor.A * ClampedAlpha;
		DigitsText->SetShadowColorAndOpacity(ShadowColor);
	}
	if (HaloText && bCachedUseHaloShadow)
	{
		FSlateFontInfo HaloFont = HaloText->GetFont();
		if (HaloFont.OutlineSettings.bSeparateFillAlpha != bFading)
		{
			HaloFont.OutlineSettings.bSeparateFillAlpha = bFading;
			HaloText->SetFont(HaloFont);
		}
		FLinearColor HaloShadow = CachedInkColor;
		HaloShadow.A = CachedInkColor.A * ClampedAlpha;
		HaloText->SetShadowColorAndOpacity(HaloShadow);
	}
}
