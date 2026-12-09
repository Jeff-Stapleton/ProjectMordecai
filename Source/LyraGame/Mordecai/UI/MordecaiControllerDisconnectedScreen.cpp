// Project Mordecai — Tin Tally Controller Disconnected Screen & Monitor (US-109)

#include "Mordecai/UI/MordecaiControllerDisconnectedScreen.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonLocalPlayer.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Mordecai/UI/MordecaiDialogButton.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "NativeGameplayTags.h"
#include "PrimaryGameLayout.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiControllerDisconnectedScreen)

#define LOCTEXT_NAMESPACE "MordecaiControllerDisconnected"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Mordecai_Disconnect_Layer_Modal, "UI.Layer.Modal");

namespace MordecaiDisconnectPrivate
{
	constexpr float PlateWidth = 640.f;
	static const TCHAR* const GlyphControlsPath = TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_controls.T_UI_Glyph_controls");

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
}

// ---------------------------------------------------------------------------
// UMordecaiControllerDisconnectedScreen
// ---------------------------------------------------------------------------

UMordecaiControllerDisconnectedScreen::UMordecaiControllerDisconnectedScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsBackHandler = false;
}

void UMordecaiControllerDisconnectedScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiControllerDisconnectedScreen::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiControllerDisconnectedScreen::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

TOptional<FUIInputConfig> UMordecaiControllerDisconnectedScreen::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

void UMordecaiControllerDisconnectedScreen::BuildDefaultLayout()
{
	using namespace MordecaiDisconnectPrivate;

	VeilBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VeilBorder"));
	VeilBorder->SetHorizontalAlignment(HAlign_Center);
	VeilBorder->SetVerticalAlignment(VAlign_Center);
	VeilBorder->SetPadding(FMargin(24.f));
	WidgetTree->RootWidget = VeilBorder;

	USizeBox* PlateSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DisconnectPlateSize"));
	PlateSize->SetWidthOverride(PlateWidth);
	VeilBorder->SetContent(PlateSize);

	const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
		CurrentThemeColors, EMordecaiUIPrintDepth::Menu, CurrentTheme);
	PlateOverlay = FMordecaiUIPrimitiveBuilder::Build(WidgetTree, PlateSpec, TEXT("DisconnectPlateOverlay"));
	PlateSize->SetContent(PlateOverlay);

	UBorder* PaddingBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DisconnectPadding"));
	FSlateBrush NoDraw;
	NoDraw.DrawAs = ESlateBrushDrawType::NoDrawType;
	PaddingBorder->SetBrush(NoDraw);
	PaddingBorder->SetPadding(FMargin(32.f, 28.f, 32.f, 28.f));
	if (UOverlaySlot* PadSlot = PlateOverlay->AddChildToOverlay(PaddingBorder))
	{
		PadSlot->SetHorizontalAlignment(HAlign_Fill);
		PadSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DisconnectStack"));
	PaddingBorder->SetContent(Stack);

	// Header row: controls glyph stamp on enamel + plain-voice title
	UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DisconnectHeaderRow"));
	if (UVerticalBoxSlot* HeaderSlot = Stack->AddChildToVerticalBox(HeaderRow))
	{
		HeaderSlot->SetHorizontalAlignment(HAlign_Fill);
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	USizeBox* StampSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StampSize"));
	StampSize->SetWidthOverride(36.f);
	StampSize->SetHeightOverride(36.f);
	StampBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StampBorder"));
	StampBorder->SetHorizontalAlignment(HAlign_Center);
	StampBorder->SetVerticalAlignment(VAlign_Center);
	StampSize->SetContent(StampBorder);

	USizeBox* GlyphSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StampGlyphSize"));
	GlyphSize->SetWidthOverride(20.f);
	GlyphSize->SetHeightOverride(20.f);
	StampGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("StampGlyph"));
	if (UTexture2D* ControlsTex = Cast<UTexture2D>(FSoftObjectPath(GlyphControlsPath).TryLoad()))
	{
		StampGlyph->SetBrushFromTexture(ControlsTex, false);
	}
	GlyphSize->SetContent(StampGlyph);
	StampBorder->SetContent(GlyphSize);

	if (UHorizontalBoxSlot* StampSlot = HeaderRow->AddChildToHorizontalBox(StampSize))
	{
		StampSlot->SetVerticalAlignment(VAlign_Center);
		StampSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
	}

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetText(LOCTEXT("DisconnectTitle", "Controller disconnected"));
	MordecaiUITypography::Apply(TitleText, TEXT("ui_title"));
	if (UHorizontalBoxSlot* TitleSlot = HeaderRow->AddChildToHorizontalBox(TitleText))
	{
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	BodyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BodyText"));
	BodyText->SetText(LOCTEXT("DisconnectBody", "Reconnect it to keep playing."));
	BodyText->SetAutoWrapText(true);
	BodyText->SetWrapTextAt(PlateWidth - 80.f);
	MordecaiUITypography::Apply(BodyText, TEXT("ui_body"));
	if (UVerticalBoxSlot* BodySlot = Stack->AddChildToVerticalBox(BodyText))
	{
		BodySlot->SetHorizontalAlignment(HAlign_Fill);
		BodySlot->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	}

	// Preserved strict-pairing switch-user row (collapsed on PC by ULyraControllerDisconnectedScreen::NativeOnActivated).
	// Intentionally NO "Continue" button (PM call 2026-12-08).
	HBox_SwitchUser = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HBox_SwitchUser"));
	HBox_SwitchUser->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* SwitchSlot = Stack->AddChildToVerticalBox(HBox_SwitchUser))
	{
		SwitchSlot->SetHorizontalAlignment(HAlign_Right);
	}

	UMordecaiDialogButton* ChangeUserBtn = WidgetTree->ConstructWidget<UMordecaiDialogButton>(
		UMordecaiDialogButton::StaticClass(), TEXT("Button_ChangeUser"));
	ChangeUserBtn->SetButtonText(LOCTEXT("ChangeUser", "Change User"));
	ChangeUserBtn->SetPrimaryStyle(true);
	ChangeUserBtn->SetVisibility(ESlateVisibility::Hidden);
	Button_ChangeUser = ChangeUserBtn;
	HBox_SwitchUser->AddChildToHorizontalBox(ChangeUserBtn);

	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiControllerDisconnectedScreen::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiControllerDisconnectedScreen::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	using namespace MordecaiDisconnectPrivate;

	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	const float OutlineW = Theme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	if (VeilBorder)
	{
		VeilBorder->SetBrushColor(Colors.Veil);
	}

	if (PlateOverlay)
	{
		const FMordecaiUIPrimitiveSpec PlateSpec = FMordecaiUIPrimitiveBuilder::Plate(
			Colors, EMordecaiUIPrintDepth::Menu, Theme);
		FMordecaiUIPrimitiveBuilder::Apply(PlateOverlay, PlateSpec);
	}

	if (StampBorder)
	{
		StampBorder->SetBrush(MakeRoundedBrush(Colors.Enamel, 8.f, Colors.Ink, OutlineW));
	}

	if (StampGlyph)
	{
		StampGlyph->SetColorAndOpacity(Colors.Ink);
	}

	if (TitleText)
	{
		TitleText->SetColorAndOpacity(FSlateColor(Colors.Text));
	}

	if (BodyText)
	{
		BodyText->SetColorAndOpacity(FSlateColor(Theme == EMordecaiUITheme::HighContrast ? Colors.Text : Colors.TextMuted));
	}

	if (UMordecaiDialogButton* ChangeBtn = Cast<UMordecaiDialogButton>(Button_ChangeUser.Get()))
	{
		ChangeBtn->ApplyExplicitTheme(Theme, Colors);
	}
}

FText UMordecaiControllerDisconnectedScreen::GetTitleText() const
{
	return TitleText ? TitleText->GetText() : FText::GetEmpty();
}

FText UMordecaiControllerDisconnectedScreen::GetBodyText() const
{
	return BodyText ? BodyText->GetText() : FText::GetEmpty();
}

// ---------------------------------------------------------------------------
// UMordecaiControllerDisconnectSubsystem
// ---------------------------------------------------------------------------

void UMordecaiControllerDisconnectSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UCommonInputSubsystem* CommonInput = Collection.InitializeDependency<UCommonInputSubsystem>())
	{
		LastInputType = CommonInput->GetCurrentInputType();
		InputMethodChangedHandle = CommonInput->OnInputMethodChangedNative.AddUObject(
			this, &ThisClass::HandleInputMethodChanged);
	}

	IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
	ConnectionChangedHandle = Mapper.GetOnInputDeviceConnectionChange().AddUObject(
		this, &ThisClass::HandleInputDeviceConnectionChanged);
}

void UMordecaiControllerDisconnectSubsystem::Deinitialize()
{
	StopRetryTicker();

	if (ConnectionChangedHandle.IsValid())
	{
		IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(ConnectionChangedHandle);
		ConnectionChangedHandle.Reset();
	}

	if (InputMethodChangedHandle.IsValid())
	{
		if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(GetLocalPlayer()))
		{
			CommonInput->OnInputMethodChangedNative.Remove(InputMethodChangedHandle);
		}
		InputMethodChangedHandle.Reset();
	}

	HideDisconnectScreen();
	Super::Deinitialize();
}

void UMordecaiControllerDisconnectSubsystem::SetLayoutOverrideForTest(UPrimaryGameLayout* InLayout)
{
	LayoutOverride = InLayout;
}

void UMordecaiControllerDisconnectSubsystem::HandleInputMethodChanged(ECommonInputType NewInputType)
{
	FInputDeviceId DetectedGamepad;
	if (NewInputType == ECommonInputType::Gamepad)
	{
		if (ULocalPlayer* LP = GetLocalPlayer())
		{
			const FPlatformUserId UserId = LP->GetPlatformUserId();
			TArray<FInputDeviceId> Devices;
			IPlatformInputDeviceMapper::Get().GetAllInputDevicesForUser(UserId, Devices);
			if (UInputDeviceSubsystem* DeviceSub = UInputDeviceSubsystem::Get())
			{
				for (const FInputDeviceId Dev : Devices)
				{
					if (IPlatformInputDeviceMapper::Get().GetInputDeviceConnectionState(Dev) == EInputDeviceConnectionState::Connected)
					{
						const FHardwareDeviceIdentifier Info = DeviceSub->GetInputDeviceHardwareIdentifier(Dev);
						if (Info.PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad)
						{
							DetectedGamepad = Dev;
							break;
						}
					}
				}
			}
		}
	}

	ProcessInputMethodChanged(NewInputType, DetectedGamepad);
}

void UMordecaiControllerDisconnectSubsystem::HandleInputDeviceConnectionChanged(
	EInputDeviceConnectionState NewState,
	FPlatformUserId PlatformUserId,
	FInputDeviceId DeviceId)
{
	ULocalPlayer* LP = GetLocalPlayer();
	if (!LP || PlatformUserId != LP->GetPlatformUserId())
	{
		return;
	}

	// Classify by scanning remaining connected gamepads mapped to this player (matches ULyraHUDLayout),
	// rather than querying the hardware identifier of a device that was just disconnected.
	bool bHasConnectedGamepad = false;
	const IPlatformInputDeviceMapper& DeviceMapper = IPlatformInputDeviceMapper::Get();
	TArray<FInputDeviceId> MappedDevices;
	DeviceMapper.GetAllInputDevicesForUser(PlatformUserId, MappedDevices);
	if (UInputDeviceSubsystem* DeviceSub = UInputDeviceSubsystem::Get())
	{
		for (const FInputDeviceId MappedDevice : MappedDevices)
		{
			if (DeviceMapper.GetInputDeviceConnectionState(MappedDevice) == EInputDeviceConnectionState::Connected)
			{
				const FHardwareDeviceIdentifier HardwareInfo = DeviceSub->GetInputDeviceHardwareIdentifier(MappedDevice);
				if (HardwareInfo.PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad)
				{
					bHasConnectedGamepad = true;
					break;
				}
			}
		}
	}

	ProcessGamepadPresenceChanged(NewState, DeviceId, bHasConnectedGamepad);
}

void UMordecaiControllerDisconnectSubsystem::ProcessInputMethodChanged(
	ECommonInputType NewInputType,
	FInputDeviceId OptionalActiveGamepadId)
{
	LastInputType = NewInputType;
	if (NewInputType == ECommonInputType::MouseAndKeyboard || NewInputType == ECommonInputType::Touch)
	{
		HideDisconnectScreen();
	}
	else if (NewInputType == ECommonInputType::Gamepad)
	{
		if (OptionalActiveGamepadId.IsValid())
		{
			ActiveGamepadDeviceId = OptionalActiveGamepadId;
		}
		if (bDisconnectPending && !ActiveScreen.IsValid())
		{
			TryPushDisconnectScreen();
		}
	}
}

void UMordecaiControllerDisconnectSubsystem::ProcessGamepadPresenceChanged(
	EInputDeviceConnectionState NewState,
	FInputDeviceId DeviceId,
	bool bHasConnectedGamepad)
{
	if (NewState == EInputDeviceConnectionState::Disconnected)
	{
		if (LastInputType == ECommonInputType::Gamepad && !bHasConnectedGamepad)
		{
			RequestShowDisconnectScreen();
		}
	}
	else if (NewState == EInputDeviceConnectionState::Connected)
	{
		if (bHasConnectedGamepad)
		{
			if (DeviceId.IsValid())
			{
				ActiveGamepadDeviceId = DeviceId;
			}
			HideDisconnectScreen();
		}
	}
}

void UMordecaiControllerDisconnectSubsystem::HandleInputTypeChangedForTest(
	ECommonInputType NewInputType,
	FInputDeviceId ActiveGamepadId)
{
	ProcessInputMethodChanged(NewInputType, ActiveGamepadId);
}

void UMordecaiControllerDisconnectSubsystem::HandleDeviceConnectionChangedForTest(
	EInputDeviceConnectionState NewState,
	FInputDeviceId DeviceId,
	bool bIsGamepad)
{
	if (!bIsGamepad)
	{
		return;
	}
	const bool bHasConnectedGamepad = (NewState == EInputDeviceConnectionState::Connected);
	ProcessGamepadPresenceChanged(NewState, DeviceId, bHasConnectedGamepad);
}

void UMordecaiControllerDisconnectSubsystem::RequestShowDisconnectScreen()
{
	bDisconnectPending = true;
	if (!TryPushDisconnectScreen())
	{
		EnsureRetryTicker();
	}
}

bool UMordecaiControllerDisconnectSubsystem::TryPushDisconnectScreen()
{
	if (ActiveScreen.IsValid())
	{
		bScreenRequested = true;
		StopRetryTicker();
		return true;
	}

	UPrimaryGameLayout* Layout = ResolveLayout();
	if (!Layout)
	{
		return false;
	}

	UMordecaiControllerDisconnectedScreen* Pushed = Layout->PushWidgetToLayerStack<UMordecaiControllerDisconnectedScreen>(
		TAG_Mordecai_Disconnect_Layer_Modal,
		UMordecaiControllerDisconnectedScreen::StaticClass());
	if (!Pushed)
	{
		return false;
	}

	ActiveScreen = Pushed;
	bScreenRequested = true;
	StopRetryTicker();
	return true;
}

void UMordecaiControllerDisconnectSubsystem::EnsureRetryTicker()
{
	if (RetryTickerHandle.IsValid())
	{
		return;
	}
	TWeakObjectPtr<UMordecaiControllerDisconnectSubsystem> WeakThis(this);
	RetryTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateLambda([WeakThis](float) -> bool
		{
			UMordecaiControllerDisconnectSubsystem* Self = WeakThis.Get();
			if (!Self || !Self->bDisconnectPending)
			{
				if (Self)
				{
					Self->RetryTickerHandle.Reset();
				}
				return false;
			}
			if (Self->TryPushDisconnectScreen())
			{
				return false;
			}
			return true;
		}));
}

void UMordecaiControllerDisconnectSubsystem::StopRetryTicker()
{
	if (RetryTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(RetryTickerHandle);
		RetryTickerHandle.Reset();
	}
}

void UMordecaiControllerDisconnectSubsystem::HideDisconnectScreen()
{
	bDisconnectPending = false;
	bScreenRequested = false;
	StopRetryTicker();

	if (UMordecaiControllerDisconnectedScreen* Screen = ActiveScreen.Get())
	{
		ActiveScreen.Reset();
		if (UPrimaryGameLayout* Layout = ResolveLayout())
		{
			Layout->FindAndRemoveWidgetFromLayer(Screen);
		}
		else
		{
			Screen->DeactivateWidget();
		}
	}
}

UPrimaryGameLayout* UMordecaiControllerDisconnectSubsystem::ResolveLayout() const
{
	if (UPrimaryGameLayout* Override = LayoutOverride.Get())
	{
		return Override;
	}
	if (UCommonLocalPlayer* CommonLP = Cast<UCommonLocalPlayer>(GetLocalPlayer()))
	{
		return UPrimaryGameLayout::GetPrimaryGameLayout(CommonLP);
	}
	return nullptr;
}

#undef LOCTEXT_NAMESPACE
