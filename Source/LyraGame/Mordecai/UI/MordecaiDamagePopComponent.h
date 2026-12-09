// Project Mordecai — Floating Damage Number Component (US-065, US-110)

#pragma once

#include "CoreMinimal.h"
#include "Feedback/NumberPops/LyraNumberPopComponent.h"
#include "GameplayTagContainer.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"

#include "MordecaiDamagePopComponent.generated.h"

/**
 * Tracks a single active damage pop for pool management, HUD rendering, and testing.
 */
USTRUCT(BlueprintType)
struct FMordecaiDamagePopEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY()
	int32 DamageAmount = 0;

	UPROPERTY()
	FGameplayTag DamageTypeTag;

	UPROPERTY()
	FLinearColor Color = FLinearColor::White;

	UPROPERTY()
	bool bIsCritical = false;

	UPROPERTY()
	bool bIsHealing = false;

	UPROPERTY()
	bool bBlocked = false;

	/** -1 resisted, 0 neutral, +1 weakness. */
	UPROPERTY()
	int32 ResistanceSign = 0;

	UPROPERTY()
	bool bImmune = false;

	UPROPERTY()
	float Scale = 1.f;

	UPROPERTY()
	float SpawnWorldTime = 0.f;

	/** Outward horizontal fan sign (-1 left, +1 right), alternating per target. */
	UPROPERTY()
	float DriftDirection = 1.f;

	UPROPERTY()
	TWeakObjectPtr<AActor> TargetActor;

	/** Monotonic identifier for deterministic pool slot binding. */
	uint64 SequenceId = 0;
};

/**
 * UMordecaiDamagePopComponent
 *
 * Manages floating damage/healing numbers rendered by UMordecaiCombatHUDWidget's
 * preallocated 20-widget UMordecaiDamagePopWidget pool. Uses Tin Tally theme tokens
 * by default while preserving designer DamageTypeColors overrides.
 *
 * See: US-065, US-110, damage_types_v1.md, game_design_v2.md Section 9
 */
UCLASS(meta=(BlueprintSpawnableComponent))
class LYRAGAME_API UMordecaiDamagePopComponent : public ULyraNumberPopComponent
{
	GENERATED_BODY()

public:
	UMordecaiDamagePopComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~ ULyraNumberPopComponent interface
	virtual void AddNumberPop(const FLyraNumberPopRequest& NewRequest) override;
	//~ End ULyraNumberPopComponent interface

	// --- Mordecai Damage Pop API ---

	/** Request a damage number pop. Called from the damage pipeline. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|DamagePop")
	void RequestDamagePop(int32 DamageAmount, const FGameplayTag& DamageTypeTag,
		const FVector& WorldLocation, bool bIsCritical);

	/** Extended damage pop API with block, resistance, immunity, and target tracking (US-110). */
	void RequestDamagePopEx(
		int32 DamageAmount,
		const FGameplayTag& DamageTypeTag,
		const FVector& WorldLocation,
		bool bIsCritical,
		bool bBlocked = false,
		int32 ResistanceSign = 0,
		bool bImmune = false,
		AActor* TargetActor = nullptr);

	/** Request a healing number pop. Displayed in HealingColor with "+" prefix. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|DamagePop")
	void RequestHealingPop(int32 HealAmount, const FVector& WorldLocation);

	/** Extended healing pop API with target actor tracking (US-110). */
	void RequestHealingPopEx(int32 HealAmount, const FVector& WorldLocation, AActor* TargetActor = nullptr);

	/** Resolve color for a given damage type tag (checks overrides first, then active theme). */
	UFUNCTION(BlueprintPure, Category = "Mordecai|DamagePop")
	FLinearColor GetColorForDamageType(const FGameplayTag& DamageTypeTag) const;

	/** Resolve damage type color directly from a Tin Tally theme palette. */
	static FLinearColor GetThemeColorForDamageType(
		const FGameplayTag& DamageTypeTag,
		const FMordecaiUIThemeColors& Colors);

	/** Apply random scatter offset within PopScatterRadius. */
	FVector ApplyScatterOffset(const FVector& BaseLocation) const;

	// --- Static utility for damage pipeline integration ---

	static void BroadcastDamagePop(const UWorld* World, int32 DamageAmount,
		const FGameplayTag& DamageTypeTag, const FVector& WorldLocation, bool bIsCritical);

	static void BroadcastDamagePopEx(
		const UWorld* World,
		int32 DamageAmount,
		const FGameplayTag& DamageTypeTag,
		const FVector& WorldLocation,
		bool bIsCritical,
		bool bBlocked = false,
		int32 ResistanceSign = 0,
		bool bImmune = false,
		AActor* TargetActor = nullptr);

	static void BroadcastHealingPop(const UWorld* World, int32 HealAmount,
		const FVector& WorldLocation);

	static void BroadcastHealingPopEx(
		const UWorld* World,
		int32 HealAmount,
		const FVector& WorldLocation,
		AActor* TargetActor = nullptr);

	// --- Testability & Pool Sync ---

	const TArray<FMordecaiDamagePopEntry>& GetActivePops() const { return ActivePops; }
	int32 GetActivePopCount() const { return ActivePops.Num(); }
	int32 GetTrackedTargetCount() const { return TargetAlternatingSide.Num(); }

	// --- Configuration (AC-065.2, AC-065.5-10, AC-110.3-4) ---

	/** How long each pop remains visible before fading out (AC-065.2, DamageNumber card: 1.5s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	float PopLifespanSec = 1.5f;

	/** Vertical rise speed in cm/s (AC-065.2, DamageNumber card: 100 cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	float PopRiseSpeed = 100.f;

	/** Outward horizontal drift speed in cm/s on alternating sides (US-110, DamageNumber card: 60 cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	float PopDriftSpeed = 60.f;

	/** Base scale of pops (AC-065.2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	float PopScale = 1.0f;

	/** Scale multiplier for critical hits (AC-065.7). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	float CriticalHitScale = 1.5f;

	/** Color for healing numbers (AC-065.8, Tin Tally Heal token). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	FLinearColor HealingColor;

	/** Random horizontal scatter radius in cm (AC-065.9). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	float PopScatterRadius = 30.f;

	/** Maximum concurrent pops across all targets before oldest is recycled (AC-065.10, AC-110.3). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	int32 MaxConcurrentPops = 20;

	/** Maximum concurrent pops for a single target actor before its oldest is recycled (US-110). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	int32 MaxPopsPerTarget = 5;

	/**
	 * Color mapping from Mordecai.Damage.* tags to display colors (AC-065.5, AC-065.6).
	 * Initialized with Tin Tally Diorama tokens; designers can override per tag.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|DamagePop")
	TMap<FGameplayTag, FLinearColor> DamageTypeColors;

protected:
	void InitDefaultColors();
	void CleanupExpiredPops(float CurrentWorldTime);
	void RecycleOldestPop();
	void EnforceTargetCap(AActor* TargetActor);
	float NextDriftDirection(AActor* TargetActor);

	FMordecaiDamagePopEntry& CreatePopEntry(
		int32 Amount,
		const FGameplayTag& DamageTypeTag,
		const FVector& WorldLocation,
		const FLinearColor& Color,
		bool bIsCritical,
		bool bIsHealing,
		bool bBlocked = false,
		int32 ResistanceSign = 0,
		bool bImmune = false,
		AActor* TargetActor = nullptr);

private:
	UPROPERTY()
	TArray<FMordecaiDamagePopEntry> ActivePops;

	TMap<TWeakObjectPtr<AActor>, bool> TargetAlternatingSide;
	bool bGlobalAlternatingSide = false;
	uint64 NextSequenceId = 1;

	static const FLinearColor DefaultDamageColor;
};
