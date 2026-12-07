// Project Mordecai — shared authoritative posture state machine (enemies & player)

#include "Mordecai/Combat/MordecaiPostureStateMachine.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiPostureSystem.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "TimerManager.h"

void FMordecaiPostureStateMachine::Configure(
	AActor* InOwnerActor,
	UObject* InTimerContextObject,
	UAbilitySystemComponent* InAbilitySystemComponent,
	UMordecaiPostureSystem* InPostureSystem,
	FCallbacks InCallbacks)
{
	OwnerActor = InOwnerActor;
	TimerContextObject = InTimerContextObject;
	AbilitySystemComponent = InAbilitySystemComponent;
	PostureSystem = InPostureSystem;
	Callbacks = MoveTemp(InCallbacks);
}

void FMordecaiPostureStateMachine::ClearTimers()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PostureBrokenTimerHandle);
		World->GetTimerManager().ClearTimer(KnockDownTimerHandle);
		World->GetTimerManager().ClearTimer(ParriedTimerHandle);
	}
}

void FMordecaiPostureStateMachine::Reset()
{
	ClearTimers();
	OwnerActor.Reset();
	TimerContextObject.Reset();
	AbilitySystemComponent.Reset();
	PostureSystem.Reset();
	Callbacks = FCallbacks{};
}

void FMordecaiPostureStateMachine::HandlePostureChanged(const float OldValue, const float NewValue)
{
	if (!HasAuthority())
	{
		return;
	}

	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (System && NewValue < OldValue - KINDA_SMALL_NUMBER)
	{
		const UWorld* World = GetWorld();
		System->NotifyPostureDamageApplied(World ? static_cast<double>(World->GetTimeSeconds()) : 0.0);
	}

	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (System && ASC && NewValue <= 0.f
		&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Dead)
		&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken)
		&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_KnockedDown))
	{
		EnterPostureBroken();
	}
}

void FMordecaiPostureStateMachine::HandleHostileHealthDamage(const float DamageTaken)
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority()
		|| DamageTaken <= 0.f
		|| !ASC
		|| !System
		|| !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken))
	{
		return;
	}

	System->AccumulateStaggerDamage(DamageTaken);
	if (System->ShouldKnockDown())
	{
		EnterKnockDown();
	}
}

void FMordecaiPostureStateMachine::EnterPostureBroken()
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority() || !ASC || !System)
	{
		return;
	}

	SetStateTag(MordecaiGameplayTags::State_KnockedDown, false);
	SetStateTag(MordecaiGameplayTags::State_PostureBroken, true);
	System->EnterPostureBroken();
	if (Callbacks.OnEnterVulnerability)
	{
		Callbacks.OnEnterVulnerability();
	}

	if (UWorld* World = GetWorld())
	{
		if (UObject* TimerContext = TimerContextObject.Get())
		{
			World->GetTimerManager().ClearTimer(PostureBrokenTimerHandle);
			World->GetTimerManager().SetTimer(
				PostureBrokenTimerHandle,
				FTimerDelegate::CreateWeakLambda(TimerContext, [this]() { ExitPostureBroken(); }),
				System->GetPostureBrokenDurationSeconds(),
				false);
		}
	}
}

void FMordecaiPostureStateMachine::ExitPostureBroken()
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority() || !ASC || !System)
	{
		return;
	}

	SetStateTag(MordecaiGameplayTags::State_PostureBroken, false);
	const float MaxPosture =
		ASC->GetNumericAttribute(UMordecaiAttributeSet::GetMaxPostureAttribute());
	System->ExitPostureBroken(MaxPosture);
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetPostureAttribute(), MaxPosture);
	if (Callbacks.OnExitVulnerability)
	{
		Callbacks.OnExitVulnerability();
	}
}

void FMordecaiPostureStateMachine::EnterKnockDown()
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority() || !ASC || !System)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PostureBrokenTimerHandle);
	}
	SetStateTag(MordecaiGameplayTags::State_KnockedDown, true);
	SetStateTag(MordecaiGameplayTags::State_PostureBroken, false);
	System->EnterKnockDown();
	if (Callbacks.OnEnterVulnerability)
	{
		Callbacks.OnEnterVulnerability();
	}

	if (UWorld* World = GetWorld())
	{
		if (UObject* TimerContext = TimerContextObject.Get())
		{
			World->GetTimerManager().ClearTimer(KnockDownTimerHandle);
			World->GetTimerManager().SetTimer(
				KnockDownTimerHandle,
				FTimerDelegate::CreateWeakLambda(TimerContext, [this]() { ExitKnockDown(); }),
				System->GetKnockDownDurationSeconds(),
				false);
		}
	}
}

void FMordecaiPostureStateMachine::ExitKnockDown()
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority() || !ASC || !System)
	{
		return;
	}

	SetStateTag(MordecaiGameplayTags::State_KnockedDown, false);
	const float MaxPosture =
		ASC->GetNumericAttribute(UMordecaiAttributeSet::GetMaxPostureAttribute());
	System->ExitKnockDown(MaxPosture);
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetPostureAttribute(), MaxPosture);
	if (Callbacks.OnExitVulnerability)
	{
		Callbacks.OnExitVulnerability();
	}
}

void FMordecaiPostureStateMachine::EnterParried()
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority() || !ASC || !System)
	{
		return;
	}

	SetStateTag(MordecaiGameplayTags::State_Parried, true);
	if (Callbacks.OnEnterParried)
	{
		Callbacks.OnEnterParried();
	}

	if (UWorld* World = GetWorld())
	{
		if (UObject* TimerContext = TimerContextObject.Get())
		{
			World->GetTimerManager().ClearTimer(ParriedTimerHandle);
			World->GetTimerManager().SetTimer(
				ParriedTimerHandle,
				FTimerDelegate::CreateWeakLambda(TimerContext, [this]() { ExitParried(); }),
				System->GetParriedDurationSeconds(),
				false);
		}
	}
}

void FMordecaiPostureStateMachine::ExitParried()
{
	SetStateTag(MordecaiGameplayTags::State_Parried, false);
}

void FMordecaiPostureStateMachine::SetStateTag(const FGameplayTag StateTag, const bool bEnabled)
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || !StateTag.IsValid())
	{
		return;
	}

	ASC->SetLooseGameplayTagCount(
		StateTag,
		bEnabled ? 1 : 0,
		EGameplayTagReplicationState::TagOnly);
}

void FMordecaiPostureStateMachine::RegeneratePosture(const float DeltaTime)
{
	UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UMordecaiPostureSystem* System = PostureSystem.Get();
	if (!HasAuthority()
		|| !ASC
		|| !System
		|| DeltaTime <= 0.f
		|| ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Dead)
		|| ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken)
		|| ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_KnockedDown))
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World || !System->IsRegenAllowed(static_cast<double>(World->GetTimeSeconds())))
	{
		return;
	}

	const float CurrentPosture =
		ASC->GetNumericAttribute(UMordecaiAttributeSet::GetPostureAttribute());
	const float MaxPosture =
		ASC->GetNumericAttribute(UMordecaiAttributeSet::GetMaxPostureAttribute());
	if (CurrentPosture >= MaxPosture)
	{
		return;
	}

	const float RecoveryMultiplier = FMath::Max(
		0.f,
		ASC->GetNumericAttribute(
			UMordecaiAttributeSet::GetPostureRecoveryMultiplierAttribute()));
	const float RegenAmount = System->ComputeRegenAmount(DeltaTime) * RecoveryMultiplier;
	if (RegenAmount > 0.f)
	{
		ASC->SetNumericAttributeBase(
			UMordecaiAttributeSet::GetPostureAttribute(),
			FMath::Min(CurrentPosture + RegenAmount, MaxPosture));
	}
}

void FMordecaiPostureStateMachine::ClearStates()
{
	if (!HasAuthority())
	{
		return;
	}

	ClearTimers();
	SetStateTag(MordecaiGameplayTags::State_PostureBroken, false);
	SetStateTag(MordecaiGameplayTags::State_KnockedDown, false);
	SetStateTag(MordecaiGameplayTags::State_Parried, false);
	SetStateTag(MordecaiGameplayTags::State_Riposte, false);
	if (UMordecaiPostureSystem* System = PostureSystem.Get())
	{
		System->Reset();
	}
	if (Callbacks.OnClearStates)
	{
		Callbacks.OnClearStates();
	}
}

bool FMordecaiPostureStateMachine::HasAuthority() const
{
	const AActor* Owner = OwnerActor.Get();
	return Owner != nullptr && Owner->HasAuthority();
}

UWorld* FMordecaiPostureStateMachine::GetWorld() const
{
	const AActor* Owner = OwnerActor.Get();
	return Owner ? Owner->GetWorld() : nullptr;
}
