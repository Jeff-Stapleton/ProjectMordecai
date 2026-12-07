// Project Mordecai — shared authoritative posture state machine (enemies & player)

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "Templates/Function.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class UAbilitySystemComponent;
class UMordecaiPostureSystem;
class UObject;
class UWorld;

/**
 * Shared authority-only posture state machine used by both AMordecaiEnemyCharacter
 * and UMordecaiPostureRuntimeComponent (player). Owns break, knockdown, parried
 * timers, TagOnly loose state tags, stagger-damage knockdown accumulation,
 * and posture regeneration so enemy and player behavior cannot drift.
 */
class LYRAGAME_API FMordecaiPostureStateMachine
{
public:
	struct FCallbacks
	{
		TFunction<void()> OnEnterVulnerability;
		TFunction<void()> OnExitVulnerability;
		TFunction<void()> OnEnterParried;
		TFunction<void()> OnClearStates;
	};

	void Configure(
		AActor* InOwnerActor,
		UObject* InTimerContextObject,
		UAbilitySystemComponent* InAbilitySystemComponent,
		UMordecaiPostureSystem* InPostureSystem,
		FCallbacks InCallbacks = FCallbacks{});

	void ClearTimers();
	void Reset();

	void HandlePostureChanged(float OldValue, float NewValue);
	void HandleHostileHealthDamage(float DamageTaken);

	void EnterPostureBroken();
	void ExitPostureBroken();

	void EnterKnockDown();
	void ExitKnockDown();

	void EnterParried();
	void ExitParried();

	void SetStateTag(FGameplayTag StateTag, bool bEnabled);
	void RegeneratePosture(float DeltaTime);
	void ClearStates();

private:
	bool HasAuthority() const;
	UWorld* GetWorld() const;

	TWeakObjectPtr<AActor> OwnerActor;
	TWeakObjectPtr<UObject> TimerContextObject;
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	TWeakObjectPtr<UMordecaiPostureSystem> PostureSystem;
	FCallbacks Callbacks;

	FTimerHandle PostureBrokenTimerHandle;
	FTimerHandle KnockDownTimerHandle;
	FTimerHandle ParriedTimerHandle;
};
