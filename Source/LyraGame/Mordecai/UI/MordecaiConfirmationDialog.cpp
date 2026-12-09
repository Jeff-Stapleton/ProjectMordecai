// Project Mordecai — Tin Tally Confirmation & Error Dialog (US-109)

#include "Mordecai/UI/MordecaiConfirmationDialog.h"
#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "CommonRichTextBlock.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/DynamicEntryBox.h"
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
#include "Framework/Application/SlateApplication.h"
#include "ICommonInputModule.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/MordecaiDialogButton.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiConfirmationDialog)

#define LOCTEXT_NAMESPACE "MordecaiDialog"

namespace MordecaiDialogPrivate
{
	constexpr float DialogPlateWidth = 640.f;
	constexpr float ErrorBandHeight = 44.f;
	constexpr float StampSize = 32.f;

	static const TCHAR* const GlyphSealPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_seal.T_UI_Glyph_seal");
	static const TCHAR* const GlyphCrossPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_cross.T_UI_Glyph_cross");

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

	static FText DefaultLabelForResult(ECommonMessagingResult Result)
	{
		switch (Result)
		{
		case ECommonMessagingResult::Confirmed: return LOCTEXT("DefaultConfirm", "Confirm");
		case ECommonMessagingResult::Declined:  return LOCTEXT("DefaultDecline", "Cancel");
		case ECommonMessagingResult::Cancelled: return LOCTEXT("DefaultCancel", "Cancel");
		default:                                return LOCTEXT("DefaultOk", "OK");
		}
	}

	static bool IsSafeResult(ECommonMessagingResult Result)
	{
		return Result == ECommonMessagingResult::Declined || Result == ECommonMessagingResult::Cancelled;
	}
}

// ---------------------------------------------------------------------------
// UMordecaiConfirmationDialog
// ---------------------------------------------------------------------------

UMordecaiConfirmationDialog::UMordecaiConfirmationDialog()
{
	bIsBackHandler = true;
	bIsBackActionDisplayedInActionBar = false;
	bAutoRestoreFocus = true;
}

FText UMordecaiConfirmationDialog::GetFallbackErrorBody()
{
	return LOCTEXT("FallbackErrorBody", "Something went wrong.");
}

void UMordecaiConfirmationDialog::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	if (Border_TapToCloseZone)
	{
		Border_TapToCloseZone->OnMouseButtonDownEvent.BindDynamic(this, &ThisClass::HandleTapToCloseZoneMouseButtonDown);
	}

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiConfirmationDialog::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiConfirmationDialog::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiConfirmationDialog::BuildDefaultLayout()
{
	using namespace MordecaiDialogPrivate;

	// Root overlay: Border_TapToCloseZone sits behind DialogColumn as a sibling so clicks on
	// the veil outside the plate cancel, while clicks on the plate/text are absorbed by PlateHitShield.
	UOverlay* DialogRootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("DialogRootOverlay"));
	WidgetTree->RootWidget = DialogRootOverlay;

	Border_TapToCloseZone = WidgetTree->ConstructWidget<UCommonBorder>(UCommonBorder::StaticClass(), TEXT("Border_TapToCloseZone"));
	Border_TapToCloseZone->SetPadding(FMargin(0.f));
	Border_TapToCloseZone->SetVisibility(ESlateVisibility::Visible);
	if (UOverlaySlot* VeilSlot = DialogRootOverlay->AddChildToOverlay(Border_TapToCloseZone))
	{
		VeilSlot->SetHorizontalAlignment(HAlign_Fill);
		VeilSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* DialogColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DialogColumn"));
	if (UOverlaySlot* ColSlot = DialogRootOverlay->AddChildToOverlay(DialogColumn))
	{
		ColSlot->SetHorizontalAlignment(HAlign_Center);
		ColSlot->SetVerticalAlignment(VAlign_Center);
		ColSlot->SetPadding(FMargin(24.f));
	}

	// Hit-absorbing wrapper around the plate so clicks on plate text never fall through to Border_TapToCloseZone
	PlateHitShield = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PlateHitShield"));
	FSlateBrush ShieldNoDraw;
	ShieldNoDraw.DrawAs = ESlateBrushDrawType::NoDrawType;
	PlateHitShield->SetBrush(ShieldNoDraw);
	PlateHitShield->SetPadding(FMargin(0.f));
	PlateHitShield->SetVisibility(ESlateVisibility::Visible);
	PlateHitShield->OnMouseButtonDownEvent.BindDynamic(this, &ThisClass::HandlePlateHitShieldMouseButtonDown);
	if (UVerticalBoxSlot* ShieldSlot = DialogColumn->AddChildToVerticalBox(PlateHitShield))
	{
		ShieldSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// 640px centered Tin Tally menu plate
	USizeBox* PlateSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DialogPlateSize"));
	PlateSize->SetWidthOverride(DialogPlateWidth);
	PlateHitShield->SetContent(PlateSize);

	const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
		CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme);
	DialogPlateOverlay = FMordecaiUIPrimitiveBuilder::Build(WidgetTree, PlateSpec, TEXT("DialogPlateOverlay"));
	PlateSize->SetContent(DialogPlateOverlay);

	UVerticalBox* PlateStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlateStack"));
	if (UOverlaySlot* StackSlot = DialogPlateOverlay->AddChildToOverlay(PlateStack))
	{
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Fill);
		StackSlot->SetPadding(FMargin(4.f));
	}

	// Error variant top band (44px, hidden on standard confirmation dialogs)
	USizeBox* ErrorBandSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ErrorBandSize"));
	ErrorBandSize->SetHeightOverride(ErrorBandHeight);
	ErrorBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ErrorBand"));
	ErrorBand->SetPadding(FMargin(24.f, 0.f, 24.f, 0.f));
	ErrorBand->SetVerticalAlignment(VAlign_Center);
	ErrorBandSize->SetContent(ErrorBand);

	UHorizontalBox* ErrorRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ErrorBandRow"));
	ErrorBand->SetContent(ErrorRow);

	USizeBox* ErrGlyphSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ErrorBandGlyphSize"));
	ErrGlyphSize->SetWidthOverride(20.f);
	ErrGlyphSize->SetHeightOverride(20.f);
	ErrorBandGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ErrorBandGlyph"));
	if (UTexture2D* CrossTex = Cast<UTexture2D>(FSoftObjectPath(GlyphCrossPath).TryLoad()))
	{
		ErrorBandGlyph->SetBrushFromTexture(CrossTex, false);
	}
	ErrGlyphSize->SetContent(ErrorBandGlyph);
	if (UHorizontalBoxSlot* EGSlot = ErrorRow->AddChildToHorizontalBox(ErrGlyphSize))
	{
		EGSlot->SetVerticalAlignment(VAlign_Center);
		EGSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	ErrorBandLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ErrorBandLabel"));
	ErrorBandLabel->SetText(LOCTEXT("ErrorBandLabel", "ERROR"));
	ErrorBandLabel->SetTextTransformPolicy(ETextTransformPolicy::ToUpper);
	MordecaiUITypography::Apply(ErrorBandLabel, TEXT("ui_label"));
	if (UHorizontalBoxSlot* ELSlot = ErrorRow->AddChildToHorizontalBox(ErrorBandLabel))
	{
		ELSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (UVerticalBoxSlot* ErrorSlot = PlateStack->AddChildToVerticalBox(ErrorBandSize))
	{
		ErrorSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	// Body container
	UBorder* BodyPadding = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DialogBodyPadding"));
	FSlateBrush TransparentBrush;
	TransparentBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
	BodyPadding->SetBrush(TransparentBrush);
	BodyPadding->SetPadding(FMargin(32.f, 26.f, 32.f, 26.f));
	if (UVerticalBoxSlot* BodySlot = PlateStack->AddChildToVerticalBox(BodyPadding))
	{
		BodySlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UVerticalBox* BodyStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DialogBodyStack"));
	BodyPadding->SetContent(BodyStack);

	// Title row with stamp + Text_Title
	UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DialogHeaderRow"));
	if (UVerticalBoxSlot* HeaderSlot = BodyStack->AddChildToVerticalBox(HeaderRow))
	{
		HeaderSlot->SetHorizontalAlignment(HAlign_Fill);
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	USizeBox* StampBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HeaderStampSize"));
	StampBox->SetWidthOverride(StampSize);
	StampBox->SetHeightOverride(StampSize);
	HeaderStamp = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderStamp"));
	HeaderStamp->SetHorizontalAlignment(HAlign_Center);
	HeaderStamp->SetVerticalAlignment(VAlign_Center);
	StampBox->SetContent(HeaderStamp);

	USizeBox* StampGlyphSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HeaderStampGlyphSize"));
	StampGlyphSize->SetWidthOverride(18.f);
	StampGlyphSize->SetHeightOverride(18.f);
	HeaderStampGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HeaderStampGlyph"));
	StampGlyphSize->SetContent(HeaderStampGlyph);
	HeaderStamp->SetContent(StampGlyphSize);

	if (UHorizontalBoxSlot* StampSlot = HeaderRow->AddChildToHorizontalBox(StampBox))
	{
		StampSlot->SetVerticalAlignment(VAlign_Center);
		StampSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
	}

	Text_Title = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("Text_Title"));
	MordecaiUITypography::Apply(Text_Title, TEXT("ui_title"));
	if (UHorizontalBoxSlot* TitleSlot = HeaderRow->AddChildToHorizontalBox(Text_Title))
	{
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Description
	RichText_Description = WidgetTree->ConstructWidget<UCommonRichTextBlock>(UCommonRichTextBlock::StaticClass(), TEXT("RichText_Description"));
	RichText_Description->SetAutoWrapText(true);
	RichText_Description->SetWrapTextAt(DialogPlateWidth - 80.f);
	if (UVerticalBoxSlot* DescSlot = BodyStack->AddChildToVerticalBox(RichText_Description))
	{
		DescSlot->SetHorizontalAlignment(HAlign_Fill);
		DescSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
	}

	// Divider
	USizeBox* DividerSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DialogDividerSize"));
	DividerSize->SetHeightOverride(2.f);
	DialogDivider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DialogDivider"));
	DividerSize->SetContent(DialogDivider);
	if (UVerticalBoxSlot* DivSlot = BodyStack->AddChildToVerticalBox(DividerSize))
	{
		DivSlot->SetHorizontalAlignment(HAlign_Fill);
		DivSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
	}

	// Right-aligned button row (preserved EntryBox_Buttons)
	EntryBox_Buttons = WidgetTree->ConstructWidget<UDynamicEntryBox>(UDynamicEntryBox::StaticClass(), TEXT("EntryBox_Buttons"));
	EntryBox_Buttons->SetEntrySpacing(FVector2D(12.f, 0.f));
	if (UVerticalBoxSlot* ButtonsSlot = BodyStack->AddChildToVerticalBox(EntryBox_Buttons))
	{
		ButtonsSlot->SetHorizontalAlignment(HAlign_Right);
	}

	// Hint bar centered 24px below plate per Dialog/README.md: [Left][Right] "Move" | [Enter] "Select"
	HintBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DialogHintBar"));
	if (UVerticalBoxSlot* HintSlot = DialogColumn->AddChildToVerticalBox(HintBar))
	{
		HintSlot->SetHorizontalAlignment(HAlign_Center);
		HintSlot->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));
	}

	HintMoveLeftKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintMoveLeftKey"));
	HintMoveLeftKey->SetKeyBindings(EKeys::Left, EKeys::Gamepad_DPad_Left);
	if (UHorizontalBoxSlot* Slot1 = HintBar->AddChildToHorizontalBox(HintMoveLeftKey))
	{
		Slot1->SetVerticalAlignment(VAlign_Center);
		Slot1->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
	}

	HintMoveRightKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintMoveRightKey"));
	HintMoveRightKey->SetKeyBindings(EKeys::Right, EKeys::Gamepad_DPad_Right);
	if (UHorizontalBoxSlot* Slot1b = HintBar->AddChildToHorizontalBox(HintMoveRightKey))
	{
		Slot1b->SetVerticalAlignment(VAlign_Center);
		Slot1b->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	}

	HintMoveLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintMoveLabel"));
	HintMoveLabel->SetText(LOCTEXT("HintMove", "Move"));
	MordecaiUITypography::Apply(HintMoveLabel, TEXT("ui_label"));
	if (UHorizontalBoxSlot* Slot2 = HintBar->AddChildToHorizontalBox(HintMoveLabel))
	{
		Slot2->SetVerticalAlignment(VAlign_Center);
		Slot2->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
	}

	HintSelectKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintSelectKey"));
	HintSelectKey->SetKeyBindings(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
	if (UHorizontalBoxSlot* Slot3 = HintBar->AddChildToHorizontalBox(HintSelectKey))
	{
		Slot3->SetVerticalAlignment(VAlign_Center);
		Slot3->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	}

	HintSelectLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintSelectLabel"));
	HintSelectLabel->SetText(LOCTEXT("HintSelect", "Select"));
	MordecaiUITypography::Apply(HintSelectLabel, TEXT("ui_label"));
	if (UHorizontalBoxSlot* Slot4 = HintBar->AddChildToHorizontalBox(HintSelectLabel))
	{
		Slot4->SetVerticalAlignment(VAlign_Center);
	}

	RefreshErrorBandVisibility();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiConfirmationDialog::SetupDialog(UCommonGameDialogDescriptor* Descriptor, FCommonMessagingResultDelegate ResultCallback)
{
	using namespace MordecaiDialogPrivate;

	Super::SetupDialog(Descriptor, ResultCallback);

	OnResultCallback = ResultCallback;
	SafeDefaultButton = nullptr;
	OrderedButtons.Reset();
	SafeCancelResult = ECommonMessagingResult::Declined;

	const FText Title = (Descriptor && !Descriptor->Header.IsEmpty())
		? Descriptor->Header
		: (bIsErrorDialog ? LOCTEXT("DefaultErrorTitle", "Error") : LOCTEXT("DefaultConfirmTitle", "Confirm"));

	const FText Body = (Descriptor && !Descriptor->Body.IsEmpty())
		? Descriptor->Body
		: (bIsErrorDialog ? GetFallbackErrorBody() : FText::GetEmpty());

	if (Text_Title)
	{
		Text_Title->SetText(Title);
	}

	if (RichText_Description)
	{
		RichText_Description->SetText(Body);
		RichText_Description->SetVisibility(Body.IsEmpty()
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible);
	}

	if (!EntryBox_Buttons)
	{
		return;
	}

	EntryBox_Buttons->Reset<UMordecaiDialogButton>([](UMordecaiDialogButton& Button)
	{
		Button.OnClicked().Clear();
	});

	// Build ordered actions: risky (Confirmed) LEFT, safe (Declined/Cancelled) RIGHT.
	TArray<FConfirmationDialogAction> RiskyActions;
	TArray<FConfirmationDialogAction> SafeActions;
	if (Descriptor)
	{
		for (const FConfirmationDialogAction& Action : Descriptor->ButtonActions)
		{
			if (IsSafeResult(Action.Result))
			{
				SafeActions.Add(Action);
			}
			else
			{
				RiskyActions.Add(Action);
			}
		}
	}

	if (RiskyActions.IsEmpty() && SafeActions.IsEmpty())
	{
		FConfirmationDialogAction DefaultOk;
		DefaultOk.Result = ECommonMessagingResult::Confirmed;
		DefaultOk.OptionalDisplayText = LOCTEXT("DefaultOk", "OK");
		SafeActions.Add(DefaultOk);
	}

	TArray<FConfirmationDialogAction> FinalOrder;
	FinalOrder.Reserve(RiskyActions.Num() + SafeActions.Num());
	for (const FConfirmationDialogAction& A : RiskyActions) { FinalOrder.Add(A); }
	for (const FConfirmationDialogAction& A : SafeActions)  { FinalOrder.Add(A); }

	const bool bHasMultipleButtons = FinalOrder.Num() >= 2;
	bool bHasExplicitSafe = !SafeActions.IsEmpty();
	if (bHasExplicitSafe)
	{
		SafeCancelResult = SafeActions.Last().Result;
	}
	else if (!FinalOrder.IsEmpty())
	{
		SafeCancelResult = FinalOrder.Last().Result;
	}

	for (int32 Index = 0; Index < FinalOrder.Num(); ++Index)
	{
		const FConfirmationDialogAction& Action = FinalOrder[Index];
		UMordecaiDialogButton* Button = EntryBox_Buttons->CreateEntry<UMordecaiDialogButton>(UMordecaiDialogButton::StaticClass());
		if (!Button)
		{
			continue;
		}

		const bool bIsSafeBtn = bHasExplicitSafe ? IsSafeResult(Action.Result) : (Index == FinalOrder.Num() - 1);
		const bool bIsPrimary = bIsSafeBtn && (Index == FinalOrder.Num() - 1 || !bHasMultipleButtons);

		const FText Label = !Action.OptionalDisplayText.IsEmpty()
			? Action.OptionalDisplayText
			: DefaultLabelForResult(Action.Result);

		Button->SetButtonText(Label);
		Button->SetPrimaryStyle(bIsPrimary);
		Button->SetLeadingBackKeycapVisible(bHasMultipleButtons && bIsPrimary);
		Button->SetActionId(FName(*FString::Printf(TEXT("dialog_btn_%d"), Index)));

		// Bind CancelAction on Cancelled actions (and DefaultBackAction on Declined, matching ULyraConfirmationScreen).
		// Do not bind DefaultClickAction on Confirmed so Enter/A activates whichever button currently has focus.
		if (Action.Result == ECommonMessagingResult::Cancelled)
		{
			FDataTableRowHandle EffectiveCancel = CancelAction;
			if (EffectiveCancel.IsNull() && ICommonInputModule::IsAvailable())
			{
				EffectiveCancel = ICommonInputModule::GetSettings().GetDefaultBackAction();
			}
			if (!EffectiveCancel.IsNull())
			{
				Button->SetTriggeringInputAction(EffectiveCancel);
			}
		}
		else if (Action.Result == ECommonMessagingResult::Declined && ICommonInputModule::IsAvailable())
		{
			const FDataTableRowHandle BackAction = ICommonInputModule::GetSettings().GetDefaultBackAction();
			if (!BackAction.IsNull())
			{
				Button->SetTriggeringInputAction(BackAction);
			}
		}

		Button->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
		Button->OnClicked().AddUObject(this, &ThisClass::CloseConfirmationWindow, Action.Result);

		OrderedButtons.Add(Button);
		if (bIsPrimary)
		{
			SafeDefaultButton = Button;
		}
	}

	if (!SafeDefaultButton && !OrderedButtons.IsEmpty())
	{
		SafeDefaultButton = OrderedButtons.Last();
	}

	if (HintBar)
	{
		HintBar->SetVisibility(bHasMultipleButtons ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	RefreshErrorBandVisibility();
}

void UMordecaiConfirmationDialog::KillDialog()
{
	Super::KillDialog();
	DeactivateWidget();
}

void UMordecaiConfirmationDialog::SetIsErrorDialog(bool bInIsError)
{
	bIsErrorDialog = bInIsError;
	RefreshErrorBandVisibility();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiConfirmationDialog::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiConfirmationDialog::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	using namespace MordecaiDialogPrivate;

	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	if (Border_TapToCloseZone)
	{
		Border_TapToCloseZone->SetBrushColor(Colors.Veil);
	}

	if (DialogPlateOverlay)
	{
		const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
			Colors, EMordecaiUIPrintDepth::Menu, Theme);
		FMordecaiUIPrimitiveBuilder::Apply(DialogPlateOverlay, PlateSpec);
	}

	if (ErrorBand)
	{
		ErrorBand->SetBrush(MakeRoundedBrush(Colors.Danger, 6.f, Colors.Ink, OutlineW));
	}

	if (ErrorBandGlyph)
	{
		ErrorBandGlyph->SetColorAndOpacity(Colors.Text);
	}

	if (ErrorBandLabel)
	{
		ErrorBandLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	if (HeaderStamp)
	{
		const FLinearColor StampFill = bIsErrorDialog ? Colors.Danger : Colors.Enamel;
		HeaderStamp->SetBrush(MakeRoundedBrush(StampFill, 8.f, Colors.Ink, OutlineW));
	}

	if (HeaderStampGlyph)
	{
		const TCHAR* GlyphPath = bIsErrorDialog ? GlyphCrossPath : GlyphSealPath;
		if (UTexture2D* Tex = Cast<UTexture2D>(FSoftObjectPath(GlyphPath).TryLoad()))
		{
			HeaderStampGlyph->SetBrushFromTexture(Tex, false);
		}
		HeaderStampGlyph->SetColorAndOpacity(bIsErrorDialog ? Colors.Text : Colors.Ink);
	}

	if (Text_Title)
	{
		Text_Title->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	if (DialogDivider)
	{
		DialogDivider->SetBrushColor(Theme == EMordecaiUITheme::HighContrast ? Colors.Lip : Colors.Ink);
	}

	if (HintMoveLeftKey)
	{
		HintMoveLeftKey->ApplyExplicitTheme(Theme, Colors);
	}

	if (HintMoveRightKey)
	{
		HintMoveRightKey->ApplyExplicitTheme(Theme, Colors);
	}

	if (HintSelectKey)
	{
		HintSelectKey->ApplyExplicitTheme(Theme, Colors);
	}

	if (HintMoveLabel)
	{
		HintMoveLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	if (HintSelectLabel)
	{
		HintSelectLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	for (UMordecaiDialogButton* Button : OrderedButtons)
	{
		if (Button)
		{
			Button->ApplyExplicitTheme(Theme, Colors);
		}
	}
}

void UMordecaiConfirmationDialog::RefreshErrorBandVisibility()
{
	if (ErrorBand)
	{
		ErrorBand->SetVisibility(bIsErrorDialog ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (UWidget* ParentSize = ErrorBand->GetParent())
		{
			ParentSize->SetVisibility(bIsErrorDialog ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

TArray<UMordecaiDialogButton*> UMordecaiConfirmationDialog::GetOrderedButtons() const
{
	TArray<UMordecaiDialogButton*> Out;
	for (UMordecaiDialogButton* Btn : OrderedButtons)
	{
		if (Btn)
		{
			Out.Add(Btn);
		}
	}
	return Out;
}

FText UMordecaiConfirmationDialog::GetDisplayedTitle() const
{
	return Text_Title ? Text_Title->GetText() : FText::GetEmpty();
}

FText UMordecaiConfirmationDialog::GetDisplayedBody() const
{
	return RichText_Description ? RichText_Description->GetText() : FText::GetEmpty();
}

void UMordecaiConfirmationDialog::TriggerSafeCancel()
{
	CloseConfirmationWindow(SafeCancelResult);
}

UWidget* UMordecaiConfirmationDialog::NativeGetDesiredFocusTarget() const
{
	return SafeDefaultButton ? static_cast<UWidget*>(SafeDefaultButton) : Super::NativeGetDesiredFocusTarget();
}

TOptional<FUIInputConfig> UMordecaiConfirmationDialog::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

bool UMordecaiConfirmationDialog::NativeOnHandleBackAction()
{
	TriggerSafeCancel();
	return true;
}

void UMordecaiConfirmationDialog::FocusAdjacentButton(int32 Direction)
{
	if (OrderedButtons.Num() < 2)
	{
		return;
	}

	int32 CurrentIndex = OrderedButtons.IndexOfByPredicate([](const UMordecaiDialogButton* Btn)
	{
		return Btn && Btn->HasKeyboardFocus();
	});
	if (CurrentIndex == INDEX_NONE)
	{
		CurrentIndex = OrderedButtons.IndexOfByKey(SafeDefaultButton);
		if (CurrentIndex == INDEX_NONE)
		{
			CurrentIndex = 0;
		}
	}

	const int32 NextIndex = (CurrentIndex + Direction + OrderedButtons.Num()) % OrderedButtons.Num();
	if (OrderedButtons[NextIndex])
	{
		OrderedButtons[NextIndex]->SetFocus();
	}
}

FReply UMordecaiConfirmationDialog::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		TriggerSafeCancel();
		return FReply::Handled();
	}
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left)
	{
		FocusAdjacentButton(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Tab)
	{
		FocusAdjacentButton(1);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UMordecaiConfirmationDialog::CloseConfirmationWindow(ECommonMessagingResult Result)
{
	FCommonMessagingResultDelegate CallbackCopy = OnResultCallback;
	OnResultCallback.Unbind();
	DeactivateWidget();
	CallbackCopy.ExecuteIfBound(Result);
}

FEventReply UMordecaiConfirmationDialog::HandleTapToCloseZoneMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent)
{
	FEventReply Reply;
	Reply.NativeReply = FReply::Unhandled();

	if (!bIsErrorDialog && (MouseEvent.IsTouchEvent() || MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton))
	{
		TriggerSafeCancel();
		Reply.NativeReply = FReply::Handled();
	}

	return Reply;
}

FEventReply UMordecaiConfirmationDialog::HandlePlateHitShieldMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent)
{
	FEventReply Reply;
	Reply.NativeReply = FReply::Handled();
	return Reply;
}

// ---------------------------------------------------------------------------
// UMordecaiErrorDialog
// ---------------------------------------------------------------------------

UMordecaiErrorDialog::UMordecaiErrorDialog()
{
	bIsErrorDialog = true;
}

#undef LOCTEXT_NAMESPACE
