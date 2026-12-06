// Project Mordecai — Duration Buff/Debuff Death Removal & Transient GE Uniqueness Tests (Issue #223)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GameplayAbilitySpec.h"
#include "GameplayEffect.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Magic/MordecaiGA_Bless.h"
#include "Mordecai/Magic/MordecaiGA_Blur.h"
#include "Mordecai/Magic/MordecaiGA_EnchantWeapon.h"
#include "Mordecai/Magic/MordecaiGA_Enfeeble.h"
#include "Mordecai/Magic/MordecaiGA_FireWard.h"
#include "Mordecai/Magic/MordecaiGA_Sleep.h"
#include "Mordecai/Magic/MordecaiGA_Snare.h"
#include "Mordecai/Magic/MordecaiGA_StoneSkin.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/StatusEffects/Effects/MordecaiGE_Shocked.h"
#include "Mordecai/StatusEffects/MordecaiStatusEffectComponent.h"
#include "Mordecai/Weapons/MordecaiEquipmentComponent.h"
#include "Mordecai/Weapons/MordecaiWeaponDataAsset.h"
#include "Mordecai/Weapons/MordecaiWeaponTypes.h"
#include "Tests/Recovery/MordecaiDefenseTestEnv.h"

namespace
{
	struct FBuffTestCase
	{
		const TCHAR* Name;
		UClass* AbilityClass;
		FName SpellId;
		float BasePower;
		float Duration;
		FGameplayTag StatusTag;
		FGameplayAttribute CheckAttribute;
		float ExpectedActiveValue;
		float ExpectedDefaultValue;
		bool bHasSecondAttribute;
		FGameplayAttribute SecondAttribute;
		float ExpectedSecondActiveValue;
		float ExpectedSecondDefaultValue;
	};

	UMordecaiSpellDataAsset* MakeSelfBuffData(FName SpellId, float BasePower, float Duration)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = SpellId;
		Data->BasePower = BasePower;
		Data->BuffDuration = Duration;
		Data->DeliveryType = EMordecaiSpellDeliveryType::InstantApply;
		Data->TargetingType = EMordecaiSpellTargetingType::Self;
		Data->WindupTime = 0.05f;
		Data->CastTime = 0.05f;
		Data->RecoveryTime = 0.05f;
		Data->SpellPointCost = 1;
		Data->CooldownDuration = 0.f;
		return Data;
	}

	UMordecaiSpellDataAsset* MakeTraceDebuffData(FName SpellId, float BasePower, float Duration, float Range = 1000.f)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = SpellId;
		Data->BasePower = BasePower;
		Data->BuffDuration = Duration;
		Data->Range = Range;
		Data->DeliveryType = EMordecaiSpellDeliveryType::TraceHit;
		Data->TargetingType = EMordecaiSpellTargetingType::Line;
		Data->WindupTime = 0.05f;
		Data->CastTime = 0.05f;
		Data->RecoveryTime = 0.05f;
		Data->SpellPointCost = 1;
		Data->CooldownDuration = 0.f;
		return Data;
	}

	void ApplyInstantHealthDelta(UAbilitySystemComponent* ASC, float Delta)
	{
		if (!ASC)
		{
			return;
		}
		UGameplayEffect* DeltaGE = NewObject<UGameplayEffect>(GetTransientPackage());
		DeltaGE->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Mod = DeltaGE->Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = UMordecaiAttributeSet::GetHealthAttribute();
		Mod.ModifierOp = EGameplayModOp::Additive;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Delta));
		FGameplayEffectSpec Spec(DeltaGE, ASC->MakeEffectContext(), 1.0f);
		ASC->ApplyGameplayEffectSpecToSelf(Spec);
	}

	bool CastSpellAndWaitForTag(
		MordecaiRecoveryDefenseTest::FDefenseTestEnv& Env,
		UAbilitySystemComponent* CasterASC,
		UAbilitySystemComponent* TargetASC,
		UClass* AbilityClass,
		UMordecaiSpellDataAsset* SpellData,
		const FGameplayTag& ExpectedTag)
	{
		if (!CasterASC || !TargetASC || !AbilityClass || !SpellData)
		{
			return false;
		}
		CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 20.f);
		FGameplayAbilitySpec Spec(AbilityClass, 1, INDEX_NONE, SpellData);
		const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(Spec);
		if (!Handle.IsValid() || !CasterASC->TryActivateAbility(Handle))
		{
			return false;
		}
		for (int32 Frame = 0; Frame < 40 && !TargetASC->HasMatchingGameplayTag(ExpectedTag); ++Frame)
		{
			Env.TickFrames(1);
		}
		// Finish Recovery so the ability spec is clean for subsequent casts.
		for (int32 Frame = 0; Frame < 10; ++Frame)
		{
			const FGameplayAbilitySpec* ActiveSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
			if (!ActiveSpec || !ActiveSpec->IsActive())
			{
				break;
			}
			Env.TickFrames(1);
		}
		return TargetASC->HasMatchingGameplayTag(ExpectedTag);
	}

	int32 CountActiveEffectsWithGrantedTag(UAbilitySystemComponent* ASC, const FGameplayTag& Tag)
	{
		if (!ASC)
		{
			return 0;
		}
		const FGameplayEffectQuery Query =
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
		return ASC->GetActiveEffects(Query).Num();
	}

	const UGameplayEffect* FindActiveGEDefByGrantedTag(UAbilitySystemComponent* ASC, const FGameplayTag& Tag)
	{
		if (!ASC)
		{
			return nullptr;
		}
		const FGameplayEffectQuery Query =
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
		const TArray<FActiveGameplayEffectHandle> Handles = ASC->GetActiveEffects(Query);
		if (Handles.Num() == 0)
		{
			return nullptr;
		}
		const FActiveGameplayEffect* Active = ASC->GetActiveGameplayEffect(Handles[0]);
		return Active ? Active->Spec.Def.Get() : nullptr;
	}

	const UGameplayEffect* FindActiveGEDefByModifyingAttribute(UAbilitySystemComponent* ASC, const FGameplayAttribute& Attr)
	{
		if (!ASC)
		{
			return nullptr;
		}
		FGameplayEffectQuery Query;
		Query.ModifyingAttribute = Attr;
		const TArray<FActiveGameplayEffectHandle> Handles = ASC->GetActiveEffects(Query);
		if (Handles.Num() == 0)
		{
			return nullptr;
		}
		const FActiveGameplayEffect* Active = ASC->GetActiveGameplayEffect(Handles[0]);
		return Active ? Active->Spec.Def.Get() : nullptr;
	}

	TArray<FBuffTestCase> GetPlayerBuffTestCases()
	{
		TArray<FBuffTestCase> Cases;
		Cases.Add({
			TEXT("StoneSkin"),
			UMordecaiGA_StoneSkin::StaticClass(),
			FName(TEXT("StoneSkin")),
			5.f,
			10.f,
			MordecaiGameplayTags::Status_StoneSkin,
			UMordecaiAttributeSet::GetDamageReductionAttribute(),
			5.f,
			0.f,
			false,
			FGameplayAttribute(),
			0.f,
			0.f
		});
		Cases.Add({
			TEXT("Bless"),
			UMordecaiGA_Bless::StaticClass(),
			FName(TEXT("Bless")),
			15.f,
			10.f,
			MordecaiGameplayTags::Status_Blessed,
			UMordecaiAttributeSet::GetPhysicalDamageMultiplierAttribute(),
			1.15f,
			1.0f,
			true,
			UMordecaiAttributeSet::GetMagicDamageMultiplierAttribute(),
			1.15f,
			1.0f
		});
		Cases.Add({
			TEXT("FireWard"),
			UMordecaiGA_FireWard::StaticClass(),
			FName(TEXT("FireWard")),
			50.f,
			15.f,
			MordecaiGameplayTags::Status_FireWard,
			UMordecaiAttributeSet::GetFireWardShieldHPAttribute(),
			50.f,
			0.f,
			false,
			FGameplayAttribute(),
			0.f,
			0.f
		});
		Cases.Add({
			TEXT("Blur"),
			UMordecaiGA_Blur::StaticClass(),
			FName(TEXT("Blur")),
			30.f,
			10.f,
			MordecaiGameplayTags::Status_Blurred,
			UMordecaiAttributeSet::GetRangedEvasionChanceAttribute(),
			0.30f,
			0.f,
			false,
			FGameplayAttribute(),
			0.f,
			0.f
		});
		Cases.Add({
			TEXT("EnchantWeapon"),
			UMordecaiGA_EnchantWeapon::StaticClass(),
			FName(TEXT("EnchantWeapon")),
			10.f,
			15.f,
			MordecaiGameplayTags::Status_EnchantedWeapon,
			UMordecaiAttributeSet::GetEnchantWeaponBonusDamageAttribute(),
			10.f,
			0.f,
			false,
			FGameplayAttribute(),
			0.f,
			0.f
		});
		return Cases;
	}
}

// ---------------------------------------------------------------------------
// 1. Mordecai.Spell.DurationBuffs.RemovedOnDeath (Issue #223)
// For every player duration buff (StoneSkin, Bless, FireWard, Blur, EnchantWeapon):
// apply while alive, verify tag/effect/modifier, kill owner, assert tag/effect/
// modifier are gone and ability cannot activate while dead.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_DurationBuffs_RemovedOnDeath,
	"Mordecai.Spell.DurationBuffs.RemovedOnDeath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_DurationBuffs_RemovedOnDeath::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	const TArray<FBuffTestCase> Cases = GetPlayerBuffTestCases();
	for (const FBuffTestCase& Case : Cases)
	{
		FDefenseTestEnv Env;
		if (!TestTrue(FString::Printf(TEXT("[%s] defense env initialized"), Case.Name),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.TeardownDefender();
			continue;
		}

		UAbilitySystemComponent* ASC = Env.GetPlayerASC();
		UMordecaiSpellDataAsset* SpellData = MakeSelfBuffData(Case.SpellId, Case.BasePower, Case.Duration);

		const bool bApplied = CastSpellAndWaitForTag(Env, ASC, ASC, Case.AbilityClass, SpellData, Case.StatusTag);
		TestTrue(FString::Printf(TEXT("[%s] buff applied while alive"), Case.Name), bApplied);
		TestEqual(FString::Printf(TEXT("[%s] 1 active buff GE before death"), Case.Name),
			CountActiveEffectsWithGrantedTag(ASC, Case.StatusTag), 1);
		TestTrue(FString::Printf(TEXT("[%s] primary attribute active (actual=%.3f expected=%.3f)"),
			Case.Name, Env.GetPlayer(Case.CheckAttribute), Case.ExpectedActiveValue),
			FMath::IsNearlyEqual(Env.GetPlayer(Case.CheckAttribute), Case.ExpectedActiveValue, 0.01f));
		if (Case.bHasSecondAttribute)
		{
			TestTrue(FString::Printf(TEXT("[%s] secondary attribute active (actual=%.3f expected=%.3f)"),
				Case.Name, Env.GetPlayer(Case.SecondAttribute), Case.ExpectedSecondActiveValue),
				FMath::IsNearlyEqual(Env.GetPlayer(Case.SecondAttribute), Case.ExpectedSecondActiveValue, 0.01f));
		}

		// Kill the owner while the buff is still active.
		Env.ApplyPlayerHealthDelta(-1000.f);
		TestTrue(FString::Printf(TEXT("[%s] player entered dead state"), Case.Name), Env.Player->IsDead());
		TestTrue(FString::Printf(TEXT("[%s] State_Dead tag present"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_Dead));

		// Buff tag, active GE, and attribute modifier(s) must all be gone on death.
		TestFalse(FString::Printf(TEXT("[%s] status tag removed on death"), Case.Name),
			Env.PlayerHas(Case.StatusTag));
		TestEqual(FString::Printf(TEXT("[%s] 0 active buff GEs after death"), Case.Name),
			CountActiveEffectsWithGrantedTag(ASC, Case.StatusTag), 0);
		TestTrue(FString::Printf(TEXT("[%s] primary attribute reverted on death (actual=%.3f expected=%.3f)"),
			Case.Name, Env.GetPlayer(Case.CheckAttribute), Case.ExpectedDefaultValue),
			FMath::IsNearlyEqual(Env.GetPlayer(Case.CheckAttribute), Case.ExpectedDefaultValue, 0.01f));
		if (Case.bHasSecondAttribute)
		{
			TestTrue(FString::Printf(TEXT("[%s] secondary attribute reverted on death (actual=%.3f expected=%.3f)"),
				Case.Name, Env.GetPlayer(Case.SecondAttribute), Case.ExpectedSecondDefaultValue),
				FMath::IsNearlyEqual(Env.GetPlayer(Case.SecondAttribute), Case.ExpectedSecondDefaultValue, 0.01f));
		}

		// Ability must not activate while dead.
		ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 20.f);
		FGameplayAbilitySpec DeadSpec(Case.AbilityClass, 1, INDEX_NONE, SpellData);
		const FGameplayAbilitySpecHandle DeadHandle = ASC->GiveAbility(DeadSpec);
		TestFalse(FString::Printf(TEXT("[%s] cannot activate while dead"), Case.Name),
			ASC->TryActivateAbility(DeadHandle));

		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 2. Mordecai.Spell.DurationBuffs.ApplyNormallyAfterRespawnAndResetForArena (Issue #223)
// Verifies that after death clears each buff, HandlePlayerRespawn leaves it
// cleared and allows re-applying it cleanly, and enemy ResetForArena behaves
// identically.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_DurationBuffs_ApplyNormallyAfterRespawnAndResetForArena,
	"Mordecai.Spell.DurationBuffs.ApplyNormallyAfterRespawnAndResetForArena",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_DurationBuffs_ApplyNormallyAfterRespawnAndResetForArena::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	const TArray<FBuffTestCase> Cases = GetPlayerBuffTestCases();
	for (const FBuffTestCase& Case : Cases)
	{
		FDefenseTestEnv Env;
		if (!TestTrue(FString::Printf(TEXT("[%s] defense env initialized"), Case.Name),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.TeardownDefender();
			continue;
		}

		UAbilitySystemComponent* ASC = Env.GetPlayerASC();
		UMordecaiSpellDataAsset* SpellData = MakeSelfBuffData(Case.SpellId, Case.BasePower, Case.Duration);

		TestTrue(FString::Printf(TEXT("[%s] initial cast applied"), Case.Name),
			CastSpellAndWaitForTag(Env, ASC, ASC, Case.AbilityClass, SpellData, Case.StatusTag));

		Env.ApplyPlayerHealthDelta(-1000.f);
		TestTrue(FString::Printf(TEXT("[%s] player dead"), Case.Name), Env.Player->IsDead());
		TestFalse(FString::Printf(TEXT("[%s] buff gone on death"), Case.Name), Env.PlayerHas(Case.StatusTag));

		// Respawn well before the original buff duration expires.
		Env.TickFrames(10);
		Env.Player->HandlePlayerRespawn();
		TestFalse(FString::Printf(TEXT("[%s] player alive after HandlePlayerRespawn"), Case.Name), Env.Player->IsDead());
		TestFalse(FString::Printf(TEXT("[%s] prior-life buff does not persist after respawn"), Case.Name),
			Env.PlayerHas(Case.StatusTag));
		TestTrue(FString::Printf(TEXT("[%s] primary attribute at default after respawn"), Case.Name),
			FMath::IsNearlyEqual(Env.GetPlayer(Case.CheckAttribute), Case.ExpectedDefaultValue, 0.01f));

		// Re-cast after respawn: must apply tag, active GE, and modifier normally again.
		TestTrue(FString::Printf(TEXT("[%s] buff applies again after respawn"), Case.Name),
			CastSpellAndWaitForTag(Env, ASC, ASC, Case.AbilityClass, SpellData, Case.StatusTag));
		TestEqual(FString::Printf(TEXT("[%s] 1 active buff GE after respawn recast"), Case.Name),
			CountActiveEffectsWithGrantedTag(ASC, Case.StatusTag), 1);
		TestTrue(FString::Printf(TEXT("[%s] primary attribute active after respawn recast"), Case.Name),
			FMath::IsNearlyEqual(Env.GetPlayer(Case.CheckAttribute), Case.ExpectedActiveValue, 0.01f));
		if (Case.bHasSecondAttribute)
		{
			TestTrue(FString::Printf(TEXT("[%s] secondary attribute active after respawn recast"), Case.Name),
				FMath::IsNearlyEqual(Env.GetPlayer(Case.SecondAttribute), Case.ExpectedSecondActiveValue, 0.01f));
		}

		Env.TeardownDefender();
	}

	// Also verify ResetForArena on an enemy ASC with StoneSkin.
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[ResetForArena] defense env initialized"),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(500.f, 300.f, 100.f), {});
			UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
			if (TestNotNull(TEXT("[ResetForArena] enemy ASC available"), EnemyASC))
			{
				UMordecaiSpellDataAsset* StoneData = MakeSelfBuffData(FName(TEXT("StoneSkin")), 5.f, 10.f);
				TestTrue(TEXT("[ResetForArena] StoneSkin applied on enemy"),
					CastSpellAndWaitForTag(Env, EnemyASC, EnemyASC, UMordecaiGA_StoneSkin::StaticClass(),
						StoneData, MordecaiGameplayTags::Status_StoneSkin));
				TestTrue(TEXT("[ResetForArena] enemy DamageReduction == 5"),
					FMath::IsNearlyEqual(EnemyASC->GetNumericAttribute(UMordecaiAttributeSet::GetDamageReductionAttribute()), 5.f, 0.01f));

				ApplyInstantHealthDelta(EnemyASC, -1000.f);
				TestTrue(TEXT("[ResetForArena] enemy dead"), Enemy->IsDead());
				TestFalse(TEXT("[ResetForArena] enemy StoneSkin cleared on death"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_StoneSkin));
				TestTrue(TEXT("[ResetForArena] enemy DamageReduction == 0 on death"),
					FMath::IsNearlyEqual(EnemyASC->GetNumericAttribute(UMordecaiAttributeSet::GetDamageReductionAttribute()), 0.f, 0.01f));

				Enemy->ResetForArena();
				TestFalse(TEXT("[ResetForArena] enemy alive after ResetForArena"), Enemy->IsDead());
				TestFalse(TEXT("[ResetForArena] enemy StoneSkin still cleared after ResetForArena"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_StoneSkin));

				TestTrue(TEXT("[ResetForArena] StoneSkin applies again after ResetForArena"),
					CastSpellAndWaitForTag(Env, EnemyASC, EnemyASC, UMordecaiGA_StoneSkin::StaticClass(),
						StoneData, MordecaiGameplayTags::Status_StoneSkin));
				TestTrue(TEXT("[ResetForArena] enemy DamageReduction == 5 after ResetForArena recast"),
					FMath::IsNearlyEqual(EnemyASC->GetNumericAttribute(UMordecaiAttributeSet::GetDamageReductionAttribute()), 5.f, 0.01f));
			}
		}
		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 3. Mordecai.Spell.DurationDebuffs.RemovedOnTargetDeath (Issue #223)
// Verifies enemy-applied debuffs (Enfeeble, Snare, Sleep) are removed when the
// target gets State_Dead, do not survive ResetForArena, and can be reapplied.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_DurationDebuffs_RemovedOnTargetDeath,
	"Mordecai.Spell.DurationDebuffs.RemovedOnTargetDeath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_DurationDebuffs_RemovedOnTargetDeath::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	// Enfeeble
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Enfeeble] env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator); // Facing +X
			AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
			UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
			if (TestNotNull(TEXT("[Enfeeble] enemy ASC"), EnemyASC))
			{
				UMordecaiSpellDataAsset* Data = MakeTraceDebuffData(FName(TEXT("Enfeeble")), 25.f, 10.f);
				TestTrue(TEXT("[Enfeeble] applied to enemy via trace"),
					CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), EnemyASC,
						UMordecaiGA_Enfeeble::StaticClass(), Data, MordecaiGameplayTags::Status_Weakened));
				TestTrue(TEXT("[Enfeeble] enemy PhysicalDamageMultiplier reduced to 0.75"),
					FMath::IsNearlyEqual(EnemyASC->GetNumericAttribute(UMordecaiAttributeSet::GetPhysicalDamageMultiplierAttribute()), 0.75f, 0.01f));

				ApplyInstantHealthDelta(EnemyASC, -1000.f);
				TestTrue(TEXT("[Enfeeble] enemy dead"), Enemy->IsDead());
				TestFalse(TEXT("[Enfeeble] Status_Weakened removed on death"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Weakened));
				TestEqual(TEXT("[Enfeeble] 0 active Weakened GEs after death"),
					CountActiveEffectsWithGrantedTag(EnemyASC, MordecaiGameplayTags::Status_Weakened), 0);
				TestTrue(TEXT("[Enfeeble] PhysicalDamageMultiplier restored to 1.0 on death"),
					FMath::IsNearlyEqual(EnemyASC->GetNumericAttribute(UMordecaiAttributeSet::GetPhysicalDamageMultiplierAttribute()), 1.0f, 0.01f));

				Enemy->ResetForArena();
				TestFalse(TEXT("[Enfeeble] Weakened still absent after ResetForArena"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Weakened));
				TestTrue(TEXT("[Enfeeble] reapplies cleanly after ResetForArena"),
					CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), EnemyASC,
						UMordecaiGA_Enfeeble::StaticClass(), Data, MordecaiGameplayTags::Status_Weakened));
			}
		}
		Env.TeardownDefender();
	}

	// Snare
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Snare] env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator);
			AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
			UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
			if (TestNotNull(TEXT("[Snare] enemy ASC"), EnemyASC))
			{
				UMordecaiSpellDataAsset* Data = MakeTraceDebuffData(FName(TEXT("Snare")), 0.f, 10.f);
				TestTrue(TEXT("[Snare] applied to enemy via trace"),
					CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), EnemyASC,
						UMordecaiGA_Snare::StaticClass(), Data, MordecaiGameplayTags::Status_Rooted));

				ApplyInstantHealthDelta(EnemyASC, -1000.f);
				TestTrue(TEXT("[Snare] enemy dead"), Enemy->IsDead());
				TestFalse(TEXT("[Snare] Status_Rooted removed on death"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Rooted));
				TestEqual(TEXT("[Snare] 0 active Rooted GEs after death"),
					CountActiveEffectsWithGrantedTag(EnemyASC, MordecaiGameplayTags::Status_Rooted), 0);

				Enemy->ResetForArena();
				TestFalse(TEXT("[Snare] Rooted still absent after ResetForArena"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Rooted));
				TestTrue(TEXT("[Snare] reapplies cleanly after ResetForArena"),
					CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), EnemyASC,
						UMordecaiGA_Snare::StaticClass(), Data, MordecaiGameplayTags::Status_Rooted));
			}
		}
		Env.TeardownDefender();
	}

	// Sleep (kill via EnterDeathState so RemovalTagRequirements on State_Dead is tested
	// directly, independent of Sleep's existing Health-decrease wake delegate)
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Sleep] env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator);
			AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
			UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
			if (TestNotNull(TEXT("[Sleep] enemy ASC"), EnemyASC))
			{
				UMordecaiSpellDataAsset* Data = MakeTraceDebuffData(FName(TEXT("Sleep")), 0.f, 10.f);
				TestTrue(TEXT("[Sleep] applied to enemy via trace"),
					CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), EnemyASC,
						UMordecaiGA_Sleep::StaticClass(), Data, MordecaiGameplayTags::Status_Sleeping));
				TestTrue(TEXT("[Sleep] enemy has State_Rooted while sleeping"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Rooted));

				Enemy->EnterDeathState();
				TestTrue(TEXT("[Sleep] enemy dead"), Enemy->IsDead());
				TestFalse(TEXT("[Sleep] Status_Sleeping removed on State_Dead"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Sleeping));
				TestFalse(TEXT("[Sleep] State_Rooted removed on State_Dead"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Rooted));
				TestEqual(TEXT("[Sleep] 0 active Sleep GEs after death"),
					CountActiveEffectsWithGrantedTag(EnemyASC, MordecaiGameplayTags::Status_Sleeping), 0);

				Enemy->ResetForArena();
				TestFalse(TEXT("[Sleep] Sleeping still absent after ResetForArena"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Sleeping));
				TestTrue(TEXT("[Sleep] reapplies cleanly after ResetForArena"),
					CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), EnemyASC,
						UMordecaiGA_Sleep::StaticClass(), Data, MordecaiGameplayTags::Status_Sleeping));
			}
		}
		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 4. Mordecai.Spell.TransientGE.DistinctInstancesAcrossActors (Issue #223)
// Verifies that all 10 transient duration/infinite GEs cited in #223 allocate
// distinct UGameplayEffect definitions across two actors (not rebuilt in place
// at a shared fixed name) and remain GC-safe.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_TransientGE_DistinctInstancesAcrossActors,
	"Mordecai.Spell.TransientGE.DistinctInstancesAcrossActors",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_TransientGE_DistinctInstancesAcrossActors::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	// Part A: All 5 player duration buffs (StoneSkin, Bless, FireWard, Blur, EnchantWeapon)
	for (const FBuffTestCase& Case : GetPlayerBuffTestCases())
	{
		FDefenseTestEnv Env;
		if (!TestTrue(FString::Printf(TEXT("[Distinct/%s] env initialized"), Case.Name),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.TeardownDefender();
			continue;
		}
		TStrongObjectPtr<AMordecaiPlayerController> GrantPCGuard(Env.GrantPC);

		AMordecaiEnemyCharacter* Actor2 = Env.SpawnEnemy(FVector(600.f, 300.f, 100.f), {});
		UAbilitySystemComponent* ASC1 = Env.GetPlayerASC();
		UAbilitySystemComponent* ASC2 = Actor2 ? Actor2->GetAbilitySystemComponent() : nullptr;
		if (TestNotNull(FString::Printf(TEXT("[Distinct/%s] Actor2 ASC"), Case.Name), ASC2))
		{
			TStrongObjectPtr<UMordecaiSpellDataAsset> SpellData(
				MakeSelfBuffData(Case.SpellId, Case.BasePower, Case.Duration));

			TestTrue(FString::Printf(TEXT("[Distinct/%s] Actor1 applied"), Case.Name),
				CastSpellAndWaitForTag(Env, ASC1, ASC1, Case.AbilityClass, SpellData.Get(), Case.StatusTag));
			const UGameplayEffect* Def1 = FindActiveGEDefByGrantedTag(ASC1, Case.StatusTag);

			TestTrue(FString::Printf(TEXT("[Distinct/%s] Actor2 applied"), Case.Name),
				CastSpellAndWaitForTag(Env, ASC2, ASC2, Case.AbilityClass, SpellData.Get(), Case.StatusTag));
			const UGameplayEffect* Def2 = FindActiveGEDefByGrantedTag(ASC2, Case.StatusTag);

			TestNotNull(FString::Printf(TEXT("[Distinct/%s] Def1 non-null"), Case.Name), Def1);
			TestNotNull(FString::Printf(TEXT("[Distinct/%s] Def2 non-null"), Case.Name), Def2);
			TestNotEqual(FString::Printf(TEXT("[Distinct/%s] two actors receive distinct transient GE instances"), Case.Name),
				Def1, Def2);

			// GC must not orphan either actor's TagRequirements component.
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);

			// Killing Actor1 removes Actor1's buff while leaving Actor2's buff intact.
			Env.ApplyPlayerHealthDelta(-1000.f);
			TestFalse(FString::Printf(TEXT("[Distinct/%s] Actor1 buff removed on death after GC"), Case.Name),
				ASC1->HasMatchingGameplayTag(Case.StatusTag));
			TestTrue(FString::Printf(TEXT("[Distinct/%s] Actor2 buff remains active after Actor1 dies"), Case.Name),
				ASC2->HasMatchingGameplayTag(Case.StatusTag));
		}

		Env.TeardownDefender();
	}

	// Part B: All 3 trace debuffs (Enfeeble, Sleep, Snare)
	struct FDebuffCase
	{
		const TCHAR* Name;
		UClass* AbilityClass;
		FName SpellId;
		float BasePower;
		FGameplayTag StatusTag;
	};
	const TArray<FDebuffCase> DebuffCases = {
		{ TEXT("Enfeeble"), UMordecaiGA_Enfeeble::StaticClass(), FName(TEXT("Enfeeble")), 25.f, MordecaiGameplayTags::Status_Weakened },
		{ TEXT("Sleep"),    UMordecaiGA_Sleep::StaticClass(),    FName(TEXT("Sleep")),    0.f,  MordecaiGameplayTags::Status_Sleeping },
		{ TEXT("Snare"),    UMordecaiGA_Snare::StaticClass(),    FName(TEXT("Snare")),    0.f,  MordecaiGameplayTags::Status_Rooted }
	};
	for (const FDebuffCase& Case : DebuffCases)
	{
		FDefenseTestEnv Env;
		if (!TestTrue(FString::Printf(TEXT("[Distinct/%s] env initialized"), Case.Name),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.TeardownDefender();
			continue;
		}
		TStrongObjectPtr<AMordecaiPlayerController> GrantPCGuard(Env.GrantPC);

		AMordecaiEnemyCharacter* Enemy1 = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
		AMordecaiEnemyCharacter* Enemy2 = Env.SpawnEnemy(FVector(200.f, 550.f, 100.f), {});
		UAbilitySystemComponent* ASC1 = Enemy1 ? Enemy1->GetAbilitySystemComponent() : nullptr;
		UAbilitySystemComponent* ASC2 = Enemy2 ? Enemy2->GetAbilitySystemComponent() : nullptr;
		if (TestNotNull(FString::Printf(TEXT("[Distinct/%s] Enemy1 ASC"), Case.Name), ASC1) &&
			TestNotNull(FString::Printf(TEXT("[Distinct/%s] Enemy2 ASC"), Case.Name), ASC2))
		{
			TStrongObjectPtr<UMordecaiSpellDataAsset> SpellData(
				MakeTraceDebuffData(Case.SpellId, Case.BasePower, 10.f));

			// Aim +X at Enemy1
			Env.Player->SetActorRotation(FRotator(0.f, 0.f, 0.f));
			TestTrue(FString::Printf(TEXT("[Distinct/%s] Enemy1 hit"), Case.Name),
				CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), ASC1, Case.AbilityClass, SpellData.Get(), Case.StatusTag));
			const UGameplayEffect* Def1 = FindActiveGEDefByGrantedTag(ASC1, Case.StatusTag);

			// Aim +Y at Enemy2
			Env.Player->SetActorRotation(FRotator(0.f, 90.f, 0.f));
			TestTrue(FString::Printf(TEXT("[Distinct/%s] Enemy2 hit"), Case.Name),
				CastSpellAndWaitForTag(Env, Env.GetPlayerASC(), ASC2, Case.AbilityClass, SpellData.Get(), Case.StatusTag));
			const UGameplayEffect* Def2 = FindActiveGEDefByGrantedTag(ASC2, Case.StatusTag);

			TestNotNull(FString::Printf(TEXT("[Distinct/%s] Def1 non-null"), Case.Name), Def1);
			TestNotNull(FString::Printf(TEXT("[Distinct/%s] Def2 non-null"), Case.Name), Def2);
			TestNotEqual(FString::Printf(TEXT("[Distinct/%s] two targets receive distinct transient GE instances"), Case.Name),
				Def1, Def2);

			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);

			Enemy1->EnterDeathState();
			TestFalse(FString::Printf(TEXT("[Distinct/%s] Enemy1 debuff removed on death after GC"), Case.Name),
				ASC1->HasMatchingGameplayTag(Case.StatusTag));
			TestTrue(FString::Printf(TEXT("[Distinct/%s] Enemy2 debuff remains active"), Case.Name),
				ASC2->HasMatchingGameplayTag(Case.StatusTag));
		}

		Env.TeardownDefender();
	}

	// Part C: GE_MordecaiWeaponStatMod (UMordecaiEquipmentComponent) across two players
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Distinct/WeaponStatMod] env initialized"),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			AMordecaiPlayerState* PS2 = nullptr;
			AMordecaiCharacter* Player2 = nullptr;
			if (TestTrue(TEXT("[Distinct/WeaponStatMod] Player2 spawned"),
				Env.SpawnPlayer(FVector(600.f, 300.f, 100.f), PS2, Player2)))
			{
				UAbilitySystemComponent* ASC1 = Env.GetPlayerASC();
				UAbilitySystemComponent* ASC2 = PS2->GetLyraAbilitySystemComponent();
				UMordecaiEquipmentComponent* Equip1 = Env.Player->GetEquipmentComponent();
				UMordecaiEquipmentComponent* Equip2 = Player2->GetEquipmentComponent();
				if (TestNotNull(TEXT("Equip1"), Equip1) && TestNotNull(TEXT("Equip2"), Equip2))
				{
					Equip1->SetASCOverride(ASC1);
					Equip2->SetASCOverride(ASC2);

					const float BaseStr1 = ASC1->GetNumericAttribute(UMordecaiAttributeSet::GetStrengthAttribute());
					const float BaseDex2 = ASC2->GetNumericAttribute(UMordecaiAttributeSet::GetDexterityAttribute());

					UMordecaiWeaponDataAsset* Weapon1 = NewObject<UMordecaiWeaponDataAsset>();
					Weapon1->WeaponId = FName(TEXT("TestSwordA"));
					Weapon1->EquipSlot = EMordecaiEquipSlot::MainHand;
					{
						FMordecaiStatModifier& Mod = Weapon1->StatModifiers.AddDefaulted_GetRef();
						Mod.Attribute = UMordecaiAttributeSet::GetStrengthAttribute();
						Mod.Operation = EMordecaiModifierOp::Add;
						Mod.Value = 5.f;
					}
					FMordecaiWeaponInstance Inst1;
					Inst1.InstanceId = FGuid::NewGuid();
					Inst1.WeaponDataAsset = Weapon1;
					TestTrue(TEXT("Player1 equipped Weapon1"), Equip1->EquipWeapon(Inst1, EMordecaiEquipSlot::MainHand));
					const UGameplayEffect* Def1 = FindActiveGEDefByModifyingAttribute(
						ASC1, UMordecaiAttributeSet::GetStrengthAttribute());

					UMordecaiWeaponDataAsset* Weapon2 = NewObject<UMordecaiWeaponDataAsset>();
					Weapon2->WeaponId = FName(TEXT("TestDaggerB"));
					Weapon2->EquipSlot = EMordecaiEquipSlot::MainHand;
					{
						FMordecaiStatModifier& Mod = Weapon2->StatModifiers.AddDefaulted_GetRef();
						Mod.Attribute = UMordecaiAttributeSet::GetDexterityAttribute();
						Mod.Operation = EMordecaiModifierOp::Add;
						Mod.Value = 10.f;
					}
					FMordecaiWeaponInstance Inst2;
					Inst2.InstanceId = FGuid::NewGuid();
					Inst2.WeaponDataAsset = Weapon2;
					TestTrue(TEXT("Player2 equipped Weapon2"), Equip2->EquipWeapon(Inst2, EMordecaiEquipSlot::MainHand));
					const UGameplayEffect* Def2 = FindActiveGEDefByModifyingAttribute(
						ASC2, UMordecaiAttributeSet::GetDexterityAttribute());

					TestNotNull(TEXT("[Distinct/WeaponStatMod] Def1 non-null"), Def1);
					TestNotNull(TEXT("[Distinct/WeaponStatMod] Def2 non-null"), Def2);
					TestNotEqual(TEXT("[Distinct/WeaponStatMod] two actors get distinct transient StatGE instances"),
						Def1, Def2);
					TestTrue(TEXT("[Distinct/WeaponStatMod] Player1 Strength bonus preserved"),
						FMath::IsNearlyEqual(ASC1->GetNumericAttribute(UMordecaiAttributeSet::GetStrengthAttribute()),
							BaseStr1 + 5.f, 0.01f));
					TestTrue(TEXT("[Distinct/WeaponStatMod] Player2 Dexterity bonus applied"),
						FMath::IsNearlyEqual(ASC2->GetNumericAttribute(UMordecaiAttributeSet::GetDexterityAttribute()),
							BaseDex2 + 10.f, 0.01f));
				}
			}
		}
		Env.TeardownDefender();
	}

	// Part D: GE_MordecaiShockedBlockCostModifier (UMordecaiStatusEffectComponent) across two actors
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Distinct/ShockedBlockCost] env initialized"),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			AMordecaiEnemyCharacter* Actor2 = Env.SpawnEnemy(FVector(600.f, 300.f, 100.f), {});
			UAbilitySystemComponent* ASC1 = Env.GetPlayerASC();
			UAbilitySystemComponent* ASC2 = Actor2 ? Actor2->GetAbilitySystemComponent() : nullptr;
			if (TestNotNull(TEXT("[Distinct/ShockedBlockCost] Actor2 ASC"), ASC2))
			{
				UMordecaiStatusEffectComponent* Status1 = NewObject<UMordecaiStatusEffectComponent>(Env.Player);
				Status1->RegisterComponent();
				Status1->SetAbilitySystemComponentOverride(ASC1);

				UMordecaiStatusEffectComponent* Status2 = NewObject<UMordecaiStatusEffectComponent>(Actor2);
				Status2->RegisterComponent();
				Status2->SetAbilitySystemComponentOverride(ASC2);

				Status1->ApplyStatusEffect(UMordecaiGE_Shocked::StaticClass(), nullptr);
				Status1->ApplyStatusEffect(UMordecaiGE_Shocked::StaticClass(), nullptr);
				const UGameplayEffect* Def1 = FindActiveGEDefByModifyingAttribute(
					ASC1, UMordecaiAttributeSet::GetBlockStaminaCostMultiplierAttribute());

				Status2->ApplyStatusEffect(UMordecaiGE_Shocked::StaticClass(), nullptr);
				const UGameplayEffect* Def2 = FindActiveGEDefByModifyingAttribute(
					ASC2, UMordecaiAttributeSet::GetBlockStaminaCostMultiplierAttribute());

				TestNotNull(TEXT("[Distinct/ShockedBlockCost] Def1 non-null"), Def1);
				TestNotNull(TEXT("[Distinct/ShockedBlockCost] Def2 non-null"), Def2);
				TestNotEqual(TEXT("[Distinct/ShockedBlockCost] two actors get distinct transient CompanionGE instances"),
					Def1, Def2);

				const UMordecaiGE_Shocked* ShockCDO = GetDefault<UMordecaiGE_Shocked>();
				const float Expected1 = 1.0f + ShockCDO->ShockedBlockStaminaCostMultiplierPerStack * 2.f;
				const float Expected2 = 1.0f + ShockCDO->ShockedBlockStaminaCostMultiplierPerStack * 1.f;
				TestTrue(TEXT("[Distinct/ShockedBlockCost] Actor1 2-stack block cost preserved"),
					FMath::IsNearlyEqual(ASC1->GetNumericAttribute(UMordecaiAttributeSet::GetBlockStaminaCostMultiplierAttribute()),
						Expected1, 0.05f));
				TestTrue(TEXT("[Distinct/ShockedBlockCost] Actor2 1-stack block cost applied"),
					FMath::IsNearlyEqual(ASC2->GetNumericAttribute(UMordecaiAttributeSet::GetBlockStaminaCostMultiplierAttribute()),
						Expected2, 0.05f));
			}
		}
		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 5. Mordecai.Spell.DurationBuffs.SingleStackRefreshPreserved (Issue #223)
// Verifies Bless (AC-022.3), EnchantWeapon (AC-023.8), and FireWard stay
// single-stack on refresh with unique transient GE instances, and still clear
// cleanly on death.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_DurationBuffs_SingleStackRefreshPreserved,
	"Mordecai.Spell.DurationBuffs.SingleStackRefreshPreserved",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_DurationBuffs_SingleStackRefreshPreserved::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	// Bless single-stack refresh
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Refresh/Bless] env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			UAbilitySystemComponent* ASC = Env.GetPlayerASC();
			UMordecaiSpellDataAsset* Data = MakeSelfBuffData(FName(TEXT("Bless")), 15.f, 10.f);
			TestTrue(TEXT("[Refresh/Bless] first cast"),
				CastSpellAndWaitForTag(Env, ASC, ASC, UMordecaiGA_Bless::StaticClass(), Data, MordecaiGameplayTags::Status_Blessed));
			TestTrue(TEXT("[Refresh/Bless] second cast"),
				CastSpellAndWaitForTag(Env, ASC, ASC, UMordecaiGA_Bless::StaticClass(), Data, MordecaiGameplayTags::Status_Blessed));

			TestEqual(TEXT("[Refresh/Bless] still 1 active GE after refresh"),
				CountActiveEffectsWithGrantedTag(ASC, MordecaiGameplayTags::Status_Blessed), 1);
			TestTrue(TEXT("[Refresh/Bless] PhysicalDamageMultiplier is 1.15 (not doubled)"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetPhysicalDamageMultiplierAttribute()), 1.15f, 0.01f));
			TestTrue(TEXT("[Refresh/Bless] MagicDamageMultiplier is 1.15 (not doubled)"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetMagicDamageMultiplierAttribute()), 1.15f, 0.01f));

			Env.ApplyPlayerHealthDelta(-1000.f);
			TestFalse(TEXT("[Refresh/Bless] cleared on death"), Env.PlayerHas(MordecaiGameplayTags::Status_Blessed));
			TestTrue(TEXT("[Refresh/Bless] PhysicalDamageMultiplier reverted to 1.0"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetPhysicalDamageMultiplierAttribute()), 1.0f, 0.01f));
		}
		Env.TeardownDefender();
	}

	// EnchantWeapon single-stack refresh
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Refresh/EnchantWeapon] env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			UAbilitySystemComponent* ASC = Env.GetPlayerASC();
			UMordecaiSpellDataAsset* Data = MakeSelfBuffData(FName(TEXT("EnchantWeapon")), 10.f, 15.f);
			TestTrue(TEXT("[Refresh/EnchantWeapon] first cast"),
				CastSpellAndWaitForTag(Env, ASC, ASC, UMordecaiGA_EnchantWeapon::StaticClass(), Data, MordecaiGameplayTags::Status_EnchantedWeapon));
			TestTrue(TEXT("[Refresh/EnchantWeapon] second cast"),
				CastSpellAndWaitForTag(Env, ASC, ASC, UMordecaiGA_EnchantWeapon::StaticClass(), Data, MordecaiGameplayTags::Status_EnchantedWeapon));

			TestEqual(TEXT("[Refresh/EnchantWeapon] still 1 active GE after refresh"),
				CountActiveEffectsWithGrantedTag(ASC, MordecaiGameplayTags::Status_EnchantedWeapon), 1);
			TestTrue(TEXT("[Refresh/EnchantWeapon] EnchantWeaponBonusDamage is 10 (not doubled)"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetEnchantWeaponBonusDamageAttribute()), 10.f, 0.01f));

			Env.ApplyPlayerHealthDelta(-1000.f);
			TestFalse(TEXT("[Refresh/EnchantWeapon] cleared on death"), Env.PlayerHas(MordecaiGameplayTags::Status_EnchantedWeapon));
			TestTrue(TEXT("[Refresh/EnchantWeapon] EnchantWeaponBonusDamage reverted to 0"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetEnchantWeaponBonusDamageAttribute()), 0.f, 0.01f));
		}
		Env.TeardownDefender();
	}

	// FireWard refresh + death removal
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[Refresh/FireWard] env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			UAbilitySystemComponent* ASC = Env.GetPlayerASC();
			UMordecaiSpellDataAsset* Data = MakeSelfBuffData(FName(TEXT("FireWard")), 50.f, 15.f);
			TestTrue(TEXT("[Refresh/FireWard] first cast"),
				CastSpellAndWaitForTag(Env, ASC, ASC, UMordecaiGA_FireWard::StaticClass(), Data, MordecaiGameplayTags::Status_FireWard));
			TestTrue(TEXT("[Refresh/FireWard] second cast"),
				CastSpellAndWaitForTag(Env, ASC, ASC, UMordecaiGA_FireWard::StaticClass(), Data, MordecaiGameplayTags::Status_FireWard));

			TestEqual(TEXT("[Refresh/FireWard] still 1 active GE after refresh"),
				CountActiveEffectsWithGrantedTag(ASC, MordecaiGameplayTags::Status_FireWard), 1);
			TestTrue(TEXT("[Refresh/FireWard] FireWardShieldHP is 50"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetFireWardShieldHPAttribute()), 50.f, 0.01f));

			Env.ApplyPlayerHealthDelta(-1000.f);
			TestFalse(TEXT("[Refresh/FireWard] cleared on death"), Env.PlayerHas(MordecaiGameplayTags::Status_FireWard));
			TestTrue(TEXT("[Refresh/FireWard] FireWardShieldHP reverted to 0 on death"),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetFireWardShieldHPAttribute()), 0.f, 0.01f));
		}
		Env.TeardownDefender();
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
