// Project Mordecai

#pragma once

#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/LyraAttributeSet.h"

#include "MordecaiAttributeSet.generated.h"

/**
 * UMordecaiAttributeSet
 *
 *	Attribute set for Project Mordecai characters.
 *	Contains core resource attributes (Health, Stamina, SpellPoints, Posture)
 *	and primary attributes (STR, DEX, END, CON, RES, DIS, INT, WIS, CHA).
 */
UCLASS(BlueprintType)
class LYRAGAME_API UMordecaiAttributeSet : public ULyraAttributeSet
{
	GENERATED_BODY()

public:
	UMordecaiAttributeSet();

	// Core Resource Attributes
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Health);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MaxHealth);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Stamina);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MaxStamina);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, SpellPoints);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MaxSpellPoints);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Posture);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MaxPosture);

	// Primary Attributes (D&D-like, per character_attributes_v1)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Strength);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Dexterity);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Endurance);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Constitution);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Resistance);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Discipline);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Intelligence);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Wisdom);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, Charisma);

	// Derived Attributes — Primary Effects (per character_attributes_v1 primary_stats table)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, PhysicalDamageMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, AttackSpeedMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, AfflictionResistMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MagicDamageMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, CastSpeedMultiplier);

	// Status Effect Modifier Attributes (US-014)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, HealingReceivedMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MoveSpeedMultiplier);

	// Status Effect Modifier Attributes (US-015)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, DodgeRecoveryMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, BlockStaminaCostMultiplier);

	// Combat Modifier Debuff Attributes (US-016)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, OutgoingPostureDamageMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, IncomingPostureDamageMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, IncomingDamageMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, BlockStabilityMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, ArmorEfficiencyMultiplier);

	// Damage Reduction Attribute (US-020)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, DamageReduction);

	// Fire Ward Shield HP (US-021)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, FireWardShieldHP);

	// Enchant Weapon Bonus Damage (US-023)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, EnchantWeaponBonusDamage);

	// Perception & Mental Debuff Attributes (US-059)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, RangedAccuracyMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, AimAssistMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, StealthDetectionMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, StaminaTierPenaltyMultiplier);

	// Blur Evasion Attribute (US-060)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, RangedEvasionChance);

	// Drenched & Focused Attributes (US-018)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, FireDamageReceivedMultiplier);

	// Derived Attributes — Secondary Effects (per character_attributes_v1 secondary_stats table)
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, ArmorPenetrationMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, PhysicalCritChance);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, StaminaRegenMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, HealthRegenMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, AfflictionRecoveryMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, PostureRecoveryMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, SpellPointsRegenMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, ResistancePenetrationMultiplier);
	ATTRIBUTE_ACCESSORS(UMordecaiAttributeSet, MagicCritChance);

	/** Recalculate all derived stats from current primary attribute values. */
	void RecalculateDerivedStats();

	/** Apply flat incoming damage reduction (Stone Skin, Jeff decision 2026-12-04), floored at 0. */
	static float ApplyFlatDamageReduction(float RawDamage, float FlatDamageReduction);
	static float ApplyFlatDamageReduction(const UAbilitySystemComponent* TargetASC, float RawDamage);

	// Unscaled base values for resource max attributes (fixed until level progression exists)
	static constexpr float BaseMaxHealthValue = 100.0f;
	static constexpr float BaseMaxStaminaValue = 100.0f;
	static constexpr float BaseMaxPostureValue = 100.0f;
	static constexpr float BaseMaxSpellPointsValue = 10.0f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_SpellPoints(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxSpellPoints(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Posture(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxPosture(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Strength(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Dexterity(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Endurance(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Constitution(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Resistance(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Discipline(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Intelligence(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Wisdom(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Charisma(const FGameplayAttributeData& OldValue);

	// Derived attribute OnRep
	UFUNCTION()
	void OnRep_PhysicalDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_AttackSpeedMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_AfflictionResistMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MagicDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_CastSpeedMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_ArmorPenetrationMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_PhysicalCritChance(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_StaminaRegenMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_HealthRegenMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_AfflictionRecoveryMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_PostureRecoveryMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_SpellPointsRegenMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_ResistancePenetrationMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MagicCritChance(const FGameplayAttributeData& OldValue);

	// Status effect modifier OnRep (US-014)
	UFUNCTION()
	void OnRep_HealingReceivedMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MoveSpeedMultiplier(const FGameplayAttributeData& OldValue);

	// Status effect modifier OnRep (US-015)
	UFUNCTION()
	void OnRep_DodgeRecoveryMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_BlockStaminaCostMultiplier(const FGameplayAttributeData& OldValue);

	// Combat modifier debuff OnRep (US-016)
	UFUNCTION()
	void OnRep_OutgoingPostureDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_IncomingPostureDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_IncomingDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_BlockStabilityMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_ArmorEfficiencyMultiplier(const FGameplayAttributeData& OldValue);

	// Damage reduction OnRep (US-020)
	UFUNCTION()
	void OnRep_DamageReduction(const FGameplayAttributeData& OldValue);

	// Fire Ward Shield HP OnRep (US-021)
	UFUNCTION()
	void OnRep_FireWardShieldHP(const FGameplayAttributeData& OldValue);

	// Enchant Weapon Bonus Damage OnRep (US-023)
	UFUNCTION()
	void OnRep_EnchantWeaponBonusDamage(const FGameplayAttributeData& OldValue);

	// Perception & mental debuff OnRep (US-059)
	UFUNCTION()
	void OnRep_RangedAccuracyMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_AimAssistMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_StealthDetectionMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_StaminaTierPenaltyMultiplier(const FGameplayAttributeData& OldValue);

	// Blur evasion OnRep (US-060)
	UFUNCTION()
	void OnRep_RangedEvasionChance(const FGameplayAttributeData& OldValue);

	// Drenched & Focused OnRep (US-018)
	UFUNCTION()
	void OnRep_FireDamageReceivedMultiplier(const FGameplayAttributeData& OldValue);

	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

private:
	// --- Core Resources ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxHealth;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxStamina;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_SpellPoints, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData SpellPoints;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxSpellPoints, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxSpellPoints;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Posture, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Posture;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxPosture, Category = "Mordecai|Resources", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxPosture;

	// --- Primary Attributes (per character_attributes_v1) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Strength, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Strength;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Dexterity, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Dexterity;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Endurance, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Endurance;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Constitution, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Constitution;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Resistance, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Resistance;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Discipline, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Discipline;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Intelligence, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Intelligence;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Wisdom, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Wisdom;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Charisma, Category = "Mordecai|Primary", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Charisma;

	// --- Derived Attributes: Primary Effects (multipliers default 1.0) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_PhysicalDamageMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData PhysicalDamageMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AttackSpeedMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData AttackSpeedMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AfflictionResistMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData AfflictionResistMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MagicDamageMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MagicDamageMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CastSpeedMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData CastSpeedMultiplier;

	// --- Derived Attributes: Secondary Effects ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ArmorPenetrationMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData ArmorPenetrationMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_PhysicalCritChance, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData PhysicalCritChance;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_StaminaRegenMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData StaminaRegenMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_HealthRegenMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData HealthRegenMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AfflictionRecoveryMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData AfflictionRecoveryMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_PostureRecoveryMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData PostureRecoveryMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_SpellPointsRegenMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData SpellPointsRegenMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ResistancePenetrationMultiplier, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData ResistancePenetrationMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MagicCritChance, Category = "Mordecai|Derived", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MagicCritChance;

	// --- Status Effect Modifier Attributes (US-014) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_HealingReceivedMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData HealingReceivedMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MoveSpeedMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MoveSpeedMultiplier;

	// --- Status Effect Modifier Attributes (US-015) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_DodgeRecoveryMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData DodgeRecoveryMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BlockStaminaCostMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData BlockStaminaCostMultiplier;

	// --- Combat Modifier Debuff Attributes (US-016) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_OutgoingPostureDamageMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData OutgoingPostureDamageMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_IncomingPostureDamageMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData IncomingPostureDamageMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_IncomingDamageMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData IncomingDamageMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BlockStabilityMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData BlockStabilityMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ArmorEfficiencyMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData ArmorEfficiencyMultiplier;

	// --- Damage Reduction (US-020) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_DamageReduction, Category = "Mordecai|Defense", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData DamageReduction;

	// --- Fire Ward Shield HP (US-021) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_FireWardShieldHP, Category = "Mordecai|Defense", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData FireWardShieldHP;

	// --- Enchant Weapon Bonus Damage (US-023) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_EnchantWeaponBonusDamage, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData EnchantWeaponBonusDamage;

	// --- Perception & Mental Debuff Attributes (US-059) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_RangedAccuracyMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData RangedAccuracyMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AimAssistMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData AimAssistMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_StealthDetectionMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData StealthDetectionMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_StaminaTierPenaltyMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData StaminaTierPenaltyMultiplier;

	// --- Blur Evasion (US-060) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_RangedEvasionChance, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData RangedEvasionChance;

	// --- Drenched & Focused (US-018) ---
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_FireDamageReceivedMultiplier, Category = "Mordecai|StatusModifiers", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData FireDamageReceivedMultiplier;

	// Cached pre-execution Health so PostGameplayEffectExecute can broadcast the actual clamped heal amount.
	float HealthBeforeGameplayEffectExecute = 0.0f;
};
