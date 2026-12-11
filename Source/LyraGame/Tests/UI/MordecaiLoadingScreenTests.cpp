// Project Mordecai — Loading Screen Tests (issue #39)
//
// The packaged game showed Lyra's loading screen (the LYRA logo and a debug line) on every load: Config/DefaultGame.ini
// pointed CommonLoadingScreenSettings.LoadingScreenWidget at Lyra's W_LoadingScreen_Host. The Mordecai loading screen
// is a native widget that builds its own tree. ULoadingScreenManager creates it with
// UUserWidget::CreateWidgetInstance(GameInstance), which gives it a player context only when the game instance's first
// local player has a player controller. Nothing guarantees that, so these tests create it the same way from a game
// instance without a local player: the case where NativeOnInitialized does not run.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "HAL/PlatformMisc.h"
#include "Mordecai/UI/MordecaiLoadingScreenWidget.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTallyWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Tests/AutomationCommon.h"
#include "Widgets/SWidget.h"

namespace MordecaiLoadingScreenTest
{
	/** The widget's non-empty visible TextBlock texts in tree order, as one string: "Project Mordecai | Loading...". */
	FString DrawnTexts(const UUserWidget* Widget)
	{
		TArray<FString> Texts;
		if (Widget && Widget->WidgetTree)
		{
			Widget->WidgetTree->ForEachWidget([&Texts](UWidget* Child)
			{
				if (const UTextBlock* Text = Cast<UTextBlock>(Child))
				{
					// Skip collapsed/hidden subtrees (e.g. after ClearTip())
					const UWidget* Cur = Text;
					while (Cur)
					{
						if (Cur->GetVisibility() == ESlateVisibility::Collapsed
							|| Cur->GetVisibility() == ESlateVisibility::Hidden)
						{
							return;
						}
						Cur = Cur->GetParent();
					}
					const FString String = Text->GetText().ToString();
					if (!String.IsEmpty())
					{
						Texts.Add(String);
					}
				}
			});
		}
		return FString::Join(Texts, TEXT(" | "));
	}

	/** A game instance with no local player: the boot case, where the widget gets no player context. */
	struct FLoadingScreenTestEnv
	{
		FTestWorldWrapper WorldWrapper;
		UGameInstance* GameInstance = nullptr;

		bool Setup(FAutomationTestBase& Test)
		{
			if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
			{
				WorldWrapper.ForwardErrorMessages(&Test);
				return false;
			}
			UWorld* World = WorldWrapper.GetTestWorld();
			GameInstance = World ? World->GetGameInstance() : nullptr;
			return GameInstance != nullptr;
		}

		/** What ULoadingScreenManager::ShowLoadingScreen does (LoadingScreenManager.cpp). */
		UUserWidget* CreateLikeTheManager() const
		{
			return UUserWidget::CreateWidgetInstance(*GameInstance, UMordecaiLoadingScreenWidget::StaticClass(), NAME_None);
		}
	};
}

// ---------------------------------------------------------------------------
// 1. Mordecai.UI.LoadingScreen.IsTheConfiguredLoadingScreen
// CommonLoadingScreenSettings.LoadingScreenWidget names the native Mordecai widget: not Lyra's W_LoadingScreen_Host
// (the LYRA logo), and no Blueprint, so nothing has to be cooked for it.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_IsTheConfiguredLoadingScreen,
	"Mordecai.UI.LoadingScreen.IsTheConfiguredLoadingScreen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_IsTheConfiguredLoadingScreen::RunTest(const FString& Parameters)
{
	const TSubclassOf<UUserWidget> Configured = UMordecaiLoadingScreenWidget::GetConfiguredLoadingScreenWidgetClass();
	if (!TestNotNull("CommonLoadingScreenSettings.LoadingScreenWidget loads a widget class", Configured.Get()))
	{
		return true;
	}
	TestEqualSensitive("the loading screen manager shows the Mordecai loading screen", Configured->GetPathName(),
		UMordecaiLoadingScreenWidget::StaticClass()->GetPathName());
	TestNull("a native class, not a Blueprint", Cast<UBlueprintGeneratedClass>(Configured.Get()));
	return true;
}

// ---------------------------------------------------------------------------
// 2. Mordecai.UI.LoadingScreen.BuildsItsTreeWithoutAPlayer
// Created the manager's way from a game instance without a local player (no player context, so no
// NativeOnInitialized): the tree is still there, with the game's name and the status line.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_BuildsItsTreeWithoutAPlayer,
	"Mordecai.UI.LoadingScreen.BuildsItsTreeWithoutAPlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_BuildsItsTreeWithoutAPlayer::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}
	TestNull("the boot case: no local player yet", Env.GameInstance->GetFirstGamePlayer());

	UUserWidget* Screen = Env.CreateLikeTheManager();
	if (!TestNotNull("CreateWidgetInstance made the widget", Screen))
	{
		return true;
	}
	TestTrue("the widget has a tree with a root", Screen->WidgetTree && Screen->WidgetTree->RootWidget);

	// M5: restore exact DrawnTexts check (with default tip visible, and exact "Project Mordecai | Loading..." when tip is cleared)
	UMordecaiLoadingScreenWidget* LoadingScreen = Cast<UMordecaiLoadingScreenWidget>(Screen);
	const FString WithTipTexts = DrawnTexts(Screen);
	const FString ExpectedPrefix = TEXT("Project Mordecai | Loading... | Tip | ");
	TestTrue("drawn texts start with Project Mordecai | Loading... | Tip | <curated tip>",
		WithTipTexts.StartsWith(ExpectedPrefix));
	const FString RenderedTip = WithTipTexts.RightChop(ExpectedPrefix.Len());
	bool bMatchesCuratedTip = false;
	if (const UDataTable* CookedTips = LoadObject<UDataTable>(nullptr, TEXT("/MordecaiCore/UI/TinTally/DT_LoadingTips.DT_LoadingTips")))
	{
		TArray<FMordecaiLoadingTipRow*> CookedRows;
		CookedTips->GetAllRows<FMordecaiLoadingTipRow>(TEXT("LoadingScreenTest"), CookedRows);
		for (const FMordecaiLoadingTipRow* Row : CookedRows)
		{
			if (Row && Row->TipText.ToString() == RenderedTip)
			{
				bMatchesCuratedTip = true;
				break;
			}
		}
	}
	if (!bMatchesCuratedTip)
	{
		for (const FMordecaiLoadingTipRow& Row : UMordecaiLoadingScreenWidget::GetDefaultLoadingTips())
		{
			if (Row.TipText.ToString() == RenderedTip)
			{
				bMatchesCuratedTip = true;
				break;
			}
		}
	}
	TestTrue("rendered tip matches a curated default or DT_LoadingTips row", bMatchesCuratedTip);

	if (TestNotNull("LoadingScreen cast", LoadingScreen))
	{
		LoadingScreen->ClearTip();
		TestEqualSensitive("drawn texts without tip are exact Project Mordecai | Loading...",
			DrawnTexts(Screen), FString(TEXT("Project Mordecai | Loading...")));
	}
	TestEqualSensitive("the title comes from GetTitleText", UMordecaiLoadingScreenWidget::GetTitleText().ToString(),
		FString(TEXT("Project Mordecai")));
	TestEqualSensitive("the status line comes from GetStatusText", UMordecaiLoadingScreenWidget::GetStatusText().ToString(),
		FString(TEXT("Loading...")));
	return true;
}

// ---------------------------------------------------------------------------
// 3. Mordecai.UI.LoadingScreen.BuildsItsTreeOnce
// Initialize runs again for a widget that is already initialized: the tree is built once.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_BuildsItsTreeOnce,
	"Mordecai.UI.LoadingScreen.BuildsItsTreeOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_BuildsItsTreeOnce::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}
	UUserWidget* Screen = Env.CreateLikeTheManager();
	if (!TestNotNull("CreateWidgetInstance made the widget", Screen) || !TestNotNull("tree", Screen->WidgetTree.Get()))
	{
		return true;
	}
	UTextBlock* Title = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("TitleText"));
	if (!TestNotNull("TitleText", Title))
	{
		return true;
	}
	// A rebuild reuses the widgets' names, so it replaces each one in place (same address, same count): only the
	// state shows it. A second build would reset this text to the title.
	Title->SetText(FText::FromString(TEXT("built once")));
	const FString ExpectedBefore = DrawnTexts(Screen);

	TestFalse("a second Initialize reports nothing new to initialize", Screen->Initialize());
	TestEqualSensitive("the tree was not built again (exact DrawnTexts unchanged)", DrawnTexts(Screen), ExpectedBefore);
	TestTrue("exact DrawnTexts preserves built once | Loading...",
		DrawnTexts(Screen).StartsWith(TEXT("built once | Loading...")));
	return true;
}

// ---------------------------------------------------------------------------
// 4. Mordecai.UI.LoadingScreen.OpaqueFullScreenBackground
// The first child of the root canvas, drawn under everything else, is an opaque border stretched over the whole
// screen: while the manager holds the screen up it renders the world again, and nothing of it may show through.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_OpaqueFullScreenBackground,
	"Mordecai.UI.LoadingScreen.OpaqueFullScreenBackground",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_OpaqueFullScreenBackground::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}
	UUserWidget* Screen = Env.CreateLikeTheManager();
	const UCanvasPanel* Root = (Screen && Screen->WidgetTree) ? Cast<UCanvasPanel>(Screen->WidgetTree->RootWidget) : nullptr;
	if (!TestNotNull("the root is a canvas panel", Root) || !TestTrue("the canvas has children", Root->GetChildrenCount() > 0))
	{
		return true;
	}
	const UBorder* Background = Cast<UBorder>(Root->GetChildAt(0));
	if (!TestNotNull("the first (bottom) child is a border", Background))
	{
		return true;
	}
	TestEqual("the background is opaque", Background->GetBrushColor().A, 1.f);
	const UCanvasPanelSlot* BackgroundSlot = Cast<UCanvasPanelSlot>(Background->Slot);
	if (TestNotNull("the background sits in a canvas slot", BackgroundSlot))
	{
		const FAnchors Anchors = BackgroundSlot->GetAnchors();
		TestTrue("anchored to the whole screen",
			Anchors.Minimum == FVector2D(0.f, 0.f) && Anchors.Maximum == FVector2D(1.f, 1.f));
		TestTrue("no margin", BackgroundSlot->GetOffsets() == FMargin(0.f));
	}
	return true;
}

// ---------------------------------------------------------------------------
// 5. Mordecai.UI.LoadingScreen.NoLyraBranding
// Nothing of Lyra's screen: no nested user widget (the logo was W_LyraLogo_LoadingScreen), no image (the logo
// textures and materials), no text naming Lyra.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_NoLyraBranding,
	"Mordecai.UI.LoadingScreen.NoLyraBranding",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_NoLyraBranding::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}
	UUserWidget* Screen = Env.CreateLikeTheManager();
	if (!TestNotNull("CreateWidgetInstance made the widget", Screen) || !TestNotNull("tree", Screen->WidgetTree.Get()))
	{
		return true;
	}
	// M5: Recursively walk the entire widget tree INCLUDING nested UUserWidget subtrees
	// (UMordecaiTallyWidget, UMordecaiKeycapWidget), verifying no nested image, border brush,
	// class name, or text anywhere references Lyra content.
	int32 TotalInspected = 0;
	TFunction<void(const UUserWidget*, int32)> AuditTreeRecursive = [&](const UUserWidget* Scope, int32 Depth)
	{
		if (!Scope || !Scope->WidgetTree)
		{
			return;
		}
		TArray<UWidget*> Widgets;
		Scope->WidgetTree->GetAllWidgets(Widgets);
		for (const UWidget* Widget : Widgets)
		{
			++TotalInspected;
			const FString Name = Widget->GetName();
			const FString ClassName = Widget->GetClass()->GetName();
			TestFalse(*FString::Printf(TEXT("%s class (%s) is not Lyra"), *Name, *ClassName),
				ClassName.Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));

			if (const UUserWidget* Nested = Cast<UUserWidget>(Widget))
			{
				TestTrue(*FString::Printf(TEXT("nested user widget %s (%s) is a Mordecai Tin Tally widget"), *Name, *ClassName),
					Nested->IsA<UMordecaiTallyWidget>() || Nested->IsA<UMordecaiKeycapWidget>());
				AuditTreeRecursive(Nested, Depth + 1);
			}

			if (const UImage* Img = Cast<UImage>(Widget))
			{
				if (const UObject* Resource = Img->GetBrush().GetResourceObject())
				{
					const FString ResPath = Resource->GetPathName();
					TestFalse(*FString::Printf(TEXT("image %s resource (%s) does not reference Lyra"), *Name, *ResPath),
						ResPath.Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
					TestTrue(*FString::Printf(TEXT("image %s resource (%s) comes from MordecaiCore Tin Tally or CommonInput stock"), *Name, *ResPath),
						ResPath.StartsWith(TEXT("/MordecaiCore/UI/TinTally/"))
						|| ResPath.StartsWith(TEXT("/Game/UI/Foundation/Platform/Input/")));
				}
			}

			if (const UBorder* Border = Cast<UBorder>(Widget))
			{
				if (const UObject* Resource = Border->Background.GetResourceObject())
				{
					const FString ResPath = Resource->GetPathName();
					TestFalse(*FString::Printf(TEXT("border %s resource (%s) does not reference Lyra"), *Name, *ResPath),
						ResPath.Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
				}
			}

			if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
			{
				TestFalse(*FString::Printf(TEXT("%s does not name Lyra"), *Name),
					Text->GetText().ToString().Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
			}
		}
	};

	AuditTreeRecursive(Screen, 0);
	TestTrue("the screen and nested subtrees have content", TotalInspected > 0);
	return true;
}

// ---------------------------------------------------------------------------
// 6. Mordecai.UI.LoadingScreen.TinTallyBindingsAndCopy (US-112, AC-112.4, AC-112.6)
// Verifies Background, TitleText, StatusText, TallyThrobber, TipBorder, TipKey,
// TipText, exact "Tip" label, and ClearTip/SetTip behavior without a local player.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_TinTallyBindingsAndCopy,
	"Mordecai.UI.LoadingScreen.TinTallyBindingsAndCopy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_TinTallyBindingsAndCopy::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiLoadingScreenWidget* Screen = Cast<UMordecaiLoadingScreenWidget>(Env.CreateLikeTheManager());
	if (!TestNotNull("created UMordecaiLoadingScreenWidget", Screen))
	{
		return true;
	}

	TestEqualSensitive("Tip label copy is Tip", UMordecaiLoadingScreenWidget::GetTipLabelCopy().ToString(), FString(TEXT("Tip")));
	TestTrue("Default loading tips are non-empty", UMordecaiLoadingScreenWidget::GetDefaultLoadingTips().Num() >= 2);

	TestNotNull("Background binding present", Screen->GetBackgroundWidget());
	TestNotNull("TitleText binding present", Screen->GetTitleTextWidget());
	TestNotNull("StatusText binding present", Screen->GetStatusTextWidget());
	TestNotNull("TallyThrobber binding present", Screen->GetTallyThrobberWidget());
	TestNotNull("TipBorder binding present", Screen->GetTipBorderWidget());
	TestNotNull("TipLabel binding present", Screen->GetTipLabelWidget());
	TestNotNull("TipKey binding present", Screen->GetTipKeyWidget());
	TestNotNull("TipText binding present", Screen->GetTipTextWidget());

	if (UTextBlock* TitleWidget = Screen->GetTitleTextWidget())
	{
		TestEqualSensitive("TitleText holds Project Mordecai", TitleWidget->GetText().ToString(), FString(TEXT("Project Mordecai")));
		TestEqual("TitleText transforms to uppercase (PROJECT MORDECAI)", TitleWidget->GetTextTransformPolicy(), ETextTransformPolicy::ToUpper);
	}
	if (UTextBlock* StatusWidget = Screen->GetStatusTextWidget())
	{
		TestEqualSensitive("StatusText holds Loading...", StatusWidget->GetText().ToString(), FString(TEXT("Loading...")));
	}
	if (UTextBlock* TipLabel = Screen->GetTipLabelWidget())
	{
		TestEqualSensitive("TipLabel holds Tip", TipLabel->GetText().ToString(), FString(TEXT("Tip")));
	}

	// Default screen starts with a visible tip strip
	TestTrue("Tip strip visible with default tip", Screen->IsTipStripVisible());

	// ClearTip collapses TipBorder (LoadingScreen/README.md No tip state)
	Screen->ClearTip();
	TestFalse("ClearTip collapses TipBorder", Screen->IsTipStripVisible());

	// SetTip shows TipBorder and configures TipText + TipKey
	Screen->SetTip(FText::FromString(TEXT("Pick up items. You can carry everything you find.")), EKeys::F, EKeys::Gamepad_FaceButton_Left);
	TestTrue("SetTip restores TipBorder visibility", Screen->IsTipStripVisible());
	if (UTextBlock* TipTextWidget = Screen->GetTipTextWidget())
	{
		TestEqualSensitive("TipText updated", TipTextWidget->GetText().ToString(),
			FString(TEXT("Pick up items. You can carry everything you find.")));
	}

	return true;
}

// ---------------------------------------------------------------------------
// 7. Mordecai.UI.LoadingScreen.CookedFoundationAssetsAndTheme (US-112, AC-112.4)
// Verifies Tin Tally theme tokens (not legacy linear literals), cooked typography,
// cooked T_UI_TallyAtlas on TallyThrobber, throbber loop progression, and theme switch.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_CookedFoundationAssetsAndTheme,
	"Mordecai.UI.LoadingScreen.CookedFoundationAssetsAndTheme",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_CookedFoundationAssetsAndTheme::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiLoadingScreenWidget* Screen = Cast<UMordecaiLoadingScreenWidget>(Env.CreateLikeTheManager());
	if (!TestNotNull("created UMordecaiLoadingScreenWidget", Screen))
	{
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	const FMordecaiUIThemeColors HighContrast = FMordecaiUIThemeColors::MakeHighContrast();

	if (UBorder* Bg = Screen->GetBackgroundWidget())
	{
		TestTrue("Diorama background uses theme Plate token (not legacy 0.010 linear)",
			Bg->GetBrushColor().Equals(Diorama.Plate, 0.005f));
		TestEqual("Background remains 100% opaque", Bg->GetBrushColor().A, 1.f);
	}
	else
	{
		AddError(TEXT("Background binding is null"));
	}

	// TitleText uses cooked Tin Tally typography font (not Roboto)
	if (UTextBlock* TitleWidget = Screen->GetTitleTextWidget())
	{
		const UObject* FontObj = TitleWidget->GetFont().FontObject;
		const FString FontPath = FontObj ? FontObj->GetPathName() : FString();
		TestTrue("TitleText font comes from /MordecaiCore/UI/TinTally/",
			FontPath.Contains(TEXT("/MordecaiCore/UI/TinTally/")));
	}

	// TallyThrobber uses LoadingThrobber usage + cooked T_UI_TallyAtlas + advances through frames 1..5..0
	if (UMordecaiTallyWidget* Throbber = Screen->GetTallyThrobberWidget())
	{
		TestEqual("Throbber usage is LoadingThrobber", Throbber->GetUsage(), EMordecaiTallyUsage::LoadingThrobber);
		TestEqual("Throbber max is 5 (single bundle)", Throbber->GetMax(), 5);
		const TArray<FSlateBrush>& Frames = Throbber->GetBundleFrames();
		const TArray<FSlateBrush>& GhostFrames = Throbber->GetGhostBundleFrames();
		const UObject* AtlasObj = Frames.Num() > 1 ? Frames[1].GetResourceObject() : nullptr;
		const FString AtlasPath = AtlasObj ? AtlasObj->GetPathName() : FString();
		TestTrue("TallyThrobber uses cooked T_UI_TallyAtlas",
			AtlasPath.Contains(TEXT("/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas")));
		// V7: LitFrames[0] is blank (NoDrawType), and GhostFrames use atlas frame 0 (dotted capacity ghost, UV [0, 1/6])
		if (TestEqual("LitFrames has 6 slices", Frames.Num(), 6))
		{
			TestEqual("LitFrames[0] is NoDrawType so blank frame shows dotted ghost only",
				Frames[0].DrawAs, ESlateBrushDrawType::NoDrawType);
		}
		if (TestEqual("GhostFrames has 6 slices", GhostFrames.Num(), 6))
		{
			const FBox2f GhostUV = GhostFrames[5].GetUVRegion();
			TestTrue("GhostFrames uses dotted frame 0 (UV.Min.X == 0, UV.Max.X == 1/6)",
				FMath::IsNearlyEqual(GhostUV.Min.X, 0.f, 0.001f)
				&& FMath::IsNearlyEqual(GhostUV.Max.X, 1.f / 6.f, 0.001f));
		}

		const int32 Frame0 = Screen->GetThrobberFrameIndex();
		Screen->AdvanceThrobber(0.165f);
		const int32 Frame1 = Screen->GetThrobberFrameIndex();
		TestNotEqual("Throbber advances after 165 ms", Frame1, Frame0);
		Screen->AdvanceThrobber(0.65f);
		TestEqual("Throbber reaches slash frame 5", Screen->GetThrobberFrameIndex(), 5);
		Screen->AdvanceThrobber(0.30f);
		TestEqual("Throbber reaches blank frame 0 after slash hold", Screen->GetThrobberFrameIndex(), 0);
		Screen->AdvanceThrobber(0.16f);
		TestEqual("Throbber loops cleanly back to frame 1", Screen->GetThrobberFrameIndex(), 1);
	}
	else
	{
		AddError(TEXT("TallyThrobber binding is null"));
	}

	// High Contrast theme updates Background to black (#000000) and TitleText to white (#FFFFFF)
	Screen->ApplyExplicitTheme(EMordecaiUITheme::HighContrast, HighContrast);
	if (UBorder* Bg = Screen->GetBackgroundWidget())
	{
		TestTrue("HighContrast background uses HC Plate", Bg->GetBrushColor().Equals(HighContrast.Plate, 0.005f));
		TestEqual("HighContrast background remains 100% opaque", Bg->GetBrushColor().A, 1.f);
	}

	return true;
}

// ---------------------------------------------------------------------------
// 8. Mordecai.UI.LoadingScreen.RandomTipsAndGamepadExclusion (US-112, D5)
// Verifies random tip selection per load from LoadingTipsTable / defaults,
// never repeating the previous tip across consecutive loads, and ensuring the
// "Press I again" Inventory tip binds keyboard I only and is excluded on gamepad.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_RandomTipsAndGamepadExclusion,
	"Mordecai.UI.LoadingScreen.RandomTipsAndGamepadExclusion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_RandomTipsAndGamepadExclusion::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}

	// 1. Default curated "Press I again" tip must bind keyboard I only (no gamepad glyph)
	bool bFoundInventoryTip = false;
	for (const FMordecaiLoadingTipRow& Row : UMordecaiLoadingScreenWidget::GetDefaultLoadingTips())
	{
		if (Row.TipText.ToString().Contains(TEXT("Press I again")))
		{
			bFoundInventoryTip = true;
			TestEqual("Inventory tip KBMKey is I", Row.KBMKey, EKeys::I);
			TestFalse("Inventory tip has NO GamepadKey (excluded on gamepad)", Row.GamepadKey.IsValid());
		}
	}
	TestTrue("Default tips include the Inventory 'Press I again' tip", bFoundInventoryTip);

	// 2. Consecutive default loads (separate widget instances) pick randomly and never repeat the previous tip
	UMordecaiLoadingScreenWidget::ResetLastTipForTest();
	TSet<FString> ObservedDefaultTips;
	FString PrevTip;
	for (int32 LoadIdx = 0; LoadIdx < 16; ++LoadIdx)
	{
		UMordecaiLoadingScreenWidget* Instance = Cast<UMordecaiLoadingScreenWidget>(Env.CreateLikeTheManager());
		if (!TestNotNull("created loading screen instance", Instance))
		{
			return true;
		}
		const FString CurTip = Instance->GetTipTextWidget() ? Instance->GetTipTextWidget()->GetText().ToString() : FString();
		TestFalse("each load selects a non-empty tip", CurTip.IsEmpty());
		if (!PrevTip.IsEmpty())
		{
			TestNotEqual(*FString::Printf(TEXT("load %d never repeats previous load's tip"), LoadIdx), CurTip, PrevTip);
		}
		ObservedDefaultTips.Add(CurTip);
		PrevTip = CurTip;
	}
	TestTrue("multiple distinct tips observed across loads", ObservedDefaultTips.Num() >= 2);

	// 3. LoadingTipsTable override: random non-repeating selection + Gamepad excludes KBM-only "Press I again"
	UDataTable* TipsTable = NewObject<UDataTable>(Env.WorldWrapper.GetTestWorld());
	TipsTable->RowStruct = FMordecaiLoadingTipRow::StaticStruct();

	FMordecaiLoadingTipRow RowA;
	RowA.KBMKey = EKeys::I;
	RowA.GamepadKey = FKey();
	RowA.TipText = FText::FromString(TEXT("Open your Inventory. Press I again to close it."));
	TipsTable->AddRow(TEXT("Inventory"), RowA);

	FMordecaiLoadingTipRow RowB;
	RowB.KBMKey = EKeys::F;
	RowB.GamepadKey = EKeys::Gamepad_FaceButton_Left;
	RowB.TipText = FText::FromString(TEXT("Table Tip Pickup"));
	TipsTable->AddRow(TEXT("Pickup"), RowB);

	FMordecaiLoadingTipRow RowC;
	RowC.TipText = FText::FromString(TEXT("Table Tip Heavy Attack"));
	TipsTable->AddRow(TEXT("Heavy"), RowC);

	UMordecaiLoadingScreenWidget::ResetLastTipForTest();
	UMordecaiLoadingScreenWidget* TableScreen = Cast<UMordecaiLoadingScreenWidget>(Env.CreateLikeTheManager());
	TableScreen->SetLoadingTipsTable(TipsTable);

	TSet<FString> ObservedTableTips;
	FString PrevTableTip;
	for (int32 i = 0; i < 16; ++i)
	{
		TableScreen->SelectNextRandomTipForDevice(EMordecaiKeycapDeviceFamily::KeyboardMouse);
		const FString Cur = TableScreen->GetTipTextWidget()->GetText().ToString();
		if (!PrevTableTip.IsEmpty())
		{
			TestNotEqual("table random selection never repeats back-to-back", Cur, PrevTableTip);
		}
		ObservedTableTips.Add(Cur);
		PrevTableTip = Cur;
	}
	TestTrue("LoadingTipsTable supplied tips (observed >= 2)", ObservedTableTips.Num() >= 2);
	TestTrue("LoadingTipsTable used custom table rows",
		ObservedTableTips.Contains(TEXT("Table Tip Pickup")) || ObservedTableTips.Contains(TEXT("Table Tip Heavy Attack")));

	// In Gamepad mode, the KBM-only "Press I again" tip is excluded every time
	UMordecaiLoadingScreenWidget::ResetLastTipForTest();
	for (int32 i = 0; i < 20; ++i)
	{
		TableScreen->SelectNextRandomTipForDevice(EMordecaiKeycapDeviceFamily::Xbox);
		const FString Cur = TableScreen->GetTipTextWidget()->GetText().ToString();
		TestFalse("Gamepad mode excludes KBM-only 'Press I again' tip", Cur.Contains(TEXT("Press I again")));
	}

	return true;
}

// ---------------------------------------------------------------------------
// 9. Mordecai.UI.LoadingScreen.ManagerCreatedGamepadExcludesInventoryTip (US-112, F2)
// Proves D5 on the real ULoadingScreenManager creation path (CreateWidgetInstance on
// GameInstance with no owning player / null PlayerController) when CommonInput on
// GameInstance->GetFirstGamePlayer() is set to Gamepad.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_ManagerCreatedGamepadExcludesInventoryTip,
	"Mordecai.UI.LoadingScreen.ManagerCreatedGamepadExcludesInventoryTip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_ManagerCreatedGamepadExcludesInventoryTip::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}

	// Attach a LocalPlayer to the GameInstance WITHOUT a PlayerController so
	// CreateWidgetInstance(*GameInstance, ...) leaves GetOwningLocalPlayer() == nullptr,
	// matching ULoadingScreenManager::ShowLoadingScreen during map travel / boot.
	ULocalPlayer* LP = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
	Env.GameInstance->AddLocalPlayer(LP, FPlatformMisc::GetPlatformUserForUserIndex(0));
	if (!TestEqual("GameInstance exposes FirstGamePlayer", Env.GameInstance->GetFirstGamePlayer(), LP))
	{
		return true;
	}

	UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LP);
	if (!TestNotNull("CommonInputSubsystem exists on FirstGamePlayer", CommonInput))
	{
		return true;
	}
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	TestEqual("CommonInput active input type is Gamepad", CommonInput->GetCurrentInputType(), ECommonInputType::Gamepad);

	UMordecaiLoadingScreenWidget::ResetLastTipForTest();
	for (int32 LoadIdx = 0; LoadIdx < 20; ++LoadIdx)
	{
		UMordecaiLoadingScreenWidget* Instance = Cast<UMordecaiLoadingScreenWidget>(Env.CreateLikeTheManager());
		if (!TestNotNull("manager-created loading screen instance", Instance))
		{
			return true;
		}
		TestNull("manager creation path has no owning player", Instance->GetOwningLocalPlayer());
		const FString CurTip = Instance->GetTipTextWidget() ? Instance->GetTipTextWidget()->GetText().ToString() : FString();
		TestFalse(*FString::Printf(TEXT("manager-created load %d excludes 'Press I again' on Gamepad"), LoadIdx),
			CurTip.Contains(TEXT("Press I again")));
	}

	Env.GameInstance->RemoveLocalPlayer(LP);
	return true;
}

// ---------------------------------------------------------------------------
// 10. Mordecai.UI.LoadingScreen.UnpausedNativeTickAdvancesThrobber (US-112, F4)
// Proves unpaused NativeTick (driven through Slate SWidget::Tick) advances the
// throbber frame, and pausing for preview freezes it.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_LoadingScreen_UnpausedNativeTickAdvancesThrobber,
	"Mordecai.UI.LoadingScreen.UnpausedNativeTickAdvancesThrobber",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_LoadingScreen_UnpausedNativeTickAdvancesThrobber::RunTest(const FString& Parameters)
{
	using namespace MordecaiLoadingScreenTest;

	FLoadingScreenTestEnv Env;
	if (!TestTrue("test world with a game instance", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiLoadingScreenWidget* Screen = Cast<UMordecaiLoadingScreenWidget>(Env.CreateLikeTheManager());
	if (!TestNotNull("created loading screen", Screen))
	{
		return true;
	}

	TSharedRef<SWidget> SlateWidget = Screen->TakeWidget();
	const int32 InitialFrame = Screen->GetThrobberFrameIndex();
	TestEqual("initial throbber frame is 1", InitialFrame, 1);

	// Unpaused NativeTick must advance the throbber after a 200ms step (> 160ms stroke step)
	SlateWidget->Tick(FGeometry(), 0.0, 0.20f);
	const int32 AfterFirstTick = Screen->GetThrobberFrameIndex();
	TestEqual("unpaused NativeTick advances throbber from frame 1 to frame 2", AfterFirstTick, 2);

	// Another 200ms advances to frame 3
	SlateWidget->Tick(FGeometry(), 0.20, 0.20f);
	TestEqual("second unpaused NativeTick advances throbber to frame 3", Screen->GetThrobberFrameIndex(), 3);

	// Pausing for preview freezes NativeTick advancement
	Screen->SetThrobberPausedForPreview(true);
	SlateWidget->Tick(FGeometry(), 0.40, 0.20f);
	TestEqual("paused NativeTick holds throbber at frame 3", Screen->GetThrobberFrameIndex(), 3);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
