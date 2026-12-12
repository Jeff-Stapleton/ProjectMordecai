// Project Mordecai — Tin Tally Expedition Card & Front-End Descriptor Types (US-112)

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "UObject/PrimaryAssetId.h"

#include "MordecaiExpeditionCard.generated.h"

class UBorder;
class UCommonTextBlock;
class UHorizontalBox;
class UImage;
class ULyraUserFacingExperienceDefinition;
class UMordecaiDashedLineWidget;
class UMordecaiKeycapWidget;
class UMordecaiUIThemeSubsystem;
class UOverlay;
class UTexture2D;

/**
 * Data descriptor carried by an expedition card and passed to Start hooks/delegates.
 * Never hard-codes Lyra experience IDs; tests supply test descriptors and US-118 wires live assets.
 */
USTRUCT(BlueprintType)
struct LYRAGAME_API FMordecaiExpeditionDescriptor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FString AssetPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FPrimaryAssetId MapID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FPrimaryAssetId ExperienceID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FText TileTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FText TileSubTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FText TileDescription;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	TObjectPtr<UTexture2D> TileIcon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	bool bIsDefaultExperience = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	bool bShowInFrontEnd = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	bool bIsDevOnly = false;

	/** Explicit display sort order (lower renders first; read from playlist ExtraArgs DevSortOrder/SortOrder). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	int32 SortOrder = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	TObjectPtr<const ULyraUserFacingExperienceDefinition> SourceDefinition = nullptr;
};

/**
 * Introspectable front-end action binding record for Tier 1 AC-112.3 verification.
 */
USTRUCT(BlueprintType)
struct LYRAGAME_API FMordecaiFrontEndActionBinding
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|FrontEnd")
	FName ActionId;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|FrontEnd")
	FText DisplayLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|FrontEnd")
	FString RouteTarget;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|FrontEnd")
	bool bEnabled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mordecai|FrontEnd")
	bool bFocusable = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMordecaiExpeditionCardSelected, const FMordecaiExpeditionDescriptor&);

/**
 * UMordecaiExpeditionCard
 *
 * Vertical large playlist tag (600x604) or horizontal compact dev card (560x272)
 * for UMordecaiExpeditionSelectScreen (ExpeditionSelect/README.md).
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiExpeditionCard : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UMordecaiExpeditionCard(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetExpeditionDescriptor(const FMordecaiExpeditionDescriptor& InDescriptor);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	const FMordecaiExpeditionDescriptor& GetExpeditionDescriptor() const { return Descriptor; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetCompactDevCard(bool bInCompactDevCard);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsCompactDevCard() const { return bCompactDevCard; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetVisualFocusForPreview(bool bFocused);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	bool HasVisualFocus() const { return bHasVisualFocus; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	FText GetTileTitleText() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	FText GetTileSubTitleText() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	FText GetTileDescriptionText() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|FrontEnd")
	FText GetKickerText() const;

	UCommonTextBlock* GetTileTitleWidget() const { return TileTitleText; }
	UCommonTextBlock* GetTileSubTitleWidget() const { return TileSubTitleText; }
	UCommonTextBlock* GetTileDescriptionWidget() const { return TileDescriptionText; }
	UImage* GetTileIconWidget() const { return TileIconImage; }
	UCommonTextBlock* GetKickerWidget() const { return KickerText; }
	UWidget* GetStartHintWidget() const { return StartHint; }
	UMordecaiKeycapWidget* GetStartHintKeyWidget() const { return StartHintKey; }
	UCommonTextBlock* GetStartHintLabelWidget() const { return StartHintLabel; }
	UImage* GetThreadWidget() const { return ThreadImage; }

	/** Programmatically trigger selection (fires OnExpeditionCardClicked). */
	void ActivateCard();

	FOnMordecaiExpeditionCardSelected OnExpeditionCardClicked;

	virtual bool Initialize() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnPressed() override;
	virtual void NativeOnReleased() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> TileTitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> TileSubTitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> TileDescriptionText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> TileIconImage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> KickerText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> StartHint;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ThreadImage;

private:
	void BuildDefaultLayout();
	void RebuildCardContent();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);
	void RefreshVisualState();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PrintShadowBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FocusOuterInkBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FocusRingBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardFrame;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> StubBand;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiDashedLineWidget> PerforationRule;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ThumbnailFrame;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FooterBand;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DevPillBorder;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> DevPillLabel;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiKeycapWidget> StartHintKey;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> StartHintLabel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> GrommetOuterRing;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> GrommetHole;

	FMordecaiExpeditionDescriptor Descriptor;
	bool bCompactDevCard = false;
	bool bClickWired = false;
	bool bHasVisualFocus = false;
	bool bIsHoveredVisual = false;
	bool bIsPressedVisual = false;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
	FDelegateHandle ThemeChangedHandle;
};
