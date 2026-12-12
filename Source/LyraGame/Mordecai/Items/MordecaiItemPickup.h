// Project Mordecai — Item Pickup Actor (US-079, US-110)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Mordecai/UI/MordecaiPickupLabelWidget.h"
#include "Mordecai/Weapons/MordecaiWeaponTypes.h"

#include "MordecaiItemPickup.generated.h"

class UMordecaiItemDefinition;
class UMordecaiPauseMenuSubsystem;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 * AMordecaiItemPickup
 *
 * World actor representing an item lying on the ground. Press-to-pickup
 * (US-079 revised): overlapping AMordecaiCharacter's sphere trigger registers
 * this pickup with the character's UMordecaiPickupInteractionComponent; the
 * actual pickup happens when the player presses Interact and the component
 * calls ExecutePickup().
 *
 * Server-authoritative: ExecutePickup only runs with authority; the actor is
 * replicated so destruction propagates to clients.
 *
 * Visuals (US-110): optional display mesh plus a screen-space Tin Tally
 * UWidgetComponent (NameTag) hosting UMordecaiPickupLabelWidget. Replaces the
 * legacy UTextRenderComponent NameLabel completely (AC-110.5). Screen-space
 * projection always faces the camera square and reads left to right.
 */
UCLASS(BlueprintType)
class LYRAGAME_API AMordecaiItemPickup : public AActor
{
	GENERATED_BODY()

public:
	AMordecaiItemPickup();

	/**
	 * PM call (2026-12-08): single named distance threshold beyond which PickupLabel
	 * compresses to its Far state (rarity band + socket only), matching the design card's
	 * example value so it can be tuned in one place later.
	 */
	static constexpr float PickupLabelFarThresholdCm = 1400.0f;

	/** The item this pickup grants. Null definition makes ExecutePickup a safe no-op. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Pickup")
	TObjectPtr<UMordecaiItemDefinition> ItemDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Pickup", meta = (ClampMin = 1))
	int32 Quantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|Pickup")
	bool bDestroyOnPickup = true;

	/**
	 * Grant the item to the collector's inventory (auto-store routing included).
	 * Authority-only; safe no-op (returns false) on null definition, null
	 * collector, missing inventory component, or non-authority.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mordecai|Pickup")
	bool ExecutePickup(AActor* Collector);

	/** Identification-aware display name (partial info for unidentified items). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Pickup")
	FText GetItemDisplayName() const;

	/** True when this pickup represents an unidentified item (US-110 UnknownMark). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Pickup")
	bool IsItemUnidentified() const;

	/** Item rarity tier for the PickupLabel rarity band & tally socket. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Pickup")
	EMordecaiItemRarity GetItemRarity() const;

	/** Trigger radius, used by the server RPC's range re-validation. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Pickup")
	float GetTriggerRadius() const;

	/** Called by UMordecaiPickupInteractionComponent::EvaluateFocus when focus enters/leaves this pickup. */
	void SetLabelFocused(bool bInFocused);

	/** Updates Far vs Near state from a distance measurement (Focused takes precedence). */
	void UpdateLabelDistance(float DistanceCm);

	/** Current presentation state of the Tin Tally PickupLabel. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mordecai|Pickup")
	EMordecaiPickupLabelState GetLabelState() const { return LabelState; }

	USphereComponent* GetPickupTrigger() const { return PickupTrigger; }
	UStaticMeshComponent* GetDisplayMesh() const { return DisplayMesh; }
	UWidgetComponent* GetNameTag() const { return NameTag; }
	UMordecaiPickupLabelWidget* GetPickupLabelWidget() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	UPROPERTY(VisibleAnywhere, Category = "Mordecai|Pickup")
	TObjectPtr<USceneComponent> Root;

	/** Proximity trigger (default 120cm) — drives interaction registration, not pickup itself. */
	UPROPERTY(VisibleAnywhere, Category = "Mordecai|Pickup")
	TObjectPtr<USphereComponent> PickupTrigger;

	/** Optional placeholder visual — mesh assigned per-instance (placement script / BP). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mordecai|Pickup", Meta = (AllowPrivateAccess = true))
	TObjectPtr<UStaticMeshComponent> DisplayMesh;

	/** Screen-space Tin Tally enamel pickup tag hosting UMordecaiPickupLabelWidget (US-110, AC-110.5). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mordecai|Pickup", Meta = (AllowPrivateAccess = true))
	TObjectPtr<UWidgetComponent> NameTag;

	void RefreshNameTag();
	void EvaluateDistanceTimer();
	void BindPauseMenu();
	void UnbindPauseMenu();
	void HandlePauseMenuOpenChanged(bool bIsOpen);

	TWeakObjectPtr<UMordecaiPauseMenuSubsystem> BoundPauseMenuSubsystem;
	FDelegateHandle PauseMenuOpenChangedHandle;
	bool bSuppressedByPauseMenu = false;

	EMordecaiPickupLabelState LabelState = EMordecaiPickupLabelState::Near;
	bool bLabelFocused = false;
	FTimerHandle DistanceCheckTimer;
};
