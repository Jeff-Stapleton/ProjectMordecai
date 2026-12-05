// Project Mordecai — Damage Spell Tests (US-020)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/ScopeExit.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameplayAbilitySpec.h"
#include "GameplayEffectExtension.h"
#include "Mordecai/Magic/MordecaiGA_Fireball.h"
#include "Mordecai/Magic/MordecaiGA_ConeOfCold.h"
#include "Mordecai/Magic/MordecaiGA_MagicMissile.h"
#include "Mordecai/Magic/MordecaiGA_StoneSkin.h"
#include "Mordecai/Magic/MordecaiGA_Restoration.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/Magic/MordecaiGA_SpellBase.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiGA_Block.h"
#include "Mordecai/Combat/MordecaiGA_MeleeAttack.h"
#include "Mordecai/Combat/MordecaiHitDetectionSubsystem.h"
#include "Mordecai/Combat/MordecaiCombatTypes.h"
#include "Mordecai/Combat/MordecaiPostureSystem.h"
#include "Mordecai/Combat/MordecaiPostureRuntimeComponent.h"
#include "Mordecai/Combat/MordecaiProjectile.h"
#include "Mordecai/StatusEffects/Effects/MordecaiGE_Burning.h"
#include "Tests/Recovery/MordecaiDefenseTestEnv.h"

// ---------------------------------------------------------------------------
// Helper: Create a test spell data asset with Fireball defaults
// ---------------------------------------------------------------------------
namespace
{
	UMordecaiSpellDataAsset* CreateFireballData(
		float BasePower = 40.f,
		float ProjectileSpeed = 2000.f,
		float ProjectileLifetime = 3.0f,
		float ProjectileCollisionRadius = 30.f)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = FName(TEXT("Fireball"));
		Data->BasePower = BasePower;
		Data->ProjectileSpeed = ProjectileSpeed;
		Data->ProjectileLifetime = ProjectileLifetime;
		Data->ProjectileCollisionRadius = ProjectileCollisionRadius;
		Data->Range = 1800.f;
		Data->DeliveryType = EMordecaiSpellDeliveryType::SpawnProjectile;
		Data->TargetingType = EMordecaiSpellTargetingType::Projectile;
		return Data;
	}

	UMordecaiSpellDataAsset* CreateConeOfColdData(
		float BasePower = 35.f,
		float Range = 500.f,
		float ArcDegrees = 90.f)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = FName(TEXT("ConeOfCold"));
		Data->BasePower = BasePower;
		Data->Range = Range;
		Data->ArcDegrees = ArcDegrees;
		Data->DeliveryType = EMordecaiSpellDeliveryType::InstantApply;
		Data->TargetingType = EMordecaiSpellTargetingType::Cone;
		return Data;
	}

	UMordecaiSpellDataAsset* CreateMagicMissileData(
		float BasePower = 50.f,
		int32 ProjectileCount = 5,
		float CastTime = 2.0f)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = FName(TEXT("MagicMissile"));
		Data->BasePower = BasePower;
		Data->ProjectileCount = ProjectileCount;
		Data->CastTime = CastTime;
		Data->Range = 1800.f;
		Data->ProjectileSpeed = 2500.f;
		Data->ProjectileLifetime = 3.0f;
		Data->DeliveryType = EMordecaiSpellDeliveryType::SpawnProjectile;
		Data->TargetingType = EMordecaiSpellTargetingType::Projectile;
		return Data;
	}

	UMordecaiSpellDataAsset* CreateStoneSkinData(
		float BasePower = 20.f,
		float BuffDuration = 10.f)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = FName(TEXT("StoneSkin"));
		Data->BasePower = BasePower;
		Data->BuffDuration = BuffDuration;
		Data->DeliveryType = EMordecaiSpellDeliveryType::InstantApply;
		Data->TargetingType = EMordecaiSpellTargetingType::Self;
		return Data;
	}
}

// ---------------------------------------------------------------------------
// 1. Mordecai.Spell.Fireball.ProjectileSpawnsOnCast (AC-020.1, AC-020.2)
// Verifies Fireball builds a projectile spec from SpellDataAsset with correct
// speed, lifetime, and collision radius.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_Fireball_ProjectileSpawnsOnCast,
	"Mordecai.Spell.Fireball.ProjectileSpawnsOnCast",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_Fireball_ProjectileSpawnsOnCast::RunTest(const FString& Parameters)
{
	// Verify Fireball class exists and inherits from SpellBase
	UMordecaiGA_Fireball* Fireball = NewObject<UMordecaiGA_Fireball>();
	TestNotNull("Fireball ability created", Fireball);

	UMordecaiGA_SpellBase* AsBase = Cast<UMordecaiGA_SpellBase>(Fireball);
	TestNotNull("Fireball inherits from SpellBase", AsBase);

	// Configure with data asset (AC-020.2: speed 2000, lifetime 3.0, radius 30)
	UMordecaiSpellDataAsset* Data = CreateFireballData(40.f, 2000.f, 3.0f, 30.f);
	Fireball->SpellData = Data;

	// Verify projectile spec configuration
	FMordecaiProjectileSpec Spec = Fireball->BuildProjectileSpec();
	TestEqual("Projectile speed from data asset", Spec.Speed, 2000.f);
	TestEqual("Projectile lifetime from data asset", Spec.Lifetime, 3.0f);
	TestEqual("Projectile max range from data asset", Spec.MaxRange, 1800.f);

	// Verify collision radius is in data asset
	TestEqual("Collision radius in data asset", Data->ProjectileCollisionRadius, 30.f);

	// Verify custom values are configurable
	UMordecaiSpellDataAsset* CustomData = CreateFireballData(40.f, 3000.f, 5.0f, 50.f);
	Fireball->SpellData = CustomData;
	FMordecaiProjectileSpec CustomSpec = Fireball->BuildProjectileSpec();
	TestEqual("Custom speed", CustomSpec.Speed, 3000.f);
	TestEqual("Custom lifetime", CustomSpec.Lifetime, 5.0f);

	return true;
}

// ---------------------------------------------------------------------------
// 2. Mordecai.Spell.Fireball.DealsDamageOnHit (AC-020.1, AC-020.3)
// Verifies Fireball uses fire damage type and correct gameplay tag.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_Fireball_DealsDamageOnHit,
	"Mordecai.Spell.Fireball.DealsDamageOnHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_Fireball_DealsDamageOnHit::RunTest(const FString& Parameters)
{
	UMordecaiGA_Fireball* Fireball = NewObject<UMordecaiGA_Fireball>();
	UMordecaiSpellDataAsset* Data = CreateFireballData();
	Fireball->SpellData = Data;

	// AC-020.3: Verify damage type is Fire
	TestEqual("Fireball damage type is Fire",
		Fireball->GetSpellDamageType(), EMordecaiDamageType::Fire);

	// Verify correct gameplay tag mapping
	FGameplayTag FireTag = UMordecaiGA_MeleeAttack::GetDamageTagForType(EMordecaiDamageType::Fire);
	TestTrue("Fire damage tag is valid", FireTag.IsValid());
	TestTrue("Fire tag matches Mordecai.Damage.Fire",
		FireTag == MordecaiGameplayTags::Damage_Fire);

	// Verify damage profile
	FMordecaiDamageProfile Profile = Fireball->BuildDamageProfile(40.f);
	TestEqual("Damage profile type is Fire", Profile.DamageType, EMordecaiDamageType::Fire);
	TestEqual("Damage profile power matches", Profile.BasePower, 40.f);

	return true;
}

// ---------------------------------------------------------------------------
// 3. Mordecai.Spell.Fireball.DamageEqualsSpellPower (AC-020.1)
// Verifies Fireball damage magnitude matches computed SpellPower.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_Fireball_DamageEqualsSpellPower,
	"Mordecai.Spell.Fireball.DamageEqualsSpellPower",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_Fireball_DamageEqualsSpellPower::RunTest(const FString& Parameters)
{
	UMordecaiGA_Fireball* Fireball = NewObject<UMordecaiGA_Fireball>();
	UMordecaiSpellDataAsset* Data = CreateFireballData(/*BasePower=*/40.f);
	Fireball->SpellData = Data;

	// No scaling, rank 0, no upcast: SpellPower = BasePower = 40
	float Power = Fireball->ComputeSpellPower(0.f, 0, false);
	TestEqual("Base power = 40", Power, 40.f);

	// Damage profile uses this power
	FMordecaiDamageProfile Profile = Fireball->BuildDamageProfile(Power);
	TestEqual("Damage magnitude equals SpellPower", Profile.BasePower, Power);

	// With rank 10 scaling: 40 * 1.0 * (1.0 + 10*0.05) = 40 * 1.5 = 60
	float PowerRank10 = Fireball->ComputeSpellPower(0.f, 10, false);
	TestEqual("Rank 10 power = 60", PowerRank10, 60.f);

	// With attribute scaling bonus of 1.0: 40 * (1.0 + 1.0) * 1.0 = 80
	float PowerScaled = Fireball->ComputeSpellPower(1.0f, 0, false);
	TestEqual("Attribute scaled power = 80", PowerScaled, 80.f);

	return true;
}

// ---------------------------------------------------------------------------
// 4. Mordecai.Spell.ConeOfCold.HitsAllEnemiesInCone (AC-020.4)
// Verifies all enemies within arc+range are detected.
// Uses IsPointInArcSector static helper for geometry validation.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_ConeOfCold_HitsAllEnemiesInCone,
	"Mordecai.Spell.ConeOfCold.HitsAllEnemiesInCone",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_ConeOfCold_HitsAllEnemiesInCone::RunTest(const FString& Parameters)
{
	UMordecaiGA_ConeOfCold* ConeOfCold = NewObject<UMordecaiGA_ConeOfCold>();
	UMordecaiSpellDataAsset* Data = CreateConeOfColdData(35.f, /*Range=*/500.f, /*ArcDegrees=*/90.f);
	ConeOfCold->SpellData = Data;

	// Verify cone parameters read from data asset
	TestEqual("Cone arc degrees", ConeOfCold->GetConeArcDegrees(), 90.f);
	TestEqual("Cone range", ConeOfCold->GetConeRange(), 500.f);

	// Test geometry: points within the 90-degree cone, 500 range
	FVector Origin = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector; // +X direction

	// Target directly ahead at 300 units — should be in cone
	TestTrue("Target ahead in cone",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, FVector(300.f, 0.f, 0.f), 500.f, 90.f, 0.f));

	// Target at 30 degrees off-center, 400 units — within 45-degree half-angle
	FVector Point30Deg = FVector(400.f * FMath::Cos(FMath::DegreesToRadians(30.f)),
		400.f * FMath::Sin(FMath::DegreesToRadians(30.f)), 0.f);
	TestTrue("Target at 30 degrees in cone",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, Point30Deg, 500.f, 90.f, 0.f));

	// Target at exactly 45 degrees (edge of 90-degree arc) — should be included (AC-020.6)
	FVector Point45Deg = FVector(300.f * FMath::Cos(FMath::DegreesToRadians(45.f)),
		300.f * FMath::Sin(FMath::DegreesToRadians(45.f)), 0.f);
	TestTrue("Target at edge of arc (45 degrees) included",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, Point45Deg, 500.f, 90.f, 0.f));

	// Target close to caster within cone
	TestTrue("Target close to caster in cone",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, FVector(50.f, 10.f, 0.f), 500.f, 90.f, 0.f));

	return true;
}

// ---------------------------------------------------------------------------
// 5. Mordecai.Spell.ConeOfCold.MissesTargetsOutsideCone (AC-020.6)
// Verifies enemies behind caster or outside arc are not hit.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_ConeOfCold_MissesTargetsOutsideCone,
	"Mordecai.Spell.ConeOfCold.MissesTargetsOutsideCone",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_ConeOfCold_MissesTargetsOutsideCone::RunTest(const FString& Parameters)
{
	FVector Origin = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector; // +X direction

	// Target directly behind caster — should NOT be in cone
	TestFalse("Target behind caster excluded",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, FVector(-300.f, 0.f, 0.f), 500.f, 90.f, 0.f));

	// Target at 90 degrees off-center (perpendicular) — outside 90-degree arc (half-angle is 45)
	TestFalse("Target perpendicular (90 degrees) excluded",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, FVector(0.f, 300.f, 0.f), 500.f, 90.f, 0.f));

	// Target at 60 degrees off-center — outside 90-degree arc (half-angle is 45)
	FVector Point60Deg = FVector(300.f * FMath::Cos(FMath::DegreesToRadians(60.f)),
		300.f * FMath::Sin(FMath::DegreesToRadians(60.f)), 0.f);
	TestFalse("Target at 60 degrees excluded from 90-degree cone",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, Point60Deg, 500.f, 90.f, 0.f));

	// Target beyond range — should NOT be in cone
	TestFalse("Target beyond range excluded",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, FVector(600.f, 0.f, 0.f), 500.f, 90.f, 0.f));

	// Target behind and to the side — should NOT be in cone
	TestFalse("Target behind and to side excluded",
		UMordecaiHitDetectionSubsystem::IsPointInArcSector(
			Origin, Forward, FVector(-200.f, 200.f, 0.f), 500.f, 90.f, 0.f));

	return true;
}

// ---------------------------------------------------------------------------
// 6. Mordecai.Spell.ConeOfCold.DealsColdDamage (AC-020.5)
// Verifies Cone of Cold uses Frost damage type with correct tag.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_ConeOfCold_DealsColdDamage,
	"Mordecai.Spell.ConeOfCold.DealsColdDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_ConeOfCold_DealsColdDamage::RunTest(const FString& Parameters)
{
	UMordecaiGA_ConeOfCold* ConeOfCold = NewObject<UMordecaiGA_ConeOfCold>();
	UMordecaiSpellDataAsset* Data = CreateConeOfColdData();
	ConeOfCold->SpellData = Data;

	// AC-020.5: Damage type is Frost (cold)
	TestEqual("Cone of Cold damage type is Frost",
		ConeOfCold->GetSpellDamageType(), EMordecaiDamageType::Frost);

	// Verify correct gameplay tag mapping
	FGameplayTag FrostTag = UMordecaiGA_MeleeAttack::GetDamageTagForType(EMordecaiDamageType::Frost);
	TestTrue("Frost damage tag is valid", FrostTag.IsValid());
	TestTrue("Frost tag matches Mordecai.Damage.Frost",
		FrostTag == MordecaiGameplayTags::Damage_Frost);

	return true;
}

// ---------------------------------------------------------------------------
// 7. Mordecai.Spell.MagicMissile.FiresMultipleProjectiles (AC-020.7)
// Verifies N projectiles configured from SpellDataAsset, default 5.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_FiresMultipleProjectiles,
	"Mordecai.Spell.MagicMissile.FiresMultipleProjectiles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_FiresMultipleProjectiles::RunTest(const FString& Parameters)
{
	UMordecaiGA_MagicMissile* MagicMissile = NewObject<UMordecaiGA_MagicMissile>();
	UMordecaiSpellDataAsset* Data = CreateMagicMissileData(50.f, /*ProjectileCount=*/5, 2.0f);
	MagicMissile->SpellData = Data;

	// AC-020.7: Default 5 projectiles
	TestEqual("Projectile count = 5", MagicMissile->GetProjectileCount(), 5);

	// Verify configurable via data asset
	Data->ProjectileCount = 3;
	TestEqual("Configurable count = 3", MagicMissile->GetProjectileCount(), 3);

	// Verify minimum of 1 projectile
	Data->ProjectileCount = 0;
	TestEqual("Minimum 1 projectile", MagicMissile->GetProjectileCount(), 1);

	// Verify inherits from SpellBase
	UMordecaiGA_SpellBase* AsBase = Cast<UMordecaiGA_SpellBase>(MagicMissile);
	TestNotNull("MagicMissile inherits from SpellBase", AsBase);

	return true;
}

// ---------------------------------------------------------------------------
// 8. Mordecai.Spell.MagicMissile.ProjectilesHome (AC-020.8)
// Verifies Magic Missile projectiles use aim assist for homing.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_ProjectilesHome,
	"Mordecai.Spell.MagicMissile.ProjectilesHome",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_ProjectilesHome::RunTest(const FString& Parameters)
{
	UMordecaiGA_MagicMissile* MagicMissile = NewObject<UMordecaiGA_MagicMissile>();
	UMordecaiSpellDataAsset* Data = CreateMagicMissileData();
	MagicMissile->SpellData = Data;

	// AC-020.8: Homing is always enabled for Magic Missile
	TestTrue("Homing is enabled", MagicMissile->IsHomingEnabled());

	// Verify Range is set for aim assist queries
	TestTrue("Range > 0 for aim assist", Data->Range > 0.f);

	// Verify damage type is Arcane/Force (AC-020.9)
	TestEqual("Magic Missile damage type is Arcane",
		MagicMissile->GetSpellDamageType(), EMordecaiDamageType::Arcane);

	return true;
}

// ---------------------------------------------------------------------------
// 9. Mordecai.Spell.MagicMissile.TotalDamageEqualsSpellPower (AC-020.7)
// Verifies sum of all projectile damage = SpellPower.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_MagicMissile_TotalDamageEqualsSpellPower,
	"Mordecai.Spell.MagicMissile.TotalDamageEqualsSpellPower",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_MagicMissile_TotalDamageEqualsSpellPower::RunTest(const FString& Parameters)
{
	UMordecaiGA_MagicMissile* MagicMissile = NewObject<UMordecaiGA_MagicMissile>();
	UMordecaiSpellDataAsset* Data = CreateMagicMissileData(/*BasePower=*/50.f, /*Count=*/5);
	MagicMissile->SpellData = Data;

	// SpellPower at rank 0, no scaling = BasePower = 50
	float SpellPower = MagicMissile->ComputeSpellPower(0.f, 0, false);
	TestEqual("SpellPower = 50", SpellPower, 50.f);

	// AC-020.7: Each projectile deals SpellPower / N
	float DamagePerProjectile = MagicMissile->GetDamagePerProjectile(SpellPower);
	TestEqual("Damage per projectile = 10", DamagePerProjectile, 10.f);

	// Total damage = DamagePerProjectile * N = SpellPower
	int32 Count = MagicMissile->GetProjectileCount();
	float TotalDamage = DamagePerProjectile * static_cast<float>(Count);
	TestEqual("Total damage = SpellPower", TotalDamage, SpellPower);

	// Test with different count
	Data->ProjectileCount = 3;
	float DamagePer3 = MagicMissile->GetDamagePerProjectile(SpellPower);
	float Total3 = DamagePer3 * 3.f;
	TestTrue("Total damage with 3 missiles equals SpellPower",
		FMath::IsNearlyEqual(Total3, SpellPower, 0.01f));

	// Test with rank scaling: 50 * 1.5 = 75 at rank 10
	float PowerRank10 = MagicMissile->ComputeSpellPower(0.f, 10, false);
	Data->ProjectileCount = 5;
	float DamagePerRank10 = MagicMissile->GetDamagePerProjectile(PowerRank10);
	float TotalRank10 = DamagePerRank10 * 5.f;
	TestTrue("Total damage at rank 10 = scaled SpellPower",
		FMath::IsNearlyEqual(TotalRank10, PowerRank10, 0.01f));

	return true;
}

// ---------------------------------------------------------------------------
// 10. Mordecai.Spell.StoneSkin.AppliesDamageReduction (AC-020.10)
// Verifies DamageReduction attribute exists and buff reads from BasePower.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_AppliesDamageReduction,
	"Mordecai.Spell.StoneSkin.AppliesDamageReduction",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_AppliesDamageReduction::RunTest(const FString& Parameters)
{
	UMordecaiGA_StoneSkin* StoneSkin = NewObject<UMordecaiGA_StoneSkin>();
	UMordecaiSpellDataAsset* Data = CreateStoneSkinData(/*BasePower=*/20.f, /*Duration=*/10.f);
	StoneSkin->SpellData = Data;

	// AC-020.10: DamageReduction amount = BasePower from SpellDataAsset
	TestEqual("DamageReduction = BasePower = 20",
		StoneSkin->GetDamageReductionAmount(), 20.f);

	// Verify configurable
	Data->BasePower = 35.f;
	TestEqual("DamageReduction updates with BasePower",
		StoneSkin->GetDamageReductionAmount(), 35.f);

	// Verify StoneSkin inherits from SpellBase
	UMordecaiGA_SpellBase* AsBase = Cast<UMordecaiGA_SpellBase>(StoneSkin);
	TestNotNull("StoneSkin inherits from SpellBase", AsBase);

	return true;
}

// ---------------------------------------------------------------------------
// 11. Mordecai.Spell.StoneSkin.BuffExpiresAfterDuration (AC-020.11)
// Verifies buff duration and status tag configuration.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_BuffExpiresAfterDuration,
	"Mordecai.Spell.StoneSkin.BuffExpiresAfterDuration",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_BuffExpiresAfterDuration::RunTest(const FString& Parameters)
{
	UMordecaiGA_StoneSkin* StoneSkin = NewObject<UMordecaiGA_StoneSkin>();
	UMordecaiSpellDataAsset* Data = CreateStoneSkinData(20.f, /*Duration=*/10.f);
	StoneSkin->SpellData = Data;

	// AC-020.11: Duration from SpellDataAsset
	TestEqual("Buff duration = 10 seconds", StoneSkin->GetBuffDuration(), 10.f);

	// Verify configurable
	Data->BuffDuration = 15.f;
	TestEqual("Duration updates with data asset", StoneSkin->GetBuffDuration(), 15.f);

	// AC-020.11: Status tag is Mordecai.Status.StoneSkin
	FGameplayTag StatusTag = StoneSkin->GetStatusTag();
	TestTrue("Status tag is valid", StatusTag.IsValid());
	TestTrue("Status tag is StoneSkin",
		StatusTag == MordecaiGameplayTags::Status_StoneSkin);

	return true;
}

// ---------------------------------------------------------------------------
// 12. Mordecai.Spell.StoneSkin.ReducesIncomingDamage (AC-020.10)
// Verifies DamageReduction attribute exists in MordecaiAttributeSet.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReducesIncomingDamage,
	"Mordecai.Spell.StoneSkin.ReducesIncomingDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReducesIncomingDamage::RunTest(const FString& Parameters)
{
	// Verify DamageReduction attribute exists on the attribute set
	const UClass* AttrClass = UMordecaiAttributeSet::StaticClass();
	TestNotNull("MordecaiAttributeSet class exists", AttrClass);

	const FProperty* DRProp = AttrClass->FindPropertyByName(FName(TEXT("DamageReduction")));
	TestNotNull("DamageReduction property exists", DRProp);

	// Verify the attribute is accessible
	FGameplayAttribute DRAttr = UMordecaiAttributeSet::GetDamageReductionAttribute();
	TestTrue("DamageReduction attribute is valid", DRAttr.IsValid());

	// Verify default value is 0 (no reduction until buff applied)
	UMordecaiAttributeSet* AttrSet = NewObject<UMordecaiAttributeSet>();
	TestEqual("DamageReduction defaults to 0", AttrSet->GetDamageReduction(), 0.f);

	// Verify all 4 spells have correct ability tags (AC-020.12)
	FGameplayTag FireballTag = MordecaiGameplayTags::Ability_Spell_Fireball;
	TestTrue("Fireball ability tag valid", FireballTag.IsValid());

	FGameplayTag ConeTag = MordecaiGameplayTags::Ability_Spell_ConeOfCold;
	TestTrue("ConeOfCold ability tag valid", ConeTag.IsValid());

	FGameplayTag MissileTag = MordecaiGameplayTags::Ability_Spell_MagicMissile;
	TestTrue("MagicMissile ability tag valid", MissileTag.IsValid());

	FGameplayTag StoneSkinTag = MordecaiGameplayTags::Ability_Spell_StoneSkin;
	TestTrue("StoneSkin ability tag valid", StoneSkinTag.IsValid());

	return true;
}

// ---------------------------------------------------------------------------
// Issue #206: Stone Skin flat 5 damage reduction (Jeff decision 2026-12-04)
// ---------------------------------------------------------------------------
namespace
{
	UMordecaiSpellDataAsset* CreateLiveStoneSkinData(
		float BasePower = 5.f,
		float BuffDuration = 10.f)
	{
		UMordecaiSpellDataAsset* Data = NewObject<UMordecaiSpellDataAsset>();
		Data->SpellId = FName(TEXT("StoneSkin"));
		Data->BasePower = BasePower;
		Data->BuffDuration = BuffDuration;
		Data->SpellPointCost = 4;
		Data->CooldownDuration = 15.f;
		Data->WindupTime = 0.1f;
		Data->CastTime = 0.1f;
		Data->RecoveryTime = 0.1f;
		Data->DeliveryType = EMordecaiSpellDeliveryType::InstantApply;
		Data->TargetingType = EMordecaiSpellTargetingType::Self;
		return Data;
	}

	UMordecaiAttackProfileDataAsset* CreateMeleeHitProfile(
		float BasePower = 15.f,
		float PostureScalar = 0.3f)
	{
		UMordecaiAttackProfileDataAsset* Profile = MordecaiRecoveryTest::MakeStubProfile();
		Profile->HitShapeParams.Radius = 150.f;
		Profile->HitShapeParams.Angle = 90.f;
		Profile->DamageProfile.BasePower = BasePower;
		Profile->PostureDamageScalar = PostureScalar;
		Profile->JumpAvoidable = false;
		return Profile;
	}

	bool CastStoneSkinOnASC(
		MordecaiRecoveryDefenseTest::FDefenseTestEnv& Env,
		UAbilitySystemComponent* ASC,
		UMordecaiSpellDataAsset* SpellData)
	{
		if (!ASC || !SpellData)
		{
			return false;
		}
		FGameplayAbilitySpec Spec(UMordecaiGA_StoneSkin::StaticClass(), 1, INDEX_NONE, SpellData);
		const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(Spec);
		if (!Handle.IsValid() || !ASC->TryActivateAbility(Handle))
		{
			return false;
		}
		for (int32 Frame = 0; Frame < 40 && !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_StoneSkin); ++Frame)
		{
			Env.TickFrames(1);
		}
		return ASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_StoneSkin);
	}

	AMordecaiProjectile* SpawnStoneSkinTestProjectile(
		MordecaiRecoveryDefenseTest::FDefenseTestEnv& Env,
		AActor* InstigatorActor,
		const FVector& Location,
		const FVector& Direction,
		float Damage)
	{
		AMordecaiProjectile* Projectile = Env.World->SpawnActor<AMordecaiProjectile>(
			AMordecaiProjectile::StaticClass(),
			Location,
			Direction.Rotation(),
			MordecaiRecoveryTest::FRecoveryTestEnv::AlwaysSpawn());
		if (!Projectile)
		{
			return nullptr;
		}
		FMordecaiProjectileSpec Spec;
		Spec.Speed = 1000.f;
		Spec.Lifetime = 2.f;
		Spec.MaxRange = 1000.f;
		FMordecaiDamageProfile DamageProfile;
		DamageProfile.DamageType = EMordecaiDamageType::Fire;
		DamageProfile.BasePower = Damage;
		DamageProfile.AppliesPostureDamage = false;
		Projectile->InitFromSpec(Spec, DamageProfile);
		Projectile->SetProjectileInstigator(InstigatorActor);
		if (!Projectile->HasActorBegunPlay())
		{
			Projectile->DispatchBeginPlay();
		}
		return Projectile;
	}

	void TickStoneSkinTestProjectile(
		MordecaiRecoveryDefenseTest::FDefenseTestEnv& Env,
		AMordecaiProjectile* Projectile,
		int32 Frames = 10)
	{
		using namespace MordecaiRecoveryDefenseTest;
		for (int32 Frame = 0; Frame < Frames && IsValid(Projectile) && !Projectile->IsActorBeingDestroyed(); ++Frame)
		{
			++GFrameCounter;
			Env.World->TimeSeconds += FrameSeconds;
			Env.World->GetTimerManager().Tick(FrameSeconds);
			Projectile->GetProjectileMovement()->TickComponent(FrameSeconds, LEVELTICK_All, nullptr);
			if (IsValid(Projectile) && !Projectile->IsActorBeingDestroyed())
			{
				Projectile->GetCollisionComponent()->UpdateOverlaps();
			}
		}
	}
}

// ---------------------------------------------------------------------------
// 13. Mordecai.Spell.StoneSkin.DataAssetConfiguredValueIsFive (Issue #206)
// Verifies DA_Spell_StoneSkin is configured for flat 5 reduction, 10s duration,
// 4 SP cost, and 15s cooldown (Jeff decision 2026-12-04).
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_DataAssetConfiguredValueIsFive,
	"Mordecai.Spell.StoneSkin.DataAssetConfiguredValueIsFive",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_DataAssetConfiguredValueIsFive::RunTest(const FString& Parameters)
{
	UMordecaiSpellDataAsset* StoneSkinAsset = LoadObject<UMordecaiSpellDataAsset>(
		nullptr, TEXT("/MordecaiCore/Spells/DA_Spell_StoneSkin.DA_Spell_StoneSkin"));
	if (!TestNotNull("DA_Spell_StoneSkin asset loads", StoneSkinAsset))
	{
		return true;
	}

	TestEqual("Stone Skin BasePower is 5 (flat damage reduction per hit)", StoneSkinAsset->BasePower, 5.f);
	TestEqual("Stone Skin BuffDuration is 10s", StoneSkinAsset->BuffDuration, 10.f);
	TestEqual("Stone Skin SpellPointCost is 4", StoneSkinAsset->SpellPointCost, 4);
	TestEqual("Stone Skin CooldownDuration is 15s", StoneSkinAsset->CooldownDuration, 15.f);

	return true;
}

// ---------------------------------------------------------------------------
// 14. Mordecai.Spell.StoneSkin.ReducesMeleeHitByFive (Issue #206)
// Verifies a 15 melee hit under Stone Skin deals 10 damage.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReducesMeleeHitByFive,
	"Mordecai.Spell.StoneSkin.ReducesMeleeHitByFive",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReducesMeleeHitByFive::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin cast applied buff", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}
	TestEqual("DamageReduction attribute is 5 while Stone Skin is active",
		Env.GetPlayer(UMordecaiAttributeSet::GetDamageReductionAttribute()), 5.f);

	AMordecaiEnemyCharacter* Enemy = Env.SpawnAttacker(CreateMeleeHitProfile(15.f));
	if (!TestNotNull("attacker spawned", Enemy) || !TestTrue("enemy swing landed", Env.LandSwing(Enemy)))
	{
		return true;
	}

	TestTrue("15 hit under Stone Skin deals 10 damage (Health 100 -> 90)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 90.f, 0.01f));
	TestEqual("damage pop reflects reduced 10 damage", Env.LastPopAmount(), 10);

	return true;
}

// ---------------------------------------------------------------------------
// 15. Mordecai.Spell.StoneSkin.AppliedAfterKnockdownAndRiposteMultipliers (Issue #206)
// Verifies flat 5 reduction is applied AFTER knockdown (2x) and riposte (1.5x):
// - 15 hit at 2x knockdown -> 30 - 5 = 25 damage
// - 20 hit at 1.5x riposte -> 30 - 5 = 25 damage
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_AppliedAfterKnockdownAndRiposteMultipliers,
	"Mordecai.Spell.StoneSkin.AppliedAfterKnockdownAndRiposteMultipliers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_AppliedAfterKnockdownAndRiposteMultipliers::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	// Part A: 15 hit at 2x KnockedDown -> 30, then -5 = 25
	{
		FDefenseTestEnv Env;
		ON_SCOPE_EXIT { Env.TeardownDefender(); };
		if (!TestTrue("knockdown test env initialized", Env.SetupDefender(FVector::ZeroVector)))
		{
			return true;
		}

		UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
		UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
		if (!TestTrue("Stone Skin cast applied before knockdown", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
		{
			return true;
		}

		PlayerASC->AddLooseGameplayTag(MordecaiGameplayTags::State_KnockedDown);
		AMordecaiEnemyCharacter* Enemy = Env.SpawnAttacker(CreateMeleeHitProfile(15.f));
		if (!TestNotNull("knockdown attacker spawned", Enemy) || !TestTrue("knockdown swing landed", Env.LandSwing(Enemy)))
		{
			return true;
		}

		TestTrue("15 hit at 2x knockdown minus 5 deals 25 damage (Health 100 -> 75)",
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 75.f, 0.01f));
		TestEqual("knockdown damage pop reflects 25 damage", Env.LastPopAmount(), 25);
	}

	// Part B: 20 hit at 1.5x Riposte -> 30, then -5 = 25
	{
		FDefenseTestEnv Env;
		ON_SCOPE_EXIT { Env.TeardownDefender(); };
		UMordecaiAttackProfileDataAsset* PlayerSwing = CreateMeleeHitProfile(20.f);
		if (!TestTrue("riposte test env initialized", Env.SetupDefender(FVector::ZeroVector, { PlayerSwing })))
		{
			return true;
		}

		AMordecaiEnemyCharacter* Enemy = Env.SpawnAttacker(CreateMeleeHitProfile(15.f));
		if (!TestNotNull("riposte target spawned", Enemy))
		{
			return true;
		}
		UAbilitySystemComponent* EnemyASC = Enemy->GetAbilitySystemComponent();
		const float EnemyHealthBefore = GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute());

		UMordecaiSpellDataAsset* EnemyStoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
		EnemyStoneSkinData->SpellPointCost = 0;
		if (!TestTrue("Stone Skin applied on enemy target", CastStoneSkinOnASC(Env, EnemyASC, EnemyStoneSkinData)))
		{
			return true;
		}
		EnemyASC->AddLooseGameplayTag(MordecaiGameplayTags::State_Parried);
		Env.GetPlayerASC()->AddLooseGameplayTag(MordecaiGameplayTags::State_Riposte);

		UMordecaiGA_MeleeAttack* PlayerMelee = Env.FindInstance<UMordecaiGA_MeleeAttack>();
		if (!TestNotNull("player melee ability exists", PlayerMelee)
			|| !TestTrue("player riposte swing activated", Env.GetPlayerASC()->TryActivateAbilityByClass(UMordecaiGA_MeleeAttack::StaticClass())))
		{
			return true;
		}
		for (int32 Frame = 0; Frame < 40 && PlayerMelee->GetCurrentPhase() == EMordecaiAttackPhase::Windup; ++Frame)
		{
			Env.TickFrames(1);
		}
		TestEqual("player riposte reached Active phase", PlayerMelee->GetCurrentPhase(), EMordecaiAttackPhase::Active);

		const float EnemyHealthAfter = GetAttribute(Enemy, UMordecaiAttributeSet::GetHealthAttribute());
		TestTrue("20 hit at 1.5x riposte minus 5 deals 25 damage",
			FMath::IsNearlyEqual(EnemyHealthBefore - EnemyHealthAfter, 25.f, 0.01f));
	}

	return true;
}

// ---------------------------------------------------------------------------
// 16. Mordecai.Spell.StoneSkin.ReducesBurningTickProjectileAndConeOfCold (Issue #206)
// Verifies projectile (Fireball-like), Cone of Cold, and Burning ticks are all reduced.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReducesBurningTickProjectileAndConeOfCold,
	"Mordecai.Spell.StoneSkin.ReducesBurningTickProjectileAndConeOfCold",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReducesBurningTickProjectileAndConeOfCold::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active on player", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	// 1. Projectile (25 Fire damage like Fireball) -> reduced by 5 to 20
	AMordecaiEnemyCharacter* Shooter = Env.SpawnAttacker(CreateMeleeHitProfile(15.f));
	if (!TestNotNull("projectile shooter spawned", Shooter))
	{
		return true;
	}
	AMordecaiProjectile* Projectile = SpawnStoneSkinTestProjectile(
		Env, Shooter, FVector(120.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), 25.f);
	if (!TestNotNull("projectile spawned", Projectile))
	{
		return true;
	}
	TickStoneSkinTestProjectile(Env, Projectile, 10);
	TestTrue("25 damage projectile under Stone Skin deals 20 (Health 100 -> 80)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 80.f, 0.01f));
	TestEqual("projectile damage pop reflects reduced 20 damage", Env.LastPopAmount(), 20);

	// 2. Burning tick with 8 damage/tick -> reduced by 5 to 3
	{
		UMordecaiGE_Burning* StrongBurn = NewObject<UMordecaiGE_Burning>(GetTransientPackage());
		StrongBurn->BurningDamagePerTick = 8.f;
		StrongBurn->BurningDurationSec = 1.5f;
		StrongBurn->BurningTickIntervalSec = 1.0f;
		StrongBurn->DurationMagnitude = FScalableFloat(1.5f);
		StrongBurn->Period = FScalableFloat(1.0f);

		FGameplayEffectContextHandle Context = Shooter->GetAbilitySystemComponent()->MakeEffectContext();
		FGameplayEffectSpec BurnSpec(StrongBurn, Context, 1.0f);
		const FActiveGameplayEffectHandle BurnHandle = PlayerASC->ApplyGameplayEffectSpecToSelf(BurnSpec);
		TestTrue("strong burning GE applied", BurnHandle.IsValid());
		// UGameplayEffect::bExecutePeriodicEffectOnApplication schedules the initial tick on a 0s timer
		// (fires on the first world tick), followed by the periodic tick 1.0s later.
		Env.TickFrames(1); // initial tick deals 8 - 5 = 3 (Health 80 -> 77)
		TestTrue("initial 8-damage burning tick under Stone Skin deals 3 (Health 80 -> 77)",
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 77.f, 0.01f));

		Env.TickFrames(21); // +1.05s -> 1 periodic tick deals 8 - 5 = 3 (Health 77 -> 74)
		TestTrue("periodic 8-damage burning tick under Stone Skin deals 3 (Health 77 -> 74)",
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 74.f, 0.01f));
		PlayerASC->RemoveActiveGameplayEffect(BurnHandle);
	}

	// 3. Default Burning tick (3 damage/tick < 5) -> floored at 0 (never heals)
	{
		FGameplayEffectContextHandle Context = Shooter->GetAbilitySystemComponent()->MakeEffectContext();
		FGameplayEffectSpec DefaultBurnSpec(GetDefault<UMordecaiGE_Burning>(), Context, 1.0f);
		const FActiveGameplayEffectHandle DefaultBurnHandle = PlayerASC->ApplyGameplayEffectSpecToSelf(DefaultBurnSpec);
		TestTrue("default burning GE applied", DefaultBurnHandle.IsValid());

		Env.TickFrames(22); // 1.1s -> initial + 1 periodic tick, both floored at 0
		TestTrue("3-damage burning ticks under Stone Skin are floored at 0 (Health stays 74)",
			FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 74.f, 0.01f));
		PlayerASC->RemoveActiveGameplayEffect(DefaultBurnHandle);
	}

	// 4. Cone of Cold (20 Frost damage) against enemy with Stone Skin -> reduced by 5 to 15
	{
		UAbilitySystemComponent* EnemyASC = Shooter->GetAbilitySystemComponent();
		UMordecaiSpellDataAsset* EnemyStoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
		EnemyStoneSkinData->SpellPointCost = 0;
		if (!TestTrue("Stone Skin active on enemy for Cone of Cold", CastStoneSkinOnASC(Env, EnemyASC, EnemyStoneSkinData)))
		{
			return true;
		}
		const float EnemyHealthBefore = GetAttribute(Shooter, UMordecaiAttributeSet::GetHealthAttribute());

		UMordecaiSpellDataAsset* ConeData = CreateConeOfColdData(20.f, 500.f, 90.f);
		ConeData->SpellPointCost = 0;
		ConeData->WindupTime = 0.f;
		ConeData->CastTime = 0.f;
		ConeData->RecoveryTime = 0.1f;
		FGameplayAbilitySpec ConeSpec(UMordecaiGA_ConeOfCold::StaticClass(), 1, INDEX_NONE, ConeData);
		const FGameplayAbilitySpecHandle ConeHandle = PlayerASC->GiveAbility(ConeSpec);
		TestTrue("Cone of Cold cast succeeded", PlayerASC->TryActivateAbility(ConeHandle));
		Env.TickFrames(4);

		const float EnemyHealthAfter = GetAttribute(Shooter, UMordecaiAttributeSet::GetHealthAttribute());
		TestTrue("20-damage Cone of Cold under Stone Skin deals 15",
			FMath::IsNearlyEqual(EnemyHealthBefore - EnemyHealthAfter, 15.f, 0.01f));
	}

	return true;
}

// ---------------------------------------------------------------------------
// 17. Mordecai.Spell.StoneSkin.DamageFlooredAtZeroNeverHeals (Issue #206)
// Verifies hits <= 5 deal 0 damage and never heal the target.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_DamageFlooredAtZeroNeverHeals,
	"Mordecai.Spell.StoneSkin.DamageFlooredAtZeroNeverHeals",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_DamageFlooredAtZeroNeverHeals::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), 50.f);

	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	AMordecaiEnemyCharacter* WeakEnemy = Env.SpawnAttacker(CreateMeleeHitProfile(3.f));
	if (!TestNotNull("weak attacker spawned", WeakEnemy) || !TestTrue("3-damage swing landed", Env.LandSwing(WeakEnemy)))
	{
		return true;
	}
	TestTrue("3-damage hit under 5 DR deals 0 and never heals (Health stays 50)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 50.f, 0.01f));
	Env.FinishSwing(WeakEnemy);

	AMordecaiEnemyCharacter* ExactEnemy = Env.SpawnAttacker(CreateMeleeHitProfile(5.f));
	if (!TestNotNull("exact attacker spawned", ExactEnemy) || !TestTrue("5-damage swing landed", Env.LandSwing(ExactEnemy)))
	{
		return true;
	}
	TestTrue("5-damage hit under 5 DR deals 0 (Health stays 50)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 50.f, 0.01f));

	return true;
}

// ---------------------------------------------------------------------------
// 18. Mordecai.Spell.StoneSkin.PostCutDamageCountsTowardKnockdownThreshold (Issue #206)
// Verifies the damage left AFTER the flat 5 cut is what counts toward the
// 40-damage stagger-to-knockdown threshold.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_PostCutDamageCountsTowardKnockdownThreshold,
	"Mordecai.Spell.StoneSkin.PostCutDamageCountsTowardKnockdownThreshold",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_PostCutDamageCountsTowardKnockdownThreshold::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	if (Env.PlayerState && !Env.PlayerState->HasActorBegunPlay())
	{
		Env.PlayerState->DispatchBeginPlay();
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	// Break player's posture via posture runtime component
	PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetPostureAttribute(), 100.f);
	PlayerASC->ApplyModToAttribute(UMordecaiAttributeSet::GetPostureAttribute(), EGameplayModOp::Additive, -100.f);
	if (!TestTrue("player entered PostureBroken", Env.PlayerHas(MordecaiGameplayTags::State_PostureBroken)))
	{
		return true;
	}

	// 15 base * 1.5 PostureBroken = 22.5 pre-cut -> 17.5 post-cut per hit.
	// Pre-cut: 2 hits = 45 >= 40 (would knock down).
	// Post-cut: 2 hits = 35 < 40 (must NOT knock down yet); 3rd hit = 52.5 >= 40 (knocks down).
	AMordecaiEnemyCharacter* Enemy = Env.SpawnAttacker(CreateMeleeHitProfile(15.f, 0.f));
	if (!TestNotNull("attacker spawned", Enemy))
	{
		return true;
	}

	if (!TestTrue("hit 1 landed", Env.LandSwing(Enemy))) { return true; }
	Env.FinishSwing(Enemy);
	TestTrue("hit 1 dealt 17.5 (Health 100 -> 82.5)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 82.5f, 0.01f));
	TestFalse("not knocked down after 17.5 accumulated", Env.PlayerHas(MordecaiGameplayTags::State_KnockedDown));

	if (!TestTrue("hit 2 landed", Env.LandSwing(Enemy))) { return true; }
	Env.FinishSwing(Enemy);
	TestTrue("hit 2 dealt 17.5 (Health 82.5 -> 65.0)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 65.0f, 0.01f));
	TestFalse("still not knocked down at 35.0 post-cut (< 40 threshold)",
		Env.PlayerHas(MordecaiGameplayTags::State_KnockedDown));
	TestTrue("still PostureBroken at 35.0 post-cut",
		Env.PlayerHas(MordecaiGameplayTags::State_PostureBroken));

	if (!TestTrue("hit 3 landed", Env.LandSwing(Enemy))) { return true; }
	Env.FinishSwing(Enemy);
	TestTrue("hit 3 crossed 40 post-cut threshold and triggered KnockedDown",
		Env.PlayerHas(MordecaiGameplayTags::State_KnockedDown));

	return true;
}

// ---------------------------------------------------------------------------
// 19. Mordecai.Spell.StoneSkin.ReducesBlockChipDamageWithoutChangingBlockStaminaCost (Issue #206)
// Verifies Stone Skin reduces block chip health damage (floored at 0) while
// leaving block stamina cost completely unchanged.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReducesBlockChipDamageWithoutChangingBlockStaminaCost,
	"Mordecai.Spell.StoneSkin.ReducesBlockChipDamageWithoutChangingBlockStaminaCost",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReducesBlockChipDamageWithoutChangingBlockStaminaCost::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	// Raise block and wait past PerfectBlock window (0.25s) so normal block stamina drain applies.
	Env.Press(MordecaiGameplayTags::Input_Block);
	Env.TickFrames(8); // 0.40s
	TestTrue("player is actively blocking", Env.PlayerHas(MordecaiGameplayTags::State_Blocking));
	TestFalse("perfect block window elapsed", Env.PlayerHas(MordecaiGameplayTags::State_PerfectBlock));

	// Hit 1: 15 melee hit -> block mitigation 0.5 => 7.5 chip -> minus 5 = 2.5 health damage.
	// Stamina drain: 15 * (1 - 0.3) = 10.5 (unchanged by Stone Skin).
	AMordecaiEnemyCharacter* Enemy15 = Env.SpawnAttacker(CreateMeleeHitProfile(15.f, 0.3f));
	if (!TestNotNull("15-damage attacker spawned", Enemy15))
	{
		return true;
	}
	const float StaminaBefore1 = Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute());
	if (!TestTrue("blocked 15 swing landed", Env.LandSwing(Enemy15)))
	{
		return true;
	}
	Env.FinishSwing(Enemy15);
	TestTrue("blocked 15 hit chip 7.5 minus 5 deals 2.5 health damage (100 -> 97.5)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 97.5f, 0.01f));
	TestTrue("block stamina cost unchanged at full 10.5",
		FMath::IsNearlyEqual(StaminaBefore1 - Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute()), 10.5f, 0.01f));

	// Hit 2: 8 melee hit -> block mitigation 0.5 => 4.0 chip -> minus 5 = 0 health damage (never heals).
	// Stamina drain: 8 * (1 - 0.3) = 5.6 (unchanged).
	AMordecaiEnemyCharacter* Enemy8 = Env.SpawnAttacker(CreateMeleeHitProfile(8.f, 0.3f));
	if (!TestNotNull("8-damage attacker spawned", Enemy8))
	{
		return true;
	}
	const float StaminaBefore2 = Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute());
	if (!TestTrue("blocked 8 swing landed", Env.LandSwing(Enemy8)))
	{
		return true;
	}
	Env.FinishSwing(Enemy8);
	TestTrue("blocked 8 hit chip 4.0 minus 5 floored at 0 (Health stays 97.5)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 97.5f, 0.01f));
	TestTrue("block stamina cost unchanged at full 5.6",
		FMath::IsNearlyEqual(StaminaBefore2 - Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute()), 5.6f, 0.01f));

	return true;
}

// ---------------------------------------------------------------------------
// 20. Mordecai.Spell.StoneSkin.ReductionEndsOnExpiryAndRemoval (Issue #206)
// Verifies damage reduction ceases when Stone Skin expires or is removed.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReductionEndsOnExpiryAndRemoval,
	"Mordecai.Spell.StoneSkin.ReductionEndsOnExpiryAndRemoval",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReductionEndsOnExpiryAndRemoval::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	AMordecaiEnemyCharacter* Enemy = Env.SpawnAttacker(CreateMeleeHitProfile(15.f, 0.f));
	if (!TestNotNull("attacker spawned", Enemy))
	{
		return true;
	}

	// Cast short 1.0s Stone Skin -> active hit deals 10
	UMordecaiSpellDataAsset* ShortStoneSkin = CreateLiveStoneSkinData(5.f, 1.0f);
	ShortStoneSkin->SpellPointCost = 0;
	ShortStoneSkin->CooldownDuration = 0.f;
	if (!TestTrue("short Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, ShortStoneSkin)))
	{
		return true;
	}
	if (!TestTrue("active hit landed", Env.LandSwing(Enemy))) { return true; }
	Env.FinishSwing(Enemy);
	TestTrue("while active, 15 hit deals 10 (100 -> 90)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 90.f, 0.01f));

	// Tick past 1.0s expiry -> tag and DamageReduction gone -> hit deals full 15
	Env.TickFrames(30); // 1.5s
	TestFalse("Stone Skin tag expired", Env.PlayerHas(MordecaiGameplayTags::Status_StoneSkin));
	TestEqual("DamageReduction returned to 0 after expiry",
		Env.GetPlayer(UMordecaiAttributeSet::GetDamageReductionAttribute()), 0.f);
	if (!TestTrue("post-expiry hit landed", Env.LandSwing(Enemy))) { return true; }
	Env.FinishSwing(Enemy);
	TestTrue("after expiry, 15 hit deals full 15 (90 -> 75)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 75.f, 0.01f));

	// Cast again (10s) and remove manually -> hit deals full 15
	UMordecaiSpellDataAsset* LongStoneSkin = CreateLiveStoneSkinData(5.f, 10.f);
	LongStoneSkin->SpellPointCost = 0;
	LongStoneSkin->CooldownDuration = 0.f;
	if (!TestTrue("second Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, LongStoneSkin)))
	{
		return true;
	}
	TestEqual("DamageReduction is 5 before removal",
		Env.GetPlayer(UMordecaiAttributeSet::GetDamageReductionAttribute()), 5.f);

	FGameplayTagContainer StoneSkinTags;
	StoneSkinTags.AddTag(MordecaiGameplayTags::Status_StoneSkin);
	PlayerASC->RemoveActiveEffectsWithGrantedTags(StoneSkinTags);
	TestFalse("Stone Skin tag removed", Env.PlayerHas(MordecaiGameplayTags::Status_StoneSkin));
	TestEqual("DamageReduction returned to 0 after removal",
		Env.GetPlayer(UMordecaiAttributeSet::GetDamageReductionAttribute()), 0.f);

	if (!TestTrue("post-removal hit landed", Env.LandSwing(Enemy))) { return true; }
	Env.FinishSwing(Enemy);
	TestTrue("after removal, 15 hit deals full 15 (75 -> 60)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 60.f, 0.01f));

	return true;
}

// ---------------------------------------------------------------------------
// 21. Mordecai.Spell.StoneSkin.DamageReductionIsServerAuthoritative (Issue #206)
// Verifies non-authoritative Health damage execution is rejected at the
// central UMordecaiAttributeSet::PreGameplayEffectExecute gate.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_DamageReductionIsServerAuthoritative,
	"Mordecai.Spell.StoneSkin.DamageReductionIsServerAuthoritative",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_DamageReductionIsServerAuthoritative::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiAttributeSet* AttrSet = const_cast<UMordecaiAttributeSet*>(PlayerASC->GetSet<UMordecaiAttributeSet>());
	if (!TestNotNull("attribute set exists", AttrSet))
	{
		return true;
	}

	Env.PlayerState->SetRole(ROLE_SimulatedProxy);
	Env.Player->SetRole(ROLE_SimulatedProxy);
	TestFalse("player state is non-authoritative", Env.PlayerState->HasAuthority());

	UGameplayEffect* DamageGE = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_TestClientDamage"));
	DamageGE->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectSpec DamageSpec(DamageGE, PlayerASC->MakeEffectContext(), 1.0f);
	FGameplayModifierEvaluatedData EvalData(
		UMordecaiAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, -15.f);
	FGameplayEffectModCallbackData CallbackData(DamageSpec, EvalData, *PlayerASC);

	TestFalse("non-authoritative Health damage rejected in PreGameplayEffectExecute",
		AttrSet->PreGameplayEffectExecute(CallbackData));

	return true;
}

// ---------------------------------------------------------------------------
// 22. Mordecai.Spell.StoneSkin.ReducesEachDamageInstanceSeparately (Issue #211)
// Documents the per-damage-instance design decision: two damage GEs applied in
// the same frame are each reduced by 5, floored at 0.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReducesEachDamageInstanceSeparately,
	"Mordecai.Spell.StoneSkin.ReducesEachDamageInstanceSeparately",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReducesEachDamageInstanceSeparately::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	// Two instances in the same frame: 15 -> 10 and 12 -> 7 (total 17, Health 100 -> 83).
	Env.ApplyPlayerHealthDelta(-15.f);
	Env.ApplyPlayerHealthDelta(-12.f);
	TestTrue("two same-frame instances (15, 12) each cut by 5 -> 17 total (Health 100 -> 83)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 83.f, 0.01f));

	// Second pair in one frame where one instance is below 5: 15 -> 10 and 3 -> 0 (floored).
	Env.ApplyPlayerHealthDelta(-15.f);
	Env.ApplyPlayerHealthDelta(-3.f);
	TestTrue("same-frame instances (15, 3) cut by 5 each and floored at 0 -> 10 total (Health 83 -> 73)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 73.f, 0.01f));

	return true;
}

// ---------------------------------------------------------------------------
// 23. Mordecai.Spell.StoneSkin.ReducesPerfectBlockChipDamage (Issue #211)
// Verifies chip damage on a perfect block under Stone Skin is reduced by 5
// (floored at 0) while preserving 0 stamina drain and attacker posture damage.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_ReducesPerfectBlockChipDamage,
	"Mordecai.Spell.StoneSkin.ReducesPerfectBlockChipDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_ReducesPerfectBlockChipDamage::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	// Hit 1: perfect block of 15 melee hit -> 7.5 mitigated -> minus 5 = 2.5 HP taken.
	AMordecaiEnemyCharacter* Enemy15 = Env.SpawnAttacker(CreateMeleeHitProfile(15.f, 0.3f));
	if (!TestNotNull("15-damage attacker spawned", Enemy15))
	{
		return true;
	}
	const float AttackerPostureBefore = GetAttribute(Enemy15, UMordecaiAttributeSet::GetPostureAttribute());
	const float StaminaBefore = Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute());

	Env.Press(MordecaiGameplayTags::Input_Block);
	const UMordecaiGA_Block* Block = Env.FindInstance<UMordecaiGA_Block>();
	if (!TestNotNull("block instance", Block) || !TestTrue("perfect-blocked 15 swing landed", Env.LandSwing(Enemy15)))
	{
		return true;
	}
	TestTrue("hit landed inside perfect-block window", Block->IsPerfectBlockWindowActive());
	TestTrue("perfect-block chip 7.5 minus 5 deals 2.5 HP (100 -> 97.5)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 97.5f, 0.01f));
	TestTrue("perfect block drains no stamina",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute()), StaminaBefore, 0.01f));
	TestTrue("attacker took perfect-block posture damage",
		FMath::IsNearlyEqual(GetAttribute(Enemy15, UMordecaiAttributeSet::GetPostureAttribute()),
			AttackerPostureBefore - Block->PerfectBlockPostureDamage, 0.01f));
	Env.FinishSwing(Enemy15);
	Env.Release(MordecaiGameplayTags::Input_Block);
	Env.TickFrames(1);

	// Hit 2: perfect block of 8 melee hit -> 4.0 mitigated -> minus 5 floored at 0 (Health stays 97.5).
	AMordecaiEnemyCharacter* Enemy8 = Env.SpawnAttacker(CreateMeleeHitProfile(8.f, 0.3f));
	if (!TestNotNull("8-damage attacker spawned", Enemy8))
	{
		return true;
	}
	Env.Press(MordecaiGameplayTags::Input_Block);
	if (!TestTrue("perfect-blocked 8 swing landed", Env.LandSwing(Enemy8)))
	{
		return true;
	}
	TestTrue("second hit landed inside perfect-block window", Block->IsPerfectBlockWindowActive());
	TestTrue("perfect-block chip 4.0 minus 5 floored at 0 (Health stays 97.5)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 97.5f, 0.01f));
	TestTrue("second perfect block drains no stamina",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetStaminaAttribute()), StaminaBefore, 0.01f));
	Env.FinishSwing(Enemy8);

	return true;
}

// ---------------------------------------------------------------------------
// 24. Mordecai.Spell.StoneSkin.BlockedHitDamagePopMatchesPostReductionChip (Issue #211)
// Verifies the floating damage pop emitted on blocked hits (normal and perfect)
// under Stone Skin reflects the post-reduction chip amount (including 0 floor).
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_BlockedHitDamagePopMatchesPostReductionChip,
	"Mordecai.Spell.StoneSkin.BlockedHitDamagePopMatchesPostReductionChip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_BlockedHitDamagePopMatchesPostReductionChip::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}

	// Normal block of 16 damage -> 8 chip -> minus 5 = 3 HP taken -> damage pop shows 3.
	Env.Press(MordecaiGameplayTags::Input_Block);
	Env.TickFrames(8); // past 250ms perfect block window
	TestFalse("perfect block window elapsed", Env.PlayerHas(MordecaiGameplayTags::State_PerfectBlock));

	AMordecaiEnemyCharacter* Enemy16 = Env.SpawnAttacker(CreateMeleeHitProfile(16.f, 0.3f));
	if (!TestNotNull("16-damage attacker spawned", Enemy16) || !TestTrue("normal-blocked 16 swing landed", Env.LandSwing(Enemy16)))
	{
		return true;
	}
	Env.FinishSwing(Enemy16);
	TestTrue("normal block 16 hit took 3 HP (100 -> 97)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 97.f, 0.01f));
	TestEqual("1 damage pop after normal blocked 16 hit", Env.PopCount(), 1);
	if (Env.PopCount() >= 1)
	{
		const FMordecaiDamagePopEntry& Pop = Env.Pops->GetActivePops()[0];
		TestFalse("blocked pop is not a healing pop", Pop.bIsHealing);
		TestFalse("blocked pop is not critical", Pop.bIsCritical);
		TestEqual("normal blocked 16 hit pop shows post-Stone-Skin chip 3", Pop.DamageAmount, 3);
	}

	// Normal block of 8 damage -> 4 chip -> minus 5 floored at 0 -> damage pop shows 0.
	AMordecaiEnemyCharacter* Enemy8 = Env.SpawnAttacker(CreateMeleeHitProfile(8.f, 0.3f));
	if (!TestNotNull("8-damage attacker spawned", Enemy8) || !TestTrue("normal-blocked 8 swing landed", Env.LandSwing(Enemy8)))
	{
		return true;
	}
	Env.FinishSwing(Enemy8);
	TestTrue("normal block 8 hit took 0 HP (Health stays 97)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 97.f, 0.01f));
	TestEqual("2 damage pops after floored normal blocked hit", Env.PopCount(), 2);
	if (Env.PopCount() >= 2)
	{
		const FMordecaiDamagePopEntry& Pop = Env.Pops->GetActivePops()[1];
		TestFalse("floored blocked pop is not a healing pop", Pop.bIsHealing);
		TestEqual("floored blocked 8 hit pop shows 0", Pop.DamageAmount, 0);
	}

	// Perfect block of 16 damage -> 8 chip -> minus 5 = 3 HP taken -> damage pop shows 3.
	Env.Release(MordecaiGameplayTags::Input_Block);
	Env.TickFrames(1);
	Env.Press(MordecaiGameplayTags::Input_Block);
	const UMordecaiGA_Block* Block = Env.FindInstance<UMordecaiGA_Block>();
	if (!TestNotNull("block instance", Block) || !TestTrue("perfect-blocked 16 swing landed", Env.LandSwing(Enemy16)))
	{
		return true;
	}
	TestTrue("third hit landed inside perfect-block window", Block->IsPerfectBlockWindowActive());
	Env.FinishSwing(Enemy16);
	TestTrue("perfect block 16 hit took 3 HP (97 -> 94)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 94.f, 0.01f));
	TestEqual("3 damage pops after perfect blocked 16 hit", Env.PopCount(), 3);
	if (Env.PopCount() >= 3)
	{
		const FMordecaiDamagePopEntry& Pop = Env.Pops->GetActivePops()[2];
		TestFalse("perfect blocked pop is not a healing pop", Pop.bIsHealing);
		TestFalse("perfect blocked pop is not critical", Pop.bIsCritical);
		TestEqual("perfect blocked 16 hit pop shows post-Stone-Skin chip 3", Pop.DamageAmount, 3);
	}

	return true;
}

// ---------------------------------------------------------------------------
// 25. Mordecai.Spell.StoneSkin.HealNotReducedAndShowsHealPop (Issue #211)
// Verifies healing received while Stone Skin is active is not reduced by
// DamageReduction and still broadcasts a healing pop.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_HealNotReducedAndShowsHealPop,
	"Mordecai.Spell.StoneSkin.HealNotReducedAndShowsHealPop",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_HealNotReducedAndShowsHealPop::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UAbilitySystemComponent* PlayerASC = Env.GetPlayerASC();
	PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), 50.f);
	PlayerASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 10.f);

	UMordecaiSpellDataAsset* StoneSkinData = CreateLiveStoneSkinData(5.f, 10.f);
	if (!TestTrue("Stone Skin active", CastStoneSkinOnASC(Env, PlayerASC, StoneSkinData)))
	{
		return true;
	}
	TestEqual("DamageReduction is 5 while Stone Skin is active",
		Env.GetPlayer(UMordecaiAttributeSet::GetDamageReductionAttribute()), 5.f);

	// Instant +10 heal GE while Stone Skin is active: full +10 (50 -> 60), heal pop shows 10.
	Env.ApplyPlayerHealthDelta(+10.f);
	TestTrue("instant +10 heal under Stone Skin is not reduced (50 -> 60)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 60.f, 0.01f));
	TestEqual("1 healing pop after instant heal", Env.PopCount(), 1);
	if (Env.PopCount() >= 1)
	{
		const FMordecaiDamagePopEntry& Pop = Env.Pops->GetActivePops()[0];
		TestTrue("instant heal pop is marked as healing", Pop.bIsHealing);
		TestEqual("instant heal pop shows full 10", Pop.DamageAmount, 10);
	}

	// Restoration HoT tick (+8 HP) while Stone Skin is active: full +8 (60 -> 68), heal pop shows 8.
	UMordecaiSpellDataAsset* RestoData = NewObject<UMordecaiSpellDataAsset>();
	RestoData->SpellId = FName(TEXT("Restoration"));
	RestoData->BasePower = 40.f;
	RestoData->BuffDuration = 5.f;
	RestoData->SpellPointCost = 3;
	RestoData->CooldownDuration = 10.f;
	RestoData->WindupTime = 0.1f;
	RestoData->CastTime = 0.1f;
	RestoData->RecoveryTime = 0.1f;
	RestoData->DeliveryType = EMordecaiSpellDeliveryType::InstantApply;
	RestoData->TargetingType = EMordecaiSpellTargetingType::Self;

	FGameplayAbilitySpec RestoSpec(UMordecaiGA_Restoration::StaticClass(), 1, INDEX_NONE, RestoData);
	FGameplayAbilitySpecHandle RestoHandle = PlayerASC->GiveAbility(RestoSpec);
	TestTrue("Restoration activated while Stone Skin active", PlayerASC->TryActivateAbility(RestoHandle));
	for (int32 Frame = 0; Frame < 40 && !Env.PlayerHas(MordecaiGameplayTags::Status_Restoration); ++Frame)
	{
		Env.TickFrames(1);
	}
	TestTrue("Restoration active alongside Stone Skin",
		Env.PlayerHas(MordecaiGameplayTags::Status_Restoration) && Env.PlayerHas(MordecaiGameplayTags::Status_StoneSkin));

	Env.TickFrames(21); // 1.05s -> first +8 tick
	TestTrue("Restoration +8 tick under Stone Skin is not reduced (60 -> 68)",
		FMath::IsNearlyEqual(Env.GetPlayer(UMordecaiAttributeSet::GetHealthAttribute()), 68.f, 0.01f));
	TestEqual("2 healing pops after first Restoration tick", Env.PopCount(), 2);
	if (Env.PopCount() >= 2)
	{
		const FMordecaiDamagePopEntry& Pop = Env.Pops->GetActivePops()[1];
		TestTrue("Restoration tick pop is marked as healing", Pop.bIsHealing);
		TestEqual("Restoration tick pop shows full 8", Pop.DamageAmount, 8);
	}

	return true;
}

// ---------------------------------------------------------------------------
// 26. Mordecai.Spell.StoneSkin.HealthDamageAppliesWhenOwningActorIsNull (Issue #211)
// Verifies PreGameplayEffectExecute applies Health damage normally (skipping
// Stone Skin lookup) when the attribute set has no owning actor, rather than
// dropping all Health damage.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecaiSpell_StoneSkin_HealthDamageAppliesWhenOwningActorIsNull,
	"Mordecai.Spell.StoneSkin.HealthDamageAppliesWhenOwningActorIsNull",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecaiSpell_StoneSkin_HealthDamageAppliesWhenOwningActorIsNull::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryDefenseTest;

	FDefenseTestEnv Env;
	ON_SCOPE_EXIT { Env.TeardownDefender(); };
	if (!TestTrue("defense test env initialized", Env.SetupDefender(FVector::ZeroVector)))
	{
		return true;
	}

	UMordecaiAttributeSet* StandaloneSet = NewObject<UMordecaiAttributeSet>(GetTransientPackage());
	if (!TestNotNull("standalone attribute set created", StandaloneSet))
	{
		return true;
	}
	StandaloneSet->InitHealth(100.f);
	StandaloneSet->InitMaxHealth(100.f);
	StandaloneSet->InitDamageReduction(5.f);
	TestNull("standalone attribute set has no owning actor", Cast<AActor>(StandaloneSet->GetOuter()));

	UAbilitySystemComponent* DummyASC = Env.GetPlayerASC();
	UGameplayEffect* DamageGE = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_TestNullOwnerDamage"));
	DamageGE->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectSpec DamageSpec(DamageGE, DummyASC->MakeEffectContext(), 1.0f);
	FGameplayModifierEvaluatedData EvalData(
		UMordecaiAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, -15.f);
	FGameplayEffectModCallbackData CallbackData(DamageSpec, EvalData, *DummyASC);

	TestTrue("Health damage is allowed when GetOwningActor() is null",
		StandaloneSet->PreGameplayEffectExecute(CallbackData));
	TestTrue("Stone Skin lookup is skipped when GetOwningActor() is null (full -15 damage preserved)",
		FMath::IsNearlyEqual(CallbackData.EvaluatedData.Magnitude, -15.f, 0.01f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
