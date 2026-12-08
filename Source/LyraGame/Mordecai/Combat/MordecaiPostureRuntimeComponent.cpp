// Project Mordecai — authoritative player posture runtime (US-123, US-124)

#include "Mordecai/Combat/MordecaiPostureRuntimeComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/Abilities/LyraGameplayAbility.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiPostureSystem.h"
#include "Mordecai/Combat/MordecaiProjectile.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/MordecaiCharacter.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffectExtension.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiPostureRuntimeComponent)

UMordecaiPostureRuntimeComponent::UMordecaiPostureRuntimeComponent(
	const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UMordecaiPostureRuntimeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		SetComponentTickEnabled(false);
		return;
	}

	PostureSystem = NewObject<UMordecaiPostureSystem>(this);
	BindToAbilitySystem();
}

void UMordecaiPostureRuntimeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	PostureStateMachine.Reset();
	UnbindFromAbilitySystem();
	PostureSystem = nullptr;
	Super::EndPlay(EndPlayReason);
}

void UMordecaiPostureRuntimeComponent::BindToAbilitySystem()
{
	UAbilitySystemComponent* ASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC || BoundASC.Get() == ASC)
	{
		return;
	}

	UnbindFromAbilitySystem();
	PostureChangedHandle =
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetPostureAttribute())
		.AddUObject(this, &ThisClass::OnPostureChanged);
	HealthChangedHandle =
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ThisClass::OnHealthChanged);
	DeadTagChangedHandle =
		ASC->RegisterGameplayTagEvent(
			MordecaiGameplayTags::State_Dead,
			EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ThisClass::OnDeadTagChanged);
	BoundASC = ASC;

	FMordecaiPostureStateMachine::FCallbacks Callbacks;
	Callbacks.OnEnterVulnerability = [this]()
	{
		CancelActiveNonPassiveAbilities();
		LockMovement();
	};
	Callbacks.OnExitVulnerability = [this]() { UnlockMovement(); };
	Callbacks.OnClearStates = [this]() { UnlockMovement(); };
	PostureStateMachine.Configure(GetOwner(), this, ASC, PostureSystem, MoveTemp(Callbacks));
}

void UMordecaiPostureRuntimeComponent::UnbindFromAbilitySystem()
{
	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetPostureAttribute())
			.Remove(PostureChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute())
			.Remove(HealthChangedHandle);
		ASC->RegisterGameplayTagEvent(
			MordecaiGameplayTags::State_Dead,
			EGameplayTagEventType::NewOrRemoved)
			.Remove(DeadTagChangedHandle);
	}
	PostureStateMachine.Reset();
	PostureChangedHandle.Reset();
	HealthChangedHandle.Reset();
	DeadTagChangedHandle.Reset();
	BoundASC.Reset();
}

void UMordecaiPostureRuntimeComponent::OnPostureChanged(const FOnAttributeChangeData& Data)
{
	PostureStateMachine.HandlePostureChanged(Data.OldValue, Data.NewValue);
}

void UMordecaiPostureRuntimeComponent::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue < Data.OldValue && IsEnemyDamage(Data))
	{
		PostureStateMachine.HandleHostileHealthDamage(Data.OldValue - Data.NewValue);
	}
}

void UMordecaiPostureRuntimeComponent::OnDeadTagChanged(
	const FGameplayTag Tag,
	const int32 NewCount)
{
	ClearPostureRuntimeStates();
}

void UMordecaiPostureRuntimeComponent::ClearPostureRuntimeStates()
{
	PostureStateMachine.ClearStates();
}

void UMordecaiPostureRuntimeComponent::CancelActiveNonPassiveAbilities()
{
	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		TArray<FGameplayAbilitySpecHandle> AbilitiesToCancel;
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (!Spec.IsActive() || !Spec.Ability)
			{
				continue;
			}
			const ULyraGameplayAbility* LyraAbility =
				Cast<ULyraGameplayAbility>(Spec.Ability);
			if (LyraAbility
				&& LyraAbility->GetActivationPolicy()
					== ELyraAbilityActivationPolicy::OnSpawn)
			{
				continue;
			}
			AbilitiesToCancel.Add(Spec.Handle);
		}
		for (const FGameplayAbilitySpecHandle Handle : AbilitiesToCancel)
		{
			ASC->CancelAbilityHandle(Handle);
		}
	}
}

void UMordecaiPostureRuntimeComponent::LockMovement()
{
	UAbilitySystemComponent* ASC = BoundASC.Get();
	AMordecaiCharacter* Character =
		ASC ? Cast<AMordecaiCharacter>(ASC->GetAvatarActor()) : nullptr;
	UCharacterMovementComponent* Movement =
		Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	if (!bMovementLocked)
	{
		SavedMovementMode = static_cast<uint8>(Movement->MovementMode);
		SavedCustomMovementMode = Movement->CustomMovementMode;
		bMovementLocked = true;
	}
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_None);
}

void UMordecaiPostureRuntimeComponent::UnlockMovement()
{
	if (!bMovementLocked)
	{
		return;
	}
	UAbilitySystemComponent* ASC = BoundASC.Get();
	// While State_Dead is active, keep bMovementLocked set so death stays in MOVE_None;
	// HandlePlayerRespawn() removes State_Dead on the reused pawn, firing OnDeadTagChanged(0)
	// -> ClearPostureRuntimeStates() -> UnlockMovement() to clear bMovementLocked. If respawn
	// ever spawns a new pawn instead of reusing this one, clear bMovementLocked/SavedMovementMode
	// on State_Dead entry or pawn replacement so the old pawn's mode does not leak to the new pawn.
	if (!ASC
		|| ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Dead)
		|| ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken)
		|| ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_KnockedDown))
	{
		return;
	}

	AMordecaiCharacter* Character = Cast<AMordecaiCharacter>(ASC->GetAvatarActor());
	if (UCharacterMovementComponent* Movement =
		Character ? Character->GetCharacterMovement() : nullptr)
	{
		const EMovementMode RestoredMode =
			static_cast<EMovementMode>(SavedMovementMode);
		Movement->SetMovementMode(
			RestoredMode == MOVE_None ? MOVE_Walking : RestoredMode,
			SavedCustomMovementMode);
	}
	bMovementLocked = false;
}

bool UMordecaiPostureRuntimeComponent::IsEnemyDamage(
	const FOnAttributeChangeData& Data) const
{
	if (!Data.GEModData)
	{
		return false;
	}
	const FGameplayEffectContextHandle& Context =
		Data.GEModData->EffectSpec.GetEffectContext();
	if (const AMordecaiProjectile* SourceProjectile =
		Cast<AMordecaiProjectile>(Context.GetSourceObject()))
	{
		if (SourceProjectile->GetInstigatorTeamTag() == MordecaiGameplayTags::Team_Enemy)
		{
			return true;
		}
	}
	for (AActor* Actor : {
		Context.GetOriginalInstigator(),
		Context.GetEffectCauser() })
	{
		if (Cast<AMordecaiEnemyCharacter>(Actor))
		{
			return true;
		}
		if (const AMordecaiProjectile* CauserProjectile = Cast<AMordecaiProjectile>(Actor))
		{
			if (CauserProjectile->GetInstigatorTeamTag() == MordecaiGameplayTags::Team_Enemy)
			{
				return true;
			}
		}
		if (Actor && Cast<AMordecaiEnemyCharacter>(Actor->GetInstigator()))
		{
			return true;
		}
	}
	return false;
}

void UMordecaiPostureRuntimeComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!BoundASC.IsValid())
	{
		BindToAbilitySystem();
	}
	PostureStateMachine.RegeneratePosture(DeltaTime);
}
