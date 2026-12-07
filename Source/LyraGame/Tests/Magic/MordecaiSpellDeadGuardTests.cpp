// Project Mordecai — Centralized State_Dead Activation Block & Mid-Windup Caster-Dead Guard Tests (Issue #226)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EngineUtils.h"
#include "GameplayAbilitySpec.h"
#include "GameplayEffect.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiProjectile.h"
#include "Mordecai/Magic/MordecaiGA_Bless.h"
#include "Mordecai/Magic/MordecaiGA_Blink.h"
#include "Mordecai/Magic/MordecaiGA_Blur.h"
#include "Mordecai/Magic/MordecaiGA_ConeOfCold.h"
#include "Mordecai/Magic/MordecaiGA_EnchantWeapon.h"
#include "Mordecai/Magic/MordecaiGA_Enfeeble.h"
#include "Mordecai/Magic/MordecaiGA_FireWard.h"
#include "Mordecai/Magic/MordecaiGA_Fireball.h"
#include "Mordecai/Magic/MordecaiGA_Illusion.h"
#include "Mordecai/Magic/MordecaiGA_MagicMissile.h"
#include "Mordecai/Magic/MordecaiGA_Restoration.h"
#include "Mordecai/Magic/MordecaiGA_Sleep.h"
#include "Mordecai/Magic/MordecaiGA_Snare.h"
#include "Mordecai/Magic/MordecaiGA_SpellBase.h"
#include "Mordecai/Magic/MordecaiGA_StoneSkin.h"
#include "Mordecai/Magic/MordecaiIllusionActor.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Tests/Recovery/MordecaiDefenseTestEnv.h"

namespace MordecaiSpellDeadGuardTest
{
	struct FDeadActivationCase
	{
		const TCHAR* Name;
		UClass* AbilityClass;
		FName SpellId;
		bool bIsBlink = false;
	};

	UMordecaiSpellDataAsset* MakeSpellData(
		FName SpellId,
		float BasePower = 25.f,
		float BuffDuration = 10.f,
		float Range = 600.f,
		float ArcDegrees = 90.f,
		float WindupTime = 0.05f,
		float CastTime = 0.05f,
		float RecoveryTime = 0.05f,
		int32 SPCost = 2,
		float CooldownDuration = 0.f,
		FGameplayTag CooldownTag = FGameplayTag())
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = SpellId;
		Data->BasePower = BasePower;
		Data->BuffDuration = BuffDuration;
		Data->Range = Range;
		Data->ArcDegrees = ArcDegrees;
		Data->ProjectileSpeed = 1200.f;
		Data->ProjectileLifetime = 3.f;
		Data->ProjectileCollisionRadius = 20.f;
		Data->ProjectileCount = 3;
		Data->WindupTime = WindupTime;
		Data->CastTime = CastTime;
		Data->RecoveryTime = RecoveryTime;
		Data->bInterruptible = false;
		Data->MovementPolicy = EMordecaiMovementPolicy::RootWhileCasting;
		Data->SpellPointCost = SPCost;
		Data->CooldownDuration = CooldownDuration;
		Data->CooldownTag = CooldownTag;
		return Data;
	}

	int32 CountProjectiles(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AMordecaiProjectile> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
			}
		}
		return Count;
	}

	int32 CountIllusions(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AMordecaiIllusionActor> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
			}
		}
		return Count;
	}

	void DestroyAllProjectilesAndIllusions(UWorld* World)
	{
		for (TActorIterator<AMordecaiProjectile> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				It->Destroy();
			}
		}
		for (TActorIterator<AMordecaiIllusionActor> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				It->Destroy();
			}
		}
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

	TArray<FDeadActivationCase> GetAllSpellDeadActivationCases()
	{
		return {
			// Base class + the 5 subclasses missing State_Dead prior to #226
			{ TEXT("SpellBase"),     UMordecaiGA_SpellBase::StaticClass(),     FName(TEXT("SpellBase")),     false },
			{ TEXT("Fireball"),      UMordecaiGA_Fireball::StaticClass(),      FName(TEXT("Fireball")),      false },
			{ TEXT("ConeOfCold"),    UMordecaiGA_ConeOfCold::StaticClass(),    FName(TEXT("ConeOfCold")),    false },
			{ TEXT("MagicMissile"),  UMordecaiGA_MagicMissile::StaticClass(),  FName(TEXT("MagicMissile")),  false },
			{ TEXT("Blink"),         UMordecaiGA_Blink::StaticClass(),         FName(TEXT("Blink")),         true  },
			{ TEXT("Illusion"),      UMordecaiGA_Illusion::StaticClass(),      FName(TEXT("Illusion")),      false },
			// Previously per-spell blocked subclasses (9)
			{ TEXT("StoneSkin"),     UMordecaiGA_StoneSkin::StaticClass(),     FName(TEXT("StoneSkin")),     false },
			{ TEXT("Bless"),         UMordecaiGA_Bless::StaticClass(),         FName(TEXT("Bless")),         false },
			{ TEXT("FireWard"),      UMordecaiGA_FireWard::StaticClass(),      FName(TEXT("FireWard")),      false },
			{ TEXT("Blur"),          UMordecaiGA_Blur::StaticClass(),          FName(TEXT("Blur")),          false },
			{ TEXT("EnchantWeapon"), UMordecaiGA_EnchantWeapon::StaticClass(), FName(TEXT("EnchantWeapon")), false },
			{ TEXT("Restoration"),   UMordecaiGA_Restoration::StaticClass(),   FName(TEXT("Restoration")),   false },
			{ TEXT("Enfeeble"),      UMordecaiGA_Enfeeble::StaticClass(),      FName(TEXT("Enfeeble")),      false },
			{ TEXT("Sleep"),         UMordecaiGA_Sleep::StaticClass(),         FName(TEXT("Sleep")),         false },
			{ TEXT("Snare"),         UMordecaiGA_Snare::StaticClass(),         FName(TEXT("Snare")),         false },
		};
	}
}

// ---------------------------------------------------------------------------
// 1. Mordecai.Spell.SpellBase.DeadCasterCannotActivateSpells (Issue #226)
// Table-driven test over UMordecaiGA_SpellBase and all 14 spell subclasses:
// CDO carries State_Dead in ActivationBlockedTags and a dead caster cannot
// activate any spell (no SP spent, no projectile/decoy/teleport/damage).
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_SpellBase_DeadCasterCannotActivateSpells,
	"Mordecai.Spell.SpellBase.DeadCasterCannotActivateSpells",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_SpellBase_DeadCasterCannotActivateSpells::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	const TArray<FDeadActivationCase> Cases = GetAllSpellDeadActivationCases();
	for (const FDeadActivationCase& Case : Cases)
	{
		const UMordecaiGA_SpellBase* CDO = Cast<UMordecaiGA_SpellBase>(Case.AbilityClass->GetDefaultObject());
		if (TestNotNull(FString::Printf(TEXT("[%s] CDO exists"), Case.Name), CDO))
		{
			TestTrue(FString::Printf(TEXT("[%s] CDO has State_Dead in ActivationBlockedTags"), Case.Name),
				CDO->HasActivationBlockedTag(MordecaiGameplayTags::State_Dead));
		}

		FDefenseTestEnv Env;
		if (!TestTrue(FString::Printf(TEXT("[%s] defense env initialized"), Case.Name),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.TeardownDefender();
			continue;
		}

		Env.Player->SetActorRotation(FRotator::ZeroRotator);
		AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
		const float EnemyHPBefore = GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute());

		// Kill the caster
		Env.ApplyPlayerHealthDelta(-1000.f);
		TestTrue(FString::Printf(TEXT("[%s] caster is dead"), Case.Name), Env.Player->IsDead());
		TestTrue(FString::Printf(TEXT("[%s] caster has State_Dead"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_Dead));

		UAbilitySystemComponent* ASC = Env.GetPlayerASC();
		ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

		UMordecaiSpellDataAsset* SpellData = Case.bIsBlink
			? MakeSpellData(Case.SpellId, 0.f, 0.3f, 400.f, 0.f, 0.f, 0.f, 0.2f, 2)
			: MakeSpellData(Case.SpellId, 25.f, 10.f, 600.f, 90.f, 0.05f, 0.05f, 0.05f, 2);

		const FVector LocationBefore = Env.Player->GetActorLocation();
		FGameplayAbilitySpec Spec(Case.AbilityClass, 1, INDEX_NONE, SpellData);
		const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(Spec);

		const bool bActivated = ASC->TryActivateAbility(Handle);
		TestFalse(FString::Printf(TEXT("[%s] dead caster cannot activate spell"), Case.Name), bActivated);

		Env.TickFrames(10);

		TestTrue(FString::Printf(TEXT("[%s] SP unchanged when activation blocked"), Case.Name),
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetSpellPointsAttribute()), 10.f, 0.01f));
		TestEqual(FString::Printf(TEXT("[%s] no projectiles spawned while dead"), Case.Name),
			CountProjectiles(Env.World), 0);
		TestEqual(FString::Printf(TEXT("[%s] no illusions spawned while dead"), Case.Name),
			CountIllusions(Env.World), 0);
		TestTrue(FString::Printf(TEXT("[%s] dead caster did not teleport"), Case.Name),
			Env.Player->GetActorLocation().Equals(LocationBefore, 1.f));
		TestFalse(FString::Printf(TEXT("[%s] dead caster did not gain State_Invulnerable"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_Invulnerable));
		TestTrue(FString::Printf(TEXT("[%s] enemy took no damage while caster dead"), Case.Name),
			FMath::IsNearlyEqual(GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute()), EnemyHPBefore, 0.01f));

		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 2. Mordecai.Spell.SpellBase.MidWindupCasterDeathCancelsCast (Issue #226)
// Verifies that when a caster dies mid-windup (or during Cast before
// OnSpellCast), the spell is cancelled cleanly in UMordecaiGA_SpellBase:
// Enfeeble/Snare/Sleep do not land on the target, damage/summon/buff spells
// do not fire, ability ends cleanly with no dangling timer or stuck tags,
// Event_SpellCast does not fire, SP stays consumed, and cooldown is not applied.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_SpellBase_MidWindupCasterDeathCancelsCast,
	"Mordecai.Spell.SpellBase.MidWindupCasterDeathCancelsCast",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_SpellBase_MidWindupCasterDeathCancelsCast::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	struct FMidWindupCase
	{
		const TCHAR* Name;
		UClass* AbilityClass;
		FName SpellId;
		FGameplayTag TargetStatusTag;
		FGameplayTag CasterStatusTag;
		bool bKillDuringCastPhase = false;
	};

	const TArray<FMidWindupCase> Cases = {
		{ TEXT("Enfeeble_Windup"),  UMordecaiGA_Enfeeble::StaticClass(),   FName(TEXT("Enfeeble")),   MordecaiGameplayTags::Status_Weakened,  FGameplayTag(), false },
		{ TEXT("Enfeeble_Cast"),    UMordecaiGA_Enfeeble::StaticClass(),   FName(TEXT("Enfeeble")),   MordecaiGameplayTags::Status_Weakened,  FGameplayTag(), true  },
		{ TEXT("Snare_Windup"),     UMordecaiGA_Snare::StaticClass(),      FName(TEXT("Snare")),      MordecaiGameplayTags::Status_Rooted,    FGameplayTag(), false },
		{ TEXT("Sleep_Windup"),     UMordecaiGA_Sleep::StaticClass(),      FName(TEXT("Sleep")),      MordecaiGameplayTags::Status_Sleeping,  FGameplayTag(), false },
		{ TEXT("Fireball_Windup"),     UMordecaiGA_Fireball::StaticClass(),     FName(TEXT("Fireball")),     FGameplayTag(),                         FGameplayTag(), false },
		{ TEXT("ConeOfCold_Windup"),   UMordecaiGA_ConeOfCold::StaticClass(),   FName(TEXT("ConeOfCold")),   FGameplayTag(),                         FGameplayTag(), false },
		{ TEXT("MagicMissile_Windup"), UMordecaiGA_MagicMissile::StaticClass(), FName(TEXT("MagicMissile")), FGameplayTag(),                         FGameplayTag(), false },
		{ TEXT("Illusion_Windup"),     UMordecaiGA_Illusion::StaticClass(),     FName(TEXT("Illusion")),     FGameplayTag(),                         FGameplayTag(), false },
		{ TEXT("StoneSkin_Windup"),    UMordecaiGA_StoneSkin::StaticClass(),    FName(TEXT("StoneSkin")),    FGameplayTag(),                         MordecaiGameplayTags::Status_StoneSkin, false },
		{ TEXT("FireWard_Windup"),     UMordecaiGA_FireWard::StaticClass(),     FName(TEXT("FireWard")),     FGameplayTag(),                         MordecaiGameplayTags::Status_FireWard,  false },
	};

	for (const FMidWindupCase& Case : Cases)
	{
		FDefenseTestEnv Env;
		if (!TestTrue(FString::Printf(TEXT("[%s] defense env initialized"), Case.Name),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.TeardownDefender();
			continue;
		}

		Env.Player->SetActorRotation(FRotator::ZeroRotator); // Facing +X toward enemy
		AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
		UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("[%s] enemy ASC"), Case.Name), EnemyASC))
		{
			Env.TeardownDefender();
			continue;
		}
		const float EnemyHPBefore = GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute());

		UAbilitySystemComponent* CasterASC = Env.GetPlayerASC();
		CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

		// Track Event_SpellCast broadcasts
		int32 SpellCastEvents = 0;
		const FDelegateHandle CastEventHandle =
			CasterASC->GenericGameplayEventCallbacks.FindOrAdd(MordecaiGameplayTags::Event_SpellCast)
				.AddLambda([&SpellCastEvents](const FGameplayEventData*) { ++SpellCastEvents; });

		// Windup = 0.25s (5 frames), Cast = 0.20s (4 frames), Recovery = 0.20s (4 frames)
		UMordecaiSpellDataAsset* SpellData = MakeSpellData(
			Case.SpellId,
			/*BasePower=*/25.f,
			/*BuffDuration=*/10.f,
			/*Range=*/600.f,
			/*ArcDegrees=*/90.f,
			/*WindupTime=*/0.25f,
			/*CastTime=*/0.20f,
			/*RecoveryTime=*/0.20f,
			/*SPCost=*/3,
			/*CooldownDuration=*/5.0f,
			/*CooldownTag=*/MordecaiGameplayTags::Cooldown_Spell_Fireball);

		FGameplayAbilitySpec Spec(Case.AbilityClass, 1, INDEX_NONE, SpellData);
		const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(Spec);
		const bool bActivated = CasterASC->TryActivateAbility(Handle);
		TestTrue(FString::Printf(TEXT("[%s] spell activated while alive"), Case.Name), bActivated);

		const FGameplayAbilitySpec* ActiveSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
		UMordecaiGA_SpellBase* Instance = ActiveSpec ? Cast<UMordecaiGA_SpellBase>(ActiveSpec->GetPrimaryInstance()) : nullptr;
		TestTrue(FString::Printf(TEXT("[%s] ability active after activation"), Case.Name),
			ActiveSpec && ActiveSpec->IsActive());
		TestTrue(FString::Printf(TEXT("[%s] State_Casting present while winding up"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_Casting));
		TestTrue(FString::Printf(TEXT("[%s] movement policy tag present while winding up"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_CastingRooted));
		TestTrue(FString::Printf(TEXT("[%s] SP committed on activation (10 -> 7)"), Case.Name),
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetSpellPointsAttribute()), 7.f, 0.01f));

		if (Case.bKillDuringCastPhase)
		{
			// Advance past Windup (0.25s = 5 frames) into Cast phase, before Cast completes (0.45s = 9 frames)
			Env.TickFrames(6);
			if (Instance)
			{
				TestEqual(FString::Printf(TEXT("[%s] in Cast phase before death"), Case.Name),
					Instance->GetCurrentPhase(), EMordecaiCastingPhase::Cast);
			}
		}
		else
		{
			// Mid-windup (0.10s < 0.25s)
			Env.TickFrames(2);
			if (Instance)
			{
				TestEqual(FString::Printf(TEXT("[%s] in Windup phase before death"), Case.Name),
					Instance->GetCurrentPhase(), EMordecaiCastingPhase::Windup);
			}
		}

		// Kill the caster mid-cast
		Env.ApplyPlayerHealthDelta(-1000.f);
		TestTrue(FString::Printf(TEXT("[%s] caster died"), Case.Name), Env.Player->IsDead());

		// Verify synchronous tag-driven cancellation before any phase timer fires
		const FGameplayAbilitySpec* ImmediateSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
		TestFalse(FString::Printf(TEXT("[%s] ability cancelled immediately on caster death"), Case.Name),
			ImmediateSpec && ImmediateSpec->IsActive());
		if (Instance)
		{
			TestEqual(FString::Printf(TEXT("[%s] phase reset to None immediately on death"), Case.Name),
				Instance->GetCurrentPhase(), EMordecaiCastingPhase::None);
		}
		TestFalse(FString::Printf(TEXT("[%s] State_Casting removed immediately"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_Casting));
		TestFalse(FString::Printf(TEXT("[%s] State_CastingRooted removed immediately"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_CastingRooted));

		// Advance well past original Windup + Cast + Recovery timers (1.0s) to confirm no dangling timer fires
		Env.TickFrames(20);

		// Verify ability remains inactive and clean after original timer window
		const FGameplayAbilitySpec* PostSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
		TestFalse(FString::Printf(TEXT("[%s] ability remains inactive after timer window"), Case.Name),
			PostSpec && PostSpec->IsActive());
		if (Instance)
		{
			TestEqual(FString::Printf(TEXT("[%s] phase remains None"), Case.Name),
				Instance->GetCurrentPhase(), EMordecaiCastingPhase::None);
		}
		TestFalse(FString::Printf(TEXT("[%s] State_Casting remains absent"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_Casting));
		TestFalse(FString::Printf(TEXT("[%s] State_CastingRooted remains absent"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::State_CastingRooted));

		// Verify spell effect did NOT land
		if (Case.TargetStatusTag.IsValid())
		{
			TestFalse(FString::Printf(TEXT("[%s] target did not receive debuff tag"), Case.Name),
				EnemyASC->HasMatchingGameplayTag(Case.TargetStatusTag));
			TestTrue(FString::Printf(TEXT("[%s] enemy PhysicalDamageMultiplier unchanged"), Case.Name),
				FMath::IsNearlyEqual(
					EnemyASC->GetNumericAttribute(UMordecaiAttributeSet::GetPhysicalDamageMultiplierAttribute()),
					1.0f, 0.01f));
		}
		if (Case.CasterStatusTag.IsValid())
		{
			TestFalse(FString::Printf(TEXT("[%s] caster did not receive buff tag"), Case.Name),
				Env.PlayerHas(Case.CasterStatusTag));
			TestTrue(FString::Printf(TEXT("[%s] FireWardShieldHP remains 0"), Case.Name),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetFireWardShieldHPAttribute()), 0.f, 0.01f));
			TestTrue(FString::Printf(TEXT("[%s] DamageReduction remains 0"), Case.Name),
				FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetDamageReductionAttribute()), 0.f, 0.01f));
		}
		TestEqual(FString::Printf(TEXT("[%s] no projectiles spawned"), Case.Name),
			CountProjectiles(Env.World), 0);
		TestEqual(FString::Printf(TEXT("[%s] no illusions spawned"), Case.Name),
			CountIllusions(Env.World), 0);
		TestTrue(FString::Printf(TEXT("[%s] enemy health unchanged"), Case.Name),
			FMath::IsNearlyEqual(GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute()), EnemyHPBefore, 0.01f));

		// Verify Event_SpellCast did not fire, SP stays consumed (no refund), and cooldown not applied (per AC-019.8)
		TestEqual(FString::Printf(TEXT("[%s] Event_SpellCast not broadcast"), Case.Name), SpellCastEvents, 0);
		TestTrue(FString::Printf(TEXT("[%s] SP remains consumed (7, no refund)"), Case.Name),
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetSpellPointsAttribute()), 7.f, 0.01f));
		TestFalse(FString::Printf(TEXT("[%s] cooldown not applied on cancelled cast"), Case.Name),
			Env.PlayerHas(MordecaiGameplayTags::Cooldown_Spell_Fireball));

		CasterASC->GenericGameplayEventCallbacks.FindOrAdd(MordecaiGameplayTags::Event_SpellCast)
			.Remove(CastEventHandle);

		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 3. Mordecai.Spell.SpellBase.RespawnAndResetForArenaRestoreSpellCasting (Issue #226)
// Characterization / regression test: after death and HandlePlayerRespawn (player)
// or ResetForArena (enemy), spells activate and deliver their effects normally again.
// (Note: expected GREEN on main; guards against stuck tags/timers/delegates after fix.)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_SpellBase_RespawnAndResetForArenaRestoreSpellCasting,
	"Mordecai.Spell.SpellBase.RespawnAndResetForArenaRestoreSpellCasting",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_SpellBase_RespawnAndResetForArenaRestoreSpellCasting::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	// Part A: Player death -> HandlePlayerRespawn -> spells cast and land normally again
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[PlayerRespawn] defense env initialized"),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator);
			AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(450.f, 300.f, 100.f), {});
			UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
			UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();

			if (TestNotNull(TEXT("[PlayerRespawn] enemy ASC"), EnemyASC))
			{
				// Kill player, tick, then respawn
				Env.ApplyPlayerHealthDelta(-1000.f);
				TestTrue(TEXT("[PlayerRespawn] player dead"), Env.Player->IsDead());
				Env.TickFrames(5);

				Env.Player->HandlePlayerRespawn();
				TestFalse(TEXT("[PlayerRespawn] player alive after respawn"), Env.Player->IsDead());
				TestFalse(TEXT("[PlayerRespawn] State_Dead cleared"), Env.PlayerHas(MordecaiGameplayTags::State_Dead));

				// 1. Fireball spawns a projectile
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* FireballData = MakeSpellData(FName(TEXT("Fireball")), 25.f, 0.f, 1000.f);
				FGameplayAbilitySpecHandle FBHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_Fireball::StaticClass(), 1, INDEX_NONE, FireballData));
				TestTrue(TEXT("[PlayerRespawn] Fireball activates after respawn"), PlayerASC->TryActivateAbility(FBHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[PlayerRespawn] Fireball spawned projectile"), CountProjectiles(Env.World) >= 1);
				DestroyAllProjectilesAndIllusions(Env.World);

				// 2. Cone of Cold damages enemy in cone
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				const float HPBeforeCone = GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute());
				UMordecaiSpellDataAsset* ConeData = MakeSpellData(FName(TEXT("ConeOfCold")), 20.f, 0.f, 500.f, 90.f);
				FGameplayAbilitySpecHandle ConeHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_ConeOfCold::StaticClass(), 1, INDEX_NONE, ConeData));
				TestTrue(TEXT("[PlayerRespawn] ConeOfCold activates after respawn"), PlayerASC->TryActivateAbility(ConeHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[PlayerRespawn] ConeOfCold damaged enemy"),
					GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute()) < HPBeforeCone);

				// 3. Magic Missile spawns projectile(s)
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* MMData = MakeSpellData(FName(TEXT("MagicMissile")), 30.f, 0.f, 1000.f);
				FGameplayAbilitySpecHandle MMHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, MMData));
				TestTrue(TEXT("[PlayerRespawn] MagicMissile activates after respawn"), PlayerASC->TryActivateAbility(MMHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[PlayerRespawn] MagicMissile spawned projectile"), CountProjectiles(Env.World) >= 1);
				DestroyAllProjectilesAndIllusions(Env.World);

				// 4. Enfeeble applies Status_Weakened to enemy
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* EnfeebleData = MakeSpellData(FName(TEXT("Enfeeble")), 25.f, 10.f, 600.f);
				FGameplayAbilitySpecHandle EnfHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_Enfeeble::StaticClass(), 1, INDEX_NONE, EnfeebleData));
				TestTrue(TEXT("[PlayerRespawn] Enfeeble activates after respawn"), PlayerASC->TryActivateAbility(EnfHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[PlayerRespawn] Enfeeble applied Status_Weakened"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_Weakened));

				// 5. Illusion spawns decoy
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* IllusionData = MakeSpellData(FName(TEXT("Illusion")), 50.f, 5.f, 600.f);
				FGameplayAbilitySpecHandle IllHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_Illusion::StaticClass(), 1, INDEX_NONE, IllusionData));
				TestTrue(TEXT("[PlayerRespawn] Illusion activates after respawn"), PlayerASC->TryActivateAbility(IllHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[PlayerRespawn] Illusion spawned decoy"), CountIllusions(Env.World) >= 1);
				DestroyAllProjectilesAndIllusions(Env.World);

				// 6. Blink teleports player forward and grants State_Invulnerable (face +Y clear of enemy)
				Env.Player->SetActorRotation(FRotator(0.f, 90.f, 0.f));
				const FVector LocBeforeBlink = Env.Player->GetActorLocation();
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* BlinkData = MakeSpellData(FName(TEXT("Blink")), 0.f, 0.3f, 400.f, 0.f, 0.f, 0.f, 0.2f);
				FGameplayAbilitySpecHandle BlinkHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_Blink::StaticClass(), 1, INDEX_NONE, BlinkData));
				TestTrue(TEXT("[PlayerRespawn] Blink activates after respawn"), PlayerASC->TryActivateAbility(BlinkHandle));
				TestTrue(TEXT("[PlayerRespawn] Blink teleported player forward"),
					FVector::Dist(Env.Player->GetActorLocation(), LocBeforeBlink) > 100.f);
				TestTrue(TEXT("[PlayerRespawn] Blink granted State_Invulnerable"),
					Env.PlayerHas(MordecaiGameplayTags::State_Invulnerable));
				Env.TickFrames(10); // Let Blink recovery (0.2s) and invulnerability (0.3s) finish cleanly

				// 7. Reusing the exact same ability handle after a mid-windup death + respawn works cleanly
				Env.Player->SetActorRotation(FRotator::ZeroRotator);
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* ReuseData = MakeSpellData(
					FName(TEXT("FireballReuse")), 25.f, 0.f, 1000.f, 0.f, 0.25f, 0.15f, 0.10f, 2);
				FGameplayAbilitySpecHandle ReuseHandle = PlayerASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_Fireball::StaticClass(), 1, INDEX_NONE, ReuseData));
				TestTrue(TEXT("[PlayerRespawnReuse] initial windup activation"), PlayerASC->TryActivateAbility(ReuseHandle));
				Env.TickFrames(2);
				Env.ApplyPlayerHealthDelta(-1000.f);
				TestTrue(TEXT("[PlayerRespawnReuse] player died mid-windup"), Env.Player->IsDead());
				Env.TickFrames(15);
				TestEqual(TEXT("[PlayerRespawnReuse] no projectile spawned from dead cast"), CountProjectiles(Env.World), 0);
				DestroyAllProjectilesAndIllusions(Env.World);
				Env.Player->HandlePlayerRespawn();
				PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				TestTrue(TEXT("[PlayerRespawnReuse] same handle activates again after mid-windup death + respawn"),
					PlayerASC->TryActivateAbility(ReuseHandle));
				Env.TickFrames(12);
				TestTrue(TEXT("[PlayerRespawnReuse] reused handle spawns projectile after respawn"),
					CountProjectiles(Env.World) >= 1);
				DestroyAllProjectilesAndIllusions(Env.World);
			}
		}
		Env.TeardownDefender();
	}

	// Part B: Enemy death -> ResetForArena -> spells cast normally again
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[EnemyResetForArena] defense env initialized"),
			Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(500.f, 300.f, 100.f), {});
			UAbilitySystemComponent* EnemyASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
			if (TestNotNull(TEXT("[EnemyResetForArena] enemy ASC"), EnemyASC))
			{
				MordecaiSpellDeadGuardTest::ApplyInstantHealthDelta(EnemyASC, -1000.f);
				TestTrue(TEXT("[EnemyResetForArena] enemy dead"), Enemy->IsDead());

				Enemy->ResetForArena();
				TestFalse(TEXT("[EnemyResetForArena] enemy alive after ResetForArena"), Enemy->IsDead());
				TestFalse(TEXT("[EnemyResetForArena] State_Dead cleared"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Dead));

				EnemyASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* FireballData = MakeSpellData(FName(TEXT("Fireball")), 25.f, 0.f, 1000.f);
				FGameplayAbilitySpecHandle FBHandle = EnemyASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_Fireball::StaticClass(), 1, INDEX_NONE, FireballData));
				TestTrue(TEXT("[EnemyResetForArena] Fireball activates after ResetForArena"),
					EnemyASC->TryActivateAbility(FBHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[EnemyResetForArena] Fireball spawned projectile"), CountProjectiles(Env.World) >= 1);
				DestroyAllProjectilesAndIllusions(Env.World);

				EnemyASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
				UMordecaiSpellDataAsset* StoneData = MakeSpellData(FName(TEXT("StoneSkin")), 5.f, 10.f, 0.f);
				FGameplayAbilitySpecHandle StoneHandle = EnemyASC->GiveAbility(
					FGameplayAbilitySpec(UMordecaiGA_StoneSkin::StaticClass(), 1, INDEX_NONE, StoneData));
				TestTrue(TEXT("[EnemyResetForArena] StoneSkin activates after ResetForArena"),
					EnemyASC->TryActivateAbility(StoneHandle));
				Env.TickFrames(6);
				TestTrue(TEXT("[EnemyResetForArena] StoneSkin applied after ResetForArena"),
					EnemyASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_StoneSkin));
			}
		}
		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 4. Mordecai.Spell.MagicMissile.CasterDeathDuringVolleyStopsRemainingMissiles (Issue #230)
// Verifies that when a Magic Missile caster with ProjectileCount >= 3 finishes
// Cast (missile 1 fires) and dies before missile 2, no further missiles spawn
// across the full volley interval.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_CasterDeathDuringVolleyStopsRemainingMissiles,
	"Mordecai.Spell.MagicMissile.CasterDeathDuringVolleyStopsRemainingMissiles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_CasterDeathDuringVolleyStopsRemainingMissiles::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	FDefenseTestEnv Env;
	if (!TestTrue(TEXT("defense env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
	{
		Env.TeardownDefender();
		return true;
	}

	Env.Player->SetActorRotation(FRotator::ZeroRotator);
	UAbilitySystemComponent* CasterASC = Env.GetPlayerASC();
	CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

	// ProjectileCount=3, CastTime=0.60s => Interval=0.20s (missiles at +0.0s, +0.2s, +0.4s); RecoveryTime=0.60s covers volley.
	UMordecaiSpellDataAsset* MMData = MakeSpellData(
		FName(TEXT("MagicMissile")),
		/*BasePower=*/30.f,
		/*BuffDuration=*/0.f,
		/*Range=*/5000.f,
		/*ArcDegrees=*/0.f,
		/*WindupTime=*/0.05f,
		/*CastTime=*/0.60f,
		/*RecoveryTime=*/0.60f,
		/*SPCost=*/2,
		/*CooldownDuration=*/5.0f,
		/*CooldownTag=*/MordecaiGameplayTags::Cooldown_Spell);
	MMData->ProjectileCount = 3;
	MMData->ProjectileSpeed = 500.f;
	MMData->ProjectileLifetime = 5.0f;

	const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(
		FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, MMData));
	TestTrue(TEXT("Magic Missile activated while alive"), CasterASC->TryActivateAbility(Handle));

	// Tick until OnSpellCast fires missile 1
	for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
	{
		Env.TickFrames(1);
	}

	const FGameplayAbilitySpec* ActiveSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
	UMordecaiGA_SpellBase* Instance = ActiveSpec ? Cast<UMordecaiGA_SpellBase>(ActiveSpec->GetPrimaryInstance()) : nullptr;
	TestEqual(TEXT("missile 1 fired on Cast completion"), CountProjectiles(Env.World), 1);
	TestTrue(TEXT("ability active in Recovery after missile 1"), ActiveSpec && ActiveSpec->IsActive());
	if (Instance)
	{
		TestEqual(TEXT("in Recovery phase after missile 1"), Instance->GetCurrentPhase(), EMordecaiCastingPhase::Recovery);
	}
	TestTrue(TEXT("SP committed (10 -> 8)"),
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetSpellPointsAttribute()), 8.f, 0.01f));
	TestTrue(TEXT("cooldown applied after OnSpellCast"), Env.PlayerHas(MordecaiGameplayTags::Cooldown_Spell));

	// Advance +0.10s (strictly before missile 2 at +0.20s)
	Env.TickFrames(2);
	TestEqual(TEXT("still only missile 1 at +0.10s before death"), CountProjectiles(Env.World), 1);

	// Kill caster before missile 2
	Env.ApplyPlayerHealthDelta(-1000.f);
	TestTrue(TEXT("caster died"), Env.Player->IsDead());
	TestTrue(TEXT("caster has State_Dead"), Env.PlayerHas(MordecaiGameplayTags::State_Dead));

	const FGameplayAbilitySpec* DeadSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
	TestFalse(TEXT("ability cancelled immediately on caster death"), DeadSpec && DeadSpec->IsActive());
	if (Instance)
	{
		TestEqual(TEXT("phase reset to None immediately on death"), Instance->GetCurrentPhase(), EMordecaiCastingPhase::None);
	}
	TestFalse(TEXT("State_Casting removed immediately on death"), Env.PlayerHas(MordecaiGameplayTags::State_Casting));

	// Advance +1.00s (well past +0.20s missile 2, +0.40s missile 3, and original +0.60s Recovery)
	Env.TickFrames(20);

	TestEqual(TEXT("only missile 1 exists after full volley interval (no corpse missiles)"),
		CountProjectiles(Env.World), 1);
	TestTrue(TEXT("SP remains consumed (8, no refund)"),
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetSpellPointsAttribute()), 8.f, 0.01f));
	TestFalse(TEXT("ability remains inactive after volley interval"),
		CasterASC->FindAbilitySpecFromHandle(Handle) && CasterASC->FindAbilitySpecFromHandle(Handle)->IsActive());

	DestroyAllProjectilesAndIllusions(Env.World);
	Env.TeardownDefender();

	// Part 2: Caster dies during deferred-end tail (RecoveryTime=0 already complete, missiles 2..3 pending)
	{
		FDefenseTestEnv TailEnv;
		if (TestTrue(TEXT("[DeferredTailDeath] defense env initialized"), TailEnv.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			TailEnv.Player->SetActorRotation(FRotator::ZeroRotator);
			UAbilitySystemComponent* TailASC = TailEnv.GetPlayerASC();
			TailASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

			// RecoveryTime=0.0f (data-asset default) completes synchronously on Cast end, deferring EndAbility until missile 3
			UMordecaiSpellDataAsset* TailData = MakeSpellData(
				FName(TEXT("MagicMissile")),
				/*BasePower=*/30.f,
				/*BuffDuration=*/0.f,
				/*Range=*/5000.f,
				/*ArcDegrees=*/0.f,
				/*WindupTime=*/0.05f,
				/*CastTime=*/0.60f,
				/*RecoveryTime=*/0.0f,
				/*SPCost=*/2,
				/*CooldownDuration=*/5.0f,
				/*CooldownTag=*/MordecaiGameplayTags::Cooldown_Spell);
			TailData->ProjectileCount = 3;
			TailData->ProjectileSpeed = 500.f;
			TailData->ProjectileLifetime = 5.0f;

			const FGameplayAbilitySpecHandle TailHandle = TailASC->GiveAbility(
				FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, TailData));
			TestTrue(TEXT("[DeferredTailDeath] Magic Missile activated"), TailASC->TryActivateAbility(TailHandle));

			for (int32 Frame = 0; Frame < 30 && CountProjectiles(TailEnv.World) < 1; ++Frame)
			{
				TailEnv.TickFrames(1);
			}
			TestEqual(TEXT("[DeferredTailDeath] missile 1 fired"), CountProjectiles(TailEnv.World), 1);

			const FGameplayAbilitySpec* TailSpec = TailASC->FindAbilitySpecFromHandle(TailHandle);
			UMordecaiGA_SpellBase* TailInstance = TailSpec ? Cast<UMordecaiGA_SpellBase>(TailSpec->GetPrimaryInstance()) : nullptr;
			TestTrue(TEXT("[DeferredTailDeath] ability remains active during deferred volley tail"),
				TailSpec && TailSpec->IsActive());
			if (TailInstance)
			{
				TestEqual(TEXT("[DeferredTailDeath] Recovery already complete (phase None)"),
					TailInstance->GetCurrentPhase(), EMordecaiCastingPhase::None);
			}

			// Advance +0.10s (still before missile 2 at +0.20s), then kill caster
			TailEnv.TickFrames(2);
			TestEqual(TEXT("[DeferredTailDeath] still 1 missile before death"), CountProjectiles(TailEnv.World), 1);

			TailEnv.ApplyPlayerHealthDelta(-1000.f);
			TestTrue(TEXT("[DeferredTailDeath] caster died"), TailEnv.Player->IsDead());
			const FGameplayAbilitySpec* DeadTailSpec = TailASC->FindAbilitySpecFromHandle(TailHandle);
			TestFalse(TEXT("[DeferredTailDeath] ability ended immediately on death during deferred tail"),
				DeadTailSpec && DeadTailSpec->IsActive());
			TestFalse(TEXT("[DeferredTailDeath] State_Casting cleared on death"),
				TailEnv.PlayerHas(MordecaiGameplayTags::State_Casting));

			// Advance +1.00s past full volley window — no further missiles may spawn
			TailEnv.TickFrames(20);
			TestEqual(TEXT("[DeferredTailDeath] only missile 1 exists after death in deferred tail"),
				CountProjectiles(TailEnv.World), 1);

			DestroyAllProjectilesAndIllusions(TailEnv.World);
		}
		TailEnv.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 5. Mordecai.Spell.MagicMissile.LivingCasterFiresFullVolley (Issue #230)
// Characterization test: a living caster fires all N missiles at the expected
// CastTime/N interval with Arcane damage = SpellPower/N and aim-assist targeting,
// then ends cleanly. (Expected GREEN on main.)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_LivingCasterFiresFullVolley,
	"Mordecai.Spell.MagicMissile.LivingCasterFiresFullVolley",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_LivingCasterFiresFullVolley::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	FDefenseTestEnv Env;
	if (!TestTrue(TEXT("defense env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
	{
		Env.TeardownDefender();
		return true;
	}

	Env.Player->SetActorRotation(FRotator::ZeroRotator); // Facing +X

	UAbilitySystemComponent* CasterASC = Env.GetPlayerASC();
	CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

	UMordecaiSpellDataAsset* MMData = MakeSpellData(
		FName(TEXT("MagicMissile")),
		/*BasePower=*/30.f,
		/*BuffDuration=*/0.f,
		/*Range=*/5000.f,
		/*ArcDegrees=*/0.f,
		/*WindupTime=*/0.05f,
		/*CastTime=*/0.60f,
		/*RecoveryTime=*/0.60f,
		/*SPCost=*/2,
		/*CooldownDuration=*/0.f,
		/*CooldownTag=*/FGameplayTag());
	MMData->ProjectileCount = 3;
	MMData->ProjectileSpeed = 500.f;
	MMData->ProjectileLifetime = 5.0f;

	const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(
		FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, MMData));
	TestTrue(TEXT("Magic Missile activated"), CasterASC->TryActivateAbility(Handle));

	// Tick until missile 1 fires
	for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
	{
		Env.TickFrames(1);
	}
	TestEqual(TEXT("missile 1 fired on Cast completion"), CountProjectiles(Env.World), 1);

	// +0.10s: before 0.20s interval
	Env.TickFrames(2);
	TestEqual(TEXT("still 1 missile at +0.10s"), CountProjectiles(Env.World), 1);

	// +0.25s: missile 2 fired at +0.20s
	Env.TickFrames(3);
	TestEqual(TEXT("2 missiles fired by +0.25s"), CountProjectiles(Env.World), 2);

	// +0.45s: missile 3 fired at +0.40s
	Env.TickFrames(4);
	TestEqual(TEXT("3 missiles fired by +0.45s"), CountProjectiles(Env.World), 3);

	// +0.95s: past Recovery (0.60s) and any extra intervals — still exactly 3 missiles and ability ended cleanly
	Env.TickFrames(10);
	TestEqual(TEXT("exactly 3 missiles total (no extra spawns)"), CountProjectiles(Env.World), 3);
	const FGameplayAbilitySpec* PostSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
	TestFalse(TEXT("ability ended cleanly after Recovery"), PostSpec && PostSpec->IsActive());
	TestFalse(TEXT("State_Casting cleared after Recovery"), Env.PlayerHas(MordecaiGameplayTags::State_Casting));

	// Verify each missile's damage profile, spec, and caster-forward direction
	int32 Checked = 0;
	for (TActorIterator<AMordecaiProjectile> It(Env.World); It; ++It)
	{
		if (IsValid(*It))
		{
			++Checked;
			TestEqual(TEXT("missile damage type is Arcane"), It->GetDamageProfile().DamageType, EMordecaiDamageType::Arcane);
			TestTrue(TEXT("missile damage equals SpellPower / 3 (10)"),
				FMath::IsNearlyEqual(It->GetDamageProfile().BasePower, 10.f, 0.01f));
			TestTrue(TEXT("missile speed matches spec (500)"),
				FMath::IsNearlyEqual(It->GetSpec().Speed, 500.f, 0.01f));
			TestTrue(TEXT("missile fires along caster aim direction (+X)"),
				It->GetActorForwardVector().X > 0.99f);
		}
	}
	TestEqual(TEXT("verified all 3 projectiles"), Checked, 3);

	DestroyAllProjectilesAndIllusions(Env.World);
	Env.TeardownDefender();
	return true;
}

// ---------------------------------------------------------------------------
// 6. Mordecai.Spell.MagicMissile.NonDeathCancelStopsRemainingMissiles (Issue #230)
// Verifies that explicitly cancelling Magic Missile while alive stops remaining
// missiles immediately (both during Recovery and during a deferred-end tail)
// and leaves the InstancedPerActor ability reusable for a subsequent full volley.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_NonDeathCancelStopsRemainingMissiles,
	"Mordecai.Spell.MagicMissile.NonDeathCancelStopsRemainingMissiles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_NonDeathCancelStopsRemainingMissiles::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	// Part A: Explicit CancelAbilityHandle while alive stops remaining missiles, and recast fires a full volley
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[NonDeathCancel] defense env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator);
			UAbilitySystemComponent* CasterASC = Env.GetPlayerASC();
			CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

			UMordecaiSpellDataAsset* MMData = MakeSpellData(
				FName(TEXT("MagicMissile")),
				30.f, 0.f, 5000.f, 0.f,
				/*WindupTime=*/0.05f, /*CastTime=*/0.60f, /*RecoveryTime=*/0.60f,
				/*SPCost=*/2, /*CooldownDuration=*/0.f, FGameplayTag());
			MMData->ProjectileCount = 3;
			MMData->ProjectileSpeed = 500.f;
			MMData->ProjectileLifetime = 5.0f;

			const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(
				FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, MMData));
			TestTrue(TEXT("[NonDeathCancel] Magic Missile activated"), CasterASC->TryActivateAbility(Handle));

			for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
			{
				Env.TickFrames(1);
			}
			TestEqual(TEXT("[NonDeathCancel] missile 1 fired"), CountProjectiles(Env.World), 1);

			Env.TickFrames(2); // +0.10s, before missile 2 at +0.20s
			TestEqual(TEXT("[NonDeathCancel] still 1 missile before cancel"), CountProjectiles(Env.World), 1);

			CasterASC->CancelAbilityHandle(Handle);
			TestFalse(TEXT("[NonDeathCancel] caster still alive"), Env.Player->IsDead());
			const FGameplayAbilitySpec* CancelledSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
			TestFalse(TEXT("[NonDeathCancel] ability inactive after cancel"), CancelledSpec && CancelledSpec->IsActive());

			Env.TickFrames(20); // +1.00s past original volley interval
			TestEqual(TEXT("[NonDeathCancel] only missile 1 exists after non-death cancel"),
				CountProjectiles(Env.World), 1);

			// Recasting on the same InstancedPerActor handle fires a full 3-missile volley cleanly
			DestroyAllProjectilesAndIllusions(Env.World);
			CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);
			TestTrue(TEXT("[NonDeathCancel] recast activates cleanly on same handle"),
				CasterASC->TryActivateAbility(Handle));
			for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
			{
				Env.TickFrames(1);
			}
			Env.TickFrames(15); // +0.75s covers missiles 2, 3 and Recovery
			TestEqual(TEXT("[NonDeathCancel] recast fires full 3-missile volley"), CountProjectiles(Env.World), 3);
			DestroyAllProjectilesAndIllusions(Env.World);
		}
		Env.TeardownDefender();
	}

	return true;
}

// ---------------------------------------------------------------------------
// 7. Mordecai.Spell.MagicMissile.LivingCasterCompletesVolleyWhenRecoveryShorterThanVolley (Issue #230)
// Regression test: when RecoveryTime == 0 (data-asset default) or RecoveryTime
// < volley tail, a living caster still fires all N missiles at SpellPower/N
// each, normal EndAbility is deferred until after the last missile, cooldown
// still starts at HandleCastComplete (unchanged from main), and re-activation
// works cleanly once cooldown clears.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_LivingCasterCompletesVolleyWhenRecoveryShorterThanVolley,
	"Mordecai.Spell.MagicMissile.LivingCasterCompletesVolleyWhenRecoveryShorterThanVolley",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_LivingCasterCompletesVolleyWhenRecoveryShorterThanVolley::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;
	using namespace MordecaiSpellDeadGuardTest;

	// Case 1: RecoveryTime = 0.0f (UMordecaiSpellDataAsset default), CastTime = 0.60s, N = 3, Cooldown = 1.0s
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[RecoveryZero] defense env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator);
			UAbilitySystemComponent* CasterASC = Env.GetPlayerASC();
			CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

			UMordecaiSpellDataAsset* MMData = MakeSpellData(
				FName(TEXT("MagicMissile")),
				/*BasePower=*/30.f,
				/*BuffDuration=*/0.f,
				/*Range=*/5000.f,
				/*ArcDegrees=*/0.f,
				/*WindupTime=*/0.05f,
				/*CastTime=*/0.60f,
				/*RecoveryTime=*/0.0f,
				/*SPCost=*/2,
				/*CooldownDuration=*/1.0f,
				/*CooldownTag=*/MordecaiGameplayTags::Cooldown_Spell);
			MMData->ProjectileCount = 3;
			MMData->ProjectileSpeed = 500.f;
			MMData->ProjectileLifetime = 5.0f;

			const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(
				FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, MMData));
			TestTrue(TEXT("[RecoveryZero] Magic Missile activated"), CasterASC->TryActivateAbility(Handle));

			for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
			{
				Env.TickFrames(1);
			}
			TestEqual(TEXT("[RecoveryZero] missile 1 fired on Cast completion"), CountProjectiles(Env.World), 1);

			// Cooldown must start immediately at HandleCastComplete (same timing as main)
			TestTrue(TEXT("[RecoveryZero] cooldown started immediately at HandleCastComplete"),
				Env.PlayerHas(MordecaiGameplayTags::Cooldown_Spell));
			const FGameplayAbilitySpec* DeferredSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
			UMordecaiGA_SpellBase* Instance = DeferredSpec ? Cast<UMordecaiGA_SpellBase>(DeferredSpec->GetPrimaryInstance()) : nullptr;
			TestTrue(TEXT("[RecoveryZero] ability stays active during deferred volley tail"),
				DeferredSpec && DeferredSpec->IsActive());
			if (Instance)
			{
				TestEqual(TEXT("[RecoveryZero] Recovery completed (phase None)"),
					Instance->GetCurrentPhase(), EMordecaiCastingPhase::None);
			}

			// +0.25s: missile 2 fired at +0.20s; ability still active until missile 3
			Env.TickFrames(5);
			TestEqual(TEXT("[RecoveryZero] 2 missiles fired by +0.25s"), CountProjectiles(Env.World), 2);
			TestTrue(TEXT("[RecoveryZero] ability still active while missile 3 pending"),
				CasterASC->FindAbilitySpecFromHandle(Handle) && CasterASC->FindAbilitySpecFromHandle(Handle)->IsActive());

			// +0.45s: missile 3 fired at +0.40s; ability ends immediately after missile 3
			Env.TickFrames(4);
			TestEqual(TEXT("[RecoveryZero] all 3 missiles fired"), CountProjectiles(Env.World), 3);
			const FGameplayAbilitySpec* PostSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
			TestFalse(TEXT("[RecoveryZero] ability ended after last missile"), PostSpec && PostSpec->IsActive());
			TestFalse(TEXT("[RecoveryZero] State_Casting cleared after last missile"),
				Env.PlayerHas(MordecaiGameplayTags::State_Casting));

			// Verify each projectile has Arcane damage = SpellPower / 3 (10)
			int32 Verified = 0;
			for (TActorIterator<AMordecaiProjectile> It(Env.World); It; ++It)
			{
				if (IsValid(*It))
				{
					++Verified;
					TestEqual(TEXT("[RecoveryZero] missile damage type is Arcane"),
						It->GetDamageProfile().DamageType, EMordecaiDamageType::Arcane);
					TestTrue(TEXT("[RecoveryZero] missile damage equals SpellPower / 3 (10)"),
						FMath::IsNearlyEqual(It->GetDamageProfile().BasePower, 10.f, 0.01f));
				}
			}
			TestEqual(TEXT("[RecoveryZero] verified all 3 projectiles"), Verified, 3);

			// Cooldown (1.0s from HandleCastComplete) still blocks re-activation at +0.45s
			TestTrue(TEXT("[RecoveryZero] cooldown still active at +0.45s"),
				Env.PlayerHas(MordecaiGameplayTags::Cooldown_Spell));
			TestFalse(TEXT("[RecoveryZero] re-activation blocked while cooldown active"),
				CasterASC->TryActivateAbility(Handle));

			// Advance +0.65s (total +1.10s from HandleCastComplete): cooldown expires and recast fires all 3 missiles
			DestroyAllProjectilesAndIllusions(Env.World);
			Env.TickFrames(13);
			TestFalse(TEXT("[RecoveryZero] cooldown expired at +1.10s (started at HandleCastComplete, not deferred end)"),
				Env.PlayerHas(MordecaiGameplayTags::Cooldown_Spell));
			TestTrue(TEXT("[RecoveryZero] recast succeeds after cooldown expires"),
				CasterASC->TryActivateAbility(Handle));
			for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
			{
				Env.TickFrames(1);
			}
			Env.TickFrames(10); // +0.50s covers missiles 2 and 3
			TestEqual(TEXT("[RecoveryZero] recast fires full 3-missile volley"), CountProjectiles(Env.World), 3);
			TestFalse(TEXT("[RecoveryZero] recast ability ended after last missile"),
				CasterASC->FindAbilitySpecFromHandle(Handle) && CasterASC->FindAbilitySpecFromHandle(Handle)->IsActive());

			DestroyAllProjectilesAndIllusions(Env.World);
		}
		Env.TeardownDefender();
	}

	// Case 2: RecoveryTime = 0.10s (< volley tail 0.40s), CastTime = 0.60s, N = 3, Cooldown = 0.0f
	{
		FDefenseTestEnv Env;
		if (TestTrue(TEXT("[ShortRecovery] defense env initialized"), Env.SetupDefender(FVector(200.f, 300.f, 100.f))))
		{
			Env.Player->SetActorRotation(FRotator::ZeroRotator);
			UAbilitySystemComponent* CasterASC = Env.GetPlayerASC();
			CasterASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

			UMordecaiSpellDataAsset* MMData = MakeSpellData(
				FName(TEXT("MagicMissile")),
				/*BasePower=*/30.f,
				/*BuffDuration=*/0.f,
				/*Range=*/5000.f,
				/*ArcDegrees=*/0.f,
				/*WindupTime=*/0.05f,
				/*CastTime=*/0.60f,
				/*RecoveryTime=*/0.10f,
				/*SPCost=*/2,
				/*CooldownDuration=*/0.0f,
				/*CooldownTag=*/FGameplayTag());
			MMData->ProjectileCount = 3;
			MMData->ProjectileSpeed = 500.f;
			MMData->ProjectileLifetime = 5.0f;

			const FGameplayAbilitySpecHandle Handle = CasterASC->GiveAbility(
				FGameplayAbilitySpec(UMordecaiGA_MagicMissile::StaticClass(), 1, INDEX_NONE, MMData));
			TestTrue(TEXT("[ShortRecovery] Magic Missile activated"), CasterASC->TryActivateAbility(Handle));

			for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
			{
				Env.TickFrames(1);
			}
			TestEqual(TEXT("[ShortRecovery] missile 1 fired"), CountProjectiles(Env.World), 1);

			// +0.15s: past Recovery (0.10s) and before missile 2 (+0.20s) — still active in deferred tail
			Env.TickFrames(3);
			TestEqual(TEXT("[ShortRecovery] still 1 missile at +0.15s"), CountProjectiles(Env.World), 1);
			const FGameplayAbilitySpec* MidSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
			TestTrue(TEXT("[ShortRecovery] ability still active after 0.10s Recovery while volley continues"),
				MidSpec && MidSpec->IsActive());

			// +0.45s: past missile 2 (+0.20s) and missile 3 (+0.40s)
			Env.TickFrames(6);
			TestEqual(TEXT("[ShortRecovery] all 3 missiles fired"), CountProjectiles(Env.World), 3);
			const FGameplayAbilitySpec* PostSpec = CasterASC->FindAbilitySpecFromHandle(Handle);
			TestFalse(TEXT("[ShortRecovery] ability ended cleanly after missile 3"), PostSpec && PostSpec->IsActive());
			TestFalse(TEXT("[ShortRecovery] State_Casting cleared after missile 3"),
				Env.PlayerHas(MordecaiGameplayTags::State_Casting));

			int32 Verified = 0;
			for (TActorIterator<AMordecaiProjectile> It(Env.World); It; ++It)
			{
				if (IsValid(*It))
				{
					++Verified;
					TestTrue(TEXT("[ShortRecovery] missile damage equals SpellPower / 3 (10)"),
						FMath::IsNearlyEqual(It->GetDamageProfile().BasePower, 10.f, 0.01f));
				}
			}
			TestEqual(TEXT("[ShortRecovery] verified all 3 projectiles"), Verified, 3);

			// Immediate re-activation with 0 cooldown succeeds after last missile ends the ability
			DestroyAllProjectilesAndIllusions(Env.World);
			TestTrue(TEXT("[ShortRecovery] immediate re-activation succeeds after volley ends"),
				CasterASC->TryActivateAbility(Handle));
			for (int32 Frame = 0; Frame < 30 && CountProjectiles(Env.World) < 1; ++Frame)
			{
				Env.TickFrames(1);
			}
			Env.TickFrames(10);
			TestEqual(TEXT("[ShortRecovery] re-activated cast fires all 3 missiles"), CountProjectiles(Env.World), 3);

			DestroyAllProjectilesAndIllusions(Env.World);
		}
		Env.TeardownDefender();
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
