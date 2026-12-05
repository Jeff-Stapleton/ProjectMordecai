// Project Mordecai — Inventory Widget Tests (US-071)
// NullRHI-compatible headless tests covering binding lifecycle, flat list
// display, category filtering, ledger panel, identify dispatch, empty states,
// and rebuild-on-delegate behavior.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "ICommonInputModule.h"
#include "Engine/GameInstance.h"

#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WrapBox.h"
#include "Engine/UserInterfaceSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "InputCoreTypes.h"
#include "Mordecai/Items/MordecaiIdentificationService.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemInstance.h"
#include "Mordecai/Items/MordecaiItemLibrary.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"
#include "Mordecai/UI/MordecaiInventoryWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuWidget.h"
#include "Mordecai/UI/MordecaiTabButton.h"
#include "Rendering/DrawElements.h"
#include "Tests/Recovery/MordecaiRecoveryTestEnv.h"
#include "Types/PaintArgs.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SVirtualWindow.h"
#include "MordecaiInventoryWidgetTestHelpers.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

namespace MordecaiInventoryWidgetTestHelpers
{
	static UMordecaiItemDefinition* MakeDef(
		FName ItemId,
		EMordecaiItemType Type,
		EMordecaiItemRarity Rarity = EMordecaiItemRarity::Common,
		const TCHAR* DisplayName = TEXT("Test Item"))
	{
		UMordecaiItemDefinition* Def = NewObject<UMordecaiItemDefinition>();
		Def->ItemId = ItemId;
		Def->ItemType = Type;
		Def->Rarity = Rarity;
		Def->DisplayName = FText::FromString(DisplayName);
		Def->Description = FText::FromString(FString::Printf(TEXT("%s description"), DisplayName));
		return Def;
	}

	static UMordecaiItemDefinition* MakeStackableDef(FName ItemId, EMordecaiItemType Type, int32 MaxStack = 20)
	{
		UMordecaiItemDefinition* Def = MakeDef(ItemId, Type);
		Def->Stackable = true;
		Def->MaxStackSize = MaxStack;
		return Def;
	}

	static UMordecaiItemDefinition* MakeAutoStoreDef(FName ItemId, const TCHAR* DisplayName)
	{
		UMordecaiItemDefinition* Def = MakeDef(ItemId, EMordecaiItemType::Material, EMordecaiItemRarity::Common, DisplayName);
		Def->AutoStoreOnPickup = true;
		return Def;
	}

	/** Magical item that uses identification and starts Unidentified. */
	static UMordecaiItemDefinition* MakeUnidentifiedDef(FName ItemId)
	{
		UMordecaiItemDefinition* Def = MakeDef(ItemId, EMordecaiItemType::MagicalItem, EMordecaiItemRarity::Purple, TEXT("Amulet of Testing"));
		Def->Subtype = FName(TEXT("Amulet"));
		Def->ShortDescription = FText::FromString(TEXT("An amulet."));
		Def->UsesIdentification = true;
		Def->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;
		return Def;
	}

	/** Inventory component with a wired sibling ledger. */
	static UMordecaiInventoryComponent* MakeInv(UMordecaiResourceLedger** OutLedger = nullptr)
	{
		UMordecaiInventoryComponent* Inv = NewObject<UMordecaiInventoryComponent>();
		UMordecaiResourceLedger* Led = NewObject<UMordecaiResourceLedger>();
		Inv->SetResourceLedger(Led);
		if (OutLedger)
		{
			*OutLedger = Led;
		}
		return Inv;
	}

	static UMordecaiInventoryWidget* MakeWidget()
	{
		return NewObject<UMordecaiInventoryWidget>(GetTransientPackage());
	}

	/** Identification service with a transient GameInstance outer (subsystem requires it). */
	static UMordecaiIdentificationService* MakeService()
	{
		UGameInstance* GI = NewObject<UGameInstance>();
		return NewObject<UMordecaiIdentificationService>(GI);
	}

	static void PaintWindow(
		UUserWidget* Widget,
		const TSharedRef<SWidget>& SlateWidget,
		const TSharedRef<SVirtualWindow>& Window,
		const FVector2D& ViewportSize,
		float UserScale = 1.f)
	{
		const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(
			FIntPoint(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y)));
		const float DrawScale = DPIScale * UserScale;
		const FVector2D LogicalSize = ViewportSize / DrawScale;
		Window->Resize(LogicalSize);
		Widget->ForceLayoutPrepass();
		SlateWidget->SlatePrepass(DrawScale);

		const FGeometry RootGeometry = FGeometry::MakeRoot(
			LogicalSize, FSlateLayoutTransform(DrawScale));
		const FSlateRect CullingRect = RootGeometry.GetLayoutBoundingRect();
		FHittestGrid& HitTestGrid = Window->GetHittestGrid();
		HitTestGrid.Clear();
		HitTestGrid.SetHittestArea(CullingRect.GetTopLeft(), CullingRect.GetSize());
		FSlateWindowElementList DrawElements(Window);
		const FPaintArgs PaintArgs(
			nullptr, HitTestGrid, FVector2D::ZeroVector,
			FApp::GetCurrentTime(), 0.f);
		SlateWidget->Paint(
			PaintArgs, RootGeometry, CullingRect, DrawElements, 0,
			FWidgetStyle(), true);
	}

	static TSharedRef<SVirtualWindow> PaintForCachedGeometry(
		UUserWidget* Widget,
		const TSharedRef<SWidget>& SlateWidget,
		const FVector2D& ViewportSize,
		float UserScale = 1.f)
	{
		const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(
			FIntPoint(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y)));
		const FVector2D LogicalSize = ViewportSize / (DPIScale * UserScale);
		TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(LogicalSize);
		Window->SetContent(SlateWidget);
		PaintWindow(Widget, SlateWidget, Window, ViewportSize, UserScale);
		return Window;
	}

	static FSlateRect CachedRect(const UWidget* Widget)
	{
		return Widget->GetCachedGeometry().GetLayoutBoundingRect();
	}

	static FString RectString(const FSlateRect& Rect)
	{
		return FString::Printf(
			TEXT("[%.1f,%.1f]-[%.1f,%.1f]"),
			Rect.Left, Rect.Top, Rect.Right, Rect.Bottom);
	}

	static bool ContainsRect(const FSlateRect& Outer, const FSlateRect& Inner)
	{
		constexpr float Tolerance = 0.1f;
		return Inner.Left >= Outer.Left - Tolerance
			&& Inner.Top >= Outer.Top - Tolerance
			&& Inner.Right <= Outer.Right + Tolerance
			&& Inner.Bottom <= Outer.Bottom + Tolerance;
	}

	static bool Intersects(const FSlateRect& A, const FSlateRect& B)
	{
		return A.Left < B.Right && A.Right > B.Left
			&& A.Top < B.Bottom && A.Bottom > B.Top;
	}

	static UMordecaiTabButton* FindFilterButton(
		const UPanelWidget* FilterPanel,
		FName ButtonId)
	{
		if (!FilterPanel)
		{
			return nullptr;
		}
		for (UWidget* Child : FilterPanel->GetAllChildren())
		{
			UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child);
			if (Button && Button->GetButtonId() == ButtonId)
			{
				return Button;
			}
		}
		return nullptr;
	}

	static void AdvanceWrapBoxFrame(UPanelWidget* FilterPanel)
	{
		const TSharedPtr<SWidget> CachedWidget =
			FilterPanel ? FilterPanel->GetCachedWidget() : nullptr;
		if (!CachedWidget.IsValid())
		{
			return;
		}

		// SWrapBox::Tick copies the allotted width into PreferredSize. The
		// command-line paint harness has no Slate tick loop, so mirror that
		// one assignment before painting the settled frame.
		const FGeometry Geometry = FilterPanel->GetCachedGeometry();
		CachedWidget->Tick(Geometry, FApp::GetCurrentTime(), 0.f);
		StaticCastSharedPtr<SWrapBox>(CachedWidget)->SetWrapSize(
			Geometry.GetLocalSize().X);
	}
}


// ===========================================================================
// 1. Mordecai.UI.Inventory.BindsAndUnbinds (AC-071.2, AC-071.3)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_BindsAndUnbinds,
	"Mordecai.UI.Inventory.BindsAndUnbinds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_BindsAndUnbinds::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	UMordecaiInventoryWidget* Widget = MakeWidget();

	Widget->BindToInventory(Inv, Ledger);
	TestTrue("Bound to inventory", Widget->IsBoundToInventory());
	TestTrue("Bound to ledger", Widget->IsBoundToLedger());

	// Change while bound propagates
	Inv->AddItem(MakeDef(FName("Sword_A"), EMordecaiItemType::Weapon), 1);
	TestEqual("1 row after add while bound", Widget->GetCachedRowCount(), 1);

	// Unbind clears handles — further changes do NOT propagate
	Widget->Unbind();
	TestFalse("Not bound to inventory after Unbind", Widget->IsBoundToInventory());
	TestFalse("Not bound to ledger after Unbind", Widget->IsBoundToLedger());

	Inv->AddItem(MakeDef(FName("Sword_B"), EMordecaiItemType::Weapon), 1);
	TestEqual("Row cache unchanged after unbound add", Widget->GetCachedRowCount(), 1);

	return true;
}

// ===========================================================================
// 2. Mordecai.UI.Inventory.GracefulWithoutBinding (AC-071.2, AC-071.11)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_GracefulWithoutBinding,
	"Mordecai.UI.Inventory.GracefulWithoutBinding",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_GracefulWithoutBinding::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(nullptr, nullptr);

	TestFalse("Not bound to inventory", Widget->IsBoundToInventory());
	TestFalse("Not bound to ledger", Widget->IsBoundToLedger());
	TestEqual("List placeholder is --", Widget->GetListPlaceholderText().ToString(), FString(TEXT("--")));
	TestEqual("Ledger placeholder is --", Widget->GetLedgerPlaceholderText().ToString(), FString(TEXT("--")));

	// Filter changes must not crash and produce zero rows
	Widget->SetFilter(EMordecaiInventoryFilter::Weapons);
	TestEqual("Zero visible rows unbound", Widget->GetVisibleRowCount(), 0);
	Widget->SetFilter(EMordecaiInventoryFilter::All);
	TestEqual("Still zero visible rows", Widget->GetVisibleRowCount(), 0);

	return true;
}

// ===========================================================================
// 3. Mordecai.UI.Inventory.DisplaysFlatList (AC-071.4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_DisplaysFlatList,
	"Mordecai.UI.Inventory.DisplaysFlatList",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_DisplaysFlatList::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);

	// Different types/sort buckets so GetSortedItems() order is non-trivial
	Inv->AddItem(MakeDef(FName("Ore_A"),    EMordecaiItemType::Material, EMordecaiItemRarity::Common, TEXT("Iron Ore")), 1);
	Inv->AddItem(MakeDef(FName("Sword_A"),  EMordecaiItemType::Weapon,   EMordecaiItemRarity::Blue,   TEXT("Test Sword")), 1);
	Inv->AddItem(MakeDef(FName("Potion_A"), EMordecaiItemType::Consumable, EMordecaiItemRarity::Green, TEXT("Test Potion")), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	const TArray<FMordecaiItemInstance> Sorted = Inv->GetSortedItems();
	const TArray<FMordecaiInventoryRowModel> Rows = Widget->GetVisibleRows();

	TestEqual("3 rows for 3 instances", Rows.Num(), 3);
	if (Rows.Num() == Sorted.Num())
	{
		for (int32 i = 0; i < Rows.Num(); ++i)
		{
			TestEqual(FString::Printf(TEXT("Row %d matches GetSortedItems order"), i),
				Rows[i].InstanceId, Sorted[i].InstanceId);
			TestEqual(FString::Printf(TEXT("Row %d type matches"), i),
				Rows[i].Type, Sorted[i].ItemDefinition->ItemType);
			TestEqual(FString::Printf(TEXT("Row %d rarity matches"), i),
				Rows[i].Rarity, Sorted[i].ItemDefinition->Rarity);
			TestFalse(FString::Printf(TEXT("Row %d has display name"), i), Rows[i].DisplayName.IsEmpty());
		}
	}

	// Quantity badge: shown only when IsStackable() and Quantity > 1
	Inv->AddItem(MakeStackableDef(FName("Arrow_A"), EMordecaiItemType::Consumable), 5);
	const TArray<FMordecaiInventoryRowModel> Rows2 = Widget->GetVisibleRows();
	bool bFoundStack = false;
	for (const FMordecaiInventoryRowModel& Row : Rows2)
	{
		if (Row.Quantity == 5)
		{
			bFoundStack = true;
			TestTrue("Stack of 5 shows quantity", Row.bShowQuantity);
		}
		else
		{
			TestFalse("Singletons hide quantity", Row.bShowQuantity);
		}
	}
	TestTrue("Stackable row present", bFoundStack);

	return true;
}

// ===========================================================================
// 4. Mordecai.UI.Inventory.RowUsesLibraryDisplayName (AC-071.5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_RowUsesLibraryDisplayName,
	"Mordecai.UI.Inventory.RowUsesLibraryDisplayName",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_RowUsesLibraryDisplayName::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	const FGuid Id = Inv->AddItem(MakeUnidentifiedDef(FName("Amulet_A")), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	const FMordecaiItemInstance* Inst = Inv->FindInstance(Id);
	TestNotNull("Instance exists", Inst);

	const TArray<FMordecaiInventoryRowModel> Rows = Widget->GetVisibleRows();
	TestEqual("1 row", Rows.Num(), 1);
	if (Rows.Num() == 1 && Inst)
	{
		// Must match the library exactly (partial-info form for unidentified)
		TestEqual("Row display name = library display name",
			Rows[0].DisplayName.ToString(), UMordecaiItemLibrary::GetDisplayName(*Inst).ToString());
		TestTrue("Partial-info name contains 'Unidentified'",
			Rows[0].DisplayName.ToString().Contains(TEXT("Unidentified")));
		TestFalse("Real name hidden while unidentified",
			Rows[0].DisplayName.ToString().Contains(TEXT("Amulet of Testing")));

		TestEqual("Row description = library description",
			Rows[0].Description.ToString(), UMordecaiItemLibrary::GetDescription(*Inst).ToString());
		TestTrue("Unidentified badge set", Rows[0].bIsUnidentified);
	}

	return true;
}

// ===========================================================================
// 5. Mordecai.UI.Inventory.RarityColorMap (AC-071.6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_RarityColorMap,
	"Mordecai.UI.Inventory.RarityColorMap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_RarityColorMap::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	const TArray<EMordecaiItemRarity> Rarities = {
		EMordecaiItemRarity::Common, EMordecaiItemRarity::Green, EMordecaiItemRarity::Blue,
		EMordecaiItemRarity::Purple, EMordecaiItemRarity::Red, EMordecaiItemRarity::Gold
	};

	// All 6 rarities map to distinct colors
	TArray<FLinearColor> Colors;
	for (EMordecaiItemRarity Rarity : Rarities)
	{
		Colors.Add(UMordecaiInventoryWidget::GetRarityColor(Rarity));
	}
	for (int32 i = 0; i < Colors.Num(); ++i)
	{
		for (int32 j = i + 1; j < Colors.Num(); ++j)
		{
			TestFalse(FString::Printf(TEXT("Colors %d and %d are distinct"), i, j), Colors[i] == Colors[j]);
		}
	}

	// Common is Gray: equal RGB channels, not black, not white
	const FLinearColor Common = UMordecaiInventoryWidget::GetRarityColor(EMordecaiItemRarity::Common);
	TestEqual("Common R == G", Common.R, Common.G);
	TestEqual("Common G == B", Common.G, Common.B);
	TestTrue("Common not black", Common.R > 0.0f);
	TestTrue("Common not white", Common.R < 1.0f);

	// Accessor agrees with the constexpr palette in the header
	TestEqual("Common matches header constant", Common, UMordecaiInventoryWidget::RarityColorCommon);
	TestEqual("Gold matches header constant",
		UMordecaiInventoryWidget::GetRarityColor(EMordecaiItemRarity::Gold), UMordecaiInventoryWidget::RarityColorGold);

	return true;
}

// ===========================================================================
// 6. Mordecai.UI.Inventory.FilterRestrictsList (AC-071.7, AC-071.8)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_FilterRestrictsList,
	"Mordecai.UI.Inventory.FilterRestrictsList",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_FilterRestrictsList::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	Inv->AddItem(MakeDef(FName("Sword_A"),  EMordecaiItemType::Weapon), 1);
	Inv->AddItem(MakeDef(FName("Helm_A"),   EMordecaiItemType::Armor), 1);
	// Materials in inventory (NOT auto-stored) — both Material and TownResource
	Inv->AddItem(MakeDef(FName("Ore_A"),    EMordecaiItemType::Material), 1);
	Inv->AddItem(MakeDef(FName("Lumber_A"), EMordecaiItemType::TownResource), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	TestEqual("Default filter is All", Widget->GetFilter(), EMordecaiInventoryFilter::All);
	TestEqual("All shows 4 rows", Widget->GetVisibleRowCount(), 4);

	Widget->SetFilter(EMordecaiInventoryFilter::Weapons);
	const TArray<FMordecaiInventoryRowModel> WeaponRows = Widget->GetVisibleRows();
	TestEqual("Weapons filter shows 1 row", WeaponRows.Num(), 1);
	if (WeaponRows.Num() == 1)
	{
		TestEqual("Weapon row type", WeaponRows[0].Type, EMordecaiItemType::Weapon);
	}

	// Materials filter includes both Material and TownResource
	Widget->SetFilter(EMordecaiInventoryFilter::Materials);
	const TArray<FMordecaiInventoryRowModel> MaterialRows = Widget->GetVisibleRows();
	TestEqual("Materials filter shows 2 rows", MaterialRows.Num(), 2);
	for (const FMordecaiInventoryRowModel& Row : MaterialRows)
	{
		TestTrue("Material row is Material or TownResource",
			Row.Type == EMordecaiItemType::Material || Row.Type == EMordecaiItemType::TownResource);
	}

	// Static mapping: Magical includes MagicalItem and UpgradeKey; Quest includes QuestItem
	TestTrue("Magical matches MagicalItem",
		UMordecaiInventoryWidget::FilterMatchesType(EMordecaiInventoryFilter::Magical, EMordecaiItemType::MagicalItem));
	TestTrue("Magical matches UpgradeKey",
		UMordecaiInventoryWidget::FilterMatchesType(EMordecaiInventoryFilter::Magical, EMordecaiItemType::UpgradeKey));
	TestTrue("Quest matches QuestItem",
		UMordecaiInventoryWidget::FilterMatchesType(EMordecaiInventoryFilter::Quest, EMordecaiItemType::QuestItem));
	TestFalse("Weapons does not match Armor",
		UMordecaiInventoryWidget::FilterMatchesType(EMordecaiInventoryFilter::Weapons, EMordecaiItemType::Armor));

	return true;
}

// ===========================================================================
// 7. Mordecai.UI.Inventory.FilterFiresDelegate (AC-071.9)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_FilterFiresDelegate,
	"Mordecai.UI.Inventory.FilterFiresDelegate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_FilterFiresDelegate::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiInventoryWidget* Widget = MakeWidget();
	UMordecaiInventoryFilterDelegateSpy* Spy = NewObject<UMordecaiInventoryFilterDelegateSpy>();
	Widget->OnFilterChanged.AddDynamic(Spy, &UMordecaiInventoryFilterDelegateSpy::Handle);

	Widget->SetFilter(EMordecaiInventoryFilter::Weapons);
	TestEqual("Fires exactly once per call", Spy->EventCount, 1);
	TestEqual("Filter id is Weapons", Spy->LastFilterId, FName(TEXT("Weapons")));

	Widget->SetFilter(EMordecaiInventoryFilter::Materials);
	TestEqual("Second call fires once more", Spy->EventCount, 2);
	TestEqual("Filter id is Materials", Spy->LastFilterId, FName(TEXT("Materials")));

	return true;
}

// ===========================================================================
// 8. Mordecai.UI.Inventory.LedgerPanelShowsResources (AC-071.10)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_LedgerPanelShowsResources,
	"Mordecai.UI.Inventory.LedgerPanelShowsResources",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_LedgerPanelShowsResources::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	// Names chosen so alphabetical order differs from insertion order
	Inv->PickupItem(MakeAutoStoreDef(FName("Zinc_A"),  TEXT("Zinc Ore")), 3);
	Inv->PickupItem(MakeAutoStoreDef(FName("Amber_A"), TEXT("Amber Resin")), 7);

	const TArray<FMordecaiInventoryLedgerRow> Rows = Widget->GetLedgerRows();
	TestEqual("2 ledger rows", Rows.Num(), 2);
	if (Rows.Num() == 2)
	{
		TestEqual("Alphabetical first: Amber Resin", Rows[0].DisplayName.ToString(), FString(TEXT("Amber Resin")));
		TestEqual("Amber count 7", Rows[0].Count, 7);
		TestEqual("Alphabetical second: Zinc Ore", Rows[1].DisplayName.ToString(), FString(TEXT("Zinc Ore")));
		TestEqual("Zinc count 3", Rows[1].Count, 3);
	}

	// Auto-stored items never appear in the item list
	TestEqual("Item list stays empty", Widget->GetCachedRowCount(), 0);

	return true;
}

// ===========================================================================
// 9. Mordecai.UI.Inventory.LedgerEmptyStateMessage (AC-071.11)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_LedgerEmptyStateMessage,
	"Mordecai.UI.Inventory.LedgerEmptyStateMessage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_LedgerEmptyStateMessage::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	TestEqual("Empty bound ledger placeholder",
		Widget->GetLedgerPlaceholderText().ToString(), FString(TEXT("No resources stored.")));

	// Once a resource lands, the placeholder clears
	Inv->PickupItem(MakeAutoStoreDef(FName("Ore_A"), TEXT("Iron Ore")), 1);
	TestTrue("Placeholder empty when ledger has entries", Widget->GetLedgerPlaceholderText().IsEmpty());

	return true;
}

// ===========================================================================
// 10. Mordecai.UI.Inventory.IdentifyActionFlipsState (AC-071.12, AC-071.13)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_IdentifyActionFlipsState,
	"Mordecai.UI.Inventory.IdentifyActionFlipsState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_IdentifyActionFlipsState::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	const FGuid Id = Inv->AddItem(MakeUnidentifiedDef(FName("Amulet_Id")), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);
	Widget->SetIdentificationServiceOverride(MakeService());

	// Pre-state: unidentified badge, partial-info name
	{
		const TArray<FMordecaiInventoryRowModel> Rows = Widget->GetVisibleRows();
		TestEqual("1 row before identify", Rows.Num(), 1);
		if (Rows.Num() == 1)
		{
			TestTrue("Row unidentified before", Rows[0].bIsUnidentified);
		}
	}

	TestTrue("TryIdentify returns true", Widget->TryIdentify(Id));

	const FMordecaiItemInstance* Inst = Inv->FindInstance(Id);
	TestNotNull("Instance still exists", Inst);
	if (Inst)
	{
		TestTrue("Instance now identified", Inst->IsIdentified());
	}

	// Row rebuilt automatically via OnInventoryChanged (delta=0) — no manual refresh
	{
		const TArray<FMordecaiInventoryRowModel> Rows = Widget->GetVisibleRows();
		TestEqual("1 row after identify", Rows.Num(), 1);
		if (Rows.Num() == 1)
		{
			TestFalse("Row identified after", Rows[0].bIsUnidentified);
			TestEqual("Row shows identified name",
				Rows[0].DisplayName.ToString(), FString(TEXT("Amulet of Testing")));
		}
	}

	return true;
}

// ===========================================================================
// 11. Mordecai.UI.Inventory.IdentifyNoopOnIdentified (AC-071.14)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_IdentifyNoopOnIdentified,
	"Mordecai.UI.Inventory.IdentifyNoopOnIdentified",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_IdentifyNoopOnIdentified::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	// Plain identified weapon (no identification flow at all)
	const FGuid PlainId = Inv->AddItem(MakeDef(FName("Sword_Plain"), EMordecaiItemType::Weapon), 1);
	// Magical item, already identified via the service
	const FGuid MagicId = Inv->AddItem(MakeUnidentifiedDef(FName("Amulet_Done")), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);
	Widget->SetIdentificationServiceOverride(MakeService());

	TestTrue("Setup: identify magical item", Widget->TryIdentify(MagicId));

	TestFalse("Already-identified magical item rejected", Widget->TryIdentify(MagicId));
	TestFalse("Non-identification item rejected", Widget->TryIdentify(PlainId));

	const FMordecaiItemInstance* Inst = Inv->FindInstance(MagicId);
	if (Inst)
	{
		TestTrue("State unchanged (still identified)", Inst->IsIdentified());
	}

	return true;
}

// ===========================================================================
// 12. Mordecai.UI.Inventory.IdentifyNoopOnMissingInstance (AC-071.14)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_IdentifyNoopOnMissingInstance,
	"Mordecai.UI.Inventory.IdentifyNoopOnMissingInstance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_IdentifyNoopOnMissingInstance::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	Inv->AddItem(MakeUnidentifiedDef(FName("Amulet_X")), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);
	Widget->SetIdentificationServiceOverride(MakeService());

	TestFalse("Unknown InstanceId returns false", Widget->TryIdentify(FGuid::NewGuid()));
	TestFalse("Invalid (zero) guid returns false", Widget->TryIdentify(FGuid()));

	return true;
}

// ===========================================================================
// 13. Mordecai.UI.Inventory.IdentifyWithoutServiceSubsystem (AC-071.14)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_IdentifyWithoutServiceSubsystem,
	"Mordecai.UI.Inventory.IdentifyWithoutServiceSubsystem",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_IdentifyWithoutServiceSubsystem::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	const FGuid Id = Inv->AddItem(MakeUnidentifiedDef(FName("Amulet_NoSvc")), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);
	// No service override and no world/GameInstance on this widget — the
	// subsystem lookup must fail gracefully.

	TestFalse("No service available returns false", Widget->TryIdentify(Id));

	const FMordecaiItemInstance* Inst = Inv->FindInstance(Id);
	if (Inst)
	{
		TestFalse("Instance stays unidentified", Inst->IsIdentified());
	}

	return true;
}

// ===========================================================================
// 14. Mordecai.UI.Inventory.EmptyInventoryShowsPlaceholder (AC-071.15)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_EmptyInventoryShowsPlaceholder,
	"Mordecai.UI.Inventory.EmptyInventoryShowsPlaceholder",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_EmptyInventoryShowsPlaceholder::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	TestEqual("Empty inventory + empty ledger placeholder",
		Widget->GetListPlaceholderText().ToString(), FString(TEXT("Inventory is empty.")));

	// Adding an item clears the placeholder
	Inv->AddItem(MakeDef(FName("Sword_A"), EMordecaiItemType::Weapon), 1);
	TestTrue("Placeholder empty when items exist", Widget->GetListPlaceholderText().IsEmpty());

	return true;
}

// ===========================================================================
// 15. Mordecai.UI.Inventory.FilterHidesAllShowsAltPlaceholder (AC-071.15)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_FilterHidesAllShowsAltPlaceholder,
	"Mordecai.UI.Inventory.FilterHidesAllShowsAltPlaceholder",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_FilterHidesAllShowsAltPlaceholder::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);
	Inv->AddItem(MakeDef(FName("Sword_A"), EMordecaiItemType::Weapon), 1);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);

	Widget->SetFilter(EMordecaiInventoryFilter::Consumables);
	TestEqual("Zero visible rows under filter", Widget->GetVisibleRowCount(), 0);
	TestEqual("Alt placeholder when filter hides all",
		Widget->GetListPlaceholderText().ToString(), FString(TEXT("No items match this filter.")));

	// Back to All restores the list, placeholder clears
	Widget->SetFilter(EMordecaiInventoryFilter::All);
	TestEqual("Row visible again", Widget->GetVisibleRowCount(), 1);
	TestTrue("Placeholder cleared", Widget->GetListPlaceholderText().IsEmpty());

	return true;
}

// ===========================================================================
// 16. Mordecai.UI.Inventory.RebuildsOnInventoryChanged (AC-071.2, AC-071.4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_RebuildsOnInventoryChanged,
	"Mordecai.UI.Inventory.RebuildsOnInventoryChanged",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_RebuildsOnInventoryChanged::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);
	TestEqual("Starts empty", Widget->GetVisibleRowCount(), 0);

	// Add after binding → row appears without manual refresh
	const FGuid Id = Inv->AddItem(MakeDef(FName("Sword_A"), EMordecaiItemType::Weapon), 1);
	TestEqual("Row appears after add", Widget->GetVisibleRowCount(), 1);

	// Remove → row disappears
	TestTrue("Remove succeeds", Inv->RemoveItem(Id, 1));
	TestEqual("Row disappears after remove", Widget->GetVisibleRowCount(), 0);

	return true;
}

// ===========================================================================
// 17. Mordecai.UI.Inventory.RebuildsOnResourceChanged (AC-071.2, AC-071.10)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_RebuildsOnResourceChanged,
	"Mordecai.UI.Inventory.RebuildsOnResourceChanged",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_RebuildsOnResourceChanged::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiResourceLedger* Ledger = nullptr;
	UMordecaiInventoryComponent* Inv = MakeInv(&Ledger);

	UMordecaiInventoryWidget* Widget = MakeWidget();
	Widget->BindToInventory(Inv, Ledger);
	TestEqual("Ledger panel starts empty", Widget->GetLedgerRows().Num(), 0);

	UMordecaiItemDefinition* OreDef = MakeAutoStoreDef(FName("Ore_A"), TEXT("Iron Ore"));

	// Auto-store after binding → ledger panel updates without manual refresh
	Inv->PickupItem(OreDef, 2);
	{
		const TArray<FMordecaiInventoryLedgerRow> Rows = Widget->GetLedgerRows();
		TestEqual("1 ledger row after pickup", Rows.Num(), 1);
		if (Rows.Num() == 1)
		{
			TestEqual("Count is 2", Rows[0].Count, 2);
		}
	}

	// Second pickup accumulates
	Inv->PickupItem(OreDef, 3);
	{
		const TArray<FMordecaiInventoryLedgerRow> Rows = Widget->GetLedgerRows();
		TestEqual("Still 1 ledger row", Rows.Num(), 1);
		if (Rows.Num() == 1)
		{
			TestEqual("Count accumulated to 5", Rows[0].Count, 5);
		}
	}

	return true;
}

// ===========================================================================
// 18. Mordecai.UI.Inventory.RegistersWithPauseMenu (AC-071.1)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_RegistersWithPauseMenu,
	"Mordecai.UI.Inventory.RegistersWithPauseMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_RegistersWithPauseMenu::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	UMordecaiPauseMenuWidget* PauseMenu = NewObject<UMordecaiPauseMenuWidget>(GetTransientPackage());

	UMordecaiInventoryWidget::RegisterWithPauseMenu(PauseMenu);

	const FMordecaiPauseMenuTabEntry* Tab = PauseMenu->GetTabModel().FindTab(UMordecaiInventoryWidget::GetInventoryTabId());
	TestNotNull("'inventory' tab registered", Tab);
	if (Tab)
	{
		TestEqual("Tab content class is the inventory widget",
			Tab->ContentWidgetClass.Get(), UMordecaiInventoryWidget::StaticClass());
	}

	// Null pause menu must not crash
	UMordecaiInventoryWidget::RegisterWithPauseMenu(nullptr);

	return true;
}

// ===========================================================================
// 19. Mordecai.UI.Inventory.FilterBarStaysInsideListColumn (issue #37)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_FilterBarStaysInsideListColumn,
	"Mordecai.UI.Inventory.FilterBarStaysInsideListColumn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_FilterBarStaysInsideListColumn::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	using namespace MordecaiRecoveryTest;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled player world", Env.SetupWithController()))
	{
		return true;
	}

	struct FGeometryCase
	{
		FVector2D Viewport;
		float UserScale;
		const TCHAR* Label;
	};
	const FGeometryCase Cases[] = {
		{ FVector2D(1920.f, 1080.f), 1.f, TEXT("1920x1080") },
		{ FVector2D(1280.f, 720.f), 1.f, TEXT("1280x720") },
		{ FVector2D(1280.f, 720.f), 1.5f, TEXT("1280x720 at 150% UI/text scale") },
	};
	ICommonInputModule::GetSettings().LoadData();
	for (const FGeometryCase& GeometryCase : Cases)
	{
		// Each case gets a fresh Slate tree so its first paint really exercises
		// SWrapBox's default 500 px preferred size.
		UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
		PauseMenu->SetActiveTab(UMordecaiInventoryWidget::GetInventoryTabId());
		UMordecaiInventoryWidget* Inventory =
			Cast<UMordecaiInventoryWidget>(PauseMenu->GetCurrentContentWidget());
		TestNotNull(
			FString::Printf(TEXT("%s real pause menu hosts the inventory widget"), GeometryCase.Label),
			Inventory);
		if (!Inventory)
		{
			continue;
		}

		UPanelWidget* FilterPanel = Inventory->WidgetTree
			? Cast<UPanelWidget>(Inventory->WidgetTree->FindWidget(TEXT("FilterBar")))
			: nullptr;
		UVerticalBox* ListColumn = Inventory->WidgetTree
			? Cast<UVerticalBox>(Inventory->WidgetTree->FindWidget(TEXT("ListColumn")))
			: nullptr;
		UScrollBox* ItemListBox = Inventory->WidgetTree
			? Cast<UScrollBox>(Inventory->WidgetTree->FindWidget(TEXT("ItemListBox")))
			: nullptr;
		UTextBlock* LedgerHeader = Inventory->WidgetTree
			? Cast<UTextBlock>(Inventory->WidgetTree->FindWidget(TEXT("LedgerHeader")))
			: nullptr;
		TestNotNull(
			FString::Printf(TEXT("%s FilterBar exists"), GeometryCase.Label), FilterPanel);
		TestNotNull(
			FString::Printf(TEXT("%s ListColumn exists"), GeometryCase.Label), ListColumn);
		TestNotNull(
			FString::Printf(TEXT("%s ItemListBox exists"), GeometryCase.Label), ItemListBox);
		TestNotNull(
			FString::Printf(TEXT("%s LedgerHeader exists"), GeometryCase.Label), LedgerHeader);
		TestNotNull(
			FString::Printf(TEXT("%s FilterBar is a UWrapBox"), GeometryCase.Label),
			Cast<UWrapBox>(FilterPanel));
		if (!FilterPanel || !ListColumn || !ItemListBox || !LedgerHeader)
		{
			continue;
		}
		TestEqual(
			FString::Printf(TEXT("%s all eight shipping filters exist"), GeometryCase.Label),
			FilterPanel->GetChildrenCount(),
			8);

		const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(
			FIntPoint(
				FMath::RoundToInt(GeometryCase.Viewport.X),
				FMath::RoundToInt(GeometryCase.Viewport.Y)));
		if (GeometryCase.Viewport.Y == 720.f)
		{
			TestTrue(
				FString::Printf(TEXT("%s uses the configured ~0.666 DPI curve: %.3f"),
					GeometryCase.Label, DPIScale),
				FMath::IsNearlyEqual(DPIScale, 0.666f, 0.001f));
		}

		TSharedRef<SWidget> PauseMenuSlate = PauseMenu->TakeWidget();
		TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(
			PauseMenu,
			PauseMenuSlate,
			GeometryCase.Viewport,
			GeometryCase.UserScale);
		const FSlateRect FirstFrameItemListRect = CachedRect(ItemListBox);
		TestTrue(
			FString::Printf(TEXT("%s first-frame ItemListBox has non-empty rect %s"),
				GeometryCase.Label, *RectString(FirstFrameItemListRect)),
			FirstFrameItemListRect.Right > FirstFrameItemListRect.Left
				&& FirstFrameItemListRect.Bottom > FirstFrameItemListRect.Top);
		for (int32 Index = 0; Index < FilterPanel->GetChildrenCount(); ++Index)
		{
			const FSlateRect FirstFrameButtonRect =
				CachedRect(FilterPanel->GetChildAt(Index));
			TestTrue(
				FString::Printf(TEXT("%s first-frame filter %d has non-empty rect %s"),
					GeometryCase.Label, Index, *RectString(FirstFrameButtonRect)),
				FirstFrameButtonRect.Right > FirstFrameButtonRect.Left
					&& FirstFrameButtonRect.Bottom > FirstFrameButtonRect.Top);
			TestFalse(
				FString::Printf(
					TEXT("%s first-frame filter %d %s does not overlap ItemListBox %s"),
					GeometryCase.Label,
					Index,
					*RectString(FirstFrameButtonRect),
					*RectString(FirstFrameItemListRect)),
				Intersects(FirstFrameButtonRect, FirstFrameItemListRect));
		}

		// UWrapBox starts with a 500 px desired WrapSize. Its allotted width
		// propagates through the parent layout over the next two tick/paint
		// cycles, matching the settled shipping frame.
		for (int32 SettleFrame = 0; SettleFrame < 2; ++SettleFrame)
		{
			AdvanceWrapBoxFrame(FilterPanel);
			PaintWindow(
				PauseMenu,
				PauseMenuSlate,
				Window,
				GeometryCase.Viewport,
				GeometryCase.UserScale);
		}
		const FSlateRect ListRect = CachedRect(ListColumn);
		const FSlateRect ItemListRect = CachedRect(ItemListBox);
		const FSlateRect HeaderRect = CachedRect(LedgerHeader);
		TestTrue(
			FString::Printf(TEXT("%s ListColumn has layout geometry %s"),
				GeometryCase.Label, *RectString(ListRect)),
			ListRect.Right > ListRect.Left && ListRect.Bottom > ListRect.Top);
		TestTrue(
			FString::Printf(TEXT("%s ItemListBox has layout geometry %s"),
				GeometryCase.Label, *RectString(ItemListRect)),
			ItemListRect.Right > ItemListRect.Left && ItemListRect.Bottom > ItemListRect.Top);
		TestTrue(
			FString::Printf(TEXT("%s LedgerHeader has layout geometry %s"),
				GeometryCase.Label, *RectString(HeaderRect)),
			HeaderRect.Right > HeaderRect.Left && HeaderRect.Bottom > HeaderRect.Top);

		FSlateRect FiltersRect(
			TNumericLimits<float>::Max(), TNumericLimits<float>::Max(),
			TNumericLimits<float>::Lowest(), TNumericLimits<float>::Lowest());
		TSet<int32> FilterRows;
		for (int32 Index = 0; Index < FilterPanel->GetChildrenCount(); ++Index)
		{
			const UWidget* Button = FilterPanel->GetChildAt(Index);
			const FSlateRect ButtonRect = CachedRect(Button);
			TestTrue(
				FString::Printf(TEXT("%s filter %d has non-empty rect %s"),
					GeometryCase.Label, Index, *RectString(ButtonRect)),
				ButtonRect.Right > ButtonRect.Left && ButtonRect.Bottom > ButtonRect.Top);
			FiltersRect.Left = FMath::Min(FiltersRect.Left, ButtonRect.Left);
			FiltersRect.Top = FMath::Min(FiltersRect.Top, ButtonRect.Top);
			FiltersRect.Right = FMath::Max(FiltersRect.Right, ButtonRect.Right);
			FiltersRect.Bottom = FMath::Max(FiltersRect.Bottom, ButtonRect.Bottom);
			FilterRows.Add(FMath::RoundToInt(ButtonRect.Top));
			TestTrue(
				FString::Printf(
					TEXT("%s filter %d %s stays inside ListColumn %s"),
					GeometryCase.Label, Index, *RectString(ButtonRect),
					*RectString(ListRect)),
				ContainsRect(ListRect, ButtonRect));
			TestFalse(
				FString::Printf(
					TEXT("%s filter %d %s does not intersect ItemListBox %s"),
					GeometryCase.Label, Index, *RectString(ButtonRect),
					*RectString(ItemListRect)),
				Intersects(ButtonRect, ItemListRect));
			TestFalse(
				FString::Printf(
					TEXT("%s filter %d %s does not intersect LedgerHeader %s"),
					GeometryCase.Label, Index, *RectString(ButtonRect),
					*RectString(HeaderRect)),
				Intersects(ButtonRect, HeaderRect));
		}
		TestEqual(
			FString::Printf(TEXT("%s filter bar preserves the current three-row fallback"), GeometryCase.Label),
			FilterRows.Num(),
			3);
		AddInfo(FString::Printf(
			TEXT("%s geometry: DPI=%.3f, user scale=%.2f, FilterBarLocal=(%.1f,%.1f), ListColumn=%s, ItemListBox=%s, LedgerHeader=%s, filters=%s across %d rows"),
			GeometryCase.Label, DPIScale, GeometryCase.UserScale,
			FilterPanel->GetCachedGeometry().GetLocalSize().X,
			FilterPanel->GetCachedGeometry().GetLocalSize().Y,
			*RectString(ListRect),
			*RectString(ItemListRect), *RectString(HeaderRect),
			*RectString(FiltersRect), FilterRows.Num()));
	}

	return true;
}

// ===========================================================================
// 20. Mordecai.UI.Inventory.FilterBarDirectionalNavigation (issue #176)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_FilterBarDirectionalNavigation,
	"Mordecai.UI.Inventory.FilterBarDirectionalNavigation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_FilterBarDirectionalNavigation::RunTest(const FString& Parameters)
{
	using namespace MordecaiInventoryWidgetTestHelpers;
	using namespace MordecaiRecoveryTest;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled player world", Env.SetupWithController()))
	{
		return true;
	}

	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	PauseMenu->SetActiveTab(UMordecaiInventoryWidget::GetInventoryTabId());
	UMordecaiInventoryWidget* Inventory =
		Cast<UMordecaiInventoryWidget>(PauseMenu->GetCurrentContentWidget());
	UPanelWidget* FilterPanel = Inventory && Inventory->WidgetTree
		? Inventory->WidgetTree->FindWidget<UPanelWidget>(TEXT("FilterBar"))
		: nullptr;
	TestNotNull("real pause menu hosts the inventory filter bar", FilterPanel);
	if (!FilterPanel)
	{
		return true;
	}

	UMordecaiTabButton* All = FindFilterButton(FilterPanel, TEXT("All"));
	UMordecaiTabButton* Trinkets = FindFilterButton(FilterPanel, TEXT("Trinkets"));
	UMordecaiTabButton* Consumables = FindFilterButton(FilterPanel, TEXT("Consumables"));
	UMordecaiTabButton* Quest = FindFilterButton(FilterPanel, TEXT("Quest"));
	UMordecaiTabButton* Magical = FindFilterButton(FilterPanel, TEXT("Magical"));
	TestNotNull("All filter exists", All);
	TestNotNull("Trinkets filter exists", Trinkets);
	TestNotNull("Consumables filter exists", Consumables);
	TestNotNull("Quest filter exists", Quest);
	TestNotNull("Magical filter exists", Magical);
	if (!All || !Trinkets || !Consumables || !Quest || !Magical)
	{
		return true;
	}

	ICommonInputModule::GetSettings().LoadData();
	TSharedRef<SWidget> PauseMenuSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(
		PauseMenu,
		PauseMenuSlate,
		FVector2D(1280.f, 720.f));
	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	for (int32 SettleFrame = 0; SettleFrame < 2; ++SettleFrame)
	{
		AdvanceWrapBoxFrame(FilterPanel);
		PaintWindow(
			PauseMenu,
			PauseMenuSlate,
			Window,
			FVector2D(1280.f, 720.f));
	}
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	auto ButtonForSlateWidget = [FilterPanel](const TSharedPtr<SWidget>& SlateWidget)
		-> UMordecaiTabButton*
	{
		for (UWidget* Child : FilterPanel->GetAllChildren())
		{
			UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child);
			if (Button && Button->GetCachedWidget() == SlateWidget)
			{
				return Button;
			}
		}
		return nullptr;
	};

	auto NavigateWithKey = [&Slate, &ButtonForSlateWidget](
		UMordecaiTabButton* Source,
		const FKey& Key,
		EUINavigation ExpectedDirection)
		-> UMordecaiTabButton*
	{
		const FKeyEvent KeyEvent(
			Key,
			FModifierKeysState(),
			0,
			false,
			0,
			0);
		const EUINavigation Direction = Slate.GetNavigationDirectionFromKey(KeyEvent);
		if (Direction != ExpectedDirection)
		{
			return nullptr;
		}
		Slate.ClearUserFocus(0);
		Slate.NavigateFromWidget(
			0,
			Source->GetCachedWidget(),
			TArray<EUINavigation>{Direction});
		return ButtonForSlateWidget(Slate.GetUserFocusedWidget(0));
	};

	UMordecaiTabButton* KeyboardDown =
		NavigateWithKey(All, EKeys::Down, EUINavigation::Down);
	TestNotNull("keyboard Down from row 1 reaches a filter", KeyboardDown);
	if (KeyboardDown)
	{
		TestEqual(
			"keyboard Down from All lands on Consumables",
			KeyboardDown,
			Consumables);
	}

	UMordecaiTabButton* GamepadDown =
		NavigateWithKey(Trinkets, EKeys::Gamepad_DPad_Down, EUINavigation::Down);
	TestNotNull("gamepad D-pad Down from row 1 reaches a filter", GamepadDown);
	if (GamepadDown)
	{
		TestEqual(
			"gamepad D-pad Down from Trinkets lands on Quest",
			GamepadDown,
			Quest);
	}

	UMordecaiTabButton* KeyboardRight =
		NavigateWithKey(Trinkets, EKeys::Right, EUINavigation::Right);
	const FKeyEvent RightKeyEvent(
		EKeys::Right,
		FModifierKeysState(),
		0,
		false,
		0,
		0);
	TestEqual(
		"keyboard Right resolves to spatial Right navigation",
		Slate.GetNavigationDirectionFromKey(RightKeyEvent),
		EUINavigation::Right);
	TestNull(
		"Right from Trinkets stops at the row edge instead of wrapping to Consumables",
		KeyboardRight);
	UMordecaiTabButton* KeyboardDownToFinalRow =
		NavigateWithKey(Consumables, EKeys::Down, EUINavigation::Down);
	TestEqual(
		"Down from Consumables reaches the final Magical filter",
		KeyboardDownToFinalRow,
		Magical);
	AddInfo(FString::Printf(
		TEXT("current spatial navigation: Down from All -> %s, D-pad Down from Trinkets -> %s, Right from Trinkets -> %s, Down from Consumables -> %s"),
		KeyboardDown ? *KeyboardDown->GetButtonId().ToString() : TEXT("<none>"),
		GamepadDown ? *GamepadDown->GetButtonId().ToString() : TEXT("<none>"),
		KeyboardRight ? *KeyboardRight->GetButtonId().ToString() : TEXT("<none>"),
		KeyboardDownToFinalRow ? *KeyboardDownToFinalRow->GetButtonId().ToString() : TEXT("<none>")));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
