// Project Mordecai — Tin Tally Device-Aware Keycap Widget (US-104)

#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiKeycapWidget)

void UMordecaiKeycapWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
}

void UMordecaiKeycapWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

void UMordecaiKeycapWidget::NativeDestruct()
{
	Super::NativeDestruct();
}

void UMordecaiKeycapWidget::SetKeyBindings(FKey InKeyboardMouseKey, FKey InGamepadKey)
{
	KeyboardMouseKey = InKeyboardMouseKey;
	GamepadKey = InGamepadKey;
}

void UMordecaiKeycapWidget::SetAction(EMordecaiKeycapAction InAction)
{
	(void)InAction;
}

void UMordecaiKeycapWidget::SetVisualState(EMordecaiKeycapState InState)
{
	RequestedState = InState;
}

void UMordecaiKeycapWidget::SetPreviewDeviceFamily(EMordecaiKeycapDeviceFamily InFamily)
{
	PreviewDeviceFamilyOverride = InFamily;
}

void UMordecaiKeycapWidget::ClearPreviewDeviceFamily()
{
	PreviewDeviceFamilyOverride.Reset();
}

EMordecaiKeycapDeviceFamily UMordecaiKeycapWidget::GetActiveDeviceFamily() const
{
	return ActiveDeviceFamily;
}

FKey UMordecaiKeycapWidget::GetActiveKey() const
{
	return ActiveKey;
}

EMordecaiKeycapShape UMordecaiKeycapWidget::GetActiveShape() const
{
	return ActiveShape;
}

EMordecaiKeycapState UMordecaiKeycapWidget::GetEffectiveState() const
{
	return EffectiveState;
}

bool UMordecaiKeycapWidget::IsBoundForActiveDevice() const
{
	return false;
}

FText UMordecaiKeycapWidget::GetDisplayText() const
{
	return CachedDisplayText;
}

FString UMordecaiKeycapWidget::GetGlyphAssetPath() const
{
	return CachedGlyphAssetPath;
}

bool UMordecaiKeycapWidget::HasStockGlyphBrush() const
{
	return bHasStockGlyphBrush;
}

bool UMordecaiKeycapWidget::IsSubscribedToCommonInput() const
{
	return bSubscribedToCommonInput;
}

EMordecaiKeycapDeviceFamily UMordecaiKeycapWidget::ResolveDeviceFamily(
	ECommonInputType InputType,
	FName GamepadName)
{
	(void)InputType;
	(void)GamepadName;
	return EMordecaiKeycapDeviceFamily::KeyboardMouse;
}

FName UMordecaiKeycapWidget::GetCanonicalGamepadName(EMordecaiKeycapDeviceFamily Family)
{
	(void)Family;
	return NAME_None;
}

void UMordecaiKeycapWidget::GetHeroActionKeys(
	EMordecaiKeycapAction Action,
	FKey& OutKeyboardMouseKey,
	FKey& OutGamepadKey)
{
	(void)Action;
	OutKeyboardMouseKey = FKey();
	OutGamepadKey = FKey();
}

EMordecaiKeycapShape UMordecaiKeycapWidget::ResolveShapeForKey(
	const FKey& Key,
	EMordecaiKeycapDeviceFamily Family)
{
	(void)Key;
	(void)Family;
	return EMordecaiKeycapShape::Square;
}

FText UMordecaiKeycapWidget::ResolveDisplayTextForKey(
	const FKey& Key,
	EMordecaiKeycapDeviceFamily Family)
{
	(void)Key;
	(void)Family;
	return FText::GetEmpty();
}

bool UMordecaiKeycapWidget::TryResolveStockInputBrush(
	const FKey& Key,
	EMordecaiKeycapDeviceFamily Family,
	FSlateBrush& OutBrush,
	FString& OutAssetPath)
{
	(void)Key;
	(void)Family;
	OutBrush = FSlateBrush();
	OutAssetPath.Reset();
	return false;
}

FString UMordecaiKeycapWidget::DeviceFamilyToString(EMordecaiKeycapDeviceFamily Family)
{
	(void)Family;
	return TEXT("kbm");
}

FString UMordecaiKeycapWidget::KeycapStateToString(EMordecaiKeycapState State)
{
	(void)State;
	return TEXT("unbound");
}

FString UMordecaiKeycapWidget::KeycapShapeToString(EMordecaiKeycapShape Shape)
{
	(void)Shape;
	return TEXT("square");
}
