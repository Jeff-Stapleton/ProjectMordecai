// Project Mordecai — constant-force task with source-ID visibility.

#pragma once

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"

#include "MordecaiAbilityTask_ApplyRootMotionConstantForce.generated.h"

/**
 * Keeps the engine task's root-motion source ID available to the owning
 * ability so same-name sources cannot be mistaken for one another.
 */
UCLASS()
class LYRAGAME_API UMordecaiAbilityTask_ApplyRootMotionConstantForce
	: public UAbilityTask_ApplyRootMotionConstantForce
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Ability|Tasks",
		meta = (HidePin = "OwningAbility", DefaultToSelf = "OwningAbility",
			BlueprintInternalUseOnly = "TRUE"))
	static UMordecaiAbilityTask_ApplyRootMotionConstantForce*
		ApplyMordecaiRootMotionConstantForce(
			UGameplayAbility* OwningAbility,
			FName TaskInstanceName,
			FVector InWorldDirection,
			float InStrength,
			float InDuration,
			bool bInIsAdditive,
			UCurveFloat* InStrengthOverTime,
			ERootMotionFinishVelocityMode VelocityOnFinishMode,
			FVector SetVelocityOnFinish,
			float ClampVelocityOnFinish,
			bool bInEnableGravity);

	uint16 GetRootMotionSourceId() const { return RootMotionSourceID; }
};
