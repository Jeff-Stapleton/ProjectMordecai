// Project Mordecai — Tin Tally Front-End Screen Tests (US-112)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonSessionSubsystem.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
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

	// D6 (card override per Jeff's 2026-12-07 keycap decision): stock CommonInput art only; no custom Mordecai arrow glyph art
	for (const FKey& ArrowKey : { EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right })
	{
		UMordecaiKeycapWidget* ArrowCap = NewObject<UMordecaiKeycapWidget>(Env.WorldWrapper.GetTestWorld());
		ArrowCap->SetPlayerContext(FLocalPlayerContext(Env.LocalPlayer, Env.WorldWrapper.GetTestWorld()));
		ArrowCap->Initialize();
		ArrowCap->SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily::KeyboardMouse);
		ArrowCap->SetKeyBindings(ArrowKey, FKey());
		TestFalse(*FString::Printf(TEXT("KBM %s keycap does NOT use custom Mordecai T_UI_Glyph_arrow_* art (D6)"), *ArrowKey.ToString()),
			ArrowCap->GetGlyphAssetPath().Contains(TEXT("T_UI_Glyph_arrow_")));
		TestFalse(*FString::Printf(TEXT("KBM %s keycap displays non-empty text fallback when stock CommonInput has no arrow glyph (D6)"), *ArrowKey.ToString()),
			ArrowCap->GetDisplayText().IsEmpty());
	}

	// D7: default UMordecaiKeycapWidget label padding stays at origin/main (4, 1, 4, 5) so non-front-end surfaces are unchanged
	{
		UMordecaiKeycapWidget* DefaultCap = NewObject<UMordecaiKeycapWidget>(Env.WorldWrapper.GetTestWorld());
		DefaultCap->SetPlayerContext(FLocalPlayerContext(Env.LocalPlayer, Env.WorldWrapper.GetTestWorld()));
		DefaultCap->Initialize();
		DefaultCap->SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily::KeyboardMouse);
		DefaultCap->SetKeyBindings(EKeys::F, EKeys::Gamepad_FaceButton_Left);
		UTextBlock* CapLabel = DefaultCap->WidgetTree ? DefaultCap->WidgetTree->FindWidget<UTextBlock>(TEXT("KeycapLabel")) : nullptr;
		if (TestNotNull("default keycap has KeycapLabel", CapLabel))
		{
			if (const UOverlaySlot* LabelSlot = Cast<UOverlaySlot>(CapLabel->Slot))
			{
				TestEqual("default keycap normal label padding unchanged from origin/main (D7)",
					LabelSlot->GetPadding(), FMargin(4.f, 1.f, 4.f, 5.f));
			}
		}
	}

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

		// M4: guard against opening a second quit dialog while one is already open
		UMordecaiConfirmationDialog* FirstDialog = QuitDialog;
		Title->HandleQuitRequested();
		Title->TriggerBackAction();
		TestEqual("second Quit/Back while dialog open does not increment open count", Title->GetQuitDialogOpenCount(), 1);
		TestEqual("active quit dialog remains the original instance", Title->GetActiveQuitDialog(), FirstDialog);

		// Cancel/safe-default does NOT quit
		QuitDialog->TriggerSafeCancel();
		TestFalse("cancelling quit dialog does not quit", Title->WasQuitExecuted());
	}

	// Back on Title ALSO opens UMordecaiConfirmationDialog with safe default
	QuitDialog = nullptr;
	Title->TriggerBackAction();
	TestNotNull("Back on Title opens UMordecaiConfirmationDialog", QuitDialog);
	TestEqual("Quit dialog opened twice (Quit + Back after cancel)", Title->GetQuitDialogOpenCount(), 2);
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
// 3. Mordecai.UI.FrontEnd.NoLyraReachablePresentation (AC-112.3, M2)
// Real presentation proof: asserts actual bound OnClicked delegates and actual
// pushed widget CLASSES on UI.Layer.Menu / UI.Layer.Modal for every control,
// verifies Options/Credits have no handler and are non-focusable, verifies
// ExpeditionCard Start builds an offline session request (no lobby/host/join),
// and fails if any control is rebound to a Lyra class.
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

	// 1. Configured target widget classes on Title must be Mordecai classes, never Lyra classes
	UClass* ConfiguredExpClass = Title->GetExpeditionSelectScreenClass().Get();
	UClass* ConfiguredQuitClass = Title->GetQuitDialogClass().Get();
	TestTrue("ExpeditionSelectScreenClass is UMordecaiExpeditionSelectScreen (not Lyra)",
		ConfiguredExpClass && ConfiguredExpClass->IsChildOf(UMordecaiExpeditionSelectScreen::StaticClass())
		&& !ConfiguredExpClass->GetName().Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
	TestTrue("QuitDialogClass is UMordecaiConfirmationDialog (not Lyra)",
		ConfiguredQuitClass && ConfiguredQuitClass->IsChildOf(UMordecaiConfirmationDialog::StaticClass())
		&& !ConfiguredQuitClass->GetName().Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));

	// 2. Inspect actual OnClicked delegates on all 4 Title controls
	UMordecaiMenuTagButton* PlayBtn = Title->GetPlayButton();
	UMordecaiMenuTagButton* OptionsBtn = Title->GetOptionsButton();
	UMordecaiMenuTagButton* CreditsBtn = Title->GetCreditsButton();
	UMordecaiMenuTagButton* QuitBtn = Title->GetQuitButton();
	if (!TestNotNull("PlayButton", PlayBtn) || !TestNotNull("OptionsButton", OptionsBtn)
		|| !TestNotNull("CreditsButton", CreditsBtn) || !TestNotNull("QuitButton", QuitBtn))
	{
		return true;
	}

	TestTrue("PlayButton OnClicked delegate is bound", PlayBtn->OnClicked().IsBound());
	TestTrue("QuitButton OnClicked delegate is bound", QuitBtn->OnClicked().IsBound());
	TestFalse("OptionsButton has NO OnClicked handler bound", OptionsBtn->OnClicked().IsBound());
	TestFalse("CreditsButton has NO OnClicked handler bound", CreditsBtn->OnClicked().IsBound());
	TestFalse("OptionsButton is disabled and unfocusable", OptionsBtn->GetIsEnabled() || OptionsBtn->GetIsFocusable());
	TestFalse("CreditsButton is disabled and unfocusable", CreditsBtn->GetIsEnabled() || CreditsBtn->GetIsFocusable());

	// Broadcasting Options/Credits pushes NOTHING to MenuStack or ModalStack
	OptionsBtn->OnClicked().Broadcast();
	CreditsBtn->OnClicked().Broadcast();
	TestEqual("Options/Credits click pushes nothing to MenuStack", Env.MenuStack->GetWidgetList().Num(), 0);
	TestEqual("Options/Credits click pushes nothing to ModalStack", Env.ModalStack->GetWidgetList().Num(), 0);

	// 3. Clicking Play pushes actual UMordecaiExpeditionSelectScreen onto UI.Layer.Menu and NOTHING onto UI.Layer.Modal (F3)
	const int32 ModalBeforePlay = Env.ModalStack->GetWidgetList().Num();
	PlayBtn->OnClicked().Broadcast();
	TestEqual("Play click pushes nothing onto UI.Layer.Modal (F3)", Env.ModalStack->GetWidgetList().Num(), ModalBeforePlay);
	const TArray<UCommonActivatableWidget*>& MenuList = Env.MenuStack->GetWidgetList();
	if (TestEqual("Play click pushed 1 widget to UI.Layer.Menu", MenuList.Num(), 1))
	{
		UCommonActivatableWidget* PushedMenuWidget = MenuList.Last();
		TestTrue("Play pushed UMordecaiExpeditionSelectScreen class",
			PushedMenuWidget->GetClass()->IsChildOf(UMordecaiExpeditionSelectScreen::StaticClass()));
		TestFalse("Play pushed class is not Lyra",
			PushedMenuWidget->GetClass()->GetName().Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
		if (UMordecaiExpeditionSelectScreen* PushedExp = Cast<UMordecaiExpeditionSelectScreen>(PushedMenuWidget))
		{
			PushedExp->TriggerBackToTitle();
		}
	}

	// 4. Clicking Quit pushes actual UMordecaiConfirmationDialog onto UI.Layer.Modal
	const int32 ModalBeforeQuit = Env.ModalStack->GetWidgetList().Num();
	QuitBtn->OnClicked().Broadcast();
	const TArray<UCommonActivatableWidget*>& ModalAfterQuit = Env.ModalStack->GetWidgetList();
	if (TestEqual("Quit click pushed 1 widget to UI.Layer.Modal", ModalAfterQuit.Num(), ModalBeforeQuit + 1))
	{
		UCommonActivatableWidget* PushedQuitModal = ModalAfterQuit.Last();
		TestTrue("Quit pushed UMordecaiConfirmationDialog class",
			PushedQuitModal->GetClass()->IsChildOf(UMordecaiConfirmationDialog::StaticClass()));
		TestFalse("Quit pushed class is not Lyra",
			PushedQuitModal->GetClass()->GetName().Contains(TEXT("Lyra"), ESearchCase::IgnoreCase));
		if (UMordecaiConfirmationDialog* Dialog = Cast<UMordecaiConfirmationDialog>(PushedQuitModal))
		{
			Dialog->TriggerSafeCancel();
		}
	}

	// Back on Title also pushes UMordecaiConfirmationDialog onto UI.Layer.Modal
	const int32 ModalBeforeBack = Env.ModalStack->GetWidgetList().Num();
	Title->TriggerBackAction();
	const TArray<UCommonActivatableWidget*>& ModalAfterBack = Env.ModalStack->GetWidgetList();
	if (TestEqual("Back on Title pushed 1 widget to UI.Layer.Modal", ModalAfterBack.Num(), ModalBeforeBack + 1))
	{
		UCommonActivatableWidget* PushedBackModal = ModalAfterBack.Last();
		TestTrue("Back pushed UMordecaiConfirmationDialog class",
			PushedBackModal->GetClass()->IsChildOf(UMordecaiConfirmationDialog::StaticClass()));
		if (UMordecaiConfirmationDialog* Dialog = Cast<UMordecaiConfirmationDialog>(PushedBackModal))
		{
			Dialog->TriggerSafeCancel();
		}
	}

	// 5. F3: Drive Start through the real path: card click -> HandleExpeditionStartRequested -> Start hook/request capture
	ULyraUserFacingExperienceDefinition* TestDef = NewObject<ULyraUserFacingExperienceDefinition>(Env.WorldWrapper.GetTestWorld());
	TestDef->MapID = FPrimaryAssetId(FPrimaryAssetType(TEXT("Map")), FName(TEXT("/MordecaiCore/Game/Maps/DevTestMap")));
	TestDef->ExperienceID = FPrimaryAssetId(FPrimaryAssetType(TEXT("LyraExperienceDefinition")), FName(TEXT("B_MordecaiArenaExperience")));
	TestDef->TileTitle = FText::FromString(TEXT("Mordecai Arena"));
	TestDef->TileSubTitle = FText::FromString(TEXT("Dev test arena"));
	TestDef->TileDescription = FText::FromString(TEXT("Project Mordecai diorama arena"));
	TestDef->bIsDefaultExperience = true;
	TestDef->bShowInFrontEnd = true;

	FMordecaiExpeditionDescriptor TestDesc = UMordecaiExpeditionSelectScreen::MakeDescriptorFromDefinition(
		TestDef, TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_TestArena"), false);
	Expedition->SetExpeditions({ TestDesc });

	const TArray<UMordecaiExpeditionCard*> Cards = Expedition->GetExpeditionCards();
	if (TestEqual("1 expedition card created", Cards.Num(), 1))
	{
		TestTrue("ExpeditionCard OnClicked delegate is bound", Cards[0]->OnClicked().IsBound());
		TestTrue("ExpeditionCard OnExpeditionCardClicked is bound", Cards[0]->OnExpeditionCardClicked.IsBound());

		int32 StartHookCount = 0;
		FMordecaiExpeditionDescriptor HookDesc;
		Expedition->OnExpeditionStartRequestedNative.AddLambda([&](const FMordecaiExpeditionDescriptor& D)
		{
			++StartHookCount;
			HookDesc = D;
		});

		// Drive Start via real card OnClicked broadcast (NOT a direct CreateOfflineSessionRequest call)
		Cards[0]->OnClicked().Broadcast();
		TestEqual("real card click fires Start path once (F3)", StartHookCount, 1);
		TestTrue("real card click marks expedition started (F3)", Expedition->HasStartedExpedition());
		TestEqualSensitive("Start hook received clicked card asset path (F3)", HookDesc.AssetPath, TestDesc.AssetPath);

		UCommonSession_HostSessionRequest* CapturedRequest = Expedition->GetLastHostSessionRequest();
		if (TestNotNull("HandleExpeditionStartRequested built HostSessionRequest via real click path (F3)", CapturedRequest))
		{
			TestEqual("captured HostSessionRequest is Offline (F3)", CapturedRequest->OnlineMode, ECommonSessionOnlineMode::Offline);
			TestFalse("captured HostSessionRequest disables lobbies (F3)", CapturedRequest->bUseLobbies);
		}
	}

	// 6. Walk all rendered text across all three screens for forbidden Lyra/multiplayer labels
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
	// D3: Empty state copy matches ExpeditionSelect/README.md:18 ("Coming Soon")
	TestEqualSensitive("Empty state copy is Coming Soon", UMordecaiExpeditionSelectScreen::GetEmptyStateCopy().ToString(), FString(TEXT("Coming Soon")));

	// D4: IsDevOnlyPlaylistAsset reads real playlist asset metadata (ExtraArgs) instead of hard-coding false
	ULyraUserFacingExperienceDefinition* MainAsset = NewObject<ULyraUserFacingExperienceDefinition>(Env.WorldWrapper.GetTestWorld());
	ULyraUserFacingExperienceDefinition* DevAsset = NewObject<ULyraUserFacingExperienceDefinition>(Env.WorldWrapper.GetTestWorld());
	DevAsset->ExtraArgs.Add(TEXT("DevOnly"), TEXT("1"));
	TestFalse("non-dev playlist asset resolves bIsDevOnly=false", UMordecaiExpeditionSelectScreen::IsDevOnlyPlaylistAsset(MainAsset));
	TestTrue("dev playlist asset with ExtraArgs DevOnly=1 resolves bIsDevOnly=true", UMordecaiExpeditionSelectScreen::IsDevOnlyPlaylistAsset(DevAsset));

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
	TestFalse("LockedSlot has no focusable controls", Screen->IsLockedSlotFocusable());
	// M3 + V5: LockedSlotBorder stays enabled (not greyed-out pill), and IsLockedSlotFocusable tests real focusable elements
	if (UBorder* LockedBorder = Cast<UBorder>(Screen->GetLockedSlotWidget()))
	{
		TestTrue("LockedSlotBorder stays enabled so .tt-empty is not greyed out", LockedBorder->GetIsEnabled());
		if (UPanelWidget* InnerPanel = Cast<UPanelWidget>(LockedBorder->GetContent()))
		{
			UButton* ProbeBtn = Screen->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ProbeFocusableBtn"));
			InnerPanel->AddChild(ProbeBtn);
			TestTrue("IsLockedSlotFocusable detects a real focusable button inside LockedSlot", Screen->IsLockedSlotFocusable());
			ProbeBtn->RemoveFromParent();
			TestFalse("IsLockedSlotFocusable returns false after removing probe button", Screen->IsLockedSlotFocusable());
		}
	}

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
	const FMordecaiExpeditionDescriptor DevDesc2 = MakeTestDescriptor(
		TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_CombatTest"),
		TEXT("CombatTestMap"),
		TEXT("Dev test map"),
		TEXT("One dummy and one attacker."),
		false, true, true);

	Screen->SetExpeditions({ FirstDesc, DefaultDesc, DevDesc, DevDesc2 });

	const TArray<UMordecaiExpeditionCard*> PrimaryCards = Screen->GetExpeditionCards();
	if (!TestEqual("2 primary expedition cards created", PrimaryCards.Num(), 2))
	{
		return true;
	}

	// Default focus lands on bIsDefaultExperience card (index 1) with visual focus ring + Start hint (V5)
	TestEqual("desired focus target is default experience card",
		Screen->GetDesiredFocusTarget(), static_cast<UWidget*>(PrimaryCards[1]));
	TestEqual("default focused card on open is PrimaryCards[1]", Screen->GetFocusedCard(), PrimaryCards[1]);
	TestTrue("default focused card has visual focus on open", PrimaryCards[1]->HasVisualFocus());

	// M1: Dev-column navigation per ExpeditionSelect/README.md:36
	// Left/Right moves between columns; Up/Down moves within the dev column (not across primary cards).
#if !UE_BUILD_SHIPPING
	const TArray<UMordecaiExpeditionCard*> DevCards = Screen->GetDevCards();
	if (TestEqual("2 dev cards created", DevCards.Num(), 2))
	{
		// Up/Down on a primary card stays on the primary card
		Screen->MoveFocusVerticalInDevColumn(+1);
		TestEqual("Down on primary card does not move focus", Screen->GetFocusedCard(), PrimaryCards[1]);

		// Right from rightmost primary card enters Dev column (skips locked slot)
		Screen->MoveFocusHorizontal(+1);
		TestEqual("Right from last primary card enters Dev column at DevCards[0]", Screen->GetFocusedCard(), DevCards[0]);

		// Right again while in Dev column stays in Dev column (does NOT step to DevCards[1])
		Screen->MoveFocusHorizontal(+1);
		TestEqual("Right in Dev column does not step vertically", Screen->GetFocusedCard(), DevCards[0]);

		// Down moves within Dev column to DevCards[1] and clamps without wrapping
		Screen->MoveFocusVerticalInDevColumn(+1);
		TestEqual("Down in Dev column moves to DevCards[1]", Screen->GetFocusedCard(), DevCards[1]);
		Screen->MoveFocusVerticalInDevColumn(+1);
		TestEqual("Down at bottom of Dev column clamps", Screen->GetFocusedCard(), DevCards[1]);

		// Up returns to DevCards[0] and clamps
		Screen->MoveFocusVerticalInDevColumn(-1);
		TestEqual("Up in Dev column returns to DevCards[0]", Screen->GetFocusedCard(), DevCards[0]);

		// Left from Dev column returns to rightmost primary card
		Screen->MoveFocusHorizontal(-1);
		TestEqual("Left from Dev column returns to last primary card", Screen->GetFocusedCard(), PrimaryCards[1]);

		// Left from PrimaryCards[1] moves to PrimaryCards[0], Right returns to PrimaryCards[1]
		Screen->MoveFocusHorizontal(-1);
		TestEqual("Left moves between primary cards", Screen->GetFocusedCard(), PrimaryCards[0]);
		Screen->MoveFocusHorizontal(+1);
		TestEqual("Right returns to PrimaryCards[1]", Screen->GetFocusedCard(), PrimaryCards[1]);
	}
#endif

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
	TestEqual("2 dev cards created", Screen->GetDevCards().Num(), 2);
#endif

	return true;
}

// ---------------------------------------------------------------------------
// 6. Mordecai.UI.FrontEnd.HintKeycapsSizedToLabelWithClearance (K1, S1)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_FrontEnd_HintKeycapsSizedToLabelWithClearance,
	"Mordecai.UI.FrontEnd.HintKeycapsSizedToLabelWithClearance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_FrontEnd_HintKeycapsSizedToLabelWithClearance::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;

	FFrontEndTestEnv Env;
	if (!TestTrue("test world created", Env.Setup(*this)))
	{
		return false;
	}

	UMordecaiTitleScreenWidget* Title = CreateWidget<UMordecaiTitleScreenWidget>(Env.PC);
	UMordecaiExpeditionSelectScreen* Expedition = CreateWidget<UMordecaiExpeditionSelectScreen>(Env.PC);
	UMordecaiLoadingScreenWidget* Loading = CreateWidget<UMordecaiLoadingScreenWidget>(Env.PC);
	if (!TestNotNull("Title created", Title)
		|| !TestNotNull("Expedition created", Expedition)
		|| !TestNotNull("Loading created", Loading))
	{
		return false;
	}

	FMordecaiExpeditionDescriptor Desc;
	Desc.TileTitle = FText::FromString(TEXT("Mordecai Arena"));
	Desc.AssetPath = TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena");
	Desc.bIsDefaultExperience = true;
	Expedition->SetExpeditions({ Desc });

	Loading->SetTip(FText::FromString(TEXT("Pick up items.")), EKeys::F, EKeys::Gamepad_FaceButton_Left);

	auto CheckFrontEndKeycap = [&](const TCHAR* Name, UMordecaiKeycapWidget* Cap)
	{
		if (!TestNotNull(*FString::Printf(TEXT("%s exists (K1)"), Name), Cap))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("%s opts into front-end centered padding (K1)"), Name),
			Cap->UsesCenteredFrontEndPadding());

		USizeBox* Box = Cast<USizeBox>(Cap->GetParent());
		if (TestNotNull(*FString::Printf(TEXT("%s has parent USizeBox enforcing D12 32px height (R1/D12)"), Name), Box))
		{
			// D12 / R1: auto-sized width (>= 32px min), fixed 32px height per Keycap/README.md:33
			TestTrue(*FString::Printf(TEXT("%s parent SizeBox does not clamp WidthOverride (got %.1f) (D12)"), Name, Box->GetWidthOverride()),
				Box->GetWidthOverride() <= 0.f);
			TestTrue(*FString::Printf(TEXT("%s parent SizeBox HeightOverride == 32 (got %.1f) (R1/D12)"), Name, Box->GetHeightOverride()),
				FMath::IsNearlyEqual(Box->GetHeightOverride(), 32.f, 0.5f));
			TestTrue(*FString::Printf(TEXT("%s parent SizeBox MinDesiredWidth == 32 (got %.1f) (D12)"), Name, Box->GetMinDesiredWidth()),
				FMath::IsNearlyEqual(Box->GetMinDesiredWidth(), 32.f, 0.5f));
		}

		UTextBlock* Lbl = Cap->GetKeycapLabelWidget();
		if (TestNotNull(*FString::Printf(TEXT("%s has KeycapLabel (K1)"), Name), Lbl))
		{
			if (const FFloatProperty* LineHeightProp = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("LineHeightPercentage")))
			{
				const float LineHeightPct = LineHeightProp->GetPropertyValue_InContainer(Lbl);
				TestTrue(*FString::Printf(TEXT("%s Label LineHeightPercentage <= 1.05 for 32px vertical centring (got %.2f) (R1)"), Name, LineHeightPct),
					LineHeightPct <= 1.05f);
			}
			if (const UOverlaySlot* Slot = Cast<UOverlaySlot>(Lbl->Slot))
			{
				const FMargin Pad = Slot->GetPadding();
				// >= 9px total horizontal padding per side guarantees >= 6 design px clearance even inside the 3px HC outline,
				// while keeping single-letter F (14px + 18px) at 32px square per D12.
				TestTrue(*FString::Printf(TEXT("%s LabelSlot Left padding >= 9px (got %.1f) (D12)"), Name, Pad.Left),
					Pad.Left >= 9.f);
				TestTrue(*FString::Printf(TEXT("%s LabelSlot Right padding >= 9px (got %.1f) (D12)"), Name, Pad.Right),
					Pad.Right >= 9.f);
				TestTrue(*FString::Printf(TEXT("%s LabelSlot vertical padding fits 32px cap (top=%.1f, bot=%.1f) (R1/D12)"), Name, Pad.Top, Pad.Bottom),
					Pad.Top >= 0.f && Pad.Bottom >= Pad.Top && (Pad.Top + Pad.Bottom) <= 5.f);
			}
		}
	};

	auto CheckAdjacentGap = [&](const TCHAR* PairName, UMordecaiKeycapWidget* FirstCap)
	{
		if (!FirstCap) { return; }
		const UWidget* SlotOwner = Cast<USizeBox>(FirstCap->GetParent()) ? static_cast<const UWidget*>(FirstCap->GetParent()) : static_cast<const UWidget*>(FirstCap);
		if (const UHorizontalBoxSlot* HSlot = Cast<UHorizontalBoxSlot>(SlotOwner->Slot))
		{
			const float RightGap = HSlot->GetPadding().Right;
			TestTrue(*FString::Printf(TEXT("%s adjacent keycap gap >= 6px (got %.1f) (K1)"), PairName, RightGap),
				RightGap >= 6.f);
		}
		else
		{
			AddError(FString::Printf(TEXT("%s expected HorizontalBoxSlot on parent"), PairName));
		}
	};

	const FMordecaiUIThemeColors Themes[2] = {
		FMordecaiUIThemeColors::MakeDiorama(),
		FMordecaiUIThemeColors::MakeHighContrast()
	};
	const EMordecaiUITheme ThemeEnums[2] = {
		EMordecaiUITheme::Diorama,
		EMordecaiUITheme::HighContrast
	};

	for (int32 T = 0; T < 2; ++T)
	{
		Title->ApplyExplicitTheme(ThemeEnums[T], Themes[T]);
		Expedition->ApplyExplicitTheme(ThemeEnums[T], Themes[T]);
		Loading->ApplyExplicitTheme(ThemeEnums[T], Themes[T]);

		CheckFrontEndKeycap(TEXT("Title.HintMoveUp"), Title->GetHintMoveUpKeyWidget());
		CheckFrontEndKeycap(TEXT("Title.HintMoveDown"), Title->GetHintMoveDownKeyWidget());
		CheckFrontEndKeycap(TEXT("Title.HintSelect"), Title->GetHintSelectKeyWidget());
		if (Title->GetPlayButton())
		{
			CheckFrontEndKeycap(TEXT("Title.PlayConfirm"), Title->GetPlayButton()->GetConfirmKeyWidget());
		}

		CheckFrontEndKeycap(TEXT("Expedition.HintMoveLeft"), Expedition->GetHintMoveLeftKeyWidget());
		CheckFrontEndKeycap(TEXT("Expedition.HintMoveRight"), Expedition->GetHintMoveRightKeyWidget());
		CheckFrontEndKeycap(TEXT("Expedition.HintStart"), Expedition->GetHintStartKeyWidget());
		CheckFrontEndKeycap(TEXT("Expedition.HintBack"), Expedition->GetHintBackKeyWidget());
		if (Expedition->GetExpeditionCards().Num() > 0)
		{
			CheckFrontEndKeycap(TEXT("Expedition.CardStart"), Expedition->GetExpeditionCards()[0]->GetStartHintKeyWidget());
		}

		CheckFrontEndKeycap(TEXT("Loading.TipKey"), Loading->GetTipKeyWidget());

		CheckAdjacentGap(TEXT("Title Up->Down"), Title->GetHintMoveUpKeyWidget());
		CheckAdjacentGap(TEXT("Expedition Left->Right"), Expedition->GetHintMoveLeftKeyWidget());
	}

	// S1: Compare front-end opt-in keycap frame brush geometry numerically against origin/main's default keycap
	for (int32 T = 0; T < 2; ++T)
	{
		for (const FKey& TestKey : { EKeys::Left, EKeys::Enter })
		{
			UMordecaiKeycapWidget* DefaultCap = NewObject<UMordecaiKeycapWidget>(Env.WorldWrapper.GetTestWorld());
			DefaultCap->SetPlayerContext(FLocalPlayerContext(Env.LocalPlayer, Env.WorldWrapper.GetTestWorld()));
			DefaultCap->Initialize();
			DefaultCap->SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily::KeyboardMouse);
			DefaultCap->SetKeyBindings(TestKey, FKey());
			DefaultCap->ApplyExplicitTheme(ThemeEnums[T], Themes[T]);

			UMordecaiKeycapWidget* FrontEndCap = NewObject<UMordecaiKeycapWidget>(Env.WorldWrapper.GetTestWorld());
			FrontEndCap->SetPlayerContext(FLocalPlayerContext(Env.LocalPlayer, Env.WorldWrapper.GetTestWorld()));
			FrontEndCap->Initialize();
			FrontEndCap->SetUseCenteredFrontEndPadding(true);
			FrontEndCap->SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily::KeyboardMouse);
			FrontEndCap->SetKeyBindings(TestKey, FKey());
			FrontEndCap->ApplyExplicitTheme(ThemeEnums[T], Themes[T]);

			UOverlay* DefFrame = DefaultCap->GetKeycapSolidFrameWidget();
			UOverlay* FeFrame = FrontEndCap->GetKeycapSolidFrameWidget();
			if (TestNotNull("default frame", DefFrame) && TestNotNull("front-end frame", FeFrame))
			{
				TestEqual("S1 keycap frame layer count identical to main default",
					FeFrame->GetChildrenCount(), DefFrame->GetChildrenCount());
				for (int32 LayerIdx = 0; LayerIdx < FMath::Min(DefFrame->GetChildrenCount(), FeFrame->GetChildrenCount()); ++LayerIdx)
				{
					const UBorder* DefB = Cast<UBorder>(DefFrame->GetChildAt(LayerIdx));
					const UBorder* FeB = Cast<UBorder>(FeFrame->GetChildAt(LayerIdx));
					if (TestNotNull("default layer border", DefB) && TestNotNull("front-end layer border", FeB))
					{
						TestEqual("S1 brush DrawAs identical", FeB->Background.DrawAs, DefB->Background.DrawAs);
						TestEqual("S1 brush TintColor identical", FeB->Background.TintColor, DefB->Background.TintColor);
						TestEqual("S1 outline RoundingType identical", FeB->Background.OutlineSettings.RoundingType, DefB->Background.OutlineSettings.RoundingType);
						TestEqual("S1 outline CornerRadii identical", FeB->Background.OutlineSettings.CornerRadii, DefB->Background.OutlineSettings.CornerRadii);
						TestEqual("S1 outline Width identical", FeB->Background.OutlineSettings.Width, DefB->Background.OutlineSettings.Width);
						TestEqual("S1 outline Color identical", FeB->Background.OutlineSettings.Color, DefB->Background.OutlineSettings.Color);
						const UOverlaySlot* DefSlot = Cast<UOverlaySlot>(DefB->Slot);
						const UOverlaySlot* FeSlot = Cast<UOverlaySlot>(FeB->Slot);
						if (DefSlot && FeSlot)
						{
							TestEqual("S1 layer slot padding identical", FeSlot->GetPadding(), DefSlot->GetPadding());
						}
					}
				}
			}
		}
	}

	return true;
}

// ===========================================================================
// S4: Front-end centered gamepad keycap preserves 24px glyph size unpressed & pressed
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Keycap_FrontEndGamepadGlyphSizeEqualPressedAndUnpressed,
	"Mordecai.UI.Keycap.FrontEndGamepadGlyphSizeEqualPressedAndUnpressed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Keycap_FrontEndGamepadGlyphSizeEqualPressedAndUnpressed::RunTest(const FString& Parameters)
{
	using namespace MordecaiFrontEndTest;
	FFrontEndTestEnv Env;
	if (!Env.Setup(*this))
	{
		return false;
	}

	UMordecaiKeycapWidget* Cap = NewObject<UMordecaiKeycapWidget>(Env.WorldWrapper.GetTestWorld());
	Cap->SetPlayerContext(FLocalPlayerContext(Env.LocalPlayer, Env.WorldWrapper.GetTestWorld()));
	Cap->Initialize();
	Cap->SetUseCenteredFrontEndPadding(true);
	Cap->SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily::Xbox);
	Cap->SetKeyBindings(EKeys::F, EKeys::Gamepad_FaceButton_Bottom);
	Cap->ApplyExplicitTheme(EMordecaiUITheme::Diorama, FMordecaiUIThemeColors::MakeDiorama());

	UImage* GlyphImg = Cap->WidgetTree ? Cast<UImage>(Cap->WidgetTree->FindWidget(TEXT("KeycapGlyph"))) : nullptr;
	UScaleBox* GlyphScaleBox = Cap->WidgetTree ? Cast<UScaleBox>(Cap->WidgetTree->FindWidget(TEXT("KeycapGlyphScaleBox"))) : nullptr;
	if (!TestNotNull("KeycapGlyph exists", GlyphImg) || !TestNotNull("KeycapGlyphScaleBox exists", GlyphScaleBox))
	{
		return false;
	}
	TestTrue("Xbox FaceButton_Bottom resolves a stock glyph brush", Cap->HasStockGlyphBrush());

	constexpr float FrontEndCapHeight = 32.f;

	// Normal (unpressed)
	Cap->SetVisualState(EMordecaiKeycapState::Normal);
	const UOverlaySlot* NormalSlot = Cast<UOverlaySlot>(GlyphScaleBox->Slot);
	if (!TestNotNull("KeycapGlyphScaleBox is in an OverlaySlot", NormalSlot))
	{
		return false;
	}
	const FMargin NormalPad = NormalSlot->GetPadding();
	const FVector2D NormalBrushSize = GlyphImg->GetBrush().ImageSize;
	const float NormalAvailH = FrontEndCapHeight - (NormalPad.Top + NormalPad.Bottom);
	const float NormalEffectiveGlyphH = FMath::Min(NormalBrushSize.Y, NormalAvailH);

	// Pressed
	Cap->SetVisualState(EMordecaiKeycapState::Pressed);
	const FMargin PressedPad = NormalSlot->GetPadding();
	const FVector2D PressedBrushSize = GlyphImg->GetBrush().ImageSize;
	const float PressedAvailH = FrontEndCapHeight - (PressedPad.Top + PressedPad.Bottom);
	const float PressedEffectiveGlyphH = FMath::Min(PressedBrushSize.Y, PressedAvailH);

	TestTrue(
		*FString::Printf(TEXT("Front-end vertical padding totals equal unpressed (%.1f) vs pressed (%.1f)"),
			NormalPad.Top + NormalPad.Bottom, PressedPad.Top + PressedPad.Bottom),
		FMath::IsNearlyEqual(NormalPad.Top + NormalPad.Bottom, PressedPad.Top + PressedPad.Bottom, 0.01f));

	TestTrue(
		*FString::Printf(TEXT("Front-end gamepad glyph restores 24px size unpressed (got %.1f)"), NormalEffectiveGlyphH),
		FMath::IsNearlyEqual(NormalEffectiveGlyphH, 24.f, 0.01f));

	TestTrue(
		*FString::Printf(TEXT("Front-end gamepad glyph preserves 24px size pressed (got %.1f)"), PressedEffectiveGlyphH),
		FMath::IsNearlyEqual(PressedEffectiveGlyphH, 24.f, 0.01f));

	TestTrue(
		*FString::Printf(TEXT("Front-end gamepad glyph size equal unpressed (%.1f) vs pressed (%.1f)"),
			NormalEffectiveGlyphH, PressedEffectiveGlyphH),
		FMath::IsNearlyEqual(NormalEffectiveGlyphH, PressedEffectiveGlyphH, 0.01f));

	TestTrue(
		*FString::Printf(TEXT("Pressed shifts glyph down cleanly (normal top=%.1f, pressed top=%.1f)"),
			NormalPad.Top, PressedPad.Top),
		PressedPad.Top > NormalPad.Top);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
