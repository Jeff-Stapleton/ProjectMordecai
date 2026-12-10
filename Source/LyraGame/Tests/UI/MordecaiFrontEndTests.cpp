// Project Mordecai — Tin Tally Front-End Screen Tests (US-112)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameModes/LyraUserFacingExperienceDefinition.h"
#include "GameplayTagContainer.h"
#include "Mordecai/UI/MordecaiConfirmationDialog.h"
#include "Mordecai/UI/MordecaiDialogButton.h"
#include "Mordecai/UI/MordecaiExpeditionCard.h"
#include "Mordecai/UI/MordecaiExpeditionSelectScreen.h"
#include "Mordecai/UI/MordecaiLoadingScreenWidget.h"
#include "Mordecai/UI/MordecaiMenuTagButton.h"
#include "Mordecai/UI/MordecaiTitleScreenWidget.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "NativeGameplayTags.h"
#include "Tests/AutomationCommon.h"
#include "Tests/Recovery/MordecaiRecoveryTestLayout.h"

namespace MordecaiFrontEndTest
{
	struct FFrontEndTestEnv
	{
		FTestWorldWrapper WorldWrapper;
		UGameInstance* GameInstance = nullptr;
		APlayerController* PC = nullptr;
		ULocalPlayer* LocalPlayer = nullptr;
		UMordecaiRecoveryTestLayout* PrimaryLayout = nullptr;
		UCommonActivatableWidgetContainerBase* MenuStack = nullptr;
		UCommonActivatableWidgetContainerBase* ModalStack = nullptr;

		~FFrontEndTestEnv()
		{
			if (PC)
			{
				PC->Player = nullptr;
			}
			if (LocalPlayer)
			{
				LocalPlayer->PlayerController = nullptr;
			}
		}

		bool Setup(FAutomationTestBase& Test)
		{
			if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
			{
				WorldWrapper.ForwardErrorMessages(&Test);
				return false;
			}
			UWorld* World = WorldWrapper.GetTestWorld();
			GameInstance = World ? World->GetGameInstance() : nullptr;
			if (!GameInstance || !World)
			{
				return false;
			}

			World->InitializeActorsForPlay(FURL());

			PC = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			if (!PC)
			{
				return false;
			}
			LocalPlayer = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
			PC->Player = LocalPlayer;
			LocalPlayer->PlayerController = PC;
			if (!FLocalPlayerContext(LocalPlayer, World).IsValid())
			{
				return false;
			}

			PrimaryLayout = NewObject<UMordecaiRecoveryTestLayout>(World);
			PrimaryLayout->SetPlayerContext(FLocalPlayerContext(LocalPlayer, World));
			PrimaryLayout->Initialize();
			if (!PrimaryLayout)
			{
				return false;
			}
			MenuStack = PrimaryLayout->AddTestLayer(FGameplayTag::RequestGameplayTag(TEXT("UI.Layer.Menu")));
			ModalStack = PrimaryLayout->AddTestLayer(FGameplayTag::RequestGameplayTag(TEXT("UI.Layer.Modal")));
			return MenuStack != nullptr && ModalStack != nullptr;
		}

		UMordecaiTitleScreenWidget* CreateTitleScreen() const
		{
			UMordecaiTitleScreenWidget* Screen = NewObject<UMordecaiTitleScreenWidget>(WorldWrapper.GetTestWorld());
			Screen->SetPlayerContext(FLocalPlayerContext(LocalPlayer, WorldWrapper.GetTestWorld()));
			Screen->Initialize();
			if (Screen && PrimaryLayout)
			{
				Screen->SetTestPrimaryLayout(PrimaryLayout);
				Screen->SetSuppressProcessQuit(true);
			}
			return Screen;
		}

		UMordecaiExpeditionSelectScreen* CreateExpeditionSelect() const
		{
			UMordecaiExpeditionSelectScreen* Screen = NewObject<UMordecaiExpeditionSelectScreen>(WorldWrapper.GetTestWorld());
			Screen->SetPlayerContext(FLocalPlayerContext(LocalPlayer, WorldWrapper.GetTestWorld()));
			Screen->Initialize();
			if (Screen)
			{
				Screen->SetSuppressDefaultSessionStart(true);
			}
			return Screen;
		}
	};

	static void CollectAllTextsRecursive(const UUserWidget* Widget, TArray<FString>& OutTexts)
	{
		if (!Widget || !Widget->WidgetTree)
		{
			return;
		}
		Widget->WidgetTree->ForEachWidget([&OutTexts](UWidget* Child)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Child))
			{
				const FString Str = Text->GetText().ToString();
				if (!Str.IsEmpty())
				{
					OutTexts.Add(Str);
				}
			}
			else if (const UUserWidget* Nested = Cast<UUserWidget>(Child))
			{
				CollectAllTextsRecursive(Nested, OutTexts);
			}
		});
	}

	static FMordecaiExpeditionDescriptor MakeTestDescriptor(
		const FString& AssetPath,
		const FString& Title,
		const FString& SubTitle,
		const FString& Description,
		bool bDefault = false,
		bool bShowInFrontEnd = true,
		bool bDevOnly = false)
	{
		FMordecaiExpeditionDescriptor Desc;
		Desc.AssetPath = AssetPath;
		Desc.MapID = FPrimaryAssetId(FPrimaryAssetType(TEXT("Map")), FName(*FString::Printf(TEXT("TestMap_%s"), *Title)));
		Desc.ExperienceID = FPrimaryAssetId(FPrimaryAssetType(TEXT("LyraExperienceDefinition")), FName(*FString::Printf(TEXT("TestExp_%s"), *Title)));
		Desc.TileTitle = FText::FromString(Title);
		Desc.TileSubTitle = FText::FromString(SubTitle);
		Desc.TileDescription = FText::FromString(Description);
		Desc.bIsDefaultExperience = bDefault;
		Desc.bShowInFrontEnd = bShowInFrontEnd;
		Desc.bIsDevOnly = bDevOnly;
		return Desc;
	}
}

// ---------------------------------------------------------------------------
// 1. Mordecai.UI.FrontEnd.TitleFallbackTreeAndCopy (AC-112.1, AC-112.6)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_FrontEnd_TitleFallbackTreeAndCopy,
	"Mordecai.UI.FrontEnd.TitleFallbackTreeAndCopy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_FrontEnd_TitleFallbackTreeAndCopy::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;

	FFrontEndTestEnv Env;
	if (!TestTrue("test world created", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiTitleScreenWidget* Title = Env.CreateTitleScreen();
	if (!TestNotNull("title screen constructed natively", Title))
	{
		return true;
	}

	// Required copy static helpers
	TestEqualSensitive("title copy is Project Mordecai", UMordecaiTitleScreenWidget::GetTitleCopy().ToString(), FString(TEXT("Project Mordecai")));
	TestEqualSensitive("tagline copy matches card", UMordecaiTitleScreenWidget::GetTaglineCopy().ToString(), FString(TEXT("Everything counts. Nothing lasts.")));
	TestEqualSensitive("Play copy", UMordecaiTitleScreenWidget::GetPlayCopy().ToString(), FString(TEXT("Play")));
	TestEqualSensitive("Options copy", UMordecaiTitleScreenWidget::GetOptionsCopy().ToString(), FString(TEXT("Options")));
	TestEqualSensitive("Credits copy", UMordecaiTitleScreenWidget::GetCreditsCopy().ToString(), FString(TEXT("Credits")));
	TestEqualSensitive("Quit copy", UMordecaiTitleScreenWidget::GetQuitCopy().ToString(), FString(TEXT("Quit")));

	// Required BindWidgetOptional fallbacks (AC-112.1, AC-112.6)
	TestNotNull("TitleText fallback exists", Title->GetTitleTextWidget());
	TestNotNull("TaglineText fallback exists", Title->GetTaglineTextWidget());
	TestNotNull("SealImage fallback exists", Title->GetSealImageWidget());
	TestNotNull("TitleRule fallback exists", Title->GetTitleRuleWidget());
	TestNotNull("RailImage fallback exists", Title->GetRailImageWidget());
	TestNotNull("CordImage fallback exists", Title->GetCordImageWidget());
	TestNotNull("CordKnotImage fallback exists", Title->GetCordKnotImageWidget());
	TestNotNull("ActionBar fallback exists", Title->GetActionBarWidget());
	TestNotNull("VersionText fallback exists", Title->GetVersionTextWidget());

	if (UCommonTextBlock* TitleWidget = Title->GetTitleTextWidget())
	{
		TestEqualSensitive("TitleText string is Project Mordecai", TitleWidget->GetText().ToString(), FString(TEXT("Project Mordecai")));
		TestEqual("TitleText uses ToUpper transform for PROJECT MORDECAI", TitleWidget->GetTextTransformPolicy(), ETextTransformPolicy::ToUpper);
	}
	if (UCommonTextBlock* TaglineWidget = Title->GetTaglineTextWidget())
	{
		TestEqualSensitive("TaglineText string matches card", TaglineWidget->GetText().ToString(), FString(TEXT("Everything counts. Nothing lasts.")));
	}

	// Version stamp hidden by default in all builds (PM call 2026-12-10)
	TestFalse("version stamp hidden by default", Title->IsVersionStampVisible());

	// Four menu tag buttons with exact labels, ConfirmKey before LabelText, Options & Credits disabled + non-focusable
	UMordecaiMenuTagButton* PlayBtn = Title->GetPlayButton();
	UMordecaiMenuTagButton* OptionsBtn = Title->GetOptionsButton();
	UMordecaiMenuTagButton* CreditsBtn = Title->GetCreditsButton();
	UMordecaiMenuTagButton* QuitBtn = Title->GetQuitButton();

	TestNotNull("PlayButton exists", PlayBtn);
	TestNotNull("OptionsButton exists", OptionsBtn);
	TestNotNull("CreditsButton exists", CreditsBtn);
	TestNotNull("QuitButton exists", QuitBtn);

	const TArray<UMordecaiMenuTagButton*> Buttons = Title->GetMenuButtons();
	TestEqual("exactly four menu buttons", Buttons.Num(), 4);

	if (PlayBtn && OptionsBtn && CreditsBtn && QuitBtn)
	{
		TestEqualSensitive("PlayButton label", PlayBtn->GetLabelText().ToString(), FString(TEXT("Play")));
		TestEqualSensitive("OptionsButton label", OptionsBtn->GetLabelText().ToString(), FString(TEXT("Options")));
		TestEqualSensitive("CreditsButton label", CreditsBtn->GetLabelText().ToString(), FString(TEXT("Credits")));
		TestEqualSensitive("QuitButton label", QuitBtn->GetLabelText().ToString(), FString(TEXT("Quit")));

		TestTrue("PlayButton enabled", PlayBtn->GetIsEnabled());
		TestTrue("PlayButton focusable", PlayBtn->GetIsFocusable());
		TestFalse("PlayButton available", PlayBtn->IsUnavailable());

		TestFalse("OptionsButton disabled until US-113", OptionsBtn->GetIsEnabled());
		TestFalse("OptionsButton non-focusable until US-113", OptionsBtn->GetIsFocusable());
		TestTrue("OptionsButton marked unavailable", OptionsBtn->IsUnavailable());

		TestFalse("CreditsButton disabled until later story", CreditsBtn->GetIsEnabled());
		TestFalse("CreditsButton non-focusable until later story", CreditsBtn->GetIsFocusable());
		TestTrue("CreditsButton marked unavailable", CreditsBtn->IsUnavailable());

		TestTrue("QuitButton enabled", QuitBtn->GetIsEnabled());
		TestTrue("QuitButton focusable", QuitBtn->GetIsFocusable());
		TestFalse("QuitButton available", QuitBtn->IsUnavailable());

		for (UMordecaiMenuTagButton* Btn : Buttons)
		{
			TestNotNull("button has LabelText", Btn->GetLabelWidget());
			TestNotNull("button has ConfirmKey", Btn->GetConfirmKeyWidget());
			TestNotNull("button has ThreadImage", Btn->GetThreadWidget());
			TestTrue("ConfirmKey placed before LabelText", Btn->IsConfirmKeyBeforeLabel());
		}
	}

	// Hint bar text check
	TArray<FString> AllTexts;
	CollectAllTextsRecursive(Title, AllTexts);
	TestTrue("hint bar contains Move", AllTexts.Contains(TEXT("Move")));
	TestTrue("hint bar contains Select", AllTexts.Contains(TEXT("Select")));

	return true;
}

// ---------------------------------------------------------------------------
// 2. Mordecai.UI.FrontEnd.TitleActionsAndSafeQuit (AC-112.1, AC-112.3, AC-112.5)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_FrontEnd_TitleActionsAndSafeQuit,
	"Mordecai.UI.FrontEnd.TitleActionsAndSafeQuit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_FrontEnd_TitleActionsAndSafeQuit::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;

	FFrontEndTestEnv Env;
	if (!TestTrue("test world created", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiTitleScreenWidget* Title = Env.CreateTitleScreen();
	if (!TestNotNull("title screen constructed", Title))
	{
		return true;
	}

	// Default focus lands on PlayButton
	TestEqual("desired focus target is PlayButton",
		Title->GetDesiredFocusTarget(), static_cast<UWidget*>(Title->GetPlayButton()));

	// Vertical navigation skips disabled Options & Credits to reach QuitButton, and does not wrap
	UMordecaiMenuTagButton* NextDown = Title->MoveFocusVertical(+1);
	TestEqual("Down from Play skips Options/Credits and lands on Quit", NextDown, Title->GetQuitButton());
	UMordecaiMenuTagButton* NoWrapDown = Title->MoveFocusVertical(+1);
	TestEqual("Down from Quit does not wrap", NoWrapDown, Title->GetQuitButton());
	UMordecaiMenuTagButton* BackUp = Title->MoveFocusVertical(-1);
	TestEqual("Up from Quit returns to Play", BackUp, Title->GetPlayButton());
	UMordecaiMenuTagButton* NoWrapUp = Title->MoveFocusVertical(-1);
	TestEqual("Up from Play does not wrap", NoWrapUp, Title->GetPlayButton());

	// Play opens UMordecaiExpeditionSelectScreen
	UMordecaiExpeditionSelectScreen* OpenedExpedition = nullptr;
	Title->OnExpeditionScreenOpenedNative.AddLambda([&OpenedExpedition](UMordecaiExpeditionSelectScreen* Screen)
	{
		OpenedExpedition = Screen;
	});
	Title->HandlePlayClicked();
	TestNotNull("Play opened UMordecaiExpeditionSelectScreen", OpenedExpedition);
	TestEqual("ActiveExpeditionScreen matches opened screen", Title->GetActiveExpeditionScreen(), OpenedExpedition);

	// Back on ExpeditionSelect returns to Title
	if (OpenedExpedition)
	{
		OpenedExpedition->TriggerBackToTitle();
		TestNull("Back on ExpeditionSelect clears active expedition screen", Title->GetActiveExpeditionScreen());
	}

	// Quit opens US-109's UMordecaiConfirmationDialog with safe default (No/Cancel focused, Yes left, No right)
	UMordecaiConfirmationDialog* QuitDialog = nullptr;
	Title->OnQuitDialogOpenedNative.AddLambda([&QuitDialog](UMordecaiConfirmationDialog* Dialog)
	{
		QuitDialog = Dialog;
	});
	Title->HandleQuitRequested();
	if (TestNotNull("Quit opened UMordecaiConfirmationDialog", QuitDialog))
	{
		const TArray<UMordecaiDialogButton*> DialogButtons = QuitDialog->GetOrderedButtons();
		TestEqual("Quit dialog has 2 buttons (Yes / No)", DialogButtons.Num(), 2);
		UMordecaiDialogButton* SafeBtn = QuitDialog->GetSafeDefaultButton();
		if (TestNotNull("Quit dialog has safe default button", SafeBtn) && DialogButtons.Num() == 2)
		{
			TestEqual("safe default is right button", SafeBtn, DialogButtons[1]);
			TestTrue("safe default button is primary style", SafeBtn->IsPrimaryStyle());
			TestEqual("desired focus target of dialog is safe default",
				QuitDialog->GetDesiredFocusTarget(), static_cast<UWidget*>(SafeBtn));
		}

		// Cancel/safe-default does NOT quit
		QuitDialog->TriggerSafeCancel();
		TestFalse("cancelling quit dialog does not quit", Title->WasQuitExecuted());
	}

	// Back on Title ALSO opens UMordecaiConfirmationDialog with safe default
	QuitDialog = nullptr;
	Title->TriggerBackAction();
	TestNotNull("Back on Title opens UMordecaiConfirmationDialog", QuitDialog);
	TestEqual("Quit dialog opened twice (Quit + Back)", Title->GetQuitDialogOpenCount(), 2);
	if (QuitDialog)
	{
		// Confirm triggers the quit path (suppressed from exiting the test process)
		const TArray<UMordecaiDialogButton*> DialogButtons = QuitDialog->GetOrderedButtons();
		if (TestEqual("dialog has risky left button", DialogButtons.Num(), 2))
		{
			DialogButtons[0]->OnClicked().Broadcast();
			TestTrue("confirming quit dialog invokes quit path", Title->WasQuitExecuted());
		}
	}

	return true;
}

// ---------------------------------------------------------------------------
// 3. Mordecai.UI.FrontEnd.NoLyraReachablePresentation (AC-112.3)
// Walks every action binding, button, text, and nested widget across Title,
// ExpeditionSelect, and LoadingScreen to prove zero routes to Host, Join,
// Quickplay, Replay, Add Player, or Lyra sample surfaces.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_FrontEnd_NoLyraReachablePresentation,
	"Mordecai.UI.FrontEnd.NoLyraReachablePresentation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_FrontEnd_NoLyraReachablePresentation::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;

	FFrontEndTestEnv Env;
	if (!TestTrue("test world created", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiTitleScreenWidget* Title = Env.CreateTitleScreen();
	UMordecaiExpeditionSelectScreen* Expedition = Env.CreateExpeditionSelect();
	UMordecaiLoadingScreenWidget* Loading = Cast<UMordecaiLoadingScreenWidget>(UUserWidget::CreateWidgetInstance(
		*Env.GameInstance, UMordecaiLoadingScreenWidget::StaticClass(), NAME_None));

	if (!TestNotNull("title created", Title)
		|| !TestNotNull("expedition created", Expedition)
		|| !TestNotNull("loading created", Loading))
	{
		return true;
	}

	// Populate ExpeditionSelect with a test Mordecai playlist descriptor
	Expedition->SetExpeditions({
		MakeTestDescriptor(
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_TestArena"),
			TEXT("Mordecai Arena"),
			TEXT("Dev test arena"),
			TEXT("Project Mordecai diorama arena"),
			true, true, false)
	});

	const TArray<FMordecaiFrontEndActionBinding> TitleBindings = Title->GetRegisteredActionBindings();
	const TArray<FMordecaiFrontEndActionBinding> ExpBindings = Expedition->GetRegisteredActionBindings();

	// Non-empty assertions guarantee this test is genuinely RED before implementation
	TestTrue("Title registers explicit action bindings (>= 4)", TitleBindings.Num() >= 4);
	TestTrue("ExpeditionSelect registers explicit action bindings (>= 2)", ExpBindings.Num() >= 2);

	const TArray<FString> ForbiddenTokens = {
		TEXT("Host"),
		TEXT("Join"),
		TEXT("Quickplay"),
		TEXT("Browse"),
		TEXT("Replay"),
		TEXT("Add Player"),
		TEXT("Splitscreen"),
		TEXT("Lyra"),
		TEXT("W_Lyra"),
		TEXT("Player 1:"),
		TEXT("Player 2:"),
		TEXT("UE5-CL-0"),
		TEXT("Elimination"),
		TEXT("Exploder"),
	};

	auto CheckBindings = [&](const TCHAR* ScreenName, const TArray<FMordecaiFrontEndActionBinding>& Bindings)
	{
		for (const FMordecaiFrontEndActionBinding& Binding : Bindings)
		{
			const FString Combined = FString::Printf(TEXT("%s | %s | %s"),
				*Binding.ActionId.ToString(), *Binding.DisplayLabel.ToString(), *Binding.RouteTarget);
			for (const FString& Forbidden : ForbiddenTokens)
			{
				TestFalse(*FString::Printf(TEXT("%s binding '%s' does not route to forbidden '%s'"),
					ScreenName, *Combined, *Forbidden),
					Combined.Contains(Forbidden, ESearchCase::IgnoreCase));
			}
			// Options and Credits must not be enabled or focusable until US-113+
			if (Binding.ActionId == TEXT("Options") || Binding.ActionId == TEXT("Credits"))
			{
				TestFalse(*FString::Printf(TEXT("%s '%s' is disabled"), ScreenName, *Binding.ActionId.ToString()), Binding.bEnabled);
				TestFalse(*FString::Printf(TEXT("%s '%s' is non-focusable"), ScreenName, *Binding.ActionId.ToString()), Binding.bFocusable);
			}
		}
	};

	CheckBindings(TEXT("TitleScreen"), TitleBindings);
	CheckBindings(TEXT("ExpeditionSelect"), ExpBindings);

	// Walk all visible/constructed text across all three screens
	auto CheckTexts = [&](const TCHAR* ScreenName, const UUserWidget* Screen)
	{
		TArray<FString> Texts;
		CollectAllTextsRecursive(Screen, Texts);
		TestTrue(*FString::Printf(TEXT("%s has rendered text"), ScreenName), Texts.Num() > 0);
		for (const FString& Text : Texts)
		{
			for (const FString& Forbidden : ForbiddenTokens)
			{
				TestFalse(*FString::Printf(TEXT("%s text '%s' does not contain forbidden '%s'"),
					ScreenName, *Text, *Forbidden),
					Text.Contains(Forbidden, ESearchCase::IgnoreCase));
			}
		}
	};

	CheckTexts(TEXT("TitleScreen"), Title);
	CheckTexts(TEXT("ExpeditionSelect"), Expedition);
	CheckTexts(TEXT("LoadingScreen"), Loading);

	return true;
}

// ---------------------------------------------------------------------------
// 4. Mordecai.UI.FrontEnd.ExpeditionSelectFallbackAndFiltering (AC-112.2, AC-112.6)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_FrontEnd_ExpeditionSelectFallbackAndFiltering,
	"Mordecai.UI.FrontEnd.ExpeditionSelectFallbackAndFiltering",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_FrontEnd_ExpeditionSelectFallbackAndFiltering::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;

	FFrontEndTestEnv Env;
	if (!TestTrue("test world created", Env.Setup(*this)))
	{
		return true;
	}

	// Copy helpers match card
	TestEqualSensitive("Header copy", UMordecaiExpeditionSelectScreen::GetHeaderCopy().ToString(), FString(TEXT("Choose an Expedition")));
	TestEqualSensitive("Kicker copy", UMordecaiExpeditionSelectScreen::GetKickerCopy().ToString(), FString(TEXT("EXPEDITION")));
	TestEqualSensitive("Start copy", UMordecaiExpeditionSelectScreen::GetStartCopy().ToString(), FString(TEXT("Start")));
	TestEqualSensitive("Move copy", UMordecaiExpeditionSelectScreen::GetMoveCopy().ToString(), FString(TEXT("Move")));
	TestEqualSensitive("Back copy", UMordecaiExpeditionSelectScreen::GetBackCopy().ToString(), FString(TEXT("Back")));

	// Playlist path filter accepts only /MordecaiCore/
	TestTrue("accepts /MordecaiCore/ playlist",
		UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena")));
	TestFalse("rejects /ShooterCore/ playlist",
		UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(TEXT("/ShooterCore/System/Playlists/DA_Elimination")));
	TestFalse("rejects /TopDownArena/ playlist",
		UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(TEXT("/TopDownArena/System/Playlists/DA_Exploder")));
	TestFalse("rejects /Game/ playlist",
		UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(TEXT("/Game/System/Playlists/DA_LyraDefault")));
	TestFalse("rejects empty path",
		UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(FString()));

	// FilterMordecaiPlaylists filters path, bShowInFrontEnd, and bIsDevOnly
	const TArray<FMordecaiExpeditionDescriptor> Candidates = {
		MakeTestDescriptor(TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena"), TEXT("Mordecai Arena"), TEXT("Dev test arena"), TEXT("Desc"), true, true, false),
		MakeTestDescriptor(TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Hidden"), TEXT("Hidden"), TEXT("Sub"), TEXT("Desc"), false, false, false),
		MakeTestDescriptor(TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_MovementTest"), TEXT("MovementTestMap"), TEXT("Dev test map"), TEXT("Floor"), false, true, true),
		MakeTestDescriptor(TEXT("/ShooterCore/System/Playlists/DA_Elimination"), TEXT("Elimination"), TEXT("Lyra"), TEXT("Lyra"), false, true, false),
	};

	const TArray<FMordecaiExpeditionDescriptor> FilteredWithDev =
		UMordecaiExpeditionSelectScreen::FilterMordecaiPlaylists(Candidates, true);
	TestEqual("with dev: keeps 2 Mordecai front-end playlists", FilteredWithDev.Num(), 2);

	const TArray<FMordecaiExpeditionDescriptor> FilteredShipping =
		UMordecaiExpeditionSelectScreen::FilterMordecaiPlaylists(Candidates, false);
	TestEqual("shipping filter: keeps only 1 non-dev Mordecai playlist", FilteredShipping.Num(), 1);
	if (FilteredShipping.Num() == 1)
	{
		TestEqualSensitive("shipping keeps Mordecai Arena", FilteredShipping[0].TileTitle.ToString(), FString(TEXT("Mordecai Arena")));
	}

	// Fallback tree & empty state
	UMordecaiExpeditionSelectScreen* Screen = Env.CreateExpeditionSelect();
	if (!TestNotNull("expedition select constructed natively", Screen))
	{
		return true;
	}

	TestNotNull("HeaderText fallback exists", Screen->GetHeaderTextWidget());
	TestNotNull("CardRow fallback exists", Screen->GetCardRowWidget());
	TestNotNull("DevColumn fallback exists", Screen->GetDevColumnWidget());
	TestNotNull("ActionBar fallback exists", Screen->GetActionBarWidget());
	TestNotNull("LockedSlot fallback exists", Screen->GetLockedSlotWidget());
	TestFalse("LockedSlot is never focusable", Screen->IsLockedSlotFocusable());

	if (UCommonTextBlock* Header = Screen->GetHeaderTextWidget())
	{
		TestEqualSensitive("HeaderText says Choose an Expedition", Header->GetText().ToString(), FString(TEXT("Choose an Expedition")));
	}

	// Empty state shown when 0 playlists exist
	Screen->SetExpeditions({});
	TestTrue("empty state visible when 0 playlists", Screen->IsEmptyStateVisible());
	TestEqual("0 primary cards when empty", Screen->GetExpeditionCards().Num(), 0);

	// Populating valid playlist hides empty state
	Screen->SetExpeditions(Candidates);
	TestFalse("empty state hidden when playlists exist", Screen->IsEmptyStateVisible());
	TestEqual("1 primary card populated", Screen->GetExpeditionCards().Num(), 1);

	// Hint bar & locked slot copy check
	TArray<FString> Texts;
	CollectAllTextsRecursive(Screen, Texts);
	TestTrue("contains Move hint", Texts.Contains(TEXT("Move")));
	TestTrue("contains Start hint", Texts.Contains(TEXT("Start")));
	TestTrue("contains Back hint", Texts.Contains(TEXT("Back")));
	TestTrue("contains Coming Soon locked empty tag", Texts.Contains(TEXT("Coming Soon")));

	return true;
}

// ---------------------------------------------------------------------------
// 5. Mordecai.UI.FrontEnd.ExpeditionCardStartAndBackNavigation (AC-112.2, AC-112.5)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_FrontEnd_ExpeditionCardStartAndBackNavigation,
	"Mordecai.UI.FrontEnd.ExpeditionCardStartAndBackNavigation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_FrontEnd_ExpeditionCardStartAndBackNavigation::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;

	FFrontEndTestEnv Env;
	if (!TestTrue("test world created", Env.Setup(*this)))
	{
		return true;
	}

	UMordecaiExpeditionSelectScreen* Screen = Env.CreateExpeditionSelect();
	if (!TestNotNull("expedition screen created", Screen))
	{
		return true;
	}

	const FMordecaiExpeditionDescriptor FirstDesc = MakeTestDescriptor(
		TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Alpha"),
		TEXT("Alpha Expedition"),
		TEXT("First test route"),
		TEXT("First expedition description."),
		false, true, false);
	const FMordecaiExpeditionDescriptor DefaultDesc = MakeTestDescriptor(
		TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena"),
		TEXT("Mordecai Arena"),
		TEXT("Dev test arena"),
		TEXT("Project Mordecai diorama arena."),
		true, true, false);
	const FMordecaiExpeditionDescriptor DevDesc = MakeTestDescriptor(
		TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_MovementTest"),
		TEXT("MovementTestMap"),
		TEXT("Dev test map"),
		TEXT("An enemy-free floor with steps."),
		false, true, true);

	Screen->SetExpeditions({ FirstDesc, DefaultDesc, DevDesc });

	const TArray<UMordecaiExpeditionCard*> PrimaryCards = Screen->GetExpeditionCards();
	if (!TestEqual("2 primary expedition cards created", PrimaryCards.Num(), 2))
	{
		return true;
	}

	// Default focus lands on bIsDefaultExperience card (index 1)
	TestEqual("desired focus target is default experience card",
		Screen->GetDesiredFocusTarget(), static_cast<UWidget*>(PrimaryCards[1]));

	// Verify all required BindWidgetOptional fallbacks on UMordecaiExpeditionCard
	UMordecaiExpeditionCard* ArenaCard = PrimaryCards[1];
	TestNotNull("TileTitleText exists", ArenaCard->GetTileTitleWidget());
	TestNotNull("TileSubTitleText exists", ArenaCard->GetTileSubTitleWidget());
	TestNotNull("TileDescriptionText exists", ArenaCard->GetTileDescriptionWidget());
	TestNotNull("TileIconImage exists", ArenaCard->GetTileIconWidget());
	TestNotNull("KickerText exists", ArenaCard->GetKickerWidget());
	TestNotNull("StartHint exists", ArenaCard->GetStartHintWidget());
	TestNotNull("StartHintKey exists", ArenaCard->GetStartHintKeyWidget());

	TestEqualSensitive("Card TileTitle", ArenaCard->GetTileTitleText().ToString(), FString(TEXT("Mordecai Arena")));
	TestEqualSensitive("Card TileSubTitle", ArenaCard->GetTileSubTitleText().ToString(), FString(TEXT("Dev test arena")));
	TestEqualSensitive("Card TileDescription", ArenaCard->GetTileDescriptionText().ToString(), FString(TEXT("Project Mordecai diorama arena.")));
	TestEqualSensitive("Card KickerText", ArenaCard->GetKickerText().ToString(), FString(TEXT("EXPEDITION")));

	// Activating the card fires the Start hook + delegate with that exact descriptor
	FMordecaiExpeditionDescriptor CapturedDesc;
	int32 StartBroadcastCount = 0;
	Screen->OnExpeditionStartRequestedNative.AddLambda([&](const FMordecaiExpeditionDescriptor& Desc)
	{
		CapturedDesc = Desc;
		++StartBroadcastCount;
	});

	ArenaCard->ActivateCard();
	TestEqual("Start delegate fired once", StartBroadcastCount, 1);
	TestTrue("Screen recorded started expedition", Screen->HasStartedExpedition());
	TestEqualSensitive("Start descriptor title matches card", CapturedDesc.TileTitle.ToString(), FString(TEXT("Mordecai Arena")));
	TestEqualSensitive("Start descriptor asset path matches card", CapturedDesc.AssetPath, DefaultDesc.AssetPath);

	// Back broadcasts OnBackRequestedNative
	bool bBackFired = false;
	Screen->OnBackRequestedNative.AddLambda([&bBackFired]() { bBackFired = true; });
	Screen->TriggerBackToTitle();
	TestTrue("Back action broadcasts OnBackRequestedNative", bBackFired);

#if !UE_BUILD_SHIPPING
	TestTrue("DevColumn visible in non-Shipping builds when dev cards exist", Screen->IsDevColumnVisible());
	TestEqual("1 dev card created", Screen->GetDevCards().Num(), 1);
#endif

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
