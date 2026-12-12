// Project Mordecai — Tin Tally Pause Shell and Tabs Tests (US-108, US-242)
// NullRHI-compatible headless tests covering AC-108.1..6 and AC-242.1..6:
//   1. Mordecai.UI.PauseShell.FinalGeometryAndBindings
//   2. Mordecai.UI.PauseShell.FocusAndSelection
//   3. Mordecai.UI.PauseShell.FocusSurvivesTabSelectionAndThemeSwitch
//   4. Mordecai.UI.PauseShell.SkillPointsFitsInsidePlate
//   5. Mordecai.UI.PauseShell.FocusVisibleBehavior
//   6. Mordecai.UI.PauseShell.TabGlyphsAndHoverPressGeometry
//   7. Mordecai.UI.PauseShell.Responsive4x3AndCodeHealth
//   8. Mordecai.UI.Inventory.FilterWrapNoLedgerOverlap

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "ICommonInputModule.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WrapBox.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/UserInterfaceSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HAL/PlatformMisc.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/Events.h"
#include "Input/HittestGrid.h"
#include "InputCoreTypes.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"
#include "Mordecai/UI/MordecaiCharacterSheetWidget.h"
#include "Mordecai/UI/MordecaiFeatDisplayWidget.h"
#include "Mordecai/UI/MordecaiInventoryWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuPlaceholderWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuWidget.h"
#include "Mordecai/UI/MordecaiSkillTreeWidget.h"
#include "Mordecai/UI/MordecaiTabButton.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Rendering/DrawElements.h"
#include "Tests/Recovery/MordecaiRecoveryTestEnv.h"
#include "Types/PaintArgs.h"
#include "UObject/UnrealType.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SVirtualWindow.h"

namespace MordecaiPauseShellTestHelpers
{
	using namespace MordecaiRecoveryTest;

	struct FThemedPauseEnv : FRecoveryControlledTestEnv
	{
		UGameInstance* GameInstance = nullptr;
		UGameViewportClient* ViewportClient = nullptr;
		bool bPlayerAdded = false;

		bool SetupThemed()
		{
			if (!SetupWithController())
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World->SetGameInstance(GameInstance);
			ViewportClient = NewObject<UGameViewportClient>(GEngine);
			if (FWorldContext* Context = GEngine ? GEngine->GetWorldContextFromWorld(World) : nullptr)
			{
				Context->OwningGameInstance = GameInstance;
				ViewportClient->Init(*Context, GameInstance, false);
				Context->GameViewport = ViewportClient;
			}
			GameInstance->AddLocalPlayer(LocalPlayer, FPlatformMisc::GetPlatformUserForUserIndex(0));
			LocalPlayer->ViewportClient = ViewportClient;
			bPlayerAdded = true;
			return LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>() != nullptr
				&& LocalPlayer->GetSubsystem<UCommonInputSubsystem>() != nullptr;
		}

		void TeardownThemed()
		{
			if (bPlayerAdded && LocalPlayer)
			{
				LocalPlayer->PlayerRemoved();
			}
			bPlayerAdded = false;
			if (World)
			{
				if (GEngine)
				{
					if (FWorldContext* Context = GEngine->GetWorldContextFromWorld(World))
					{
						if (Context->GameViewport == ViewportClient)
						{
							Context->GameViewport = nullptr;
						}
						if (Context->OwningGameInstance == GameInstance)
						{
							Context->OwningGameInstance = nullptr;
						}
					}
				}
				World->SetGameInstance(nullptr);
			}
			ViewportClient = nullptr;
			GameInstance = nullptr;
			TeardownWithController();
		}
	};

	template <typename T>
	T* Find(const UUserWidget* Owner, const TCHAR* Name)
	{
		return Owner && Owner->WidgetTree
			? Cast<T>(Owner->WidgetTree->FindWidget(FName(Name)))
			: nullptr;
	}

	static void PaintWindowLogical(
		UUserWidget* Widget,
		const TSharedRef<SWidget>& SlateWidget,
		const TSharedRef<SVirtualWindow>& Window,
		const FVector2D& LogicalSize,
		float DPIScale)
	{
		Window->Resize(LogicalSize);

		auto DoPaintPass = [&]()
		{
			Widget->ForceLayoutPrepass();
			SlateWidget->SlatePrepass(DPIScale);

			const FGeometry RootGeometry = FGeometry::MakeRoot(
				LogicalSize, FSlateLayoutTransform(DPIScale));
			const FSlateRect CullingRect = RootGeometry.GetLayoutBoundingRect();
			FHittestGrid& HitTestGrid = Window->GetHittestGrid();
			HitTestGrid.Clear();
			HitTestGrid.SetHittestArea(CullingRect.GetTopLeft(), CullingRect.GetSize());
			FSlateWindowElementList DrawElements(Window);
			const FPaintArgs PaintArgs(
				&Window.Get(), HitTestGrid, FVector2D::ZeroVector,
				FApp::GetCurrentTime(), 0.f);
			SlateWidget->Paint(
				PaintArgs, RootGeometry, CullingRect, DrawElements, 0,
				FWidgetStyle(), true);
			return RootGeometry;
		};

		const FGeometry RootGeo = DoPaintPass();
		SlateWidget->Tick(RootGeo, FApp::GetCurrentTime(), 1.f / 60.f);
		DoPaintPass();
	}

	/** Performs a single Slate frame (Prepass + Paint only; NO Tick, NO second Paint pass) so any one-frame lag fails. */
	static void PaintSingleFrame(
		UUserWidget* Widget,
		const TSharedRef<SWidget>& SlateWidget,
		const TSharedRef<SVirtualWindow>& Window,
		const FVector2D& ViewportSize)
	{
		const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(
			FIntPoint(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y)));
		const FVector2D LogicalSize = ViewportSize / DPIScale;
		Window->Resize(LogicalSize);

		Widget->ForceLayoutPrepass();
		SlateWidget->SlatePrepass(DPIScale);

		const FGeometry RootGeometry = FGeometry::MakeRoot(
			LogicalSize, FSlateLayoutTransform(DPIScale));
		const FSlateRect CullingRect = RootGeometry.GetLayoutBoundingRect();
		FHittestGrid& HitTestGrid = Window->GetHittestGrid();
		HitTestGrid.Clear();
		HitTestGrid.SetHittestArea(CullingRect.GetTopLeft(), CullingRect.GetSize());
		FSlateWindowElementList DrawElements(Window);
		const FPaintArgs PaintArgs(
			&Window.Get(), HitTestGrid, FVector2D::ZeroVector,
			FApp::GetCurrentTime(), 0.f);
		SlateWidget->Paint(
			PaintArgs, RootGeometry, CullingRect, DrawElements, 0,
			FWidgetStyle(), true);
	}

	static void PaintWindow(
		UUserWidget* Widget,
		const TSharedRef<SWidget>& SlateWidget,
		const TSharedRef<SVirtualWindow>& Window,
		const FVector2D& ViewportSize)
	{
		const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(
			FIntPoint(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y)));
		const FVector2D LogicalSize = ViewportSize / DPIScale;
		PaintWindowLogical(Widget, SlateWidget, Window, LogicalSize, DPIScale);
	}

	static TSharedPtr<SWidget> FindFirstSlateByType(const TSharedRef<SWidget>& Root, FName TypeName)
	{
		if (Root->GetType() == TypeName)
		{
			return Root;
		}
		FChildren* Children = Root->GetChildren();
		if (!Children)
		{
			return nullptr;
		}
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (TSharedPtr<SWidget> Match = FindFirstSlateByType(Children->GetChildAt(Index), TypeName))
			{
				return Match;
			}
		}
		return nullptr;
	}

	static TSharedRef<SVirtualWindow> PaintForCachedGeometry(
		UUserWidget* Widget,
		const TSharedRef<SWidget>& SlateWidget,
		const FVector2D& ViewportSize)
	{
		const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(
			FIntPoint(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y)));
		const FVector2D LogicalSize = ViewportSize / DPIScale;
		TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(LogicalSize);
		Window->SetContent(SlateWidget);
		PaintWindow(Widget, SlateWidget, Window, ViewportSize);
		return Window;
	}

	static FSlateRect CachedRect(const UWidget* Widget)
	{
		return Widget ? Widget->GetCachedGeometry().GetLayoutBoundingRect() : FSlateRect();
	}

	static FString RectString(const FSlateRect& Rect)
	{
		return FString::Printf(
			TEXT("[%.1f,%.1f]-[%.1f,%.1f] (%.1fx%.1f)"),
			Rect.Left, Rect.Top, Rect.Right, Rect.Bottom,
			Rect.Right - Rect.Left, Rect.Bottom - Rect.Top);
	}

	static bool RectMatchesBox(
		const FSlateRect& Actual,
		float Left,
		float Top,
		float Right,
		float Bottom,
		float Tolerance = 2.5f)
	{
		return FMath::Abs(Actual.Left - Left) <= Tolerance
			&& FMath::Abs(Actual.Top - Top) <= Tolerance
			&& FMath::Abs(Actual.Right - Right) <= Tolerance
			&& FMath::Abs(Actual.Bottom - Bottom) <= Tolerance;
	}

	static bool Intersects(const FSlateRect& A, const FSlateRect& B)
	{
		constexpr float Epsilon = 0.5f;
		return A.Left < B.Right - Epsilon
			&& A.Right > B.Left + Epsilon
			&& A.Top < B.Bottom - Epsilon
			&& A.Bottom > B.Top + Epsilon;
	}

	static bool ContainsRect(const FSlateRect& Outer, const FSlateRect& Inner)
	{
		constexpr float Tolerance = 0.5f;
		return Inner.Left >= Outer.Left - Tolerance
			&& Inner.Top >= Outer.Top - Tolerance
			&& Inner.Right <= Outer.Right + Tolerance
			&& Inner.Bottom <= Outer.Bottom + Tolerance;
	}

	static void AdvanceWrapBoxFrame(UPanelWidget* Panel)
	{
		if (UWrapBox* WrapBox = Cast<UWrapBox>(Panel))
		{
			if (const TSharedPtr<SWidget> Cached = WrapBox->GetCachedWidget())
			{
				Cached->Tick(WrapBox->GetCachedGeometry(), FApp::GetCurrentTime(), 1.f / 60.f);
			}
		}
	}

	static const UTextBlock* FirstDirectText(const UPanelWidget* Panel)
	{
		if (!Panel)
		{
			return nullptr;
		}
		for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Panel->GetChildAt(Index)))
			{
				return Text;
			}
		}
		return nullptr;
	}

	static bool HasBindWidgetProperty(const UClass* WidgetClass, const TCHAR* PropertyName, const UClass* ExpectedClass)
	{
		const FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(WidgetClass, FName(PropertyName));
		return Prop && Prop->PropertyClass == ExpectedClass;
	}
}

// ===========================================================================
// 1. Mordecai.UI.PauseShell.FinalGeometryAndBindings (AC-108.1, AC-108.2, AC-108.5, AC-108.6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_FinalGeometryAndBindings,
	"Mordecai.UI.PauseShell.FinalGeometryAndBindings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_FinalGeometryAndBindings::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	// AC-108.2: Verify all BindWidgetOptional properties remain bindable and FilterBar is UPanelWidget*.
	TestTrue("PauseMenu.TitleText binding preserved",
		HasBindWidgetProperty(UMordecaiPauseMenuWidget::StaticClass(), TEXT("TitleText"), UTextBlock::StaticClass()));
	TestTrue("PauseMenu.TabBar binding preserved",
		HasBindWidgetProperty(UMordecaiPauseMenuWidget::StaticClass(), TEXT("TabBar"), UHorizontalBox::StaticClass()));
	TestTrue("PauseMenu.TabContentBorder binding preserved",
		HasBindWidgetProperty(UMordecaiPauseMenuWidget::StaticClass(), TEXT("TabContentBorder"), UBorder::StaticClass()));

	TestTrue("Inventory.FilterBar retyped to UPanelWidget*",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("FilterBar"), UPanelWidget::StaticClass()));
	TestTrue("Inventory.ItemListBox binding preserved",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("ItemListBox"), UScrollBox::StaticClass()));
	TestTrue("Inventory.ListPlaceholder binding preserved",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("ListPlaceholder"), UTextBlock::StaticClass()));
	TestTrue("Inventory.LedgerHeader binding preserved",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("LedgerHeader"), UTextBlock::StaticClass()));
	TestTrue("Inventory.LedgerBox binding preserved",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("LedgerBox"), UVerticalBox::StaticClass()));
	TestTrue("Inventory.LedgerPlaceholder binding preserved",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("LedgerPlaceholder"), UTextBlock::StaticClass()));

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	const FMordecaiUIThemeColors Diorama = ThemeSub->GetActiveColors();

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	const FVector2D Viewport1080(1920.f, 1080.f);
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, Viewport1080);

	// AC-108.2: Exact tab ids and labels in order.
	const TArray<TPair<FName, FString>> ExpectedTabs = {
		{ FName(TEXT("character")), TEXT("Character") },
		{ FName(TEXT("skills")),    TEXT("Skills") },
		{ FName(TEXT("feats")),     TEXT("Feats") },
		{ FName(TEXT("inventory")), TEXT("Inventory") },
		{ FName(TEXT("settings")),  TEXT("Settings") },
	};
	const TArray<FMordecaiPauseMenuTabEntry>& Tabs = PauseMenu->GetTabModel().Tabs;
	TestEqual("PauseMenu has exactly 5 tabs", Tabs.Num(), ExpectedTabs.Num());
	for (int32 i = 0; i < FMath::Min(Tabs.Num(), ExpectedTabs.Num()); ++i)
	{
		TestEqual(FString::Printf(TEXT("Tab %d id"), i), Tabs[i].TabId, ExpectedTabs[i].Key);
		TestEqual(FString::Printf(TEXT("Tab %d label"), i), Tabs[i].DisplayName.ToString(), ExpectedTabs[i].Value);
	}

	// AC-108.1: Veil full screen, themed from Diorama.Veil -> HighContrast.Veil.
	UBorder* Veil = Find<UBorder>(PauseMenu, TEXT("BackgroundDim"));
	TestNotNull("BackgroundDim veil exists", Veil);
	if (Veil)
	{
		const FSlateRect VeilRect = CachedRect(Veil);
		TestTrue(FString::Printf(TEXT("Veil fills 1920x1080 (got %s)"), *RectString(VeilRect)),
			RectMatchesBox(VeilRect, 0.f, 0.f, 1920.f, 1080.f));
		TestTrue("Veil uses Diorama.Veil token", Veil->GetBrushColor().Equals(Diorama.Veil, 0.01f));
	}

	// AC-108.1: Nameplate at x 839-1081, y 140-202 with strings x 863-867 & 1053-1057, y 0-145.
	UWidget* TitlePlate = Find<UWidget>(PauseMenu, TEXT("TitlePlate"));
	TestNotNull("TitlePlate exists", TitlePlate);
	if (TitlePlate)
	{
		const FSlateRect PlateRect = CachedRect(TitlePlate);
		TestTrue(FString::Printf(TEXT("TitlePlate box matches x 839-1081, y 140-202 (got %s)"), *RectString(PlateRect)),
			RectMatchesBox(PlateRect, 839.f, 140.f, 1081.f, 202.f));
	}

	UTextBlock* TitleText = Find<UTextBlock>(PauseMenu, TEXT("TitleText"));
	TestNotNull("TitleText exists", TitleText);
	if (TitleText)
	{
		TestEqual("TitleText reads Paused", TitleText->GetText().ToString(), FString(TEXT("Paused")));
		TestTrue("TitleText uses Ink on Enamel",
			TitleText->GetColorAndOpacity().GetSpecifiedColor().Equals(Diorama.Ink, 0.01f));
	}

	UWidget* LeftString = Find<UWidget>(PauseMenu, TEXT("NameplateStringLeft"));
	UWidget* RightString = Find<UWidget>(PauseMenu, TEXT("NameplateStringRight"));
	TestNotNull("NameplateStringLeft exists", LeftString);
	TestNotNull("NameplateStringRight exists", RightString);
	if (LeftString && RightString)
	{
		const FSlateRect LeftRect = CachedRect(LeftString);
		const FSlateRect RightRect = CachedRect(RightString);
		TestTrue(FString::Printf(TEXT("Left string x 863-867, y 0-145 (got %s)"), *RectString(LeftRect)),
			RectMatchesBox(LeftRect, 863.f, 0.f, 867.f, 145.f));
		TestTrue(FString::Printf(TEXT("Right string x 1053-1057, y 0-145 (got %s)"), *RectString(RightRect)),
			RectMatchesBox(RightRect, 1053.f, 0.f, 1057.f, 145.f));
	}

	// AC-108.1: 56 px TabBar row (x 460-1460, y 220-276) and 1000x584 TabContentBorder (x 460-1460, y 276-860).
	UPanelWidget* MenuColumn = Find<UPanelWidget>(PauseMenu, TEXT("MenuColumn"));
	UWidget* ContentPlateOverlay = Find<UWidget>(PauseMenu, TEXT("ContentPlateOverlay"));
	UWidget* TabBarRow = Find<UWidget>(PauseMenu, TEXT("TabBarRow"));
	TestNotNull("MenuColumn exists", MenuColumn);
	TestNotNull("ContentPlateOverlay exists", ContentPlateOverlay);
	TestNotNull("TabBarRow exists", TabBarRow);
	if (MenuColumn && ContentPlateOverlay && TabBarRow)
	{
		// Selected tab must draw above the content plate's top outline (folder look).
		TestTrue("TabBarRow paints after ContentPlateOverlay in MenuColumn",
			MenuColumn->GetChildIndex(TabBarRow) > MenuColumn->GetChildIndex(ContentPlateOverlay));
	}
	if (TabBarRow)
	{
		const FSlateRect TabRowRect = CachedRect(TabBarRow);
		TestTrue(FString::Printf(TEXT("TabBarRow box matches x 460-1460, y 220-276 (got %s)"), *RectString(TabRowRect)),
			RectMatchesBox(TabRowRect, 460.f, 220.f, 1460.f, 276.f));
	}

	UBorder* TabContentBorder = Find<UBorder>(PauseMenu, TEXT("TabContentBorder"));
	TestNotNull("TabContentBorder exists", TabContentBorder);
	if (TabContentBorder)
	{
		const FSlateRect ShellRect = CachedRect(TabContentBorder);
		TestTrue(FString::Printf(TEXT("TabContentBorder box matches x 460-1460, y 276-860 (got %s)"), *RectString(ShellRect)),
			RectMatchesBox(ShellRect, 460.f, 276.f, 1460.f, 860.f));
	}

	// Selected tab covers the plate's top outline via an enamel join bridge.
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	UBorder* JoinBridge = Find<UBorder>(PauseMenu, TEXT("SelectedTabJoinBridge"));
	TestNotNull("SelectedTabJoinBridge exists", JoinBridge);
	UHorizontalBox* TabBarForBridge = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	if (JoinBridge && TabBarForBridge)
	{
		UMordecaiTabButton* ActiveBtn = nullptr;
		for (UWidget* Child : TabBarForBridge->GetAllChildren())
		{
			if (UMordecaiTabButton* Candidate = Cast<UMordecaiTabButton>(Child);
				Candidate && Candidate->GetButtonId() == FName(TEXT("character")))
			{
				ActiveBtn = Candidate;
				break;
			}
		}
		TestNotNull("Active character tab button found", ActiveBtn);
		if (ActiveBtn)
		{
			const FSlateRect ActiveRect = CachedRect(ActiveBtn);
			const FSlateRect BridgeRect = CachedRect(JoinBridge);
			TestEqual("SelectedTabJoinBridge is visible", JoinBridge->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestTrue("SelectedTabJoinBridge uses Diorama.Enamel fill",
				JoinBridge->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Enamel, 0.01f));
			TestTrue(FString::Printf(TEXT("JoinBridge spans plate top outline y=276..279 (got %s, tab %s)"),
				*RectString(BridgeRect), *RectString(ActiveRect)),
				BridgeRect.Left >= ActiveRect.Left - 1.f
				&& BridgeRect.Right <= ActiveRect.Right + 1.f
				&& BridgeRect.Top < 276.f
				&& BridgeRect.Bottom >= 278.5f);
		}
	}

	// AC-108.1: 948x540 content box at (486, 298).
	UUserWidget* ContentWidget = PauseMenu->GetCurrentContentWidget();
	TestNotNull("CurrentContentWidget exists", ContentWidget);
	if (ContentWidget)
	{
		const FSlateRect ContentRect = CachedRect(ContentWidget);
		TestTrue(FString::Printf(TEXT("Content box matches 948x540 at (486, 298) (got %s)"), *RectString(ContentRect)),
			RectMatchesBox(ContentRect, 486.f, 298.f, 1434.f, 838.f));
	}

	// AC-108.1: FooterBar centered on x 960, y 892-944, width >= 276.
	UWidget* FooterBar = Find<UWidget>(PauseMenu, TEXT("FooterBar"));
	TestNotNull("FooterBar exists", FooterBar);
	if (FooterBar)
	{
		const FSlateRect FooterRect = CachedRect(FooterBar);
		const float CenterX = 0.5f * (FooterRect.Left + FooterRect.Right);
		TestTrue(FString::Printf(TEXT("FooterBar centered on x=960 (got %.1f, rect %s)"), CenterX, *RectString(FooterRect)),
			FMath::Abs(CenterX - 960.f) <= 2.5f);
		TestTrue(FString::Printf(TEXT("FooterBar y 892-944 (got %s)"), *RectString(FooterRect)),
			FMath::Abs(FooterRect.Top - 892.f) <= 2.5f && FMath::Abs(FooterRect.Bottom - 944.f) <= 2.5f);
		TestTrue(FString::Printf(TEXT("FooterBar width >= 276 (got %.1f)"), FooterRect.Right - FooterRect.Left),
			(FooterRect.Right - FooterRect.Left) >= 275.f);
	}

	// Spike empty shell at x 1500-1880 (ticket behavior belongs to US-114).
	UWidget* SpikePanel = Find<UWidget>(PauseMenu, TEXT("SpikePanel"));
	UScrollBox* SpikeList = Find<UScrollBox>(PauseMenu, TEXT("SpikeList"));
	TestNotNull("SpikePanel empty shell exists", SpikePanel);
	TestNotNull("SpikeList exists", SpikeList);
	if (SpikePanel)
	{
		const FSlateRect SpikeRect = CachedRect(SpikePanel);
		TestTrue(FString::Printf(TEXT("SpikePanel at x 1500-1880, y 142-822 (got %s)"), *RectString(SpikeRect)),
			RectMatchesBox(SpikeRect, 1500.f, 142.f, 1880.f, 822.f));
	}
	if (SpikeList)
	{
		TestEqual("SpikeList stays empty pending US-114", SpikeList->GetChildrenCount(), 0);
	}
	UTextBlock* SpikeKickerText = Find<UTextBlock>(PauseMenu, TEXT("SpikeKickerText"));
	TestNotNull("SpikeKickerText exists", SpikeKickerText);
	if (SpikeKickerText)
	{
		TestEqual("Spike header displays uppercase (THE SPIKE)",
			SpikeKickerText->GetTextTransformPolicy(), ETextTransformPolicy::ToUpper);
		TestTrue(FString::Printf(TEXT("Spike header uses tracked kicker letter spacing >= 80 (got %d)"),
			SpikeKickerText->GetFont().LetterSpacing),
			SpikeKickerText->GetFont().LetterSpacing >= 80);
	}

	// AC-108.5: Settings tab shows exact "Coming Soon" in single enamel-tag empty state.
	PauseMenu->SetActiveTab(FName(TEXT("settings")));
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	UMordecaiPauseMenuPlaceholderWidget* Placeholder =
		Cast<UMordecaiPauseMenuPlaceholderWidget>(PauseMenu->GetCurrentContentWidget());
	TestNotNull("Settings tab renders UMordecaiPauseMenuPlaceholderWidget", Placeholder);
	if (Placeholder)
	{
		UTextBlock* PlaceholderText = Find<UTextBlock>(Placeholder, TEXT("PlaceholderText"));
		UBorder* EmptyTag = Find<UBorder>(Placeholder, TEXT("EmptyStateTag"));
		TestNotNull("PlaceholderText exists", PlaceholderText);
		TestNotNull("Placeholder EmptyStateTag enamel border exists", EmptyTag);
		if (PlaceholderText)
		{
			TestEqual("Settings placeholder reads exact Coming Soon",
				PlaceholderText->GetText().ToString(), FString(TEXT("Coming Soon")));
			TestTrue("Settings placeholder text uses Ink token",
				PlaceholderText->GetColorAndOpacity().GetSpecifiedColor().Equals(Diorama.Ink, 0.01f));
		}
		if (EmptyTag)
		{
			TestTrue("Settings empty tag uses Enamel fill",
				EmptyTag->GetBrushColor().Equals(Diorama.Enamel, 0.01f));
		}
	}

	// AC-108.6: High Contrast theme switches live across shell & placeholder.
	ThemeSub->SetActiveTheme(EMordecaiUITheme::HighContrast);
	const FMordecaiUIThemeColors HighContrast = ThemeSub->GetActiveColors();
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	if (Veil)
	{
		TestTrue("Veil switches to HighContrast.Veil",
			Veil->GetBrushColor().Equals(HighContrast.Veil, 0.01f));
	}
	if (TitleText)
	{
		TestTrue("TitleText switches to HighContrast.Ink",
			TitleText->GetColorAndOpacity().GetSpecifiedColor().Equals(HighContrast.Ink, 0.01f));
	}

	return true;
}

// ===========================================================================
// 2. Mordecai.UI.PauseShell.FocusAndSelection (AC-108.3)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_FocusAndSelection,
	"Mordecai.UI.PauseShell.FocusAndSelection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_FocusAndSelection::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	UCommonInputSubsystem* CommonInput = Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	const FMordecaiUIThemeColors Diorama = ThemeSub->GetActiveColors();

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	// CommonUI back/close/tab action bindings preserved (8 bindings total).
	const TArray<FBindUIActionArgs> Bindings = PauseMenu->MakeUIActionBindingArgs();
	TestEqual("PauseMenu preserves all 8 CommonUI action bindings", Bindings.Num(), 8);

	const FVector2D Viewport1080(1920.f, 1080.f);
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, Viewport1080);

	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	UHorizontalBox* TabBar = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	TestNotNull("TabBar exists", TabBar);
	if (!TabBar)
	{
		return true;
	}

	auto FindTabButton = [TabBar](FName TabId) -> UMordecaiTabButton*
	{
		for (UWidget* Child : TabBar->GetAllChildren())
		{
			if (UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child);
				Button && Button->GetButtonId() == TabId)
			{
				return Button;
			}
		}
		return nullptr;
	};

	auto VerifyActiveTabColors = [this, TabBar](
		FName ExpectedActiveId,
		const FMordecaiUIThemeColors& Colors,
		const TCHAR* ContextLabel)
	{
		int32 ButtonCount = 0;
		for (UWidget* Child : TabBar->GetAllChildren())
		{
			UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child);
			if (!Button)
			{
				continue;
			}
			++ButtonCount;
			const bool bActive = Button->GetButtonId() == ExpectedActiveId;
			const FLinearColor ExpectedFill = bActive ? Colors.Enamel : Colors.PlateRaised;
			const FLinearColor ExpectedText = bActive ? Colors.Ink : Colors.TextMuted;
			TestTrue(FString::Printf(TEXT("%s tab %s background matches %s"),
				ContextLabel, *Button->GetButtonId().ToString(), bActive ? TEXT("Enamel") : TEXT("PlateRaised")),
				Button->GetBackgroundColor().Equals(ExpectedFill, 0.01f));
			const UTextBlock* Label = FirstDirectText(Button);
			TestNotNull(FString::Printf(TEXT("%s tab %s direct label exists"),
				ContextLabel, *Button->GetButtonId().ToString()), Label);
			if (Label)
			{
				TestTrue(FString::Printf(TEXT("%s tab %s label matches %s"),
					ContextLabel, *Button->GetButtonId().ToString(), bActive ? TEXT("Ink") : TEXT("TextMuted")),
					Label->GetColorAndOpacity().GetSpecifiedColor().Equals(ExpectedText, 0.01f));
			}
		}
		TestEqual(FString::Printf(TEXT("%s TabBar has 5 direct UMordecaiTabButton children"), ContextLabel),
			ButtonCount, 5);
	};

	// Initial active tab is "character".
	VerifyActiveTabColors(FName(TEXT("character")), Diorama, TEXT("Diorama/Character"));

	// Switching tabs moves enamel fill + ink label cleanly.
	PauseMenu->SetActiveTab(FName(TEXT("skills")));
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	VerifyActiveTabColors(FName(TEXT("skills")), Diorama, TEXT("Diorama/Skills"));

	// Open-bottom .tt-focus--own focus ring container + stroke + ink keyline.
	UOverlay* TabFocusRing = Find<UOverlay>(PauseMenu, TEXT("TabFocusRing"));
	UBorder* TabFocusRingStroke = Find<UBorder>(PauseMenu, TEXT("TabFocusRingStroke"));
	UBorder* TabFocusRingKeyline = Find<UBorder>(PauseMenu, TEXT("TabFocusRingKeyline"));
	TestNotNull("Open-bottom TabFocusRing container exists (UOverlay, not stray UBorder)", TabFocusRing);
	TestNotNull("TabFocusRingStroke exists", TabFocusRingStroke);
	TestNotNull("TabFocusRingKeyline exists", TabFocusRingKeyline);

	if (TabFocusRing && TabFocusRingStroke && TabFocusRingKeyline)
	{
		TestEqual("TabFocusRing clips bottom edge to stay open (.tt-focus--own)",
			TabFocusRing->GetClipping(), EWidgetClipping::ClipToBounds);
		// AC-242.5: Open-bottom clip uses negative bottom padding on both Keyline and Stroke overlay slots
		// so the rounded-box bottom border extends past TabFocusRing's ClipToBounds edge.
		const UOverlaySlot* KeylineSlot = Cast<UOverlaySlot>(TabFocusRingKeyline->Slot);
		const UOverlaySlot* StrokeSlot = Cast<UOverlaySlot>(TabFocusRingStroke->Slot);
		TestNotNull("TabFocusRingKeyline has UOverlaySlot", KeylineSlot);
		TestNotNull("TabFocusRingStroke has UOverlaySlot", StrokeSlot);
		if (KeylineSlot && StrokeSlot)
		{
			TestTrue(FString::Printf(TEXT("Keyline bottom padding is negative for open-bottom clip (got %.1f)"),
				KeylineSlot->GetPadding().Bottom), KeylineSlot->GetPadding().Bottom <= -6.f);
			TestTrue(FString::Printf(TEXT("Stroke bottom padding is negative for open-bottom clip (got %.1f)"),
				StrokeSlot->GetPadding().Bottom), StrokeSlot->GetPadding().Bottom <= -6.f);
			TestTrue("Stroke L/T/R inset matches 2 px ink keyline",
				FMath::IsNearlyEqual(StrokeSlot->GetPadding().Left, 2.f, 0.25f)
				&& FMath::IsNearlyEqual(StrokeSlot->GetPadding().Top, 2.f, 0.25f)
				&& FMath::IsNearlyEqual(StrokeSlot->GetPadding().Right, 2.f, 0.25f));
		}
		TestTrue("TabFocusRingStroke uses Diorama.Focus token",
			TabFocusRingStroke->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(Diorama.Focus, 0.01f));
		TestTrue("TabFocusRingKeyline uses Diorama.Ink token",
			TabFocusRingKeyline->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(Diorama.Ink, 0.01f));

		// With no tab focused on KBM, the ring must stay collapsed (no stray speck).
		Slate.ClearUserFocus(0);
		PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
		TestEqual("TabFocusRing is Collapsed when no tab is focused on KBM",
			TabFocusRing->GetVisibility(), ESlateVisibility::Collapsed);

		// Focus ring geometry must wrap each focused tab (+5 px left/top/right for 3 px focus + 2 px ink keyline,
		// 0 px bottom so the open bottom meets the fused folder seam) within +/-2.5 px after a Slate layout pass.
		constexpr float FocusRingOutset = 5.f;
		auto VerifyRingWrapsTab = [&](FName TabId, const TCHAR* Context)
		{
			UMordecaiTabButton* Btn = FindTabButton(TabId);
			TestNotNull(FString::Printf(TEXT("%s button %s exists"), Context, *TabId.ToString()), Btn);
			if (!Btn)
			{
				return;
			}
			const FSlateRect TabRect = CachedRect(Btn);
			const FSlateRect RingRect = CachedRect(TabFocusRing);
			const FSlateRect KeylineRect = CachedRect(TabFocusRingKeyline);
			const FSlateRect StrokeRect = CachedRect(TabFocusRingStroke);
			TestEqual(FString::Printf(TEXT("%s TabFocusRing is visible (HitTestInvisible)"), Context),
				TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestTrue(
				FString::Printf(TEXT("%s Keyline bottom (%.1f) extends below clipped TabFocusRing bottom (%.1f)"),
					Context, KeylineRect.Bottom, RingRect.Bottom),
				KeylineRect.Bottom > RingRect.Bottom + 4.f);
			TestTrue(
				FString::Printf(TEXT("%s Stroke bottom (%.1f) extends below clipped TabFocusRing bottom (%.1f)"),
					Context, StrokeRect.Bottom, RingRect.Bottom),
				StrokeRect.Bottom > RingRect.Bottom + 4.f);
			TestTrue(
				FString::Printf(TEXT("%s TabFocusRing %s matches focused tab %s %s (+%.0f px L/T/R, 0 px B, tol 2.5)"),
					Context, *RectString(RingRect), *TabId.ToString(), *RectString(TabRect), FocusRingOutset),
				RectMatchesBox(
					RingRect,
					TabRect.Left - FocusRingOutset,
					TabRect.Top - FocusRingOutset,
					TabRect.Right + FocusRingOutset,
					TabRect.Bottom,
					2.5f));
		};

		// Keyboard focus moves across both unselected and selected tabs.
		for (const TCHAR* TabName : { TEXT("character"), TEXT("skills"), TEXT("feats"), TEXT("inventory"), TEXT("settings") })
		{
			const FName TabId(TabName);
			UMordecaiTabButton* Btn = FindTabButton(TabId);
			TestNotNull(FString::Printf(TEXT("Tab button %s exists"), TabName), Btn);
			if (Btn && Btn->GetCachedWidget().IsValid())
			{
				Slate.SetUserFocus(0, Btn->GetCachedWidget(), EFocusCause::Navigation);
				PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
				VerifyRingWrapsTab(TabId, TEXT("KBM focus"));
			}
		}

		// Moving focus away from settings to character moves the ring off settings.
		UMordecaiTabButton* SettingsBtn = FindTabButton(FName(TEXT("settings")));
		UMordecaiTabButton* CharBtn = FindTabButton(FName(TEXT("character")));
		if (SettingsBtn && CharBtn && CharBtn->GetCachedWidget().IsValid())
		{
			const FSlateRect SettingsRect = CachedRect(SettingsBtn);
			Slate.SetUserFocus(0, CharBtn->GetCachedWidget(), EFocusCause::Navigation);
			PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
			VerifyRingWrapsTab(FName(TEXT("character")), TEXT("KBM focus moved back to character"));
			TestFalse("TabFocusRing moved away from settings tab",
				RectMatchesBox(
					CachedRect(TabFocusRing),
					SettingsRect.Left - FocusRingOutset,
					SettingsRect.Top - FocusRingOutset,
					SettingsRect.Right + FocusRingOutset,
					SettingsRect.Bottom,
					2.5f));
		}
	}

	// KBM mode: NO LB/RB keycaps at bar ends; NO Q/E keyboard tab cycling advertised; Footer shows Esc Back | I Close.
	UMordecaiKeycapWidget* PrevTabKey = Find<UMordecaiKeycapWidget>(PauseMenu, TEXT("PrevTabKey"));
	UMordecaiKeycapWidget* NextTabKey = Find<UMordecaiKeycapWidget>(PauseMenu, TEXT("NextTabKey"));
	UMordecaiKeycapWidget* FooterBackKey = Find<UMordecaiKeycapWidget>(PauseMenu, TEXT("FooterBackKey"));
	UMordecaiKeycapWidget* FooterCloseKey = Find<UMordecaiKeycapWidget>(PauseMenu, TEXT("FooterCloseKey"));
	UMordecaiKeycapWidget* FooterTabsPrevKey = Find<UMordecaiKeycapWidget>(PauseMenu, TEXT("FooterTabsPrevKey"));
	UMordecaiKeycapWidget* FooterTabsNextKey = Find<UMordecaiKeycapWidget>(PauseMenu, TEXT("FooterTabsNextKey"));
	TestNotNull("PrevTabKey exists", PrevTabKey);
	TestNotNull("NextTabKey exists", NextTabKey);
	TestNotNull("FooterBackKey exists", FooterBackKey);
	TestNotNull("FooterCloseKey exists", FooterCloseKey);
	TestNotNull("FooterTabsPrevKey exists", FooterTabsPrevKey);
	TestNotNull("FooterTabsNextKey exists", FooterTabsNextKey);

	if (PrevTabKey && NextTabKey)
	{
		TestEqual("PrevTabKey collapsed on KBM", PrevTabKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("NextTabKey collapsed on KBM", NextTabKey->GetVisibility(), ESlateVisibility::Collapsed);
	}
	if (FooterBackKey && FooterCloseKey && FooterTabsPrevKey && FooterTabsNextKey)
	{
		TestEqual("FooterBackKey is Escape on KBM", FooterBackKey->GetActiveKey(), EKeys::Escape);
		TestEqual("FooterCloseKey is I on KBM", FooterCloseKey->GetActiveKey(), EKeys::I);
		TestNotEqual("FooterCloseKey visible on KBM", FooterCloseKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("FooterTabsPrevKey collapsed on KBM", FooterTabsPrevKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("FooterTabsNextKey collapsed on KBM", FooterTabsNextKey->GetVisibility(), ESlateVisibility::Collapsed);
	}

	// AC-242.5: Clear Slate user focus BEFORE switching to Gamepad so the gamepad-only
	// focus-ring fallback branch in ResolveFocusRingTargetButton() is genuinely exercised
	// instead of inheriting the earlier KBM focused tab.
	Slate.ClearUserFocus(0);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	if (TabFocusRing)
	{
		TestEqual("TabFocusRing collapsed on KBM after clearing user focus before gamepad switch",
			TabFocusRing->GetVisibility(), ESlateVisibility::Collapsed);
	}
	TestFalse("User 0 has no Slate focus entering gamepad-only branch",
		Slate.GetUserFocusedWidget(0).IsValid());

	// Switch to Gamepad (XSX): LB/RB bar-end caps appear, Footer swaps to B Back | LB / RB Tabs, KBM I Close collapses.
	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);

	// Gamepad-only fallback: even with zero Slate user focus, TabFocusRing must wrap the active tab ("skills").
	if (TabFocusRing)
	{
		constexpr float FocusRingOutset = 5.f;
		if (UMordecaiTabButton* SkillsBtn = FindTabButton(FName(TEXT("skills"))))
		{
			const FSlateRect SkillsRect = CachedRect(SkillsBtn);
			const FSlateRect RingRect = CachedRect(TabFocusRing);
			TestEqual("Gamepad-only fallback shows TabFocusRing without prior Slate focus",
				TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestTrue(
				FString::Printf(TEXT("Gamepad-only fallback ring %s wraps active skills tab %s"),
					*RectString(RingRect), *RectString(SkillsRect)),
				RectMatchesBox(RingRect, SkillsRect.Left - FocusRingOutset, SkillsRect.Top - FocusRingOutset,
					SkillsRect.Right + FocusRingOutset, SkillsRect.Bottom, 2.5f));
		}
	}

	if (PrevTabKey && NextTabKey)
	{
		TestNotEqual("PrevTabKey visible on Gamepad", PrevTabKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestNotEqual("NextTabKey visible on Gamepad", NextTabKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("PrevTabKey binds Gamepad_LeftShoulder", PrevTabKey->GetActiveKey(), EKeys::Gamepad_LeftShoulder);
		TestEqual("NextTabKey binds Gamepad_RightShoulder", NextTabKey->GetActiveKey(), EKeys::Gamepad_RightShoulder);
	}
	if (FooterBackKey && FooterCloseKey && FooterTabsPrevKey && FooterTabsNextKey)
	{
		TestEqual("FooterBackKey binds Gamepad_FaceButton_Right on Gamepad",
			FooterBackKey->GetActiveKey(), EKeys::Gamepad_FaceButton_Right);
		TestEqual("FooterCloseKey collapsed on Gamepad", FooterCloseKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestNotEqual("FooterTabsPrevKey visible on Gamepad", FooterTabsPrevKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestNotEqual("FooterTabsNextKey visible on Gamepad", FooterTabsNextKey->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("FooterTabsPrevKey binds Gamepad_LeftShoulder",
			FooterTabsPrevKey->GetActiveKey(), EKeys::Gamepad_LeftShoulder);
		TestEqual("FooterTabsNextKey binds Gamepad_RightShoulder",
			FooterTabsNextKey->GetActiveKey(), EKeys::Gamepad_RightShoulder);
	}

	// On Gamepad, cycling tabs with SelectNextTab / SelectPreviousTab moves the focus ring to follow selection.
	if (TabFocusRing)
	{
		constexpr float FocusRingOutset = 5.f;
		PauseMenu->SelectNextTab(); // skills -> feats
		PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
		PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
		if (UMordecaiTabButton* FeatsBtn = FindTabButton(FName(TEXT("feats"))))
		{
			const FSlateRect FeatsRect = CachedRect(FeatsBtn);
			const FSlateRect RingRect = CachedRect(TabFocusRing);
			TestEqual("Gamepad RB tab focus ring visible", TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestTrue(
				FString::Printf(TEXT("Gamepad RB ring %s wraps feats tab %s"), *RectString(RingRect), *RectString(FeatsRect)),
				RectMatchesBox(RingRect, FeatsRect.Left - FocusRingOutset, FeatsRect.Top - FocusRingOutset,
					FeatsRect.Right + FocusRingOutset, FeatsRect.Bottom, 2.5f));
		}

		PauseMenu->SelectPreviousTab(); // feats -> skills
		PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
		PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
		if (UMordecaiTabButton* SkillsBtn = FindTabButton(FName(TEXT("skills"))))
		{
			const FSlateRect SkillsRect = CachedRect(SkillsBtn);
			const FSlateRect RingRect = CachedRect(TabFocusRing);
			TestEqual("Gamepad LB tab focus ring visible", TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestTrue(
				FString::Printf(TEXT("Gamepad LB ring %s wraps skills tab %s"), *RectString(RingRect), *RectString(SkillsRect)),
				RectMatchesBox(RingRect, SkillsRect.Left - FocusRingOutset, SkillsRect.Top - FocusRingOutset,
					SkillsRect.Right + FocusRingOutset, SkillsRect.Bottom, 2.5f));
		}
	}

	// High Contrast theme updates tab selection & focus colors live.
	ThemeSub->SetActiveTheme(EMordecaiUITheme::HighContrast);
	const FMordecaiUIThemeColors HighContrast = ThemeSub->GetActiveColors();
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	VerifyActiveTabColors(FName(TEXT("skills")), HighContrast, TEXT("HighContrast/Skills"));
	if (TabFocusRingStroke && TabFocusRingKeyline)
	{
		TestTrue("TabFocusRingStroke updates to HighContrast.Focus",
			TabFocusRingStroke->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(HighContrast.Focus, 0.01f));
		TestTrue("TabFocusRingKeyline updates to HighContrast.Ink",
			TabFocusRingKeyline->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(HighContrast.Ink, 0.01f));
	}

	// Restore KBM mode.
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	return true;
}

// ===========================================================================
// 2b. Mordecai.UI.PauseShell.FocusSurvivesTabSelectionAndThemeSwitch (AC-108.3)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_FocusSurvivesTabSelectionAndThemeSwitch,
	"Mordecai.UI.PauseShell.FocusSurvivesTabSelectionAndThemeSwitch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_FocusSurvivesTabSelectionAndThemeSwitch::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	UCommonInputSubsystem* CommonInput = Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	const FVector2D Viewport1080(1920.f, 1080.f);
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, Viewport1080);

	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	UHorizontalBox* TabBar = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	TestNotNull("TabBar exists", TabBar);
	if (!TabBar)
	{
		return true;
	}

	auto FindTabButton = [TabBar](FName TabId) -> UMordecaiTabButton*
	{
		for (UWidget* Child : TabBar->GetAllChildren())
		{
			if (UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child);
				Button && Button->GetButtonId() == TabId)
			{
				return Button;
			}
		}
		return nullptr;
	};

	UMordecaiTabButton* SkillsBtnBefore = FindTabButton(FName(TEXT("skills")));
	TestNotNull("Skills tab button exists", SkillsBtnBefore);
	if (!SkillsBtnBefore)
	{
		return true;
	}

	const TSharedPtr<SWidget> SkillsSlateBefore = SkillsBtnBefore->GetCachedWidget();
	TestTrue("Skills tab button has live Slate widget", SkillsSlateBefore.IsValid());
	if (!SkillsSlateBefore.IsValid())
	{
		return true;
	}

	// Focus the Skills header button (as with keyboard navigation), then select it (Enter / OnClicked).
	Slate.SetUserFocus(0, SkillsSlateBefore, EFocusCause::Navigation);
	TestEqual("Skills button holds Slate user-0 focus before selection",
		Slate.GetUserFocusedWidget(0), SkillsSlateBefore);

	SkillsBtnBefore->OnClicked.Broadcast();
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);

	TestEqual("Active tab switched to skills", PauseMenu->GetActiveTabId(), FName(TEXT("skills")));
	UMordecaiTabButton* SkillsBtnAfterSelect = FindTabButton(FName(TEXT("skills")));
	TestEqual("Selecting a tab restyles existing button in place (same UWidget pointer)",
		SkillsBtnAfterSelect, SkillsBtnBefore);
	TestEqual("Same Slate widget survives tab selection",
		SkillsBtnAfterSelect ? SkillsBtnAfterSelect->GetCachedWidget() : nullptr, SkillsSlateBefore);
	TestEqual("Keyboard focus stays on the exact same widget after selecting the tab",
		Slate.GetUserFocusedWidget(0), SkillsSlateBefore);

	// Live theme switch (Diorama -> HighContrast -> Diorama) must also preserve the button & focus.
	ThemeSub->SetActiveTheme(EMordecaiUITheme::HighContrast);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	UMordecaiTabButton* SkillsBtnAfterHC = FindTabButton(FName(TEXT("skills")));
	TestEqual("HighContrast theme switch preserves existing tab button",
		SkillsBtnAfterHC, SkillsBtnBefore);
	TestEqual("Keyboard focus survives HighContrast live theme switch",
		Slate.GetUserFocusedWidget(0), SkillsSlateBefore);

	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("Keyboard focus survives return to Diorama theme",
		Slate.GetUserFocusedWidget(0), SkillsSlateBefore);

	return true;
}

// ===========================================================================
// 2c. Mordecai.UI.PauseShell.SkillPointsFitsInsidePlate (AC-108.4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_SkillPointsFitsInsidePlate,
	"Mordecai.UI.PauseShell.SkillPointsFitsInsidePlate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_SkillPointsFitsInsidePlate::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	PauseMenu->SetActiveTab(UMordecaiSkillTreeWidget::GetSkillsTabId());
	UMordecaiSkillTreeWidget* SkillTree = Cast<UMordecaiSkillTreeWidget>(PauseMenu->GetCurrentContentWidget());
	TestNotNull("Skills tab renders UMordecaiSkillTreeWidget", SkillTree);
	UBorder* TabContentBorder = Find<UBorder>(PauseMenu, TEXT("TabContentBorder"));
	TestNotNull("TabContentBorder exists", TabContentBorder);
	if (!SkillTree || !TabContentBorder)
	{
		return true;
	}

	UTextBlock* SkillPointsText = Find<UTextBlock>(SkillTree, TEXT("SkillPointsText"));
	UBorder* SkillContentPlate = Find<UBorder>(SkillTree, TEXT("SkillContentPlate"));
	TestNotNull("SkillPointsText exists", SkillPointsText);
	TestNotNull("SkillContentPlate exists", SkillContentPlate);
	if (!SkillPointsText || !SkillContentPlate)
	{
		return true;
	}

	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	const EMordecaiUITheme Themes[] = { EMordecaiUITheme::Diorama, EMordecaiUITheme::HighContrast };
	const FVector2D Viewports[] = { FVector2D(1920.f, 1080.f), FVector2D(1280.f, 720.f) };

	for (const EMordecaiUITheme Theme : Themes)
	{
		ThemeSub->SetActiveTheme(Theme);
		const TCHAR* ThemeName = Theme == EMordecaiUITheme::HighContrast ? TEXT("HighContrast") : TEXT("Diorama");
		for (const FVector2D& VP : Viewports)
		{
			TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, VP);
			const FSlateRect OuterPlateRect = CachedRect(TabContentBorder);
			const FSlateRect InnerPlateRect = CachedRect(SkillContentPlate);
			const FSlateRect TextRect = CachedRect(SkillPointsText);
			const FGeometry& TextGeo = SkillPointsText->GetCachedGeometry();
			const float DesiredW = SkillPointsText->GetDesiredSize().X;
			const float LocalW = TextGeo.GetLocalSize().X;
			const float RenderedRight = TextRect.Left + DesiredW * TextGeo.Scale;

			TestTrue(
				FString::Printf(TEXT("%s %.0fx%.0f SkillPointsText box %s sits inside SkillContentPlate %s"),
					ThemeName, VP.X, VP.Y, *RectString(TextRect), *RectString(InnerPlateRect)),
				ContainsRect(InnerPlateRect, TextRect));
			TestTrue(
				FString::Printf(TEXT("%s %.0fx%.0f SkillPointsText box %s sits inside TabContentBorder %s"),
					ThemeName, VP.X, VP.Y, *RectString(TextRect), *RectString(OuterPlateRect)),
				ContainsRect(OuterPlateRect, TextRect));
			TestTrue(
				FString::Printf(TEXT("%s %.0fx%.0f SkillPointsText desired width (%.1f) fits allocated width (%.1f) with no overflow"),
					ThemeName, VP.X, VP.Y, DesiredW, LocalW),
				DesiredW <= LocalW + 0.5f);
			TestTrue(
				FString::Printf(TEXT("%s %.0fx%.0f SkillPointsText rendered right (%.1f) stays inside plate right (%.1f)"),
					ThemeName, VP.X, VP.Y, RenderedRight, InnerPlateRect.Right),
				RenderedRight <= InnerPlateRect.Right + 0.5f);
		}
	}

	return true;
}

// ===========================================================================
// 3. Mordecai.UI.Inventory.FilterWrapNoLedgerOverlap (AC-108.2, AC-108.4, AC-108.5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Inventory_FilterWrapNoLedgerOverlap,
	"Mordecai.UI.Inventory.FilterWrapNoLedgerOverlap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Inventory_FilterWrapNoLedgerOverlap::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	// AC-108.2: FilterBar UPROPERTY must be UPanelWidget*.
	TestTrue("UMordecaiInventoryWidget::FilterBar is UPanelWidget*",
		HasBindWidgetProperty(UMordecaiInventoryWidget::StaticClass(), TEXT("FilterBar"), UPanelWidget::StaticClass()));

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	const FMordecaiUIThemeColors Diorama = ThemeSub->GetActiveColors();

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	PauseMenu->SetActiveTab(UMordecaiInventoryWidget::GetInventoryTabId());
	UMordecaiInventoryWidget* Inventory =
		Cast<UMordecaiInventoryWidget>(PauseMenu->GetCurrentContentWidget());
	TestNotNull("Inventory tab renders UMordecaiInventoryWidget", Inventory);
	if (!Inventory)
	{
		return true;
	}

	// Bind to empty inventory + empty ledger to verify exact empty-state copy & enamel-tag style (AC-108.5).
	UMordecaiInventoryComponent* InvComp = NewObject<UMordecaiInventoryComponent>(Env.World);
	UMordecaiResourceLedger* Ledger = NewObject<UMordecaiResourceLedger>(Env.World);
	InvComp->SetResourceLedger(Ledger);
	Inventory->BindToInventory(InvComp, Ledger);

	UPanelWidget* FilterBar = Find<UPanelWidget>(Inventory, TEXT("FilterBar"));
	UVerticalBox* ListColumn = Find<UVerticalBox>(Inventory, TEXT("ListColumn"));
	UScrollBox* ItemListBox = Find<UScrollBox>(Inventory, TEXT("ItemListBox"));
	UTextBlock* LedgerHeader = Find<UTextBlock>(Inventory, TEXT("LedgerHeader"));
	UTextBlock* ListPlaceholder = Find<UTextBlock>(Inventory, TEXT("ListPlaceholder"));
	UTextBlock* LedgerPlaceholder = Find<UTextBlock>(Inventory, TEXT("LedgerPlaceholder"));
	UBorder* ListEmptyTag = Find<UBorder>(Inventory, TEXT("ListEmptyTag"));
	UBorder* LedgerEmptyTag = Find<UBorder>(Inventory, TEXT("LedgerEmptyTag"));

	TestNotNull("FilterBar exists", FilterBar);
	TestNotNull("FilterBar runtime default is UWrapBox", Cast<UWrapBox>(FilterBar));
	TestNotNull("ListColumn exists", ListColumn);
	TestNotNull("ItemListBox exists", ItemListBox);
	TestNotNull("LedgerHeader exists", LedgerHeader);
	TestNotNull("ListEmptyTag enamel border exists", ListEmptyTag);
	TestNotNull("LedgerEmptyTag enamel border exists", LedgerEmptyTag);

	// AC-108.4: Exact 8 filter labels in order + Tin Tally enamel/plate-raised styling.
	const TArray<FString> ExpectedFilters = {
		TEXT("All"), TEXT("Weapons"), TEXT("Armor"), TEXT("Trinkets"),
		TEXT("Consumables"), TEXT("Materials"), TEXT("Quest"), TEXT("Magical")
	};
	if (FilterBar)
	{
		TestEqual("FilterBar has exact 8 filter buttons", FilterBar->GetChildrenCount(), ExpectedFilters.Num());
		for (int32 i = 0; i < FMath::Min(FilterBar->GetChildrenCount(), ExpectedFilters.Num()); ++i)
		{
			UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(FilterBar->GetChildAt(i));
			TestNotNull(FString::Printf(TEXT("Filter %d is UMordecaiTabButton"), i), Button);
			if (!Button)
			{
				continue;
			}
			const UTextBlock* Label = FirstDirectText(Button);
			TestNotNull(FString::Printf(TEXT("Filter %d has direct label"), i), Label);
			if (Label)
			{
				TestEqual(FString::Printf(TEXT("Filter %d label"), i), Label->GetText().ToString(), ExpectedFilters[i]);
			}
			const bool bActive = (i == 0); // "All" initially active
			TestTrue(FString::Printf(TEXT("Filter %d fill matches Tin Tally %s"), i, bActive ? TEXT("Enamel") : TEXT("PlateRaised")),
				Button->GetBackgroundColor().Equals(bActive ? Diorama.Enamel : Diorama.PlateRaised, 0.01f));
			if (Label)
			{
				TestTrue(FString::Printf(TEXT("Filter %d text matches Tin Tally %s"), i, bActive ? TEXT("Ink") : TEXT("TextMuted")),
					Label->GetColorAndOpacity().GetSpecifiedColor().Equals(bActive ? Diorama.Ink : Diorama.TextMuted, 0.01f));
			}
		}
	}

	// AC-108.5: Exact empty-state copy & enamel-tag styling.
	if (ListPlaceholder && ListEmptyTag)
	{
		TestEqual("Empty inventory placeholder copy", ListPlaceholder->GetText().ToString(), FString(TEXT("Inventory is empty.")));
		TestTrue("ListPlaceholder uses Ink on Enamel",
			ListPlaceholder->GetColorAndOpacity().GetSpecifiedColor().Equals(Diorama.Ink, 0.01f));
		TestTrue("ListEmptyTag uses Enamel fill", ListEmptyTag->GetBrushColor().Equals(Diorama.Enamel, 0.01f));
	}
	if (LedgerPlaceholder && LedgerEmptyTag)
	{
		TestEqual("Empty ledger placeholder copy", LedgerPlaceholder->GetText().ToString(), FString(TEXT("No resources stored.")));
		TestTrue("LedgerPlaceholder uses Ink on Enamel",
			LedgerPlaceholder->GetColorAndOpacity().GetSpecifiedColor().Equals(Diorama.Ink, 0.01f));
		TestTrue("LedgerEmptyTag uses Enamel fill", LedgerEmptyTag->GetBrushColor().Equals(Diorama.Enamel, 0.01f));
	}

	// Filtered-empty state copy: add a Weapon, switch filter to Armor -> "No items match this filter."
	UMordecaiItemDefinition* SwordDef = NewObject<UMordecaiItemDefinition>(Env.World);
	SwordDef->ItemId = FName(TEXT("TestSword_108"));
	SwordDef->ItemType = EMordecaiItemType::Weapon;
	SwordDef->Rarity = EMordecaiItemRarity::Common;
	SwordDef->DisplayName = FText::FromString(TEXT("Rusty Sword"));
	InvComp->PickupItem(SwordDef, 1);
	Inventory->SetFilter(EMordecaiInventoryFilter::Armor);
	if (ListPlaceholder && ListEmptyTag)
	{
		TestEqual("Filtered-empty placeholder copy",
			ListPlaceholder->GetText().ToString(), FString(TEXT("No items match this filter.")));
		TestNotEqual("ListEmptyTag visible when filtered empty",
			ListEmptyTag->GetVisibility(), ESlateVisibility::Collapsed);
	}
	Inventory->SetFilter(EMordecaiInventoryFilter::All);
	if (ListEmptyTag)
	{
		TestEqual("ListEmptyTag collapsed when items visible",
			ListEmptyTag->GetVisibility(), ESlateVisibility::Collapsed);
	}

	// AC-108.4: Verify wrapped filter bar stays inside ListColumn and never overlaps ItemListBox or "Stored Resources" LedgerHeader.
	const FVector2D Viewports[] = { FVector2D(1920.f, 1080.f), FVector2D(1280.f, 720.f) };
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	for (const FVector2D& VP : Viewports)
	{
		TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, VP);
		for (int32 Settle = 0; Settle < 2; ++Settle)
		{
			AdvanceWrapBoxFrame(FilterBar);
			PaintWindow(PauseMenu, PauseSlate, Window, VP);
		}
		if (FilterBar && ListColumn && ItemListBox && LedgerHeader)
		{
			const FSlateRect ListRect = CachedRect(ListColumn);
			const FSlateRect ItemRect = CachedRect(ItemListBox);
			const FSlateRect HeaderRect = CachedRect(LedgerHeader);
			for (int32 i = 0; i < FilterBar->GetChildrenCount(); ++i)
			{
				const FSlateRect BtnRect = CachedRect(FilterBar->GetChildAt(i));
				TestTrue(FString::Printf(TEXT("%.0fx%.0f filter %d stays inside ListColumn"), VP.X, VP.Y, i),
					ContainsRect(ListRect, BtnRect));
				TestFalse(FString::Printf(TEXT("%.0fx%.0f filter %d does not intersect ItemListBox"), VP.X, VP.Y, i),
					Intersects(BtnRect, ItemRect));
				TestFalse(FString::Printf(TEXT("%.0fx%.0f filter %d does not intersect LedgerHeader"), VP.X, VP.Y, i),
					Intersects(BtnRect, HeaderRect));
			}
		}
	}

	return true;
}

// ===========================================================================
// 5. Mordecai.UI.PauseShell.FocusVisibleBehavior (AC-242.1)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_FocusVisibleBehavior,
	"Mordecai.UI.PauseShell.FocusVisibleBehavior",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_FocusVisibleBehavior::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	UCommonInputSubsystem* CommonInput = Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	const FVector2D Viewport1080(1920.f, 1080.f);
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, Viewport1080);

	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	UHorizontalBox* TabBar = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	UOverlay* TabFocusRing = Find<UOverlay>(PauseMenu, TEXT("TabFocusRing"));
	TestNotNull("TabBar exists", TabBar);
	TestNotNull("TabFocusRing exists", TabFocusRing);
	if (!TabBar || !TabFocusRing)
	{
		return true;
	}

	auto FindTabButton = [TabBar](FName TabId) -> UMordecaiTabButton*
	{
		for (UWidget* Child : TabBar->GetAllChildren())
		{
			if (UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child);
				Button && Button->GetButtonId() == TabId)
			{
				return Button;
			}
		}
		return nullptr;
	};

	UMordecaiTabButton* CharBtn = FindTabButton(FName(TEXT("character")));
	UMordecaiTabButton* SkillsBtn = FindTabButton(FName(TEXT("skills")));
	UMordecaiTabButton* FeatsBtn = FindTabButton(FName(TEXT("feats")));
	UMordecaiTabButton* InventoryBtn = FindTabButton(FName(TEXT("inventory")));
	UMordecaiTabButton* SettingsBtn = FindTabButton(FName(TEXT("settings")));
	TestNotNull("Character tab button exists", CharBtn);
	TestNotNull("Skills tab button exists", SkillsBtn);
	TestNotNull("Feats tab button exists", FeatsBtn);
	TestNotNull("Inventory tab button exists", InventoryBtn);
	TestNotNull("Settings tab button exists", SettingsBtn);
	if (!CharBtn || !SkillsBtn || !FeatsBtn || !InventoryBtn || !SettingsBtn
		|| !CharBtn->GetCachedWidget().IsValid() || !SkillsBtn->GetCachedWidget().IsValid()
		|| !FeatsBtn->GetCachedWidget().IsValid() || !InventoryBtn->GetCachedWidget().IsValid()
		|| !SettingsBtn->GetCachedWidget().IsValid())
	{
		return true;
	}

	// 1) S4: Real widget activation (NOT Slate.SetUserFocus(..., SetDirectly)) shows the focus ring on open.
	// Deleting bFocusVisible = true in NativeOnActivated() MUST cause this check to fail.
	PauseMenu->ActivateWidget();
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("S4: Focus ring visible on real ActivateWidget() without SetUserFocus(SetDirectly)",
		TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
	{
		const FSlateRect CharRect = CachedRect(CharBtn);
		const FSlateRect OpenRingRect = CachedRect(TabFocusRing);
		TestTrue(FString::Printf(TEXT("S4: Open focus ring %s wraps active Character tab %s"),
			*RectString(OpenRingRect), *RectString(CharRect)),
			FMath::IsNearlyEqual(OpenRingRect.Left, CharRect.Left - 5.f, 2.5f)
			&& FMath::IsNearlyEqual(OpenRingRect.Right, CharRect.Right + 5.f, 2.5f));
	}

	// 2) Mouse-caused focus (EFocusCause::Mouse) hides the focus ring (:focus-visible).
	Slate.SetUserFocus(0, SkillsBtn->GetCachedWidget(), EFocusCause::Mouse);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("Focus ring hidden after mouse-caused focus (EFocusCause::Mouse)",
		TabFocusRing->GetVisibility(), ESlateVisibility::Collapsed);

	// 2b) S2: EFocusCause::SetDirectly after pointer modality must keep the focus ring hidden.
	Slate.SetUserFocus(0, CharBtn->GetCachedWidget(), EFocusCause::SetDirectly);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("S2: SetDirectly after pointer modality keeps focus ring hidden",
		TabFocusRing->GetVisibility(), ESlateVisibility::Collapsed);

	// 3) Keyboard navigation focus (EFocusCause::Navigation) to a different tab shows the focus ring again.
	Slate.SetUserFocus(0, FeatsBtn->GetCachedWidget(), EFocusCause::Navigation);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("Focus ring visible on keyboard navigation (EFocusCause::Navigation)",
		TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);

	// 3b) S2: EFocusCause::SetDirectly after keyboard modality preserves visible focus ring.
	Slate.SetUserFocus(0, SkillsBtn->GetCachedWidget(), EFocusCause::SetDirectly);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("S2: SetDirectly after keyboard modality preserves focus ring",
		TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);

	// 4) Clicking the already keyboard-focused tab with the mouse hides the focus ring.
	const FPointerEvent MouseDownEvent(
		0,
		FVector2D::ZeroVector,
		FVector2D::ZeroVector,
		TSet<FKey>{ EKeys::LeftMouseButton },
		EKeys::LeftMouseButton,
		0.f,
		FModifierKeysState());
	SkillsBtn->GetCachedWidget()->OnMouseButtonDown(SkillsBtn->GetCachedGeometry(), MouseDownEvent);
	SkillsBtn->GetCachedWidget()->OnMouseButtonUp(SkillsBtn->GetCachedGeometry(), MouseDownEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("Focus ring hidden after mouse click on already focused tab",
		TabFocusRing->GetVisibility(), ESlateVisibility::Collapsed);

	// 4b) S4: Closing and reopening via ActivateWidget() after a mouse click restores the focus ring.
	PauseMenu->DeactivateWidget();
	Slate.ClearUserFocus(0);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	PauseMenu->ActivateWidget();
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("S4: Focus ring restored on reopen ActivateWidget() after mouse click",
		TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);

	// 4c-pre) Round 3 & Round 4 Should-Fix: Slate's real hover order:
	// (a) Zero-delta synthesized OnMouseEnter under a parked cursor on reopen must NOT lift Settings;
	// (b) A subsequent real OnMouseMove with NO re-enter must lift Settings to 53 px;
	// (c) After keyboard nav clears hover while cursor stays parked on Settings, a zero-delta move
	//     must keep Settings idle and a small real nudge must re-lift Settings to 53 px.
	const FPointerEvent ZeroDeltaHoverEvent(
		0,
		FVector2D(1300.f, 250.f),
		FVector2D(1300.f, 250.f),
		TSet<FKey>(),
		EKeys::Invalid,
		0.f,
		FModifierKeysState());
	SettingsBtn->GetCachedWidget()->OnMouseEnter(SettingsBtn->GetCachedGeometry(), ZeroDeltaHoverEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestTrue("Synthesized zero-delta Enter marks SettingsBtn hovered in Slate", SettingsBtn->IsHovered());
	const FSlateRect SynthesizedHoverSettingsRect = CachedRect(SettingsBtn);
	TestTrue(FString::Printf(TEXT("Synthesized zero-delta hover on reopen must keep Settings at 50 px idle (got %.1f)"),
		SynthesizedHoverSettingsRect.Bottom - SynthesizedHoverSettingsRect.Top),
		FMath::IsNearlyEqual(SynthesizedHoverSettingsRect.Bottom - SynthesizedHoverSettingsRect.Top, 50.f, 1.5f));
	TestTrue("Synthesized zero-delta hover on reopen keeps Settings fill at PlateRaised",
		SettingsBtn->GetBackgroundColor().Equals(ThemeSub->GetActiveColors().PlateRaised, 0.01f));

	// Real Move with NO re-enter (Slate routes leaf OnMouseMove -> unhandled -> bubbles to PauseSlate).
	const FPointerEvent RealMoveNoReenterEvent(
		0,
		FVector2D(1312.f, 250.f),
		FVector2D(1300.f, 250.f),
		TSet<FKey>(),
		EKeys::Invalid,
		0.f,
		FModifierKeysState());
	const FReply LeafMoveReply = SettingsBtn->GetCachedWidget()->OnMouseMove(
		SettingsBtn->GetCachedGeometry(), RealMoveNoReenterEvent);
	TestFalse("SButton::OnMouseMove leaves uncaptured move unhandled so PauseMenu receives it",
		LeafMoveReply.IsEventHandled());
	PauseSlate->OnMouseMove(PauseMenu->GetCachedGeometry(), RealMoveNoReenterEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	const FSlateRect HoveredSettingsRect = CachedRect(SettingsBtn);
	TestTrue(FString::Printf(TEXT("Settings lifts to 53 px on real pointer move after zero-delta Enter with no re-enter (got %.1f)"),
		HoveredSettingsRect.Bottom - HoveredSettingsRect.Top),
		FMath::IsNearlyEqual(HoveredSettingsRect.Bottom - HoveredSettingsRect.Top, 53.f, 1.5f));

	// Keyboard nav clears stale hover while mouse stays parked on Settings (IsHovered stays true).
	Slate.SetUserFocus(0, InventoryBtn->GetCachedWidget(), EFocusCause::Navigation);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	const FSlateRect NavSettingsRect = CachedRect(SettingsBtn);
	TestTrue(FString::Printf(TEXT("Stale hover on Settings clears to 50 px idle after keyboard nav (got %.1f)"),
		NavSettingsRect.Bottom - NavSettingsRect.Top),
		FMath::IsNearlyEqual(NavSettingsRect.Bottom - NavSettingsRect.Top, 50.f, 1.5f));
	TestTrue("Stale hover on Settings returns fill to PlateRaised",
		SettingsBtn->GetBackgroundColor().Equals(ThemeSub->GetActiveColors().PlateRaised, 0.01f));
	TestTrue("Cursor remains parked over SettingsBtn after keyboard nav", SettingsBtn->IsHovered());

	// Zero-delta move while parked keeps Settings idle; small real nudge (2 px) re-lifts Settings.
	const FPointerEvent ParkedZeroDeltaMoveEvent(
		0,
		FVector2D(1312.f, 250.f),
		FVector2D(1312.f, 250.f),
		TSet<FKey>(),
		EKeys::Invalid,
		0.f,
		FModifierKeysState());
	PauseSlate->OnMouseMove(PauseMenu->GetCachedGeometry(), ParkedZeroDeltaMoveEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	const FSlateRect ParkedZeroRect = CachedRect(SettingsBtn);
	TestTrue(FString::Printf(TEXT("Zero-delta move on parked mouse keeps Settings at 50 px idle (got %.1f)"),
		ParkedZeroRect.Bottom - ParkedZeroRect.Top),
		FMath::IsNearlyEqual(ParkedZeroRect.Bottom - ParkedZeroRect.Top, 50.f, 1.5f));

	const FPointerEvent ParkedNudgeMoveEvent(
		0,
		FVector2D(1314.f, 250.f),
		FVector2D(1312.f, 250.f),
		TSet<FKey>(),
		EKeys::Invalid,
		0.f,
		FModifierKeysState());
	const FReply NudgeLeafReply = SettingsBtn->GetCachedWidget()->OnMouseMove(
		SettingsBtn->GetCachedGeometry(), ParkedNudgeMoveEvent);
	TestFalse("Parked nudge move bubbles unhandled from SButton to PauseMenu",
		NudgeLeafReply.IsEventHandled());
	PauseSlate->OnMouseMove(PauseMenu->GetCachedGeometry(), ParkedNudgeMoveEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	const FSlateRect NudgedSettingsRect = CachedRect(SettingsBtn);
	TestTrue(FString::Printf(TEXT("Nudge on mouse parked on Settings re-lifts tab to 53 px without re-enter (got %.1f)"),
		NudgedSettingsRect.Bottom - NudgedSettingsRect.Top),
		FMath::IsNearlyEqual(NudgedSettingsRect.Bottom - NudgedSettingsRect.Top, 53.f, 1.5f));
	SettingsBtn->GetCachedWidget()->OnMouseLeave(ParkedNudgeMoveEvent);

	// 5) Must-Fix #5: Gamepad RB after mouse-clicking Feats moves focus ring to active Inventory
	// even when CommonUI's HandleInputMethodChanged queued a deferred SetUserFocus(Feats) on LocalPlayer.
	PauseMenu->SetActiveTab(FName(TEXT("feats")));
	Slate.SetUserFocus(0, FeatsBtn->GetCachedWidget(), EFocusCause::Mouse);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	// Reproduce UE Widget.cpp:764: Feats->SetFocus() when Feats already has focus returns false from
	// SetUserFocus and queues DelayedSlateOperations.SetUserFocus(Feats) on LocalPlayer.
	Env.LocalPlayer->GetSlateOperations().SetUserFocus(FeatsBtn->GetCachedWidget().ToSharedRef());
	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	PauseMenu->SelectNextTab(); // feats -> inventory
	// Flush any uncancelled deferred focus request just as UGameViewportClient does at end of frame.
	if (TSharedPtr<SWidget> PendingFocus = Env.LocalPlayer->GetSlateOperations().GetUserFocusRecepient())
	{
		Slate.SetUserFocus(0, PendingFocus, EFocusCause::SetDirectly);
		Env.LocalPlayer->GetSlateOperations().CancelFocusRequest();
	}
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("Gamepad RB switches active tab to inventory",
		PauseMenu->GetActiveTabId(), FName(TEXT("inventory")));
	TestEqual("Focus ring visible after Gamepad RB",
		TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestTrue("Inventory tab holds focus after Gamepad RB (not stale Feats)",
		InventoryBtn->HasAnyUserFocus());
	TestFalse("Previous Feats tab no longer holds focus after Gamepad RB",
		FeatsBtn->HasAnyUserFocus());
	{
		const FSlateRect InvRect = CachedRect(InventoryBtn);
		const FSlateRect RbRingRect = CachedRect(TabFocusRing);
		TestTrue(FString::Printf(TEXT("Gamepad RB focus ring %s wraps active Inventory tab %s (not previous Feats)"),
			*RectString(RbRingRect), *RectString(InvRect)),
			FMath::IsNearlyEqual(RbRingRect.Left, InvRect.Left - 5.f, 2.5f)
			&& FMath::IsNearlyEqual(RbRingRect.Right, InvRect.Right + 5.f, 2.5f));
	}

	// Gamepad LB moves focus ring back to Feats.
	PauseMenu->SelectPreviousTab(); // inventory -> feats
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("Gamepad LB switches active tab back to feats",
		PauseMenu->GetActiveTabId(), FName(TEXT("feats")));
	{
		const FSlateRect FeatsRect = CachedRect(FeatsBtn);
		const FSlateRect LbRingRect = CachedRect(TabFocusRing);
		TestTrue(FString::Printf(TEXT("Gamepad LB focus ring %s wraps active Feats tab %s"),
			*RectString(LbRingRect), *RectString(FeatsRect)),
			FMath::IsNearlyEqual(LbRingRect.Left, FeatsRect.Left - 5.f, 2.5f)
			&& FMath::IsNearlyEqual(LbRingRect.Right, FeatsRect.Right + 5.f, 2.5f));
	}

	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	return true;
}

// ===========================================================================
// 6. Mordecai.UI.PauseShell.TabGlyphsAndHoverPressGeometry (AC-242.2, AC-242.3)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_TabGlyphsAndHoverPressGeometry,
	"Mordecai.UI.PauseShell.TabGlyphsAndHoverPressGeometry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_TabGlyphsAndHoverPressGeometry::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	UCommonInputSubsystem* CommonInput = Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	const FMordecaiUIThemeColors Diorama = ThemeSub->GetActiveColors();

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	const FVector2D Viewport1080(1920.f, 1080.f);
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, Viewport1080);

	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	UHorizontalBox* TabBar = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	UOverlay* TabFocusRing = Find<UOverlay>(PauseMenu, TEXT("TabFocusRing"));
	TestNotNull("TabBar exists", TabBar);
	TestNotNull("TabFocusRing exists", TabFocusRing);
	if (!TabBar || !TabFocusRing)
	{
		return true;
	}

	// AC-242.2: All 5 tabs carry their Tin Tally foundation glyph texture (T_UI_Glyph_<id>)
	// rendered as a 24x24 SImage alongside the direct TextBlock label (preserving bridge FirstTextChild).
	const FObjectPropertyBase* GlyphTexProp = FindFProperty<FObjectPropertyBase>(
		UMordecaiTabButton::StaticClass(), TEXT("LeadingGlyphTexture"));
	const FStructProperty* GlyphTintProp = FindFProperty<FStructProperty>(
		UMordecaiTabButton::StaticClass(), TEXT("LeadingGlyphTint"));
	TestNotNull("UMordecaiTabButton exposes LeadingGlyphTexture property", GlyphTexProp);
	TestNotNull("UMordecaiTabButton exposes LeadingGlyphTint property", GlyphTintProp);

	UMordecaiTabButton* CharBtn = nullptr;
	UMordecaiTabButton* SkillsBtn = nullptr;
	const TArray<FName> ExpectedIds = {
		FName(TEXT("character")), FName(TEXT("skills")), FName(TEXT("feats")),
		FName(TEXT("inventory")), FName(TEXT("settings"))
	};
	for (int32 Index = 0; Index < TabBar->GetChildrenCount() && Index < ExpectedIds.Num(); ++Index)
	{
		UMordecaiTabButton* Btn = Cast<UMordecaiTabButton>(TabBar->GetChildAt(Index));
		TestNotNull(FString::Printf(TEXT("Tab %d is UMordecaiTabButton"), Index), Btn);
		if (!Btn)
		{
			continue;
		}
		if (Btn->GetButtonId() == FName(TEXT("character")))
		{
			CharBtn = Btn;
		}
		if (Btn->GetButtonId() == FName(TEXT("skills")))
		{
			SkillsBtn = Btn;
		}

		const FString ExpectedTexName = FString::Printf(TEXT("T_UI_Glyph_%s"), *ExpectedIds[Index].ToString());
		if (GlyphTexProp)
		{
			UTexture2D* Tex = Cast<UTexture2D>(GlyphTexProp->GetObjectPropertyValue_InContainer(Btn));
			TestNotNull(FString::Printf(TEXT("Tab %s has loaded glyph texture"), *ExpectedIds[Index].ToString()), Tex);
			if (Tex)
			{
				TestEqual(FString::Printf(TEXT("Tab %s glyph asset name"), *ExpectedIds[Index].ToString()),
					Tex->GetName(), ExpectedTexName);
			}
		}

		// Slate widget tree inside the button contains a 24x24 SImage glyph while keeping TextBlock as direct child.
		const UTextBlock* DirectLabel = FirstDirectText(Btn);
		TestNotNull(FString::Printf(TEXT("Tab %s preserves direct UTextBlock child for bridge"), *ExpectedIds[Index].ToString()),
			DirectLabel);
		if (TSharedPtr<SWidget> BtnSlate = Btn->GetCachedWidget())
		{
			TSharedPtr<SWidget> GlyphImage = FindFirstSlateByType(BtnSlate.ToSharedRef(), FName(TEXT("SImage")));
			TestTrue(FString::Printf(TEXT("Tab %s Slate tree contains SImage glyph"), *ExpectedIds[Index].ToString()),
				GlyphImage.IsValid());
			if (GlyphImage.IsValid())
			{
				const FVector2D GlyphSize = GlyphImage->GetDesiredSize();
				TestTrue(FString::Printf(TEXT("Tab %s glyph size is 24x24 (got %.1fx%.1f)"),
					*ExpectedIds[Index].ToString(), GlyphSize.X, GlyphSize.Y),
					FMath::IsNearlyEqual(GlyphSize.X, 24.f, 1.f) && FMath::IsNearlyEqual(GlyphSize.Y, 24.f, 1.f));
			}
		}

		if (GlyphTintProp)
		{
			const FLinearColor* Tint = GlyphTintProp->ContainerPtrToValuePtr<FLinearColor>(Btn);
			const bool bActive = Btn->GetButtonId() == FName(TEXT("character"));
			const FLinearColor ExpectedTint = bActive ? Diorama.Ink : Diorama.TextMuted;
			TestTrue(FString::Printf(TEXT("Tab %s glyph tint matches %s"),
				*ExpectedIds[Index].ToString(), bActive ? TEXT("Ink") : TEXT("TextMuted")),
				Tint && Tint->Equals(ExpectedTint, 0.01f));
		}
	}

	if (!CharBtn || !SkillsBtn || !SkillsBtn->GetCachedWidget().IsValid())
	{
		return true;
	}

	// AC-242.3: Selected = 56 px (y 220..276), Inactive idle = 50 px (y 226..276),
	// Inactive hover = 53 px (y 223..276), Inactive press = 47 px (y 229..276),
	// and TabFocusRing top edge tracks measured button geometry (Top - 5 px), NOT hardcoded 6 px inset.
	constexpr float FocusRingOutset = 5.f;
	const FSlateRect ActiveRect = CachedRect(CharBtn);
	const FSlateRect IdleRect = CachedRect(SkillsBtn);
	TestTrue(FString::Printf(TEXT("Selected tab height is 56 px (got %.1f, rect %s)"),
		ActiveRect.Bottom - ActiveRect.Top, *RectString(ActiveRect)),
		FMath::IsNearlyEqual(ActiveRect.Bottom - ActiveRect.Top, 56.f, 1.5f));
	TestTrue(FString::Printf(TEXT("Inactive idle tab height is 50 px (got %.1f, rect %s)"),
		IdleRect.Bottom - IdleRect.Top, *RectString(IdleRect)),
		FMath::IsNearlyEqual(IdleRect.Bottom - IdleRect.Top, 50.f, 1.5f));

	// Hover inactive Skills tab + give it keyboard focus so we can verify both 53 px height AND ring top = 223 - 5 = 218.
	Slate.SetUserFocus(0, SkillsBtn->GetCachedWidget(), EFocusCause::Navigation);
	const FPointerEvent HoverEvent(
		0,
		FVector2D(790.f, 250.f),
		FVector2D(770.f, 250.f),
		TSet<FKey>(),
		EKeys::Invalid,
		0.f,
		FModifierKeysState());
	PauseSlate->OnMouseMove(PauseMenu->GetCachedGeometry(), HoverEvent);
	SkillsBtn->GetCachedWidget()->OnMouseEnter(SkillsBtn->GetCachedGeometry(), HoverEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);

	const FSlateRect HoverRect = CachedRect(SkillsBtn);
	const FSlateRect HoverRingRect = CachedRect(TabFocusRing);
	TestTrue(FString::Printf(TEXT("Inactive hovered tab lifts to 53 px (got %.1f, rect %s)"),
		HoverRect.Bottom - HoverRect.Top, *RectString(HoverRect)),
		FMath::IsNearlyEqual(HoverRect.Bottom - HoverRect.Top, 53.f, 1.5f));
	TestTrue(FString::Printf(TEXT("Focus ring top tracks hovered tab measured top (expected %.1f, got %.1f)"),
		HoverRect.Top - FocusRingOutset, HoverRingRect.Top),
		FMath::IsNearlyEqual(HoverRingRect.Top, HoverRect.Top - FocusRingOutset, 1.5f));
	if (const UTextBlock* SkillsLabel = FirstDirectText(SkillsBtn))
	{
		TestTrue("Hovered inactive tab label switches to Text token",
			SkillsLabel->GetColorAndOpacity().GetSpecifiedColor().Equals(Diorama.Text, 0.01f));
	}

	// Unhover, then press via keyboard Accept (Enter) while focused so focus ring stays visible and tracks 47 px visual pressed height
	// while keeping the button's slot hit rect un-shrunk at 50 px (S1).
	SkillsBtn->GetCachedWidget()->OnMouseLeave(HoverEvent);
	const FKeyEvent EnterDownEvent(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
	SkillsBtn->GetCachedWidget()->OnKeyDown(SkillsBtn->GetCachedGeometry(), EnterDownEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);

	const FSlateRect PressRect = CachedRect(SkillsBtn);
	const FSlateRect PressRingRect = CachedRect(TabFocusRing);
	TestTrue(FString::Printf(TEXT("S1: Unhovered press keeps slot hit rect un-shrunk at 50 px (got %.1f, rect %s)"),
		PressRect.Bottom - PressRect.Top, *RectString(PressRect)),
		FMath::IsNearlyEqual(PressRect.Bottom - PressRect.Top, 50.f, 1.5f));
	TestTrue("Inactive pressed tab uses Plate fill",
		SkillsBtn->GetBackgroundColor().Equals(Diorama.Plate, 0.01f));
	TestTrue(FString::Printf(TEXT("Focus ring top tracks visual 47 px pressed top y=229 (expected %.1f, got %.1f)"),
		229.f - FocusRingOutset, PressRingRect.Top),
		FMath::IsNearlyEqual(PressRingRect.Top, 229.f - FocusRingOutset, 1.5f));

	// Release key so state returns cleanly.
	SkillsBtn->GetCachedWidget()->OnKeyUp(SkillsBtn->GetCachedGeometry(), EnterDownEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);

	// S1: Mouse click at design y = 225 on a hovered inactive tab (y 223..276) must NOT shrink the hit rect
	// on MouseButtonDown and MUST select the tab on MouseButtonUp.
	PauseMenu->SetActiveTab(FName(TEXT("character")));
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	PauseSlate->OnMouseMove(PauseMenu->GetCachedGeometry(), HoverEvent);
	SkillsBtn->GetCachedWidget()->OnMouseEnter(SkillsBtn->GetCachedGeometry(), HoverEvent);
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	auto MakeWidgetPathFromBubble = [&Window](const TArray<FWidgetAndPointer>& Bubble) -> FWidgetPath
	{
		FArrangedChildren Arranged(EVisibility::All);
		for (const FWidgetAndPointer& Entry : Bubble)
		{
			Arranged.AddWidget(Entry);
		}
		return FWidgetPath(Window, Arranged);
	};

	const FSlateRect HoveredForClickRect = CachedRect(SkillsBtn);
	const FVector2D ClickPos((HoveredForClickRect.Left + HoveredForClickRect.Right) * 0.5f, 225.f);
	const TArray<FWidgetAndPointer> DownBubble = Window->GetHittestGrid().GetBubblePath(ClickPos, 0.f, false);
	TestTrue("S1: FHittestGrid hits hovered Skills tab at design y=225 before press", DownBubble.Num() > 0);
	const FWidgetPath DownPath = MakeWidgetPathFromBubble(DownBubble);
	const FPointerEvent ClickDownEvent(
		0,
		ClickPos,
		ClickPos,
		TSet<FKey>{ EKeys::LeftMouseButton },
		EKeys::LeftMouseButton,
		0.f,
		FModifierKeysState());
	const FReply DownReply = SkillsBtn->GetCachedWidget()->OnMouseButtonDown(SkillsBtn->GetCachedGeometry(), ClickDownEvent);
	TSharedPtr<FSlateUser> SlateUser = Slate.GetUser(0);
	if (SlateUser.IsValid() && DownReply.GetMouseCaptor().IsValid() && DownPath.Widgets.Num() > 0)
	{
		SlateUser->SetPointerCaptor(0, DownReply.GetMouseCaptor().ToSharedRef(), DownPath);
	}
	ON_SCOPE_EXIT
	{
		if (SlateUser.IsValid())
		{
			SlateUser->ReleaseCapture(0);
		}
	};
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);

	const FSlateRect PressedHitRect = CachedRect(SkillsBtn);
	TestTrue(FString::Printf(TEXT("S1: Hover-pressed tab hit rect still contains design y=225 (got %s)"),
		*RectString(PressedHitRect)),
		PressedHitRect.ContainsPoint(ClickPos));

	const TArray<FWidgetAndPointer> PressedBubble = Window->GetHittestGrid().GetBubblePath(ClickPos, 0.f, false);
	bool bSkillsHitAtY225 = false;
	for (const FWidgetAndPointer& Entry : PressedBubble)
	{
		if (Entry.Widget == SkillsBtn->GetCachedWidget())
		{
			bSkillsHitAtY225 = true;
			break;
		}
	}
	TestTrue("S1: FHittestGrid still hits hovered Skills tab at design y=225 while pressed", bSkillsHitAtY225);
	if (!bSkillsHitAtY225)
	{
		SkillsBtn->GetCachedWidget()->OnMouseLeave(ClickDownEvent);
	}
	const FPointerEvent ClickUpEvent(
		0,
		ClickPos,
		ClickPos,
		TSet<FKey>{},
		EKeys::LeftMouseButton,
		0.f,
		FModifierKeysState());
	SkillsBtn->GetCachedWidget()->OnMouseButtonUp(SkillsBtn->GetCachedGeometry(), ClickUpEvent);
	if (SlateUser.IsValid())
	{
		SlateUser->ReleaseCapture(0);
	}
	PaintWindow(PauseMenu, PauseSlate, Window, Viewport1080);
	TestEqual("S1: Clicking design y=225 on hovered inactive Skills tab selects Skills",
		PauseMenu->GetActiveTabId(), FName(TEXT("skills")));
	return true;
}

// ===========================================================================
// 7. Mordecai.UI.PauseShell.Responsive4x3AndCodeHealth (AC-242.4, AC-242.6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_Responsive4x3AndCodeHealth,
	"Mordecai.UI.PauseShell.Responsive4x3AndCodeHealth",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_Responsive4x3AndCodeHealth::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	UCommonInputSubsystem* CommonInput = Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = PaintForCachedGeometry(PauseMenu, PauseSlate, FVector2D(1920.f, 1080.f));

	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	UWidget* TitlePlate = Find<UWidget>(PauseMenu, TEXT("TitlePlate"));
	UWidget* LeftString = Find<UWidget>(PauseMenu, TEXT("NameplateStringLeft"));
	UWidget* RightString = Find<UWidget>(PauseMenu, TEXT("NameplateStringRight"));
	UWidget* MenuColumn = Find<UWidget>(PauseMenu, TEXT("MenuColumn"));
	UWidget* SpikePanel = Find<UWidget>(PauseMenu, TEXT("SpikePanel"));
	UOverlay* TabFocusRing = Find<UOverlay>(PauseMenu, TEXT("TabFocusRing"));
	UHorizontalBox* TabBar = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	TestNotNull("TitlePlate exists", TitlePlate);
	TestNotNull("NameplateStringLeft exists", LeftString);
	TestNotNull("NameplateStringRight exists", RightString);
	TestNotNull("MenuColumn exists", MenuColumn);
	TestNotNull("SpikePanel exists", SpikePanel);
	if (!TitlePlate || !LeftString || !RightString || !MenuColumn || !SpikePanel)
	{
		return true;
	}

	// AC-242.4: At 4:3 (1024x768 under ScaleToFit -> logical 1920x1440) and 16:10 (1920x1200),
	// nameplate strings stay attached to TitlePlate grommets and SpikePanel stays on screen without overlapping MenuColumn.
	const FVector2D AspectViewports[] = { FVector2D(1024.f, 768.f), FVector2D(1920.f, 1200.f) };
	for (const FVector2D& VP : AspectViewports)
	{
		PaintWindow(PauseMenu, PauseSlate, Window, VP);
		const FSlateRect PlateRect = CachedRect(TitlePlate);
		const FSlateRect LRect = CachedRect(LeftString);
		const FSlateRect RRect = CachedRect(RightString);
		const FSlateRect ColRect = CachedRect(MenuColumn);
		const FSlateRect SpikeRect = CachedRect(SpikePanel);
		const FSlateRect RootRect(0.f, 0.f, VP.X, VP.Y);

		TestTrue(FString::Printf(TEXT("%.0fx%.0f Left string bottom (%.1f) reaches TitlePlate top (%.1f)"),
			VP.X, VP.Y, LRect.Bottom, PlateRect.Top),
			LRect.Bottom >= PlateRect.Top - 1.f);
		TestTrue(FString::Printf(TEXT("%.0fx%.0f Right string bottom (%.1f) reaches TitlePlate top (%.1f)"),
			VP.X, VP.Y, RRect.Bottom, PlateRect.Top),
			RRect.Bottom >= PlateRect.Top - 1.f);
		TestTrue(FString::Printf(TEXT("%.0fx%.0f SpikePanel %s stays within viewport %s"),
			VP.X, VP.Y, *RectString(SpikeRect), *RectString(RootRect)),
			ContainsRect(RootRect, SpikeRect));
		TestFalse(FString::Printf(TEXT("%.0fx%.0f SpikePanel %s does not overlap MenuColumn %s"),
			VP.X, VP.Y, *RectString(SpikeRect), *RectString(ColRect)),
			Intersects(SpikeRect, ColRect));
	}

	// Returning to 16:9 1920x1080 keeps SpikePanel at documented x 1500-1880, y 142-822
	// (S3 coordinator decision 2026-12-09: under ScaleToFit at 1920x1080, 4:3 renders at logical 1920x1440
	// where the full right gutter is always available, so no collapse/re-centre branch exists).
	PaintWindow(PauseMenu, PauseSlate, Window, FVector2D(1920.f, 1080.f));
	TestNotEqual("1920x1080 keeps SpikePanel visible",
		SpikePanel->GetVisibility(), ESlateVisibility::Collapsed);
	TestTrue(FString::Printf(TEXT("1920x1080 keeps SpikePanel box x 1500-1880, y 142-822 (got %s)"),
		*RectString(CachedRect(SpikePanel))),
		RectMatchesBox(CachedRect(SpikePanel), 1500.f, 142.f, 1880.f, 822.f));

	// AC-242.6: Full-rebuild path (UnregisterTab) resets stale FocusedTabId so TabFocusRing does not linger.
	if (TabBar && TabFocusRing)
	{
		UMordecaiTabButton* SettingsBtn = nullptr;
		for (UWidget* Child : TabBar->GetAllChildren())
		{
			if (UMordecaiTabButton* Btn = Cast<UMordecaiTabButton>(Child);
				Btn && Btn->GetButtonId() == FName(TEXT("settings")))
			{
				SettingsBtn = Btn;
				break;
			}
		}
		TestNotNull("Settings button found before UnregisterTab", SettingsBtn);
		if (SettingsBtn && SettingsBtn->GetCachedWidget().IsValid())
		{
			Slate.SetUserFocus(0, SettingsBtn->GetCachedWidget(), EFocusCause::Navigation);
			PaintWindow(PauseMenu, PauseSlate, Window, FVector2D(1920.f, 1080.f));
			TestEqual("Focus ring visible on settings before UnregisterTab",
				TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);

			PauseMenu->UnregisterTab(FName(TEXT("settings")));
			// Re-registering settings must NOT resurrect a stale FocusedTabId from before the full rebuild.
			PauseMenu->RegisterTab(
				FName(TEXT("settings")),
				FText::FromString(TEXT("Settings")),
				UMordecaiPauseMenuPlaceholderWidget::StaticClass());
			PaintWindow(PauseMenu, PauseSlate, Window, FVector2D(1920.f, 1080.f));
			TestEqual("Full-rebuild path resets FocusedTabId so TabFocusRing stays Collapsed after re-register",
				TabFocusRing->GetVisibility(), ESlateVisibility::Collapsed);
		}
	}

	return true;
}

// ===========================================================================
// 9. Mordecai.UI.PauseShell.FocusRingPositionsInSameFrame (US-250 / issue #251, AC-250.4)
// Focus ring and active-tab join bridge must match the focused/active tab's
// geometry on the VERY SAME SINGLE SLATE FRAME (no Tick, no second paint pass)
// for menu open (ActivateWidget), keyboard focus navigation, and gamepad RB/LB.
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PauseShell_FocusRingPositionsInSameFrame,
	"Mordecai.UI.PauseShell.FocusRingPositionsInSameFrame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PauseShell_FocusRingPositionsInSameFrame::RunTest(const FString& Parameters)
{
	using namespace MordecaiPauseShellTestHelpers;

	FThemedPauseEnv Env;
	ON_SCOPE_EXIT { Env.TeardownThemed(); };
	if (!TestTrue("themed controlled player world", Env.SetupThemed()))
	{
		return true;
	}

	UMordecaiUIThemeSubsystem* ThemeSub = Env.LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>();
	UCommonInputSubsystem* CommonInput = Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
	ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

	ICommonInputModule::GetSettings().LoadData();
	UMordecaiPauseMenuWidget* PauseMenu = Env.MakeWidget<UMordecaiPauseMenuWidget>();
	TestNotNull("PauseMenu constructed", PauseMenu);
	if (!PauseMenu)
	{
		return true;
	}

	const FVector2D Viewport1080(1920.f, 1080.f);
	const float DPIScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(FIntPoint(1920, 1080));
	const FVector2D LogicalSize = Viewport1080 / DPIScale;
	TSharedRef<SWidget> PauseSlate = PauseMenu->TakeWidget();
	TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(LogicalSize);
	Window->SetContent(PauseSlate);

	FSlateApplication& Slate = FSlateApplication::Get();
	Slate.RegisterVirtualWindow(Window);
	ON_SCOPE_EXIT
	{
		Slate.ClearUserFocus(0);
		Slate.UnregisterVirtualWindow(Window);
	};

	UHorizontalBox* TabBar = Find<UHorizontalBox>(PauseMenu, TEXT("TabBar"));
	UOverlay* TabFocusRing = Find<UOverlay>(PauseMenu, TEXT("TabFocusRing"));
	UBorder* JoinBridge = Find<UBorder>(PauseMenu, TEXT("SelectedTabJoinBridge"));
	TestNotNull("TabBar exists", TabBar);
	TestNotNull("TabFocusRing exists", TabFocusRing);
	TestNotNull("SelectedTabJoinBridge exists", JoinBridge);
	if (!TabBar || !TabFocusRing || !JoinBridge)
	{
		return true;
	}

	auto FindTabButton = [TabBar](FName TabId) -> UMordecaiTabButton*
	{
		for (UWidget* Child : TabBar->GetAllChildren())
		{
			if (UMordecaiTabButton* Btn = Cast<UMordecaiTabButton>(Child);
				Btn && Btn->GetButtonId() == TabId)
			{
				return Btn;
			}
		}
		return nullptr;
	};

	constexpr float FocusRingOutset = 5.f;
	auto VerifySameFrameRing = [&](FName ExpectedTabId, const TCHAR* Context)
	{
		UMordecaiTabButton* Btn = FindTabButton(ExpectedTabId);
		if (!TestNotNull(FString::Printf(TEXT("%s button %s exists"), Context, *ExpectedTabId.ToString()), Btn))
		{
			return;
		}
		const FSlateRect TabRect = CachedRect(Btn);
		const FSlateRect RingRect = CachedRect(TabFocusRing);
		TestEqual(FString::Printf(TEXT("%s TabFocusRing visible on same frame"), Context),
			TabFocusRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestTrue(
			FString::Printf(TEXT("%s TabFocusRing %s matches tab %s %s (+%.0f L/T/R, 0 B, tol 1.5) on SAME single frame"),
				Context, *RectString(RingRect), *ExpectedTabId.ToString(), *RectString(TabRect), FocusRingOutset),
			RectMatchesBox(
				RingRect,
				TabRect.Left - FocusRingOutset,
				TabRect.Top - FocusRingOutset,
				TabRect.Right + FocusRingOutset,
				TabRect.Bottom,
				1.5f));
	};

	// 1) Menu open (freshly activated widget, NEVER painted before): ONE single PaintSingleFrame MUST place
	//    both TabFocusRing and SelectedTabJoinBridge onto the active Character tab with zero frame lag.
	PauseMenu->ActivateWidget();
	PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
	VerifySameFrameRing(FName(TEXT("character")), TEXT("Menu open frame 1"));
	TestEqual("Menu open frame 1 SelectedTabJoinBridge visible",
		JoinBridge->GetVisibility(), ESlateVisibility::HitTestInvisible);
	if (UMordecaiTabButton* CharBtn = FindTabButton(FName(TEXT("character"))))
	{
		const FSlateRect CharRect = CachedRect(CharBtn);
		const FSlateRect BridgeRect = CachedRect(JoinBridge);
		TestTrue(FString::Printf(TEXT("Menu open frame 1 JoinBridge %s spans active Character tab %s"),
			*RectString(BridgeRect), *RectString(CharRect)),
			BridgeRect.Left >= CharRect.Left - 1.f
			&& BridgeRect.Right <= CharRect.Right + 1.f
			&& BridgeRect.Top < 276.f
			&& BridgeRect.Bottom >= 278.5f);
	}

	// 2) Keyboard navigation (EFocusCause::Navigation): moving focus across tabs (including from a hovered
	//    53 px tab so slot padding shrinks 53 -> 50 px in the same frame) MUST snap the focus ring in 1 frame.
	UMordecaiTabButton* SkillsBtn = FindTabButton(FName(TEXT("skills")));
	UMordecaiTabButton* FeatsBtn = FindTabButton(FName(TEXT("feats")));
	UMordecaiTabButton* CharBtn = FindTabButton(FName(TEXT("character")));
	if (SkillsBtn && FeatsBtn && CharBtn
		&& SkillsBtn->GetCachedWidget().IsValid()
		&& FeatsBtn->GetCachedWidget().IsValid()
		&& CharBtn->GetCachedWidget().IsValid())
	{
		// Hover Skills first so it lifts to 53 px, then navigate via keyboard to Skills -> Feats -> Character.
		const FPointerEvent HoverEvent(
			0, FVector2D(790.f, 250.f), FVector2D(770.f, 250.f),
			TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState());
		PauseSlate->OnMouseMove(PauseMenu->GetCachedGeometry(), HoverEvent);
		SkillsBtn->GetCachedWidget()->OnMouseEnter(SkillsBtn->GetCachedGeometry(), HoverEvent);
		PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);

		Slate.SetUserFocus(0, SkillsBtn->GetCachedWidget(), EFocusCause::Navigation);
		PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
		VerifySameFrameRing(FName(TEXT("skills")), TEXT("Keyboard nav to skills (clears hover) frame 1"));

		Slate.SetUserFocus(0, FeatsBtn->GetCachedWidget(), EFocusCause::Navigation);
		PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
		VerifySameFrameRing(FName(TEXT("feats")), TEXT("Keyboard nav to feats frame 1"));

		Slate.SetUserFocus(0, CharBtn->GetCachedWidget(), EFocusCause::Navigation);
		PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
		VerifySameFrameRing(FName(TEXT("character")), TEXT("Keyboard nav back to character frame 1"));
	}

	// 3) Gamepad RB/LB tab cycling (SelectNextTab / SelectPreviousTab): active tab lifts 50 -> 56 px and
	//    focus moves in the same tick; ONE single PaintSingleFrame MUST wrap the newly active 56 px tab
	//    (Top = 220 - 5 = 215, NOT stale 226 - 5 = 221).
	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);

	PauseMenu->SelectNextTab(); // character -> skills
	PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
	VerifySameFrameRing(FName(TEXT("skills")), TEXT("Gamepad RB character->skills frame 1"));

	PauseMenu->SelectNextTab(); // skills -> feats
	PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
	VerifySameFrameRing(FName(TEXT("feats")), TEXT("Gamepad RB skills->feats frame 1"));

	PauseMenu->SelectPreviousTab(); // feats -> skills
	PaintSingleFrame(PauseMenu, PauseSlate, Window, Viewport1080);
	VerifySameFrameRing(FName(TEXT("skills")), TEXT("Gamepad LB feats->skills frame 1"));

	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
