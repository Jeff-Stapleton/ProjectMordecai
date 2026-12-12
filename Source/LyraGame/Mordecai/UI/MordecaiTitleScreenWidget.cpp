// Project Mordecai — Tin Tally Title Screen Widget (US-112)

#include "Mordecai/UI/MordecaiTitleScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameplayTagContainer.h"
#include "Input/CommonUIInputTypes.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Messaging/CommonGameDialog.h"
#include "Mordecai/UI/MordecaiBoundActionBar.h"
#include "Mordecai/UI/MordecaiConfirmationDialog.h"
#include "Mordecai/UI/MordecaiExpeditionSelectScreen.h"
#include "Mordecai/UI/MordecaiFrontEndBackdropCamera.h"
#include "Mordecai/UI/MordecaiMenuTagButton.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "PrimaryGameLayout.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiTitleScreenWidget)

#define LOCTEXT_NAMESPACE "MordecaiTitleScreenWidget"

namespace
{
	FSlateBrush MakeTitleRoundedBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	UTexture2D* LoadSealGlyphTexture()
	{
		return LoadObject<UTexture2D>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_seal.T_UI_Glyph_seal"));
	}
}

UMordecaiTitleScreenWidget::UMordecaiTitleScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsBackHandler = true;
	bIsBackActionDisplayedInActionBar = false;
	ExpeditionSelectScreenClass = UMordecaiExpeditionSelectScreen::StaticClass();
	QuitDialogClass = UMordecaiConfirmationDialog::StaticClass();
}

FText UMordecaiTitleScreenWidget::GetTitleCopy()
{
	return LOCTEXT("Title", "Project Mordecai");
}

FText UMordecaiTitleScreenWidget::GetTaglineCopy()
{
	return LOCTEXT("Tagline", "Everything counts. Nothing lasts.");
}

FText UMordecaiTitleScreenWidget::GetPlayCopy()
{
	return LOCTEXT("Play", "Play");
}

FText UMordecaiTitleScreenWidget::GetOptionsCopy()
{
	return LOCTEXT("Options", "Options");
}

FText UMordecaiTitleScreenWidget::GetCreditsCopy()
{
	return LOCTEXT("Credits", "Credits");
}

FText UMordecaiTitleScreenWidget::GetQuitCopy()
{
	return LOCTEXT("Quit", "Quit");
}

FText UMordecaiTitleScreenWidget::GetMoveHintCopy()
{
	return LOCTEXT("MoveHint", "Move");
}

FText UMordecaiTitleScreenWidget::GetSelectHintCopy()
{
	return LOCTEXT("SelectHint", "Select");
}

FText UMordecaiTitleScreenWidget::GetQuitDialogTitleCopy()
{
	return LOCTEXT("QuitDialogTitle", "Quit to desktop?");
}

FText UMordecaiTitleScreenWidget::GetQuitDialogBodyCopy()
{
	return LOCTEXT("QuitDialogBody", "The Tally will keep count.");
}

UWidget* UMordecaiTitleScreenWidget::GetWordmarkPlateWidget() const { return WordmarkPlateOverlay; }
UWidget* UMordecaiTitleScreenWidget::GetVersionStampWidget() const { return VersionStampPlate; }
void UMordecaiTitleScreenWidget::SetTestPrimaryLayout(UPrimaryGameLayout* InLayout) { TestPrimaryLayout = InLayout; }

UMordecaiKeycapWidget* UMordecaiTitleScreenWidget::GetHintMoveUpKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_MoveVertical"), false) : nullptr;
}

UMordecaiKeycapWidget* UMordecaiTitleScreenWidget::GetHintMoveDownKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_MoveVertical"), true) : nullptr;
}

UMordecaiKeycapWidget* UMordecaiTitleScreenWidget::GetHintSelectKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_Select"), false) : nullptr;
}

bool UMordecaiTitleScreenWidget::Initialize()
{
	const bool bInitializedNow = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	WireButtons();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	if (PlayButton)
	{
		FocusedButton = PlayButton;
	}
	return bInitializedNow;
}

void UMordecaiTitleScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	WireButtons();
	RegisterFrontEndUIActions();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	if (PlayButton)
	{
		SetFocusedButton(PlayButton, false);
	}
}

void UMordecaiTitleScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	WireButtons();
	RegisterFrontEndUIActions();

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);

	if (PlayButton && !FocusedButton.IsValid())
	{
		SetFocusedButton(PlayButton, false);
	}
}

void UMordecaiTitleScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	AMordecaiFrontEndBackdropCamera::SetFrontEndViewMode(GetWorld(), false);
	if (HintBarPlate)
	{
		HintBarPlate->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	UMordecaiMenuTagButton* Target = nullptr;
	if (bForcePlayFocusOnNextActivate)
	{
		bForcePlayFocusOnNextActivate = false;
		Target = PlayButton.Get();
	}
	else if (FocusedButton.IsValid() && FocusedButton->GetIsEnabled())
	{
		Target = FocusedButton.Get();
	}
	else
	{
		Target = PlayButton.Get();
	}
	if (Target)
	{
		SetFocusedButton(Target, true);
	}
}

void UMordecaiTitleScreenWidget::NativeOnDeactivated()
{
	// Collapse Title's hint bar while another screen (e.g. ExpeditionSelect) is active on top of it
	// so its UMordecaiBoundActionBar entries are never duplicated beneath the active screen's bar.
	if (HintBarPlate)
	{
		HintBarPlate->SetVisibility(ESlateVisibility::Collapsed);
	}
	Super::NativeOnDeactivated();
}

void UMordecaiTitleScreenWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

UWidget* UMordecaiTitleScreenWidget::NativeGetDesiredFocusTarget() const
{
	if (FocusedButton.IsValid() && FocusedButton->GetIsEnabled() && FocusedButton->GetIsFocusable())
	{
		return FocusedButton.Get();
	}
	if (PlayButton && PlayButton->GetIsEnabled() && PlayButton->GetIsFocusable())
	{
		return PlayButton;
	}
	if (QuitButton && QuitButton->GetIsEnabled() && QuitButton->GetIsFocusable())
	{
		return QuitButton;
	}
	return nullptr;
}

TOptional<FUIInputConfig> UMordecaiTitleScreenWidget::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

bool UMordecaiTitleScreenWidget::NativeOnHandleBackAction()
{
	TriggerBackAction();
	return true;
}

FReply UMordecaiTitleScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up)
	{
		MoveFocusVertical(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down)
	{
		MoveFocusVertical(+1);
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UMordecaiTitleScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		TriggerBackAction();
		return FReply::Handled();
	}
	if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up)
	{
		MoveFocusVertical(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down)
	{
		MoveFocusVertical(+1);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UMordecaiTitleScreenWidget::HandlePlayClicked()
{
	OpenExpeditionSelect();
}

void UMordecaiTitleScreenWidget::HandleQuitRequested()
{
	OpenQuitConfirmationDialog();
}

void UMordecaiTitleScreenWidget::TriggerBackAction()
{
	HandleQuitRequested();
}

TArray<UMordecaiMenuTagButton*> UMordecaiTitleScreenWidget::GetMenuButtons() const
{
	TArray<UMordecaiMenuTagButton*> Result;
	for (UMordecaiMenuTagButton* Btn : { PlayButton.Get(), OptionsButton.Get(), CreditsButton.Get(), QuitButton.Get() })
	{
		if (Btn)
		{
			Result.Add(Btn);
		}
	}
	return Result;
}

TArray<FMordecaiFrontEndActionBinding> UMordecaiTitleScreenWidget::GetRegisteredActionBindings() const
{
	TArray<FMordecaiFrontEndActionBinding> Bindings;

	auto AddBinding = [&Bindings](FName Id, const FText& Label, const TCHAR* Route, const UMordecaiMenuTagButton* Btn)
	{
		FMordecaiFrontEndActionBinding Binding;
		Binding.ActionId = Id;
		Binding.DisplayLabel = Label;
		Binding.RouteTarget = Route;
		Binding.bEnabled = Btn ? Btn->GetIsEnabled() : false;
		Binding.bFocusable = Btn ? Btn->GetIsFocusable() : false;
		Bindings.Add(Binding);
	};

	AddBinding(TEXT("Play"), GetPlayCopy(), TEXT("MordecaiExpeditionSelect"), PlayButton);
	AddBinding(TEXT("Options"), GetOptionsCopy(), TEXT("Unavailable"), OptionsButton);
	AddBinding(TEXT("Credits"), GetCreditsCopy(), TEXT("Unavailable"), CreditsButton);
	AddBinding(TEXT("Quit"), GetQuitCopy(), TEXT("MordecaiQuitConfirmation"), QuitButton);

	FMordecaiFrontEndActionBinding BackBinding;
	BackBinding.ActionId = TEXT("Back");
	BackBinding.DisplayLabel = GetQuitCopy();
	BackBinding.RouteTarget = TEXT("MordecaiQuitConfirmation");
	BackBinding.bEnabled = true;
	BackBinding.bFocusable = true;
	Bindings.Add(BackBinding);

	return Bindings;
}

bool UMordecaiTitleScreenWidget::IsVersionStampVisible() const
{
	if (!VersionStampPlate)
	{
		return false;
	}
	const ESlateVisibility Vis = VersionStampPlate->GetVisibility();
	return Vis != ESlateVisibility::Collapsed && Vis != ESlateVisibility::Hidden;
}

void UMordecaiTitleScreenWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

UMordecaiMenuTagButton* UMordecaiTitleScreenWidget::MoveFocusVertical(int32 Direction)
{
	TArray<UMordecaiMenuTagButton*> FocusableButtons;
	for (UMordecaiMenuTagButton* Btn : GetMenuButtons())
	{
		if (Btn && Btn->GetIsEnabled() && Btn->GetIsFocusable() && !Btn->IsUnavailable())
		{
			FocusableButtons.Add(Btn);
		}
	}
	if (FocusableButtons.Num() == 0)
	{
		return nullptr;
	}

	int32 CurrentIdx = 0;
	for (int32 i = 0; i < FocusableButtons.Num(); ++i)
	{
		if (FocusableButtons[i] == FocusedButton.Get() || FocusableButtons[i]->HasKeyboardFocus())
		{
			CurrentIdx = i;
			break;
		}
	}

	// Vertical navigation, no wrap (TitleScreen/README.md)
	const int32 NextIdx = FMath::Clamp(CurrentIdx + (Direction >= 0 ? 1 : -1), 0, FocusableButtons.Num() - 1);
	UMordecaiMenuTagButton* Target = FocusableButtons[NextIdx];
	if (Target)
	{
		if (FocusedButton.IsValid() && FocusedButton.Get() != Target)
		{
			FocusedButton->SetVisualFocusForPreview(false);
		}
		FocusedButton = Target;
		Target->SetVisualFocusForPreview(true);
		Target->SetKeyboardFocus();
	}
	return Target;
}

UMordecaiExpeditionSelectScreen* UMordecaiTitleScreenWidget::OpenExpeditionSelect()
{
	UClass* ScreenClass = ExpeditionSelectScreenClass
		? ExpeditionSelectScreenClass.Get()
		: UMordecaiExpeditionSelectScreen::StaticClass();

	UMordecaiExpeditionSelectScreen* Opened = nullptr;
	if (UPrimaryGameLayout* Layout = ResolvePrimaryLayout())
	{
		const FGameplayTag MenuLayerTag = FGameplayTag::RequestGameplayTag(TEXT("UI.Layer.Menu"), false);
		if (MenuLayerTag.IsValid())
		{
			Opened = Layout->PushWidgetToLayerStack<UMordecaiExpeditionSelectScreen>(MenuLayerTag, ScreenClass);
		}
	}

	if (!Opened)
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			Opened = Cast<UMordecaiExpeditionSelectScreen>(
				UUserWidget::CreateWidgetInstance(*GI, ScreenClass, NAME_None));
			if (Opened && GI->GetGameViewportClient())
			{
				Opened->AddToViewport(100);
			}
		}
	}

	if (Opened)
	{
		ActiveExpeditionScreen = Opened;
		AMordecaiFrontEndBackdropCamera::SetFrontEndViewMode(GetWorld(), true);
		Opened->OnBackRequestedNative.AddUObject(this, &ThisClass::HandleExpeditionScreenBack);
		OnExpeditionScreenOpenedNative.Broadcast(Opened);
	}
	return Opened;
}

UMordecaiConfirmationDialog* UMordecaiTitleScreenWidget::OpenQuitConfirmationDialog()
{
	// M4: guard against opening a second quit dialog while one is already open.
	if (ActiveQuitDialog.IsValid())
	{
		return ActiveQuitDialog.Get();
	}

	// AC-118.5: record whichever tag had focus before opening the dialog so Cancel restores focus to it
	PreDialogFocusedButton = nullptr;
	for (UMordecaiMenuTagButton* Btn : GetMenuButtons())
	{
		if (Btn && Btn->GetIsEnabled() && Btn->HasKeyboardFocus())
		{
			PreDialogFocusedButton = Btn;
			break;
		}
	}
	if (!PreDialogFocusedButton.IsValid() && FocusedButton.IsValid() && FocusedButton->GetIsEnabled())
	{
		PreDialogFocusedButton = FocusedButton;
	}
	if (!PreDialogFocusedButton.IsValid() && PlayButton && PlayButton->GetIsEnabled())
	{
		PreDialogFocusedButton = PlayButton;
	}

	UClass* DialogClass = QuitDialogClass
		? QuitDialogClass.Get()
		: UMordecaiConfirmationDialog::StaticClass();

	UCommonGameDialogDescriptor* Descriptor = UCommonGameDialogDescriptor::CreateConfirmationYesNo(
		GetQuitDialogTitleCopy(),
		GetQuitDialogBodyCopy());

	FCommonMessagingResultDelegate ResultCallback = FCommonMessagingResultDelegate::CreateUObject(
		this, &ThisClass::HandleQuitDialogResult);

	UMordecaiConfirmationDialog* Dialog = nullptr;
	if (UPrimaryGameLayout* Layout = ResolvePrimaryLayout())
	{
		const FGameplayTag ModalLayerTag = FGameplayTag::RequestGameplayTag(TEXT("UI.Layer.Modal"), false);
		if (ModalLayerTag.IsValid())
		{
			Dialog = Layout->PushWidgetToLayerStack<UMordecaiConfirmationDialog>(
				ModalLayerTag,
				DialogClass,
				[Descriptor, ResultCallback](UMordecaiConfirmationDialog& Created)
				{
					Created.SetupDialog(Descriptor, ResultCallback);
				});
		}
	}

	if (!Dialog)
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			Dialog = Cast<UMordecaiConfirmationDialog>(
				UUserWidget::CreateWidgetInstance(*GI, DialogClass, NAME_None));
			if (Dialog)
			{
				Dialog->SetupDialog(Descriptor, ResultCallback);
				if (GI->GetGameViewportClient())
				{
					Dialog->AddToViewport(200);
				}
			}
		}
	}

	if (Dialog)
	{
		ActiveQuitDialog = Dialog;
		++QuitDialogOpenCount;
		OnQuitDialogOpenedNative.Broadcast(Dialog);
	}
	return Dialog;
}

void UMordecaiTitleScreenWidget::ExecuteQuitGame()
{
	bQuitExecuted = true;
	OnQuitConfirmedNative.Broadcast();
	if (!bSuppressProcessQuit)
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}
}

void UMordecaiTitleScreenWidget::HandleQuitDialogResult(ECommonMessagingResult Result)
{
	ActiveQuitDialog.Reset();
	if (Result == ECommonMessagingResult::Confirmed)
	{
		ExecuteQuitGame();
	}
	else
	{
		UMordecaiMenuTagButton* ReturnTarget =
			(PreDialogFocusedButton.IsValid() && PreDialogFocusedButton->GetIsEnabled() && PreDialogFocusedButton->GetIsFocusable())
				? PreDialogFocusedButton.Get()
				: PlayButton.Get();
		PreDialogFocusedButton.Reset();
		if (ReturnTarget && ReturnTarget->GetIsEnabled())
		{
			SetFocusedButton(ReturnTarget, true);
		}
	}
}

void UMordecaiTitleScreenWidget::HandleExpeditionScreenBack()
{
	ActiveExpeditionScreen.Reset();
	AMordecaiFrontEndBackdropCamera::SetFrontEndViewMode(GetWorld(), false);
	bForcePlayFocusOnNextActivate = true;
	if (PlayButton && PlayButton->GetIsEnabled())
	{
		SetFocusedButton(PlayButton, true);
	}
}

UPrimaryGameLayout* UMordecaiTitleScreenWidget::ResolvePrimaryLayout() const
{
	if (TestPrimaryLayout.IsValid())
	{
		return TestPrimaryLayout.Get();
	}
	return UPrimaryGameLayout::GetPrimaryGameLayout(GetOwningPlayer());
}

void UMordecaiTitleScreenWidget::BuildDefaultLayout()
{
	if (!WidgetTree)
	{
		return;
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TitleRootCanvas"));
	WidgetTree->RootWidget = Root;

	// 1. Wordmark plate at (160, 120), 760 x 368 with 4 corner rivets (V1: fits 2-line display + rule + tagline with full padding)
	const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
		CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme);
	WordmarkPlateOverlay = FMordecaiUIPrimitiveBuilder::Build(WidgetTree, PlateSpec, TEXT("WordmarkPlate"));
	if (UCanvasPanelSlot* PlateSlot = Root->AddChildToCanvas(WordmarkPlateOverlay))
	{
		PlateSlot->SetPosition(FVector2D(160.f, 120.f));
		PlateSlot->SetSize(FVector2D(760.f, 368.f));
	}

	UCanvasPanel* PlateCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WordmarkPlateCanvas"));
	if (UOverlaySlot* CanvasSlot = WordmarkPlateOverlay->AddChildToOverlay(PlateCanvas))
	{
		CanvasSlot->SetHorizontalAlignment(HAlign_Fill);
		CanvasSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Four 12px corner rivets (allowed on front-end menu plate)
	PlateRivets.Reset();
	const FVector2D RivetAnchors[4] = {
		FVector2D(0.f, 0.f), FVector2D(1.f, 0.f),
		FVector2D(0.f, 1.f), FVector2D(1.f, 1.f)
	};
	const FVector2D RivetOffsets[4] = {
		FVector2D(16.f, 16.f), FVector2D(-28.f, 16.f),
		FVector2D(16.f, -28.f), FVector2D(-28.f, -28.f)
	};
	for (int32 i = 0; i < 4; ++i)
	{
		UBorder* Rivet = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), FName(*FString::Printf(TEXT("PlateRivet_%d"), i)));
		Rivet->SetBrush(MakeTitleRoundedBrush(CurrentThemeColors.RimShade, 6.f, CurrentThemeColors.Ink, 2.f));
		PlateRivets.Add(Rivet);
		if (UCanvasPanelSlot* RSlot = PlateCanvas->AddChildToCanvas(Rivet))
		{
			RSlot->SetAnchors(FAnchors(RivetAnchors[i].X, RivetAnchors[i].Y, RivetAnchors[i].X, RivetAnchors[i].Y));
			RSlot->SetPosition(RivetOffsets[i]);
			RSlot->SetSize(FVector2D(12.f, 12.f));
		}
	}

	// Plate inner row: Seal (136px) + Wordmark column (padding 36 / 48 / 34 / 36)
	UHorizontalBox* PlateRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("WordmarkRow"));
	if (UCanvasPanelSlot* RowSlot = PlateCanvas->AddChildToCanvas(PlateRow))
	{
		RowSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		RowSlot->SetOffsets(FMargin(36.f, 36.f, 44.f, 34.f));
	}

	// Seal medallion (136x136 enamel disc rotated -8 deg, inner ring, 64px seal glyph)
	USizeBox* SealSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SealSize"));
	SealSize->SetWidthOverride(136.f);
	SealSize->SetHeightOverride(136.f);
	if (UHorizontalBoxSlot* SealSlot = PlateRow->AddChildToHorizontalBox(SealSize))
	{
		SealSlot->SetVerticalAlignment(VAlign_Center);
		SealSlot->SetPadding(FMargin(0.f, 0.f, 28.f, 0.f));
	}

	SealDiscBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SealDiscBorder"));
	SealDiscBorder->SetPadding(FMargin(8.f));
	SealDiscBorder->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	SealDiscBorder->SetRenderTransformAngle(-8.f);
	SealSize->AddChild(SealDiscBorder);

	SealInnerRingBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SealInnerRingBorder"));
	SealInnerRingBorder->SetHorizontalAlignment(HAlign_Center);
	SealInnerRingBorder->SetVerticalAlignment(VAlign_Center);
	SealDiscBorder->AddChild(SealInnerRingBorder);

	SealImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SealImage"));
	if (UTexture2D* SealTex = LoadSealGlyphTexture())
	{
		FSlateBrush SealBrush;
		SealBrush.SetResourceObject(SealTex);
		SealBrush.ImageSize = FVector2D(64.f, 64.f);
		SealImage->SetBrush(SealBrush);
	}
	SealInnerRingBorder->AddChild(SealImage);

	// Wordmark text column: TitleText ("Project Mordecai" ToUpper) + TitleRule (448x2) + TaglineText
	UVerticalBox* WordCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WordmarkColumn"));
	if (UHorizontalBoxSlot* WordSlot = PlateRow->AddChildToHorizontalBox(WordCol))
	{
		WordSlot->SetVerticalAlignment(VAlign_Center);
		WordSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	TitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TitleText"));
	MordecaiUITypography::Apply(TitleText, TEXT("tally_display"));
	TitleText->SetText(GetTitleCopy());
	TitleText->SetTextTransformPolicy(ETextTransformPolicy::ToUpper);
	TitleText->SetAutoWrapText(true);
	TitleText->SetWrapTextAt(500.f);
	TitleText->SetLineHeightPercentage(0.95f);
	TitleText->SetShadowOffset(FVector2D(0.f, 5.f));
	WordCol->AddChildToVerticalBox(TitleText);

	TitleRule = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TitleRule"));
	USizeBox* RuleSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TitleRuleSize"));
	RuleSize->SetWidthOverride(448.f);
	RuleSize->SetHeightOverride(2.f);
	RuleSize->AddChild(TitleRule);
	if (UVerticalBoxSlot* RuleSlot = WordCol->AddChildToVerticalBox(RuleSize))
	{
		RuleSlot->SetHorizontalAlignment(HAlign_Left);
		RuleSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 14.f));
	}

	TaglineText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("TaglineText"));
	MordecaiUITypography::Apply(TaglineText, TEXT("ui_title"));
	TaglineText->SetText(GetTaglineCopy());
	WordCol->AddChildToVerticalBox(TaglineText);

	// 2. Rail at (136, 536), 408 x 20 with caps overhanging 16px (visual x 120-560)
	RailCapLeft = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RailCapLeft"));
	if (UCanvasPanelSlot* CapL = Root->AddChildToCanvas(RailCapLeft))
	{
		CapL->SetPosition(FVector2D(120.f, 532.f));
		CapL->SetSize(FVector2D(24.f, 28.f));
	}
	RailCapRight = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RailCapRight"));
	if (UCanvasPanelSlot* CapR = Root->AddChildToCanvas(RailCapRight))
	{
		CapR->SetPosition(FVector2D(536.f, 532.f));
		CapR->SetSize(FVector2D(24.f, 28.f));
	}
	RailImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("RailImage"));
	if (UCanvasPanelSlot* RailSlot = Root->AddChildToCanvas(RailImage))
	{
		RailSlot->SetPosition(FVector2D(136.f, 536.f));
		RailSlot->SetSize(FVector2D(408.f, 20.f));
	}

	// 3. Threaded cord BEHIND menu tags: draw only in the gaps between rail, tags, and knot so the
	// cord is occluded behind the tags (including translucent disabled Options/Credits tags) per TitleScreen/README.md.
	CordImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("CordImage"));
	if (UCanvasPanelSlot* CordSlot = Root->AddChildToCanvas(CordImage))
	{
		CordSlot->SetPosition(FVector2D(179.f, 550.f));
		CordSlot->SetSize(FVector2D(6.f, 50.f));
	}
	CordGapSegments.Reset();
	const TPair<float, float> GapSpans[] = {
		{ 664.f, 28.f }, // Play -> Options gap
		{ 756.f, 28.f }, // Options -> Credits gap
		{ 848.f, 28.f }, // Credits -> Quit gap
		{ 940.f, 24.f }, // Quit -> Knot tail
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(GapSpans); ++i)
	{
		UImage* Seg = WidgetTree->ConstructWidget<UImage>(
			UImage::StaticClass(), FName(*FString::Printf(TEXT("CordGapSegment_%d"), i)));
		if (UCanvasPanelSlot* SegSlot = Root->AddChildToCanvas(Seg))
		{
			SegSlot->SetPosition(FVector2D(179.f, GapSpans[i].Key));
			SegSlot->SetSize(FVector2D(6.f, GapSpans[i].Value));
		}
		CordGapSegments.Add(Seg);
	}
	CordKnotImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("CordKnotImage"));
	if (UCanvasPanelSlot* KnotSlot = Root->AddChildToCanvas(CordKnotImage))
	{
		KnotSlot->SetPosition(FVector2D(175.f, 957.f));
		KnotSlot->SetSize(FVector2D(14.f, 14.f));
	}

	// 4. Four 360 x 64 menu tags at x = 160, y = 600, 92px pitch (28px gap)
	auto CreateMenuTag = [this, Root](FName WidgetName, FName ActionId, const FText& Label, float TopY, bool bUnavailable)
	{
		UMordecaiMenuTagButton* Btn = WidgetTree->ConstructWidget<UMordecaiMenuTagButton>(
			UMordecaiMenuTagButton::StaticClass(), WidgetName);
		Btn->SetActionId(ActionId);
		Btn->SetLabelText(Label);
		Btn->SetUnavailable(bUnavailable);
		if (UCanvasPanelSlot* BtnSlot = Root->AddChildToCanvas(Btn))
		{
			BtnSlot->SetPosition(FVector2D(160.f, TopY));
			BtnSlot->SetSize(FVector2D(360.f, 64.f));
		}
		return Btn;
	};

	PlayButton = CreateMenuTag(TEXT("PlayButton"), TEXT("Play"), GetPlayCopy(), 600.f, false);
	OptionsButton = CreateMenuTag(TEXT("OptionsButton"), TEXT("Options"), GetOptionsCopy(), 692.f, true);
	CreditsButton = CreateMenuTag(TEXT("CreditsButton"), TEXT("Credits"), GetCreditsCopy(), 784.f, true);
	QuitButton = CreateMenuTag(TEXT("QuitButton"), TEXT("Quit"), GetQuitCopy(), 876.f, false);

	// 5. Version stamp bottom-left (32, -32) — hidden by default in ALL builds (PM call 2026-12-10)
	VersionStampPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VersionStampPlate"));
	VersionStampPlate->SetPadding(FMargin(14.f, 8.f));
	VersionStampPlate->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* VerSlot = Root->AddChildToCanvas(VersionStampPlate))
	{
		VerSlot->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));
		VerSlot->SetAlignment(FVector2D(0.f, 1.f));
		VerSlot->SetPosition(FVector2D(32.f, -32.f));
		VerSlot->SetAutoSize(true);
	}

	UHorizontalBox* VerRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("VersionRow"));
	VersionStampPlate->AddChild(VerRow);

	VersionDevWell = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VersionDevWell"));
	VersionDevWell->SetPadding(FMargin(8.f, 2.f));
	VersionDevLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("VersionDevLabel"));
	MordecaiUITypography::Apply(VersionDevLabel, TEXT("ui_label"));
	VersionDevLabel->SetText(LOCTEXT("DevStampLabel", "Dev"));
	VersionDevWell->AddChild(VersionDevLabel);
	if (UHorizontalBoxSlot* S = VerRow->AddChildToHorizontalBox(VersionDevWell))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	VersionText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("VersionText"));
	MordecaiUITypography::Apply(VersionText, TEXT("num_s"));
	VersionText->SetText(FText::GetEmpty());
	if (UHorizontalBoxSlot* S = VerRow->AddChildToHorizontalBox(VersionText))
	{
		S->SetVerticalAlignment(VAlign_Center);
	}

	// 6. Hint bar bottom-right (-32, -32), height 52: UCommonBoundActionBar (P6 / AC-118.7)
	HintBarPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ActionBar"));
	ActionBar = HintBarPlate;
	HintBarPlate->SetPadding(FMargin(18.f, 10.f));
	if (UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(HintBarPlate))
	{
		HintSlot->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
		HintSlot->SetAlignment(FVector2D(1.f, 1.f));
		HintSlot->SetPosition(FVector2D(-32.f, -32.f));
		HintSlot->SetAutoSize(true);
	}

	BoundActionBar = WidgetTree->ConstructWidget<UMordecaiBoundActionBar>(
		UMordecaiBoundActionBar::StaticClass(), TEXT("TitleBoundActionBar"));
	BoundActionBar->SetFallbackHints({
		{ TEXT("FrontEnd_MoveVertical"), GetMoveHintCopy(), EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Down, EKeys::Gamepad_DPad_Down },
		{ TEXT("FrontEnd_Select"), GetSelectHintCopy(), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, FKey(), FKey() },
	});
	HintBarPlate->AddChild(BoundActionBar);
}

void UMordecaiTitleScreenWidget::WireButtons()
{
	if (bButtonsWired)
	{
		return;
	}
	bButtonsWired = true;

	if (PlayButton)
	{
		PlayButton->OnClicked().AddUObject(this, &ThisClass::HandlePlayClicked);
		PlayButton->OnFocusReceivedNative.AddUObject(this, &ThisClass::HandleMenuTagFocusReceived);
	}
	// OptionsButton & CreditsButton intentionally remain disabled/non-focusable with NO Lyra route until US-113+
	if (OptionsButton)
	{
		OptionsButton->SetUnavailable(true);
	}
	if (CreditsButton)
	{
		CreditsButton->SetUnavailable(true);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked().AddUObject(this, &ThisClass::HandleQuitRequested);
		QuitButton->OnFocusReceivedNative.AddUObject(this, &ThisClass::HandleMenuTagFocusReceived);
	}
}

void UMordecaiTitleScreenWidget::RegisterFrontEndUIActions()
{
	if (bUIActionsRegistered)
	{
		return;
	}
	UDataTable* ActionTable = UMordecaiBoundActionBar::GetFrontEndActionsDataTable();
	if (!ActionTable)
	{
		return;
	}
	FrontEndActionsTable = ActionTable;
	bUIActionsRegistered = true;

	auto RegisterRow = [this, ActionTable](FName RowName, bool bDisplayInBar, const FText& Label, FSimpleDelegate Callback)
	{
		FDataTableRowHandle Handle;
		Handle.DataTable = ActionTable;
		Handle.RowName = RowName;
		FBindUIActionArgs Args(Handle, bDisplayInBar, Callback);
		Args.OverrideDisplayName = Label;
		RegisterUIActionBinding(Args);
	};

	RegisterRow(TEXT("FrontEnd_MoveVertical"), true, GetMoveHintCopy(),
		FSimpleDelegate::CreateWeakLambda(this, [this]() { MoveFocusVertical(-1); }));
	RegisterRow(TEXT("FrontEnd_MoveDown"), false, GetMoveHintCopy(),
		FSimpleDelegate::CreateWeakLambda(this, [this]() { MoveFocusVertical(+1); }));
	RegisterRow(TEXT("FrontEnd_Select"), true, GetSelectHintCopy(),
		FSimpleDelegate::CreateUObject(this, &ThisClass::ActivateFocusedButton));
}

void UMordecaiTitleScreenWidget::ActivateFocusedButton()
{
	UMordecaiMenuTagButton* Target = (FocusedButton.IsValid() && FocusedButton->GetIsEnabled())
		? FocusedButton.Get()
		: PlayButton.Get();
	if (!Target || !Target->GetIsEnabled())
	{
		return;
	}
	if (Target == PlayButton.Get())
	{
		HandlePlayClicked();
	}
	else if (Target == QuitButton.Get())
	{
		HandleQuitRequested();
	}
}

void UMordecaiTitleScreenWidget::HandleMenuTagFocusReceived(UMordecaiMenuTagButton* Button)
{
	if (Button && Button->GetIsEnabled() && !Button->IsUnavailable())
	{
		FocusedButton = Button;
		for (UMordecaiMenuTagButton* Btn : GetMenuButtons())
		{
			if (Btn && Btn != Button)
			{
				Btn->SetVisualFocusForPreview(false);
			}
		}
	}
}

void UMordecaiTitleScreenWidget::SetFocusedButton(UMordecaiMenuTagButton* Target, bool bSetKeyboardFocus)
{
	FocusedButton = Target;
	for (UMordecaiMenuTagButton* Btn : GetMenuButtons())
	{
		if (Btn)
		{
			Btn->SetVisualFocusForPreview(Btn == Target);
		}
	}
	if (bSetKeyboardFocus && Target && Target->GetIsEnabled() && Target->GetIsFocusable())
	{
		Target->SetKeyboardFocus();
	}
}

void UMordecaiTitleScreenWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	const float OutlineWidth = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;

	if (WordmarkPlateOverlay)
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			WordmarkPlateOverlay,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme));
	}
	for (UBorder* Rivet : PlateRivets)
	{
		if (Rivet)
		{
			Rivet->SetBrush(MakeTitleRoundedBrush(Colors.RimShade, 6.f, Colors.Ink, 2.f));
		}
	}
	if (SealDiscBorder)
	{
		SealDiscBorder->SetBrush(MakeTitleRoundedBrush(Colors.Enamel, 68.f, Colors.Ink, OutlineWidth));
	}
	if (SealInnerRingBorder)
	{
		SealInnerRingBorder->SetBrush(MakeTitleRoundedBrush(FLinearColor::Transparent, 60.f, Colors.InkMuted, 2.f));
	}
	if (SealImage)
	{
		SealImage->SetColorAndOpacity(Colors.Ink);
	}
	if (TitleText)
	{
		TitleText->SetColorAndOpacity(FSlateColor(Colors.Text));
		TitleText->SetShadowColorAndOpacity(Colors.Ink);
	}
	if (TitleRule)
	{
		FLinearColor RuleColor = Colors.Rim;
		RuleColor.A = Theme == EMordecaiUITheme::HighContrast ? 1.f : 0.5f;
		TitleRule->SetColorAndOpacity(RuleColor);
	}
	if (TaglineText)
	{
		TaglineText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (RailImage)
	{
		RailImage->SetBrush(MakeTitleRoundedBrush(Colors.Plate, 10.f, Colors.Ink, OutlineWidth));
	}
	if (RailCapLeft)
	{
		RailCapLeft->SetBrush(MakeTitleRoundedBrush(Colors.PlateRaised, 8.f, Colors.Ink, OutlineWidth));
	}
	if (RailCapRight)
	{
		RailCapRight->SetBrush(MakeTitleRoundedBrush(Colors.PlateRaised, 8.f, Colors.Ink, OutlineWidth));
	}
	const FSlateBrush CordBrush = MakeTitleRoundedBrush(Colors.Rim, 1.f, Colors.Ink, 1.f);
	if (CordImage)
	{
		CordImage->SetBrush(CordBrush);
	}
	for (UImage* Seg : CordGapSegments)
	{
		if (Seg)
		{
			Seg->SetBrush(CordBrush);
		}
	}
	if (CordKnotImage)
	{
		CordKnotImage->SetBrush(MakeTitleRoundedBrush(Colors.Rim, 7.f, Colors.Ink, 2.f));
	}
	if (VersionStampPlate)
	{
		VersionStampPlate->SetBrush(MakeTitleRoundedBrush(Colors.Plate, 10.f, Colors.Ink, OutlineWidth));
	}
	if (VersionDevWell)
	{
		VersionDevWell->SetBrush(MakeTitleRoundedBrush(Colors.Well, 6.f, Colors.Lip, 2.f));
	}
	if (VersionDevLabel)
	{
		VersionDevLabel->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (VersionText)
	{
		VersionText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (HintBarPlate)
	{
		HintBarPlate->SetBrush(MakeTitleRoundedBrush(Colors.Plate, 10.f, Colors.Ink, OutlineWidth));
	}
	if (BoundActionBar)
	{
		BoundActionBar->ApplyExplicitTheme(Theme, Colors);
	}
	for (UMordecaiMenuTagButton* Btn : GetMenuButtons())
	{
		if (Btn)
		{
			Btn->ApplyExplicitTheme(Theme, Colors);
		}
	}
}

#undef LOCTEXT_NAMESPACE
