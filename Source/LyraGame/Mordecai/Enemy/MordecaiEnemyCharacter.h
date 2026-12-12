// Project Mordecai — Enemy Character (US-050)

#pragma once

#include "Character/LyraCharacter.h"
#include "GameplayTagContainer.h"
#include "Mordecai/Combat/MordecaiPostureStateMachine.h"

#include "MordecaiEnemyCharacter.generated.h"

/** Enemy content and behaviour problems (US-084). Errors here surface in every playtest's log_errors check. */
LYRAGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogMordecaiEnemy, Log, All);

class UMordecaiAbilitySystemComponent;
class UMordecaiAttributeSet;
class UMordecaiAttackProfileDataAsset;
class UMordecaiPostureSystem;
class UMordecaiEnemyIndicatorComponent;
class UArrowComponent;
class UStaticMeshComponent;
class UGameplayAbility;
class APlayerState;
struct FOnAttributeChangeData;

/**
 * Enemy encounter tier (Tin Tally EnemyTag / BossBar rules, US-110).
 * Bosses render via BossBar rather than EnemyTag.
 */
UENUM(BlueprintType)
enum class EMordecaiEnemyTier : uint8
{
	Basic,
	Elite,
	Champion,
	Miniboss,
	Boss,
	Summon
};

/**
 * AMordecaiEnemyCharacter
 *
 * Base enemy character that can receive damage, die, and have its posture broken.
 * Owns its own ASC directly (not on PlayerState like the player character).
 * This is a "training dummy" — AI behavior is added in US-051.
 *
 * See: US-050, enemy_archetypes_v1.md, combat_system_v1.md
 */
UCLASS()
class LYRAGAME_API AMordecaiEnemyCharacter : public ALyraCharacter
{
	GENERATED_BODY()

public:
	AMordecaiEnemyCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	// IAbilitySystemInterface — returns the enemy's own ASC (bypasses PawnExtComponent)
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	// --- Configurable Base Stats (AC-050.10) ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	float DefaultMaxHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	float DefaultMaxPosture = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	float DefaultMoveSpeed = 400.f;

	/** Encounter tier driving EnemyTag diamond count / Summon treatment / BossBar exclusion (US-110). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	EMordecaiEnemyTier EnemyTier = EMordecaiEnemyTier::Basic;

	/** Optional player-facing name for EnemyTag. Empty hides the name pill instead of leaking internal actor names. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	FText EnemyDisplayName;

	/** Abilities to grant when this enemy spawns. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;

	/** Attack profiles for the enemy's melee attack (set on instanced ability after granting). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mordecai|Enemy")
	TArray<TObjectPtr<UMordecaiAttackProfileDataAsset>> EnemyAttackProfiles;

	// --- State Queries ---

	/** Returns true if the enemy has the Mordecai.State.Dead tag. */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Enemy")
	bool IsDead() const;

	/** True when a visible skeletal or static mesh component has a mesh asset, so a player can see this enemy. */
	bool HasVisibleMesh() const;

	/**
	 * US-084 (AC-084.3): log a LogMordecaiEnemy error for content a playable enemy needs and lacks: attack
	 * profiles, a visible mesh. US-085 (issue #18): also for base stats that differ from its class's (a placed
	 * instance override). Called from BeginPlay. Returns true when nothing is wrong.
	 */
	bool ValidateContent() const;

	// --- Accessors ---

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Enemy")
	UMordecaiAttributeSet* GetMordecaiAttributeSet() const { return AttributeSet; }

	UMordecaiPostureSystem* GetPostureSystem() const { return PostureSystem; }

	UFUNCTION(BlueprintCallable, Category = "Mordecai|Enemy")
	UArrowComponent* GetFacingArrow() const { return FacingArrowComponent; }

	// --- State Transitions ---

	/** Enter death state: apply State_Dead tag, disable movement/collision, broadcast Event_Death, and tell the game
	 *  mode who killed it (Killer: the player whose damage did, or null). Called automatically when Health <= 0. Safe to
	 *  call externally (e.g., instakill). Does nothing for an enemy that is already dead. */
	void EnterDeathState(APlayerState* Killer = nullptr);

	/** Issue #6: the player whose effect made this Health change (the effect context's instigator or effect causer),
	 *  or null: the enemy itself, another enemy, or a change with no effect (the environment, a direct set). */
	static APlayerState* FindPlayerKiller(const FOnAttributeChangeData& Data);

	/** Enter posture broken state: apply State_PostureBroken tag, start recovery timer.
	 *  Called automatically when Posture <= 0. */
	void EnterPostureBrokenState();

	/** Exit posture broken state: remove tag, reset posture to MaxPosture. */
	void ExitPostureBrokenState();

	/** Replace PostureBroken with KnockedDown and recover after the configured duration. */
	void EnterKnockDownState();
	void ExitKnockDownState();

	/** Apply/expire the timed Parried state on the authoritative enemy. */
	void EnterParriedState();
	void ExitParriedState();

	/** Tag-only replicated posture-state mutation. No-op without authority. */
	void SetPostureRuntimeState(FGameplayTag StateTag, bool bEnabled);

	/** Cancel an active melee ability before its windup can land. */
	void CancelInFlightMelee();

	/** One authoritative regeneration step, scaled by PostureRecoveryMultiplier. */
	void RegeneratePosture(float DeltaTime);

	/** Clear timers and all break/parry/riposte/knockdown tags. */
	void ClearPostureRuntimeStates();

	/** Initialize ASC, attributes, tags, and delegates. Idempotent — safe to call multiple times. */
	void InitializeAbilitySystem();

	/** Reset this enemy for arena replay. Restores health/posture, removes death state,
	 *  re-enables collision and movement. Called by GameMode::ResetArena(). */
	void ResetForArena();

protected:
	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaTime) override;

	//~ ALyraCharacter: Mordecai.State.Airborne follows the movement mode, as for the player (US-101, AC-003.7)
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode) override;

	// Attribute change handlers (bound to ASC delegates in InitializeAbilitySystem)
	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void OnPostureChanged(const FOnAttributeChangeData& Data);

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mordecai|Enemy", Meta = (AllowPrivateAccess = true))
	TObjectPtr<UMordecaiAbilitySystemComponent> EnemyAbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UMordecaiAttributeSet> AttributeSet;

	UPROPERTY()
	TObjectPtr<UMordecaiPostureSystem> PostureSystem;

	/** Enemy indicator component for world-space health/status display (US-064). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mordecai|Enemy", Meta = (AllowPrivateAccess = true))
	TObjectPtr<UMordecaiEnemyIndicatorComponent> EnemyIndicatorComponent;

	/** Owner-agnostic facing indicator (issue #17). It has no collision, tick, navigation or replication cost. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mordecai|Enemy", Meta = (AllowPrivateAccess = true))
	TObjectPtr<UArrowComponent> FacingArrowComponent;

	/**
	 * The body players see (US-085, issue #19). Empty on the native class: each enemy Blueprint sets its mesh. It never
	 * collides; the capsule alone blocks and takes hits. Hidden while the enemy is dead.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mordecai|Enemy", Meta = (AllowPrivateAccess = true))
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	bool bAbilitySystemInitialized = false;
	FMordecaiPostureStateMachine PostureStateMachine;

	void ConfigurePostureStateMachine();
	void GrantDefaultAbilities();
};
