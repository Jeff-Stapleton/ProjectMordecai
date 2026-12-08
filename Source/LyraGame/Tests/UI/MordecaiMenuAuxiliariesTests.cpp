// Project Mordecai — Tin Tally Death, Dialog, Cards, and Status Details (US-109)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "CommonButtonBase.h"
#include "CommonInputModeTypes.h"
#include "CommonRichTextBlock.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/DynamicEntryBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WrapBox.h"
#include "Engine/LocalPlayer.h"
#include "Messaging/CommonGameDialog.h"
#include "Misc/ConfigCacheIni.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/StatusEffects/MordecaiStatusEffectTypes.h"
#include "Mordecai/UI/MordecaiConfirmationDialog.h"
#include "Mordecai/UI/MordecaiControllerDisconnectedScreen.h"
#include "Mordecai/UI/MordecaiDeathScreenWidget.h"
#include "Mordecai/UI/MordecaiDialogButton.h"
#include "Mordecai/UI/MordecaiInventoryWidget.h"
#include "Mordecai/UI/MordecaiItemCardWidget.h"
#include "Mordecai/UI/MordecaiSpellCardWidget.h"
#include "Mordecai/UI/MordecaiStatusTooltipWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/Weapons/MordecaiWeaponDataAsset.h"
#include "Tests/Recovery/MordecaiRecoveryTestEnv.h"
#include "Tests/Recovery/MordecaiRecoveryTestLayout.h"

namespace MordecaiMenuAuxiliariesTestHelpers
{
	bool ColorsClose(const FLinearColor& A, const FLinearColor& B, float Tol = 0.02f)
	{
		return FMath::Abs(A.R - B.R) <= Tol
			&& FMath::Abs(A.G - B.G) <= Tol
			&& FMath::Abs(A.B - B.B) <= Tol
			&& FMath::Abs(A.A - B.A) <= Tol;
	}

	TArray<FString> CollectVisibleTexts(const UUserWidget* Widget)
	{
		TArray<FString> Out;
		if (!Widget || !Widget->WidgetTree)
		{
			return Out;
		}
		Widget->WidgetTree->ForEachWidget([&Out](UWidget* Child)
		{
			if (!Child)
			{
				return;
			}
			const ESlateVisibility Vis = Child->GetVisibility();
			if (Vis == ESlateVisibility::Collapsed || Vis == ESlateVisibility::Hidden)
			{
				return;
			}
			if (const UTextBlock* Text = Cast<UTextBlock>(Child))
			{
				const FString S = Text->GetText().ToString();
				if (!S.IsEmpty())
				{
					Out.Add(S);
				}
			}
		});
		return Out;
	}

	FString JoinVisibleTexts(const UUserWidget* Widget)
	{
		return FString::Join(CollectVisibleTexts(Widget), TEXT(" | "));
	}
}

// ===========================================================================
// 1. Mordecai.UI.DeathScreen.CopyAndTheme (AC-109.1)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DeathScreen_CopyAndTheme,
	"Mordecai.UI.DeathScreen.CopyAndTheme",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DeathScreen_CopyAndTheme::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiMenuAuxiliariesTestHelpers;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled test env", Env.SetupWithController()))
	{
		return true;
	}

	UMordecaiDeathScreenWidget* Screen = Env.MakeWidget<UMordecaiDeathScreenWidget>();
	TestNotNull("death screen created", Screen);
	if (!Screen || !Screen->WidgetTree)
	{
		return true;
	}

	Screen->InitializeDeathScreen(3.0f, 7);

	// Exact copy preserved and no extra TextBlocks added
	UTextBlock* DeathText = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("DeathText"));
	UTextBlock* CountdownText = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("CountdownText"));
	UTextBlock* KillCountText = Screen->WidgetTree->FindWidget<UTextBlock>(TEXT("KillCountText"));
	TestNotNull("DeathText exists", DeathText);
	TestNotNull("CountdownText exists", CountdownText);
	TestNotNull("KillCountText exists", KillCountText);
	TestEqual("Exact visible text sequence preserved", JoinVisibleTexts(Screen), FString(TEXT("You Died | 3 | Kills: 7")));

	// Tin Tally World-voice / family frame elements
	UBorder* Veil = Screen->WidgetTree->FindWidget<UBorder>(TEXT("BackgroundDim"));
	UOverlay* PlateOverlay = Screen->WidgetTree->FindWidget<UOverlay>(TEXT("DeathPlateOverlay"));
	UBorder* InlayMatFill = Screen->WidgetTree->FindWidget<UBorder>(TEXT("InlayMatFill"));
	UBorder* Divider = Screen->WidgetTree->FindWidget<UBorder>(TEXT("DeathDivider"));
	USizeBox* CountdownSeal = Screen->WidgetTree->FindWidget<USizeBox>(TEXT("CountdownSealSize"));
	TestNotNull("Veil BackgroundDim exists", Veil);
	TestNotNull("DeathPlateOverlay exists", PlateOverlay);
	TestNotNull("InlayMatFill exists", InlayMatFill);
	TestNotNull("DeathDivider exists", Divider);
	TestNotNull("CountdownSealSize exists", CountdownSeal);

	// Theme token compliance (Diorama vs HighContrast)
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	const FMordecaiUIThemeColors HC = FMordecaiUIThemeColors::MakeHighContrast();
	if (Veil)
	{
		TestTrue("Diorama death screen uses VeilDeath token",
			ColorsClose(Veil->GetBrushColor(), Diorama.VeilDeath));
	}
	if (DeathText)
	{
		TestTrue("Diorama DeathText uses DangerText token",
			ColorsClose(DeathText->GetColorAndOpacity().GetSpecifiedColor(), Diorama.DangerText));
	}

	if (UMordecaiUIThemeSubsystem* ThemeSub = UMordecaiUIThemeSubsystem::ResolveForWorld(Env.World))
	{
		ThemeSub->SetActiveTheme(EMordecaiUITheme::HighContrast);
		if (Veil)
		{
			TestTrue("HighContrast death screen updates VeilDeath token",
				ColorsClose(Veil->GetBrushColor(), HC.VeilDeath));
		}
		if (DeathText)
		{
			TestTrue("HighContrast DeathText updates DangerText token",
				ColorsClose(DeathText->GetColorAndOpacity().GetSpecifiedColor(), HC.DangerText));
		}
		ThemeSub->SetActiveTheme(EMordecaiUITheme::Diorama);
	}

	// Overlay non-blocking input behavior preserved
	TestTrue("Root remains HitTestInvisible",
		Screen->WidgetTree->RootWidget && Screen->WidgetTree->RootWidget->GetVisibility() == ESlateVisibility::HitTestInvisible);
	const TOptional<FUIInputConfig> InputCfg = Screen->GetDesiredInputConfig();
	TestTrue("Death screen uses GameAndMenu input mode",
		InputCfg.IsSet() && InputCfg->GetInputMode() == ECommonInputMode::All);

	return true;
}

// ===========================================================================
// 2. Mordecai.UI.Dialog.SafeDefaultFocus (AC-109.2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Dialog_SafeDefaultFocus,
	"Mordecai.UI.Dialog.SafeDefaultFocus",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Dialog_SafeDefaultFocus::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiMenuAuxiliariesTestHelpers;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled test env", Env.SetupWithController()))
	{
		return true;
	}

	// Config registration for ULyraUIMessaging
	FString ConfirmClassPath;
	FString ErrorClassPath;
	GConfig->GetString(TEXT("/Script/LyraGame.LyraUIMessaging"), TEXT("ConfirmationDialogClass"), ConfirmClassPath, GGameIni);
	GConfig->GetString(TEXT("/Script/LyraGame.LyraUIMessaging"), TEXT("ErrorDialogClass"), ErrorClassPath, GGameIni);
	TestTrue("DefaultGame.ini registers MordecaiConfirmationDialog",
		ConfirmClassPath.Contains(TEXT("MordecaiConfirmationDialog")));
	TestTrue("DefaultGame.ini registers MordecaiErrorDialog",
		ErrorClassPath.Contains(TEXT("MordecaiErrorDialog")));

	// Confirmation dialog: risky left, safe right, safe default focus, exact button text
	UMordecaiConfirmationDialog* Dialog = Env.MakeWidget<UMordecaiConfirmationDialog>();
	TestNotNull("confirmation dialog created", Dialog);
	if (!Dialog || !Dialog->WidgetTree)
	{
		return true;
	}

	TestNotNull("Preserves Text_Title", Dialog->WidgetTree->FindWidget<UCommonTextBlock>(TEXT("Text_Title")));
	TestNotNull("Preserves RichText_Description", Dialog->WidgetTree->FindWidget<UCommonRichTextBlock>(TEXT("RichText_Description")));
	TestNotNull("Preserves EntryBox_Buttons", Dialog->WidgetTree->FindWidget<UDynamicEntryBox>(TEXT("EntryBox_Buttons")));
	TestNotNull("Preserves Border_TapToCloseZone", Dialog->WidgetTree->FindWidget<UCommonBorder>(TEXT("Border_TapToCloseZone")));

	UCommonGameDialogDescriptor* Desc = NewObject<UCommonGameDialogDescriptor>();
	Desc->Header = FText::FromString(TEXT("Quit the run?"));
	Desc->Body = FText::FromString(TEXT("Unsaved progress will be lost."));
	FConfirmationDialogAction ConfirmAction;
	ConfirmAction.Result = ECommonMessagingResult::Confirmed;
	ConfirmAction.OptionalDisplayText = FText::FromString(TEXT("Quit"));
	FConfirmationDialogAction DeclineAction;
	DeclineAction.Result = ECommonMessagingResult::Declined;
	DeclineAction.OptionalDisplayText = FText::FromString(TEXT("Stay"));
	Desc->ButtonActions = { ConfirmAction, DeclineAction };

	ECommonMessagingResult ReceivedResult = ECommonMessagingResult::Unknown;
	Dialog->SetupDialog(Desc, FCommonMessagingResultDelegate::CreateLambda([&ReceivedResult](ECommonMessagingResult Res)
	{
		ReceivedResult = Res;
	}));

	const TArray<UMordecaiDialogButton*> Buttons = Dialog->GetOrderedButtons();
	TestEqual("Two dialog buttons created", Buttons.Num(), 2);
	if (Buttons.Num() == 2)
	{
		TestEqual("Risky action placed LEFT", Buttons[0]->GetButtonText().ToString(), FString(TEXT("Quit")));
		TestEqual("Safe action placed RIGHT", Buttons[1]->GetButtonText().ToString(), FString(TEXT("Stay")));
		TestFalse("Risky button is NOT primary style", Buttons[0]->IsPrimaryStyle());
		TestTrue("Safe button IS primary style", Buttons[1]->IsPrimaryStyle());
		TestEqual("Safe button is GetSafeDefaultButton", Dialog->GetSafeDefaultButton(), Buttons[1]);
		TestEqual("GetDesiredFocusTarget returns safe button", Dialog->GetDesiredFocusTarget(), static_cast<UWidget*>(Buttons[1]));
	}

	// Safe cancel returns Declined
	Dialog->TriggerSafeCancel();
	TestEqual("Safe cancel invokes Declined result", ReceivedResult, ECommonMessagingResult::Declined);

	// Error dialog: empty body uses exact PM-call fallback "Something went wrong."
	UMordecaiErrorDialog* ErrorDialog = Env.MakeWidget<UMordecaiErrorDialog>();
	TestNotNull("error dialog created", ErrorDialog);
	if (ErrorDialog && ErrorDialog->WidgetTree)
	{
		TestTrue("Error dialog sets bIsErrorDialog", ErrorDialog->IsErrorDialog());
		UCommonGameDialogDescriptor* ErrDesc = UCommonGameDialogDescriptor::CreateConfirmationOk(
			FText::FromString(TEXT("Connection Error")), FText::GetEmpty());
		ErrorDialog->SetupDialog(ErrDesc, FCommonMessagingResultDelegate());
		TestEqual("Empty error body falls back to 'Something went wrong.'",
			ErrorDialog->GetDisplayedBody().ToString(), FString(TEXT("Something went wrong.")));
		UBorder* ErrorBand = ErrorDialog->WidgetTree->FindWidget<UBorder>(TEXT("ErrorBand"));
		TestNotNull("ErrorBand exists on error dialog", ErrorBand);
		if (ErrorBand)
		{
			TestTrue("ErrorBand is visible on error dialog", ErrorBand->GetVisibility() != ESlateVisibility::Collapsed);
		}
	}

	// ControllerDisconnectedScreen: preserves HBox_SwitchUser & Button_ChangeUser, no "Continue" button
	UMordecaiControllerDisconnectedScreen* DisconnectScreen = Env.MakeWidget<UMordecaiControllerDisconnectedScreen>();
	TestNotNull("controller disconnected screen created", DisconnectScreen);
	if (DisconnectScreen && DisconnectScreen->WidgetTree)
	{
		TestNotNull("Preserves HBox_SwitchUser", DisconnectScreen->GetSwitchUserBox());
		TestNotNull("Preserves Button_ChangeUser", DisconnectScreen->GetChangeUserButton());
		TestEqual("Controller disconnected title", DisconnectScreen->GetTitleText().ToString(), FString(TEXT("Controller disconnected")));
		TestEqual("Controller disconnected body", DisconnectScreen->GetBodyText().ToString(), FString(TEXT("Reconnect it to keep playing.")));
		const FString AllText = JoinVisibleTexts(DisconnectScreen);
		TestFalse("No Continue button on controller disconnected screen (PM call)",
			AllText.Contains(TEXT("Continue")));
	}

	// ControllerDisconnectSubsystem state machine (PC gamepad disconnect -> show, reconnect / KBM -> dismiss)
	UMordecaiControllerDisconnectSubsystem* DisconnectSub = Env.LocalPlayer
		? NewObject<UMordecaiControllerDisconnectSubsystem>(Env.LocalPlayer)
		: nullptr;
	TestNotNull("ControllerDisconnectSubsystem exists on local player", DisconnectSub);
	if (DisconnectSub)
	{
		const FInputDeviceId PadId = FInputDeviceId::CreateFromInternalId(42);
		DisconnectSub->HandleInputTypeChangedForTest(ECommonInputType::Gamepad, PadId);
		DisconnectSub->HandleDeviceConnectionChangedForTest(EInputDeviceConnectionState::Disconnected, PadId, true);
		TestTrue("Active gamepad disconnect on PC shows screen", DisconnectSub->IsDisconnectScreenShown());

		DisconnectSub->HandleDeviceConnectionChangedForTest(EInputDeviceConnectionState::Connected, PadId, true);
		TestFalse("Reconnecting active gamepad dismisses screen", DisconnectSub->IsDisconnectScreenShown());

		DisconnectSub->HandleDeviceConnectionChangedForTest(EInputDeviceConnectionState::Disconnected, PadId, true);
		TestTrue("Second disconnect shows screen again", DisconnectSub->IsDisconnectScreenShown());

		DisconnectSub->HandleInputTypeChangedForTest(ECommonInputType::MouseAndKeyboard);
		TestFalse("Keyboard/mouse input dismisses disconnect screen (PM call)", DisconnectSub->IsDisconnectScreenShown());
	}

	return true;
}

// ===========================================================================
// 3. Mordecai.UI.ItemCard.RarityAndUnavailableActions (AC-109.3 + #242 folds)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_ItemCard_RarityAndUnavailableActions,
	"Mordecai.UI.ItemCard.RarityAndUnavailableActions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_ItemCard_RarityAndUnavailableActions::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiMenuAuxiliariesTestHelpers;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled test env", Env.SetupWithController()))
	{
		return true;
	}

	UMordecaiItemCardWidget* Card = Env.MakeWidget<UMordecaiItemCardWidget>();
	TestNotNull("item card created", Card);
	if (!Card || !Card->WidgetTree)
	{
		return true;
	}

	// Non-focusable contract
	TestFalse("ItemCard is not focusable", Card->IsFocusable());

	// All documented named parts exist
	TestNotNull("RarityBand exists", Card->WidgetTree->FindWidget<UBorder>(TEXT("RarityBand")));
	TestNotNull("RarityBandText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("RarityBandText")));
	TestNotNull("RarityBadge exists", Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("RarityBadge")));
	TestNotNull("ItemNameText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("ItemNameText")));
	TestNotNull("ItemTypeText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("ItemTypeText")));
	TestNotNull("UnidentifiedNote exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("UnidentifiedNote")));
	TestNotNull("StatList exists", Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("StatList")));
	TestNotNull("EffectList exists", Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("EffectList")));
	TestNotNull("DescriptionText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("DescriptionText")));
	TestNotNull("ActionBar exists", Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("ActionBar")));

	// Rarity badge stroke counts & words
	TestEqual("Common strokes = 0", UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity::Common), 0);
	TestEqual("Green strokes = 1", UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity::Green), 1);
	TestEqual("Blue strokes = 2", UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity::Blue), 2);
	TestEqual("Purple strokes = 3", UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity::Purple), 3);
	TestEqual("Red strokes = 4", UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity::Red), 4);
	TestEqual("Gold strokes = 5", UMordecaiItemCardWidget::GetRarityBadgeStrokes(EMordecaiItemRarity::Gold), 5);

	// Identified weapon with comparison delta + equipped pill + no Equip/Use action
	UMordecaiWeaponDataAsset* EquippedWeapon = NewObject<UMordecaiWeaponDataAsset>();
	EquippedWeapon->BaseDamage = 20.f;
	EquippedWeapon->AttackSpeedMultiplier = 1.0f;
	EquippedWeapon->Range = 150.f;

	UMordecaiWeaponDataAsset* CandidateWeapon = NewObject<UMordecaiWeaponDataAsset>();
	CandidateWeapon->BaseDamage = 26.f;
	CandidateWeapon->AttackSpeedMultiplier = 0.85f;
	CandidateWeapon->Range = 180.f;

	UMordecaiItemDefinition* WeaponDef = NewObject<UMordecaiItemDefinition>();
	WeaponDef->ItemId = TEXT("Longsword_Rare");
	WeaponDef->DisplayName = FText::FromString(TEXT("Cinder Longsword"));
	WeaponDef->Description = FText::FromString(TEXT("Forged in the lower keep."));
	WeaponDef->ItemType = EMordecaiItemType::Weapon;
	WeaponDef->Subtype = TEXT("Longsword");
	WeaponDef->Rarity = EMordecaiItemRarity::Blue;

	FMordecaiItemCardData IdentifiedData = UMordecaiItemCardWidget::BuildCardDataFromDefinition(
		WeaponDef, /*bIsIdentified=*/true, /*bIsEquipped=*/true, /*Quantity=*/1, CandidateWeapon, EquippedWeapon);
	Card->SetItemData(IdentifiedData);

	UTextBlock* RarityBandText = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("RarityBandText"));
	UTextBlock* ItemNameText = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("ItemNameText"));
	UHorizontalBox* ActionBar = Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("ActionBar"));
	UBorder* EquippedPill = Card->WidgetTree->FindWidget<UBorder>(TEXT("EquippedPill"));
	if (RarityBandText)
	{
		TestTrue("RarityBandText includes rarity word",
			RarityBandText->GetText().ToString().ToUpper().Contains(TEXT("RARE"))
			|| RarityBandText->GetText().ToString().ToUpper().Contains(TEXT("BLUE")));
	}
	if (ItemNameText)
	{
		TestEqual("ItemNameText matches DisplayName", ItemNameText->GetText().ToString(), FString(TEXT("Cinder Longsword")));
		TestFalse("Equipped state never uses [equipped] bracket text",
			ItemNameText->GetText().ToString().Contains(TEXT("[equipped]")));
	}
	TestTrue("Equipped pill is visible when equipped",
		EquippedPill && EquippedPill->GetVisibility() != ESlateVisibility::Collapsed);
	TestTrue("Blocked Equip/Use ActionBar is hidden (D24/N22)",
		!ActionBar || ActionBar->GetVisibility() == ESlateVisibility::Collapsed || ActionBar->GetChildrenCount() == 0);

	// Comparison delta redundancy: '+' and '-' signs present in StatList texts
	const FString CardTexts = JoinVisibleTexts(Card);
	TestTrue("Better comparison stat shows '+' sign", CardTexts.Contains(TEXT("+")));
	TestTrue("Worse comparison stat shows '-' sign", CardTexts.Contains(TEXT("-")));
	TestFalse("No Equip button text on card", CardTexts.Contains(TEXT("Equip")) && !CardTexts.Contains(TEXT("Equipped")));

	// Unidentified state: shows "Properties ???" and Mage Tower note, hides affixes
	UMordecaiItemDefinition* UnidDef = NewObject<UMordecaiItemDefinition>();
	UnidDef->ItemId = TEXT("Amulet_Unknown");
	UnidDef->DisplayName = FText::FromString(TEXT("Amulet of Vitality"));
	UnidDef->ItemType = EMordecaiItemType::Trinket;
	UnidDef->Subtype = TEXT("Amulet");
	UnidDef->Rarity = EMordecaiItemRarity::Purple;
	UnidDef->UsesIdentification = true;
	UnidDef->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;
	UnidDef->ShowPartialInfoBeforeIdentify = true;

	FMordecaiItemInstance UnidInst;
	UnidInst.InstanceId = FGuid::NewGuid();
	UnidInst.ItemDefinition = UnidDef;
	UnidInst.Quantity = 1;
	UnidInst.IdentificationState = EMordecaiIdentificationState::Unidentified;
	UnidInst.AffixRolls.Add(TEXT("+20 Max Health"));

	FMordecaiItemCardData UnidData = UMordecaiItemCardWidget::BuildCardDataFromInstance(UnidInst, nullptr, nullptr);
	Card->SetItemData(UnidData);
	const FString UnidTexts = JoinVisibleTexts(Card);
	TestTrue("Unidentified card shows 'Properties ???'", UnidTexts.Contains(TEXT("Properties ???")));
	TestTrue("Unidentified card shows Mage Tower note", UnidTexts.Contains(TEXT("Mage Tower")));
	TestFalse("Unidentified card hides true affixes", UnidTexts.Contains(TEXT("+20 Max Health")));

	// #242 folds on UMordecaiInventoryWidget: 8/8 filter padding + centered ListEmptyTag inside ListAreaOverlay
	UMordecaiInventoryWidget* Inv = Env.MakeWidget<UMordecaiInventoryWidget>();
	TestNotNull("inventory widget created", Inv);
	if (Inv && Inv->WidgetTree)
	{
		UWrapBox* FilterWrap = Inv->WidgetTree->FindWidget<UWrapBox>(TEXT("FilterBar"));
		TestNotNull("FilterBar is WrapBox", FilterWrap);
		if (FilterWrap)
		{
			TestEqual("FilterBar InnerSlotPadding is 8/8 (#242)", FilterWrap->GetInnerSlotPadding(), FVector2D(8.f, 8.f));
		}
		UOverlay* ListAreaOverlay = Inv->WidgetTree->FindWidget<UOverlay>(TEXT("ListAreaOverlay"));
		UBorder* ListEmptyTag = Inv->WidgetTree->FindWidget<UBorder>(TEXT("ListEmptyTag"));
		TestNotNull("ListAreaOverlay hosts ItemListBox and centered ListEmptyTag (#242)", ListAreaOverlay);
		if (ListAreaOverlay && ListEmptyTag)
		{
			TestEqual("ListEmptyTag parent is ListAreaOverlay", ListEmptyTag->GetParent(), static_cast<UPanelWidget*>(ListAreaOverlay));
		}
	}

	return true;
}

// ===========================================================================
// 4. Mordecai.UI.SpellCard.AvailableDataOnly (AC-109.4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_SpellCard_AvailableDataOnly,
	"Mordecai.UI.SpellCard.AvailableDataOnly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_SpellCard_AvailableDataOnly::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiMenuAuxiliariesTestHelpers;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled test env", Env.SetupWithController()))
	{
		return true;
	}

	UMordecaiSpellCardWidget* Card = Env.MakeWidget<UMordecaiSpellCardWidget>();
	TestNotNull("spell card created", Card);
	if (!Card || !Card->WidgetTree)
	{
		return true;
	}

	TestFalse("SpellCard is not focusable", Card->IsFocusable());

	// All documented named parts exist
	TestNotNull("SpellBand exists", Card->WidgetTree->FindWidget<UBorder>(TEXT("SpellBand")));
	TestNotNull("CostPips exists", Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("CostPips")));
	TestNotNull("SpellBandText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("SpellBandText")));
	TestNotNull("SpellIcon exists", Card->WidgetTree->FindWidget<UImage>(TEXT("SpellIcon")));
	TestNotNull("SpellNameText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("SpellNameText")));
	TestNotNull("SpellRoleText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("SpellRoleText")));
	TestNotNull("StatList exists", Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("StatList")));
	TestNotNull("EffectList exists", Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("EffectList")));
	TestNotNull("DescriptionText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("DescriptionText")));

	// Projectile spell with BasePower > 0
	UMordecaiSpellDataAsset* Fireball = NewObject<UMordecaiSpellDataAsset>();
	Fireball->SpellId = TEXT("Fireball");
	Fireball->DisplayName = FText::FromString(TEXT("Fireball"));
	Fireball->SpellPointCost = 4;
	Fireball->WindupTime = 0.2f;
	Fireball->CastTime = 0.2f;
	Fireball->CooldownDuration = 2.0f;
	Fireball->TargetingType = EMordecaiSpellTargetingType::Projectile;
	Fireball->Range = 1800.f;
	Fireball->MovementPolicy = EMordecaiMovementPolicy::SlowWhileCasting;
	Fireball->BasePower = 35.f;
	Fireball->bInterruptible = true;

	Card->SetSpellData(Fireball);

	UTextBlock* NameText = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("SpellNameText"));
	UTextBlock* RoleText = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("SpellRoleText"));
	UTextBlock* DescText = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("DescriptionText"));
	UImage* IconImg = Card->WidgetTree->FindWidget<UImage>(TEXT("SpellIcon"));
	UHorizontalBox* CostPips = Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("CostPips"));

	if (NameText)
	{
		TestEqual("SpellNameText matches DisplayName", NameText->GetText().ToString(), FString(TEXT("Fireball")));
	}
	if (RoleText)
	{
		TestEqual("SpellRoleText falls back to 'Spell' (PM call)", RoleText->GetText().ToString(), FString(TEXT("Spell")));
	}
	if (DescText)
	{
		TestTrue("DescriptionText is collapsed (no Description field on SpellDataAsset)",
			DescText->GetVisibility() == ESlateVisibility::Collapsed);
	}
	if (IconImg)
	{
		TestTrue("SpellIcon is collapsed (no Icon field on SpellDataAsset)",
			IconImg->GetVisibility() == ESlateVisibility::Collapsed);
	}
	if (CostPips)
	{
		TestEqual("CostPips renders 4 pips for 4 SP", CostPips->GetChildrenCount(), 4);
	}

	const FString Texts = JoinVisibleTexts(Card);
	TestTrue("Shows SpellPointCost", Texts.Contains(TEXT("4 SP")));
	TestTrue("Shows CooldownDuration", Texts.Contains(TEXT("2.0 s")));
	TestTrue("Shows BasePower", Texts.Contains(TEXT("35")));
	TestTrue("Shows Range in meters (1800 uu = 18.0 m)", Texts.Contains(TEXT("18.0 m")));

	// Self-targeted buff spell with BasePower == 0: omits BasePower & Range, shows BuffDuration
	UMordecaiSpellDataAsset* StoneSkin = NewObject<UMordecaiSpellDataAsset>();
	StoneSkin->SpellId = TEXT("StoneSkin");
	StoneSkin->DisplayName = FText::FromString(TEXT("Stone Skin"));
	StoneSkin->SpellPointCost = 5;
	StoneSkin->WindupTime = 0.f;
	StoneSkin->CastTime = 0.f;
	StoneSkin->CooldownDuration = 15.0f;
	StoneSkin->TargetingType = EMordecaiSpellTargetingType::Self;
	StoneSkin->Range = 0.f;
	StoneSkin->BasePower = 0.f;
	StoneSkin->BuffDuration = 10.0f;

	Card->SetSpellData(StoneSkin);
	const FString SelfTexts = JoinVisibleTexts(Card);
	TestTrue("Instant cast displays 'Instant'", SelfTexts.Contains(TEXT("Instant")));
	TestTrue("BuffDuration displayed", SelfTexts.Contains(TEXT("10.0 s")));
	TestFalse("Zero BasePower row omitted", SelfTexts.Contains(TEXT("Base Power")));

	return true;
}

// ===========================================================================
// 5. Mordecai.UI.StatusTooltip.SharesDisplayData (AC-109.5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_StatusTooltip_SharesDisplayData,
	"Mordecai.UI.StatusTooltip.SharesDisplayData",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_StatusTooltip_SharesDisplayData::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiMenuAuxiliariesTestHelpers;

	FRecoveryControlledTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownWithController(); };
	if (!TestTrue("controlled test env", Env.SetupWithController()))
	{
		return true;
	}

	UMordecaiStatusTooltipWidget* Tooltip = Env.MakeWidget<UMordecaiStatusTooltipWidget>();
	TestNotNull("status tooltip created", Tooltip);
	if (!Tooltip || !Tooltip->WidgetTree)
	{
		return true;
	}

	TestFalse("StatusTooltip is not focusable", Tooltip->IsFocusable());

	// All documented named parts exist
	TestNotNull("TooltipGlyph exists", Tooltip->WidgetTree->FindWidget<UImage>(TEXT("TooltipGlyph")));
	TestNotNull("TooltipNameText exists", Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TooltipNameText")));
	TestNotNull("TooltipKindText exists", Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TooltipKindText")));
	TestNotNull("TaglineText exists", Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TaglineText")));
	TestNotNull("TimeLeftText exists", Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TimeLeftText")));
	TestNotNull("StackPips exists", Tooltip->WidgetTree->FindWidget<UHorizontalBox>(TEXT("StackPips")));
	TestNotNull("CounterplayText exists", Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("CounterplayText")));

	// Bleeding: reads exact shared DisplayName, shows remaining duration, collapses Tagline & Counterplay ("X sec" must NOT ship)
	const FMordecaiStatusDisplayData* BleedingRow = FindStatusEffectDisplayData(MordecaiGameplayTags::Status_Bleeding);
	TestNotNull("Shared Bleeding display data exists", BleedingRow);
	Tooltip->SetStatus(MordecaiGameplayTags::Status_Bleeding, 4.2f, 0);

	UTextBlock* NameText = Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TooltipNameText"));
	UTextBlock* KindText = Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TooltipKindText"));
	UTextBlock* TaglineText = Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TaglineText"));
	UTextBlock* TimeLeftText = Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("TimeLeftText"));
	UTextBlock* CounterplayText = Tooltip->WidgetTree->FindWidget<UTextBlock>(TEXT("CounterplayText"));

	TestFalse("Bleeding is Debuff polarity", Tooltip->IsBuffPolarity());
	if (NameText && BleedingRow)
	{
		TestEqual("Tooltip DisplayName matches shared StatusChip DisplayName",
			NameText->GetText().ToString(), BleedingRow->DisplayName.ToString());
	}
	if (KindText)
	{
		TestEqual("Bleeding kind line", KindText->GetText().ToString(), FString(TEXT("Debuff · Damage over time")));
	}
	if (TimeLeftText)
	{
		TestTrue("Shows remaining duration", TimeLeftText->GetText().ToString().Contains(TEXT("4.2 s")));
	}
	if (TaglineText)
	{
		TestTrue("TaglineText collapsed when no approved codex data (PM call)",
			TaglineText->GetVisibility() == ESlateVisibility::Collapsed);
	}
	if (CounterplayText)
	{
		TestTrue("CounterplayText collapsed (no 'X sec' placeholder, PM call)",
			CounterplayText->GetVisibility() == ESlateVisibility::Collapsed);
	}
	const FString BleedingTexts = JoinVisibleTexts(Tooltip);
	TestFalse("Bleeding tooltip never ships 'X sec'", BleedingTexts.Contains(TEXT("X sec")));

	// Frostbitten: shows stack pips (MaxVisibleStacks == 4)
	Tooltip->SetStatus(MordecaiGameplayTags::Status_Frostbitten, 3.5f, 2);
	UHorizontalBox* StackPips = Tooltip->WidgetTree->FindWidget<UHorizontalBox>(TEXT("StackPips"));
	if (StackPips)
	{
		TestTrue("StackPips visible for stacked Frostbitten", StackPips->GetVisibility() != ESlateVisibility::Collapsed);
		TestEqual("StackPips shows 4 max stack slots for Frostbitten", StackPips->GetChildrenCount(), 4);
	}

	// StoneSkin: Buff polarity uses Enamel ground + Ink text
	const FMordecaiStatusDisplayData* StoneSkinRow = FindStatusEffectDisplayData(MordecaiGameplayTags::Status_StoneSkin);
	Tooltip->SetStatus(MordecaiGameplayTags::Status_StoneSkin, 9.0f, 0);
	TestTrue("StoneSkin is Buff polarity", Tooltip->IsBuffPolarity());
	if (NameText && StoneSkinRow)
	{
		TestEqual("StoneSkin DisplayName matches shared source",
			NameText->GetText().ToString(), StoneSkinRow->DisplayName.ToString());
		const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
		TestTrue("Buff name text uses Ink on Enamel ground",
			ColorsClose(NameText->GetColorAndOpacity().GetSpecifiedColor(), Diorama.Ink));
	}
	if (KindText)
	{
		TestEqual("StoneSkin kind line", KindText->GetText().ToString(), FString(TEXT("Buff")));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
