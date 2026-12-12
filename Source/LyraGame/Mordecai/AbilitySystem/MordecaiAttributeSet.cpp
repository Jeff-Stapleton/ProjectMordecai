// Project Mordecai

#include "MordecaiAttributeSet.h"
#include "MordecaiAttributeScaling.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiAttributeSet)

UMordecaiAttributeSet::UMordecaiAttributeSet()
	: Health(100.0f)
	, MaxHealth(100.0f)
	, Stamina(100.0f)
	, MaxStamina(100.0f)
	, SpellPoints(10.0f)
	, MaxSpellPoints(10.0f)
	, Posture(100.0f)
	, MaxPosture(100.0f)
	, Strength(10.0f)
	, Dexterity(10.0f)
	, Endurance(10.0f)
	, Constitution(10.0f)
	, Resistance(10.0f)
	, Discipline(10.0f)
	, Intelligence(10.0f)
	, Wisdom(10.0f)
	, Charisma(10.0f)
	// Derived: multipliers default 1.0 (neutral), crit chances default 0.0 (AC-010.25)
	, PhysicalDamageMultiplier(1.0f)
	, AttackSpeedMultiplier(1.0f)
	, AfflictionResistMultiplier(1.0f)
	, MagicDamageMultiplier(1.0f)
	, CastSpeedMultiplier(1.0f)
	, ArmorPenetrationMultiplier(1.0f)
	, PhysicalCritChance(0.0f)
	, StaminaRegenMultiplier(1.0f)
	, HealthRegenMultiplier(1.0f)
	, AfflictionRecoveryMultiplier(1.0f)
	, PostureRecoveryMultiplier(1.0f)
	, SpellPointsRegenMultiplier(1.0f)
	, ResistancePenetrationMultiplier(1.0f)
	, MagicCritChance(0.0f)
	// Status effect modifier attributes (US-014) — neutral defaults
	, HealingReceivedMultiplier(1.0f)
	, MoveSpeedMultiplier(1.0f)
	// Status effect modifier attributes (US-015) — neutral defaults
	, DodgeRecoveryMultiplier(1.0f)
	, BlockStaminaCostMultiplier(1.0f)
	// Combat modifier debuff attributes (US-016) — neutral defaults
	, OutgoingPostureDamageMultiplier(1.0f)
	, IncomingPostureDamageMultiplier(1.0f)
	, IncomingDamageMultiplier(1.0f)
	, BlockStabilityMultiplier(1.0f)
	, ArmorEfficiencyMultiplier(1.0f)
	// Damage reduction (US-020) — 0 means no flat reduction
	, DamageReduction(0.0f)
	// Fire Ward shield HP (US-021) — 0 means no shield active
	, FireWardShieldHP(0.0f)
	// Enchant Weapon bonus damage (US-023) — 0 means no enchant active
	, EnchantWeaponBonusDamage(0.0f)
	// Perception & mental debuff attributes (US-059) — neutral defaults
	, RangedAccuracyMultiplier(1.0f)
	, AimAssistMultiplier(1.0f)
	, StealthDetectionMultiplier(1.0f)
	, StaminaTierPenaltyMultiplier(1.0f)
	// Blur evasion (US-060) — 0 means no evasion
	, RangedEvasionChance(0.0f)
	// Drenched & Focused (US-018) — 1.0 = neutral fire damage multiplier
	, FireDamageReceivedMultiplier(1.0f)
{
}

void UMordecaiAttributeSet::RecalculateDerivedStats()
{
	const float EffStr = FMordecaiAttributeScaling::CalculateEffectiveMod(GetStrength());
	const float EffDex = FMordecaiAttributeScaling::CalculateEffectiveMod(GetDexterity());
	const float EffEnd = FMordecaiAttributeScaling::CalculateEffectiveMod(GetEndurance());
	const float EffCon = FMordecaiAttributeScaling::CalculateEffectiveMod(GetConstitution());
	const float EffRes = FMordecaiAttributeScaling::CalculateEffectiveMod(GetResistance());
	const float EffDis = FMordecaiAttributeScaling::CalculateEffectiveMod(GetDiscipline());
	const float EffInt = FMordecaiAttributeScaling::CalculateEffectiveMod(GetIntelligence());
	const float EffWis = FMordecaiAttributeScaling::CalculateEffectiveMod(GetWisdom());
	const float EffCha = FMordecaiAttributeScaling::CalculateEffectiveMod(GetCharisma());

	// Primary effects (character_attributes_v1 primary_stats table)
	PhysicalDamageMultiplier.SetBaseValue(1.0f + 0.03f * EffStr);
	PhysicalDamageMultiplier.SetCurrentValue(1.0f + 0.03f * EffStr);

	AttackSpeedMultiplier.SetBaseValue(1.0f + 0.015f * EffDex);
	AttackSpeedMultiplier.SetCurrentValue(1.0f + 0.015f * EffDex);

	const float NewMaxStamina =
		BaseMaxStaminaValue * (1.0f + 0.04f * EffEnd);
	const AActor* OwningActor = Cast<AActor>(GetOuter());
	UAbilitySystemComponent* ASC = OwningActor
		? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningActor)
		: nullptr;
	if (ASC)
	{
		// Route the write through the ASC so MaxStamina delegates fire and the
		// authoritative tier tag refreshes even when only the denominator moves.
		ASC->SetNumericAttributeBase(GetMaxStaminaAttribute(), NewMaxStamina);
	}
	else
	{
		// Standalone attribute sets used by pure formula tests have no ASC.
		MaxStamina.SetBaseValue(NewMaxStamina);
		MaxStamina.SetCurrentValue(NewMaxStamina);
	}

	MaxHealth.SetBaseValue(BaseMaxHealthValue * (1.0f + 0.06f * EffCon));
	MaxHealth.SetCurrentValue(BaseMaxHealthValue * (1.0f + 0.06f * EffCon));

	AfflictionResistMultiplier.SetBaseValue(1.0f + 0.03f * EffRes);
	AfflictionResistMultiplier.SetCurrentValue(1.0f + 0.03f * EffRes);

	MaxPosture.SetBaseValue(BaseMaxPostureValue * (1.0f + 0.04f * EffDis));
	MaxPosture.SetCurrentValue(BaseMaxPostureValue * (1.0f + 0.04f * EffDis));

	const float NewMaxSpellPoints =
		BaseMaxSpellPointsValue * (1.0f + 0.04f * EffInt);
	if (ASC)
	{
		ASC->SetNumericAttributeBase(GetMaxSpellPointsAttribute(), NewMaxSpellPoints);
	}
	else
	{
		MaxSpellPoints.SetBaseValue(NewMaxSpellPoints);
		MaxSpellPoints.SetCurrentValue(NewMaxSpellPoints);
	}

	MagicDamageMultiplier.SetBaseValue(1.0f + 0.03f * EffWis);
	MagicDamageMultiplier.SetCurrentValue(1.0f + 0.03f * EffWis);

	CastSpeedMultiplier.SetBaseValue(1.0f + 0.015f * EffCha);
	CastSpeedMultiplier.SetCurrentValue(1.0f + 0.015f * EffCha);

	// Secondary effects (character_attributes_v1 secondary_stats table)
	ArmorPenetrationMultiplier.SetBaseValue(1.0f + 0.015f * EffStr);
	ArmorPenetrationMultiplier.SetCurrentValue(1.0f + 0.015f * EffStr);

	PhysicalCritChance.SetBaseValue(0.0075f * EffDex);
	PhysicalCritChance.SetCurrentValue(0.0075f * EffDex);

	StaminaRegenMultiplier.SetBaseValue(1.0f + 0.02f * EffEnd);
	StaminaRegenMultiplier.SetCurrentValue(1.0f + 0.02f * EffEnd);

	HealthRegenMultiplier.SetBaseValue(1.0f + 0.015f * EffCon);
	HealthRegenMultiplier.SetCurrentValue(1.0f + 0.015f * EffCon);

	AfflictionRecoveryMultiplier.SetBaseValue(1.0f + 0.015f * EffRes);
	AfflictionRecoveryMultiplier.SetCurrentValue(1.0f + 0.015f * EffRes);

	PostureRecoveryMultiplier.SetBaseValue(1.0f + 0.02f * EffDis);
	PostureRecoveryMultiplier.SetCurrentValue(1.0f + 0.02f * EffDis);

	const float NewSpellPointsRegenMultiplier = 1.0f + 0.02f * EffInt;
	if (ASC)
	{
		ASC->SetNumericAttributeBase(
			GetSpellPointsRegenMultiplierAttribute(),
			NewSpellPointsRegenMultiplier);
	}
	else
	{
		SpellPointsRegenMultiplier.SetBaseValue(NewSpellPointsRegenMultiplier);
		SpellPointsRegenMultiplier.SetCurrentValue(NewSpellPointsRegenMultiplier);
	}

	ResistancePenetrationMultiplier.SetBaseValue(1.0f + 0.0125f * EffWis);
	ResistancePenetrationMultiplier.SetCurrentValue(1.0f + 0.0125f * EffWis);

	MagicCritChance.SetBaseValue(0.0075f * EffCha);
	MagicCritChance.SetCurrentValue(0.0075f * EffCha);
}

void UMordecaiAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Core resources
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, SpellPoints, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MaxSpellPoints, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Posture, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MaxPosture, COND_None, REPNOTIFY_Always);

	// Primary attributes
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Strength, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Dexterity, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Endurance, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Constitution, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Resistance, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Discipline, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Intelligence, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Wisdom, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, Charisma, COND_None, REPNOTIFY_Always);

	// Derived attributes
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, PhysicalDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, AttackSpeedMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, AfflictionResistMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MagicDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, CastSpeedMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, ArmorPenetrationMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, PhysicalCritChance, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, StaminaRegenMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, HealthRegenMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, AfflictionRecoveryMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, PostureRecoveryMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, SpellPointsRegenMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, ResistancePenetrationMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MagicCritChance, COND_None, REPNOTIFY_Always);

	// Status effect modifier attributes (US-014)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, HealingReceivedMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, MoveSpeedMultiplier, COND_None, REPNOTIFY_Always);

	// Status effect modifier attributes (US-015)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, DodgeRecoveryMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, BlockStaminaCostMultiplier, COND_None, REPNOTIFY_Always);

	// Combat modifier debuff attributes (US-016)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, OutgoingPostureDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, IncomingPostureDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, IncomingDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, BlockStabilityMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, ArmorEfficiencyMultiplier, COND_None, REPNOTIFY_Always);

	// Damage reduction (US-020)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, DamageReduction, COND_None, REPNOTIFY_Always);

	// Fire Ward shield HP (US-021)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, FireWardShieldHP, COND_None, REPNOTIFY_Always);

	// Enchant Weapon bonus damage (US-023)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, EnchantWeaponBonusDamage, COND_None, REPNOTIFY_Always);

	// Perception & mental debuff attributes (US-059)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, RangedAccuracyMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, AimAssistMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, StealthDetectionMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, StaminaTierPenaltyMultiplier, COND_None, REPNOTIFY_Always);

	// Blur evasion (US-060)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, RangedEvasionChance, COND_None, REPNOTIFY_Always);

	// Drenched & Focused (US-018)
	DOREPLIFETIME_CONDITION_NOTIFY(UMordecaiAttributeSet, FireDamageReceivedMultiplier, COND_None, REPNOTIFY_Always);
}

float UMordecaiAttributeSet::ApplyFlatDamageReduction(float RawDamage, float FlatDamageReduction)
{
	if (RawDamage <= 0.0f)
	{
		return 0.0f;
	}
	const float ClampedReduction = FMath::Max(0.0f, FlatDamageReduction);
	return FMath::Max(0.0f, RawDamage - ClampedReduction);
}

float UMordecaiAttributeSet::ApplyFlatDamageReduction(const UAbilitySystemComponent* TargetASC, float RawDamage)
{
	const float FlatDR = TargetASC ? TargetASC->GetNumericAttribute(GetDamageReductionAttribute()) : 0.0f;
	return ApplyFlatDamageReduction(RawDamage, FlatDR);
}

bool UMordecaiAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	if (!Super::PreGameplayEffectExecute(Data))
	{
		return false;
	}

	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		HealthBeforeGameplayEffectExecute = GetHealth();

		if (Data.EvaluatedData.ModifierOp == EGameplayModOp::Additive
			&& Data.EvaluatedData.Magnitude < 0.0f)
		{
			AActor* OwningActor = Cast<AActor>(GetOuter());
			if (OwningActor && !OwningActor->HasAuthority())
			{
				return false;
			}

			if (OwningActor)
			{
				const float RawDamage = -Data.EvaluatedData.Magnitude;
				const float ReducedDamage = ApplyFlatDamageReduction(RawDamage, GetDamageReduction());
				Data.EvaluatedData.Magnitude = -ReducedDamage;
			}
		}
	}

	return true;
}

void UMordecaiAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetHealthAttribute()
		&& Data.EvaluatedData.ModifierOp == EGameplayModOp::Additive
		&& Data.EvaluatedData.Magnitude > 0.0f)
	{
		AActor* OwningActor = Cast<AActor>(GetOuter());
		if (!OwningActor || !OwningActor->HasAuthority())
		{
			return;
		}

		if (Data.Target.HasMatchingGameplayTag(MordecaiGameplayTags::State_Dead)
			|| HealthBeforeGameplayEffectExecute <= 0.0f)
		{
			return;
		}

		const float ActualHeal = GetHealth() - HealthBeforeGameplayEffectExecute;
		const int32 DisplayHeal = FMath::RoundToInt32(ActualHeal);
		if (DisplayHeal > 0)
		{
			AActor* PopActor = Data.Target.GetAvatarActor();
			if (APlayerState* AvatarAsPlayerState = Cast<APlayerState>(PopActor))
			{
				PopActor = AvatarAsPlayerState->GetPawn();
			}
			else if (!PopActor)
			{
				if (APlayerState* OwnerAsPlayerState = Cast<APlayerState>(OwningActor))
				{
					PopActor = OwnerAsPlayerState->GetPawn();
				}
				else
				{
					PopActor = OwningActor;
				}
			}

			if (!PopActor)
			{
				return;
			}

			const UWorld* World = PopActor->GetWorld() ? PopActor->GetWorld() : GetWorld();
			const FVector PopLocation = PopActor->GetActorLocation();
			UMordecaiDamagePopComponent::BroadcastHealingPopEx(World, DisplayHeal, PopLocation, PopActor);
		}
	}
}

void UMordecaiAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UMordecaiAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UMordecaiAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// When a primary attribute changes, recalculate all derived stats (AC-010.24)
	if (Attribute == GetStrengthAttribute()
		|| Attribute == GetDexterityAttribute()
		|| Attribute == GetEnduranceAttribute()
		|| Attribute == GetConstitutionAttribute()
		|| Attribute == GetResistanceAttribute()
		|| Attribute == GetDisciplineAttribute()
		|| Attribute == GetIntelligenceAttribute()
		|| Attribute == GetWisdomAttribute()
		|| Attribute == GetCharismaAttribute())
	{
		RecalculateDerivedStats();
	}
}

void UMordecaiAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetStaminaAttribute())
	{
		// AC-008.1: Stamina can go negative (floor at -50 to prevent infinite debt)
		NewValue = FMath::Clamp(NewValue, -50.0f, GetMaxStamina());
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetSpellPointsAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxSpellPoints());
	}
	else if (Attribute == GetMaxSpellPointsAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetSpellPointsRegenMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetPostureAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxPosture());
	}
	else if (Attribute == GetMaxPostureAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetHealingReceivedMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetMoveSpeedMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetDodgeRecoveryMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetBlockStaminaCostMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetOutgoingPostureDamageMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetIncomingPostureDamageMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetIncomingDamageMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetBlockStabilityMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetArmorEfficiencyMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetDamageReductionAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetFireWardShieldHPAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetEnchantWeaponBonusDamageAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetRangedAccuracyMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetAimAssistMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetStealthDetectionMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetStaminaTierPenaltyMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetRangedEvasionChanceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 1.0f);
	}
	else if (Attribute == GetFireDamageReceivedMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

// --- OnRep functions ---

void UMordecaiAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Health, OldValue);
}

void UMordecaiAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MaxHealth, OldValue);
}

void UMordecaiAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Stamina, OldValue);
}

void UMordecaiAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MaxStamina, OldValue);
}

void UMordecaiAttributeSet::OnRep_SpellPoints(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, SpellPoints, OldValue);
}

void UMordecaiAttributeSet::OnRep_MaxSpellPoints(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MaxSpellPoints, OldValue);
}

void UMordecaiAttributeSet::OnRep_Posture(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Posture, OldValue);
}

void UMordecaiAttributeSet::OnRep_MaxPosture(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MaxPosture, OldValue);
}

void UMordecaiAttributeSet::OnRep_Strength(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Strength, OldValue);
}

void UMordecaiAttributeSet::OnRep_Dexterity(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Dexterity, OldValue);
}

void UMordecaiAttributeSet::OnRep_Endurance(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Endurance, OldValue);
}

void UMordecaiAttributeSet::OnRep_Constitution(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Constitution, OldValue);
}

void UMordecaiAttributeSet::OnRep_Resistance(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Resistance, OldValue);
}

void UMordecaiAttributeSet::OnRep_Discipline(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Discipline, OldValue);
}

void UMordecaiAttributeSet::OnRep_Intelligence(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Intelligence, OldValue);
}

void UMordecaiAttributeSet::OnRep_Wisdom(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Wisdom, OldValue);
}

void UMordecaiAttributeSet::OnRep_Charisma(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, Charisma, OldValue);
}

// --- Derived attribute OnRep functions ---

void UMordecaiAttributeSet::OnRep_PhysicalDamageMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, PhysicalDamageMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_AttackSpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, AttackSpeedMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_AfflictionResistMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, AfflictionResistMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_MagicDamageMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MagicDamageMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_CastSpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, CastSpeedMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_ArmorPenetrationMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, ArmorPenetrationMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_PhysicalCritChance(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, PhysicalCritChance, OldValue);
}

void UMordecaiAttributeSet::OnRep_StaminaRegenMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, StaminaRegenMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_HealthRegenMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, HealthRegenMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_AfflictionRecoveryMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, AfflictionRecoveryMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_PostureRecoveryMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, PostureRecoveryMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_SpellPointsRegenMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, SpellPointsRegenMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_ResistancePenetrationMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, ResistancePenetrationMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_MagicCritChance(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MagicCritChance, OldValue);
}

// --- Status effect modifier OnRep (US-014) ---

void UMordecaiAttributeSet::OnRep_HealingReceivedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, HealingReceivedMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_MoveSpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, MoveSpeedMultiplier, OldValue);
}

// --- Status effect modifier OnRep (US-015) ---

void UMordecaiAttributeSet::OnRep_DodgeRecoveryMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, DodgeRecoveryMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_BlockStaminaCostMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, BlockStaminaCostMultiplier, OldValue);
}

// --- Combat modifier debuff OnRep (US-016) ---

void UMordecaiAttributeSet::OnRep_OutgoingPostureDamageMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, OutgoingPostureDamageMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_IncomingPostureDamageMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, IncomingPostureDamageMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_IncomingDamageMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, IncomingDamageMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_BlockStabilityMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, BlockStabilityMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_ArmorEfficiencyMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, ArmorEfficiencyMultiplier, OldValue);
}

// --- Damage reduction OnRep (US-020) ---

void UMordecaiAttributeSet::OnRep_DamageReduction(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, DamageReduction, OldValue);
}

// --- Fire Ward shield HP OnRep (US-021) ---

void UMordecaiAttributeSet::OnRep_FireWardShieldHP(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, FireWardShieldHP, OldValue);
}

// --- Enchant Weapon bonus damage OnRep (US-023) ---

void UMordecaiAttributeSet::OnRep_EnchantWeaponBonusDamage(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, EnchantWeaponBonusDamage, OldValue);
}

// --- Perception & mental debuff OnRep (US-059) ---

void UMordecaiAttributeSet::OnRep_RangedAccuracyMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, RangedAccuracyMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_AimAssistMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, AimAssistMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_StealthDetectionMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, StealthDetectionMultiplier, OldValue);
}

void UMordecaiAttributeSet::OnRep_StaminaTierPenaltyMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, StaminaTierPenaltyMultiplier, OldValue);
}

// --- Blur evasion OnRep (US-060) ---

void UMordecaiAttributeSet::OnRep_RangedEvasionChance(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, RangedEvasionChance, OldValue);
}

// --- Drenched & Focused OnRep (US-018) ---

void UMordecaiAttributeSet::OnRep_FireDamageReceivedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMordecaiAttributeSet, FireDamageReceivedMultiplier, OldValue);
}
