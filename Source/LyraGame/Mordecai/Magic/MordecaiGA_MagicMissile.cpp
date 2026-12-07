// Project Mordecai — Magic Missile Spell (US-020)

#include "Mordecai/Magic/MordecaiGA_MagicMissile.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/Combat/MordecaiProjectile.h"
#include "Mordecai/Combat/MordecaiAimAssistSubsystem.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

UMordecaiGA_MagicMissile::UMordecaiGA_MagicMissile(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// AC-020.12: Tag this ability
	FGameplayTagContainer Tags = GetAssetTags();
	Tags.AddTag(MordecaiGameplayTags::Ability_Spell_MagicMissile);
	SetAssetTags(Tags);
}

// ---------------------------------------------------------------------------
// Public Getters
// ---------------------------------------------------------------------------

int32 UMordecaiGA_MagicMissile::GetProjectileCount() const
{
	if (!SpellData) return 1;
	return FMath::Max(1, SpellData->ProjectileCount);
}

float UMordecaiGA_MagicMissile::GetDamagePerProjectile(float TotalSpellPower) const
{
	int32 Count = GetProjectileCount();
	return TotalSpellPower / static_cast<float>(Count);
}

// ---------------------------------------------------------------------------
// EndAbility
// ---------------------------------------------------------------------------

void UMordecaiGA_MagicMissile::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	ClearMissileVolley();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------------
// OnSpellCast — Channeled: fires N missiles over CastTime (AC-020.7)
// ---------------------------------------------------------------------------

void UMordecaiGA_MagicMissile::OnSpellCast()
{
	UWorld* World = GetWorld();
	if (!World || !SpellData || !IsActive() || IsCasterDead())
	{
		return;
	}

	ClearMissileVolley();

	// Compute total spell power
	float AttributeScaling = ComputeAttributeScalingSumFromASC();
	int32 SkillRank = GetSkillRankFromComponent();
	float TotalPower = ComputeSpellPower(AttributeScaling, SkillRank, bIsUpcast);

	int32 Count = GetProjectileCount();
	CachedDamagePerMissile = GetDamagePerProjectile(TotalPower);
	MissilesRemaining = Count;

	// Fire first missile immediately
	FireSingleMissile(CachedDamagePerMissile);
	MissilesRemaining--;

	// Fire remaining missiles at intervals over CastTime
	if (MissilesRemaining > 0 && IsActive() && !IsCasterDead())
	{
		float CastTime = GetCastDuration();
		float Interval = (CastTime > 0.f && Count > 1)
			? CastTime / static_cast<float>(Count)
			: 0.1f;

		World->GetTimerManager().SetTimer(
			MissileTimerHandle,
			this, &UMordecaiGA_MagicMissile::HandleMissileTimerTick,
			Interval,
			/*bLoop=*/true);
	}
	else
	{
		ClearMissileVolley();
	}
}

void UMordecaiGA_MagicMissile::HandleRecoveryComplete()
{
	if (MissilesRemaining > 0 && IsActive() && !IsCasterDead())
	{
		bRecoveryCompleted = true;
		OnSpellRecoveryComplete();
		TransitionToPhase(EMordecaiCastingPhase::None);
		return;
	}

	Super::HandleRecoveryComplete();
}

void UMordecaiGA_MagicMissile::HandleMissileTimerTick()
{
	if (!IsActive() || IsCasterDead() || MissilesRemaining <= 0)
	{
		const bool bShouldEnd = bRecoveryCompleted && IsActive();
		const bool bCancelled = IsCasterDead();
		ClearMissileVolley();
		if (bShouldEnd)
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bCancelled);
		}
		return;
	}

	FireSingleMissile(CachedDamagePerMissile);
	MissilesRemaining--;

	if (MissilesRemaining <= 0 || !IsActive() || IsCasterDead())
	{
		const bool bShouldEnd = bRecoveryCompleted && IsActive();
		const bool bCancelled = IsCasterDead();
		ClearMissileVolley();
		if (bShouldEnd)
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bCancelled);
		}
	}
}

void UMordecaiGA_MagicMissile::ClearMissileVolley()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MissileTimerHandle);
	}
	MissileTimerHandle.Invalidate();
	MissilesRemaining = 0;
	CachedDamagePerMissile = 0.f;
	bRecoveryCompleted = false;
}

// ---------------------------------------------------------------------------
// FireSingleMissile (AC-020.8)
// ---------------------------------------------------------------------------

void UMordecaiGA_MagicMissile::FireSingleMissile(float DamageMagnitude)
{
	UWorld* World = GetWorld();
	if (!World || !SpellData)
	{
		return;
	}

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		return;
	}

	const FVector CasterOrigin = AvatarActor->GetActorLocation();
	FVector AimForward = AvatarActor->GetActorForwardVector();

	// AC-020.8: Use aim assist to acquire nearest valid target
	if (UMordecaiAimAssistSubsystem* AimAssist = World->GetSubsystem<UMordecaiAimAssistSubsystem>())
	{
		AimForward = AimAssist->ComputeAssistedAimDirection(CasterOrigin, AimForward, SpellData->Range);
	}

	const UCapsuleComponent* CasterCapsule = AvatarActor->FindComponentByClass<UCapsuleComponent>();
	const float CasterRadius = CasterCapsule ? CasterCapsule->GetScaledCapsuleRadius() : 0.f;
	constexpr float SpawnMargin = 5.f;
	const FVector SpawnLocation = CasterOrigin
		+ AimForward * (CasterRadius + SpellData->ProjectileCollisionRadius + SpawnMargin);
	const FTransform SpawnTransform(AimForward.Rotation(), SpawnLocation);
	AMordecaiProjectile* Projectile = World->SpawnActorDeferred<AMordecaiProjectile>(
		AMordecaiProjectile::StaticClass(), SpawnTransform, AvatarActor, Cast<APawn>(AvatarActor),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (Projectile)
	{
		// Build spec from data asset
		FMordecaiProjectileSpec Spec;
		Spec.Speed = SpellData->ProjectileSpeed;
		Spec.Lifetime = SpellData->ProjectileLifetime;
		Spec.MaxRange = SpellData->Range;

		// AC-020.9: Arcane/Force damage
		FMordecaiDamageProfile DamageProfile;
		DamageProfile.DamageType = EMordecaiDamageType::Arcane;
		DamageProfile.BasePower = DamageMagnitude;
		DamageProfile.CanCrit = false;
		DamageProfile.AppliesPostureDamage = false;

		Projectile->InitFromSpec(Spec, DamageProfile);
		Projectile->SetProjectileInstigator(AvatarActor);

		if (USphereComponent* CollisionComp = Projectile->GetCollisionComponent())
		{
			CollisionComp->SetSphereRadius(SpellData->ProjectileCollisionRadius);
		}
		Projectile->FinishSpawning(SpawnTransform);
	}
}
