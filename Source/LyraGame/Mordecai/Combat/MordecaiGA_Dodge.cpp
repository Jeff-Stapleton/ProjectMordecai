// Project Mordecai — Dodge Gameplay Ability (US-005)

#include "Mordecai/Combat/MordecaiGA_Dodge.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiGA_MeleeAttack.h"
#include "Mordecai/Combat/MordecaiStaminaRuntimeComponent.h"
#include "Mordecai/Combat/MordecaiStaminaSystem.h"
#include "Mordecai/MordecaiCharacter.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "Mordecai/Combat/MordecaiAbilityTask_ApplyRootMotionConstantForce.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogMordecaiDodge, Log, All);

namespace
{
	// FTimerManager treats non-positive rates as timer clears. Keep malformed
	// tuning or status modifiers from silently removing the cooldown entirely.
	constexpr float MinimumDodgeCooldownSeconds = 0.001f;
	// Target data is one small direction payload. A quarter second tolerates
	// several frames plus ordinary client/server latency without leaving the
	// authoritative ability active indefinitely when the client never replies.
	constexpr float DirectionTargetDataTimeoutSeconds = 0.25f;
}

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

UMordecaiGA_Dodge::UMordecaiGA_Dodge(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// Prevent dodge while already dodging
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Dodging);

	// AC-005.10: Block dodge during cooldown
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_DodgeCooldown);

	// AC-005.11: Block dodge during posture broken (staggered)
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_PostureBroken);

	// AC-007.8: Block dodge during knocked down
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_KnockedDown);

	// AC-006.14: no dodging out of a parry whiff lock; US-083: none from a dead player
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_ParryWhiff);
	ActivationBlockedTags.AddTag(MordecaiGameplayTags::State_Dead);

	// AC-005.12: Dodge is NOT blocked by Rooted
	// (intentionally omitted from ActivationBlockedTags)
}

// ---------------------------------------------------------------------------
// Direction Computation (AC-005.4)
// ---------------------------------------------------------------------------

FVector UMordecaiGA_Dodge::ComputeDodgeDirection(const FVector& MovementInput, const FVector& CharacterForward)
{
	// If there's meaningful movement input, dodge in that direction
	if (MovementInput.SizeSquared2D() > KINDA_SMALL_NUMBER)
	{
		FVector Dir = MovementInput;
		Dir.Z = 0.f;
		return Dir.GetSafeNormal();
	}

	// No input: dodge backward (opposite of character facing)
	FVector Backward = -CharacterForward;
	Backward.Z = 0.f;
	return Backward.GetSafeNormal();
}

FVector UMordecaiGA_Dodge::ValidateDodgeDirectionPayload(
	const FVector& PayloadDirection,
	const FVector& CharacterForward)
{
	const bool bFinite =
		FMath::IsFinite(PayloadDirection.X)
		&& FMath::IsFinite(PayloadDirection.Y)
		&& FMath::IsFinite(PayloadDirection.Z);
	FVector FlatDirection = PayloadDirection;
	FlatDirection.Z = 0.f;
	const float PayloadSizeSquared = PayloadDirection.SizeSquared();
	const float FlatSizeSquared = FlatDirection.SizeSquared();
	if (!bFinite
		|| FlatSizeSquared <= KINDA_SMALL_NUMBER
		|| PayloadSizeSquared > FMath::Square(1.01f))
	{
		return ComputeDodgeDirection(FVector::ZeroVector, CharacterForward);
	}
	return FlatDirection.GetSafeNormal();
}

// ---------------------------------------------------------------------------
// Impulse Computation (AC-005.5)
// ---------------------------------------------------------------------------

FVector UMordecaiGA_Dodge::ComputeImpulseVelocity(const FVector& Direction) const
{
	if (DodgeDurationMs <= 0.f) return FVector::ZeroVector;

	const float Speed =
		DodgeDistanceCm * ActivationStaminaTierMultiplier /
		(DodgeDurationMs / 1000.f);
	return Direction.GetSafeNormal() * Speed;
}

// ---------------------------------------------------------------------------
// Phase Management
// ---------------------------------------------------------------------------

void UMordecaiGA_Dodge::TransitionToDodgePhase(EMordecaiDodgePhase NewPhase)
{
	CurrentDodgePhase = NewPhase;
}

void UMordecaiGA_Dodge::EndPerfectDodgeWindow()
{
	bPerfectDodgeActive = false;
}

// ---------------------------------------------------------------------------
// Tag Accessors
// ---------------------------------------------------------------------------

bool UMordecaiGA_Dodge::HasActivationBlockedTag(const FGameplayTag& Tag) const
{
	return ActivationBlockedTags.HasTag(Tag);
}

bool UMordecaiGA_Dodge::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(
		Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	UAbilitySystemComponent* ASC = ActorInfo
		? ActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	const UMordecaiGA_MeleeAttack* Melee =
		UMordecaiGA_MeleeAttack::FindActiveMelee(ASC);
	return !Melee || Melee->CanCancelIntoDodge();
}

bool UMordecaiGA_Dodge::NotifySuccessfulEvade()
{
	if (!bPerfectDodgeActive || bPerfectDodgeRewardGranted)
	{
		return false;
	}
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!AvatarActor || !AvatarActor->HasAuthority() || !ASC)
	{
		return false;
	}

	bPerfectDodgeRewardGranted = true;
	ASC->ApplyModToAttribute(
		UMordecaiAttributeSet::GetStaminaAttribute(),
		EGameplayModOp::Additive,
		PerfectDodgeStaminaRefund);
	if (AMordecaiCharacter* Character = Cast<AMordecaiCharacter>(AvatarActor))
	{
		Character->ClientShowPerfectDodgeFeedback();
	}

	FGameplayEventData EventData;
	EventData.EventTag = MordecaiGameplayTags::Event_PerfectAction;
	EventData.Instigator = AvatarActor;
	EventData.Target = AvatarActor;
	ASC->HandleGameplayEvent(
		MordecaiGameplayTags::Event_PerfectAction,
		&EventData);
	return true;
}

// ---------------------------------------------------------------------------
// Ability Activation (AC-005.1, AC-005.2)
// ---------------------------------------------------------------------------

void UMordecaiGA_Dodge::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (UMordecaiGA_MeleeAttack* Melee =
		UMordecaiGA_MeleeAttack::FindActiveMelee(
			ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
	{
		if (!Melee->TryCancelIntoDodge())
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
	}
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UAbilitySystemComponent* ASC =
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	DirectionTargetDataDelegateHandle = ASC->AbilityTargetDataSetDelegate(
		CurrentSpecHandle,
		CurrentActivationInfo.GetActivationPredictionKey()).AddUObject(
			this, &ThisClass::OnDodgeDirectionReady);

	if (ActorInfo->IsLocallyControlled())
	{
		FVector MovementInput = FVector::ZeroVector;
		FVector Forward = FVector::ForwardVector;
		if (const ACharacter* Character =
			Cast<ACharacter>(GetAvatarActorFromActorInfo()))
		{
			Forward = Character->GetActorForwardVector();
			if (const UCharacterMovementComponent* Movement =
				Character->GetCharacterMovement())
			{
				MovementInput = Movement->GetLastInputVector();
			}
		}
		const FVector LocalDirection =
			ComputeDodgeDirection(MovementInput, Forward);
		FGameplayAbilityTargetData_LocationInfo* DirectionData =
			new FGameplayAbilityTargetData_LocationInfo();
		DirectionData->SourceLocation.LocationType =
			EGameplayAbilityTargetingLocationType::LiteralTransform;
		DirectionData->SourceLocation.LiteralTransform =
			FTransform(FVector::ZeroVector);
		DirectionData->TargetLocation.LocationType =
			EGameplayAbilityTargetingLocationType::LiteralTransform;
		DirectionData->TargetLocation.LiteralTransform =
			FTransform(LocalDirection);
		OnDodgeDirectionReady(
			FGameplayAbilityTargetDataHandle(DirectionData),
			FGameplayTag());
	}
	else
	{
		// Target data may have arrived before server activation.
		ASC->CallReplicatedTargetDataDelegatesIfSet(
			CurrentSpecHandle,
			CurrentActivationInfo.GetActivationPredictionKey());
		if (!bDodgeStarted)
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(
					DirectionTargetDataTimeoutTimerHandle,
					this, &ThisClass::OnDodgeDirectionTimedOut,
					DirectionTargetDataTimeoutSeconds,
					false);
			}
			else
			{
				OnDodgeDirectionTimedOut();
			}
		}
	}
}

void UMordecaiGA_Dodge::OnDodgeDirectionReady(
	const FGameplayAbilityTargetDataHandle& InData,
	FGameplayTag ApplicationTag)
{
	if (bDodgeStarted || !CurrentActorInfo)
	{
		return;
	}
	UAbilitySystemComponent* ASC =
		GetAbilitySystemComponentFromActorInfo();
	if (!ASC)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			DirectionTargetDataTimeoutTimerHandle);
	}
	const bool bPredictingClient =
		CurrentActorInfo->IsLocallyControlled()
		&& !CurrentActorInfo->IsNetAuthority();
	FScopedPredictionWindow ScopedPrediction(ASC, bPredictingClient);
	if (bPredictingClient)
	{
		ASC->CallServerSetReplicatedTargetData(
			CurrentSpecHandle,
			CurrentActivationInfo.GetActivationPredictionKey(),
			InData,
			ApplicationTag,
			ASC->ScopedPredictionKey);
	}

	FVector PayloadDirection = FVector::ZeroVector;
	if (InData.Num() == 1)
	{
		const FGameplayAbilityTargetData* Data = InData.Get(0);
		if (Data
			&& Data->GetScriptStruct()
				== FGameplayAbilityTargetData_LocationInfo::StaticStruct())
		{
			PayloadDirection = Data->GetEndPoint();
		}
	}
	const ACharacter* Character =
		Cast<ACharacter>(GetAvatarActorFromActorInfo());
	const FVector Forward =
		Character ? Character->GetActorForwardVector() : FVector::ForwardVector;
	StartDodgeFromDirection(
		ValidateDodgeDirectionPayload(PayloadDirection, Forward));
	ASC->ConsumeClientReplicatedTargetData(
		CurrentSpecHandle,
		CurrentActivationInfo.GetActivationPredictionKey());
}

void UMordecaiGA_Dodge::OnDodgeDirectionTimedOut()
{
	if (bDodgeStarted || !CurrentActorInfo)
	{
		return;
	}

	const ACharacter* Character =
		Cast<ACharacter>(GetAvatarActorFromActorInfo());
	const FVector Forward =
		Character ? Character->GetActorForwardVector() : FVector::ForwardVector;
	UE_LOG(LogMordecaiDodge, Warning,
		TEXT("Client dodge direction did not arrive within %.0f ms; using opposite-facing fallback"),
		DirectionTargetDataTimeoutSeconds * 1000.f);
	StartDodgeFromDirection(
		ComputeDodgeDirection(FVector::ZeroVector, Forward));

	if (UAbilitySystemComponent* ASC =
		GetAbilitySystemComponentFromActorInfo())
	{
		ASC->ConsumeClientReplicatedTargetData(
			CurrentSpecHandle,
			CurrentActivationInfo.GetActivationPredictionKey());
	}
}

void UMordecaiGA_Dodge::StartDodgeFromDirection(const FVector& InDirection)
{
	bDodgeStarted = true;

	// Snapshot before paying this dodge's cost: the action uses the tier the
	// player saw when they committed.
	ActivationStaminaTierMultiplier =
		UMordecaiStaminaSystem::GetTierMultiplierFromASC(
			GetAbilitySystemComponentFromActorInfo());

	// AC-005.6: Consume stamina on activation (even if stamina is at 0)
	ApplyStaminaCost();

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (ACharacter* Character = Cast<ACharacter>(AvatarActor))
	{
		DodgeStartLocation = Character->GetActorLocation();
		DodgeStartRotation = Character->GetActorRotation();
	}

	// AC-005.13: Direction is locked at activation — no steering mid-dodge
	DodgeDirection = InDirection;

	// AC-005.2: Apply Dodging tag for i-frames
	TransitionToDodgePhase(EMordecaiDodgePhase::Active);
	ApplyDodgingTag();

	// AC-005.8: Open the timing window. The HUD success tag is applied only if a
	// real incoming hit is evaded during this window.
	bPerfectDodgeActive = true;
	bPerfectDodgeRewardGranted = false;

	// AC-005.5: Apply movement impulse in dodge direction
	ApplyDodgeMovement();

	if (UWorld* World = GetWorld())
	{
		// Timer: end perfect dodge window after PerfectDodgeWindowMs
		if (PerfectDodgeWindowMs > 0.f)
		{
			World->GetTimerManager().SetTimer(
				PerfectDodgeTimerHandle,
				this, &UMordecaiGA_Dodge::OnPerfectDodgeWindowEnd,
				PerfectDodgeWindowMs / 1000.f,
				false);
		}
	}
}

void UMordecaiGA_Dodge::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	// Clear all timers
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			DirectionTargetDataTimeoutTimerHandle);
		World->GetTimerManager().ClearTimer(PerfectDodgeTimerHandle);
		World->GetTimerManager().ClearTimer(CooldownTimerHandle);
	}
	if (UAbilitySystemComponent* ASC =
		GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AbilityTargetDataSetDelegate(
			CurrentSpecHandle,
			CurrentActivationInfo.GetActivationPredictionKey()).Remove(
				DirectionTargetDataDelegateHandle);
		ASC->ConsumeClientReplicatedTargetData(
			CurrentSpecHandle,
			CurrentActivationInfo.GetActivationPredictionKey());
	}

	// Clean up tags based on current phase
	if (CurrentDodgePhase == EMordecaiDodgePhase::Active)
	{
		RemoveDodgingTag();
		StopDodgeMovement();
	}
	if (bPerfectDodgeActive)
	{
		bPerfectDodgeActive = false;
	}
	if (CurrentDodgePhase == EMordecaiDodgePhase::Cooldown)
	{
		RemoveDodgeCooldownTag();
	}

	CurrentDodgePhase = EMordecaiDodgePhase::None;
	DodgeDirection = FVector::ZeroVector;
	DodgeStartLocation = FVector::ZeroVector;
	DodgeStartRotation = FRotator::ZeroRotator;
	ActivationStaminaTierMultiplier = 1.f;
	bPerfectDodgeRewardGranted = false;
	bDodgeStarted = false;
	DodgeRootMotionTask = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------------
// Phase Callbacks
// ---------------------------------------------------------------------------

void UMordecaiGA_Dodge::OnDodgeComplete()
{
	// The root-motion task owns this duration and removes its source after this
	// delegate returns. Do not race it with a second world timer or snap the pawn.
	DodgeRootMotionTask = nullptr;
	RemoveDodgingTag();

	if (const ACharacter* Character =
		Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		const float Travel =
			FVector::Dist2D(DodgeStartLocation, Character->GetActorLocation());
		const float Expected =
			DodgeDistanceCm * ActivationStaminaTierMultiplier;
		const bool bWithinTolerance =
			FMath::IsNearlyEqual(Travel, Expected, Expected * 0.1f);
		if (bWithinTolerance)
		{
			UE_LOG(LogMordecaiDodge, Log,
				TEXT("Dodge travel measured %.2f cm (expected %.2f +/-10%%)"),
				Travel, Expected);
		}
		else
		{
			UE_LOG(LogMordecaiDodge, Warning,
				TEXT("Dodge travel measured %.2f cm outside expected %.2f +/-10%%"),
				Travel, Expected);
		}
	}

	if (bPerfectDodgeActive)
	{
		EndPerfectDodgeWindow();
	}

	// AC-005.10: Start cooldown period
	TransitionToDodgePhase(EMordecaiDodgePhase::Cooldown);
	ApplyDodgeCooldownTag();

	if (UWorld* World = GetWorld())
	{
		float RecoveryMultiplier = 1.f;
		// ActorInfo's ASC is the attribute owner: the PlayerState ASC for players
		// and the character ASC for enemies. The authority executes this path;
		// local prediction mirrors its current replicated attribute value.
		if (const UAbilitySystemComponent* ASC =
				GetAbilitySystemComponentFromActorInfo())
		{
			if (const UMordecaiAttributeSet* Attributes =
					ASC->GetSet<UMordecaiAttributeSet>())
			{
				RecoveryMultiplier =
					Attributes->GetDodgeRecoveryMultiplier();
			}
		}
		const float EffectiveCooldownSeconds = FMath::Max(
			(DodgeCooldownMs / 1000.f) * RecoveryMultiplier,
			MinimumDodgeCooldownSeconds);
		World->GetTimerManager().SetTimer(
			CooldownTimerHandle,
			this, &UMordecaiGA_Dodge::OnCooldownComplete,
			EffectiveCooldownSeconds,
			false);
	}
}

void UMordecaiGA_Dodge::OnPerfectDodgeWindowEnd()
{
	EndPerfectDodgeWindow();
}

void UMordecaiGA_Dodge::OnCooldownComplete()
{
	RemoveDodgeCooldownTag();
	TransitionToDodgePhase(EMordecaiDodgePhase::None);

	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

// ---------------------------------------------------------------------------
// Stamina (AC-005.6)
// ---------------------------------------------------------------------------

void UMordecaiGA_Dodge::ApplyStaminaCost()
{
	if (StaminaCost <= 0.f) return;
	if (!CurrentActorInfo) return;

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC) return;

	// Consume stamina — dodge always fires regardless of current stamina.
	UMordecaiStaminaRuntimeComponent::SpendStamina(ASC, StaminaCost);
}

// ---------------------------------------------------------------------------
// Movement (AC-005.5, AC-005.13)
// ---------------------------------------------------------------------------

void UMordecaiGA_Dodge::ApplyDodgeMovement()
{
	if (!CurrentActorInfo || DodgeDurationMs <= 0.f)
	{
		return;
	}
	const float DurationSeconds = GetDodgeDurationSeconds();
	const float Strength =
		DodgeDistanceCm * ActivationStaminaTierMultiplier / DurationSeconds;
	DodgeRootMotionTask =
		UMordecaiAbilityTask_ApplyRootMotionConstantForce::
			ApplyMordecaiRootMotionConstantForce(
			this,
			TEXT("MordecaiDodge"),
			DodgeDirection.GetSafeNormal(),
			Strength,
			DurationSeconds,
			false,
			nullptr,
			ERootMotionFinishVelocityMode::SetVelocity,
			FVector::ZeroVector,
			0.f,
			true);
	if (DodgeRootMotionTask)
	{
		// Constant-force sources default DisablePartialEndTick to preserve their
		// final velocity, which lets a low-FPS final frame overshoot Duration.
		// Dodge explicitly finishes at zero velocity, so allow CharacterMovement
		// to clamp the last simulation tick to the remaining source duration.
		if (const ACharacter* Character =
			Cast<ACharacter>(GetAvatarActorFromActorInfo()))
		{
			if (UCharacterMovementComponent* Movement =
				Character->GetCharacterMovement())
			{
				if (const TSharedPtr<FRootMotionSource> Source =
					Movement->GetRootMotionSourceByID(
						DodgeRootMotionTask->GetRootMotionSourceId()))
				{
					Source->Settings.UnSetFlag(
						ERootMotionSourceSettingsFlags::DisablePartialEndTick);
				}
			}
		}
		DodgeRootMotionTask->OnFinish.AddDynamic(
			this, &UMordecaiGA_Dodge::OnDodgeComplete);
		DodgeRootMotionTask->ReadyForActivation();
	}
}

void UMordecaiGA_Dodge::StopDodgeMovement()
{
	if (DodgeRootMotionTask)
	{
		DodgeRootMotionTask->EndTask();
		DodgeRootMotionTask = nullptr;
	}
}

// ---------------------------------------------------------------------------
// Tag Management
// ---------------------------------------------------------------------------

void UMordecaiGA_Dodge::ApplyDodgingTag()
{
	if (!CurrentActorInfo) return;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_Dodging);
	}
}

void UMordecaiGA_Dodge::RemoveDodgingTag()
{
	if (!CurrentActorInfo) return;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_Dodging);
	}
}

void UMordecaiGA_Dodge::ApplyDodgeCooldownTag()
{
	if (!CurrentActorInfo) return;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_DodgeCooldown);
	}
}

void UMordecaiGA_Dodge::RemoveDodgeCooldownTag()
{
	if (!CurrentActorInfo) return;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_DodgeCooldown);
	}
}
