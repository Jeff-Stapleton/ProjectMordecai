// Project Mordecai — Tin Tally Bound Action Bar (US-118 / P6)

#pragma once

#include "CoreMinimal.h"
#include "Input/CommonBoundActionBar.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiBoundActionBar.generated.h"

class UDataTable;
class UMordecaiBoundActionButton;
class UMordecaiKeycapWidget;

struct FMordecaiBoundActionHintSpec
{
	FName ActionName = NAME_None;
	FText DisplayLabel;
	FKey KbmPrimary;
	FKey PadPrimary;
	FKey KbmSecondary;
	FKey PadSecondary;
};

/**
 * UMordecaiBoundActionBar
 *
 * Concrete UCommonBoundActionBar subclass for Tin Tally front-end screens (P6 / AC-118.7).
 * Uses UMordecaiBoundActionButton as its entry class so every active CommonUI UI action
 * renders with Tin Tally device-aware keycaps and typography. Falls back to the screen's
 * declared hint specs ONLY when no UCommonUIActionRouterBase exists (headless NullRHI tests
 * or standalone Tin Tally gallery captures); live sessions with a router always render
 * strictly from router-bound actions.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiBoundActionBar : public UCommonBoundActionBar
{
	GENERATED_BODY()

public:
	UMordecaiBoundActionBar(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Shared CommonInput action DataTable for Mordecai front-end actions (loads cooked asset with in-memory fallback). */
	static UDataTable* GetFrontEndActionsDataTable();

	/** Declare fallback hint specs used ONLY when no UCommonUIActionRouterBase is present. */
	void SetFallbackHints(const TArray<FMordecaiBoundActionHintSpec>& InHints);

	/** Populate fallback UMordecaiBoundActionButton entries ONLY when no ActionRouter exists. */
	void EnsureFallbackEntriesPopulated();

	/** Gallery-only helper: populate preview buttons directly for standalone fixture captures. */
	void PopulatePreviewEntries(const TArray<FMordecaiBoundActionHintSpec>& InHints);

	/** True when an active UCommonUIActionRouterBase is available for this widget's player/game instance. */
	bool HasActiveActionRouter() const;

	/** True when this action bar is currently displaying fallback entries instead of router-bound entries. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsUsingFallbackEntries() const { return bUsingFallbackEntries; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	TArray<UMordecaiBoundActionButton*> GetActionButtons() const;

	UMordecaiKeycapWidget* FindHintKeycap(FName ActionName, bool bSecondary = false) const;

protected:
	virtual void NativeOnActionButtonCreated(
		ICommonBoundActionButtonInterface* ActionButton,
		const FUIActionBindingHandle& RepresentedAction) override;

	virtual void ActionBarUpdateBeginImpl() override;
	virtual void ActionBarUpdateEndImpl() override;

private:
	void PopulateFallbackEntries();

	TArray<FMordecaiBoundActionHintSpec> FallbackHints;
	bool bUsingFallbackEntries = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();

	/** Keeps the loaded DT_MordecaiFrontEndActions asset rooted against GC while bindings reference it. */
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> RetainedActionsTable;
};
