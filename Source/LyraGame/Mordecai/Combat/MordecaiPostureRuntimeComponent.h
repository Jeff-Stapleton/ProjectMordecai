// Project Mordecai — authoritative player posture runtime (US-123, US-124)

#pragma once

#include "Components/ActorComponent.h"
#include "GameplayEffectTypes.h"
#include "Mordecai/Combat/MordecaiPostureStateMachine.h"

#include "MordecaiPostureRuntimeComponent.generated.h"

class UAbilitySystemComponent;
class UMordecaiPostureSystem;

/**
 * Observes the PlayerState ASC and owns authority-only player posture
 * regeneration, break, vulnerability, knockdown, lockout and recovery.
 */
UCLASS(ClassGroup = (Mordecai), meta = (BlueprintSpawnableComponent))
class LYRAGAME_API UMordecaiPostureRuntimeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMordecaiPostureRuntimeComponent(
		const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(
		float DeltaTime,
		ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BindToAbilitySystem();
	void UnbindFromAbilitySystem();
	void OnPostureChanged(const FOnAttributeChangeData& Data);
	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount);
	void ClearPostureRuntimeStates();
	void CancelActiveNonPassiveAbilities();
	void LockMovement();
	void UnlockMovement();
	bool IsEnemyDamage(const FOnAttributeChangeData& Data) const;

	UPROPERTY(Transient)
	TObjectPtr<UMordecaiPostureSystem> PostureSystem;

	FMordecaiPostureStateMachine PostureStateMachine;
	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	FDelegateHandle PostureChangedHandle;
	FDelegateHandle HealthChangedHandle;
	FDelegateHandle DeadTagChangedHandle;

	// Persists across death while State_Dead is active so UnlockMovement() does not
	// restore SavedMovementMode on a dead pawn; AMordecaiCharacter::HandlePlayerRespawn()
	// reuses the same pawn and removes State_Dead, triggering OnDeadTagChanged(0) ->
	// ClearPostureRuntimeStates() -> UnlockMovement() which clears this flag.
	// If respawn ever spawns a new pawn instead of reusing the existing pawn, reset
	// bMovementLocked/SavedMovementMode on State_Dead entry or on pawn replacement
	// (e.g. APlayerState::OnPawnSet / InitAbilityActorInfo) so the dead pawn's saved
	// movement mode is neither applied to the new pawn nor left stuck locked.
	bool bMovementLocked = false;
	uint8 SavedMovementMode = 0;
	uint8 SavedCustomMovementMode = 0;
};
