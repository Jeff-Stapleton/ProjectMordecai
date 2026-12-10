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
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/GameInstance.h"
#include "Mordecai/UI/MordecaiLoadingScreenWidget.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTallyWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Tests/AutomationCommon.h"

namespace MordecaiLoadingScreenTest
{
	/** The widget's non-empty TextBlock texts in tree order, as one string: "Project Mordecai | Loading...". */
	FString DrawnTexts(const UUserWidget* Widget)
	{
		TArray<FString> Texts;
		if (Widget && Widget->WidgetTree)
		{
			Widget->WidgetTree->ForEachWidget([&Texts](UWidget* Child)
			{
				if (const UTextBlock* Text = Cast<UTextBlock>(Child))
				{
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
	if (Screen->WidgetTree)
	{
		UTextBlock* Title = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("TitleText"));
		UTextBlock* Status = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("StatusText"));
		UTextBlock* TipLabel = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("TipLabelText"));
		TestNotNull("TitleText", Title);
		TestNotNull("StatusText", Status);
		TestNotNull("TipLabelText", TipLabel);
		if (Title)
		{
			TestEqualSensitive("TitleText shows Project Mordecai", Title->GetText().ToString(), FString(TEXT("Project Mordecai")));
		}
		if (Status)
		{
			TestEqualSensitive("StatusText shows Loading...", Status->GetText().ToString(), FString(TEXT("Loading...")));
		}
		if (TipLabel)
		{
			TestEqualSensitive("TipLabelText shows Tip", TipLabel->GetText().ToString(), FString(TEXT("Tip")));
		}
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

	TestFalse("a second Initialize reports nothing new to initialize", Screen->Initialize());
	TestEqualSensitive("the tree was not built again", Title->GetText().ToString(), FString(TEXT("built once")));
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
	TArray<UWidget*> Widgets;
	Screen->WidgetTree->GetAllWidgets(Widgets);
	TestTrue("the screen has content", Widgets.Num() > 0);
	for (const UWidget* Widget : Widgets)
	{
		const FString Name = Widget->GetName();
		const FString ClassName = Widget->GetClass()->GetName();
		TestFalse(*FString::Printf(TEXT("%s class (%s) is not Lyra"), *Name, *ClassName),
			ClassName.Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
		if (Widget->IsA<UUserWidget>())
		{
			TestTrue(*FString::Printf(TEXT("nested user widget %s (%s) is a Mordecai Tin Tally widget"), *Name, *ClassName),
				Widget->IsA<UMordecaiTallyWidget>() || Widget->IsA<UMordecaiKeycapWidget>());
		}
		if (const UImage* Img = Cast<UImage>(Widget))
		{
			if (const UObject* Resource = Img->GetBrush().GetResourceObject())
			{
				const FString ResPath = Resource->GetPathName();
				TestFalse(*FString::Printf(TEXT("image %s resource (%s) is not Lyra"), *Name, *ResPath),
					ResPath.Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
			}
		}
		if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
		{
			TestFalse(*FString::Printf(TEXT("%s does not name Lyra"), *Name),
				Text->GetText().ToString().Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
		}
	}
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
		const UObject* AtlasObj = Frames.Num() > 1 ? Frames[1].GetResourceObject() : nullptr;
		const FString AtlasPath = AtlasObj ? AtlasObj->GetPathName() : FString();
		TestTrue("TallyThrobber uses cooked T_UI_TallyAtlas",
			AtlasPath.Contains(TEXT("/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas")));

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

#endif // WITH_DEV_AUTOMATION_TESTS
