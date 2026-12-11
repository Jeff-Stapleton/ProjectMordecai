// Project Mordecai — Tin Tally bundle widget (US-102)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/Weapons/MordecaiWeaponTypes.h"

#include "MordecaiTallyWidget.generated.h"

class UHorizontalBox;
class UImage;
class UMordecaiUIThemeSubsystem;

/** D1's complete allow-list for the tally motif. */
UENUM(BlueprintType)
enum class EMordecaiTallyUsage : uint8
{
	SkillRank,
	RarityBadge,
	Seal,
	LoadingThrobber
};

/**
 * Draws Count using atlas frames 0..5, one image per five-mark bundle.
 * US-103 supplies the cooked frame brushes; this native fallback preserves
 * the runtime behavior and BindWidgetOptional contract without assets.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API UMordecaiTallyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMordecaiTallyWidget(const FObjectInitializer& ObjectInitializer);

	virtual bool Initialize() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void SetCount(int32 NewCount);

	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void SetMax(int32 NewMax);

	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void SetCountAndMax(int32 NewCount, int32 NewMax);

	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void SetUsage(EMordecaiTallyUsage NewUsage);

	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void SetRarityTier(EMordecaiItemRarity NewRarity);

	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void SetSealOnEnamel(bool bNewSealOnEnamel);

	/** Apply an explicit theme snapshot (used by gallery fixtures and theme-forwarding parents). */
	UFUNCTION(BlueprintCallable, Category = "Tin Tally|Tally")
	void ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	/** Configure the cooked atlas slices used by native and non-Shipping fixtures. */
	void SetFrameBrushes(
		const TArray<FSlateBrush>& NewBundleFrames,
		const TArray<FSlateBrush>& NewGhostBundleFrames,
		const FSlateBrush& NewCapDotBrush);

	UFUNCTION(BlueprintPure, Category = "Tin Tally|Tally")
	int32 GetCount() const { return Count; }

	UFUNCTION(BlueprintPure, Category = "Tin Tally|Tally")
	int32 GetMax() const { return Max; }

	UFUNCTION(BlueprintPure, Category = "Tin Tally|Tally")
	EMordecaiTallyUsage GetUsage() const { return Usage; }

	UFUNCTION(BlueprintPure, Category = "Tin Tally|Tally")
	TArray<int32> GetRenderedBundleFrames() const;

	const TArray<FSlateBrush>& GetBundleFrames() const { return BundleFrames; }
	const TArray<FSlateBrush>& GetGhostBundleFrames() const { return GhostBundleFrames; }

	static bool IsAllowedUsage(EMordecaiTallyUsage Candidate);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally", meta = (ClampMin = "0"))
	int32 Count = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally",
		meta = (ClampMin = "0", ClampMax = "20", UIMin = "0", UIMax = "20"))
	int32 Max = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally")
	EMordecaiTallyUsage Usage = EMordecaiTallyUsage::SkillRank;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally")
	EMordecaiItemRarity Rarity = EMordecaiItemRarity::Common;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally")
	bool bSealOnEnamel = false;

	/** Exactly six brushes: empty, one, two, three, four, full bundle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally", meta = (EditFixedSize))
	TArray<FSlateBrush> BundleFrames;

	/** Exactly six dotted capacity brushes, tinted with the active theme's lip token. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally", meta = (EditFixedSize))
	TArray<FSlateBrush> GhostBundleFrames;

	/** Optional rank-one cap dot; US-103 supplies the cooked brush. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tin Tally|Tally")
	FSlateBrush CapDotBrush;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> BundleBox;

private:
	static constexpr int32 MaxSupportedCount = 20;

	void BuildDefaultLayout();
	void ClampValues();
	void Refresh();
	void ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> RenderedBundleImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> RenderedGhostImages;

	FLinearColor CurrentTint = FLinearColor::White;
	FLinearColor CurrentGhostTint = FLinearColor::White;
	EMordecaiUITheme CurrentTheme = EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors CurrentThemeColors;
	FDelegateHandle ThemeChangedHandle;
	TWeakObjectPtr<UMordecaiUIThemeSubsystem> BoundThemeSubsystem;
};
