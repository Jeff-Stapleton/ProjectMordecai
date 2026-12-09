// Project Mordecai — Tin Tally Controller Disconnected Screen & Monitor (US-109)

#pragma once

#include "CoreMinimal.h"
#include "CommonInputTypeEnum.h"
#include "Containers/Ticker.h"
#include "GameFramework/InputSettings.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "UI/Foundation/LyraControllerDisconnectedScreen.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiControllerDisconnectedScreen.generated.h"

class UBorder;
class UImage;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class UPrimaryGameLayout;
class UTextBlock;

/**
 * UMordecaiControllerDisconnectedScreen
 *
 * Tin Tally controller-disconnected modal (US-109, AC-109.2).
 * Subclasses ULyraControllerDisconnectedScreen, preserves HBox_SwitchUser and
 * Button_ChangeUser, has NO "Continue" button (PM call 2026-12-08), and
 * dismisses when the active gamepad reconnects or keyboard/mouse input arrives.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiControllerDisconnectedScreen : public ULyraControllerDisconnectedScreen
{
	GENERATED_BODY()

public:
	UMordecaiControllerDisconnectedScreen(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Dialog")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	FText GetTitleText() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	FText GetBodyText() const;

	UHorizontalBox* GetSwitchUserBox() const { return HBox_SwitchUser; }
	UCommonButtonBase* GetChangeUserButton() const { return Button_ChangeUser; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> VeilBorder;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> PlateOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> StampBorder;

	UPROPERTY(Transient)
	TObjectPtr<UImage> StampGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyText;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};

/**
 * UMordecaiControllerDisconnectSubsystem
 *
 * Monitors active gamepad disconnection on PC and consoles (PM call 2026-12-08):
 * shows UMordecaiControllerDisconnectedScreen on UI.Layer.Modal when the active
 * gamepad disconnects, and dismisses it when that gamepad reconnects or the player
 * switches to keyboard/mouse.
 */
UCLASS()
class LYRAGAME_API UMordecaiControllerDisconnectSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Dialog")
	bool IsDisconnectScreenShown() const { return bScreenRequested && ActiveScreen.IsValid(); }

	UMordecaiControllerDisconnectedScreen* GetActiveScreen() const { return ActiveScreen.Get(); }

	void SetLayoutOverrideForTest(UPrimaryGameLayout* InLayout);
	void SetHardwareIdentifierResolverForTest(TFunction<FHardwareDeviceIdentifier(FInputDeviceId)> InResolver);

private:
	void HandleInputMethodChanged(ECommonInputType NewInputType);
	void HandleInputDeviceConnectionChanged(EInputDeviceConnectionState NewState, FPlatformUserId PlatformUserId, FInputDeviceId DeviceId);
	bool HasConnectedGamepadForUser(FPlatformUserId PlatformUserId) const;
	FHardwareDeviceIdentifier ResolveHardwareIdentifier(FInputDeviceId DeviceId) const;
	void RequestShowDisconnectScreen();
	bool TryPushDisconnectScreen();
	void EnsureRetryTicker();
	void StopRetryTicker();
	void HideDisconnectScreen();
	UPrimaryGameLayout* ResolveLayout() const;

	ECommonInputType LastInputType = ECommonInputType::MouseAndKeyboard;
	bool bDisconnectPending = false;
	bool bScreenRequested = false;

	UPROPERTY(Transient)
	TWeakObjectPtr<UMordecaiControllerDisconnectedScreen> ActiveScreen;

	TWeakObjectPtr<UPrimaryGameLayout> LayoutOverride;
	TFunction<FHardwareDeviceIdentifier(FInputDeviceId)> HardwareIdentifierResolverForTest;
	FDelegateHandle ConnectionChangedHandle;
	FDelegateHandle InputMethodChangedHandle;
	FTSTicker::FDelegateHandle RetryTickerHandle;
};
