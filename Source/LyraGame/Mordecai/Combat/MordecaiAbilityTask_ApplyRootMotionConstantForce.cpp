// Project Mordecai — constant-force task with source-ID visibility.

#include "Mordecai/Combat/MordecaiAbilityTask_ApplyRootMotionConstantForce.h"

#include "AbilitySystemGlobals.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiAbilityTask_ApplyRootMotionConstantForce)

UMordecaiAbilityTask_ApplyRootMotionConstantForce*
UMordecaiAbilityTask_ApplyRootMotionConstantForce::ApplyMordecaiRootMotionConstantForce(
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
	bool bInEnableGravity)
{
	UAbilitySystemGlobals::NonShipping_ApplyGlobalAbilityScaler_Duration(InDuration);

	UMordecaiAbilityTask_ApplyRootMotionConstantForce* Task =
		NewAbilityTask<UMordecaiAbilityTask_ApplyRootMotionConstantForce>(
			OwningAbility, TaskInstanceName);
	Task->ForceName = TaskInstanceName;
	Task->WorldDirection = InWorldDirection.GetSafeNormal();
	Task->Strength = InStrength;
	Task->Duration = InDuration;
	Task->bIsAdditive = bInIsAdditive;
	Task->StrengthOverTime = InStrengthOverTime;
	Task->FinishVelocityMode = VelocityOnFinishMode;
	Task->FinishSetVelocity = SetVelocityOnFinish;
	Task->FinishClampVelocity = ClampVelocityOnFinish;
	Task->bEnableGravity = bInEnableGravity;
	Task->SharedInitAndApply();
	return Task;
}
