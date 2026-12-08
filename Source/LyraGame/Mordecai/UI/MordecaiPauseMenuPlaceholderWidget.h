// Project Mordecai — Pause Menu Placeholder Widget (US-069, US-108 .tt-empty style)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiPauseMenuPlaceholderWidget.generated.h"

class UBorder;
class UTextBlock;
class UMordecaiUIThemeSubsystem;

/**
 * UMordecaiPauseMenuPlaceholderWidget
 *
 * Placeholder displayed in pause menu tabs that haven't been populated with
 * real content yet (Settings pending US-113). Renders exact "Coming Soon"
 * centered inside the single Tin Tally enamel-tag empty state (.tt-empty).
 */
UCLASS()
class LYRAGAME_API UMordecaiPauseMenuPlaceholderWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMordecaiPauseMenuPlaceholderWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildDefaultContent();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> EmptyStateTag;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlaceholderText;

	FDelegateHandle ThemeChangedHandle;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
};
