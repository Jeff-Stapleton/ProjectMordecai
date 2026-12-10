// Project Mordecai — Tin Tally Item Card Widget (US-109)

#include "Mordecai/UI/MordecaiItemCardWidget.h"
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
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemLibrary.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Mordecai/Weapons/MordecaiWeaponDataAsset.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiItemCardWidget)

#define LOCTEXT_NAMESPACE "MordecaiItemCard"

namespace MordecaiItemCardPrivate
{
	constexpr float FullCardWidth = 384.f;
	constexpr float CompactCardWidth = 320.f;
	constexpr float RarityBandHeight = 48.f;

	static const TCHAR* const GlyphPinPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_pin.T_UI_Glyph_pin");
	static const TCHAR* const GlyphMageTowerPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_mage_tower.T_UI_Glyph_mage_tower");
	static const TCHAR* const GlyphArrowUpPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_arrow_up.T_UI_Glyph_arrow_up");
	static const TCHAR* const GlyphArrowDownPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_arrow_down.T_UI_Glyph_arrow_down");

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

	static FString FormatFloatClean(float Value, int32 Decimals)
	{
		if (Decimals <= 0)
		{
			return FString::Printf(TEXT("%d"), FMath::RoundToInt(Value));
		}
		if (Decimals == 1)
		{
			return FString::Printf(TEXT("%.1f"), Value);
		}
		return FString::Printf(TEXT("%.2f"), Value);
	}

	static void AppendWeaponStats(
		TArray<FMordecaiItemCardStatRow>& OutStats,
		const UMordecaiWeaponDataAsset* Candidate,
		const UMordecaiWeaponDataAsset* Equipped)
	{
		if (!Candidate)
		{
			return;
		}

		auto AddStat = [&OutStats](const FText& Label, float Value, const TCHAR* Suffix, int32 Decimals, bool bHasCompare, float CompareValue)
		{
			FMordecaiItemCardStatRow Row;
			Row.Label = Label;
			Row.ValueText = FText::FromString(FormatFloatClean(Value, Decimals) + Suffix);
			if (bHasCompare)
			{
				const float Delta = Value - CompareValue;
				if (FMath::Abs(Delta) > 0.005f)
				{
					Row.DeltaDirection = Delta > 0.f ? EMordecaiStatDeltaDirection::Better : EMordecaiStatDeltaDirection::Worse;
					const TCHAR* Sign = Delta > 0.f ? TEXT("+") : TEXT("-");
					Row.DeltaText = FText::FromString(FString(Sign) + FormatFloatClean(FMath::Abs(Delta), Decimals) + Suffix);
				}
			}
			OutStats.Add(MoveTemp(Row));
		};

		const bool bCompare = Equipped != nullptr;
		if (Candidate->BaseDamage > 0.f || (bCompare && Equipped->BaseDamage > 0.f))
		{
			AddStat(LOCTEXT("StatBaseDamage", "Base Damage"), Candidate->BaseDamage, TEXT(""), 0, bCompare, bCompare ? Equipped->BaseDamage : 0.f);
		}
		AddStat(LOCTEXT("StatAttackSpeed", "Attack Speed"), Candidate->AttackSpeedMultiplier, TEXT("x"), 2, bCompare, bCompare ? Equipped->AttackSpeedMultiplier : 0.f);
		if (Candidate->Range > 0.f || (bCompare && Equipped->Range > 0.f))
		{
			AddStat(LOCTEXT("StatReach", "Reach"), Candidate->Range / 100.f, TEXT(" m"), 1, bCompare, bCompare ? (Equipped->Range / 100.f) : 0.f);
		}
		if (Candidate->PostureDamageBonus > 0.f || (bCompare && Equipped->PostureDamageBonus > 0.f))
		{
			AddStat(LOCTEXT("StatPostureBonus", "Posture Bonus"), Candidate->PostureDamageBonus, TEXT(""), 0, bCompare, bCompare ? Equipped->PostureDamageBonus : 0.f);
		}
	}
}

UMordecaiItemCardWidget::UMordecaiItemCardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

FText UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity Rarity)
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Common: return LOCTEXT("RarityCommon", "Common");
	case EMordecaiItemRarity::Green:  return LOCTEXT("RarityGreen", "Green");
	case EMordecaiItemRarity::Blue:   return LOCTEXT("RarityBlue", "Blue");
	case EMordecaiItemRarity::Purple: return LOCTEXT("RarityPurple", "Purple");
	case EMordecaiItemRarity::Red:    return LOCTEXT("RarityRed", "Red");
	case EMordecaiItemRarity::Gold:   return LOCTEXT("RarityGold", "Gold");
	default:                          return LOCTEXT("RarityCommon", "Common");
	}
}

int32 UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity Rarity)
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Common: return 0;
	case EMordecaiItemRarity::Green:  return 1;
	case EMordecaiItemRarity::Blue:   return 2;
	case EMordecaiItemRarity::Purple: return 3;
	case EMordecaiItemRarity::Red:    return 4;
	case EMordecaiItemRarity::Gold:   return 5;
	default:                          return 0;
	}
}

FText UMordecaiItemCardWidget::GetItemTypeDisplayName(EMordecaiItemType Type)
{
	switch (Type)
	{
	case EMordecaiItemType::Weapon:        return LOCTEXT("TypeWeapon", "Weapon");
	case EMordecaiItemType::Armor:         return LOCTEXT("TypeArmor", "Armor");
	case EMordecaiItemType::Trinket:       return LOCTEXT("TypeTrinket", "Trinket");
	case EMordecaiItemType::Consumable:    return LOCTEXT("TypeConsumable", "Consumable");
	case EMordecaiItemType::Material:      return LOCTEXT("TypeMaterial", "Material");
	case EMordecaiItemType::TownResource:  return LOCTEXT("TypeTownResource", "Town Resource");
	case EMordecaiItemType::UpgradeKey:    return LOCTEXT("TypeUpgradeKey", "Upgrade Key");
	case EMordecaiItemType::QuestItem:     return LOCTEXT("TypeQuestItem", "Quest Item");
	case EMordecaiItemType::MagicalItem:   return LOCTEXT("TypeMagicalItem", "Magical Item");
	case EMordecaiItemType::CurrencyProxy: return LOCTEXT("TypeCurrency", "Currency");
	default:                               return LOCTEXT("TypeItem", "Item");
	}
}

FLinearColor UMordecaiItemCardWidget::GetRarityColorForTheme(EMordecaiItemRarity Rarity, const FMordecaiUIThemeColors& Colors)
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Common: return Colors.RarityCommon;
	case EMordecaiItemRarity::Green:  return Colors.RarityGreen;
	case EMordecaiItemRarity::Blue:   return Colors.RarityBlue;
	case EMordecaiItemRarity::Purple: return Colors.RarityPurple;
	case EMordecaiItemRarity::Red:    return Colors.RarityRed;
	case EMordecaiItemRarity::Gold:   return Colors.RarityGold;
	default:                          return Colors.RarityCommon;
	}
}

FMordecaiItemCardData UMordecaiItemCardWidget::BuildCardDataFromInstance(
	const FMordecaiItemInstance& Instance,
	const UMordecaiWeaponDataAsset* CandidateWeapon,
	const UMordecaiWeaponDataAsset* EquippedWeaponForCompare)
{
	FMordecaiItemCardData Data;
	const UMordecaiItemDefinition* Def = Instance.ItemDefinition;
	if (!Def)
	{
		return Data;
	}

	const bool bUnidentified = Def->UsesIdentification && !Instance.IsIdentified();
	const bool bPartialOff = bUnidentified && !Def->ShowPartialInfoBeforeIdentify;
	Data.Rarity = Def->Rarity;
	Data.ItemType = Def->ItemType;
	Data.DisplayName = bPartialOff
		? LOCTEXT("UnknownItemName", "Unknown Item")
		: UMordecaiItemLibrary::GetDisplayName(Instance);
	Data.SubtypeLabel = (!bPartialOff && !Def->Subtype.IsNone())
		? FText::FromName(Def->Subtype)
		: GetItemTypeDisplayName(Def->ItemType);
	Data.Quantity = Instance.Quantity;
	Data.bShowQuantity = Def->IsStackable() && Instance.Quantity > 1;
	Data.bIsUnidentified = bUnidentified;
	Data.bShowPartialInfoBeforeIdentify = Def->ShowPartialInfoBeforeIdentify;
	Data.bIsEquipped = Instance.IsEquipped;
	Data.Description = bPartialOff
		? FText::GetEmpty()
		: UMordecaiItemLibrary::GetDescription(Instance);

	if (!bUnidentified)
	{
		MordecaiItemCardPrivate::AppendWeaponStats(Data.Stats, CandidateWeapon, EquippedWeaponForCompare);
		for (const FName& Affix : Instance.AffixRolls)
		{
			if (!Affix.IsNone())
			{
				Data.Effects.Add(FText::FromName(Affix));
			}
		}
	}

	return Data;
}

FMordecaiItemCardData UMordecaiItemCardWidget::BuildCardDataFromDefinition(
	const UMordecaiItemDefinition* Def,
	bool bIsIdentified,
	bool bIsEquipped,
	int32 Quantity,
	const UMordecaiWeaponDataAsset* CandidateWeapon,
	const UMordecaiWeaponDataAsset* EquippedWeaponForCompare)
{
	FMordecaiItemInstance Temp;
	Temp.ItemDefinition = const_cast<UMordecaiItemDefinition*>(Def);
	Temp.Quantity = FMath::Max(1, Quantity);
	Temp.IsEquipped = bIsEquipped;
	Temp.IdentificationState = bIsIdentified
		? EMordecaiIdentificationState::Identified
		: EMordecaiIdentificationState::Unidentified;
	return BuildCardDataFromInstance(Temp, CandidateWeapon, EquippedWeaponForCompare);
}

void UMordecaiItemCardWidget::NativeOnInitialized()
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

void UMordecaiItemCardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiItemCardWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiItemCardWidget::BuildDefaultLayout()
{
	using namespace MordecaiItemCardPrivate;

	CardWidthBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardWidthBox"));
	CardWidthBox->SetWidthOverride(bCompactMode ? CompactCardWidth : FullCardWidth);
	CardWidthBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = CardWidthBox;

	const FMordecaiUIPrimitiveSpec CardSpec = MakeEnamelCardSpec(
		CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme);
	CardTagOverlay = FMordecaiUIPrimitiveBuilder::Build(WidgetTree, CardSpec, TEXT("ItemCardTagOverlay"));
	CardWidthBox->SetContent(CardTagOverlay);

	UVerticalBox* CardStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ItemCardStack"));
	if (UOverlaySlot* StackSlot = CardTagOverlay->AddChildToOverlay(CardStack))
	{
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Fill);
		StackSlot->SetPadding(FMargin(4.f));
	}

	// 48px RarityBand with RarityBadge + RarityBandText
	USizeBox* BandSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RarityBandSize"));
	BandSize->SetHeightOverride(RarityBandHeight);
	RarityBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RarityBand"));
	RarityBand->SetPadding(FMargin(16.f, 0.f, 16.f, 0.f));
	RarityBand->SetVerticalAlignment(VAlign_Center);
	BandSize->SetContent(RarityBand);
	if (UVerticalBoxSlot* BandSlot = CardStack->AddChildToVerticalBox(BandSize))
	{
		BandSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UHorizontalBox* BandRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RarityBandRow"));
	RarityBand->SetContent(BandRow);

	RarityBadge = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RarityBadge"));
	if (UHorizontalBoxSlot* BadgeSlot = BandRow->AddChildToHorizontalBox(RarityBadge))
	{
		BadgeSlot->SetVerticalAlignment(VAlign_Center);
		BadgeSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	RarityBandText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RarityBandText"));
	MordecaiUITypography::Apply(RarityBandText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* BandTextSlot = BandRow->AddChildToHorizontalBox(RarityBandText))
	{
		BandTextSlot->SetVerticalAlignment(VAlign_Center);
		BandTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Inner tag body
	UBorder* BodyWrap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ItemCardBodyWrap"));
	FSlateBrush NoDraw;
	NoDraw.DrawAs = ESlateBrushDrawType::NoDrawType;
	BodyWrap->SetBrush(NoDraw);
	BodyWrap->SetPadding(FMargin(18.f, 14.f, 18.f, 16.f));
	if (UVerticalBoxSlot* BodySlot = CardStack->AddChildToVerticalBox(BodyWrap))
	{
		BodySlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UVerticalBox* BodyStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ItemCardBodyStack"));
	BodyWrap->SetContent(BodyStack);

	// Title row: optional "?" stamp + ItemNameText
	UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ItemNameRow"));
	if (UVerticalBoxSlot* NameRowSlot = BodyStack->AddChildToVerticalBox(NameRow))
	{
		NameRowSlot->SetHorizontalAlignment(HAlign_Fill);
		NameRowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	UnidentifiedStamp = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("UnidentifiedStamp"));
	UnidentifiedStamp->SetPadding(FMargin(8.f, 2.f, 8.f, 2.f));
	UnidentifiedStamp->SetVisibility(ESlateVisibility::Collapsed);
	UnidentifiedStampText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("UnidentifiedStampText"));
	UnidentifiedStampText->SetText(LOCTEXT("UnidQuestion", "?"));
	MordecaiUITypography::Apply(UnidentifiedStampText, TEXT("ui_label"));
	UnidentifiedStamp->SetContent(UnidentifiedStampText);
	if (UHorizontalBoxSlot* StampSlot = NameRow->AddChildToHorizontalBox(UnidentifiedStamp))
	{
		StampSlot->SetVerticalAlignment(VAlign_Center);
		StampSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	ItemNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ItemNameText"));
	ItemNameText->SetAutoWrapText(true);
	MordecaiUITypography::Apply(ItemNameText, TEXT("ui_title"));
	if (UHorizontalBoxSlot* NameSlot = NameRow->AddChildToHorizontalBox(ItemNameText))
	{
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Subtype + Equipped pill row
	UHorizontalBox* MetaRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ItemMetaRow"));
	if (UVerticalBoxSlot* MetaSlot = BodyStack->AddChildToVerticalBox(MetaRow))
	{
		MetaSlot->SetHorizontalAlignment(HAlign_Fill);
		MetaSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	ItemTypeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ItemTypeText"));
	MordecaiUITypography::Apply(ItemTypeText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* TypeSlot = MetaRow->AddChildToHorizontalBox(ItemTypeText))
	{
		TypeSlot->SetVerticalAlignment(VAlign_Center);
		TypeSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Equipped pill (plate, 2px rim, pin glyph + "Equipped" — never "[equipped]")
	EquippedPill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EquippedPill"));
	EquippedPill->SetPadding(FMargin(8.f, 3.f, 10.f, 3.f));
	EquippedPill->SetVisibility(ESlateVisibility::Collapsed);
	UHorizontalBox* PillRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("EquippedPillRow"));
	EquippedPill->SetContent(PillRow);

	USizeBox* PinSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("EquippedPinSize"));
	PinSize->SetWidthOverride(14.f);
	PinSize->SetHeightOverride(14.f);
	EquippedPillIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("EquippedPillIcon"));
	if (UTexture2D* PinTex = Cast<UTexture2D>(FSoftObjectPath(GlyphPinPath).TryLoad()))
	{
		EquippedPillIcon->SetBrushFromTexture(PinTex, false);
	}
	PinSize->SetContent(EquippedPillIcon);
	if (UHorizontalBoxSlot* PinSlot = PillRow->AddChildToHorizontalBox(PinSize))
	{
		PinSlot->SetVerticalAlignment(VAlign_Center);
		PinSlot->SetPadding(FMargin(0.f, 0.f, 5.f, 0.f));
	}

	EquippedPillText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EquippedPillText"));
	EquippedPillText->SetText(LOCTEXT("EquippedPill", "Equipped"));
	MordecaiUITypography::Apply(EquippedPillText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* PillTextSlot = PillRow->AddChildToHorizontalBox(EquippedPillText))
	{
		PillTextSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (UHorizontalBoxSlot* PillOuterSlot = MetaRow->AddChildToHorizontalBox(EquippedPill))
	{
		PillOuterSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Unidentified Mage Tower bordered note row (icon left, text wrapping beside it; hidden in compact mode)
	UnidentifiedNoteRow = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("UnidentifiedNoteRow"));
	UnidentifiedNoteRow->SetPadding(FMargin(12.f, 8.f, 12.f, 8.f));
	UnidentifiedNoteRow->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* UnidSlot = BodyStack->AddChildToVerticalBox(UnidentifiedNoteRow))
	{
		UnidSlot->SetHorizontalAlignment(HAlign_Fill);
		UnidSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	UHorizontalBox* UnidBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("UnidentifiedNoteBox"));
	UnidentifiedNoteRow->SetContent(UnidBox);

	USizeBox* TowerIconSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("UnidentifiedNoteIconSize"));
	TowerIconSize->SetWidthOverride(20.f);
	TowerIconSize->SetHeightOverride(20.f);
	UnidentifiedNoteIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("UnidentifiedNoteIcon"));
	if (UTexture2D* TowerTex = Cast<UTexture2D>(FSoftObjectPath(GlyphMageTowerPath).TryLoad()))
	{
		UnidentifiedNoteIcon->SetBrushFromTexture(TowerTex, false);
	}
	TowerIconSize->SetContent(UnidentifiedNoteIcon);
	if (UHorizontalBoxSlot* IconSlot = UnidBox->AddChildToHorizontalBox(TowerIconSize))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	UnidentifiedNote = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("UnidentifiedNote"));
	UnidentifiedNote->SetAutoWrapText(true);
	MordecaiUITypography::Apply(UnidentifiedNote, TEXT("ui_body"));
	UnidentifiedNote->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* NoteTextSlot = UnidBox->AddChildToHorizontalBox(UnidentifiedNote))
	{
		NoteTextSlot->SetVerticalAlignment(VAlign_Center);
		NoteTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// StatList inside enamel-shade strip
	StatStripBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StatStripBorder"));
	StatStripBorder->SetPadding(FMargin(12.f, 8.f, 12.f, 8.f));
	StatList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatList"));
	StatStripBorder->SetContent(StatList);
	if (UVerticalBoxSlot* StatSlot = BodyStack->AddChildToVerticalBox(StatStripBorder))
	{
		StatSlot->SetHorizontalAlignment(HAlign_Fill);
		StatSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	// EffectList
	EffectList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EffectList"));
	if (UVerticalBoxSlot* EffSlot = BodyStack->AddChildToVerticalBox(EffectList))
	{
		EffSlot->SetHorizontalAlignment(HAlign_Fill);
		EffSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	// DescriptionText
	DescriptionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DescriptionText"));
	DescriptionText->SetAutoWrapText(true);
	MordecaiUITypography::Apply(DescriptionText, TEXT("ui_body"));
	if (UVerticalBoxSlot* DescSlot = BodyStack->AddChildToVerticalBox(DescriptionText))
	{
		DescSlot->SetHorizontalAlignment(HAlign_Fill);
		DescSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	// Empty card message (shown only when cleared)
	EmptyCardText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EmptyCardText"));
	EmptyCardText->SetText(LOCTEXT("EmptyCard", "Select an item to inspect."));
	MordecaiUITypography::Apply(EmptyCardText, TEXT("ui_body"));
	EmptyCardText->SetVisibility(ESlateVisibility::Collapsed);
	BodyStack->AddChildToVerticalBox(EmptyCardText);

	// ActionBar — kept collapsed for blocked Equip/Use per D24 / N22 PM call
	ActionBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionBar"));
	ActionBar->SetVisibility(ESlateVisibility::Collapsed);
	BodyStack->AddChildToVerticalBox(ActionBar);

	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiItemCardWidget::SetItemData(const FMordecaiItemCardData& InData)
{
	CardData = InData;
	bHasItem = true;
	RefreshVisuals();
}

void UMordecaiItemCardWidget::SetItemInstance(
	const FMordecaiItemInstance& Instance,
	const UMordecaiWeaponDataAsset* CandidateWeapon,
	const UMordecaiWeaponDataAsset* EquippedWeaponForCompare)
{
	if (!Instance.IsValid())
	{
		ClearItem();
		return;
	}
	SetItemData(BuildCardDataFromInstance(Instance, CandidateWeapon, EquippedWeaponForCompare));
}

void UMordecaiItemCardWidget::ClearItem()
{
	CardData = FMordecaiItemCardData();
	bHasItem = false;
	RefreshVisuals();
}

void UMordecaiItemCardWidget::SetCompactMode(bool bInCompact)
{
	bCompactMode = bInCompact;
	if (CardWidthBox)
	{
		CardWidthBox->SetWidthOverride(bCompactMode ? MordecaiItemCardPrivate::CompactCardWidth : MordecaiItemCardPrivate::FullCardWidth);
	}
	RefreshVisuals();
}

void UMordecaiItemCardWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

const UWidget* UMordecaiItemCardWidget::GetCardContainerWidget() const
{
	return CardTagOverlay ? static_cast<const UWidget*>(CardTagOverlay) : static_cast<const UWidget*>(this);
}

void UMordecaiItemCardWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (CardTagOverlay)
	{
		const FMordecaiUIPrimitiveSpec CardSpec = MordecaiItemCardPrivate::MakeEnamelCardSpec(
			Colors, EMordecaiUIPrintDepth::Menu, Theme);
		FMordecaiUIPrimitiveBuilder::Apply(CardTagOverlay, CardSpec);
	}
	RefreshVisuals();
}

void UMordecaiItemCardWidget::RefreshVisuals()
{
	using namespace MordecaiItemCardPrivate;

	if (!WidgetTree)
	{
		return;
	}

	const float OutlineW = CurrentTheme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;
	const float CardWidth = bCompactMode ? CompactCardWidth : FullCardWidth;
	// Inner body width: CardWidth - 8 (overlay padding) - 36 (BodyWrap L+R padding) = CardWidth - 44.
	const float BodyWrapW = FMath::Max(160.f, CardWidth - 44.f);
	const bool bPartialOff = CardData.bIsUnidentified && !CardData.bShowPartialInfoBeforeIdentify;
	const bool bShowUnidStamp = CardData.bIsUnidentified && !bPartialOff;

	// ActionBar always stays collapsed for blocked Equip/Use (D24 / N22).
	if (ActionBar)
	{
		ActionBar->ClearChildren();
		ActionBar->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (!bHasItem)
	{
		if (RarityBand) RarityBand->SetVisibility(ESlateVisibility::Collapsed);
		if (ItemNameText) ItemNameText->SetVisibility(ESlateVisibility::Collapsed);
		if (ItemTypeText) ItemTypeText->SetVisibility(ESlateVisibility::Collapsed);
		if (EquippedPill) EquippedPill->SetVisibility(ESlateVisibility::Collapsed);
		if (UnidentifiedStamp) UnidentifiedStamp->SetVisibility(ESlateVisibility::Collapsed);
		if (UnidentifiedNoteRow) UnidentifiedNoteRow->SetVisibility(ESlateVisibility::Collapsed);
		if (UnidentifiedNote)
		{
			UnidentifiedNote->SetText(FText::GetEmpty());
			UnidentifiedNote->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (StatStripBorder) StatStripBorder->SetVisibility(ESlateVisibility::Collapsed);
		if (EffectList) EffectList->SetVisibility(ESlateVisibility::Collapsed);
		if (DescriptionText) DescriptionText->SetVisibility(ESlateVisibility::Collapsed);
		if (EmptyCardText)
		{
			EmptyCardText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
			EmptyCardText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		return;
	}

	if (EmptyCardText)
	{
		EmptyCardText->SetVisibility(ESlateVisibility::Collapsed);
	}

	// RarityBand + RarityBadge strokes (0..5) + RarityBandText
	const FLinearColor RarityColor = GetRarityColorForTheme(CardData.Rarity, CurrentThemeColors);
	const float BandLuma = 0.299f * RarityColor.R + 0.587f * RarityColor.G + 0.114f * RarityColor.B;
	const FLinearColor BandFg = BandLuma < 0.35f ? CurrentThemeColors.Text : CurrentThemeColors.Ink;

	if (RarityBand)
	{
		RarityBand->SetVisibility(ESlateVisibility::HitTestInvisible);
		RarityBand->SetBrush(MakeRoundedBrush(RarityColor, 6.f, CurrentThemeColors.Ink, OutlineW));
	}

	if (RarityBadge)
	{
		RarityBadge->ClearChildren();
		const int32 Strokes = GetRarityBadgeStrokes(CardData.Rarity);
		if (Strokes == 0)
		{
			USizeBox* RingBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			RingBox->SetWidthOverride(12.f);
			RingBox->SetHeightOverride(12.f);
			UBorder* Ring = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Ring->SetBrush(MakeRoundedBrush(FLinearColor::Transparent, 6.f, BandFg, 2.f));
			RingBox->SetContent(Ring);
			RarityBadge->AddChildToHorizontalBox(RingBox);
		}
		else
		{
			for (int32 i = 0; i < Strokes; ++i)
			{
				USizeBox* StrokeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				StrokeBox->SetWidthOverride(4.f);
				StrokeBox->SetHeightOverride(14.f);
				UBorder* Stroke = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Stroke->SetBrush(MakeRoundedBrush(BandFg, 1.f, FLinearColor::Transparent, 0.f));
				StrokeBox->SetContent(Stroke);
				if (UHorizontalBoxSlot* SSlot = RarityBadge->AddChildToHorizontalBox(StrokeBox))
				{
					SSlot->SetPadding(FMargin(0.f, 0.f, 3.f, 0.f));
					SSlot->SetVerticalAlignment(VAlign_Center);
				}
			}
		}
	}

	if (RarityBandText)
	{
		const FText RarityWordUpper = FText::FromString(GetRarityDisplayName(CardData.Rarity).ToString().ToUpper());
		const FText SubLabel = (!bPartialOff && !CardData.SubtypeLabel.IsEmpty())
			? CardData.SubtypeLabel
			: GetItemTypeDisplayName(CardData.ItemType);
		RarityBandText->SetText(FText::Format(LOCTEXT("RarityBandFmt", "{0} · {1}"), RarityWordUpper, SubLabel));
		RarityBandText->SetColorAndOpacity(FSlateColor(BandFg));
	}

	// Name & Unidentified "?" stamp (suppressed when partial-info-before-identify is false)
	if (UnidentifiedStamp)
	{
		UnidentifiedStamp->SetVisibility(bShowUnidStamp ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		UnidentifiedStamp->SetBrush(MakeRoundedBrush(CurrentThemeColors.PlateRaised, 6.f, CurrentThemeColors.Ink, OutlineW));
		if (UnidentifiedStampText)
		{
			UnidentifiedStampText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
		}
	}

	if (ItemNameText)
	{
		FText NameOut = bPartialOff
			? LOCTEXT("UnknownItemName", "Unknown Item")
			: CardData.DisplayName;
		if (!bPartialOff && CardData.bShowQuantity && CardData.Quantity > 1)
		{
			NameOut = FText::Format(LOCTEXT("NameQtyFmt", "{0} x{1}"), CardData.DisplayName, FText::AsNumber(CardData.Quantity));
		}
		ItemNameText->SetWrapTextAt(FMath::Max(120.f, BodyWrapW - (bShowUnidStamp ? 44.f : 0.f)));
		ItemNameText->SetText(NameOut);
		ItemNameText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
		ItemNameText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	if (ItemTypeText)
	{
		ItemTypeText->SetText(GetItemTypeDisplayName(CardData.ItemType));
		ItemTypeText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
		ItemTypeText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	// Equipped pill (replaces "[equipped]")
	if (EquippedPill)
	{
		EquippedPill->SetVisibility(CardData.bIsEquipped ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		EquippedPill->SetBrush(MakeRoundedBrush(CurrentThemeColors.Plate, 8.f, CurrentThemeColors.Rim, 2.f));
		if (EquippedPillIcon)
		{
			EquippedPillIcon->SetColorAndOpacity(CurrentThemeColors.Text);
		}
		if (EquippedPillText)
		{
			EquippedPillText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
		}
	}

	// Unidentified Mage Tower note row (full card only, and only when partial info is enabled)
	const bool bShowUnidNote = CardData.bIsUnidentified && !bPartialOff && !bCompactMode;
	if (UnidentifiedNoteRow)
	{
		if (bShowUnidNote)
		{
			UnidentifiedNoteRow->SetBrush(MakeRoundedBrush(CurrentThemeColors.EnamelShade, 6.f, CurrentThemeColors.InkMuted, 2.f));
			UnidentifiedNoteRow->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			UnidentifiedNoteRow->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (UnidentifiedNoteIcon)
	{
		UnidentifiedNoteIcon->SetColorAndOpacity(CurrentThemeColors.Ink);
		UnidentifiedNoteIcon->SetVisibility(bShowUnidNote ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (UnidentifiedNote)
	{
		// Account for UnidentifiedNoteRow L+R padding (24) + icon (20) + gap (10) = 54px.
		UnidentifiedNote->SetWrapTextAt(FMath::Max(120.f, BodyWrapW - 54.f));
		if (bShowUnidNote)
		{
			UnidentifiedNote->SetText(LOCTEXT("MageTowerNote", "Unidentified — the Mage Tower can read this."));
			UnidentifiedNote->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
			UnidentifiedNote->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			UnidentifiedNote->SetText(FText::GetEmpty());
			UnidentifiedNote->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// StatList inside EnamelShade strip
	if (StatList && StatStripBorder)
	{
		StatList->ClearChildren();
		StatStripBorder->SetBrush(MakeRoundedBrush(CurrentThemeColors.EnamelShade, 6.f, CurrentThemeColors.Ink, 1.f));

		if (bPartialOff)
		{
			StatStripBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
		else if (CardData.bIsUnidentified)
		{
			UTextBlock* UnknownRow = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			UnknownRow->SetText(LOCTEXT("PropertiesUnknown", "Properties ???"));
			MordecaiUITypography::Apply(UnknownRow, TEXT("ui_label"));
			UnknownRow->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
			StatList->AddChildToVerticalBox(UnknownRow);
			StatStripBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (!CardData.Stats.IsEmpty())
		{
			UTexture2D* ArrowUpTex = Cast<UTexture2D>(FSoftObjectPath(GlyphArrowUpPath).TryLoad());
			UTexture2D* ArrowDownTex = Cast<UTexture2D>(FSoftObjectPath(GlyphArrowDownPath).TryLoad());

			for (const FMordecaiItemCardStatRow& Stat : CardData.Stats)
			{
				UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

				UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				Label->SetText(Stat.Label);
				MordecaiUITypography::Apply(Label, TEXT("ui_label"));
				Label->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
				if (UHorizontalBoxSlot* LSlot = Row->AddChildToHorizontalBox(Label))
				{
					LSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
					LSlot->SetVerticalAlignment(VAlign_Center);
				}

				UTextBlock* Value = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				Value->SetText(Stat.ValueText);
				MordecaiUITypography::Apply(Value, TEXT("num_s"));
				Value->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
				if (UHorizontalBoxSlot* VSlot = Row->AddChildToHorizontalBox(Value))
				{
					VSlot->SetVerticalAlignment(VAlign_Center);
					VSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
				}

				// Redundant comparison delta: filled delta-up/delta-down pill with Ink border, arrow glyph, sign, and Ink text (ItemCard/README.md)
				if (Stat.DeltaDirection != EMordecaiStatDeltaDirection::None && !Stat.DeltaText.IsEmpty())
				{
					const bool bBetter = Stat.DeltaDirection == EMordecaiStatDeltaDirection::Better;
					const FLinearColor DeltaFill = bBetter ? CurrentThemeColors.DeltaUp : CurrentThemeColors.DeltaDown;

					UBorder* DeltaPill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
					DeltaPill->SetPadding(FMargin(8.f, 3.f, 8.f, 3.f));
					DeltaPill->SetBrush(MakeRoundedBrush(DeltaFill, 12.f, CurrentThemeColors.Ink, OutlineW));

					UHorizontalBox* DeltaRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
					DeltaPill->SetContent(DeltaRow);

					UTexture2D* ArrowTex = bBetter ? ArrowUpTex : ArrowDownTex;
					if (ArrowTex)
					{
						USizeBox* ArrowBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
						ArrowBox->SetWidthOverride(12.f);
						ArrowBox->SetHeightOverride(12.f);
						UImage* ArrowImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
						ArrowImg->SetBrushFromTexture(ArrowTex, false);
						ArrowImg->SetColorAndOpacity(CurrentThemeColors.Ink);
						ArrowBox->SetContent(ArrowImg);
						if (UHorizontalBoxSlot* ASlot = DeltaRow->AddChildToHorizontalBox(ArrowBox))
						{
							ASlot->SetVerticalAlignment(VAlign_Center);
							ASlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
						}
					}

					UTextBlock* DeltaText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
					DeltaText->SetText(Stat.DeltaText);
					MordecaiUITypography::Apply(DeltaText, TEXT("num_s"));
					DeltaText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
					if (UHorizontalBoxSlot* DSlot = DeltaRow->AddChildToHorizontalBox(DeltaText))
					{
						DSlot->SetVerticalAlignment(VAlign_Center);
					}

					if (UHorizontalBoxSlot* PillSlot = Row->AddChildToHorizontalBox(DeltaPill))
					{
						PillSlot->SetVerticalAlignment(VAlign_Center);
						PillSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
					}
				}

				if (UVerticalBoxSlot* RSlot = StatList->AddChildToVerticalBox(Row))
				{
					RSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 2.f));
				}
			}
			StatStripBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			StatStripBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// EffectList (affixes, hidden while unidentified)
	if (EffectList)
	{
		EffectList->ClearChildren();
		if (!CardData.bIsUnidentified && !CardData.Effects.IsEmpty())
		{
			for (const FText& EffectText : CardData.Effects)
			{
				UTextBlock* Line = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				Line->SetText(EffectText);
				Line->SetAutoWrapText(true);
				Line->SetWrapTextAt(BodyWrapW);
				MordecaiUITypography::Apply(Line, TEXT("ui_label"));
				Line->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
				if (UVerticalBoxSlot* EffectSlot = EffectList->AddChildToVerticalBox(Line))
				{
					EffectSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 2.f));
				}
			}
			EffectList->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			EffectList->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// DescriptionText (suppressed when unidentified with partial info off)
	if (DescriptionText)
	{
		DescriptionText->SetWrapTextAt(BodyWrapW);
		if (!bPartialOff && !CardData.Description.IsEmpty())
		{
			DescriptionText->SetText(CardData.Description);
			DescriptionText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.InkMuted));
			DescriptionText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			DescriptionText->SetText(FText::GetEmpty());
			DescriptionText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

#undef LOCTEXT_NAMESPACE
