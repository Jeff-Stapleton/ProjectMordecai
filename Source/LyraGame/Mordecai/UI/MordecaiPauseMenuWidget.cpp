// Project Mordecai — Pause Menu Widget (US-069, US-079, US-108 Tin Tally Pause Shell)

#include "Mordecai/UI/MordecaiPauseMenuWidget.h"

#include "AbilitySystemInterface.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Input/CommonUIInputTypes.h"
#include "InputCoreTypes.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/MordecaiPlayerState.h"
#include "Mordecai/UI/MordecaiCharacterSheetWidget.h"
#include "Mordecai/UI/MordecaiFeatDisplayWidget.h"
#include "Mordecai/UI/MordecaiInventoryWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuPlaceholderWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuSubsystem.h"
#include "Mordecai/UI/MordecaiSkillTreeWidget.h"
#include "Mordecai/UI/MordecaiTabButton.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiPauseMenuWidget)

#define LOCTEXT_NAMESPACE "MordecaiPauseMenu"

namespace MordecaiPauseShellHelpers
{
	FSlateBrush MakeRoundedBrush(
		const FLinearColor& Fill,
		const FVector4& Radii,
		const FLinearColor& Outline = FLinearColor::Transparent,
		float OutlineWidth = 0.f,
		bool bHalfHeight = false)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = bHalfHeight
			? FSlateBrushOutlineSettings(FSlateColor(Outline), OutlineWidth)
			: FSlateBrushOutlineSettings(Radii, FSlateColor(Outline), OutlineWidth);
		return Brush;
	}

	FSlateBrush MakeSolidBoxBrush(
		const FLinearColor& Fill,
		const FLinearColor& Outline = FLinearColor::Transparent,
		float OutlineWidth = 0.f)
	{
		return MakeRoundedBrush(Fill, FVector4(0.f), Outline, OutlineWidth, false);
	}

	FLinearColor MakePrintColor(const FMordecaiUIThemeColors& Colors, EMordecaiUITheme Theme)
	{
		FLinearColor Result = Colors.Ink;
		Result.A = Theme == EMordecaiUITheme::HighContrast ? 1.f : 0.55f;
		return Result;
	}

	// Folder tab button style: white-tinted rounded top corners + ink outline so
	// UButton::SetBackgroundColor(Enamel / PlateRaised) renders exact theme fills
	// while keeping Button->GetBackgroundColor() inspectable by tests.
	FButtonStyle MakeFolderTabStyle(
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme,
		bool bActive)
	{
		const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
		const FVector4 TabRadii(10.f, 10.f, 0.f, 0.f);
		FButtonStyle Style;
		Style.Normal = MakeRoundedBrush(FLinearColor::White, TabRadii, Colors.Ink, OutlineW);
		Style.Hovered = MakeRoundedBrush(
			bActive ? FLinearColor::White : FLinearColor(1.12f, 1.12f, 1.12f, 1.f),
			TabRadii,
			bActive ? Colors.Focus : Colors.Rim,
			OutlineW);
		Style.Pressed = MakeRoundedBrush(
			FLinearColor(0.92f, 0.92f, 0.92f, 1.f),
			TabRadii,
			Colors.Ink,
			OutlineW);
		Style.NormalPadding = FMargin(16.f, bActive ? 10.f : 8.f, 16.f, bActive ? 10.f : 8.f);
		Style.PressedPadding = FMargin(16.f, 11.f, 16.f, 7.f);
		return Style;
	}
}

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

UMordecaiPauseMenuWidget::UMordecaiPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Menu input mode — blocks game input, shows mouse cursor (AC-069.1)
	InputConfig = ELyraWidgetInputMode::Menu;

	// Keep CommonUI back-stack semantics. NativeOnInitialized registers consuming press/release
	// bindings for Escape and gamepad B before this base class registers its press-time default
	// back handler in NativeConstruct; held close keys therefore stay owned by the menu through
	// release, then NativeOnDeactivated closes it through the subsystem (AC-069.10, issue #178).
	bIsBackHandler = true;
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UMordecaiPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	InitializeTabs();

	if (UMordecaiUIThemeSubsystem* ThemeSubsystem = UMordecaiUIThemeSubsystem::ResolveForWidget(this))
	{
		CurrentTheme = ThemeSubsystem->GetActiveTheme();
		CurrentThemeColors = ThemeSubsystem->GetActiveColors();
	}
	else
	{
		CurrentTheme = EMordecaiUITheme::Diorama;
		CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	}

	EnsureDefaultLayout();
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	RebuildTabBar();
	RebuildContentArea();

	// Registered once (Lyra's pattern, LyraHUDLayout): the handles live as long as this pooled widget, and
	// UCommonUserWidget re-attaches them to the action router on every Slate rebuild (each reopen). Registering
	// again in NativeConstruct would duplicate them. No action router headless: the handles stay invalid there.
	for (const FBindUIActionArgs& BindArgs : MakeUIActionBindingArgs())
	{
		RegisterUIActionBinding(BindArgs);
	}
}

void UMordecaiPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&UMordecaiPauseMenuWidget::ApplyTheme);

	BindCommonInput();
}

void UMordecaiPauseMenuWidget::NativeDestruct()
{
	UnbindCommonInput();
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiPauseMenuWidget::InitializeTabs()
{
	InitDefaultTabs();

	// Replace placeholders with real content widgets:
	// "character" tab — character sheet (US-066)
	UMordecaiCharacterSheetWidget::RegisterWithPauseMenu(this);
	// "skills" tab — live ranks from the PlayerState SkillComponent (US-067)
	UMordecaiSkillTreeWidget::RegisterWithPauseMenu(this);
	// "feats" tab — unlocked/locked rows from the PlayerState FeatComponent (US-068)
	UMordecaiFeatDisplayWidget::RegisterWithPauseMenu(this);
	// "inventory" tab — inventory flat list + ledger (US-071/US-079)
	UMordecaiInventoryWidget::RegisterWithPauseMenu(this);
}

void UMordecaiPauseMenuWidget::NativeOnActivated()
{
	// CommonUI pools this widget on UI.Layer.Menu: a reopen reuses this instance without NativeOnInitialized, and
	// SetActiveTab keeps the content instance of an unchanged tab. Rebind the active tab to the current pawn on
	// every activation, or a reopened inventory shows the last open's rows (US-094, issue #28).
	BindTabContent(CurrentContentWidget);

	if (UCommonInputSubsystem* CommonInput = BoundCommonInputSubsystem.Get())
	{
		RefreshDevicePromptVisibility(CommonInput->GetCurrentInputType());
	}

	// Only an I press made in this open menu closes it (US-095)
	bInventoryCloseArmed = false;
	bPauseCloseArmed = false;
	bBackCloseArmed = false;

	Super::NativeOnActivated();
}

void UMordecaiPauseMenuWidget::NativeOnDeactivated()
{
	bInventoryCloseArmed = false;
	bPauseCloseArmed = false;
	bBackCloseArmed = false;

	// A closed menu does not listen to the pawn; the next activation rebinds (US-094)
	UnbindTabContent(CurrentContentWidget);

	// Any close binding deactivates this widget; notify the subsystem to unpause and pop it (AC-069.10)
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UMordecaiPauseMenuSubsystem* Sub = GI->GetSubsystem<UMordecaiPauseMenuSubsystem>())
		{
			Sub->ClosePauseMenu();
		}
	}

	Super::NativeOnDeactivated();
}

// ---------------------------------------------------------------------------
// Tab API — delegates to TabModel
// ---------------------------------------------------------------------------

void UMordecaiPauseMenuWidget::RegisterTab(FName TabId, FText TabDisplayName, TSubclassOf<UUserWidget> ContentWidgetClass)
{
	TabModel.RegisterTab(TabId, TabDisplayName, ContentWidgetClass);
	RebuildTabBar();
	RebuildContentArea();
}

void UMordecaiPauseMenuWidget::UnregisterTab(FName TabId)
{
	TabModel.UnregisterTab(TabId);
	RebuildTabBar();
	RebuildContentArea();
}

FName UMordecaiPauseMenuWidget::GetActiveTabId() const
{
	return TabModel.ActiveTabId;
}

void UMordecaiPauseMenuWidget::SetActiveTab(FName TabId)
{
	TabModel.SetActiveTab(TabId);
	RebuildTabBar();
	RebuildContentArea();
}

int32 UMordecaiPauseMenuWidget::GetTabCount() const
{
	return TabModel.GetTabCount();
}

void UMordecaiPauseMenuWidget::SelectPreviousTab()
{
	if (TabModel.CycleActiveTab(-1))
	{
		RebuildTabBar();
		RebuildContentArea();
	}
}

void UMordecaiPauseMenuWidget::SelectNextTab()
{
	if (TabModel.CycleActiveTab(1))
	{
		RebuildTabBar();
		RebuildContentArea();
	}
}

// ---------------------------------------------------------------------------
// CommonUI UI actions (US-095)
// ---------------------------------------------------------------------------

TArray<FBindUIActionArgs> UMordecaiPauseMenuWidget::MakeUIActionBindingArgs()
{
	// Defaults: fire on IE_Pressed, Menu input mode, consume the key, not persistent (live only while this menu is the
	// active root). Keys come from the tags' CommonUIInputSettings InputActions entries (Config/DefaultInput.ini); no
	// action bar shows them.
	TArray<FBindUIActionArgs> Args;
	Args.Emplace(FUIActionTag::ConvertChecked(MordecaiGameplayTags::UIAction_PauseMenu_PreviousTab), false,
		FSimpleDelegate::CreateUObject(this, &ThisClass::SelectPreviousTab));
	Args.Emplace(FUIActionTag::ConvertChecked(MordecaiGameplayTags::UIAction_PauseMenu_NextTab), false,
		FSimpleDelegate::CreateUObject(this, &ThisClass::SelectNextTab));

	// I closes on the key-up of a press made in the open menu. Closing on the press would let the OS repeats of a held
	// I reach the game once the menu is gone, where the Inventory action's Started reopens it. Closing on any key-up
	// would close the menu on the key-up of the I press that opened it.
	const FUIActionTag InventoryTag = FUIActionTag::ConvertChecked(MordecaiGameplayTags::UIAction_PauseMenu_Inventory);
	Args.Emplace(InventoryTag, false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleInventoryPressed));
	FBindUIActionArgs& InventoryReleased = Args.Emplace_GetRef(InventoryTag, false,
		FSimpleDelegate::CreateUObject(this, &ThisClass::HandleInventoryReleased));
	InventoryReleased.KeyEvent = IE_Released;

	// These press bindings MUST be registered here in NativeOnInitialized. UUserWidget calls it before
	// NativeConstruct, where UCommonActivatableWidget registers its press-time default back handler. The earlier
	// consuming bindings therefore arm Escape/Start and B before that handler can deactivate the menu; their matching
	// releases close it after the entire hold has been consumed. Registering them in NativeConstruct would be too late.
	// Separate arm flags prevent a lost key-up for one action from letting another action's release close the menu.
	const FUIActionTag PauseTag = FUIActionTag::ConvertChecked(
		FGameplayTag::RequestGameplayTag(TEXT("UI.Action.Escape")));
	Args.Emplace(PauseTag, false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandlePauseClosePressed));
	FBindUIActionArgs& PauseReleased = Args.Emplace_GetRef(PauseTag, false,
		FSimpleDelegate::CreateUObject(this, &ThisClass::HandlePauseCloseReleased));
	PauseReleased.KeyEvent = IE_Released;

	const FUIActionTag BackTag = FUIActionTag::ConvertChecked(MordecaiGameplayTags::UIAction_PauseMenu_Back);
	Args.Emplace(BackTag, false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleBackClosePressed));
	FBindUIActionArgs& BackReleased = Args.Emplace_GetRef(BackTag, false,
		FSimpleDelegate::CreateUObject(this, &ThisClass::HandleBackCloseReleased));
	BackReleased.KeyEvent = IE_Released;
	return Args;
}

TArray<FName> UMordecaiPauseMenuWidget::GetUIActionBindingNames() const
{
	TArray<FName> Names;
	for (const FUIActionBindingHandle& Handle : GetActionBindings())
	{
		if (Handle.IsValid())
		{
			Names.Add(Handle.GetActionName());
		}
	}
	return Names;
}

void UMordecaiPauseMenuWidget::HandleInventoryPressed()
{
	bInventoryCloseArmed = true;
}

void UMordecaiPauseMenuWidget::HandleInventoryReleased()
{
	if (!bInventoryCloseArmed)
	{
		return; // the key-up of the I press that opened the menu
	}
	bInventoryCloseArmed = false;

	// What the default back action does (UCommonActivatableWidget::NativeOnHandleBackAction): NativeOnDeactivated
	// then closes the menu through the subsystem (unpause, remember the tab, pop)
	DeactivateWidget();
}

void UMordecaiPauseMenuWidget::HandlePauseClosePressed()
{
	bPauseCloseArmed = true;
}

void UMordecaiPauseMenuWidget::HandlePauseCloseReleased()
{
	if (!bPauseCloseArmed)
	{
		return; // the release of the Escape/Start press that opened the menu
	}
	bPauseCloseArmed = false;
	DeactivateWidget();
}

void UMordecaiPauseMenuWidget::HandleBackClosePressed()
{
	bBackCloseArmed = true;
}

void UMordecaiPauseMenuWidget::HandleBackCloseReleased()
{
	if (!bBackCloseArmed)
	{
		return; // the release of a B press that did not begin in this open menu
	}
	bBackCloseArmed = false;
	DeactivateWidget();
}

// ---------------------------------------------------------------------------
// Internal — Layout (US-108 Tin Tally PauseShell)
// ---------------------------------------------------------------------------

void UMordecaiPauseMenuWidget::HandleTabButtonClicked(FName TabId)
{
	SetActiveTab(TabId);
}

void UMordecaiPauseMenuWidget::InitDefaultTabs()
{
	TabModel.InitDefaults(UMordecaiPauseMenuPlaceholderWidget::StaticClass());
}

void UMordecaiPauseMenuWidget::EnsureDefaultLayout()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return; // Blueprint provided a tree — BindWidgetOptional members drive it
	}

	using namespace MordecaiPauseShellHelpers;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 1) Full-screen flat veil over the real HUD on UI.Layer.Game (AC-108.1, AC-108.6).
	BackgroundDim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BackgroundDim"));
	BackgroundDim->SetBrushColor(CurrentThemeColors.Veil);
	if (UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(BackgroundDim))
	{
		DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		DimSlot->SetOffsets(FMargin(0.f));
	}

	// 2) Hanging nameplate strings: x 863-867 & 1053-1057, y 0-145 at 1920x1080 (AC-108.1).
	auto AddString = [&](FName Name, float OffsetX) -> UBorder*
	{
		UBorder* StringBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		StringBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(StringBorder))
		{
			Slot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
			Slot->SetAlignment(FVector2D(0.5f, 0.f));
			Slot->SetAutoSize(false);
			Slot->SetPosition(FVector2D(OffsetX, 0.f));
			Slot->SetSize(FVector2D(4.f, 145.f));
		}
		return StringBorder;
	};
	NameplateStringLeft = AddString(TEXT("NameplateStringLeft"), -95.f);
	NameplateStringRight = AddString(TEXT("NameplateStringRight"), 95.f);

	// 3) Hanging enamel nameplate: x 839-1081, y 140-202 (242 x 62) at 1920x1080 (AC-108.1).
	TitlePlate = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("TitlePlate"));
	if (UCanvasPanelSlot* NameplateSlot = Root->AddChildToCanvas(TitlePlate))
	{
		NameplateSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		NameplateSlot->SetAlignment(FVector2D(0.5f, 0.f));
		NameplateSlot->SetAutoSize(false);
		NameplateSlot->SetPosition(FVector2D(0.f, -400.f));
		NameplateSlot->SetSize(FVector2D(242.f, 62.f));
	}

	TitlePlatePrint = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitlePlatePrint"));
	TitlePlatePrint->SetVisibility(ESlateVisibility::HitTestInvisible);
	TitlePlatePrint->SetRenderTranslation(FVector2D(0.f, 6.f));
	if (UOverlaySlot* PrintSlot = TitlePlate->AddChildToOverlay(TitlePlatePrint))
	{
		PrintSlot->SetHorizontalAlignment(HAlign_Fill);
		PrintSlot->SetVerticalAlignment(VAlign_Fill);
	}

	TitlePlateOutline = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitlePlateOutline"));
	TitlePlateOutline->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* OutlineSlot = TitlePlate->AddChildToOverlay(TitlePlateOutline))
	{
		OutlineSlot->SetHorizontalAlignment(HAlign_Fill);
		OutlineSlot->SetVerticalAlignment(VAlign_Fill);
	}

	TitlePlateFoot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitlePlateFoot"));
	TitlePlateFoot->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* FootSlot = TitlePlate->AddChildToOverlay(TitlePlateFoot))
	{
		FootSlot->SetHorizontalAlignment(HAlign_Fill);
		FootSlot->SetVerticalAlignment(VAlign_Fill);
		FootSlot->SetPadding(FMargin(3.f));
	}

	TitlePlateFace = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitlePlateFace"));
	TitlePlateFace->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* FaceSlot = TitlePlate->AddChildToOverlay(TitlePlateFace))
	{
		FaceSlot->SetHorizontalAlignment(HAlign_Fill);
		FaceSlot->SetVerticalAlignment(VAlign_Fill);
		FaceSlot->SetPadding(FMargin(3.f, 3.f, 3.f, 7.f));
	}

	// Two corner grommets aligned with the strings (20 px in from top corners).
	auto AddGrommet = [&](EHorizontalAlignment HAlign, const TCHAR* Prefix)
	{
		const FMargin OuterPad = (HAlign == HAlign_Left)
			? FMargin(15.f, 6.f, 0.f, 0.f)
			: FMargin(0.f, 6.f, 15.f, 0.f);
		auto MakeDot = [&](const TCHAR* Suffix, float Size, FMargin Pad) -> UBorder*
		{
			USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Box->SetWidthOverride(Size);
			Box->SetHeightOverride(Size);
			Box->SetVisibility(ESlateVisibility::HitTestInvisible);
			UBorder* Dot = WidgetTree->ConstructWidget<UBorder>(
				UBorder::StaticClass(),
				FName(*FString::Printf(TEXT("%s_%s"), Prefix, Suffix)));
			Dot->SetVisibility(ESlateVisibility::HitTestInvisible);
			Box->AddChild(Dot);
			if (UOverlaySlot* Slot = TitlePlate->AddChildToOverlay(Box))
			{
				Slot->SetHorizontalAlignment(HAlign);
				Slot->SetVerticalAlignment(VAlign_Top);
				Slot->SetPadding(Pad);
			}
			return Dot;
		};
		GrommetInkBorders.Add(MakeDot(TEXT("Ink"), 22.f, OuterPad));
		const FMargin RingPad = (HAlign == HAlign_Left)
			? FMargin(17.f, 8.f, 0.f, 0.f)
			: FMargin(0.f, 8.f, 17.f, 0.f);
		GrommetRingBorders.Add(MakeDot(TEXT("Ring"), 18.f, RingPad));
		const FMargin HolePad = (HAlign == HAlign_Left)
			? FMargin(20.f, 11.f, 0.f, 0.f)
			: FMargin(0.f, 11.f, 20.f, 0.f);
		GrommetHoleBorders.Add(MakeDot(TEXT("Hole"), 12.f, HolePad));
	};
	AddGrommet(HAlign_Left, TEXT("NameplateGrommetL"));
	AddGrommet(HAlign_Right, TEXT("NameplateGrommetR"));

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetText(LOCTEXT("PauseMenuTitle", "Paused"));
	TitleText->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(TitleText, TEXT("tally_heading"));
	if (UOverlaySlot* TitleSlot = TitlePlate->AddChildToOverlay(TitleText))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	}

	// 4) Centered menu column: x 460-1460, y 220-860 (1000 x 640).
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuColumn"));
	if (UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column))
	{
		ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ColumnSlot->SetAutoSize(false);
		ColumnSlot->SetSize(FVector2D(1000.f, 640.f));
		ColumnSlot->SetPosition(FVector2D::ZeroVector);
	}

	// 4a) 56 px folder tab strip: x 460-1460, y 220-276 (AC-108.1, AC-108.3).
	USizeBox* TabBarRow = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TabBarRow"));
	TabBarRow->SetHeightOverride(56.f);
	if (UVerticalBoxSlot* TabBarRowSlot = Column->AddChildToVerticalBox(TabBarRow))
	{
		TabBarRowSlot->SetHorizontalAlignment(HAlign_Fill);
		TabBarRowSlot->SetVerticalAlignment(VAlign_Fill);
		TabBarRowSlot->SetPadding(FMargin(0.f));
	}

	UOverlay* TabBarOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("TabBarOverlay"));
	TabBarRow->AddChild(TabBarOverlay);

	// Gamepad-only shoulder caps at bar ends (x 460 & 1404, y 231-271); collapsed on KBM (AC-108.3).
	auto AddShoulderCap = [&](FName Name, EHorizontalAlignment Align, FKey GamepadKey) -> UMordecaiKeycapWidget*
	{
		USizeBox* CapBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		CapBox->SetWidthOverride(56.f);
		CapBox->SetHeightOverride(40.f);
		UMordecaiKeycapWidget* Cap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
			UMordecaiKeycapWidget::StaticClass(), Name);
		Cap->SetKeyBindings(FKey(), GamepadKey);
		Cap->SetVisibility(ESlateVisibility::Collapsed);
		CapBox->AddChild(Cap);
		if (UOverlaySlot* CapSlot = TabBarOverlay->AddChildToOverlay(CapBox))
		{
			CapSlot->SetHorizontalAlignment(Align);
			CapSlot->SetVerticalAlignment(VAlign_Center);
			CapSlot->SetPadding(FMargin(0.f, 7.f, 0.f, 5.f));
		}
		return Cap;
	};
	PrevTabKey = AddShoulderCap(TEXT("PrevTabKey"), HAlign_Left, EKeys::Gamepad_LeftShoulder);
	NextTabKey = AddShoulderCap(TEXT("NextTabKey"), HAlign_Right, EKeys::Gamepad_RightShoulder);

	TabBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TabBar"));
	if (UOverlaySlot* TabBarSlot = TabBarOverlay->AddChildToOverlay(TabBar))
	{
		TabBarSlot->SetHorizontalAlignment(HAlign_Center);
		TabBarSlot->SetVerticalAlignment(VAlign_Bottom);
		TabBarSlot->SetPadding(FMargin(0.f));
	}

	// Open-bottom focus ring overlay for active/focused folder tab (AC-108.3).
	TabFocusRing = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TabFocusRing"));
	TabFocusRing->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* FocusSlot = TabBarOverlay->AddChildToOverlay(TabFocusRing))
	{
		FocusSlot->SetHorizontalAlignment(HAlign_Center);
		FocusSlot->SetVerticalAlignment(VAlign_Bottom);
		FocusSlot->SetPadding(FMargin(0.f));
	}

	// 4b) 1000 x 584 content shell plate at x 460-1460, y 276-860 with 948 x 540 content box at (486, 298).
	UOverlay* ContentPlateOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("ContentPlateOverlay"));
	if (UVerticalBoxSlot* PlateOverlaySlot = Column->AddChildToVerticalBox(ContentPlateOverlay))
	{
		PlateOverlaySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		PlateOverlaySlot->SetHorizontalAlignment(HAlign_Fill);
		PlateOverlaySlot->SetVerticalAlignment(VAlign_Fill);
	}

	ContentPlateChrome = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Plate(CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme),
		TEXT("ContentPlateChrome"));
	if (UOverlaySlot* ChromeSlot = ContentPlateOverlay->AddChildToOverlay(ContentPlateChrome))
	{
		ChromeSlot->SetHorizontalAlignment(HAlign_Fill);
		ChromeSlot->SetVerticalAlignment(VAlign_Fill);
	}

	TabContentBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TabContentBorder"));
	TabContentBorder->SetBrushColor(FLinearColor::Transparent);
	// Padding (26, 22, 26, 22) maps 1000x584 at (460, 276) -> exact 948x540 content box at (486, 298).
	TabContentBorder->SetPadding(FMargin(26.f, 22.f, 26.f, 22.f));
	if (UOverlaySlot* ContentSlot = ContentPlateOverlay->AddChildToOverlay(TabContentBorder))
	{
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 5) Device-aware FooterBar hint bar: centered on x 960, y 892-944, min width 276 (AC-108.1, AC-108.3).
	USizeBox* FooterSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FooterBarSizeBox"));
	FooterSizeBox->SetMinDesiredWidth(276.f);
	FooterSizeBox->SetHeightOverride(52.f);
	if (UCanvasPanelSlot* FooterSlot = Root->AddChildToCanvas(FooterSizeBox))
	{
		FooterSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		FooterSlot->SetAlignment(FVector2D(0.5f, 0.f));
		FooterSlot->SetAutoSize(true);
		FooterSlot->SetPosition(FVector2D(0.f, 352.f));
	}

	FooterBar = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("FooterBar"));
	FooterSizeBox->AddChild(FooterBar);

	FooterPlateChrome = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Plate(CurrentThemeColors, EMordecaiUIPrintDepth::HUD, CurrentTheme),
		TEXT("FooterPlateChrome"));
	if (UOverlaySlot* FooterChromeSlot = FooterBar->AddChildToOverlay(FooterPlateChrome))
	{
		FooterChromeSlot->SetHorizontalAlignment(HAlign_Fill);
		FooterChromeSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UHorizontalBox* FooterHintsBox = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("FooterHintsBox"));
	if (UOverlaySlot* HintsSlot = FooterBar->AddChildToOverlay(FooterHintsBox))
	{
		HintsSlot->SetHorizontalAlignment(HAlign_Center);
		HintsSlot->SetVerticalAlignment(VAlign_Center);
		HintsSlot->SetPadding(FMargin(18.f, 0.f, 18.f, 0.f));
	}

	auto MakeFooterKeycap = [&](FName Name, FKey KbmKey, FKey PadKey, float MinWidth = 32.f) -> UMordecaiKeycapWidget*
	{
		USizeBox* CapBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		CapBox->SetMinDesiredWidth(MinWidth);
		CapBox->SetHeightOverride(32.f);
		UMordecaiKeycapWidget* Cap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
			UMordecaiKeycapWidget::StaticClass(), Name);
		Cap->SetKeyBindings(KbmKey, PadKey);
		CapBox->AddChild(Cap);
		return Cap;
	};

	auto AddCapBoxToHBox = [](UHorizontalBox* HBox, UMordecaiKeycapWidget* Cap, FMargin Pad)
	{
		if (UWidget* ParentBox = Cap ? Cap->GetParent() : nullptr)
		{
			if (UHorizontalBoxSlot* Slot = HBox->AddChildToHorizontalBox(ParentBox))
			{
				Slot->SetVerticalAlignment(VAlign_Center);
				Slot->SetPadding(Pad);
			}
		}
	};

	// Back hint: Esc on KBM, B on Gamepad (US-104 keycap path).
	FooterBackKey = MakeFooterKeycap(
		TEXT("FooterBackKey"), EKeys::Escape, EKeys::Gamepad_FaceButton_Right, 44.f);
	AddCapBoxToHBox(FooterHintsBox, FooterBackKey, FMargin(0.f, 0.f, 8.f, 0.f));

	FooterBackLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FooterBackLabel"));
	FooterBackLabel->SetText(LOCTEXT("HintBack", "Back"));
	MordecaiUITypography::Apply(FooterBackLabel, TEXT("ui_label"));
	if (UHorizontalBoxSlot* BackLabelSlot = FooterHintsBox->AddChildToHorizontalBox(FooterBackLabel))
	{
		BackLabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Vertical divider between hints.
	USizeBox* DividerBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DividerBox->SetWidthOverride(2.f);
	DividerBox->SetHeightOverride(20.f);
	FooterDivider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FooterDivider"));
	DividerBox->AddChild(FooterDivider);
	if (UHorizontalBoxSlot* DivSlot = FooterHintsBox->AddChildToHorizontalBox(DividerBox))
	{
		DivSlot->SetVerticalAlignment(VAlign_Center);
		DivSlot->SetPadding(FMargin(14.f, 0.f));
	}

	// KBM Close hint: I Close (collapsed on Gamepad).
	FooterCloseGroup = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("FooterCloseGroup"));
	if (UHorizontalBoxSlot* CloseGroupSlot = FooterHintsBox->AddChildToHorizontalBox(FooterCloseGroup))
	{
		CloseGroupSlot->SetVerticalAlignment(VAlign_Center);
	}

	FooterCloseKey = MakeFooterKeycap(TEXT("FooterCloseKey"), EKeys::I, FKey(), 32.f);
	AddCapBoxToHBox(FooterCloseGroup, FooterCloseKey, FMargin(0.f, 0.f, 8.f, 0.f));

	FooterCloseLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FooterCloseLabel"));
	FooterCloseLabel->SetText(LOCTEXT("HintClose", "Close"));
	MordecaiUITypography::Apply(FooterCloseLabel, TEXT("ui_label"));
	if (UHorizontalBoxSlot* CloseLabelSlot = FooterCloseGroup->AddChildToHorizontalBox(FooterCloseLabel))
	{
		CloseLabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Gamepad Tabs hint: LB / RB Tabs (collapsed on KBM; no Q/E keyboard tab cycling advertised).
	FooterTabsGroup = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("FooterTabsGroup"));
	FooterTabsGroup->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* TabsGroupSlot = FooterHintsBox->AddChildToHorizontalBox(FooterTabsGroup))
	{
		TabsGroupSlot->SetVerticalAlignment(VAlign_Center);
	}

	FooterTabsPrevKey = MakeFooterKeycap(TEXT("FooterTabsPrevKey"), FKey(), EKeys::Gamepad_LeftShoulder, 44.f);
	FooterTabsPrevKey->SetVisibility(ESlateVisibility::Collapsed);
	AddCapBoxToHBox(FooterTabsGroup, FooterTabsPrevKey, FMargin(0.f, 0.f, 4.f, 0.f));

	FooterTabsSlash = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FooterTabsSlash"));
	FooterTabsSlash->SetText(FText::FromString(TEXT("/")));
	MordecaiUITypography::Apply(FooterTabsSlash, TEXT("ui_label"));
	if (UHorizontalBoxSlot* SlashSlot = FooterTabsGroup->AddChildToHorizontalBox(FooterTabsSlash))
	{
		SlashSlot->SetVerticalAlignment(VAlign_Center);
		SlashSlot->SetPadding(FMargin(2.f, 0.f));
	}

	FooterTabsNextKey = MakeFooterKeycap(TEXT("FooterTabsNextKey"), FKey(), EKeys::Gamepad_RightShoulder, 44.f);
	FooterTabsNextKey->SetVisibility(ESlateVisibility::Collapsed);
	AddCapBoxToHBox(FooterTabsGroup, FooterTabsNextKey, FMargin(4.f, 0.f, 8.f, 0.f));

	FooterTabsLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FooterTabsLabel"));
	FooterTabsLabel->SetText(LOCTEXT("HintTabs", "Tabs"));
	MordecaiUITypography::Apply(FooterTabsLabel, TEXT("ui_label"));
	if (UHorizontalBoxSlot* TabsLabelSlot = FooterTabsGroup->AddChildToHorizontalBox(FooterTabsLabel))
	{
		TabsLabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 6) Optional empty Spike shell at x 1500-1880, y 142-822 (ticket history belongs to US-114).
	SpikePanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SpikePanel"));
	if (UCanvasPanelSlot* SpikeSlot = Root->AddChildToCanvas(SpikePanel))
	{
		SpikeSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		SpikeSlot->SetAlignment(FVector2D(0.f, 0.f));
		SpikeSlot->SetAutoSize(false);
		SpikeSlot->SetPosition(FVector2D(540.f, -398.f));
		SpikeSlot->SetSize(FVector2D(380.f, 680.f));
	}

	// Spike rod (x 1515-1521, y 204-812 -> local x 15..21, y 62..670).
	SpikeRod = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpikeRod"));
	SpikeRod->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* RodSlot = SpikePanel->AddChildToCanvas(SpikeRod))
	{
		RodSlot->SetPosition(FVector2D(15.f, 62.f));
		RodSlot->SetSize(FVector2D(6.f, 608.f));
	}

	// Spike head (x 1500-1880, y 142-202 -> local x 0..380, y 0..60).
	SpikeHeadPlate = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Plate(CurrentThemeColors, EMordecaiUIPrintDepth::HUD, CurrentTheme),
		TEXT("SpikeHead"));
	if (UCanvasPanelSlot* HeadSlot = SpikePanel->AddChildToCanvas(SpikeHeadPlate))
	{
		HeadSlot->SetPosition(FVector2D(0.f, 0.f));
		HeadSlot->SetSize(FVector2D(380.f, 60.f));
	}

	UHorizontalBox* SpikeHeadRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("SpikeHeadRow"));
	if (UOverlaySlot* HeadRowSlot = SpikeHeadPlate->AddChildToOverlay(SpikeHeadRow))
	{
		HeadRowSlot->SetHorizontalAlignment(HAlign_Fill);
		HeadRowSlot->SetVerticalAlignment(VAlign_Center);
		HeadRowSlot->SetPadding(FMargin(18.f, 0.f, 18.f, 0.f));
	}

	SpikeKickerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpikeKickerText"));
	SpikeKickerText->SetText(LOCTEXT("SpikeKicker", "The spike"));
	MordecaiUITypography::Apply(SpikeKickerText, TEXT("kicker"));
	if (UHorizontalBoxSlot* KickerSlot = SpikeHeadRow->AddChildToHorizontalBox(SpikeKickerText))
	{
		KickerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		KickerSlot->SetVerticalAlignment(VAlign_Center);
	}

	SpikeSubText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpikeSubText"));
	SpikeSubText->SetText(LOCTEXT("SpikeSubtitle", "Last 12 tickets"));
	MordecaiUITypography::Apply(SpikeSubText, TEXT("ui_label"));
	if (UHorizontalBoxSlot* SubSlot = SpikeHeadRow->AddChildToHorizontalBox(SpikeSubText))
	{
		SubSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Empty SpikeList ScrollBox (x 1500-1880, y 222-748 -> local x 0..380, y 80..606; US-114 fills it).
	SpikeList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SpikeList"));
	if (UCanvasPanelSlot* ListSlot = SpikePanel->AddChildToCanvas(SpikeList))
	{
		ListSlot->SetPosition(FVector2D(0.f, 80.f));
		ListSlot->SetSize(FVector2D(380.f, 526.f));
	}

	// Spike base rail bar (x 1521-1859, y 802-822 -> local x 21..359, y 660..680).
	SpikeBase = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpikeBase"));
	SpikeBase->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* BaseSlot = SpikePanel->AddChildToCanvas(SpikeBase))
	{
		BaseSlot->SetPosition(FVector2D(21.f, 660.f));
		BaseSlot->SetSize(FVector2D(338.f, 20.f));
	}

	RefreshDevicePromptVisibility(CurrentInputType);
}

void UMordecaiPauseMenuWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	using namespace MordecaiPauseShellHelpers;

	CurrentTheme = Theme;
	CurrentThemeColors = Colors;

	const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;

	if (BackgroundDim)
	{
		BackgroundDim->SetBrushColor(Colors.Veil);
	}

	const FSlateBrush StringBrush = MakeSolidBoxBrush(Colors.Rim, Colors.Ink, 1.f);
	if (NameplateStringLeft)
	{
		NameplateStringLeft->SetBrush(StringBrush);
	}
	if (NameplateStringRight)
	{
		NameplateStringRight->SetBrush(StringBrush);
	}

	if (TitlePlatePrint)
	{
		TitlePlatePrint->SetBrush(MakeRoundedBrush(MakePrintColor(Colors, Theme), FVector4(13.f)));
	}
	if (TitlePlateOutline)
	{
		TitlePlateOutline->SetBrush(MakeRoundedBrush(Colors.Ink, FVector4(13.f)));
	}
	if (TitlePlateFoot)
	{
		TitlePlateFoot->SetBrush(MakeRoundedBrush(Colors.EnamelShade, FVector4(10.f)));
	}
	if (TitlePlateFace)
	{
		TitlePlateFace->SetBrush(MakeRoundedBrush(Colors.Enamel, FVector4(10.f)));
	}
	for (UBorder* InkDot : GrommetInkBorders)
	{
		if (InkDot)
		{
			InkDot->SetBrush(MakeRoundedBrush(Colors.Ink, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
		}
	}
	for (UBorder* RingDot : GrommetRingBorders)
	{
		if (RingDot)
		{
			RingDot->SetBrush(MakeRoundedBrush(Colors.EnamelShade, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
		}
	}
	for (UBorder* HoleDot : GrommetHoleBorders)
	{
		if (HoleDot)
		{
			HoleDot->SetBrush(MakeRoundedBrush(Colors.Well, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
		}
	}

	if (TitleText)
	{
		TitleText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}

	if (ContentPlateChrome)
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			ContentPlateChrome,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme));
	}

	if (FooterPlateChrome)
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			FooterPlateChrome,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme));
	}
	if (FooterBackLabel)
	{
		FooterBackLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (FooterCloseLabel)
	{
		FooterCloseLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (FooterTabsLabel)
	{
		FooterTabsLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (FooterTabsSlash)
	{
		FooterTabsSlash->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (FooterDivider)
	{
		FooterDivider->SetBrushColor(Colors.Lip);
	}

	if (SpikeHeadPlate)
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			SpikeHeadPlate,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme));
	}
	if (SpikeKickerText)
	{
		SpikeKickerText->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (SpikeSubText)
	{
		SpikeSubText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (SpikeRod)
	{
		SpikeRod->SetBrush(MakeRoundedBrush(Colors.Lip, FVector4(3.f), Colors.Ink, 2.f));
	}
	if (SpikeBase)
	{
		SpikeBase->SetBrush(MakeRoundedBrush(Colors.PlateRaised, FVector4(10.f), Colors.Ink, OutlineW, true));
	}

	ApplyTabFocusRingStyle();
	RebuildTabBar();
}

void UMordecaiPauseMenuWidget::ApplyTabFocusRingStyle()
{
	using namespace MordecaiPauseShellHelpers;

	if (!TabFocusRing)
	{
		return;
	}

	// Open-bottom folder tab focus ring (.tt-focus--own: 3 px Focus outline, rounded top corners).
	FSlateBrush RingBrush = MakeRoundedBrush(
		FLinearColor::Transparent,
		FVector4(12.f, 12.f, 0.f, 0.f),
		CurrentThemeColors.Focus,
		3.f);
	TabFocusRing->SetBrush(RingBrush);
}

void UMordecaiPauseMenuWidget::BindCommonInput()
{
	UnbindCommonInput();

	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (!LocalPlayer)
	{
		if (const APlayerController* PC = GetOwningPlayer())
		{
			LocalPlayer = PC->GetLocalPlayer();
		}
	}

	UCommonInputSubsystem* CommonInput = LocalPlayer ? UCommonInputSubsystem::Get(LocalPlayer) : nullptr;
	if (!CommonInput)
	{
		RefreshDevicePromptVisibility(ECommonInputType::MouseAndKeyboard);
		return;
	}

	BoundCommonInputSubsystem = CommonInput;
	InputMethodChangedHandle = CommonInput->OnInputMethodChangedNative.AddUObject(
		this, &UMordecaiPauseMenuWidget::HandleInputMethodChanged);
	RefreshDevicePromptVisibility(CommonInput->GetCurrentInputType());
}

void UMordecaiPauseMenuWidget::UnbindCommonInput()
{
	if (UCommonInputSubsystem* CommonInput = BoundCommonInputSubsystem.Get())
	{
		if (InputMethodChangedHandle.IsValid())
		{
			CommonInput->OnInputMethodChangedNative.Remove(InputMethodChangedHandle);
		}
	}
	InputMethodChangedHandle.Reset();
	BoundCommonInputSubsystem.Reset();
}

void UMordecaiPauseMenuWidget::HandleInputMethodChanged(ECommonInputType NewInputType)
{
	RefreshDevicePromptVisibility(NewInputType);
}

void UMordecaiPauseMenuWidget::RefreshDevicePromptVisibility(ECommonInputType InputType)
{
	CurrentInputType = InputType;
	const bool bGamepad = (InputType == ECommonInputType::Gamepad);

	// Gamepad shows LB/RB bar-end caps and "B Back | LB / RB Tabs".
	// KBM hides LB/RB everywhere (no undecided keyboard tab cycling) and shows "Esc Back | I Close".
	const ESlateVisibility PadVis = bGamepad ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	const ESlateVisibility KbmVis = bGamepad ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;

	if (PrevTabKey)
	{
		PrevTabKey->SetVisibility(PadVis);
	}
	if (NextTabKey)
	{
		NextTabKey->SetVisibility(PadVis);
	}
	if (FooterCloseGroup)
	{
		FooterCloseGroup->SetVisibility(KbmVis);
	}
	if (FooterCloseKey)
	{
		FooterCloseKey->SetVisibility(KbmVis);
	}
	if (FooterTabsGroup)
	{
		FooterTabsGroup->SetVisibility(PadVis);
	}
	if (FooterTabsPrevKey)
	{
		FooterTabsPrevKey->SetVisibility(PadVis);
	}
	if (FooterTabsNextKey)
	{
		FooterTabsNextKey->SetVisibility(PadVis);
	}
}

void UMordecaiPauseMenuWidget::RebuildTabBar()
{
	if (!WidgetTree || !TabBar)
	{
		return; // Headless (NewObject) path — model only
	}

	using namespace MordecaiPauseShellHelpers;

	TabBar->ClearChildren();
	for (const FMordecaiPauseMenuTabEntry& Tab : TabModel.Tabs)
	{
		UMordecaiTabButton* Button = WidgetTree->ConstructWidget<UMordecaiTabButton>(UMordecaiTabButton::StaticClass());
		Button->InitButton(Tab.TabId);
		Button->OnClickedWithId.AddUniqueDynamic(this, &UMordecaiPauseMenuWidget::HandleTabButtonClicked);

		const bool bActive = Tab.TabId == TabModel.ActiveTabId;
		Button->SetStyle(MakeFolderTabStyle(CurrentThemeColors, CurrentTheme, bActive));
		Button->SetBackgroundColor(bActive ? CurrentThemeColors.Enamel : CurrentThemeColors.PlateRaised);

		// Keep label as direct TextBlock child so bridge FirstTextChild(Button) reads it.
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(Tab.DisplayName);
		Label->SetJustification(ETextJustify::Center);
		Label->SetMinDesiredWidth(108.f);
		MordecaiUITypography::Apply(Label, TEXT("ui_title"));
		Label->SetColorAndOpacity(FSlateColor(bActive ? CurrentThemeColors.Ink : CurrentThemeColors.TextMuted));
		Button->AddChild(Label);

		if (UHorizontalBoxSlot* ButtonSlot = TabBar->AddChildToHorizontalBox(Button))
		{
			// 6 px total gap between folder tabs; selected tab sits at full 56 px height,
			// inactive tabs tuck down 6 px to 50 px height flush on the plate edge.
			ButtonSlot->SetVerticalAlignment(VAlign_Bottom);
			ButtonSlot->SetPadding(FMargin(3.f, bActive ? 0.f : 6.f, 3.f, 0.f));
		}
	}
}

void UMordecaiPauseMenuWidget::RebuildContentArea()
{
	if (!WidgetTree || !TabContentBorder)
	{
		return; // Headless (NewObject) path — the tab model stays the source of truth
	}

	const FMordecaiPauseMenuTabEntry* ActiveTab = TabModel.FindTab(TabModel.ActiveTabId);
	if (!ActiveTab || !ActiveTab->ContentWidgetClass)
	{
		UnbindTabContent(CurrentContentWidget);
		TabContentBorder->ClearChildren();
		CurrentContentWidget = nullptr;
		return;
	}

	// Keep the existing instance when the class is unchanged (tab re-click)
	if (CurrentContentWidget && CurrentContentWidget->GetClass() == *ActiveTab->ContentWidgetClass)
	{
		return;
	}

	UnbindTabContent(CurrentContentWidget); // the replaced tab stops listening
	TabContentBorder->ClearChildren();
	CurrentContentWidget = CreateWidget<UUserWidget>(this, ActiveTab->ContentWidgetClass);
	if (CurrentContentWidget)
	{
		TabContentBorder->SetContent(CurrentContentWidget);
		BindTabContent(CurrentContentWidget);
	}
}

void UMordecaiPauseMenuWidget::BindTabContent(UUserWidget* ContentWidget)
{
	APlayerController* OwningPC = GetOwningPlayer();
	APawn* OwningPawn = OwningPC ? OwningPC->GetPawn() : nullptr;

	if (UMordecaiInventoryWidget* Inventory = Cast<UMordecaiInventoryWidget>(ContentWidget))
	{
		UMordecaiInventoryComponent* InventoryComp = OwningPawn ? OwningPawn->FindComponentByClass<UMordecaiInventoryComponent>() : nullptr;
		UMordecaiResourceLedger* Ledger = OwningPawn ? OwningPawn->FindComponentByClass<UMordecaiResourceLedger>() : nullptr;
		Inventory->BindToInventory(InventoryComp, Ledger);
	}
	else if (UMordecaiCharacterSheetWidget* CharacterSheet = Cast<UMordecaiCharacterSheetWidget>(ContentWidget))
	{
		// ASC lives on the PlayerState (Lyra pattern)
		UAbilitySystemComponent* ASC = nullptr;
		if (APlayerState* PS = OwningPC ? OwningPC->PlayerState : nullptr)
		{
			if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(PS))
			{
				ASC = ASI->GetAbilitySystemComponent();
			}
		}
		CharacterSheet->BindToASC(ASC);
	}
	else if (UMordecaiSkillTreeWidget* SkillTree = Cast<UMordecaiSkillTreeWidget>(ContentWidget))
	{
		const AMordecaiPlayerState* MordecaiPS =
			Cast<AMordecaiPlayerState>(OwningPC ? OwningPC->PlayerState : nullptr);
		SkillTree->BindToSkillComponent(
			MordecaiPS ? MordecaiPS->GetSkillComponent() : nullptr);
	}
	else if (UMordecaiFeatDisplayWidget* FeatDisplay = Cast<UMordecaiFeatDisplayWidget>(ContentWidget))
	{
		const AMordecaiPlayerState* MordecaiPS =
			Cast<AMordecaiPlayerState>(OwningPC ? OwningPC->PlayerState : nullptr);
		FeatDisplay->BindToFeatComponent(
			MordecaiPS ? MordecaiPS->GetFeatComponent() : nullptr);
	}
}

void UMordecaiPauseMenuWidget::UnbindTabContent(UUserWidget* ContentWidget)
{
	if (UMordecaiInventoryWidget* Inventory = Cast<UMordecaiInventoryWidget>(ContentWidget))
	{
		Inventory->Unbind();
	}
	else if (UMordecaiCharacterSheetWidget* CharacterSheet = Cast<UMordecaiCharacterSheetWidget>(ContentWidget))
	{
		CharacterSheet->UnbindFromASC();
	}
	else if (UMordecaiSkillTreeWidget* SkillTree = Cast<UMordecaiSkillTreeWidget>(ContentWidget))
	{
		SkillTree->UnbindFromSkillComponent();
	}
	else if (UMordecaiFeatDisplayWidget* FeatDisplay = Cast<UMordecaiFeatDisplayWidget>(ContentWidget))
	{
		FeatDisplay->UnbindFromFeatComponent();
	}
}

#undef LOCTEXT_NAMESPACE
