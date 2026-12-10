// Project Mordecai — Pause Menu Widget (US-069, US-079, US-108 Tin Tally Pause Shell)

#include "Mordecai/UI/MordecaiPauseMenuWidget.h"

#include "AbilitySystemInterface.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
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

namespace MordecaiPauseMenuInternal
{
	constexpr float PauseTabBarHeight = 56.f;
	constexpr float PauseSelectedTabTopInset = 0.f;
	constexpr float PauseHoveredTabTopInset = 3.f;
	constexpr float PauseInactiveTabTopInset = 6.f;
	constexpr float PausePressedTabTopInset = 9.f;
	constexpr float PauseFocusRingStrokeWidth = 3.f;
	constexpr float PauseFocusRingKeylineWidth = 2.f;
	constexpr float PauseFocusRingOutset = PauseFocusRingStrokeWidth + PauseFocusRingKeylineWidth;
	constexpr float PauseFocusRingBottomClipExtend = 8.f;

	FSlateBrush MakePauseRoundedBrush(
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

	FSlateBrush MakePauseSolidBoxBrush(
		const FLinearColor& Fill,
		const FLinearColor& Outline = FLinearColor::Transparent,
		float OutlineWidth = 0.f)
	{
		return MakePauseRoundedBrush(Fill, FVector4(0.f), Outline, OutlineWidth, false);
	}

	FLinearColor MakePausePrintColor(const FMordecaiUIThemeColors& Colors, EMordecaiUITheme Theme)
	{
		FLinearColor Result = Colors.Ink;
		Result.A = Theme == EMordecaiUITheme::HighContrast ? 1.f : 0.55f;
		return Result;
	}

	FLinearColor MixPauseSRGB(const FLinearColor& A, const FLinearColor& B, float WeightA)
	{
		const FColor SA = A.ToFColor(true);
		const FColor SB = B.ToFColor(true);
		const float WeightB = 1.f - WeightA;
		const FColor Mixed(
			static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(SA.R * WeightA + SB.R * WeightB), 0, 255)),
			static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(SA.G * WeightA + SB.G * WeightB), 0, 255)),
			static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(SA.B * WeightA + SB.B * WeightB), 0, 255)),
			static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(SA.A * WeightA + SB.A * WeightB), 0, 255)));
		return FLinearColor::FromSRGBColor(Mixed);
	}

	// Folder tab button style: white-tinted rounded top corners + outline so
	// UButton::SetBackgroundColor renders exact Tin Tally token fills while keeping
	// Button->GetBackgroundColor() inspectable by tests.
	FButtonStyle MakePauseFolderTabStyle(
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme,
		bool bActive,
		bool bAllowHoverHighlight)
	{
		const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
		const FVector4 TabRadii(10.f, 10.f, 0.f, 0.f);
		FButtonStyle Style;
		Style.Normal = MakePauseRoundedBrush(FLinearColor::White, TabRadii, Colors.Ink, OutlineW);
		Style.Hovered = bAllowHoverHighlight
			? MakePauseRoundedBrush(
				FLinearColor::White,
				TabRadii,
				bActive ? Colors.Ink : Colors.Rim,
				OutlineW)
			: Style.Normal;
		Style.Pressed = MakePauseRoundedBrush(
			FLinearColor::White,
			TabRadii,
			Colors.Ink,
			OutlineW);
		Style.NormalPadding = FMargin(16.f, bActive ? 10.f : 8.f, 16.f, bActive ? 10.f : 8.f);
		Style.PressedPadding = bActive ? Style.NormalPadding : FMargin(16.f, 9.f, 16.f, 7.f);
		return Style;
	}

	UTextBlock* FindPauseFirstTextBlock(UWidget* Widget)
	{
		if (!Widget)
		{
			return nullptr;
		}
		if (UTextBlock* TextBlock = Cast<UTextBlock>(Widget))
		{
			return TextBlock;
		}
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			const int32 Count = Panel->GetChildrenCount();
			for (int32 Index = 0; Index < Count; ++Index)
			{
				if (UTextBlock* Found = FindPauseFirstTextBlock(Panel->GetChildAt(Index)))
				{
					return Found;
				}
			}
		}
		return nullptr;
	}

	const TCHAR* ResolvePauseTabGlyphAssetPath(FName TabId)
	{
		if (TabId == TEXT("character"))
		{
			return TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_character.T_UI_Glyph_character");
		}
		if (TabId == TEXT("skills"))
		{
			return TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_skills.T_UI_Glyph_skills");
		}
		if (TabId == TEXT("feats"))
		{
			return TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_feats.T_UI_Glyph_feats");
		}
		if (TabId == TEXT("inventory"))
		{
			return TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_inventory.T_UI_Glyph_inventory");
		}
		if (TabId == TEXT("settings"))
		{
			return TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_settings.T_UI_Glyph_settings");
		}
		return nullptr;
	}
}

using namespace MordecaiPauseMenuInternal;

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

	// Pause opens from keyboard (Esc/I) or gamepad (Start): show focus ring until a mouse click dismisses it (:focus-visible).
	bLastInputWasPointer = false;
	bPointerHoverEnabled = false;
	bFocusVisible = true;
	FocusedTabId = TabModel.ActiveTabId;

	RefreshTabBarStyles();

	Super::NativeOnActivated();
}

void UMordecaiPauseMenuWidget::NativeOnDeactivated()
{
	bInventoryCloseArmed = false;
	bPauseCloseArmed = false;
	bBackCloseArmed = false;
	FocusedTabId = NAME_None;
	bFocusVisible = false;
	bLastInputWasPointer = false;
	bPointerHoverEnabled = false;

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

void UMordecaiPauseMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SyncTabChromeGeometry();
}

FReply UMordecaiPauseMenuWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bPointerHoverEnabled && !InMouseEvent.GetCursorDelta().IsNearlyZero())
	{
		bPointerHoverEnabled = true;
		RefreshTabBarStyles();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

UWidget* UMordecaiPauseMenuWidget::NativeGetDesiredFocusTarget() const
{
	if (UMordecaiTabButton* ActiveButton = FindTabButton(TabModel.ActiveTabId))
	{
		return ActiveButton;
	}
	return Super::NativeGetDesiredFocusTarget();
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
	const bool bTabHadFocus = !FocusedTabId.IsNone() || (ResolveFocusedTabButton() != nullptr);
	bPointerHoverEnabled = false;
	bLastInputWasPointer = false;
	if (TabModel.CycleActiveTab(-1))
	{
		RebuildTabBar();
		RebuildContentArea();
		if (bTabHadFocus
			|| (CurrentInputType == ECommonInputType::Gamepad
				&& (!TabContentBorder || !TabContentBorder->HasFocusedDescendants())))
		{
			MoveFocusToTab(TabModel.ActiveTabId);
		}
		SyncTabChromeGeometry();
	}
}

void UMordecaiPauseMenuWidget::SelectNextTab()
{
	const bool bTabHadFocus = !FocusedTabId.IsNone() || (ResolveFocusedTabButton() != nullptr);
	bPointerHoverEnabled = false;
	bLastInputWasPointer = false;
	if (TabModel.CycleActiveTab(1))
	{
		RebuildTabBar();
		RebuildContentArea();
		if (bTabHadFocus
			|| (CurrentInputType == ECommonInputType::Gamepad
				&& (!TabContentBorder || !TabContentBorder->HasFocusedDescendants())))
		{
			MoveFocusToTab(TabModel.ActiveTabId);
		}
		SyncTabChromeGeometry();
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

void UMordecaiPauseMenuWidget::HandleTabButtonHovered()
{
	if (!bPointerHoverEnabled)
	{
		return;
	}
	RefreshTabBarStyles();
}

void UMordecaiPauseMenuWidget::HandleTabButtonVisualStateChanged()
{
	RefreshTabBarStyles();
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

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	RootCanvas = Root;
	WidgetTree->RootWidget = Root;

	// 1) Full-screen flat veil over the real HUD on UI.Layer.Game (AC-108.1, AC-108.6).
	BackgroundDim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BackgroundDim"));
	BackgroundDim->SetBrushColor(CurrentThemeColors.Veil);
	if (UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(BackgroundDim))
	{
		DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		DimSlot->SetOffsets(FMargin(0.f));
	}

	// 2) Hanging nameplate strings: stretch from top viewport edge (y=0) down to 5 px inside TitlePlate
	// (0.5*H - 395 -> y 0..145 at 1920x1080, 0..205 at 1920x1200, 0..325 at 1920x1440 / 4:3).
	auto AddString = [&](FName Name, float OffsetX) -> UBorder*
	{
		UBorder* StringBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		StringBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(StringBorder))
		{
			Slot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.5f));
			Slot->SetAlignment(FVector2D(0.5f, 0.f));
			Slot->SetAutoSize(false);
			Slot->SetOffsets(FMargin(OffsetX, 0.f, 4.f, 395.f));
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
	// Use a UCanvasPanel so ContentPlateOverlay paints first and TabBarRow (plus the selected-tab
	// join bridge and open-bottom focus ring) paints cleanly on top of the plate's top outline.
	UCanvasPanel* Column = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MenuColumn"));
	if (UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column))
	{
		ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ColumnSlot->SetAutoSize(false);
		ColumnSlot->SetSize(FVector2D(1000.f, 640.f));
		ColumnSlot->SetPosition(FVector2D::ZeroVector);
	}

	// 4a) 1000 x 584 content shell plate at x 460-1460, y 276-860 with 948 x 540 content box at (486, 298).
	UOverlay* ContentPlateOverlay = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("ContentPlateOverlay"));
	if (UCanvasPanelSlot* PlateOverlaySlot = Column->AddChildToCanvas(ContentPlateOverlay))
	{
		PlateOverlaySlot->SetAutoSize(false);
		PlateOverlaySlot->SetPosition(FVector2D(0.f, PauseTabBarHeight));
		PlateOverlaySlot->SetSize(FVector2D(1000.f, 584.f));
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

	// 4b) 56 px folder tab strip: x 460-1460, y 220-276 (AC-108.1, AC-108.3).
	// Added after ContentPlateOverlay so the selected tab join bridge and focus ring paint over the plate outline.
	USizeBox* TabBarRow = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TabBarRow"));
	TabBarRow->SetHeightOverride(PauseTabBarHeight);
	if (UCanvasPanelSlot* TabBarRowSlot = Column->AddChildToCanvas(TabBarRow))
	{
		TabBarRowSlot->SetAutoSize(false);
		TabBarRowSlot->SetPosition(FVector2D(0.f, 0.f));
		TabBarRowSlot->SetSize(FVector2D(1000.f, PauseTabBarHeight));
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
		TabBarSlot->SetVerticalAlignment(VAlign_Fill);
		TabBarSlot->SetPadding(FMargin(0.f));
	}

	// Chrome overlay above TabBar for the active-tab enamel join bridge and open-bottom focus ring (.tt-focus--own).
	TabChromeLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TabChromeLayer"));
	TabChromeLayer->SetVisibility(ESlateVisibility::HitTestInvisible);
	TabChromeLayer->SetClipping(EWidgetClipping::Inherit);
	if (UOverlaySlot* ChromeLayerSlot = TabBarOverlay->AddChildToOverlay(TabChromeLayer))
	{
		ChromeLayerSlot->SetHorizontalAlignment(HAlign_Fill);
		ChromeLayerSlot->SetVerticalAlignment(VAlign_Fill);
	}

	SelectedTabJoinBridge = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("SelectedTabJoinBridge"));
	SelectedTabJoinBridge->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* BridgeSlot = TabChromeLayer->AddChildToCanvas(SelectedTabJoinBridge))
	{
		BridgeSlot->SetAutoSize(false);
	}

	// Open-bottom folder tab focus ring (.tt-focus--own): 2 px Ink keyline outside 3 px Focus stroke,
	// clipped at the bottom edge of the tab so the fused folder join stays open.
	TabFocusRing = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("TabFocusRing"));
	TabFocusRing->SetVisibility(ESlateVisibility::Collapsed);
	TabFocusRing->SetClipping(EWidgetClipping::ClipToBounds);
	if (UCanvasPanelSlot* FocusSlot = TabChromeLayer->AddChildToCanvas(TabFocusRing))
	{
		FocusSlot->SetAutoSize(false);
	}

	TabFocusRingKeyline = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("TabFocusRingKeyline"));
	TabFocusRingKeyline->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* KeylineSlot = TabFocusRing->AddChildToOverlay(TabFocusRingKeyline))
	{
		KeylineSlot->SetHorizontalAlignment(HAlign_Fill);
		KeylineSlot->SetVerticalAlignment(VAlign_Fill);
		KeylineSlot->SetPadding(FMargin(0.f, 0.f, 0.f, -PauseFocusRingBottomClipExtend));
	}

	TabFocusRingStroke = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("TabFocusRingStroke"));
	TabFocusRingStroke->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* StrokeSlot = TabFocusRing->AddChildToOverlay(TabFocusRingStroke))
	{
		StrokeSlot->SetHorizontalAlignment(HAlign_Fill);
		StrokeSlot->SetVerticalAlignment(VAlign_Fill);
		StrokeSlot->SetPadding(FMargin(
			PauseFocusRingKeylineWidth,
			PauseFocusRingKeylineWidth,
			PauseFocusRingKeylineWidth,
			-PauseFocusRingBottomClipExtend));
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
	SpikeKickerText->SetTextTransformPolicy(ETextTransformPolicy::ToUpper);
	{
		FSlateFontInfo KickerFont = SpikeKickerText->GetFont();
		KickerFont.LetterSpacing = FMath::Max(KickerFont.LetterSpacing, 80);
		SpikeKickerText->SetFont(KickerFont);
	}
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
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;

	const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;

	if (BackgroundDim)
	{
		BackgroundDim->SetBrushColor(Colors.Veil);
	}

	const FSlateBrush StringBrush = MakePauseSolidBoxBrush(Colors.Rim, Colors.Ink, 1.f);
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
		TitlePlatePrint->SetBrush(MakePauseRoundedBrush(MakePausePrintColor(Colors, Theme), FVector4(13.f)));
	}
	if (TitlePlateOutline)
	{
		TitlePlateOutline->SetBrush(MakePauseRoundedBrush(Colors.Ink, FVector4(13.f)));
	}
	if (TitlePlateFoot)
	{
		TitlePlateFoot->SetBrush(MakePauseRoundedBrush(Colors.EnamelShade, FVector4(10.f)));
	}
	if (TitlePlateFace)
	{
		TitlePlateFace->SetBrush(MakePauseRoundedBrush(Colors.Enamel, FVector4(10.f)));
	}
	for (UBorder* InkDot : GrommetInkBorders)
	{
		if (InkDot)
		{
			InkDot->SetBrush(MakePauseRoundedBrush(Colors.Ink, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
		}
	}
	for (UBorder* RingDot : GrommetRingBorders)
	{
		if (RingDot)
		{
			RingDot->SetBrush(MakePauseRoundedBrush(Colors.EnamelShade, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
		}
	}
	for (UBorder* HoleDot : GrommetHoleBorders)
	{
		if (HoleDot)
		{
			HoleDot->SetBrush(MakePauseRoundedBrush(Colors.Well, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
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
		SpikeRod->SetBrush(MakePauseRoundedBrush(Colors.Lip, FVector4(3.f), Colors.Ink, 2.f));
	}
	if (SpikeBase)
	{
		SpikeBase->SetBrush(MakePauseRoundedBrush(Colors.PlateRaised, FVector4(10.f), Colors.Ink, OutlineW, true));
	}

	if (SelectedTabJoinBridge)
	{
		SelectedTabJoinBridge->SetBrush(MakePauseSolidBoxBrush(Colors.Enamel));
	}

	ApplyTabFocusRingStyle();
	RebuildTabBar();
}

void UMordecaiPauseMenuWidget::ApplyTabFocusRingStyle()
{
	if (TabFocusRingKeyline)
	{
		TabFocusRingKeyline->SetBrush(MakePauseRoundedBrush(
			FLinearColor::Transparent,
			FVector4(15.f, 15.f, 0.f, 0.f),
			CurrentThemeColors.Ink,
			PauseFocusRingKeylineWidth));
	}
	if (TabFocusRingStroke)
	{
		TabFocusRingStroke->SetBrush(MakePauseRoundedBrush(
			FLinearColor::Transparent,
			FVector4(13.f, 13.f, 0.f, 0.f),
			CurrentThemeColors.Focus,
			PauseFocusRingStrokeWidth));
	}
}

void UMordecaiPauseMenuWidget::HandleTabButtonFocusReceived(FName TabId, EFocusCause FocusCause)
{
	FocusedTabId = TabId;
	if (FocusCause == EFocusCause::Mouse)
	{
		bLastInputWasPointer = true;
		bFocusVisible = false;
	}
	else if (FocusCause == EFocusCause::Navigation)
	{
		bLastInputWasPointer = false;
		bFocusVisible = true;
		bPointerHoverEnabled = false;
		RefreshTabBarStyles();
		return;
	}
	else if (FocusCause == EFocusCause::SetDirectly)
	{
		// S2: SetDirectly inherits the last input modality instead of forcing the ring visible after pointer input.
		bFocusVisible = !bLastInputWasPointer || (CurrentInputType == ECommonInputType::Gamepad);
	}
	SyncTabChromeGeometry();
}

void UMordecaiPauseMenuWidget::HandleTabButtonFocusLost(FName TabId)
{
	if (FocusedTabId == TabId)
	{
		FocusedTabId = NAME_None;
	}
	SyncTabChromeGeometry();
}

void UMordecaiPauseMenuWidget::HandleTabButtonMouseDown(FName TabId)
{
	// Clicking a tab — even one that already had keyboard focus — dismisses :focus-visible.
	bLastInputWasPointer = true;
	bPointerHoverEnabled = true;
	bFocusVisible = false;
	RefreshTabBarStyles();
}

UMordecaiTabButton* UMordecaiPauseMenuWidget::FindTabButton(FName TabId) const
{
	if (!TabBar || TabId.IsNone())
	{
		return nullptr;
	}
	for (UWidget* Child : TabBar->GetAllChildren())
	{
		if (UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child))
		{
			if (Button->GetButtonId() == TabId)
			{
				return Button;
			}
		}
	}
	return nullptr;
}

UMordecaiTabButton* UMordecaiPauseMenuWidget::ResolveFocusedTabButton() const
{
	if (!TabBar)
	{
		return nullptr;
	}
	for (UWidget* Child : TabBar->GetAllChildren())
	{
		if (UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(Child))
		{
			if (Button->HasAnyUserFocus() || Button->HasKeyboardFocus())
			{
				return Button;
			}
		}
	}
	return nullptr;
}

UMordecaiTabButton* UMordecaiPauseMenuWidget::ResolveFocusRingTargetButton() const
{
	// :focus-visible — hide ring after mouse focus/clicks unless gamepad mode is active.
	if (!bFocusVisible && CurrentInputType != ECommonInputType::Gamepad)
	{
		return nullptr;
	}

	if (UMordecaiTabButton* LiveFocused = ResolveFocusedTabButton())
	{
		return LiveFocused;
	}
	if (!FocusedTabId.IsNone())
	{
		if (UMordecaiTabButton* TrackedFocused = FindTabButton(FocusedTabId))
		{
			return TrackedFocused;
		}
	}
	if (CurrentInputType == ECommonInputType::Gamepad)
	{
		const bool bContentFocused = TabContentBorder && TabContentBorder->HasFocusedDescendants();
		if (!bContentFocused)
		{
			return FindTabButton(TabModel.ActiveTabId);
		}
	}
	return nullptr;
}

int32 UMordecaiPauseMenuWidget::ResolveOwningSlateUserIndex() const
{
	if (!FSlateApplication::IsInitialized())
	{
		return 0;
	}
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (!LocalPlayer)
	{
		if (const APlayerController* PC = GetOwningPlayer())
		{
			LocalPlayer = PC->GetLocalPlayer();
		}
	}
	if (LocalPlayer)
	{
		if (TSharedPtr<const FSlateUser> SlateUser = LocalPlayer->GetSlateUser())
		{
			return SlateUser->GetUserIndex();
		}
		if (const TOptional<int32> PlatformIdx = FSlateApplication::Get().GetUserIndexForPlatformUser(LocalPlayer->GetPlatformUserId()))
		{
			return PlatformIdx.GetValue();
		}
		const int32 ControllerIdx = FSlateApplication::Get().GetUserIndexForController(LocalPlayer->GetControllerId());
		if (ControllerIdx != INDEX_NONE)
		{
			return ControllerIdx;
		}
	}
	return 0;
}

bool UMordecaiPauseMenuWidget::MoveFocusToTab(FName TabId)
{
	UMordecaiTabButton* TargetButton = FindTabButton(TabId);
	if (!TargetButton || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	TSharedPtr<SWidget> ButtonSlate = TargetButton->GetCachedWidget();
	if (!ButtonSlate.IsValid())
	{
		return false;
	}

	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (!LocalPlayer)
	{
		if (const APlayerController* PC = GetOwningPlayer())
		{
			LocalPlayer = PC->GetLocalPlayer();
		}
	}

	const int32 UserIndex = ResolveOwningSlateUserIndex();
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const bool bAlreadyFocused = SlateApp.GetUserFocusedWidget(UserIndex) == ButtonSlate;
	const bool bFocusedNow = bAlreadyFocused
		|| SlateApp.SetUserFocus(UserIndex, ButtonSlate, EFocusCause::Navigation);

	if (LocalPlayer)
	{
		if (bFocusedNow)
		{
			// Cancel any deferred Slate focus request (e.g., CommonUI re-focusing the previous tab
			// during Mouse->Gamepad input-method transition in the same frame as RB/LB).
			LocalPlayer->GetSlateOperations().CancelFocusRequest();
		}
		else
		{
			LocalPlayer->GetSlateOperations().SetUserFocus(ButtonSlate.ToSharedRef());
		}
	}

	if (bFocusedNow)
	{
		FocusedTabId = TabId;
		bFocusVisible = true;
		bLastInputWasPointer = false;
		return true;
	}
	return false;
}

UTexture2D* UMordecaiPauseMenuWidget::ResolveTabGlyphTexture(FName TabId)
{
	if (TObjectPtr<UTexture2D>* Cached = LoadedTabGlyphs.Find(TabId))
	{
		return Cached->Get();
	}
	const TCHAR* AssetPath = ResolvePauseTabGlyphAssetPath(TabId);
	if (!AssetPath)
	{
		LoadedTabGlyphs.Add(TabId, nullptr);
		return nullptr;
	}
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, AssetPath);
	// Cache both hits and misses so failed loads do not re-hit synchronous LoadObject every rebuild.
	LoadedTabGlyphs.Add(TabId, Texture);
	return Texture;
}

bool UMordecaiPauseMenuWidget::SyncTabChromeGeometry()
{
	bool bChanged = false;

	auto SetSlotGeometry = [&bChanged](UWidget* Widget, bool bVisible, const FVector2D& Pos, const FVector2D& Size)
	{
		if (!Widget)
		{
			return;
		}
		const ESlateVisibility DesiredVis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (Widget->GetVisibility() != DesiredVis)
		{
			Widget->SetVisibility(DesiredVis);
			bChanged = true;
		}
		if (!bVisible)
		{
			return;
		}
		if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Widget->Slot))
		{
			const FVector2D CurrentPos = CanvasSlot->GetPosition();
			const FVector2D CurrentSize = CanvasSlot->GetSize();
			if (!CurrentPos.Equals(Pos, 0.25f) || !CurrentSize.Equals(Size, 0.25f))
			{
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				bChanged = true;
			}
		}
	};

	if (!TabChromeLayer || !TabBar)
	{
		SetSlotGeometry(SelectedTabJoinBridge, false, FVector2D::ZeroVector, FVector2D::ZeroVector);
		SetSlotGeometry(TabFocusRing, false, FVector2D::ZeroVector, FVector2D::ZeroVector);
		return bChanged;
	}

	const FGeometry& ChromeGeo = TabChromeLayer->GetCachedGeometry();
	const FVector2D ChromeSize = ChromeGeo.GetLocalSize();
	if (ChromeSize.X <= 1.f || ChromeSize.Y <= 1.f)
	{
		SetSlotGeometry(SelectedTabJoinBridge, false, FVector2D::ZeroVector, FVector2D::ZeroVector);
		SetSlotGeometry(TabFocusRing, false, FVector2D::ZeroVector, FVector2D::ZeroVector);
		return bChanged;
	}

	// Derive both join bridge and focus ring directly from measured button Slate geometry
	// so hover lift (53 px), press sink (47 px), idle (50 px) and active (56 px) are tracked live.
	auto ComputeButtonLocalRect = [&ChromeGeo](
		const UMordecaiTabButton* Button,
		FVector2D& OutTL,
		FVector2D& OutSize) -> bool
	{
		if (!Button)
		{
			return false;
		}
		const FGeometry& BtnGeo = Button->GetCachedGeometry();
		if (BtnGeo.GetLocalSize().X <= 1.f || BtnGeo.GetLocalSize().Y <= 1.f)
		{
			return false;
		}
		const FVector2D RawTL = ChromeGeo.AbsoluteToLocal(BtnGeo.LocalToAbsolute(FVector2D::ZeroVector));
		const FVector2D RawBR = ChromeGeo.AbsoluteToLocal(BtnGeo.LocalToAbsolute(BtnGeo.GetLocalSize()));
		const float VisualInset = FMath::Max(0.f, Button->GetVisualTopInset());
		const float Height = FMath::Max(0.f, RawBR.Y - RawTL.Y);
		const float ClampedInset = FMath::Min(VisualInset, FMath::Max(0.f, Height - 1.f));
		OutTL = FVector2D(RawTL.X, RawTL.Y + ClampedInset);
		OutSize = FVector2D(FMath::Max(0.f, RawBR.X - RawTL.X), FMath::Max(0.f, Height - ClampedInset));
		return OutSize.X > 1.f && OutSize.Y > 1.f;
	};

	// Selected tab enamel join bridge: erases both the button's bottom outline and the plate's top outline
	// so the cream enamel fuses directly with the plate rim while leaving vertical tab outlines continuous.
	const float OutlineW = CurrentTheme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
	FVector2D ActiveTL = FVector2D::ZeroVector;
	FVector2D ActiveSize = FVector2D::ZeroVector;
	if (ComputeButtonLocalRect(FindTabButton(TabModel.ActiveTabId), ActiveTL, ActiveSize))
	{
		const FVector2D BridgePos(
			ActiveTL.X + OutlineW,
			ActiveTL.Y + ActiveSize.Y - OutlineW - 1.f);
		const FVector2D BridgeSize(
			FMath::Max(0.f, ActiveSize.X - 2.f * OutlineW),
			2.f * OutlineW + 1.f);
		SetSlotGeometry(SelectedTabJoinBridge, BridgeSize.X > 1.f, BridgePos, BridgeSize);
	}
	else
	{
		SetSlotGeometry(SelectedTabJoinBridge, false, FVector2D::ZeroVector, FVector2D::ZeroVector);
	}

	// Open-bottom focus ring (.tt-focus--own): wraps the focused tab by 5 px on Left/Top/Right and ends flush at bottom.
	FVector2D FocusTL = FVector2D::ZeroVector;
	FVector2D FocusSize = FVector2D::ZeroVector;
	if (ComputeButtonLocalRect(ResolveFocusRingTargetButton(), FocusTL, FocusSize))
	{
		const FVector2D RingPos(
			FocusTL.X - PauseFocusRingOutset,
			FocusTL.Y - PauseFocusRingOutset);
		const FVector2D RingSize(
			FocusSize.X + 2.f * PauseFocusRingOutset,
			FocusSize.Y + PauseFocusRingOutset);
		SetSlotGeometry(TabFocusRing, true, RingPos, RingSize);
	}
	else
	{
		SetSlotGeometry(TabFocusRing, false, FVector2D::ZeroVector, FVector2D::ZeroVector);
	}

	return bChanged;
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
	if (NewInputType == ECommonInputType::Gamepad)
	{
		bLastInputWasPointer = false;
		bPointerHoverEnabled = false;
		bFocusVisible = true;
	}
	RefreshDevicePromptVisibility(NewInputType);
	if (NewInputType == ECommonInputType::Gamepad)
	{
		RefreshTabBarStyles();
	}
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

	SyncTabChromeGeometry();
}

bool UMordecaiPauseMenuWidget::DoesTabBarMatchModel() const
{
	if (!TabBar || TabBar->GetChildrenCount() != TabModel.Tabs.Num())
	{
		return false;
	}
	for (int32 Index = 0; Index < TabModel.Tabs.Num(); ++Index)
	{
		const UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(TabBar->GetChildAt(Index));
		if (!Button || Button->GetButtonId() != TabModel.Tabs[Index].TabId)
		{
			return false;
		}
	}
	return true;
}

void UMordecaiPauseMenuWidget::RebuildTabBar()
{
	if (!WidgetTree || !TabBar)
	{
		return; // Headless (NewObject) path — model only
	}

	if (DoesTabBarMatchModel())
	{
		RefreshTabBarStyles();
		return;
	}

	FocusedTabId = NAME_None;
	TabBar->ClearChildren();
	for (const FMordecaiPauseMenuTabEntry& Tab : TabModel.Tabs)
	{
		UMordecaiTabButton* Button = WidgetTree->ConstructWidget<UMordecaiTabButton>(UMordecaiTabButton::StaticClass());
		Button->InitButton(Tab.TabId);
		Button->OnClickedWithId.AddUniqueDynamic(this, &UMordecaiPauseMenuWidget::HandleTabButtonClicked);
		Button->OnHovered.AddUniqueDynamic(this, &UMordecaiPauseMenuWidget::HandleTabButtonHovered);
		Button->OnUnhovered.AddUniqueDynamic(this, &UMordecaiPauseMenuWidget::HandleTabButtonVisualStateChanged);
		Button->OnPressed.AddUniqueDynamic(this, &UMordecaiPauseMenuWidget::HandleTabButtonVisualStateChanged);
		Button->OnReleased.AddUniqueDynamic(this, &UMordecaiPauseMenuWidget::HandleTabButtonVisualStateChanged);

		const FName CapturedTabId = Tab.TabId;
		Button->OnReceivedFocusWithCause.BindWeakLambda(this, [this, CapturedTabId](FName, EFocusCause Cause)
		{
			HandleTabButtonFocusReceived(CapturedTabId, Cause);
		});
		Button->OnLostFocus.BindWeakLambda(this, [this, CapturedTabId]()
		{
			HandleTabButtonFocusLost(CapturedTabId);
		});
		Button->OnMouseDownWithId.BindWeakLambda(this, [this, CapturedTabId](FName)
		{
			HandleTabButtonMouseDown(CapturedTabId);
		});

		const bool bInitialActive = Tab.TabId == TabModel.ActiveTabId;
		const FLinearColor InitialContentColor = bInitialActive
			? CurrentThemeColors.Ink
			: CurrentThemeColors.TextMuted;
		if (UTexture2D* GlyphTex = ResolveTabGlyphTexture(Tab.TabId))
		{
			Button->SetLeadingGlyph(GlyphTex, InitialContentColor, FVector2D(24.f, 24.f), 8.f);
		}

		// Keep label as direct TextBlock child so bridge FirstTextChild(Button) reads it.
		// Width 76 + glyph 24 + gap 8 + horizontal padding 32 = 140 px minimum tab width.
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(Tab.DisplayName);
		Label->SetJustification(ETextJustify::Center);
		Label->SetMinDesiredWidth(76.f);
		MordecaiUITypography::Apply(Label, TEXT("ui_title"));
		if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Button->AddChild(Label)))
		{
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		if (UHorizontalBoxSlot* ButtonSlot = TabBar->AddChildToHorizontalBox(Button))
		{
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}

	RefreshTabBarStyles();
}

void UMordecaiPauseMenuWidget::RefreshTabBarStyles()
{
	if (!TabBar)
	{
		return;
	}

	for (int32 Index = 0; Index < TabModel.Tabs.Num() && Index < TabBar->GetChildrenCount(); ++Index)
	{
		UMordecaiTabButton* Button = Cast<UMordecaiTabButton>(TabBar->GetChildAt(Index));
		if (!Button)
		{
			continue;
		}
		const FMordecaiPauseMenuTabEntry& Tab = TabModel.Tabs[Index];
		const bool bActive = Tab.TabId == TabModel.ActiveTabId;
		const bool bPressed = !bActive && Button->IsPressed();
		const bool bHoverEligible = !bActive && bPointerHoverEnabled && Button->IsHovered();
		const bool bHovered = bHoverEligible && !bPressed;

		Button->SetStyle(MakePauseFolderTabStyle(CurrentThemeColors, CurrentTheme, bActive, bPointerHoverEnabled));

		FLinearColor TabFill = CurrentThemeColors.PlateRaised;
		if (bActive)
		{
			TabFill = CurrentThemeColors.Enamel;
		}
		else if (bPressed)
		{
			TabFill = CurrentThemeColors.Plate;
		}
		else if (bHovered)
		{
			TabFill = MixPauseSRGB(CurrentThemeColors.PlateRaised, CurrentThemeColors.Lip, 0.82f);
		}
		Button->SetBackgroundColor(TabFill);

		const FLinearColor ContentColor = bActive
			? CurrentThemeColors.Ink
			: ((bHovered || bPressed) ? CurrentThemeColors.Text : CurrentThemeColors.TextMuted);
		Button->SetLeadingGlyphTint(ContentColor);

		if (UTextBlock* Label = FindPauseFirstTextBlock(Button->GetContent()))
		{
			Label->SetText(Tab.DisplayName);
			Label->SetColorAndOpacity(FSlateColor(ContentColor));
		}

		// Selected 56 px (top 0), hover lift 53 px (top 3), idle 50 px (top 6).
		// S1: keep the slot's hit-test rect fixed during press and apply the extra press sink
		// (down to 47 px visual top 9) as paint-only VisualTopInset so clicking near y=225 never
		// loses hover before MouseButtonUp.
		const float SlotTopInset = bActive
			? PauseSelectedTabTopInset
			: (bHoverEligible ? PauseHoveredTabTopInset : PauseInactiveTabTopInset);
		const float VisualSink = bPressed
			? FMath::Max(0.f, PausePressedTabTopInset - SlotTopInset)
			: 0.f;
		Button->SetVisualTopInset(VisualSink);

		if (UHorizontalBoxSlot* ButtonSlot = Cast<UHorizontalBoxSlot>(Button->Slot))
		{
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
			ButtonSlot->SetPadding(FMargin(3.f, SlotTopInset, 3.f, 0.f));
		}
	}

	SyncTabChromeGeometry();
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
