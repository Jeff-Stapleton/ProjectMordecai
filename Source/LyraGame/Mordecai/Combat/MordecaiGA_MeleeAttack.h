// Project Mordecai — Melee Attack Gameplay Ability (US-004)

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/LyraGameplayAbility.h"
#include "MordecaiCombatTypes.h"
#include "Mordecai/Weapons/MordecaiWeaponTypes.h"

#include "MordecaiGA_MeleeAttack.generated.h"

class UMordecaiAttackProfileDataAsset;
class UMordecaiEquipmentComponent;
class UMordecaiWeaponDataAsset;
class UAbilitySystemComponent;
struct FMordecaiHitResult;

/**
 * UMordecaiGA_MeleeAttack
 *
 * GAS gameplay ability for melee attacks. Reads attack parameters from a
 * UMordecaiAttackProfileDataAsset, executes Windup->Active->Recovery phases,
 * performs hit detection during Active, and applies damage via GameplayEffects.
 * Supports light attack combo chains.
 *
 * See: US-004, attack_taxonomy_v1.md, combat_system_v1.md
 */
UCLASS()
class LYRAGAME_API UMordecaiGA_MeleeAttack : public ULyraGameplayAbility
{
	GENERATED_BODY()

public:
	UMordecaiGA_MeleeAttack(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	// --- Configuration (AC-004.2) ---

	/**
	 * Attack profiles for each combo step. Index 0 = step 1. Must have at least one entry.
	 * An instance with none takes its granting controller's MeleeAttackProfiles (TakeAttackProfilesFromSpec).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Attack")
	TArray<TObjectPtr<UMordecaiAttackProfileDataAsset>> AttackProfiles;

	/** Combo window timeout in milliseconds (AC-004.10). Default 800ms per design. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Combo")
	float ComboWindowTimeoutMs = 800.f;

	/**
	 * Which of the equipped weapon's attacks this ability performs (US-083): Light = the weapon's light combo,
	 * Heavy = its heavy attack (UMordecaiGA_HeavyAttack).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Attack")
	EMordecaiInputSlot AttackSlot = EMordecaiInputSlot::Light;

	// --- Public Getters (testable API) ---

	/** Get the attack profile for the current combo step. Returns nullptr if invalid. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Attack")
	const UMordecaiAttackProfileDataAsset* GetActiveProfile() const;

	/** Get current combo index (0-based). */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Attack")
	int32 GetCurrentComboIndex() const { return CurrentComboIndex; }

	/** Get current attack phase. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Attack")
	EMordecaiAttackPhase GetCurrentPhase() const { return CurrentPhase; }

	/** Get phase duration in seconds from the active profile (AC-004.3). */
	float GetPhaseDurationSeconds(EMordecaiAttackPhase Phase) const;

	/** Compute health damage from active profile. Returns negative value (AC-004.5). */
	float ComputeHealthDamage() const;

	/** Compute posture damage from active profile. Returns negative value (AC-004.5). */
	float ComputePostureDamage() const;

	/** Consume Riposte after any landed player melee hit. */
	bool ConsumeRiposte(UAbilitySystemComponent* SourceASC) const;

	/** Get stamina cost from active profile (AC-004.7). */
	float GetStaminaCost() const;

	/** Check if character should be rooted during the given phase (AC-004.8). */
	bool ShouldBeRootedDuringPhase(EMordecaiAttackPhase Phase) const;

	/** Check if ability can be cancelled into dodge in current state (AC-004.12). */
	bool CanCancelIntoDodge() const;

	/** Check if ability can be cancelled into block in current state (AC-004.13). */
	bool CanCancelIntoBlock() const;

	/** Find the active instanced melee ability on an ASC, if any. */
	static UMordecaiGA_MeleeAttack* FindActiveMelee(UAbilitySystemComponent* ASC);

	/** End this attack only when its pinned Recovery profile permits the requested defense. */
	bool TryCancelIntoDodge();
	bool TryCancelIntoBlock();

	/** Advance combo to next step. Returns true if advanced (AC-004.9). */
	bool AdvanceCombo();

	/** Reset combo to step 0 (AC-004.10). */
	void ResetCombo();

	/** Map damage type enum to gameplay tag (AC-004.6). */
	static FGameplayTag GetDamageTagForType(EMordecaiDamageType DamageType);

	/** US-056: Apply status effects from on-hit entries. Static utility usable by melee + projectile + tests. */
	static void ApplyStatusEffectsFromEntries(
		const TArray<FMordecaiStatusOnHitEntry>& Entries,
		UAbilitySystemComponent* SourceASC,
		UAbilitySystemComponent* TargetASC,
		UObject* SourceObject);

	/** Transition to a new phase. Public for testing; called internally by timer callbacks. */
	void TransitionToPhase(EMordecaiAttackPhase NewPhase);

	/** Notify that Light input was received during combo window (AC-004.9). */
	void NotifyComboInput();

	/** Whether a combo continuation input is currently queued. */
	bool IsComboInputQueued() const { return bComboInputReceived; }

	/** Notify that a non-Light input was received, resets combo (AC-004.10). */
	void NotifyDifferentInput();

	/** Check if ActivationOwnedTags contains the given tag (AC-004.14 testability). */
	bool HasActivationOwnedTag(const FGameplayTag& Tag) const;

	/** Check if ActivationBlockedTags contains the given tag (AC-004.14 testability). */
	bool HasActivationBlockedTag(const FGameplayTag& Tag) const;

	// --- Grant ---

	/**
	 * Use the MeleeAttackProfiles of the player controller that granted this spec (its SourceObject) when this
	 * ability has no AttackProfiles of its own. Instances only: the CDO is never written, because native CDOs sit
	 * in the packaged build's disregard-for-GC pool and must not point at loaded assets.
	 */
	void TakeAttackProfilesFromSpec(const FGameplayAbilitySpec& Spec);

	// --- US-024: Equipment Integration ---

	/**
	 * Get the resolved attack profiles for the current weapon. First checks the
	 * EquipmentComponent on the owning actor (its light combo, or its heavy attack for
	 * AttackSlot Heavy); falls back to the hardcoded AttackProfiles array if that gives none.
	 */
	TArray<const UMordecaiAttackProfileDataAsset*> GetResolvedAttackProfiles() const;

	/** True when the attack has a profile to perform; without one, activation ends at once and nothing is hit. */
	bool HasAnyAttackProfile() const { return GetResolvedAttackProfiles().Num() > 0; }

	/**
	 * How far from the attacker's centre the active profile's hit shape reaches a target's centre (cm), the
	 * distance UMordecaiHitDetectionSubsystem tests: arc radius, circle offset + radius, capsule/box length.
	 * 0 when there is no profile.
	 */
	float GetAttackReach() const;

	/** Override for equipment component (testing). */
	void SetEquipmentComponentOverride(UMordecaiEquipmentComponent* InComp);

	/** Get the weapon base damage bonus from the equipped weapon (0 if none). */
	float GetWeaponBaseDamage() const;

	/** Get the weapon attack speed multiplier (1.0 if no weapon). */
	float GetWeaponAttackSpeedMultiplier() const;

	/** Get the weapon posture damage bonus (0 if no weapon). */
	float GetWeaponPostureDamageBonus() const;

protected:
	friend class FMordecai_Recovery_CombatLightComboChainsHitTwo;

	//~ UGameplayAbility interface
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	//~ End UGameplayAbility interface

	// --- Phase Callbacks ---
	void OnWindupComplete();
	void OnActiveComplete();
	void OnRecoveryComplete();
	void OnComboWindowTimeout();
	void SetComboWindowOpen(bool bOpen);
	bool IsComboContinuationBlocked() const;
	bool SnapshotCurrentStep();
	void BindWeaponChange();
	void UnbindWeaponChange();

	UFUNCTION()
	void HandleWeaponChanged(
		EMordecaiEquipSlot ChangedSlot,
		const UMordecaiWeaponDataAsset* NewWeapon);

	// --- Hit Detection & Damage ---
	void PerformHitDetectionAndApplyDamage();
	bool ApplyDamageToTarget(
		AActor* TargetActor,
		const FVector& HitLocation,
		bool bRiposteAvailableForSwing);
	float ResolvePostureRuntimeDamageForSwing(
		UAbilitySystemComponent* TargetASC,
		bool bRiposteAvailableForSwing) const;
	void ApplyEnchantWeaponBonusDamage(UAbilitySystemComponent* TargetASC);
	void ApplyStaminaCost();
	void ApplyOnUsePayloads();
	void ApplyOnHitPayloads(UAbilitySystemComponent* TargetASC);

	// --- Rooting ---
	void UpdateRooting();

	// --- State ---
	int32 CurrentComboIndex = 0;
	EMordecaiAttackPhase CurrentPhase = EMordecaiAttackPhase::None;
	bool bComboInputReceived = false;
	bool bIsRooted = false;
	float ActivationStaminaTierMultiplier = 1.f;
	bool bWeaponChangedDuringAttack = false;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiAttackProfileDataAsset> PinnedAttackProfile;
	float PinnedWeaponBaseDamage = 0.f;
	float PinnedWeaponAttackSpeedMultiplier = 1.f;
	float PinnedWeaponPostureDamageBonus = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiEquipmentComponent> BoundEquipmentComponent;

	FTimerHandle PhaseTimerHandle;
	FTimerHandle ComboWindowTimerHandle;

	/** US-024: Override for equipment component (testing). */
	UPROPERTY()
	TObjectPtr<UMordecaiEquipmentComponent> EquipmentComponentOverride;

	/** US-024: Find the equipment component on the owning actor (or use override). */
	UMordecaiEquipmentComponent* FindEquipmentComponent() const;
};
