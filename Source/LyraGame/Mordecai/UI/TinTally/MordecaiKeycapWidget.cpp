// Project Mordecai — Tin Tally Device-Aware Keycap Widget (US-104)

#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputBaseTypes.h"
#include "CommonInputSubsystem.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiKeycapWidget)

#define LOCTEXT_NAMESPACE "MordecaiKeycap"

namespace
{
	const TCHAR* StockControllerDataPath(EMordecaiKeycapDeviceFamily Family)
	{
		switch (Family)
		{
		case EMordecaiKeycapDeviceFamily::Xbox:
			return TEXT("/Game/UI/Foundation/Platform/Input/GamepadXboxSeriesX/CommonInput_Gamepad_XSX.CommonInput_Gamepad_XSX_C");
		case EMordecaiKeycapDeviceFamily::PlayStation:
			return TEXT("/Game/UI/Foundation/Platform/Input/GamepadPS5/CommonInput_Gamepad_PS5.CommonInput_Gamepad_PS5_C");
		case EMordecaiKeycapDeviceFamily::KeyboardMouse:
		default:
			return TEXT("/Game/UI/Foundation/Platform/Input/KeyboardMouse/CommonInput_KeyboardMouse.CommonInput_KeyboardMouse_C");
		}
	}

	bool IsPlayStationGamepadName(FName GamepadName)
	{
		if (GamepadName.IsNone())
		{
			return false;
		}
		const FString Name = GamepadName.ToString();
		return Name.Equals(TEXT("PS5"), ESearchCase::IgnoreCase)
			|| Name.Equals(TEXT("PS4"), ESearchCase::IgnoreCase)
			|| Name.Contains(TEXT("PlayStation"), ESearchCase::IgnoreCase)
			|| Name.Contains(TEXT("DualSense"), ESearchCase::IgnoreCase)
			|| Name.Contains(TEXT("DualShock"), ESearchCase::IgnoreCase);
	}

	bool IsMouseKey(const FKey& Key)
	{
		return Key.IsMouseButton()
			|| Key == EKeys::MouseX
			|| Key == EKeys::MouseY
			|| Key == EKeys::MouseWheelAxis
			|| Key == EKeys::MouseScrollUp
			|| Key == EKeys::MouseScrollDown;
	}

	bool IsDPadKey(const FKey& Key)
	{
		return Key == EKeys::Gamepad_DPad_Up
			|| Key == EKeys::Gamepad_DPad_Down
			|| Key == EKeys::Gamepad_DPad_Left
			|| Key == EKeys::Gamepad_DPad_Right;
	}

	bool IsGamepadFaceOrStickKey(const FKey& Key)
	{
		return Key == EKeys::Gamepad_FaceButton_Bottom
			|| Key == EKeys::Gamepad_FaceButton_Right
			|| Key == EKeys::Gamepad_FaceButton_Left
			|| Key == EKeys::Gamepad_FaceButton_Top
			|| Key == EKeys::Gamepad_LeftThumbstick
			|| Key == EKeys::Gamepad_RightThumbstick;
	}

	bool IsGamepadPillKey(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftShoulder
			|| Key == EKeys::Gamepad_RightShoulder
			|| Key == EKeys::Gamepad_LeftTrigger
			|| Key == EKeys::Gamepad_RightTrigger
			|| Key == EKeys::Gamepad_LeftTriggerAxis
			|| Key == EKeys::Gamepad_RightTriggerAxis
			|| Key == EKeys::Gamepad_Special_Left
			|| Key == EKeys::Gamepad_Special_Right;
	}

	bool IsWideKeyboardKey(const FKey& Key)
	{
		return Key == EKeys::Tab
			|| Key == EKeys::Escape
			|| Key == EKeys::LeftShift
			|| Key == EKeys::RightShift
			|| Key == EKeys::LeftAlt
			|| Key == EKeys::RightAlt
			|| Key == EKeys::LeftControl
			|| Key == EKeys::RightControl
			|| Key == EKeys::SpaceBar
			|| Key == EKeys::Enter
			|| Key == EKeys::BackSpace;
	}
}

void UMordecaiKeycapWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	RefreshVisuals();
}

void UMordecaiKeycapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this, BoundThemeSubsystem, ThemeChangedHandle,
		this, &UMordecaiKeycapWidget::ApplyTheme);
	BindCommonInput();
	RefreshVisuals();
}

void UMordecaiKeycapWidget::NativeDestruct()
{
	UnbindCommonInput();
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiKeycapWidget::BuildDefaultLayout()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("KeycapRoot"));
	WidgetTree->RootWidget = Root;

	KeycapSolidFrame = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Keycap(
			CurrentThemeColors, EMordecaiKeycapShape::Square, EMordecaiKeycapState::Normal, CurrentTheme),
		TEXT("KeycapSolidFrame"));
	if (UOverlaySlot* SolidSlot = Root->AddChildToOverlay(KeycapSolidFrame))
	{
		SolidSlot->SetHorizontalAlignment(HAlign_Fill);
		SolidSlot->SetVerticalAlignment(VAlign_Fill);
	}

	KeycapUnboundFrame = FMordecaiUIPrimitiveBuilder::Build(
		WidgetTree,
		FMordecaiUIPrimitiveBuilder::Keycap(
			CurrentThemeColors, EMordecaiKeycapShape::Square, EMordecaiKeycapState::Unbound, CurrentTheme),
		TEXT("KeycapUnboundFrame"));
	KeycapUnboundFrame->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* UnboundSlot = Root->AddChildToOverlay(KeycapUnboundFrame))
	{
		UnboundSlot->SetHorizontalAlignment(HAlign_Fill);
		UnboundSlot->SetVerticalAlignment(VAlign_Fill);
	}

	KeycapGlyphScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("KeycapGlyphScaleBox"));
	KeycapGlyphScaleBox->SetStretch(EStretch::ScaleToFit);
	KeycapGlyphScaleBox->SetStretchDirection(EStretchDirection::DownOnly);
	KeycapGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("KeycapGlyph"));
	KeycapGlyph->SetVisibility(ESlateVisibility::Collapsed);
	KeycapGlyphScaleBox->SetContent(KeycapGlyph);
	if (UOverlaySlot* GlyphSlot = Root->AddChildToOverlay(KeycapGlyphScaleBox))
	{
		GlyphSlot->SetHorizontalAlignment(HAlign_Fill);
		GlyphSlot->SetVerticalAlignment(VAlign_Fill);
		GlyphSlot->SetPadding(FMargin(4.f, 3.f, 4.f, 6.f));
	}

	KeycapLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("KeycapLabel"));
	KeycapLabel->SetJustification(ETextJustify::Center);
	KeycapLabel->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Ink));
	KeycapLabel->SetVisibility(ESlateVisibility::Collapsed);
	MordecaiUITypography::Apply(KeycapLabel, TEXT("num_s"));
	FSlateFontInfo Font = KeycapLabel->GetFont();
	Font.TypefaceFontName = TEXT("ExtraBold");
	KeycapLabel->SetFont(Font);
	if (UOverlaySlot* LabelSlot = Root->AddChildToOverlay(KeycapLabel))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		LabelSlot->SetPadding(FMargin(4.f, 1.f, 4.f, 5.f));
	}
}

void UMordecaiKeycapWidget::BindCommonInput()
{
	UnbindCommonInput();
	if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
	{
		if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer))
		{
			BoundCommonInput = CommonInput;
			InputMethodChangedHandle = CommonInput->OnInputMethodChangedNative.AddUObject(
				this, &UMordecaiKeycapWidget::HandleInputMethodChanged);
			GamepadChangedHandle = CommonInput->GetOnGamepadChangeDetected().AddUObject(
				this, &UMordecaiKeycapWidget::HandleGamepadChanged);
			bSubscribedToCommonInput = true;
		}
	}
}

void UMordecaiKeycapWidget::UnbindCommonInput()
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
	bSubscribedToCommonInput = false;
}

void UMordecaiKeycapWidget::HandleInputMethodChanged(ECommonInputType NewInputType)
{
	(void)NewInputType;
	RefreshVisuals();
}

void UMordecaiKeycapWidget::HandleGamepadChanged(FName NewGamepadName)
{
	(void)NewGamepadName;
	RefreshVisuals();
}

void UMordecaiKeycapWidget::SetKeyBindings(FKey InKeyboardMouseKey, FKey InGamepadKey)
{
	KeyboardMouseKey = InKeyboardMouseKey;
	GamepadKey = InGamepadKey;
	RefreshVisuals();
}

void UMordecaiKeycapWidget::SetAction(EMordecaiKeycapAction InAction)
{
	FKey KBMKey;
	FKey PadKey;
	GetHeroActionKeys(InAction, KBMKey, PadKey);
	SetKeyBindings(KBMKey, PadKey);
}

void UMordecaiKeycapWidget::SetVisualState(EMordecaiKeycapState InState)
{
	RequestedState = InState;
	RefreshVisuals();
}

void UMordecaiKeycapWidget::SetUseCenteredFrontEndPadding(bool bEnable)
{
	bUseCenteredFrontEndPadding = bEnable;
	RefreshVisuals();
}

void UMordecaiKeycapWidget::SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily InFamily)
{
	PreviewDeviceFamilyOverride = InFamily;
	RefreshVisuals();
}

void UMordecaiKeycapWidget::ClearPreviewDeviceFamily()
{
	PreviewDeviceFamilyOverride.Reset();
	RefreshVisuals();
}

void UMordecaiKeycapWidget::ApplyExplicitTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiKeycapWidget::ApplyTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	RefreshVisuals();
}

EMordecaiKeycapDeviceFamily UMordecaiKeycapWidget::ComputeCurrentDeviceFamily() const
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
		return ResolveDeviceFamily(
			CommonInput->GetCurrentInputType(),
			CommonInput->GetCurrentGamepadName());
	}
	return EMordecaiKeycapDeviceFamily::KeyboardMouse;
}

void UMordecaiKeycapWidget::RefreshVisuals()
{
	ActiveDeviceFamily = ComputeCurrentDeviceFamily();
	ActiveKey = (ActiveDeviceFamily == EMordecaiKeycapDeviceFamily::KeyboardMouse)
		? KeyboardMouseKey
		: GamepadKey;

	const bool bBound = ActiveKey.IsValid();
	EffectiveState = bBound ? RequestedState : EMordecaiKeycapState::Unbound;
	ActiveShape = ResolveShapeForKey(ActiveKey, ActiveDeviceFamily);

	FSlateBrush StockBrush;
	FString AssetPath;
	if (bBound)
	{
		CachedDisplayText = ResolveDisplayTextForKey(ActiveKey, ActiveDeviceFamily);
		bHasStockGlyphBrush = TryResolveStockInputBrush(ActiveKey, ActiveDeviceFamily, StockBrush, AssetPath);
		CachedGlyphAssetPath = bHasStockGlyphBrush ? AssetPath : FString();
	}
	else
	{
		CachedDisplayText = FText::GetEmpty();
		CachedGlyphAssetPath.Reset();
		bHasStockGlyphBrush = false;
	}

	const bool bUnbound = (EffectiveState == EMordecaiKeycapState::Unbound);
	const bool bPressed = (EffectiveState == EMordecaiKeycapState::Pressed);
	const bool bDisabled = (EffectiveState == EMordecaiKeycapState::Disabled);

	if (KeycapSolidFrame)
	{
		if (!bUnbound)
		{
			FMordecaiUIPrimitiveBuilder::Apply(
				KeycapSolidFrame,
				FMordecaiUIPrimitiveBuilder::Keycap(
					CurrentThemeColors, ActiveShape, EffectiveState, CurrentTheme));
			KeycapSolidFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			KeycapSolidFrame->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (KeycapUnboundFrame)
	{
		if (bUnbound)
		{
			FMordecaiUIPrimitiveBuilder::Apply(
				KeycapUnboundFrame,
				FMordecaiUIPrimitiveBuilder::Keycap(
					CurrentThemeColors, ActiveShape, EMordecaiKeycapState::Unbound, CurrentTheme));
			KeycapUnboundFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			KeycapUnboundFrame->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const FLinearColor ForegroundTint = bDisabled
		? CurrentThemeColors.TextMuted
		: CurrentThemeColors.Ink;

	if (KeycapGlyph)
	{
		if (!bUnbound && bHasStockGlyphBrush)
		{
			FSlateBrush DisplayBrush = StockBrush;
			DisplayBrush.DrawAs = ESlateBrushDrawType::Image;
			DisplayBrush.ImageSize = FVector2D(24.f, 24.f);
			DisplayBrush.TintColor = FSlateColor(ForegroundTint);
			KeycapGlyph->SetBrush(DisplayBrush);
			KeycapGlyph->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (KeycapGlyphScaleBox)
			{
				KeycapGlyphScaleBox->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (UOverlaySlot* GlyphSlot = Cast<UOverlaySlot>(KeycapGlyphScaleBox->Slot))
				{
					if (bUseCenteredFrontEndPadding)
					{
						// Equalize vertical padding totals (8px) unpressed vs pressed so the
						// 24x24 stock glyph renders at full 24px inside 32px front-end caps
						// without a 2px size jump on press, dropping 2px to match FacePadding.
						GlyphSlot->SetPadding(bPressed
							? FMargin(4.f, 4.f, 4.f, 4.f)
							: FMargin(4.f, 2.f, 4.f, 6.f));
					}
					else
					{
						GlyphSlot->SetPadding(bPressed
							? FMargin(4.f, 5.f, 4.f, 4.f)
							: FMargin(4.f, 3.f, 4.f, 6.f));
					}
				}
			}
		}
		else
		{
			KeycapGlyph->SetVisibility(ESlateVisibility::Collapsed);
			if (KeycapGlyphScaleBox)
			{
				KeycapGlyphScaleBox->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}

	if (KeycapLabel)
	{
		if (!bUnbound && !bHasStockGlyphBrush)
		{
			KeycapLabel->SetText(CachedDisplayText);
			MordecaiUITypography::Apply(KeycapLabel, TEXT("num_s"));
			FSlateFontInfo Font = KeycapLabel->GetFont();
			Font.TypefaceFontName = TEXT("ExtraBold");
			KeycapLabel->SetFont(Font);
			KeycapLabel->SetColorAndOpacity(FSlateColor(ForegroundTint));
			KeycapLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UOverlaySlot* LabelSlot = Cast<UOverlaySlot>(KeycapLabel->Slot))
			{
				if (bUseCenteredFrontEndPadding)
				{
					// D12 / R1: 32px front-end caps with >= 6 design px/side horizontal clearance,
					// 32px square minimum (single-letter F: 14 + 18 = 32px), and vertically centred ink.
					KeycapLabel->SetLineHeightPercentage(1.0f);
					AppliedLabelLineHeightPercentage = 1.0f;
					const float PadH = (ActiveShape == EMordecaiKeycapShape::Pill) ? 12.f : 9.f;
					const FString LabelStr = CachedDisplayText.ToString();
					const bool bHasDescender = LabelStr.Contains(TEXT("g"), ESearchCase::CaseSensitive)
						|| LabelStr.Contains(TEXT("j"), ESearchCase::CaseSensitive)
						|| LabelStr.Contains(TEXT("p"), ESearchCase::CaseSensitive)
						|| LabelStr.Contains(TEXT("q"), ESearchCase::CaseSensitive)
						|| LabelStr.Contains(TEXT("y"), ESearchCase::CaseSensitive);
					const float NormalTop = bHasDescender ? 1.f : 2.f;
					const float NormalBot = bHasDescender ? 3.f : 2.f;
					LabelSlot->SetPadding(bPressed
						? FMargin(PadH, NormalTop + 1.f, PadH, FMath::Max(0.f, NormalBot - 1.f))
						: FMargin(PadH, NormalTop, PadH, NormalBot));
				}
				else
				{
					LabelSlot->SetPadding(bPressed
						? FMargin(4.f, 3.f, 4.f, 3.f)
						: FMargin(4.f, 1.f, 4.f, 5.f));
				}
			}
		}
		else
		{
			KeycapLabel->SetText(FText::GetEmpty());
			KeycapLabel->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	SetRenderOpacity(bDisabled ? 0.72f : 1.f);
}

EMordecaiKeycapDeviceFamily UMordecaiKeycapWidget::ResolveDeviceFamily(
	ECommonInputType InputType,
	FName GamepadName)
{
	if (InputType == ECommonInputType::Gamepad)
	{
		return IsPlayStationGamepadName(GamepadName)
			? EMordecaiKeycapDeviceFamily::PlayStation
			: EMordecaiKeycapDeviceFamily::Xbox;
	}
	return EMordecaiKeycapDeviceFamily::KeyboardMouse;
}

FName UMordecaiKeycapWidget::GetCanonicalGamepadName(EMordecaiKeycapDeviceFamily Family)
{
	switch (Family)
	{
	case EMordecaiKeycapDeviceFamily::Xbox:
		return FName(TEXT("XSX"));
	case EMordecaiKeycapDeviceFamily::PlayStation:
		return FName(TEXT("PS5"));
	case EMordecaiKeycapDeviceFamily::KeyboardMouse:
	default:
		return NAME_None;
	}
}

void UMordecaiKeycapWidget::GetHeroActionKeys(
	EMordecaiKeycapAction Action,
	FKey& OutKeyboardMouseKey,
	FKey& OutGamepadKey)
{
	OutKeyboardMouseKey = FKey();
	OutGamepadKey = FKey();

	// Mirrors UMordecaiHeroComponent::InitializePlayerInput (Decision #4: no binding changes).
	switch (Action)
	{
	case EMordecaiKeycapAction::Interact:
		OutKeyboardMouseKey = EKeys::F;
		OutGamepadKey = EKeys::Gamepad_FaceButton_Left;
		break;
	case EMordecaiKeycapAction::Inventory:
		OutKeyboardMouseKey = EKeys::I;
		OutGamepadKey = FKey();
		break;
	case EMordecaiKeycapAction::Pause:
		OutKeyboardMouseKey = EKeys::Escape;
		OutGamepadKey = EKeys::Gamepad_Special_Right;
		break;
	case EMordecaiKeycapAction::Spell1:
		OutKeyboardMouseKey = EKeys::Q;
		OutGamepadKey = EKeys::Gamepad_LeftShoulder;
		break;
	case EMordecaiKeycapAction::Spell2:
		OutKeyboardMouseKey = EKeys::E;
		OutGamepadKey = EKeys::Gamepad_RightShoulder;
		break;
	case EMordecaiKeycapAction::Spell3:
		// Stone Skin: R on KBM, intentionally unbound on gamepad (Decision #4).
		OutKeyboardMouseKey = EKeys::R;
		OutGamepadKey = FKey();
		break;
	case EMordecaiKeycapAction::Spell4:
		OutKeyboardMouseKey = EKeys::One;
		OutGamepadKey = EKeys::Gamepad_DPad_Up;
		break;
	case EMordecaiKeycapAction::WeaponSwapNext:
		OutKeyboardMouseKey = EKeys::Tab;
		OutGamepadKey = EKeys::Gamepad_FaceButton_Top;
		break;
	case EMordecaiKeycapAction::WeaponSwapPrev:
		OutKeyboardMouseKey = EKeys::Backslash;
		OutGamepadKey = FKey();
		break;
	case EMordecaiKeycapAction::LightAttack:
	case EMordecaiKeycapAction::HeavyAttack:
		OutKeyboardMouseKey = EKeys::LeftMouseButton;
		OutGamepadKey = EKeys::Gamepad_RightTriggerAxis;
		break;
	case EMordecaiKeycapAction::Block:
		OutKeyboardMouseKey = EKeys::RightMouseButton;
		OutGamepadKey = EKeys::Gamepad_LeftTriggerAxis;
		break;
	case EMordecaiKeycapAction::Dodge:
		OutKeyboardMouseKey = EKeys::LeftAlt;
		OutGamepadKey = EKeys::Gamepad_FaceButton_Right;
		break;
	case EMordecaiKeycapAction::Jump:
		OutKeyboardMouseKey = EKeys::SpaceBar;
		OutGamepadKey = EKeys::Gamepad_FaceButton_Bottom;
		break;
	case EMordecaiKeycapAction::Sprint:
		OutKeyboardMouseKey = EKeys::LeftShift;
		OutGamepadKey = EKeys::Gamepad_LeftThumbstick;
		break;
	case EMordecaiKeycapAction::None:
	default:
		break;
	}
}

EMordecaiKeycapShape UMordecaiKeycapWidget::ResolveShapeForKey(
	const FKey& Key,
	EMordecaiKeycapDeviceFamily Family)
{
	if (!Key.IsValid())
	{
		return EMordecaiKeycapShape::Square;
	}
	if (Family == EMordecaiKeycapDeviceFamily::KeyboardMouse)
	{
		if (IsMouseKey(Key))
		{
			return EMordecaiKeycapShape::Mouse;
		}
		if (IsWideKeyboardKey(Key))
		{
			return EMordecaiKeycapShape::Pill;
		}
		return EMordecaiKeycapShape::Square;
	}
	if (IsDPadKey(Key))
	{
		return EMordecaiKeycapShape::DPad;
	}
	if (IsGamepadFaceOrStickKey(Key))
	{
		return EMordecaiKeycapShape::Round;
	}
	if (IsGamepadPillKey(Key))
	{
		return EMordecaiKeycapShape::Pill;
	}
	return EMordecaiKeycapShape::Round;
}

FText UMordecaiKeycapWidget::ResolveDisplayTextForKey(
	const FKey& Key,
	EMordecaiKeycapDeviceFamily Family)
{
	if (!Key.IsValid())
	{
		return FText::GetEmpty();
	}

	if (Family == EMordecaiKeycapDeviceFamily::KeyboardMouse)
	{
		if (Key == EKeys::Escape) { return LOCTEXT("KeyEsc", "Esc"); }
		if (Key == EKeys::Tab) { return LOCTEXT("KeyTab", "Tab"); }
		if (Key == EKeys::LeftShift || Key == EKeys::RightShift) { return LOCTEXT("KeyShift", "Shift"); }
		if (Key == EKeys::LeftAlt || Key == EKeys::RightAlt) { return LOCTEXT("KeyAlt", "Alt"); }
		if (Key == EKeys::SpaceBar) { return LOCTEXT("KeySpace", "Space"); }
		if (Key == EKeys::LeftMouseButton) { return LOCTEXT("KeyLMB", "LMB"); }
		if (Key == EKeys::RightMouseButton) { return LOCTEXT("KeyRMB", "RMB"); }
		if (Key == EKeys::MiddleMouseButton) { return LOCTEXT("KeyMMB", "MMB"); }
		if (Key == EKeys::One) { return LOCTEXT("Key1", "1"); }
		if (Key == EKeys::Two) { return LOCTEXT("Key2", "2"); }
		if (Key == EKeys::Three) { return LOCTEXT("Key3", "3"); }
		if (Key == EKeys::Four) { return LOCTEXT("Key4", "4"); }
		return Key.GetDisplayName(false);
	}

	const bool bPS = (Family == EMordecaiKeycapDeviceFamily::PlayStation);
	if (Key == EKeys::Gamepad_FaceButton_Bottom) { return bPS ? LOCTEXT("PSCross", "Cross") : LOCTEXT("XBA", "A"); }
	if (Key == EKeys::Gamepad_FaceButton_Right) { return bPS ? LOCTEXT("PSCircle", "Circle") : LOCTEXT("XBB", "B"); }
	if (Key == EKeys::Gamepad_FaceButton_Left) { return bPS ? LOCTEXT("PSSquare", "Square") : LOCTEXT("XBX", "X"); }
	if (Key == EKeys::Gamepad_FaceButton_Top) { return bPS ? LOCTEXT("PSTriangle", "Triangle") : LOCTEXT("XBY", "Y"); }
	if (Key == EKeys::Gamepad_LeftShoulder) { return bPS ? LOCTEXT("PSL1", "L1") : LOCTEXT("XBLB", "LB"); }
	if (Key == EKeys::Gamepad_RightShoulder) { return bPS ? LOCTEXT("PSR1", "R1") : LOCTEXT("XBRB", "RB"); }
	if (Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_LeftTriggerAxis) { return bPS ? LOCTEXT("PSL2", "L2") : LOCTEXT("XBLT", "LT"); }
	if (Key == EKeys::Gamepad_RightTrigger || Key == EKeys::Gamepad_RightTriggerAxis) { return bPS ? LOCTEXT("PSR2", "R2") : LOCTEXT("XBRT", "RT"); }
	if (Key == EKeys::Gamepad_Special_Right) { return bPS ? LOCTEXT("PSOptions", "Options") : LOCTEXT("XBMenu", "Menu"); }
	if (Key == EKeys::Gamepad_Special_Left) { return bPS ? LOCTEXT("PSShare", "Share") : LOCTEXT("XBView", "View"); }
	if (Key == EKeys::Gamepad_LeftThumbstick) { return LOCTEXT("PadL3", "L3"); }
	if (Key == EKeys::Gamepad_RightThumbstick) { return LOCTEXT("PadR3", "R3"); }
	if (Key == EKeys::Gamepad_DPad_Up) { return LOCTEXT("PadDPadUp", "D-Pad Up"); }
	if (Key == EKeys::Gamepad_DPad_Down) { return LOCTEXT("PadDPadDown", "D-Pad Down"); }
	if (Key == EKeys::Gamepad_DPad_Left) { return LOCTEXT("PadDPadLeft", "D-Pad Left"); }
	if (Key == EKeys::Gamepad_DPad_Right) { return LOCTEXT("PadDPadRight", "D-Pad Right"); }
	return Key.GetDisplayName(false);
}

bool UMordecaiKeycapWidget::TryResolveStockInputBrush(
	const FKey& Key,
	EMordecaiKeycapDeviceFamily Family,
	FSlateBrush& OutBrush,
	FString& OutAssetPath)
{
	OutBrush = FSlateBrush();
	OutAssetPath.Reset();
	if (!Key.IsValid())
	{
		return false;
	}

	const ECommonInputType InputType = (Family == EMordecaiKeycapDeviceFamily::KeyboardMouse)
		? ECommonInputType::MouseAndKeyboard
		: ECommonInputType::Gamepad;
	const FName GamepadName = GetCanonicalGamepadName(Family);

	bool bFound = false;
	if (const UCommonInputPlatformSettings* PlatformSettings = UCommonInputPlatformSettings::Get())
	{
		bFound = PlatformSettings->TryGetInputBrush(OutBrush, Key, InputType, GamepadName);
	}

	// Headless automation environments may query before platform controller data
	// Blueprints finish lazy loading; resolve directly from the registered stock CDO.
	if (!bFound)
	{
		if (UClass* ControllerClass = LoadClass<UCommonInputBaseControllerData>(
			nullptr, StockControllerDataPath(Family)))
		{
			if (const UCommonInputBaseControllerData* CDO =
				ControllerClass->GetDefaultObject<UCommonInputBaseControllerData>())
			{
				bFound = CDO->TryGetInputBrush(OutBrush, Key);
			}
		}
	}

	if (!bFound)
	{
		return false;
	}

	if (const UObject* Resource = OutBrush.GetResourceObject())
	{
		OutAssetPath = Resource->GetPathName();
		return true;
	}
	return false;
}

FString UMordecaiKeycapWidget::DeviceFamilyToString(EMordecaiKeycapDeviceFamily Family)
{
	switch (Family)
	{
	case EMordecaiKeycapDeviceFamily::Xbox:
		return TEXT("xbox");
	case EMordecaiKeycapDeviceFamily::PlayStation:
		return TEXT("playstation");
	case EMordecaiKeycapDeviceFamily::KeyboardMouse:
	default:
		return TEXT("kbm");
	}
}

FString UMordecaiKeycapWidget::KeycapStateToString(EMordecaiKeycapState State)
{
	switch (State)
	{
	case EMordecaiKeycapState::Normal:
		return TEXT("normal");
	case EMordecaiKeycapState::Pressed:
		return TEXT("pressed");
	case EMordecaiKeycapState::Disabled:
		return TEXT("disabled");
	case EMordecaiKeycapState::Unbound:
	default:
		return TEXT("unbound");
	}
}

FString UMordecaiKeycapWidget::KeycapShapeToString(EMordecaiKeycapShape Shape)
{
	switch (Shape)
	{
	case EMordecaiKeycapShape::Round:
		return TEXT("round");
	case EMordecaiKeycapShape::Pill:
		return TEXT("pill");
	case EMordecaiKeycapShape::Mouse:
		return TEXT("mouse");
	case EMordecaiKeycapShape::DPad:
		return TEXT("dpad");
	case EMordecaiKeycapShape::Square:
	default:
		return TEXT("square");
	}
}

#undef LOCTEXT_NAMESPACE
