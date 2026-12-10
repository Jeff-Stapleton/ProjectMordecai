// Project Mordecai — Inventory Widget (US-071)

#include "Mordecai/UI/MordecaiInventoryWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Mordecai/Items/MordecaiIdentificationService.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemLibrary.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"
#include "Mordecai/UI/MordecaiItemCardWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuWidget.h"
#include "Mordecai/UI/MordecaiTabButton.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Mordecai/Weapons/MordecaiEquipmentComponent.h"
#include "Mordecai/Weapons/MordecaiWeaponDataAsset.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiInventoryWidget)

#define LOCTEXT_NAMESPACE "MordecaiInventory"

void UMordecaiInventoryRowButton::InitRow(const FGuid& InInstanceId)
{
	RowInstanceId = InInstanceId;
	OnClicked.RemoveDynamic(this, &ThisClass::HandleActivated);
	OnClicked.AddDynamic(this, &ThisClass::HandleActivated);
	OnHovered.RemoveDynamic(this, &ThisClass::HandleActivated);
	OnHovered.AddDynamic(this, &ThisClass::HandleActivated);
}

void UMordecaiInventoryRowButton::HandleActivated()
{
	OnRowSelected.Broadcast(RowInstanceId);
}

// ---------------------------------------------------------------------------
// Tab registration
// ---------------------------------------------------------------------------

FText UMordecaiInventoryWidget::GetInventoryTabDisplayName()
{
	return LOCTEXT("InventoryTabName", "Inventory");
}

void UMordecaiInventoryWidget::RegisterWithPauseMenu(UMordecaiPauseMenuWidget* PauseMenu, TSubclassOf<UMordecaiInventoryWidget> WidgetClass)
{
	if (!PauseMenu)
	{
		return;
	}
	TSubclassOf<UUserWidget> ContentClass = WidgetClass ? *WidgetClass : UMordecaiInventoryWidget::StaticClass();
	PauseMenu->RegisterTab(GetInventoryTabId(), GetInventoryTabDisplayName(), ContentClass);
}

// ---------------------------------------------------------------------------
// Rarity colors
// ---------------------------------------------------------------------------

FLinearColor UMordecaiInventoryWidget::GetRarityColor(EMordecaiItemRarity Rarity)
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Common: return RarityColorCommon;
	case EMordecaiItemRarity::Green:  return RarityColorGreen;
	case EMordecaiItemRarity::Blue:   return RarityColorBlue;
	case EMordecaiItemRarity::Purple: return RarityColorPurple;
	case EMordecaiItemRarity::Red:    return RarityColorRed;
	case EMordecaiItemRarity::Gold:   return RarityColorGold;
	default:                          return RarityColorCommon;
	}
}

// ---------------------------------------------------------------------------
// Filter helpers
// ---------------------------------------------------------------------------

FName UMordecaiInventoryWidget::FilterToName(EMordecaiInventoryFilter Filter)
{
	switch (Filter)
	{
	case EMordecaiInventoryFilter::All:         return FName(TEXT("All"));
	case EMordecaiInventoryFilter::Weapons:     return FName(TEXT("Weapons"));
	case EMordecaiInventoryFilter::Armor:       return FName(TEXT("Armor"));
	case EMordecaiInventoryFilter::Trinkets:    return FName(TEXT("Trinkets"));
	case EMordecaiInventoryFilter::Consumables: return FName(TEXT("Consumables"));
	case EMordecaiInventoryFilter::Materials:   return FName(TEXT("Materials"));
	case EMordecaiInventoryFilter::Quest:       return FName(TEXT("Quest"));
	case EMordecaiInventoryFilter::Magical:     return FName(TEXT("Magical"));
	default:                                    return NAME_None;
	}
}

bool UMordecaiInventoryWidget::FilterMatchesType(EMordecaiInventoryFilter Filter, EMordecaiItemType Type)
{
	switch (Filter)
	{
	case EMordecaiInventoryFilter::All:
		return true;
	case EMordecaiInventoryFilter::Weapons:
		return Type == EMordecaiItemType::Weapon;
	case EMordecaiInventoryFilter::Armor:
		return Type == EMordecaiItemType::Armor;
	case EMordecaiInventoryFilter::Trinkets:
		return Type == EMordecaiItemType::Trinket;
	case EMordecaiInventoryFilter::Consumables:
		return Type == EMordecaiItemType::Consumable;
	case EMordecaiInventoryFilter::Materials:
		return Type == EMordecaiItemType::Material || Type == EMordecaiItemType::TownResource;
	case EMordecaiInventoryFilter::Quest:
		return Type == EMordecaiItemType::QuestItem;
	case EMordecaiInventoryFilter::Magical:
		return Type == EMordecaiItemType::MagicalItem || Type == EMordecaiItemType::UpgradeKey;
	default:
		return false;
	}
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UMordecaiInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (UMordecaiUIThemeSubsystem* ThemeSubsystem = UMordecaiUIThemeSubsystem::ResolveForWidget(this))
	{
		CurrentTheme = ThemeSubsystem->GetActiveTheme();
		CurrentThemeColors = ThemeSubsystem->GetActiveColors();
	}
	else
	{
		CurrentTheme = EMordecaiUITheme::Diorama;
		CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	}

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&UMordecaiInventoryWidget::ApplyTheme);
}

void UMordecaiInventoryWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Unbind();
	Super::NativeDestruct();
}

// ---------------------------------------------------------------------------
// Binding
// ---------------------------------------------------------------------------

void UMordecaiInventoryWidget::BindToInventory(UMordecaiInventoryComponent* Inventory, UMordecaiResourceLedger* Ledger)
{
	// Rebind-safe: drop any existing subscriptions first.
	Unbind();

	if (Inventory)
	{
		BoundInventory = Inventory;
		Inventory->OnInventoryChanged.AddDynamic(this, &UMordecaiInventoryWidget::HandleInventoryChanged);
	}

	if (Ledger)
	{
		BoundLedger = Ledger;
		Ledger->OnResourceChanged.AddDynamic(this, &UMordecaiInventoryWidget::HandleResourceChanged);
	}

	RebuildRowCache();
	RebuildLedgerCache();
	RefreshVisuals();
}

void UMordecaiInventoryWidget::Unbind()
{
	// Clears subscriptions only — the row caches intentionally survive so the
	// last-known state remains displayable after the source goes away.
	if (UMordecaiInventoryComponent* Inventory = BoundInventory.Get())
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UMordecaiInventoryWidget::HandleInventoryChanged);
	}
	BoundInventory.Reset();

	if (UMordecaiResourceLedger* Ledger = BoundLedger.Get())
	{
		Ledger->OnResourceChanged.RemoveDynamic(this, &UMordecaiInventoryWidget::HandleResourceChanged);
	}
	BoundLedger.Reset();
}

// ---------------------------------------------------------------------------
// Filter state
// ---------------------------------------------------------------------------

void UMordecaiInventoryWidget::SetFilter(EMordecaiInventoryFilter NewFilter)
{
	ActiveFilter = NewFilter;
	OnFilterChanged.Broadcast(FilterToName(NewFilter));
	RefreshVisuals();
}

// ---------------------------------------------------------------------------
// Inventory list
// ---------------------------------------------------------------------------

TArray<FMordecaiInventoryRowModel> UMordecaiInventoryWidget::GetVisibleRows() const
{
	TArray<FMordecaiInventoryRowModel> Result;
	Result.Reserve(CachedRows.Num());
	for (const FMordecaiInventoryRowModel& Row : CachedRows)
	{
		if (FilterMatchesType(ActiveFilter, Row.Type))
		{
			Result.Add(Row);
		}
	}
	return Result;
}

int32 UMordecaiInventoryWidget::GetVisibleRowCount() const
{
	int32 Count = 0;
	for (const FMordecaiInventoryRowModel& Row : CachedRows)
	{
		if (FilterMatchesType(ActiveFilter, Row.Type))
		{
			++Count;
		}
	}
	return Count;
}

// ---------------------------------------------------------------------------
// Placeholder text
// ---------------------------------------------------------------------------

FText UMordecaiInventoryWidget::GetListPlaceholderText() const
{
	if (!BoundInventory.IsValid())
	{
		return LOCTEXT("ListUnbound", "--");
	}
	if (CachedRows.Num() == 0 && CachedLedgerRows.Num() == 0)
	{
		return LOCTEXT("ListEmpty", "Inventory is empty.");
	}
	if (CachedRows.Num() > 0 && GetVisibleRowCount() == 0)
	{
		return LOCTEXT("ListFiltered", "No items match this filter.");
	}
	return FText::GetEmpty();
}

FText UMordecaiInventoryWidget::GetLedgerPlaceholderText() const
{
	if (!BoundLedger.IsValid())
	{
		return LOCTEXT("LedgerUnbound", "--");
	}
	if (CachedLedgerRows.Num() == 0)
	{
		return LOCTEXT("LedgerEmpty", "No resources stored.");
	}
	return FText::GetEmpty();
}

// ---------------------------------------------------------------------------
// Identify action
// ---------------------------------------------------------------------------

bool UMordecaiInventoryWidget::TryIdentify(const FGuid& InstanceId)
{
	UMordecaiInventoryComponent* Inventory = BoundInventory.Get();
	if (!Inventory)
	{
		return false;
	}

	const FMordecaiItemInstance* Instance = Inventory->FindInstance(InstanceId);
	if (!Instance || !Instance->ItemDefinition)
	{
		return false;
	}
	if (!Instance->ItemDefinition->UsesIdentification || Instance->IsIdentified())
	{
		return false;
	}

	UMordecaiIdentificationService* Service = ResolveIdentificationService();
	if (!Service)
	{
		return false;
	}

	// The service flips state through the component, whose OnInventoryChanged
	// (delta=0) triggers the row rebuild — no manual refresh here.
	return Service->IdentifyInstance(Inventory, InstanceId);
}

void UMordecaiInventoryWidget::SetIdentificationServiceOverride(UMordecaiIdentificationService* InService)
{
	ServiceOverride = InService;
}

// ---------------------------------------------------------------------------
// Internal
// ---------------------------------------------------------------------------

void UMordecaiInventoryWidget::HandleInventoryChanged(const FGuid& InstanceId, int32 QuantityDelta)
{
	RebuildRowCache();
	RefreshVisuals();
}

void UMordecaiInventoryWidget::HandleResourceChanged(FName ItemId, int32 NewCount)
{
	RebuildLedgerCache();
	RefreshVisuals();
}

void UMordecaiInventoryWidget::HandleFilterButtonClicked(FName FilterId)
{
	// Map the button id back to the enum via FilterToName round-trip
	for (uint8 Value = 0; Value <= static_cast<uint8>(EMordecaiInventoryFilter::Magical); ++Value)
	{
		const EMordecaiInventoryFilter Filter = static_cast<EMordecaiInventoryFilter>(Value);
		if (FilterToName(Filter) == FilterId)
		{
			SetFilter(Filter);
			return;
		}
	}
}

void UMordecaiInventoryWidget::HandleIdentifyButtonClicked(FName InstanceIdString)
{
	FGuid InstanceId;
	if (FGuid::Parse(InstanceIdString.ToString(), InstanceId))
	{
		SelectedInstanceId = InstanceId;
		TryIdentify(InstanceId);
	}
}

void UMordecaiInventoryWidget::HandleRowSelected(const FGuid& InstanceId)
{
	SelectItem(InstanceId);
}

void UMordecaiInventoryWidget::SelectItem(const FGuid& InstanceId)
{
	SelectedInstanceId = InstanceId;
	if (ItemListBox)
	{
		for (int32 i = 0; i < ItemListBox->GetChildrenCount(); ++i)
		{
			if (UPanelWidget* RowPanel = Cast<UPanelWidget>(ItemListBox->GetChildAt(i)))
			{
				for (int32 c = 0; c < RowPanel->GetChildrenCount(); ++c)
				{
					if (UMordecaiInventoryRowButton* RowBtn = Cast<UMordecaiInventoryRowButton>(RowPanel->GetChildAt(c)))
					{
						const bool bSel = RowBtn->GetRowInstanceId() == SelectedInstanceId;
						RowBtn->SetBackgroundColor(bSel ? CurrentThemeColors.PlateRaised : CurrentThemeColors.Plate);
					}
				}
			}
		}
	}
	RefreshSelectedItemCard();
}

void UMordecaiInventoryWidget::RefreshSelectedItemCard()
{
	if (!SelectedItemCard)
	{
		return;
	}

	const TArray<FMordecaiInventoryRowModel> Visible = GetVisibleRows();
	if (Visible.IsEmpty())
	{
		SelectedInstanceId.Invalidate();
		SelectedItemCard->ClearItem();
		SelectedItemCard->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FMordecaiInventoryRowModel* SelectedRow = nullptr;
	for (const FMordecaiInventoryRowModel& Row : Visible)
	{
		if (Row.InstanceId == SelectedInstanceId)
		{
			SelectedRow = &Row;
			break;
		}
	}
	if (!SelectedRow)
	{
		SelectedRow = &Visible[0];
		SelectedInstanceId = SelectedRow->InstanceId;
	}

	const UMordecaiInventoryComponent* Inventory = BoundInventory.Get();
	const FMordecaiItemInstance* Instance = Inventory ? Inventory->FindInstance(SelectedInstanceId) : nullptr;
	if (Instance && Instance->IsValid())
	{
		const UMordecaiWeaponDataAsset* EquippedWeapon = nullptr;
		if (const APawn* Pawn = GetOwningPlayerPawn())
		{
			if (const UMordecaiEquipmentComponent* Equip = Pawn->FindComponentByClass<UMordecaiEquipmentComponent>())
			{
				if (const FMordecaiWeaponInstance* MainHand = Equip->GetEquippedWeapon(EMordecaiEquipSlot::MainHand))
				{
					EquippedWeapon = MainHand->WeaponDataAsset;
				}
			}
		}
		SelectedItemCard->SetItemInstance(*Instance, nullptr, EquippedWeapon);
	}
	else
	{
		FMordecaiItemCardData Fallback;
		Fallback.Rarity = SelectedRow->Rarity;
		Fallback.ItemType = SelectedRow->Type;
		Fallback.DisplayName = SelectedRow->DisplayName;
		Fallback.Description = SelectedRow->Description;
		Fallback.Quantity = SelectedRow->Quantity;
		Fallback.bShowQuantity = SelectedRow->bShowQuantity;
		Fallback.bIsUnidentified = SelectedRow->bIsUnidentified;
		Fallback.bIsEquipped = SelectedRow->bIsEquipped;
		SelectedItemCard->SetItemData(Fallback);
	}
	SelectedItemCard->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UMordecaiInventoryWidget::RebuildRowCache()
{
	CachedRows.Reset();

	const UMordecaiInventoryComponent* Inventory = BoundInventory.Get();
	if (!Inventory)
	{
		return;
	}

	const TArray<FMordecaiItemInstance> Sorted = Inventory->GetSortedItems();
	CachedRows.Reserve(Sorted.Num());
	for (const FMordecaiItemInstance& Instance : Sorted)
	{
		const UMordecaiItemDefinition* Def = Instance.ItemDefinition;
		if (!Def)
		{
			continue;
		}

		FMordecaiInventoryRowModel Row;
		Row.InstanceId = Instance.InstanceId;
		Row.DisplayName = UMordecaiItemLibrary::GetDisplayName(Instance);
		Row.Description = UMordecaiItemLibrary::GetDescription(Instance);
		Row.Quantity = Instance.Quantity;
		Row.bShowQuantity = Def->IsStackable() && Instance.Quantity > 1;
		Row.Type = Def->ItemType;
		Row.Rarity = Def->Rarity;
		Row.bIsUnidentified = Def->UsesIdentification && !Instance.IsIdentified();
		Row.bIsEquipped = Instance.IsEquipped;
		Row.Icon = Def->Icon;
		CachedRows.Add(MoveTemp(Row));
	}
}

void UMordecaiInventoryWidget::RebuildLedgerCache()
{
	CachedLedgerRows.Reset();

	const UMordecaiResourceLedger* Ledger = BoundLedger.Get();
	if (!Ledger)
	{
		return;
	}

	const TArray<FMordecaiResourceEntry> Entries = Ledger->GetAllResources();
	CachedLedgerRows.Reserve(Entries.Num());
	for (const FMordecaiResourceEntry& Entry : Entries)
	{
		FMordecaiInventoryLedgerRow Row;
		Row.ItemId = Entry.ItemId;
		Row.DisplayName = Entry.Def ? Entry.Def->DisplayName : FText::FromName(Entry.ItemId);
		Row.Count = Entry.Count;
		CachedLedgerRows.Add(MoveTemp(Row));
	}

	CachedLedgerRows.Sort([](const FMordecaiInventoryLedgerRow& A, const FMordecaiInventoryLedgerRow& B)
	{
		return A.DisplayName.ToString().Compare(B.DisplayName.ToString(), ESearchCase::IgnoreCase) < 0;
	});
}

UMordecaiIdentificationService* UMordecaiInventoryWidget::ResolveIdentificationService() const
{
	if (UMordecaiIdentificationService* Override = ServiceOverride.Get())
	{
		return Override;
	}

	// UUserWidget::GetGameInstance() returns null (no crash) when the widget
	// has no world — headless test widgets resolve to no service here.
	UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UMordecaiIdentificationService>() : nullptr;
}

// ---------------------------------------------------------------------------
// Programmatic fallback layout (US-079 / US-108 Tin Tally InventoryTab)
// ---------------------------------------------------------------------------

void UMordecaiInventoryWidget::BuildDefaultLayout()
{
	UHorizontalBox* Root = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// --- Left column: wrapped filter bar over the item list ---
	UVerticalBox* ListColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ListColumn"));
	if (UHorizontalBoxSlot* ListColumnSlot = Root->AddChildToHorizontalBox(ListColumn))
	{
		ListColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ListColumnSlot->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
	}

	UWrapBox* WrapFilterBar = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("FilterBar"));
	WrapFilterBar->SetInnerSlotPadding(FVector2D(8.f, 8.f));
	FilterBar = WrapFilterBar;
	if (UVerticalBoxSlot* FilterSlot = ListColumn->AddChildToVerticalBox(FilterBar))
	{
		FilterSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	// Overlay centers the empty-state enamel tag inside the list area (#242)
	ListAreaOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ListAreaOverlay"));
	if (UVerticalBoxSlot* AreaSlot = ListColumn->AddChildToVerticalBox(ListAreaOverlay))
	{
		AreaSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	ItemListBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ItemListBox"));
	if (UOverlaySlot* ListSlot = ListAreaOverlay->AddChildToOverlay(ItemListBox))
	{
		ListSlot->SetHorizontalAlignment(HAlign_Fill);
		ListSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Single Tin Tally enamel-tag empty state (.tt-empty, AC-108.5 / #242)
	ListEmptyTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ListEmptyTag"));
	ListEmptyTag->SetPadding(FMargin(20.f, 10.f, 20.f, 10.f));
	if (UOverlaySlot* EmptyTagSlot = ListAreaOverlay->AddChildToOverlay(ListEmptyTag))
	{
		EmptyTagSlot->SetHorizontalAlignment(HAlign_Center);
		EmptyTagSlot->SetVerticalAlignment(VAlign_Center);
	}

	ListPlaceholder = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ListPlaceholder"));
	ListPlaceholder->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(ListPlaceholder, TEXT("ui_label"));
	ListEmptyTag->SetContent(ListPlaceholder);

	// --- Right column: focused ItemCard (when items present) + auto-stored resource ledger ---
	UVerticalBox* RightColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RightColumn"));
	if (UHorizontalBoxSlot* RightColSlot = Root->AddChildToHorizontalBox(RightColumn))
	{
		RightColSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		RightColSlot->SetVerticalAlignment(VAlign_Fill);
	}

	SelectedItemCard = WidgetTree->ConstructWidget<UMordecaiItemCardWidget>(UMordecaiItemCardWidget::StaticClass(), TEXT("SelectedItemCard"));
	SelectedItemCard->SetCompactMode(true);
	SelectedItemCard->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* CardSlot = RightColumn->AddChildToVerticalBox(SelectedItemCard))
	{
		CardSlot->SetHorizontalAlignment(HAlign_Fill);
		CardSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	LedgerPanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LedgerPanelBorder"));
	LedgerPanelBorder->SetPadding(FMargin(14.f, 12.f, 14.f, 12.f));
	if (UVerticalBoxSlot* LedgerPanelSlot = RightColumn->AddChildToVerticalBox(LedgerPanelBorder))
	{
		LedgerPanelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LedgerPanelSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UVerticalBox* LedgerColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LedgerColumn"));
	LedgerPanelBorder->SetContent(LedgerColumn);

	LedgerHeader = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LedgerHeader"));
	LedgerHeader->SetText(LOCTEXT("LedgerHeader", "Stored Resources"));
	MordecaiUITypography::Apply(LedgerHeader, TEXT("ui_title"));
	if (UVerticalBoxSlot* HeaderSlot = LedgerColumn->AddChildToVerticalBox(LedgerHeader))
	{
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	LedgerBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LedgerBox"));
	LedgerColumn->AddChildToVerticalBox(LedgerBox);

	LedgerEmptyTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LedgerEmptyTag"));
	LedgerEmptyTag->SetPadding(FMargin(16.f, 8.f, 16.f, 8.f));
	if (UVerticalBoxSlot* LedgerEmptySlot = LedgerColumn->AddChildToVerticalBox(LedgerEmptyTag))
	{
		LedgerEmptySlot->SetHorizontalAlignment(HAlign_Center);
		LedgerEmptySlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}

	LedgerPlaceholder = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LedgerPlaceholder"));
	LedgerPlaceholder->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(LedgerPlaceholder, TEXT("ui_label"));
	LedgerEmptyTag->SetContent(LedgerPlaceholder);
}

void UMordecaiInventoryWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;

	const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
	auto ApplyEmptyTagStyle = [OutlineW, &Colors](UBorder* TagBorder)
	{
		if (!TagBorder)
		{
			return;
		}
		FSlateBrush TagBrush;
		TagBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
		TagBrush.TintColor = FSlateColor(FLinearColor::White);
		TagBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(10.f), FSlateColor(Colors.Ink), OutlineW);
		TagBorder->SetBrush(TagBrush);
		TagBorder->SetBrushColor(Colors.Enamel);
	};

	ApplyEmptyTagStyle(ListEmptyTag);
	ApplyEmptyTagStyle(LedgerEmptyTag);

	if (LedgerPanelBorder)
	{
		FSlateBrush LedgerBrush;
		LedgerBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
		LedgerBrush.TintColor = FSlateColor(FLinearColor::White);
		LedgerBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(10.f), FSlateColor(Colors.Lip), 2.f);
		LedgerPanelBorder->SetBrush(LedgerBrush);
		LedgerPanelBorder->SetBrushColor(Colors.PlateRaised);
	}

	if (LedgerHeader)
	{
		LedgerHeader->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	if (ListPlaceholder)
	{
		ListPlaceholder->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}

	if (LedgerPlaceholder)
	{
		LedgerPlaceholder->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}

	RefreshVisuals();
}

FLinearColor UMordecaiInventoryWidget::GetThemeRarityColor(EMordecaiItemRarity Rarity) const
{
	switch (Rarity)
	{
	case EMordecaiItemRarity::Common: return CurrentThemeColors.RarityCommon;
	case EMordecaiItemRarity::Green:  return CurrentThemeColors.RarityGreen;
	case EMordecaiItemRarity::Blue:   return CurrentThemeColors.RarityBlue;
	case EMordecaiItemRarity::Purple: return CurrentThemeColors.RarityPurple;
	case EMordecaiItemRarity::Red:    return CurrentThemeColors.RarityRed;
	case EMordecaiItemRarity::Gold:   return CurrentThemeColors.RarityGold;
	default:                          return CurrentThemeColors.RarityCommon;
	}
}

void UMordecaiInventoryWidget::RefreshVisuals()
{
	if (!WidgetTree || !ItemListBox)
	{
		return; // Headless (NewObject) widgets carry no visual tree — caches are the API
	}

	const float OutlineW = CurrentTheme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	// --- Filter bar: one button per filter, active one highlighted in Tin Tally Enamel/Ink ---
	if (FilterBar)
	{
		FilterBar->ClearChildren();
		for (uint8 Value = 0; Value <= static_cast<uint8>(EMordecaiInventoryFilter::Magical); ++Value)
		{
			const EMordecaiInventoryFilter Filter = static_cast<EMordecaiInventoryFilter>(Value);
			const bool bActive = Filter == ActiveFilter;

			UMordecaiTabButton* Button = WidgetTree->ConstructWidget<UMordecaiTabButton>(UMordecaiTabButton::StaticClass());
			Button->InitButton(FilterToName(Filter));
			Button->OnClickedWithId.AddUniqueDynamic(this, &UMordecaiInventoryWidget::HandleFilterButtonClicked);

			FButtonStyle FilterStyle;
			auto MakePill = [&](const FLinearColor& Tint, const FLinearColor& Outline) -> FSlateBrush
			{
				FSlateBrush Brush;
				Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
				Brush.TintColor = FSlateColor(Tint);
				Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(8.f), FSlateColor(Outline), OutlineW);
				return Brush;
			};
			FilterStyle.Normal = MakePill(FLinearColor::White, CurrentThemeColors.Ink);
			FilterStyle.Hovered = MakePill(FLinearColor(1.1f, 1.1f, 1.1f, 1.f), CurrentThemeColors.Focus);
			FilterStyle.Pressed = MakePill(FLinearColor(0.92f, 0.92f, 0.92f, 1.f), CurrentThemeColors.Ink);
			FilterStyle.NormalPadding = FMargin(14.f, 5.f, 14.f, 5.f);
			FilterStyle.PressedPadding = FMargin(14.f, 6.f, 14.f, 4.f);
			Button->SetStyle(FilterStyle);
			Button->SetBackgroundColor(bActive ? CurrentThemeColors.Enamel : CurrentThemeColors.PlateRaised);

			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromName(FilterToName(Filter)));
			Label->SetColorAndOpacity(FSlateColor(bActive ? CurrentThemeColors.Ink : CurrentThemeColors.TextMuted));
			Button->AddChild(Label);

			if (UWrapBox* WrapBar = Cast<UWrapBox>(FilterBar.Get()))
			{
				if (UWrapBoxSlot* ButtonSlot = WrapBar->AddChildToWrapBox(Button))
				{
					ButtonSlot->SetPadding(FMargin(0.f));
				}
			}
			else
			{
				FilterBar->AddChild(Button);
			}
		}
	}

	// --- Item list: row select button, rarity-colored name, equipped pill, "?" + Identify ---
	ItemListBox->ClearChildren();
	const TArray<FMordecaiInventoryRowModel> VisibleRows = GetVisibleRows();

	// Keep SelectedInstanceId pointing at a visible row when any exist.
	bool bSelectedVisible = false;
	for (const FMordecaiInventoryRowModel& Row : VisibleRows)
	{
		if (Row.InstanceId == SelectedInstanceId)
		{
			bSelectedVisible = true;
			break;
		}
	}
	if (!bSelectedVisible)
	{
		SelectedInstanceId = VisibleRows.IsEmpty() ? FGuid() : VisibleRows[0].InstanceId;
	}

	UTexture2D* PinTex = Cast<UTexture2D>(FSoftObjectPath(
		TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_pin.T_UI_Glyph_pin")).TryLoad());

	for (int32 RowIdx = 0; RowIdx < VisibleRows.Num(); ++RowIdx)
	{
		const FMordecaiInventoryRowModel& Row = VisibleRows[RowIdx];
		const bool bIsSelected = (Row.InstanceId == SelectedInstanceId);

		// UOverlay is a UPanelWidget so GatherInventoryTab's FirstTextChild(RowOverlay) and
		// direct UMordecaiTabButton lookup find NameText and IdentifyButton cleanly.
		UOverlay* RowOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());

		UMordecaiInventoryRowButton* RowBtn = WidgetTree->ConstructWidget<UMordecaiInventoryRowButton>(
			UMordecaiInventoryRowButton::StaticClass(),
			FName(*FString::Printf(TEXT("ItemRow_%d"), RowIdx)));
		RowBtn->InitRow(Row.InstanceId);
		RowBtn->OnRowSelected.AddUniqueDynamic(this, &UMordecaiInventoryWidget::HandleRowSelected);
		FButtonStyle RowStyle;
		auto MakeRowBrush = [&](const FLinearColor& Tint, const FLinearColor& Outline) -> FSlateBrush
		{
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.TintColor = FSlateColor(Tint);
			Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(6.f), FSlateColor(Outline), 1.5f);
			return Brush;
		};
		RowStyle.Normal = MakeRowBrush(FLinearColor::White, CurrentThemeColors.Lip);
		RowStyle.Hovered = MakeRowBrush(FLinearColor(1.08f, 1.08f, 1.08f, 1.f), CurrentThemeColors.Focus);
		RowStyle.Pressed = MakeRowBrush(FLinearColor(0.95f, 0.95f, 0.95f, 1.f), CurrentThemeColors.Focus);
		RowStyle.NormalPadding = FMargin(0.f);
		RowStyle.PressedPadding = FMargin(0.f);
		RowBtn->SetStyle(RowStyle);
		RowBtn->SetBackgroundColor(bIsSelected ? CurrentThemeColors.PlateRaised : CurrentThemeColors.Plate);
		if (UOverlaySlot* BtnSlot = RowOverlay->AddChildToOverlay(RowBtn))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Fill);
			BtnSlot->SetVerticalAlignment(VAlign_Fill);
			BtnSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 2.f));
		}

		FString NameString = Row.DisplayName.ToString();
		if (Row.bShowQuantity)
		{
			NameString += FString::Printf(TEXT("  x%d"), Row.Quantity);
		}
		if (Row.bIsUnidentified)
		{
			NameString = TEXT("? ") + NameString;
		}

		UTextBlock* NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameText->SetText(FText::FromString(NameString));
		MordecaiUITypography::Apply(NameText, TEXT("ui_label"));
		NameText->SetColorAndOpacity(FSlateColor(GetThemeRarityColor(Row.Rarity)));
		NameText->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UOverlaySlot* NameSlot = RowOverlay->AddChildToOverlay(NameText))
		{
			NameSlot->SetHorizontalAlignment(HAlign_Left);
			NameSlot->SetVerticalAlignment(VAlign_Center);
			NameSlot->SetPadding(FMargin(10.f, 8.f, 120.f, 8.f));
		}

		if (Row.bIsUnidentified)
		{
			UMordecaiTabButton* IdentifyButton = WidgetTree->ConstructWidget<UMordecaiTabButton>(UMordecaiTabButton::StaticClass());
			IdentifyButton->InitButton(FName(*Row.InstanceId.ToString()));
			IdentifyButton->OnClickedWithId.AddUniqueDynamic(this, &UMordecaiInventoryWidget::HandleIdentifyButtonClicked);

			FButtonStyle IdentifyStyle;
			FSlateBrush IdBrush;
			IdBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
			IdBrush.TintColor = FSlateColor(FLinearColor::White);
			IdBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(8.f), FSlateColor(CurrentThemeColors.Ink), OutlineW);
			IdentifyStyle.Normal = IdBrush;
			IdentifyStyle.Hovered = IdBrush;
			IdentifyStyle.Hovered.OutlineSettings.Color = FSlateColor(CurrentThemeColors.Focus);
			IdentifyStyle.Pressed = IdBrush;
			IdentifyStyle.NormalPadding = FMargin(12.f, 4.f, 12.f, 4.f);
			IdentifyStyle.PressedPadding = FMargin(12.f, 5.f, 12.f, 3.f);
			IdentifyButton->SetStyle(IdentifyStyle);
			IdentifyButton->SetBackgroundColor(CurrentThemeColors.Enamel);

			UTextBlock* IdentifyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			IdentifyLabel->SetText(LOCTEXT("IdentifyButton", "Identify"));
			MordecaiUITypography::Apply(IdentifyLabel, TEXT("ui_label"));
			IdentifyLabel->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
			IdentifyButton->AddChild(IdentifyLabel);

			if (UOverlaySlot* IdentifySlot = RowOverlay->AddChildToOverlay(IdentifyButton))
			{
				IdentifySlot->SetHorizontalAlignment(HAlign_Right);
				IdentifySlot->SetVerticalAlignment(VAlign_Center);
				IdentifySlot->SetPadding(FMargin(0.f, 4.f, 8.f, 4.f));
			}
		}

		if (Row.bIsEquipped)
		{
			UBorder* Pill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			FSlateBrush PillBrush;
			PillBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
			PillBrush.TintColor = FSlateColor(CurrentThemeColors.Plate);
			PillBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(8.f), FSlateColor(CurrentThemeColors.Rim), 2.f);
			Pill->SetBrush(PillBrush);
			Pill->SetPadding(FMargin(8.f, 3.f, 10.f, 3.f));
			Pill->SetVisibility(ESlateVisibility::HitTestInvisible);

			UHorizontalBox* PillRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Pill->SetContent(PillRow);

			if (PinTex)
			{
				USizeBox* PinBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				PinBox->SetWidthOverride(14.f);
				PinBox->SetHeightOverride(14.f);
				UImage* PinImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
				PinImg->SetBrushFromTexture(PinTex, false);
				PinImg->SetColorAndOpacity(CurrentThemeColors.Text);
				PinBox->SetContent(PinImg);
				if (UHorizontalBoxSlot* PSlot = PillRow->AddChildToHorizontalBox(PinBox))
				{
					PSlot->SetVerticalAlignment(VAlign_Center);
					PSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
				}
			}

			UTextBlock* PillText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			PillText->SetText(LOCTEXT("RowEquippedPill", "Equipped"));
			MordecaiUITypography::Apply(PillText, TEXT("ui_label"));
			PillText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
			PillRow->AddChildToHorizontalBox(PillText);

			if (UOverlaySlot* PillSlot = RowOverlay->AddChildToOverlay(Pill))
			{
				PillSlot->SetHorizontalAlignment(HAlign_Right);
				PillSlot->SetVerticalAlignment(VAlign_Center);
				PillSlot->SetPadding(FMargin(0.f, 4.f, Row.bIsUnidentified ? 112.f : 8.f, 4.f));
			}
		}

		ItemListBox->AddChild(RowOverlay);
	}

	if (SelectedItemCard)
	{
		SelectedItemCard->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
	}
	RefreshSelectedItemCard();

	if (ListPlaceholder)
	{
		const FText Placeholder = GetListPlaceholderText();
		const ESlateVisibility EmptyVis = Placeholder.IsEmpty()
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible;
		ListPlaceholder->SetText(Placeholder);
		ListPlaceholder->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
		ListPlaceholder->SetVisibility(EmptyVis);
		if (ListEmptyTag)
		{
			ListEmptyTag->SetVisibility(EmptyVis);
		}
	}

	// --- Ledger panel (direct UTextBlock children per bridge contract) ---
	if (LedgerBox)
	{
		LedgerBox->ClearChildren();
		for (const FMordecaiInventoryLedgerRow& LedgerRow : CachedLedgerRows)
		{
			UTextBlock* EntryText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			EntryText->SetText(FText::Format(LOCTEXT("LedgerEntryFormat", "{0}  x{1}"),
				LedgerRow.DisplayName, FText::AsNumber(LedgerRow.Count)));
			MordecaiUITypography::Apply(EntryText, TEXT("ui_label"));
			EntryText->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
			if (UVerticalBoxSlot* EntrySlot = LedgerBox->AddChildToVerticalBox(EntryText))
			{
				EntrySlot->SetPadding(FMargin(0.f, 2.f, 0.f, 4.f));
			}
		}
	}

	if (LedgerPlaceholder)
	{
		const FText Placeholder = GetLedgerPlaceholderText();
		const ESlateVisibility EmptyVis = Placeholder.IsEmpty()
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible;
		LedgerPlaceholder->SetText(Placeholder);
		LedgerPlaceholder->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
		LedgerPlaceholder->SetVisibility(EmptyVis);
		if (LedgerEmptyTag)
		{
			LedgerEmptyTag->SetVisibility(EmptyVis);
		}
	}
}

#undef LOCTEXT_NAMESPACE
