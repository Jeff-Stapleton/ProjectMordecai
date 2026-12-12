// Project Mordecai — Tin Tally Death, Dialog, Cards, and Status Details (US-109)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "CommonButtonBase.h"
#include "CommonInputModeTypes.h"
#include "CommonInputSubsystem.h"
#include "CommonRichTextBlock.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/DynamicEntryBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WrapBox.h"
#include "Containers/Ticker.h"
#include "Engine/DataTable.h"
#include "Engine/LocalPlayer.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Messaging/CommonGameDialog.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"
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
#include "NativeGameplayTags.h"
#include "Subsystems/SubsystemCollection.h"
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

	bool IsWidgetHidden(const UWidget* Widget)
	{
		if (!Widget)
		{
			return true;
		}
		const ESlateVisibility Vis = Widget->GetVisibility();
		return Vis == ESlateVisibility::Collapsed || Vis == ESlateVisibility::Hidden;
	}

	bool IsEffectivelyVisible(const UWidget* Widget)
	{
		const UWidget* Cur = Widget;
		while (Cur)
		{
			if (IsWidgetHidden(Cur))
			{
				return false;
			}
			Cur = Cur->GetParent();
		}
		return Widget != nullptr;
	}

	void CollectTextsRecursiveImpl(const UUserWidget* Widget, bool bIncludeHidden, TArray<FString>& Out)
	{
		if (!Widget || !Widget->WidgetTree)
		{
			return;
		}
		Widget->WidgetTree->ForEachWidget([bIncludeHidden, &Out](UWidget* Child)
		{
			if (!Child)
			{
				return;
			}
			if (!bIncludeHidden && !IsEffectivelyVisible(Child))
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
			else if (const UCommonRichTextBlock* Rich = Cast<UCommonRichTextBlock>(Child))
			{
				const FString S = Rich->GetText().ToString();
				if (!S.IsEmpty())
				{
					Out.Add(S);
				}
			}
			else if (const UUserWidget* Nested = Cast<UUserWidget>(Child))
			{
				CollectTextsRecursiveImpl(Nested, bIncludeHidden, Out);
			}
		});
	}

	TArray<FString> CollectVisibleTexts(const UUserWidget* Widget)
	{
		TArray<FString> Out;
		CollectTextsRecursiveImpl(Widget, /*bIncludeHidden=*/false, Out);
		return Out;
	}

	FString JoinVisibleTexts(const UUserWidget* Widget)
	{
		return FString::Join(CollectVisibleTexts(Widget), TEXT(" | "));
	}

	void CollectButtonsRecursiveImpl(const UUserWidget* Widget, TArray<const UWidget*>& OutButtons)
	{
		if (!Widget || !Widget->WidgetTree)
		{
			return;
		}
		Widget->WidgetTree->ForEachWidget([&OutButtons](UWidget* Child)
		{
			if (!Child)
			{
				return;
			}
			if (Cast<UMordecaiDialogButton>(Child) || Cast<UCommonButtonBase>(Child) || Cast<UButton>(Child))
			{
				OutButtons.Add(Child);
			}
			if (const UUserWidget* Nested = Cast<UUserWidget>(Child))
			{
				CollectButtonsRecursiveImpl(Nested, OutButtons);
			}
		});
	}

	TArray<const UWidget*> CollectAllButtonsRecursive(const UUserWidget* Widget)
	{
		TArray<const UWidget*> Out;
		CollectButtonsRecursiveImpl(Widget, Out);
		return Out;
	}

	FString ExtractButtonLabel(const UWidget* ButtonWidget)
	{
		if (const UMordecaiDialogButton* DlgBtn = Cast<UMordecaiDialogButton>(ButtonWidget))
		{
			return DlgBtn->GetButtonText().ToString();
		}
		if (const UUserWidget* UserBtn = Cast<UUserWidget>(ButtonWidget))
		{
			TArray<FString> Texts;
			CollectTextsRecursiveImpl(UserBtn, /*bIncludeHidden=*/true, Texts);
			return FString::Join(Texts, TEXT(" "));
		}
		if (const UButton* RawBtn = Cast<UButton>(ButtonWidget))
		{
			if (const UTextBlock* Txt = Cast<UTextBlock>(RawBtn->GetContent()))
			{
				return Txt->GetText().ToString();
			}
		}
		return FString();
	}

	bool IsAncestorOf(const UWidget* PotentialAncestor, const UWidget* Child)
	{
		if (!PotentialAncestor || !Child)
		{
			return false;
		}
		const UWidget* Cur = Child->GetParent();
		while (Cur)
		{
			if (Cur == PotentialAncestor)
			{
				return true;
			}
			Cur = Cur->GetParent();
		}
		return false;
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

	// Round-2 item #7: true circular progress ring widget (no per-tick UBorder brush rebuild)
	UWidget* CountdownRing = Screen->WidgetTree->FindWidget(TEXT("CountdownRing"));
	UBorder* LegacyProgressBorder = Screen->WidgetTree->FindWidget<UBorder>(TEXT("CountdownRingProgress"));
	TestNotNull("Circular progress ring CountdownRing exists", CountdownRing);
	TestNull("Legacy static UBorder CountdownRingProgress removed", LegacyProgressBorder);

	Screen->TickCountdown(1.5f);
	TestTrue("Countdown progress tracks remaining/RespawnDelay (~0.5)",
		FMath::IsNearlyEqual(Screen->GetCountdownProgress(), 0.5f, 0.01f));
	TestEqual("Countdown text updates to ceiling integer '2'",
		CountdownText ? CountdownText->GetText().ToString() : FString(), FString(TEXT("2")));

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
	// Round-2 item #7: Divider is 2px rim at 50% alpha; KillCountText uses Colors.Text per README
	if (Divider)
	{
		FLinearColor ExpectedDivider = Diorama.Rim;
		ExpectedDivider.A = 0.5f;
		TestTrue("Diorama DeathDivider uses Rim at 50% alpha",
			ColorsClose(Divider->GetBrushColor(), ExpectedDivider));
	}
	if (KillCountText)
	{
		TestTrue("Diorama KillCountText uses Colors.Text per README",
			ColorsClose(KillCountText->GetColorAndOpacity().GetSpecifiedColor(), Diorama.Text));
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
		if (Divider)
		{
			FLinearColor ExpectedHcDivider = HC.Rim;
			ExpectedHcDivider.A = 0.5f;
			TestTrue("HighContrast DeathDivider uses Rim at 50% alpha",
				ColorsClose(Divider->GetBrushColor(), ExpectedHcDivider));
		}
		if (KillCountText)
		{
			TestTrue("HighContrast KillCountText uses Colors.Text",
				ColorsClose(KillCountText->GetColorAndOpacity().GetSpecifiedColor(), HC.Text));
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

	UCommonTextBlock* TitleWidget = Dialog->WidgetTree->FindWidget<UCommonTextBlock>(TEXT("Text_Title"));
	UCommonRichTextBlock* BodyWidget = Dialog->WidgetTree->FindWidget<UCommonRichTextBlock>(TEXT("RichText_Description"));
	UDynamicEntryBox* ButtonsBox = Dialog->WidgetTree->FindWidget<UDynamicEntryBox>(TEXT("EntryBox_Buttons"));
	UCommonBorder* TapZone = Dialog->WidgetTree->FindWidget<UCommonBorder>(TEXT("Border_TapToCloseZone"));
	UOverlay* PlateOverlay = Dialog->WidgetTree->FindWidget<UOverlay>(TEXT("DialogPlateOverlay"));
	TestNotNull("Preserves Text_Title", TitleWidget);
	TestNotNull("Preserves RichText_Description", BodyWidget);
	TestNotNull("Preserves EntryBox_Buttons", ButtonsBox);
	TestNotNull("Preserves Border_TapToCloseZone", TapZone);

	// Round-2 item #10: Border_TapToCloseZone is a background sibling of the plate, NOT an ancestor
	TestFalse("Border_TapToCloseZone is a sibling behind DialogPlateOverlay (plate clicks do not cancel)",
		IsAncestorOf(TapZone, PlateOverlay));

	// Round-2 item #10: Bind CancelAction on Cancelled button actions
	if (FStructProperty* CancelProp = CastField<FStructProperty>(
		UMordecaiConfirmationDialog::StaticClass()->FindPropertyByName(TEXT("CancelAction"))))
	{
		UDataTable* DummyTable = NewObject<UDataTable>(GetTransientPackage());
		FDataTableRowHandle Handle;
		Handle.DataTable = DummyTable;
		Handle.RowName = FName(TEXT("TestCancelRow"));
		CancelProp->CopyCompleteValue(CancelProp->ContainerPtrToValuePtr<void>(Dialog), &Handle);
	}

	UCommonGameDialogDescriptor* Desc = NewObject<UCommonGameDialogDescriptor>();
	Desc->Header = FText::FromString(TEXT("Quit the run?"));
	Desc->Body = FText::FromString(TEXT("Unsaved progress will be lost."));
	FConfirmationDialogAction ConfirmAction;
	ConfirmAction.Result = ECommonMessagingResult::Confirmed;
	ConfirmAction.OptionalDisplayText = FText::FromString(TEXT("Quit"));
	FConfirmationDialogAction CancelBtnAction;
	CancelBtnAction.Result = ECommonMessagingResult::Cancelled;
	CancelBtnAction.OptionalDisplayText = FText::FromString(TEXT("Stay"));
	Desc->ButtonActions = { ConfirmAction, CancelBtnAction };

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

		// Verify CancelAction was bound to the Cancelled button (item #10)
		FDataTableRowHandle BoundAction;
		const bool bHasBoundAction = Buttons[1]->GetInputAction(BoundAction);
		TestTrue("Cancelled button binds CancelAction row handle", bHasBoundAction && BoundAction.RowName == FName(TEXT("TestCancelRow")));
	}

	// Round-2 item #10: Hint bar copy matches Dialog README ("Move" / "Select", not "Confirm" / "Back")
	// Round-3 item #7: Hint bar lives INSIDE the dialog plate's footer hint bar (descendant of DialogPlateOverlay)
	if (UHorizontalBox* HintBar = Dialog->WidgetTree->FindWidget<UHorizontalBox>(TEXT("DialogHintBar")))
	{
		TestTrue("DialogHintBar is inside DialogPlateOverlay footer (not outside below plate)",
			IsAncestorOf(PlateOverlay, HintBar));
		TArray<FString> HintTexts;
		for (int32 i = 0; i < HintBar->GetChildrenCount(); ++i)
		{
			if (const UTextBlock* Txt = Cast<UTextBlock>(HintBar->GetChildAt(i)))
			{
				HintTexts.Add(Txt->GetText().ToString());
			}
		}
		const FString JoinedHints = FString::Join(HintTexts, TEXT(" | "));
		TestTrue("Dialog hint bar shows 'Move'", HintTexts.Contains(TEXT("Move")));
		TestTrue("Dialog hint bar shows 'Select'", HintTexts.Contains(TEXT("Select")));
		TestFalse("Dialog hint bar does not use legacy 'Confirm' copy", HintTexts.Contains(TEXT("Confirm")));
		TestFalse("Dialog hint bar does not use legacy 'Back' copy", HintTexts.Contains(TEXT("Back")));
	}

	// Safe cancel returns Cancelled
	Dialog->TriggerSafeCancel();
	TestEqual("Safe cancel invokes Cancelled result", ReceivedResult, ECommonMessagingResult::Cancelled);

	// Round-3 item #6: EntryBox_Buttons Reset lambda clears triggering input action so a pooled
	// button that was previously Cancelled does NOT retain CancelAction when reused as Confirmed.
	{
		UCommonGameDialogDescriptor* SingleCancelDesc = NewObject<UCommonGameDialogDescriptor>();
		SingleCancelDesc->Header = FText::FromString(TEXT("First Dialog"));
		FConfirmationDialogAction OnlyCancel;
		OnlyCancel.Result = ECommonMessagingResult::Cancelled;
		OnlyCancel.OptionalDisplayText = FText::FromString(TEXT("Stay"));
		SingleCancelDesc->ButtonActions = { OnlyCancel };
		Dialog->SetupDialog(SingleCancelDesc, FCommonMessagingResultDelegate());

		const TArray<UMordecaiDialogButton*> FirstBtns = Dialog->GetOrderedButtons();
		TestEqual("First pooled dialog has 1 button", FirstBtns.Num(), 1);
		if (FirstBtns.Num() == 1)
		{
			FDataTableRowHandle FirstBound;
			TestTrue("First pooled Cancelled button binds CancelAction",
				FirstBtns[0]->GetInputAction(FirstBound) && FirstBound.RowName == FName(TEXT("TestCancelRow")));
		}

		// Re-setup the SAME dialog with Confirmed (left) + Declined (right); pooled button #0 is reused for Confirmed
		UCommonGameDialogDescriptor* ReusedDesc = NewObject<UCommonGameDialogDescriptor>();
		ReusedDesc->Header = FText::FromString(TEXT("Reused Dialog"));
		FConfirmationDialogAction ReuseConfirm;
		ReuseConfirm.Result = ECommonMessagingResult::Confirmed;
		ReuseConfirm.OptionalDisplayText = FText::FromString(TEXT("Quit"));
		FConfirmationDialogAction ReuseDecline;
		ReuseDecline.Result = ECommonMessagingResult::Declined;
		ReuseDecline.OptionalDisplayText = FText::FromString(TEXT("Stay"));
		ReusedDesc->ButtonActions = { ReuseConfirm, ReuseDecline };
		Dialog->SetupDialog(ReusedDesc, FCommonMessagingResultDelegate());

		const TArray<UMordecaiDialogButton*> ReusedBtns = Dialog->GetOrderedButtons();
		TestEqual("Reused dialog has 2 buttons", ReusedBtns.Num(), 2);
		if (ReusedBtns.Num() == 2)
		{
			FDataTableRowHandle StaleAction;
			const bool bStillBound = ReusedBtns[0]->GetInputAction(StaleAction);
			TestFalse("Pooled Confirmed button clears stale CancelAction on EntryBox_Buttons Reset",
				bStillBound && !StaleAction.IsNull());
		}
	}

	// Round-3 item #7: Empty ButtonActions fallback OK button is styled primary and shows Back keycap
	{
		UMordecaiConfirmationDialog* FallbackDialog = Env.MakeWidget<UMordecaiConfirmationDialog>();
		TestNotNull("fallback dialog created", FallbackDialog);
		if (FallbackDialog && FallbackDialog->WidgetTree)
		{
			UCommonGameDialogDescriptor* EmptyActionsDesc = NewObject<UCommonGameDialogDescriptor>();
			EmptyActionsDesc->Header = FText::FromString(TEXT("Notice"));
			EmptyActionsDesc->Body = FText::FromString(TEXT("No actions provided."));
			FallbackDialog->SetupDialog(EmptyActionsDesc, FCommonMessagingResultDelegate());
			const TArray<UMordecaiDialogButton*> FallbackBtns = FallbackDialog->GetOrderedButtons();
			TestEqual("Empty ButtonActions creates 1 fallback OK button", FallbackBtns.Num(), 1);
			if (FallbackBtns.Num() == 1)
			{
				TestTrue("Fallback OK button is styled primary", FallbackBtns[0]->IsPrimaryStyle());
				UWidget* LeadingCap = FallbackBtns[0]->WidgetTree ? FallbackBtns[0]->WidgetTree->FindWidget(TEXT("LeadingKeycap")) : nullptr;
				TestTrue("Fallback OK single-button dialog shows Back keycap",
					LeadingCap != nullptr && LeadingCap->GetVisibility() != ESlateVisibility::Collapsed);
			}
		}
	}

	// Round-2 item #10: Non-error confirmation with EMPTY body collapses body (no "Something went wrong.")
	UMordecaiConfirmationDialog* EmptyBodyConfirm = Env.MakeWidget<UMordecaiConfirmationDialog>();
	TestNotNull("empty-body confirmation dialog created", EmptyBodyConfirm);
	if (EmptyBodyConfirm && EmptyBodyConfirm->WidgetTree)
	{
		UCommonGameDialogDescriptor* EmptyDesc = UCommonGameDialogDescriptor::CreateConfirmationYesNo(
			FText::FromString(TEXT("Exit Game")), FText::GetEmpty());
		EmptyBodyConfirm->SetupDialog(EmptyDesc, FCommonMessagingResultDelegate());
		TestTrue("Non-error confirmation with empty body keeps body empty (no error fallback)",
			EmptyBodyConfirm->GetDisplayedBody().IsEmpty());
		UCommonRichTextBlock* EmptyRich = EmptyBodyConfirm->WidgetTree->FindWidget<UCommonRichTextBlock>(TEXT("RichText_Description"));
		TestTrue("Non-error confirmation collapses empty RichText_Description",
			EmptyRich && EmptyRich->GetVisibility() == ESlateVisibility::Collapsed);
	}

	// Error dialog: empty body STILL uses exact PM-call fallback "Something went wrong."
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
		// Round-3 item #7: Single-button error dialog shows Back keycap per Dialog README one-button case
		const TArray<UMordecaiDialogButton*> ErrBtns = ErrorDialog->GetOrderedButtons();
		TestEqual("Error dialog has 1 button", ErrBtns.Num(), 1);
		if (ErrBtns.Num() == 1)
		{
			TestTrue("Single error dialog button is styled primary", ErrBtns[0]->IsPrimaryStyle());
			UWidget* ErrKeycap = ErrBtns[0]->WidgetTree ? ErrBtns[0]->WidgetTree->FindWidget(TEXT("LeadingKeycap")) : nullptr;
			TestTrue("Single-button error dialog shows leading Back keycap",
				ErrKeycap != nullptr && ErrKeycap->GetVisibility() != ESlateVisibility::Collapsed);
		}
	}

	// ControllerDisconnectedScreen: preserves HBox_SwitchUser & Button_ChangeUser, no "Continue" button
	// Round-2 item #3: descend recursively into UMordecaiDialogButton child widget trees to inspect every button label
	UMordecaiControllerDisconnectedScreen* DisconnectScreen = Env.MakeWidget<UMordecaiControllerDisconnectedScreen>();
	TestNotNull("controller disconnected screen created", DisconnectScreen);
	if (DisconnectScreen && DisconnectScreen->WidgetTree)
	{
		TestNotNull("Preserves HBox_SwitchUser", DisconnectScreen->GetSwitchUserBox());
		TestNotNull("Preserves Button_ChangeUser", DisconnectScreen->GetChangeUserButton());
		TestEqual("Controller disconnected title", DisconnectScreen->GetTitleText().ToString(), FString(TEXT("Controller disconnected")));
		TestEqual("Controller disconnected body", DisconnectScreen->GetBodyText().ToString(), FString(TEXT("Reconnect it to keep playing.")));

		const TArray<const UWidget*> DisconnectButtons = CollectAllButtonsRecursive(DisconnectScreen);
		TestTrue("Recursive button walker descends into Button_ChangeUser", DisconnectButtons.Num() >= 1);
		bool bFoundChangeUser = false;
		for (const UWidget* Btn : DisconnectButtons)
		{
			const FString Label = ExtractButtonLabel(Btn);
			TestFalse(FString::Printf(TEXT("Button '%s' must not be a Continue button"), *Label),
				Label.Contains(TEXT("Continue")));
			if (Label.Equals(TEXT("Change User"), ESearchCase::IgnoreCase))
			{
				bFoundChangeUser = true;
			}
		}
		TestTrue("Recursive button walker found 'Change User' label inside UMordecaiDialogButton", bFoundChangeUser);
	}

	// Round-2 item #2: ControllerDisconnectSubsystem Initialize + dependency + deferred layout push + remaining-gamepad scan
	UMordecaiRecoveryTestLayout* TestLayout = Env.MakeWidget<UMordecaiRecoveryTestLayout>();
	TestNotNull("test modal layout created", TestLayout);
	UCommonActivatableWidgetContainerBase* ModalStack = nullptr;
	if (TestLayout)
	{
		ModalStack = TestLayout->AddTestLayer(FGameplayTag::RequestGameplayTag(FName(TEXT("UI.Layer.Modal")), false));
		TestNotNull("UI.Layer.Modal stack registered on test layout", ModalStack);
	}

	if (Env.LocalPlayer && TestLayout)
	{
		Env.LocalPlayer->PlayerAdded(nullptr, FPlatformMisc::GetPlatformUserForUserIndex(0));
		ON_SCOPE_EXIT { Env.LocalPlayer->PlayerRemoved(); };

		UMordecaiControllerDisconnectSubsystem* DisconnectSub =
			Env.LocalPlayer->GetSubsystem<UMordecaiControllerDisconnectSubsystem>();
		UCommonInputSubsystem* CommonInput =
			Env.LocalPlayer->GetSubsystem<UCommonInputSubsystem>();
		TestNotNull("ControllerDisconnectSubsystem initialized via LocalPlayer::PlayerAdded", DisconnectSub);
		TestNotNull("UCommonInputSubsystem dependency initialized via InitializeDependency", CommonInput);

		if (DisconnectSub && CommonInput)
		{
			// Isolate steps 1-3 from any real physical gamepad attached to the host machine.
			DisconnectSub->SetHardwareIdentifierResolverForTest([](FInputDeviceId)
			{
				return FHardwareDeviceIdentifier::Invalid;
			});
			ON_SCOPE_EXIT { DisconnectSub->SetHardwareIdentifierResolverForTest(nullptr); };

			// 1. Without a layout, disconnect must NOT report IsDisconnectScreenShown() == true
			DisconnectSub->SetLayoutOverrideForTest(nullptr);
			CommonInput->OnInputMethodChangedNative.Broadcast(ECommonInputType::Gamepad);
			IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Broadcast(
				EInputDeviceConnectionState::Disconnected,
				Env.LocalPlayer->GetPlatformUserId(),
				FInputDeviceId::CreateFromInternalId(99));
			TestFalse("Disconnect without ready layout does not falsely report screen shown",
				DisconnectSub->IsDisconnectScreenShown());

			// 2. Once layout becomes ready, FTSTicker retry (NOT a second input-method broadcast) pushes widget on UI.Layer.Modal
			DisconnectSub->SetLayoutOverrideForTest(TestLayout);
			FTSTicker::GetCoreTicker().Tick(0.016f);
			TestTrue("Deferred disconnect pushes screen via FTSTicker retry once layout is ready",
				DisconnectSub->IsDisconnectScreenShown() && DisconnectSub->GetActiveScreen() != nullptr);

			// 3. Keyboard/mouse input through real OnInputMethodChangedNative delegate dismisses screen
			CommonInput->OnInputMethodChangedNative.Broadcast(ECommonInputType::MouseAndKeyboard);
			TestFalse("Real KBM OnInputMethodChangedNative delegate dismisses disconnect screen",
				DisconnectSub->IsDisconnectScreenShown());

			// 4. Round-3 item #1: Remaining-gamepad scan returning true suppresses disconnect screen
			IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
			const FPlatformUserId LocalUserId = Env.LocalPlayer->GetPlatformUserId();
			const FInputDeviceId RemainingPad = Mapper.AllocateNewInputDeviceId();
			DisconnectSub->SetHardwareIdentifierResolverForTest([RemainingPad](FInputDeviceId Id)
			{
				return Id == RemainingPad ? FHardwareDeviceIdentifier::DefaultGamepad : FHardwareDeviceIdentifier::Invalid;
			});
			ON_SCOPE_EXIT
			{
				DisconnectSub->SetHardwareIdentifierResolverForTest(nullptr);
				Mapper.Internal_MapInputDeviceToUser(RemainingPad, LocalUserId, EInputDeviceConnectionState::Disconnected);
			};

			CommonInput->OnInputMethodChangedNative.Broadcast(ECommonInputType::Gamepad);
			Mapper.Internal_MapInputDeviceToUser(RemainingPad, LocalUserId, EInputDeviceConnectionState::Connected);
			Mapper.GetOnInputDeviceConnectionChange().Broadcast(
				EInputDeviceConnectionState::Disconnected,
				LocalUserId,
				FInputDeviceId::CreateFromInternalId(101));
			TestFalse("Remaining connected gamepad in mapper scan suppresses disconnect screen",
				DisconnectSub->IsDisconnectScreenShown());

			// 5. Disconnecting that remaining gamepad causes scan to return false and pushes screen immediately
			Mapper.Internal_MapInputDeviceToUser(RemainingPad, LocalUserId, EInputDeviceConnectionState::Disconnected);
			TestTrue("Disconnecting last connected gamepad pushes screen via remaining-gamepad scan",
				DisconnectSub->IsDisconnectScreenShown() && DisconnectSub->GetActiveScreen() != nullptr);

			// 6. Round-3 item #5: Real Connected delegate with NO hardware identifier hides the disconnect screen
			DisconnectSub->SetHardwareIdentifierResolverForTest(nullptr);
			Mapper.GetOnInputDeviceConnectionChange().Broadcast(
				EInputDeviceConnectionState::Connected,
				LocalUserId,
				FInputDeviceId::CreateFromInternalId(102));
			TestFalse("Real Connected delegate with no hardware identifier dismisses disconnect screen",
				DisconnectSub->IsDisconnectScreenShown());
		}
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

	// Round-2 item #8: no stray left-edge mid-card grommet layers on enamel card
	TestNull("ItemCard has no stray mid-card GrommetInk layer",
		Card->WidgetTree->FindWidget(TEXT("ItemCardTagOverlay_GrommetInk")));
	TestNull("ItemCard has no stray mid-card GrommetShade layer",
		Card->WidgetTree->FindWidget(TEXT("ItemCardTagOverlay_GrommetShade")));
	TestNull("ItemCard has no stray mid-card GrommetWell layer",
		Card->WidgetTree->FindWidget(TEXT("ItemCardTagOverlay_GrommetWell")));

	// All documented named parts exist
	TestNotNull("RarityBand exists", Card->WidgetTree->FindWidget<UBorder>(TEXT("RarityBand")));
	TestNotNull("RarityBandText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("RarityBandText")));
	TestNotNull("RarityBadge exists", Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("RarityBadge")));
	TestNotNull("ItemNameText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("ItemNameText")));
	TestNotNull("ItemTypeText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("ItemTypeText")));
	TestNotNull("UnidentifiedNote exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("UnidentifiedNote")));
	TestNotNull("UnidentifiedNoteRow exists (bordered note row with icon)", Card->WidgetTree->FindWidget<UBorder>(TEXT("UnidentifiedNoteRow")));
	TestNotNull("UnidentifiedNoteIcon exists", Card->WidgetTree->FindWidget<UImage>(TEXT("UnidentifiedNoteIcon")));
	TestNotNull("StatList exists", Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("StatList")));
	TestNotNull("EffectList exists", Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("EffectList")));
	TestNotNull("DescriptionText exists", Card->WidgetTree->FindWidget<UTextBlock>(TEXT("DescriptionText")));
	TestNotNull("ActionBar exists", Card->WidgetTree->FindWidget<UHorizontalBox>(TEXT("ActionBar")));

	// Round-2 item #5 (PM CALL): Rarity words match ItemCard README colour words
	TestEqual("Common display word", UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity::Common).ToString(), FString(TEXT("Common")));
	TestEqual("Green display word", UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity::Green).ToString(), FString(TEXT("Green")));
	TestEqual("Blue display word", UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity::Blue).ToString(), FString(TEXT("Blue")));
	TestEqual("Purple display word", UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity::Purple).ToString(), FString(TEXT("Purple")));
	TestEqual("Red display word", UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity::Red).ToString(), FString(TEXT("Red")));
	TestEqual("Gold display word", UMordecaiItemCardWidget::GetRarityDisplayName(EMordecaiItemRarity::Gold).ToString(), FString(TEXT("Gold")));

	// Rarity badge stroke counts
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
		// Item #5: upper-cased colour word + subtype ("BLUE · Longsword"), subtype NOT upper-cased
		TestEqual("RarityBandText formats 'BLUE · Longsword'",
			RarityBandText->GetText().ToString(), FString(TEXT("BLUE · Longsword")));
		TestEqual("RarityBandText does not force ToUpper on subtype",
			RarityBandText->GetTextTransformPolicy(), ETextTransformPolicy::None);
	}
	if (ItemNameText)
	{
		TestEqual("ItemNameText matches DisplayName", ItemNameText->GetText().ToString(), FString(TEXT("Cinder Longsword")));
		TestFalse("Equipped state never uses [equipped] bracket text",
			ItemNameText->GetText().ToString().Contains(TEXT("[equipped]")));
	}
	TestTrue("Equipped pill is visible when equipped",
		EquippedPill && EquippedPill->GetVisibility() != ESlateVisibility::Collapsed);

	// Round-2 item #3: direct ActionBar visibility/children + recursive button check (no buggy string Contains)
	TestTrue("Blocked Equip/Use ActionBar is collapsed AND has 0 children (D24/N22)",
		ActionBar != nullptr && ActionBar->GetVisibility() == ESlateVisibility::Collapsed && ActionBar->GetChildrenCount() == 0);
	TestEqual("ItemCard contains zero interactive button widgets",
		CollectAllButtonsRecursive(Card).Num(), 0);
	const TArray<FString> CardTextList = CollectVisibleTexts(Card);
	for (const FString& Token : CardTextList)
	{
		const FString Trimmed = Token.TrimStartAndEnd();
		TestFalse("No standalone 'Equip' text on ItemCard", Trimmed.Equals(TEXT("Equip"), ESearchCase::IgnoreCase));
		TestFalse("No standalone 'Use' text on ItemCard", Trimmed.Equals(TEXT("Use"), ESearchCase::IgnoreCase));
	}

	// Comparison delta redundancy + Round-2 item #8: filled DeltaUp/DeltaDown pills with Ink text
	const FString CardTexts = FString::Join(CardTextList, TEXT(" | "));
	TestTrue("Better comparison stat shows '+' sign", CardTexts.Contains(TEXT("+")));
	TestTrue("Worse comparison stat shows '-' sign", CardTexts.Contains(TEXT("-")));

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UVerticalBox* StatList = Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("StatList"));
	bool bFoundFilledUpPill = false;
	bool bFoundFilledDownPill = false;
	if (StatList)
	{
		for (int32 r = 0; r < StatList->GetChildrenCount(); ++r)
		{
			if (const UHorizontalBox* Row = Cast<UHorizontalBox>(StatList->GetChildAt(r)))
			{
				for (int32 c = 0; c < Row->GetChildrenCount(); ++c)
				{
					if (const UBorder* Pill = Cast<UBorder>(Row->GetChildAt(c)))
					{
						const FLinearColor Fill = Pill->Background.TintColor.GetSpecifiedColor();
						const UHorizontalBox* PillRow = Cast<UHorizontalBox>(Pill->GetContent());
						const UTextBlock* PillText = nullptr;
						if (PillRow)
						{
							for (int32 k = 0; k < PillRow->GetChildrenCount(); ++k)
							{
								if (const UTextBlock* T = Cast<UTextBlock>(PillRow->GetChildAt(k)))
								{
									PillText = T;
								}
							}
						}
						if (ColorsClose(Fill, Diorama.DeltaUp) && PillText
							&& ColorsClose(PillText->GetColorAndOpacity().GetSpecifiedColor(), Diorama.Ink))
						{
							bFoundFilledUpPill = true;
						}
						if (ColorsClose(Fill, Diorama.DeltaDown) && PillText
							&& ColorsClose(PillText->GetColorAndOpacity().GetSpecifiedColor(), Diorama.Ink))
						{
							bFoundFilledDownPill = true;
						}
					}
				}
			}
		}
	}
	TestTrue("Better delta pill is filled with DeltaUp and Ink text", bFoundFilledUpPill);
	TestTrue("Worse delta pill is filled with DeltaDown and Ink text", bFoundFilledDownPill);

	// Unidentified state: shows "PURPLE · Amulet", "Properties ???" and bordered Mage Tower note, hides affixes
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
	if (RarityBandText)
	{
		TestEqual("Unidentified amulet band reads 'PURPLE · Amulet'",
			RarityBandText->GetText().ToString(), FString(TEXT("PURPLE · Amulet")));
	}
	const FString UnidTexts = JoinVisibleTexts(Card);
	TestTrue("Unidentified card shows 'Properties ???'", UnidTexts.Contains(TEXT("Properties ???")));
	TestTrue("Unidentified card shows Mage Tower note in full mode", UnidTexts.Contains(TEXT("Mage Tower")));
	TestFalse("Unidentified card hides true affixes", UnidTexts.Contains(TEXT("+20 Max Health")));

	// Round-2 item #8: Mage Tower note is hidden in compact mode
	Card->SetCompactMode(true);
	UBorder* NoteRow = Card->WidgetTree->FindWidget<UBorder>(TEXT("UnidentifiedNoteRow"));
	TestTrue("Compact mode collapses UnidentifiedNoteRow",
		NoteRow && NoteRow->GetVisibility() == ESlateVisibility::Collapsed);
	const FString CompactUnidTexts = JoinVisibleTexts(Card);
	TestFalse("Compact mode hides Mage Tower note text", CompactUnidTexts.Contains(TEXT("Mage Tower")));
	TestTrue("Compact mode keeps 'Properties ???'", CompactUnidTexts.Contains(TEXT("Properties ???")));

	// Round-3 item #8: Explicit WrapTextAt so auto-sized cards never clip multi-line flavour text in gallery or live
	UTextBlock* DescTextBlock = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("DescriptionText"));
	UTextBlock* UnidNoteBlock = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("UnidentifiedNote"));
	TestTrue("Compact ItemCard sets explicit WrapTextAt on DescriptionText",
		DescTextBlock != nullptr && DescTextBlock->GetWrapTextAt() > 100.f && DescTextBlock->GetWrapTextAt() <= 290.f);
	Card->SetCompactMode(false);
	TestTrue("Full ItemCard sets explicit WrapTextAt on DescriptionText",
		DescTextBlock != nullptr && DescTextBlock->GetWrapTextAt() > 290.f && DescTextBlock->GetWrapTextAt() <= 350.f);
	TestTrue("Full ItemCard sets explicit WrapTextAt on UnidentifiedNote",
		UnidNoteBlock != nullptr && UnidNoteBlock->GetWrapTextAt() > 100.f && UnidNoteBlock->GetWrapTextAt() <= 310.f);

	// Round-3 item #8: bShowPartialInfoBeforeIdentify == false shows ONLY rarity and type tags ("Unknown Item", no subtype/stamp/note/stats/description)
	{
		UMordecaiItemDefinition* PartialOffDef = NewObject<UMordecaiItemDefinition>();
		PartialOffDef->ItemId = TEXT("Amulet_PartialOff");
		PartialOffDef->DisplayName = FText::FromString(TEXT("Secret Amulet"));
		PartialOffDef->ShortDescription = FText::FromString(TEXT("Should not leak when partial info is off."));
		PartialOffDef->Description = FText::FromString(TEXT("Full secret description."));
		PartialOffDef->ItemType = EMordecaiItemType::MagicalItem;
		PartialOffDef->Subtype = TEXT("Amulet");
		PartialOffDef->Rarity = EMordecaiItemRarity::Purple;
		PartialOffDef->UsesIdentification = true;
		PartialOffDef->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;
		PartialOffDef->ShowPartialInfoBeforeIdentify = false;

		FMordecaiItemInstance PartialOffInst;
		PartialOffInst.InstanceId = FGuid::NewGuid();
		PartialOffInst.ItemDefinition = PartialOffDef;
		PartialOffInst.Quantity = 1;
		PartialOffInst.IdentificationState = EMordecaiIdentificationState::Unidentified;

		FMordecaiItemCardData PartialOffData = UMordecaiItemCardWidget::BuildCardDataFromInstance(PartialOffInst, nullptr, nullptr);
		// Also test resilience if synthetic data passes extra text while bShowPartialInfoBeforeIdentify == false
		PartialOffData.Description = FText::FromString(TEXT("Must be suppressed"));
		Card->SetItemData(PartialOffData);

		if (RarityBandText)
		{
			TestEqual("Partial-off band uses ItemType rather than leaking Subtype ('PURPLE · Magical Item')",
				RarityBandText->GetText().ToString(), FString(TEXT("PURPLE · Magical Item")));
		}
		if (ItemNameText)
		{
			TestEqual("Partial-off title is 'Unknown Item'",
				ItemNameText->GetText().ToString(), FString(TEXT("Unknown Item")));
		}
		UTextBlock* TypeTextBlock = Card->WidgetTree->FindWidget<UTextBlock>(TEXT("ItemTypeText"));
		TestTrue("Partial-off shows ItemTypeText",
			TypeTextBlock != nullptr && TypeTextBlock->GetVisibility() != ESlateVisibility::Collapsed
			&& TypeTextBlock->GetText().ToString() == TEXT("Magical Item"));
		UBorder* StampWidget = Card->WidgetTree->FindWidget<UBorder>(TEXT("UnidentifiedStamp"));
		UBorder* StatBorder = Card->WidgetTree->FindWidget<UBorder>(TEXT("StatStripBorder"));
		TestTrue("Partial-off collapses UnidentifiedStamp",
			StampWidget != nullptr && StampWidget->GetVisibility() == ESlateVisibility::Collapsed);
		TestTrue("Partial-off collapses UnidentifiedNoteRow",
			NoteRow != nullptr && NoteRow->GetVisibility() == ESlateVisibility::Collapsed);
		TestTrue("Partial-off collapses StatStripBorder (no Properties ???)",
			StatBorder != nullptr && StatBorder->GetVisibility() == ESlateVisibility::Collapsed);
		TestTrue("Partial-off collapses DescriptionText",
			DescTextBlock != nullptr && DescTextBlock->GetVisibility() == ESlateVisibility::Collapsed);
		const FString PartialOffTexts = JoinVisibleTexts(Card);
		TestFalse("Partial-off hides Subtype 'Amulet'", PartialOffTexts.Contains(TEXT("Amulet")));
		TestFalse("Partial-off hides 'Properties ???'", PartialOffTexts.Contains(TEXT("Properties ???")));
		TestFalse("Partial-off hides Mage Tower note", PartialOffTexts.Contains(TEXT("Mage Tower")));
		TestFalse("Partial-off hides suppressed description", PartialOffTexts.Contains(TEXT("Must be suppressed")));
	}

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
		TestNotNull("ListEmptyTag exists (#242)", ListEmptyTag);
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

	// Round-2 item #9: no stray left-edge mid-card grommet layers on enamel spell card
	TestNull("SpellCard has no stray mid-card GrommetInk layer",
		Card->WidgetTree->FindWidget(TEXT("SpellCardTagOverlay_GrommetInk")));
	TestNull("SpellCard has no stray mid-card GrommetShade layer",
		Card->WidgetTree->FindWidget(TEXT("SpellCardTagOverlay_GrommetShade")));
	TestNull("SpellCard has no stray mid-card GrommetWell layer",
		Card->WidgetTree->FindWidget(TEXT("SpellCardTagOverlay_GrommetWell")));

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

	// Round-2 item #9: Targeting row has separate columns with right-aligned wrapping value & concise README format
	UVerticalBox* StatList = Card->WidgetTree->FindWidget<UVerticalBox>(TEXT("StatList"));
	bool bCheckedTargetingRow = false;
	if (StatList)
	{
		for (int32 i = 0; i < StatList->GetChildrenCount(); ++i)
		{
			if (const UHorizontalBox* Row = Cast<UHorizontalBox>(StatList->GetChildAt(i)))
			{
				const UTextBlock* LText = Row->GetChildrenCount() >= 1 ? Cast<UTextBlock>(Row->GetChildAt(0)) : nullptr;
				const UTextBlock* VText = Row->GetChildrenCount() >= 2 ? Cast<UTextBlock>(Row->GetChildAt(1)) : nullptr;
				if (LText && VText && LText->GetText().ToString() == TEXT("Targeting"))
				{
					bCheckedTargetingRow = true;
					const UHorizontalBoxSlot* VSlot = Cast<UHorizontalBoxSlot>(VText->Slot);
					TestTrue("Targeting value slot is right-aligned",
						VSlot && VSlot->GetHorizontalAlignment() == HAlign_Right);
					TestTrue("Targeting value wraps if narrow", VText->GetAutoWrapText());
					TestEqual("Targeting value uses concise README format ('Projectile, 18 m')",
						VText->GetText().ToString(), FString(TEXT("Projectile, 18 m")));
				}
			}
		}
	}
	TestTrue("Targeting stat row inspected", bCheckedTargetingRow);

	const FString Texts = JoinVisibleTexts(Card);
	TestTrue("Shows SpellPointCost", Texts.Contains(TEXT("4 SP")));
	TestTrue("Shows CooldownDuration", Texts.Contains(TEXT("2.0 s")));
	TestTrue("Shows BasePower", Texts.Contains(TEXT("35")));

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
