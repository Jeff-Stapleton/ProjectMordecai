// Project Mordecai — Tin Tally World Pickup Label Widget (US-110)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/Weapons/MordecaiWeaponTypes.h"

#include "MordecaiPickupLabelWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UMordecaiKeycapWidget;
class UMordecaiTallyWidget;
class UMordecaiUIThemeSubsystem;

/** Distance / focus presentation state for a world pickup enamel tag (PickupLabel card). */
UENUM(BlueprintType)
enum class EMordecaiPickupLabelState : uint8
{
	Far,
	Near,
	Focused
};

/**
 * UMordecaiPickupLabelWidget
 *
 * Screen-space Tin Tally enamel tag hosted by AMordecaiItemPickup::NameTag (UWidgetComponent).
 * Replaces the legacy UTextRenderComponent NameLabel completely (AC-110.5).
 *
 * BindWidgetOptional contract:
 *   RarityBand, RaritySocket, UnknownMark, NameText, InteractKey, FocusRing.
 *
 * States:
 *   - Far     (> PickupLabelFarThresholdCm): compact 30h tag with rarity band + rarity socket only.
 *   - Near    (<= PickupLabelFarThresholdCm, unfocused): 36h enamel tag with rarity band, socket,
 *             unknown mark (when unidentified), and identification-aware display name.
 *   - Focused (active focus from UMordecaiPickupInteractionComponent): 44h tag with focus ring
 *             and live device-aware InteractKey keycap.
 *
 * See: US-110, AC-110.5, AC-110.6
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiPickupLabelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Configure displayed item metadata (always identification-aware; never leaks hidden name). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI|PickupLabel")
	void ConfigureItem(
		const FText& InDisplayName,
		EMordecaiItemRarity InRarity,
		bool bInUnidentified);

	/** Transition between Far, Near, and Focused presentation states. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|UI|PickupLabel")
	void SetLabelState(EMordecaiPickupLabelState NewState);

	UFUNCTION(BlueprintPure, Category = "Mordecai|UI|PickupLabel")
	EMordecaiPickupLabelState GetLabelState() const { return CurrentState; }

	/** Canonical lowercase state name for agent bridge telemetry ("far"|"near"|"focused"). */
	static FString GetStateName(EMordecaiPickupLabelState State);

	/** Rarity tally mark count (Common=1 .. Legendary=5). */
	static int32 GetTallyCountForRarity(EMordecaiItemRarity Rarity);

	/** Resolve rarity band color from active Tin Tally theme tokens. */
	static FLinearColor GetRarityBandColor(
		EMordecaiItemRarity Rarity,
		const FMordecaiUIThemeColors& Colors);

	/** Current identification-aware display name shown on this tag. */
	UFUNCTION(BlueprintPure, Category = "Mordecai|UI|PickupLabel")
	FText GetDisplayNameText() const;

	bool IsItemUnidentified() const { return bUnidentified; }
	EMordecaiItemRarity GetItemRarity() const { return CurrentRarity; }

	// --- Direct accessors for tests & numerical verification ---
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	UBorder* GetRarityBand() const { return RarityBand; }
	UMordecaiTallyWidget* GetRaritySocket() const { return RaritySocket; }
	UImage* GetUnknownMark() const { return UnknownMark; }
	UTextBlock* GetNameText() const { return NameText; }
	UMordecaiKeycapWidget* GetInteractKey() const { return InteractKey; }
	UBorder* GetFocusRing() const { return FocusRing; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> RarityBand;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiTallyWidget> RaritySocket;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> UnknownMark;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMordecaiKeycapWidget> InteractKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> FocusRing;

private:
	void BuildDefaultContent();
	void RefreshPresentation();

	UPROPERTY()
	TObjectPtr<UVerticalBox> OuterColumn;

	UPROPERTY()
	TObjectPtr<UBorder> FocusOuterInk;

	UPROPERTY()
	TObjectPtr<UBorder> ShadowBorder;

	UPROPERTY()
	TObjectPtr<UBorder> TagBody;

	UPROPERTY()
	TObjectPtr<USizeBox> TagHeightBox;

	UPROPERTY()
	TObjectPtr<USizeBox> BandSizeBox;

	UPROPERTY()
	TObjectPtr<UBorder> BandSeam;

	UPROPERTY()
	TObjectPtr<USizeBox> GrommetOuterSize;

	UPROPERTY()
	TObjectPtr<UBorder> GrommetOuter;

	UPROPERTY()
	TObjectPtr<UBorder> GrommetRing;

	UPROPERTY()
	TObjectPtr<UBorder> GrommetInner;

	UPROPERTY()
	TObjectPtr<UHorizontalBox> ContentRow;

	UPROPERTY()
	TObjectPtr<USizeBox> InteractKeyBox;

	UPROPERTY()
	TObjectPtr<USizeBox> RarityChipSizeBox;

	UPROPERTY()
	TObjectPtr<UBorder> RarityChipBorder;

	UPROPERTY()
	TObjectPtr<USizeBox> CordSizeBox;

	UPROPERTY()
	TObjectPtr<UBorder> CordLine;

	FText CachedDisplayName;
	EMordecaiItemRarity CurrentRarity = EMordecaiItemRarity::Common;
	bool bUnidentified = false;
	EMordecaiPickupLabelState CurrentState = EMordecaiPickupLabelState::Near;

	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
