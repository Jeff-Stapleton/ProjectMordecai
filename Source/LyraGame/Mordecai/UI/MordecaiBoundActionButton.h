// Project Mordecai — Tin Tally Bound Action Bar Button (US-118 / P6)

#pragma once

#include "CoreMinimal.h"
#include "Input/CommonBoundActionButton.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiBoundActionButton.generated.h"

class UHorizontalBox;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;
class USizeBox;

/**
 * UMordecaiBoundActionButton
 *
 * Tin Tally entry widget for UMordecaiBoundActionBar (UCommonBoundActionBar subclass).
 * Wraps device-aware UMordecaiKeycapWidget(s) (1 cap for single actions, 2 caps with 8px gap
 * for paired directional Move actions) + caption label using Tin Tally theme tokens.
 * Native class name starts with "Mordecai" so the agent bridge exposes every entry's
 * rendered labels and child keycap telemetry automatically.
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisableNativeTick))
class LYRAGAME_API UMordecaiBoundActionButton : public UCommonBoundActionButton
{
	GENERATED_BODY()

public:
	UMordecaiBoundActionButton(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool Initialize() override;
	virtual void SetRepresentedAction(FUIActionBindingHandle InBindingHandle) override;

	/** Populate directly when no UCommonUIActionRouterBase is present (headless / gallery preview). */
	void ConfigureDirectHint(
		FName InActionName,
		const FText& InDisplayLabel,
		FKey InKbmPrimary,
		FKey InPadPrimary,
		FKey InKbmSecondary = FKey(),
		FKey InPadSecondary = FKey());

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	FName GetRepresentedActionName() const { return RepresentedActionName; }
	UMordecaiKeycapWidget* GetPrimaryKeycapWidget() const { return PrimaryKeycap; }
	UMordecaiKeycapWidget* GetSecondaryKeycapWidget() const { return SecondaryKeycap; }
	UCommonTextBlock* GetActionLabelWidget() const { return Text_ActionName; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void UpdateInputActionWidget() override;

private:
	void BuildDefaultLayout();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshFromBinding(FUIActionBindingHandle InBindingHandle);

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> EntryRow;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> PrimaryKeyBox;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> PrimaryKeycap;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> SecondaryKeyBox;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> SecondaryKeycap;

	FUIActionBindingHandle CachedBindingHandle;
	FName RepresentedActionName = NAME_None;
	FText CachedLabel;
	FKey CachedKbmPrimary;
	FKey CachedPadPrimary;
	FKey CachedKbmSecondary;
	FKey CachedPadSecondary;
	bool bHasSecondaryKey = false;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
