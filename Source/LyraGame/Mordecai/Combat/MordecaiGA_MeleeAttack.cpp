// Project Mordecai — Melee Attack Gameplay Ability (US-004)

#include "Mordecai/Combat/MordecaiGA_MeleeAttack.h"
#include "Mordecai/Combat/MordecaiAttackProfileDataAsset.h"
#include "Mordecai/Combat/MordecaiHitDetectionSubsystem.h"
#include "Mordecai/Combat/MordecaiHitDetectionTypes.h"
#include "Mordecai/Combat/MordecaiHitDefense.h"
#include "Mordecai/Combat/MordecaiPostureSystem.h"
#include "Mordecai/Combat/MordecaiStaminaRuntimeComponent.h"
#include "Mordecai/Combat/MordecaiStaminaSystem.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Weapons/MordecaiEquipmentComponent.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/MordecaiPlayerController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffect.h"
#include "TimerManager.h"

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

UMordecaiGA_MeleeAttack::UMordecaiGA_MeleeAttack(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// AC-004.14: Light and heavy are separate specs, so the running ability must own this
	// through Recovery to prevent a second swing from activating before the first one ends.
	ActivationOwnedTags.AddTag(MordecaiGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Attacking);

	// AC-007.8: Cannot attack during posture broken or knocked down
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_PostureBroken);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_KnockedDown);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Parried);

	// US-083: no attack out of a parry (the click that parried also reaches the attack input on release) or its whiff
	// lock (AC-006.14), and none from a dead player
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Parrying);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_ParryWhiff);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Blocking);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Dodging);
}

// ---------------------------------------------------------------------------
// Grant
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	TakeAttackProfilesFromSpec(Spec);
	Super::OnGiveAbility(ActorInfo, Spec);
}

void UMordecaiGA_MeleeAttack::TakeAttackProfilesFromSpec(const FGameplayAbilitySpec& Spec)
{
	// GAS calls OnGiveAbility on the CDO when the ability has no instance
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return;
	}

	// Profiles set on the ability class (e.g. a Blueprint subclass) win over the controller's
	if (AttackProfiles.Num() > 0)
	{
		return;
	}

	// The controller's MeleeAttackProfiles are a light combo; the heavy attack has no fallback from it
	if (AttackSlot != EMordecaiInputSlot::Light)
	{
		return;
	}

	const AMordecaiPlayerController* Granter = Cast<AMordecaiPlayerController>(Spec.SourceObject.Get());
	if (Granter && Granter->MeleeAttackProfiles.Num() > 0)
	{
		AttackProfiles = Granter->MeleeAttackProfiles;
	}
}

// ---------------------------------------------------------------------------
// Configuration Getters
// ---------------------------------------------------------------------------

const UMordecaiAttackProfileDataAsset* UMordecaiGA_MeleeAttack::GetActiveProfile() const
{
	if (PinnedAttackProfile)
	{
		return PinnedAttackProfile;
	}

	// US-024: Prefer weapon profiles from EquipmentComponent
	TArray<const UMordecaiAttackProfileDataAsset*> Resolved = GetResolvedAttackProfiles();
	if (Resolved.IsValidIndex(CurrentComboIndex))
	{
		return Resolved[CurrentComboIndex];
	}
	return nullptr;
}

float UMordecaiGA_MeleeAttack::GetPhaseDurationSeconds(EMordecaiAttackPhase Phase) const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return 0.f;

	float BaseTimeMs = 0.f;
	switch (Phase)
	{
	case EMordecaiAttackPhase::Windup:   BaseTimeMs = Profile->WindupTimeMs; break;
	case EMordecaiAttackPhase::Active:   BaseTimeMs = Profile->ActiveTimeMs; break;
	case EMordecaiAttackPhase::Recovery: BaseTimeMs = Profile->RecoveryTimeMs; break;
	default: return 0.f;
	}

	// AC-024.12: Weapon AttackSpeedMultiplier adjusts timing: AdjustedTime = BaseTime / Multiplier
	const float SpeedMul = GetWeaponAttackSpeedMultiplier();
	if (SpeedMul > 0.f)
	{
		BaseTimeMs /= SpeedMul;
	}

	return BaseTimeMs / 1000.f;
}

float UMordecaiGA_MeleeAttack::GetAttackReach() const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return 0.f;

	// Mirrors UMordecaiHitDetectionSubsystem::PerformMeleeHitDetection's dispatch
	const FMordecaiHitShapeParams& Shape = Profile->HitShapeParams;
	switch (Profile->HitShapeType)
	{
	case EMordecaiHitShapeType::ArcSector: return Shape.Radius;
	case EMordecaiHitShapeType::Circle:    return Shape.Length + Shape.Radius;
	case EMordecaiHitShapeType::Capsule:
	case EMordecaiHitShapeType::Box:       return Shape.Length;
	default:                               return 0.f;
	}
}

// ---------------------------------------------------------------------------
// Damage Computation (AC-004.5)
// ---------------------------------------------------------------------------

float UMordecaiGA_MeleeAttack::ComputeHealthDamage() const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return 0.f;

	// AC-024.11: FinalDamage = (AttackProfile.BasePower + Weapon.BaseDamage) x existing multipliers
	const float WeaponBonus = GetWeaponBaseDamage();
	return -(Profile->DamageProfile.BasePower + WeaponBonus) *
		ActivationStaminaTierMultiplier;
}

float UMordecaiGA_MeleeAttack::ComputePostureDamage() const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return 0.f;

	// AC-024.11: Add weapon posture bonus
	const float WeaponPostureBonus = GetWeaponPostureDamageBonus();
	return -((Profile->DamageProfile.BasePower * Profile->PostureDamageScalar) + WeaponPostureBonus);
}

float UMordecaiGA_MeleeAttack::ResolvePostureRuntimeDamageForSwing(
	UAbilitySystemComponent* TargetASC,
	bool bRiposteAvailableForSwing) const
{
	const float VulnerabilityMultiplier =
		UMordecaiPostureSystem::GetVulnerabilityDamageMultiplier(TargetASC);
	const bool bIsRiposte = bRiposteAvailableForSwing && TargetASC
		&& TargetASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Parried);
	const float RiposteMultiplier = bIsRiposte
		? GetDefault<UMordecaiPostureSystem>()->RiposteDamageMultiplier
		: 1.f;
	return -ComputeHealthDamage() * FMath::Max(VulnerabilityMultiplier, RiposteMultiplier);
}

bool UMordecaiGA_MeleeAttack::ConsumeRiposte(UAbilitySystemComponent* SourceASC) const
{
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor || !AvatarActor->HasAuthority() || !SourceASC
		|| !SourceASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Riposte))
	{
		return false;
	}

	SourceASC->SetLooseGameplayTagCount(
		MordecaiGameplayTags::State_Riposte,
		0,
		EGameplayTagReplicationState::TagOnly);
	return true;
}

// ---------------------------------------------------------------------------
// Stamina (AC-004.7)
// ---------------------------------------------------------------------------

float UMordecaiGA_MeleeAttack::GetStaminaCost() const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return 0.f;
	return Profile->StaminaCost;
}

// ---------------------------------------------------------------------------
// Rooting (AC-004.8)
// ---------------------------------------------------------------------------

bool UMordecaiGA_MeleeAttack::ShouldBeRootedDuringPhase(EMordecaiAttackPhase Phase) const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return false;

	switch (Profile->RootedDuring)
	{
	case EMordecaiRootedMode::None:
		return false;
	case EMordecaiRootedMode::Windup:
		return Phase == EMordecaiAttackPhase::Windup;
	case EMordecaiRootedMode::Active:
		return Phase == EMordecaiAttackPhase::Active;
	case EMordecaiRootedMode::Full:
		return Phase == EMordecaiAttackPhase::Windup ||
		       Phase == EMordecaiAttackPhase::Active ||
		       Phase == EMordecaiAttackPhase::Recovery;
	default:
		return false;
	}
}

// ---------------------------------------------------------------------------
// Cancel (AC-004.12, AC-004.13)
// ---------------------------------------------------------------------------

bool UMordecaiGA_MeleeAttack::CanCancelIntoDodge() const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return false;
	return Profile->InputSlot == EMordecaiInputSlot::Light
		&& Profile->CancelableIntoDodge
		&& CurrentPhase == EMordecaiAttackPhase::Recovery;
}

bool UMordecaiGA_MeleeAttack::CanCancelIntoBlock() const
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return false;
	return Profile->InputSlot == EMordecaiInputSlot::Light
		&& Profile->CancelableIntoBlock
		&& CurrentPhase == EMordecaiAttackPhase::Recovery;
}

UMordecaiGA_MeleeAttack* UMordecaiGA_MeleeAttack::FindActiveMelee(
	UAbilitySystemComponent* ASC)
{
	if (!ASC)
	{
		return nullptr;
	}
	for (FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.IsActive() && Spec.Ability
			&& Spec.Ability->IsA<UMordecaiGA_MeleeAttack>())
		{
			return Cast<UMordecaiGA_MeleeAttack>(Spec.GetPrimaryInstance());
		}
	}
	return nullptr;
}

bool UMordecaiGA_MeleeAttack::TryCancelIntoDodge()
{
	if (!IsActive() || !CanCancelIntoDodge())
	{
		return false;
	}
	CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
	return !IsActive();
}

bool UMordecaiGA_MeleeAttack::TryCancelIntoBlock()
{
	if (!IsActive() || !CanCancelIntoBlock())
	{
		return false;
	}
	CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
	return !IsActive();
}

// ---------------------------------------------------------------------------
// Combo (AC-004.9, AC-004.10)
// ---------------------------------------------------------------------------

bool UMordecaiGA_MeleeAttack::AdvanceCombo()
{
	if (bWeaponChangedDuringAttack)
	{
		return false;
	}
	// US-024: Use resolved profiles (weapon or fallback)
	TArray<const UMordecaiAttackProfileDataAsset*> Resolved = GetResolvedAttackProfiles();
	if (CurrentComboIndex + 1 < Resolved.Num())
	{
		CurrentComboIndex++;
		return true;
	}
	return false;
}

void UMordecaiGA_MeleeAttack::ResetCombo()
{
	CurrentComboIndex = 0;
	bComboInputReceived = false;
}

void UMordecaiGA_MeleeAttack::NotifyComboInput()
{
	if (CurrentPhase == EMordecaiAttackPhase::Recovery
		&& !bWeaponChangedDuringAttack
		&& !IsComboContinuationBlocked())
	{
		bComboInputReceived = true;
	}
}

void UMordecaiGA_MeleeAttack::NotifyDifferentInput()
{
	ResetCombo();
}

// ---------------------------------------------------------------------------
// Damage Tag Mapping (AC-004.6)
// ---------------------------------------------------------------------------

FGameplayTag UMordecaiGA_MeleeAttack::GetDamageTagForType(EMordecaiDamageType DamageType)
{
	switch (DamageType)
	{
	case EMordecaiDamageType::Physical:  return MordecaiGameplayTags::Damage_Physical;
	case EMordecaiDamageType::Slash:     return MordecaiGameplayTags::Damage_Physical_Slash;
	case EMordecaiDamageType::Pierce:    return MordecaiGameplayTags::Damage_Physical_Pierce;
	case EMordecaiDamageType::Blunt:     return MordecaiGameplayTags::Damage_Physical_Blunt;
	case EMordecaiDamageType::Fire:      return MordecaiGameplayTags::Damage_Fire;
	case EMordecaiDamageType::Frost:     return MordecaiGameplayTags::Damage_Frost;
	case EMordecaiDamageType::Lightning: return MordecaiGameplayTags::Damage_Lightning;
	case EMordecaiDamageType::Poison:    return MordecaiGameplayTags::Damage_Poison;
	case EMordecaiDamageType::Corrosive: return MordecaiGameplayTags::Damage_Corrosive;
	case EMordecaiDamageType::Arcane:    return MordecaiGameplayTags::Damage_Arcane;
	case EMordecaiDamageType::Shadow:    return MordecaiGameplayTags::Damage_Shadow;
	case EMordecaiDamageType::Radiant:   return MordecaiGameplayTags::Damage_Radiant;
	default:                             return FGameplayTag();
	}
}

// ---------------------------------------------------------------------------
// Phase Management
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::TransitionToPhase(EMordecaiAttackPhase NewPhase)
{
	const bool bWasCommitted = CurrentPhase == EMordecaiAttackPhase::Windup
		|| CurrentPhase == EMordecaiAttackPhase::Active;
	const bool bIsCommitted = NewPhase == EMordecaiAttackPhase::Windup
		|| NewPhase == EMordecaiAttackPhase::Active;
	if (bWasCommitted != bIsCommitted)
	{
		if (UAbilitySystemComponent* ASC = CurrentActorInfo
			? CurrentActorInfo->AbilitySystemComponent.Get()
			: nullptr)
		{
			if (bIsCommitted)
			{
				ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_AttackCommitted);
			}
			else
			{
				ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_AttackCommitted);
			}
		}
	}
	CurrentPhase = NewPhase;
	UpdateRooting();
}

// ---------------------------------------------------------------------------
// Tag Accessors (AC-004.14 testability)
// ---------------------------------------------------------------------------

bool UMordecaiGA_MeleeAttack::HasActivationOwnedTag(const FGameplayTag& Tag) const
{
	return ActivationOwnedTags.HasTag(Tag);
}

bool UMordecaiGA_MeleeAttack::HasActivationBlockedTag(const FGameplayTag& Tag) const
{
	return ActivationBlockedTags.HasTag(Tag);
}

// ---------------------------------------------------------------------------
// Ability Activation (AC-004.1, AC-004.3)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	bWeaponChangedDuringAttack = false;
	if (!SnapshotCurrentStep())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	BindWeaponChange();

	// Snapshot before paying this attack's cost and retain it through the hit.
	ActivationStaminaTierMultiplier =
		UMordecaiStaminaSystem::GetTierMultiplierFromASC(
			GetAbilitySystemComponentFromActorInfo());

	// AC-004.7: Consume stamina on activation
	ApplyStaminaCost();

	// AC-004.11: Apply OnUse payloads on activation
	ApplyOnUsePayloads();

	// AC-004.3: Start Windup phase
	TransitionToPhase(EMordecaiAttackPhase::Windup);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PhaseTimerHandle,
			this, &UMordecaiGA_MeleeAttack::OnWindupComplete,
			GetPhaseDurationSeconds(EMordecaiAttackPhase::Windup),
			false);
	}
}

void UMordecaiGA_MeleeAttack::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	// Clear all timers
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
		World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
	}

	// Remove rooting if active
	if (bIsRooted)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_Rooted);
		}
		bIsRooted = false;
	}

	TransitionToPhase(EMordecaiAttackPhase::None);
	// Any EndAbility path is the end of the chain. The only continuation path
	// returns from OnRecoveryComplete without ending this per-actor instance.
	// Reset here so cancel, posture break, weapon swap and null-profile exits
	// cannot carry an out-of-range step into the next activation.
	ResetCombo();
	SetComboWindowOpen(false);
	ActivationStaminaTierMultiplier = 1.f;
	UnbindWeaponChange();
	PinnedAttackProfile = nullptr;
	PinnedWeaponBaseDamage = 0.f;
	PinnedWeaponAttackSpeedMultiplier = 1.f;
	PinnedWeaponPostureDamageBonus = 0.f;
	bWeaponChangedDuringAttack = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UMordecaiGA_MeleeAttack::InputPressed(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);
	NotifyComboInput();
}

// ---------------------------------------------------------------------------
// Phase Callbacks
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::OnWindupComplete()
{
	if (!GetActiveProfile())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// AC-004.3: Transition Windup -> Active
	TransitionToPhase(EMordecaiAttackPhase::Active);

	// AC-004.4: Hit detection fires once during Active
	PerformHitDetectionAndApplyDamage();

	// A parry can cancel this ability from inside hit resolution.
	if (!IsActive() || CurrentPhase != EMordecaiAttackPhase::Active)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PhaseTimerHandle,
			this, &UMordecaiGA_MeleeAttack::OnActiveComplete,
			GetPhaseDurationSeconds(EMordecaiAttackPhase::Active),
			false);
	}
}

void UMordecaiGA_MeleeAttack::OnActiveComplete()
{
	// AC-004.3: Transition Active -> Recovery
	TransitionToPhase(EMordecaiAttackPhase::Recovery);

	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	SetComboWindowOpen(Profile->InputSlot == EMordecaiInputSlot::Light);

	if (UWorld* World = GetWorld())
	{
		// Recovery phase timer
		World->GetTimerManager().SetTimer(
			PhaseTimerHandle,
			this, &UMordecaiGA_MeleeAttack::OnRecoveryComplete,
			GetPhaseDurationSeconds(EMordecaiAttackPhase::Recovery),
			false);

		// AC-004.10: Combo window timeout
		if (Profile->InputSlot == EMordecaiInputSlot::Light)
		{
			World->GetTimerManager().SetTimer(
				ComboWindowTimerHandle,
				this, &UMordecaiGA_MeleeAttack::OnComboWindowTimeout,
				ComboWindowTimeoutMs / 1000.f,
				false);
		}
	}
}

void UMordecaiGA_MeleeAttack::OnRecoveryComplete()
{
	SetComboWindowOpen(false);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
	}

	// A blocking state can arrive after input was queued but before Recovery ends.
	if (bComboInputReceived && IsComboContinuationBlocked())
	{
		bComboInputReceived = false;
	}

	// AC-004.9: If combo input was received, advance and start next step
	if (bComboInputReceived && AdvanceCombo())
	{
		bComboInputReceived = false;
		PinnedAttackProfile = nullptr;
		if (SnapshotCurrentStep())
		{
			// Each combo step is a new committed attack. Snapshot its visible
			// tier before that step pays its stamina cost.
			ActivationStaminaTierMultiplier =
				UMordecaiStaminaSystem::GetTierMultiplierFromASC(
					GetAbilitySystemComponentFromActorInfo());
			ApplyStaminaCost();
			TransitionToPhase(EMordecaiAttackPhase::Windup);
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(
					PhaseTimerHandle,
					this, &UMordecaiGA_MeleeAttack::OnWindupComplete,
					GetPhaseDurationSeconds(EMordecaiAttackPhase::Windup),
					false);
			}
			return;
		}
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// No combo continuation — end ability
	TransitionToPhase(EMordecaiAttackPhase::None);
	ResetCombo();

	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UMordecaiGA_MeleeAttack::OnComboWindowTimeout()
{
	// AC-004.10: Combo resets after timeout
	bComboInputReceived = false;
	SetComboWindowOpen(false);
}

void UMordecaiGA_MeleeAttack::SetComboWindowOpen(bool bOpen)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->SetLooseGameplayTagCount(
			MordecaiGameplayTags::State_ComboWindow, bOpen ? 1 : 0);
	}
}

bool UMordecaiGA_MeleeAttack::IsComboContinuationBlocked() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC)
	{
		return true;
	}

	FGameplayTagContainer ComboBlockedTags = ActivationBlockedTags;
	ComboBlockedTags.RemoveTag(MordecaiGameplayTags::State_Attacking);
	return ASC->HasAnyMatchingGameplayTags(ComboBlockedTags);
}

// ---------------------------------------------------------------------------
// Hit Detection & Damage (AC-004.4, AC-004.5)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::PerformHitDetectionAndApplyDamage()
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return;

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor) return;

	UWorld* World = AvatarActor->GetWorld();
	if (!World) return;

	UMordecaiHitDetectionSubsystem* HitDetection = World->GetSubsystem<UMordecaiHitDetectionSubsystem>();
	if (!HitDetection) return;

	const FVector Origin = AvatarActor->GetActorLocation();
	const FVector Forward = AvatarActor->GetActorForwardVector();

	TArray<FMordecaiHitResult> HitResults = HitDetection->PerformMeleeHitDetection(
		Profile, Origin, Forward, AvatarActor);

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	const bool bRiposteAvailableForSwing = SourceASC
		&& SourceASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Riposte);
	bool bAnyLandedHit = false;
	for (const FMordecaiHitResult& Hit : HitResults)
	{
		if (!IsActive())
		{
			break;
		}
		if (Hit.HitActor.IsValid())
		{
			bAnyLandedHit |= ApplyDamageToTarget(
				Hit.HitActor.Get(), Hit.HitLocation, bRiposteAvailableForSwing);
		}
	}
	if (bAnyLandedHit && bRiposteAvailableForSwing)
	{
		ConsumeRiposte(SourceASC);
	}
}

bool UMordecaiGA_MeleeAttack::ApplyDamageToTarget(
	AActor* TargetActor,
	const FVector& HitLocation,
	bool bRiposteAvailableForSwing)
{
	if (!TargetActor) return false;

	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return false;

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);
	if (!TargetASC) return false;

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC) return false;

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor || !AvatarActor->HasAuthority())
	{
		return false;
	}

	// US-101 (issue #53): the target's defenses meet the hit before any of it lands. I-frames and a parry negate all of
	// it; a block applies its own mitigated health damage, stamina drain and guard break.
	const float IncomingHealthDamage =
		ResolvePostureRuntimeDamageForSwing(TargetASC, bRiposteAvailableForSwing);
	const float BaseHealthDamage = -ComputeHealthDamage();
	const bool bIsCritical = IncomingHealthDamage > BaseHealthDamage + KINDA_SMALL_NUMBER;
	const UWorld* World = GetWorld();
	const FMordecaiHitDefenseResult Defense = FMordecaiHitDefense::ResolveIncomingHit(
		TargetASC, SourceASC, IncomingHealthDamage, World ? World->GetTimeSeconds() : 0.0);
	if (Defense.IsNegated())
	{
		return false;
	}
	const bool bBlocked = Defense.IsBlocked();

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	Context.AddSourceObject(this);

	// AC-004.5: Health damage via instant GE (a blocked hit's mitigated damage was applied by the block)
	const float UnblockedDisplayDamage = bBlocked
		? 0.f
		: UMordecaiAttributeSet::ApplyFlatDamageReduction(TargetASC, IncomingHealthDamage);
	if (!bBlocked)
	{
		UGameplayEffect* HealthGE = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_MordecaiMeleeHealthDamage"));
		HealthGE->DurationPolicy = EGameplayEffectDurationType::Instant;

		FGameplayModifierInfo& Mod = HealthGE->Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = UMordecaiAttributeSet::GetHealthAttribute();
		Mod.ModifierOp = EGameplayModOp::Additive;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(-IncomingHealthDamage));

		FGameplayEffectSpec HealthSpec(HealthGE, Context, 1.0f);

		// AC-004.6: Tag damage with correct Mordecai.Damage.* tag
		FGameplayTag DamageTag = GetDamageTagForType(Profile->DamageProfile.DamageType);
		if (DamageTag.IsValid())
		{
			HealthSpec.AddDynamicAssetTag(DamageTag);
		}

		TargetASC->ApplyGameplayEffectSpecToSelf(HealthSpec);
	}

	// AC-004.5: Posture damage via instant GE; AC-007.5: a blocked hit applies it at BlockPostureDamageMultiplier
	{
		const float ResolvedPostureDamage =
			UMordecaiPostureSystem::ComputePostureDamageFromAttributes(
				SourceASC,
				TargetASC,
				-ComputePostureDamage(),
				bBlocked);

		UGameplayEffect* PostureGE = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_MordecaiMeleePostureDamage"));
		PostureGE->DurationPolicy = EGameplayEffectDurationType::Instant;

		FGameplayModifierInfo& Mod = PostureGE->Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = UMordecaiAttributeSet::GetPostureAttribute();
		Mod.ModifierOp = EGameplayModOp::Additive;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(-ResolvedPostureDamage));

		FGameplayEffectSpec PostureSpec(PostureGE, Context, 1.0f);

		FGameplayTag DamageTag = GetDamageTagForType(Profile->DamageProfile.DamageType);
		if (DamageTag.IsValid())
		{
			PostureSpec.AddDynamicAssetTag(DamageTag);
		}

		TargetASC->ApplyGameplayEffectSpecToSelf(PostureSpec);
	}

	// TODO(DECISION): a blocked hit still applies the enchant bonus, the on-hit payloads and the status effects in full,
	// as every hit did before US-101; nothing that enemies swing today carries any.

	// AC-023.8: Apply Enchant Weapon bonus fire damage if active
	ApplyEnchantWeaponBonusDamage(TargetASC);

	// AC-004.11: Apply OnHit payloads
	ApplyOnHitPayloads(TargetASC);

	// US-056: Apply status effects from attack profile
	ApplyStatusEffectsFromEntries(Profile->StatusEffectsOnHit, SourceASC, TargetASC, this);

	// US-065: Fire floating damage number (the health actually taken)
	{
		FGameplayTag DamageTag = GetDamageTagForType(Profile->DamageProfile.DamageType);
		const float TakenDamage = bBlocked ? Defense.BlockedHealthDamage : UnblockedDisplayDamage;
		int32 DisplayDamage = FMath::Abs(FMath::RoundToInt32(TakenDamage));
		FVector PopLocation = HitLocation.IsNearlyZero() ? TargetActor->GetActorLocation() : HitLocation;
		UMordecaiDamagePopComponent::BroadcastDamagePopEx(
			TargetActor->GetWorld(), DisplayDamage, DamageTag, PopLocation,
			bIsCritical && !bBlocked, bBlocked, /*ResistanceSign=*/0, /*bImmune=*/false, TargetActor);
	}
	return true;
}

// ---------------------------------------------------------------------------
// Enchant Weapon Bonus Damage (AC-023.8)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::ApplyEnchantWeaponBonusDamage(UAbilitySystemComponent* TargetASC)
{
	if (!TargetASC) return;

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC) return;

	// AC-023.8: Check if attacker has the EnchantedWeapon status tag
	if (!SourceASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_EnchantedWeapon))
	{
		return;
	}

	// Read bonus damage from the EnchantWeaponBonusDamage attribute
	float BonusDamage = 0.f;
	if (const UMordecaiAttributeSet* AttrSet = SourceASC->GetSet<UMordecaiAttributeSet>())
	{
		BonusDamage = AttrSet->GetEnchantWeaponBonusDamage();
	}

	if (FMath::IsNearlyZero(BonusDamage))
	{
		return;
	}

	// AC-023.8: Apply bonus fire damage as a separate instant GE
	UGameplayEffect* FireDmgGE = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_MordecaiEnchantWeaponFireDamage"));
	FireDmgGE->DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo& Mod = FireDmgGE->Modifiers.AddDefaulted_GetRef();
	Mod.Attribute = UMordecaiAttributeSet::GetHealthAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(-BonusDamage));

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	Context.AddSourceObject(this);

	FGameplayEffectSpec FireSpec(FireDmgGE, Context, 1.0f);

	// AC-023.8: Tag as fire damage
	FireSpec.AddDynamicAssetTag(MordecaiGameplayTags::Damage_Fire);

	TargetASC->ApplyGameplayEffectSpecToSelf(FireSpec);
}

// ---------------------------------------------------------------------------
// Stamina Cost Application (AC-004.7)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::ApplyStaminaCost()
{
	float Cost = GetStaminaCost();
	if (Cost <= 0.f) return;

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC) return;

	UMordecaiStaminaRuntimeComponent::SpendStamina(ASC, Cost);
}

// ---------------------------------------------------------------------------
// Payload Application (AC-004.11)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::ApplyOnUsePayloads()
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile) return;

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC) return;

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	Context.AddSourceObject(this);

	for (const TSubclassOf<UGameplayEffect>& PayloadClass : Profile->OnUsePayload)
	{
		if (PayloadClass)
		{
			FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(PayloadClass, 1.0f, Context);
			if (Spec.IsValid())
			{
				ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
			}
		}
	}
}

void UMordecaiGA_MeleeAttack::ApplyOnHitPayloads(UAbilitySystemComponent* TargetASC)
{
	const UMordecaiAttackProfileDataAsset* Profile = GetActiveProfile();
	if (!Profile || !TargetASC) return;

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC) return;

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	Context.AddSourceObject(this);

	for (const TSubclassOf<UGameplayEffect>& PayloadClass : Profile->OnHitPayload)
	{
		if (PayloadClass)
		{
			FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(PayloadClass, 1.0f, Context);
			if (Spec.IsValid())
			{
				TargetASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Rooting (AC-004.8)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::UpdateRooting()
{
	bool bShouldBeRooted = ShouldBeRootedDuringPhase(CurrentPhase);

	if (bShouldBeRooted && !bIsRooted)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_Rooted);
		}
		bIsRooted = true;
	}
	else if (!bShouldBeRooted && bIsRooted)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_Rooted);
		}
		bIsRooted = false;
	}
}

// ---------------------------------------------------------------------------
// US-056: Status Effects On Hit (AC-056.3, AC-056.5, AC-056.6, AC-056.7)
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::ApplyStatusEffectsFromEntries(
	const TArray<FMordecaiStatusOnHitEntry>& Entries,
	UAbilitySystemComponent* SourceASC,
	UAbilitySystemComponent* TargetASC,
	UObject* SourceObject)
{
	if (!SourceASC || !TargetASC)
	{
		return;
	}

	for (const FMordecaiStatusOnHitEntry& Entry : Entries)
	{
		if (!Entry.StatusEffectGEClass)
		{
			continue;
		}

		// AC-056.6: Roll against ApplicationChance
		if (Entry.ApplicationChance <= 0.0f)
		{
			continue;
		}
		if (Entry.ApplicationChance < 1.0f && FMath::FRand() >= Entry.ApplicationChance)
		{
			continue;
		}

		// AC-056.3 / AC-056.5: Apply via source ASC context to target
		FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
		if (SourceObject)
		{
			Context.AddSourceObject(SourceObject);
		}
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(Entry.StatusEffectGEClass, 1.0f, Context);
		if (Spec.IsValid())
		{
			TargetASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		}
	}
}

// ---------------------------------------------------------------------------
// US-024: Equipment Integration
// ---------------------------------------------------------------------------

void UMordecaiGA_MeleeAttack::SetEquipmentComponentOverride(UMordecaiEquipmentComponent* InComp)
{
	EquipmentComponentOverride = InComp;
}

bool UMordecaiGA_MeleeAttack::SnapshotCurrentStep()
{
	const TArray<const UMordecaiAttackProfileDataAsset*> Resolved =
		GetResolvedAttackProfiles();
	const UMordecaiAttackProfileDataAsset* Profile =
		Resolved.IsValidIndex(CurrentComboIndex)
		? Resolved[CurrentComboIndex]
		: nullptr;
	if (!Profile)
	{
		PinnedAttackProfile = nullptr;
		return false;
	}

	PinnedAttackProfile =
		const_cast<UMordecaiAttackProfileDataAsset*>(Profile);
	if (const UMordecaiEquipmentComponent* Equipment = FindEquipmentComponent())
	{
		PinnedWeaponBaseDamage = Equipment->GetWeaponBaseDamage();
		PinnedWeaponAttackSpeedMultiplier =
			Equipment->GetWeaponAttackSpeedMultiplier();
		PinnedWeaponPostureDamageBonus =
			Equipment->GetWeaponPostureDamageBonus();
	}
	else
	{
		PinnedWeaponBaseDamage = 0.f;
		PinnedWeaponAttackSpeedMultiplier = 1.f;
		PinnedWeaponPostureDamageBonus = 0.f;
	}
	return true;
}

void UMordecaiGA_MeleeAttack::BindWeaponChange()
{
	UnbindWeaponChange();
	BoundEquipmentComponent = FindEquipmentComponent();
	if (BoundEquipmentComponent)
	{
		BoundEquipmentComponent->OnWeaponChanged.AddDynamic(
			this, &UMordecaiGA_MeleeAttack::HandleWeaponChanged);
	}
}

void UMordecaiGA_MeleeAttack::UnbindWeaponChange()
{
	if (BoundEquipmentComponent)
	{
		BoundEquipmentComponent->OnWeaponChanged.RemoveDynamic(
			this, &UMordecaiGA_MeleeAttack::HandleWeaponChanged);
		BoundEquipmentComponent = nullptr;
	}
}

void UMordecaiGA_MeleeAttack::HandleWeaponChanged(
	EMordecaiEquipSlot ChangedSlot,
	const UMordecaiWeaponDataAsset* NewWeapon)
{
	(void)NewWeapon;
	if (IsActive()
		&& (ChangedSlot == EMordecaiEquipSlot::MainHand
			|| ChangedSlot == EMordecaiEquipSlot::TwoHand))
	{
		bComboInputReceived = false;
		bWeaponChangedDuringAttack = true;
	}
}

UMordecaiEquipmentComponent* UMordecaiGA_MeleeAttack::FindEquipmentComponent() const
{
	if (EquipmentComponentOverride)
	{
		return EquipmentComponentOverride;
	}

	// Guard: CurrentActorInfo may be null in headless tests
	if (!CurrentActorInfo)
	{
		return nullptr;
	}

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	return AvatarActor ? AvatarActor->FindComponentByClass<UMordecaiEquipmentComponent>() : nullptr;
}

TArray<const UMordecaiAttackProfileDataAsset*> UMordecaiGA_MeleeAttack::GetResolvedAttackProfiles() const
{
	// AC-024.10: Read combo chain from equipped weapon; fallback to hardcoded AttackProfiles
	UMordecaiEquipmentComponent* EquipComp = FindEquipmentComponent();
	if (EquipComp && AttackSlot == EMordecaiInputSlot::Heavy)
	{
		// US-083: the heavy attack is the equipped weapon's single heavy profile.
		// TODO(DECISION): the equipment component has no unarmed heavy profile (UMordecaiWeaponProfileFactory::
		// CreateUnarmed builds one, but no unarmed set is wired into the component; skill_sheet_v1.1 mentions a palm
		// strike); with nothing equipped the heavy attack has no profile and ends at once.
		if (UMordecaiAttackProfileDataAsset* HeavyProfile = EquipComp->GetActiveHeavyAttackProfile())
		{
			return { HeavyProfile };
		}
	}
	else if (EquipComp)
	{
		TArray<UMordecaiAttackProfileDataAsset*> WeaponProfiles = EquipComp->GetActiveLightAttackProfiles();
		if (WeaponProfiles.Num() > 0)
		{
			TArray<const UMordecaiAttackProfileDataAsset*> Result;
			Result.Reserve(WeaponProfiles.Num());
			for (UMordecaiAttackProfileDataAsset* P : WeaponProfiles)
			{
				Result.Add(P);
			}
			return Result;
		}
	}

	// Fallback: hardcoded profiles on the ability itself
	TArray<const UMordecaiAttackProfileDataAsset*> Result;
	Result.Reserve(AttackProfiles.Num());
	for (const TObjectPtr<UMordecaiAttackProfileDataAsset>& P : AttackProfiles)
	{
		Result.Add(P);
	}
	return Result;
}

float UMordecaiGA_MeleeAttack::GetWeaponBaseDamage() const
{
	if (PinnedAttackProfile)
	{
		return PinnedWeaponBaseDamage;
	}
	UMordecaiEquipmentComponent* EquipComp = FindEquipmentComponent();
	return EquipComp ? EquipComp->GetWeaponBaseDamage() : 0.f;
}

float UMordecaiGA_MeleeAttack::GetWeaponAttackSpeedMultiplier() const
{
	if (PinnedAttackProfile)
	{
		return PinnedWeaponAttackSpeedMultiplier;
	}
	UMordecaiEquipmentComponent* EquipComp = FindEquipmentComponent();
	return EquipComp ? EquipComp->GetWeaponAttackSpeedMultiplier() : 1.f;
}

float UMordecaiGA_MeleeAttack::GetWeaponPostureDamageBonus() const
{
	if (PinnedAttackProfile)
	{
		return PinnedWeaponPostureDamageBonus;
	}
	UMordecaiEquipmentComponent* EquipComp = FindEquipmentComponent();
	return EquipComp ? EquipComp->GetWeaponPostureDamageBonus() : 0.f;
}
