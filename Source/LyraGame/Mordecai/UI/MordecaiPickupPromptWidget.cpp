// Project Mordecai — Pickup Prompt Widget (US-079, US-104)

#include "Mordecai/UI/MordecaiPickupPromptWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/Playtest/MordecaiPlaytestCaptureSubsystem.h"
#include "Mordecai/UI/MordecaiPauseMenuSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiPickupPromptWidget)

#define LOCTEXT_NAMESPACE "MordecaiPickupPrompt"

// ---------------------------------------------------------------------------
// Prompt composition
// ---------------------------------------------------------------------------

FText UMordecaiPickupPromptWidget::MakePromptText(const FText& ItemDisplayName)
{
	return FText::Format(LOCTEXT("PickupPromptFormat", "Pick up {0}"), ItemDisplayName);
}

FText UMordecaiPickupPromptWidget::GetInventoryHintText()
{
	return LOCTEXT("InventoryHint", "Inventory");
}

FText UMordecaiPickupPromptWidget::GetInventoryHintTextForDevice(EMordecaiKeycapDeviceFamily DeviceFamily)
{
	if (DeviceFamily == EMordecaiKeycapDeviceFamily::KeyboardMouse)
	{
		return GetInventoryHintText();
	}
	return LOCTEXT("MenuHint", "Menu");
}

FText UMordecaiPickupPromptWidget::GetActiveInventoryHintText() const
{
	return GetInventoryHintTextForDevice(ActiveDeviceFamily);
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UMordecaiPickupPromptWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this, BoundThemeSubsystem, ThemeChangedHandle,
		this, &UMordecaiPickupPromptWidget::ApplyTheme);
	BindCommonInput();
	UGameInstance* GI = GetGameInstance();
	if (!GI && GetWorld())
	{
		GI = GetWorld()->GetGameInstance();
	}
	if (GI)
	{
		BindToPauseMenu(GI->GetSubsystem<UMordecaiPauseMenuSubsystem>());
	}
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::NativeDestruct()
{
	Unbind();
	UnbindCommonInput();
	UnbindPauseMenu();
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

// ---------------------------------------------------------------------------
// Binding
// ---------------------------------------------------------------------------

void UMordecaiPickupPromptWidget::BindToInteraction(UMordecaiPickupInteractionComponent* Interaction)
{
	Unbind();

	if (!Interaction)
	{
		return;
	}

	BoundInteraction = Interaction;
	Interaction->OnFocusedPickupChanged.AddDynamic(this, &UMordecaiPickupPromptWidget::HandleFocusedPickupChanged);

	// Prime from the current focus state
	HandleFocusedPickupChanged(Interaction->GetFocusedPickup(),
		Interaction->GetFocusedPickup() ? Interaction->GetFocusedPickup()->GetItemDisplayName() : FText::GetEmpty());
}

void UMordecaiPickupPromptWidget::Unbind()
{
	if (UMordecaiPickupInteractionComponent* Interaction = BoundInteraction.Get())
	{
		Interaction->OnFocusedPickupChanged.RemoveDynamic(this, &UMordecaiPickupPromptWidget::HandleFocusedPickupChanged);
	}
	BoundInteraction.Reset();
}

void UMordecaiPickupPromptWidget::BindCommonInput()
{
	UnbindCommonInput();
	if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
	{
		if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer))
		{
			BoundCommonInput = CommonInput;
			InputMethodChangedHandle = CommonInput->OnInputMethodChangedNative.AddUObject(
				this, &UMordecaiPickupPromptWidget::HandleInputMethodChanged);
			GamepadChangedHandle = CommonInput->GetOnGamepadChangeDetected().AddUObject(
				this, &UMordecaiPickupPromptWidget::HandleGamepadChanged);
		}
	}
}

void UMordecaiPickupPromptWidget::UnbindCommonInput()
{
	if (UCommonInputSubsystem* CommonInput = BoundCommonInput.Get())
	{
		if (InputMethodChangedHandle.IsValid())
		{
			CommonInput->OnInputMethodChangedNative.Remove(InputMethodChangedHandle);
		}
		if (GamepadChangedHandle.IsValid())
		{
			CommonInput->GetOnGamepadChangeDetected().Remove(GamepadChangedHandle);
		}
	}
	InputMethodChangedHandle.Reset();
	GamepadChangedHandle.Reset();
	BoundCommonInput.Reset();
}

void UMordecaiPickupPromptWidget::BindToPauseMenu(UMordecaiPauseMenuSubsystem* PauseMenuSubsystem)
{
	UnbindPauseMenu();
	if (!PauseMenuSubsystem)
	{
		bSuppressedByPauseMenu = false;
		RefreshVisuals();
		return;
	}
	BoundPauseMenuSubsystem = PauseMenuSubsystem;
	PauseMenuOpenChangedHandle = PauseMenuSubsystem->OnPauseMenuOpenChanged.AddUObject(
		this, &UMordecaiPickupPromptWidget::HandlePauseMenuOpenChanged);
	bSuppressedByPauseMenu = PauseMenuSubsystem->IsMenuOpen();
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::UnbindPauseMenu()
{
	if (UMordecaiPauseMenuSubsystem* PauseSub = BoundPauseMenuSubsystem.Get())
	{
		if (PauseMenuOpenChangedHandle.IsValid())
		{
			PauseSub->OnPauseMenuOpenChanged.Remove(PauseMenuOpenChangedHandle);
		}
	}
	PauseMenuOpenChangedHandle.Reset();
	BoundPauseMenuSubsystem.Reset();
}

void UMordecaiPickupPromptWidget::HandlePauseMenuOpenChanged(bool bIsOpen)
{
	bSuppressedByPauseMenu = bIsOpen;
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::HandleInputMethodChanged(ECommonInputType NewInputType)
{
	(void)NewInputType;
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::HandleGamepadChanged(FName NewGamepadName)
{
	(void)NewGamepadName;
	RefreshVisuals();
}

EMordecaiKeycapDeviceFamily UMordecaiPickupPromptWidget::ComputeCurrentDeviceFamily() const
{
	if (PreviewDeviceFamilyOverride.IsSet())
	{
		return PreviewDeviceFamilyOverride.GetValue();
	}
	const UCommonInputSubsystem* CommonInput = BoundCommonInput.Get();
	if (!CommonInput)
	{
		if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
		{
			CommonInput = UCommonInputSubsystem::Get(LocalPlayer);
		}
	}
	if (CommonInput)
	{
		return UMordecaiKeycapWidget::ResolveDeviceFamily(
			CommonInput->GetCurrentInputType(),
			CommonInput->GetCurrentGamepadName());
	}
	return EMordecaiKeycapDeviceFamily::KeyboardMouse;
}

// ---------------------------------------------------------------------------
// Internal
// ---------------------------------------------------------------------------

void UMordecaiPickupPromptWidget::HandleFocusedPickupChanged(AMordecaiItemPickup* FocusedPickup, const FText& ItemDisplayName)
{
	bPromptVisible = FocusedPickup != nullptr;
	CachedPromptText = bPromptVisible ? MakePromptText(ItemDisplayName) : FText::GetEmpty();
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::BuildDefaultLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	const FMordecaiUIThemeColors Colors = FMordecaiUIThemeColors::MakeDiorama();
	auto Place = [Root](UWidget* Widget, FVector2D Position, FVector2D Size, int32 ZOrder = 0)
		-> UCanvasPanelSlot*
	{
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Widget))
		{
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
			Slot->SetAutoSize(false);
			Slot->SetZOrder(ZOrder);
			return Slot;
		}
		return nullptr;
	};

	UOverlay* Tag = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Tag(
			Colors, EMordecaiUIPrintDepth::HUD, EMordecaiUITheme::Diorama),
		TEXT("PromptTag"));
	PromptTag = Tag;
	if (UCanvasPanelSlot* TagSlot = Place(
		Tag, FVector2D(-180.f, 0.f), FVector2D(540.f, 60.f), 0))
	{
		TagSlot->SetAnchors(FAnchors(1.f, 0.5f));
		TagSlot->SetAlignment(FVector2D(1.f, 0.5f));
		TagSlot->SetAutoSize(true);
	}

	UHorizontalBox* PromptRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("PromptContentRow"));
	if (UOverlaySlot* RowSlot = Tag->AddChildToOverlay(PromptRow))
	{
		RowSlot->SetPadding(FMargin(40.f, 0.f, 16.f, 0.f));
		RowSlot->SetHorizontalAlignment(HAlign_Right);
		RowSlot->SetVerticalAlignment(VAlign_Center);
	}

	InteractKeycap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
		UMordecaiKeycapWidget::StaticClass(), TEXT("InteractKey"));
	InteractKeycap->SetAction(EMordecaiKeycapAction::Interact);
	InteractKey = InteractKeycap;
	USizeBox* InteractKeyBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("InteractKeyBox"));
	InteractKeyBox->SetWidthOverride(40.f);
	InteractKeyBox->SetHeightOverride(40.f);
	InteractKeyBox->AddChild(InteractKeycap);
	if (UHorizontalBoxSlot* KeyBoxSlot = PromptRow->AddChildToHorizontalBox(InteractKeyBox))
	{
		KeyBoxSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		KeyBoxSlot->SetVerticalAlignment(VAlign_Center);
		KeyBoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
	}

	PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptText"));
	PromptText->SetJustification(ETextJustify::Right);
	PromptText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	PromptText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	FSlateFontInfo PromptFont = PromptText->GetFont();
	PromptFont.Size = 17;
	PromptText->SetFont(PromptFont);
	// F_Tally_UI's glyph box sits high inside its line metrics; retain centered
	// layout while optically centering the rendered one-line copy in the tag.
	PromptText->SetRenderTranslation(FVector2D(0.f, 6.f));
	USizeBox* PromptTextBox = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("PromptTextBox"));
	PromptTextBox->SetMaxDesiredWidth(484.f);
	PromptTextBox->SetMinDesiredHeight(60.f);
	if (USizeBoxSlot* PromptTextSlot = Cast<USizeBoxSlot>(PromptTextBox->AddChild(PromptText)))
	{
		PromptTextSlot->SetVerticalAlignment(VAlign_Center);
	}
	if (UHorizontalBoxSlot* TextSlot = PromptRow->AddChildToHorizontalBox(PromptTextBox))
	{
		TextSlot->SetVerticalAlignment(VAlign_Center);
		TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
	}

	PromptSocket = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("PromptSocket"));
	PromptSocket->SetVisibility(ESlateVisibility::Collapsed);
	Place(PromptSocket, FVector2D(500.f, 19.f), FVector2D(22.f), 2);

	UOverlay* Pill = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Pill(
			Colors, EMordecaiUIPrintDepth::HUD, EMordecaiUITheme::Diorama),
		TEXT("HintPill"));
	HintPill = Pill;
	Place(Pill, FVector2D(552.f, 10.f), FVector2D(151.f, 40.f), 0);

	// Decision #5: I + "Inventory" on keyboard/mouse; Start/Menu + "Menu" on gamepad.
	HintKeycap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
		UMordecaiKeycapWidget::StaticClass(), TEXT("HintKey"));
	HintKeycap->SetKeyBindings(EKeys::I, EKeys::Gamepad_Special_Right);
	HintKey = HintKeycap;
	Place(HintKeycap, FVector2D(560.f, 15.f), FVector2D(30.f, 30.f), 2);

	InventoryHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InventoryHintText"));
	InventoryHintText->SetJustification(ETextJustify::Left);
	InventoryHintText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	InventoryHintText->SetText(GetInventoryHintText());
	FSlateFontInfo HintFont = InventoryHintText->GetFont();
	HintFont.Size = 15;
	InventoryHintText->SetFont(HintFont);
	Place(InventoryHintText, FVector2D(596.f, 18.f), FVector2D(100.f, 24.f), 1);
}

void UMordecaiPickupPromptWidget::SetGalleryPreviewPrompt(const FText& Prompt)
{
	CachedPromptText = Prompt;
	bPromptVisible = !Prompt.IsEmpty();
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::SetGalleryPreviewDeviceFamily(EMordecaiKeycapDeviceFamily DeviceFamily)
{
	PreviewDeviceFamilyOverride = DeviceFamily;
	if (InteractKeycap)
	{
		InteractKeycap->SetPreviewDeviceFamily(DeviceFamily);
	}
	if (HintKeycap)
	{
		HintKeycap->SetPreviewDeviceFamily(DeviceFamily);
	}
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::ClearGalleryPreviewDeviceFamily()
{
	PreviewDeviceFamilyOverride.Reset();
	if (InteractKeycap)
	{
		InteractKeycap->ClearPreviewDeviceFamily();
	}
	if (HintKeycap)
	{
		HintKeycap->ClearPreviewDeviceFamily();
	}
	RefreshVisuals();
}

void UMordecaiPickupPromptWidget::RefreshVisuals()
{
	ActiveDeviceFamily = ComputeCurrentDeviceFamily();
	const bool bShowPickupPrompt = bPromptVisible
		&& !bSuppressedByPauseMenu
		&& !FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested();

	if (PromptText)
	{
		PromptText->SetText(CachedPromptText);
		PromptText->SetVisibility(bShowPickupPrompt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (InteractKey)
	{
		InteractKey->SetVisibility(bShowPickupPrompt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (PromptTag)
	{
		PromptTag->SetVisibility(
			bShowPickupPrompt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (InventoryHintText)
	{
		InventoryHintText->SetText(GetInventoryHintTextForDevice(ActiveDeviceFamily));
		InventoryHintText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (HintKey)
	{
		HintKey->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (HintPill)
	{
		HintPill->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UMordecaiPickupPromptWidget::ApplyTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (UOverlay* Tag = Cast<UOverlay>(PromptTag))
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			Tag,
			FMordecaiUIPrimitiveBuilder::Tag(
				Colors, EMordecaiUIPrintDepth::HUD, Theme));
	}
	if (UOverlay* Pill = Cast<UOverlay>(HintPill))
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			Pill,
			FMordecaiUIPrimitiveBuilder::Pill(
				Colors, EMordecaiUIPrintDepth::HUD, Theme));
	}
	if (InteractKeycap)
	{
		InteractKeycap->ApplyExplicitTheme(Theme, Colors);
	}
	if (HintKeycap)
	{
		HintKeycap->ApplyExplicitTheme(Theme, Colors);
	}
	MordecaiUITypography::Apply(PromptText, TEXT("ui_body"));
	if (PromptText)
	{
		FSlateFontInfo Font = PromptText->GetFont();
		Font.TypefaceFontName = TEXT("Bold");
		PromptText->SetFont(Font);
		PromptText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}
	MordecaiUITypography::Apply(InventoryHintText, TEXT("ui_label"));
	if (InventoryHintText)
	{
		InventoryHintText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	RefreshVisuals();
}

#undef LOCTEXT_NAMESPACE
