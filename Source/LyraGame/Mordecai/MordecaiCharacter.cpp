// Project Mordecai

#include "MordecaiCharacter.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/MordecaiGameMode.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Mordecai/MordecaiHeroComponent.h"
#include "Mordecai/Camera/MordecaiCameraMode_Diorama.h"
#include "Mordecai/Combat/MordecaiHitDetectionSubsystem.h"
#include "Mordecai/Weapons/MordecaiEquipmentComponent.h"
#include "Mordecai/Weapons/MordecaiWeaponDataAsset.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"
#include "Mordecai/UI/MordecaiCombatFeedbackWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Camera/LyraCameraComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiCharacter)

namespace
{
	TConstArrayView<FGameplayTag> GetSprintInterruptTags()
	{
		static const FGameplayTag Tags[] = {
			MordecaiGameplayTags::State_Dodging.GetTag(),
			MordecaiGameplayTags::State_AttackCommitted.GetTag(),
			MordecaiGameplayTags::State_Blocking.GetTag(),
			MordecaiGameplayTags::State_Parrying.GetTag(),
			MordecaiGameplayTags::Status_MicroStunned.GetTag(),
			MordecaiGameplayTags::State_PostureBroken.GetTag(),
			MordecaiGameplayTags::State_KnockedDown.GetTag(),
			MordecaiGameplayTags::State_Dead.GetTag()
		};
		return Tags;
	}

	bool HasSprintInterrupt(const UAbilitySystemComponent* ASC)
	{
		if (!ASC)
		{
			return false;
		}
		for (const FGameplayTag& Tag : GetSprintInterruptTags())
		{
			if (ASC->HasMatchingGameplayTag(Tag))
			{
				return true;
			}
		}
		return false;
	}
}

AMordecaiCharacter::AMordecaiCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, WalkSpeed(600.0f)
	, SprintSpeedMultiplier(1.5f)
	, GroundAcceleration(2048.0f)
	, GroundDeceleration(2048.0f)
	, bIsSprinting(false)
{
	// Hero component: binds camera mode from PawnData and initializes input
	// Uses MordecaiHeroComponent to set DefaultInputMappings with IMC_Mordecai
	HeroComponent = CreateDefaultSubobject<UMordecaiHeroComponent>(TEXT("HeroComponent"));

	// Equipment component: manages weapon state + cycling (US-078)
	EquipmentComponent = CreateDefaultSubobject<UMordecaiEquipmentComponent>(TEXT("EquipmentComponent"));

	// Inventory + ledger (US-031) — unlimited carry flat list + auto-stored resource counts
	InventoryComponent = CreateDefaultSubobject<UMordecaiInventoryComponent>(TEXT("InventoryComponent"));
	ResourceLedger = CreateDefaultSubobject<UMordecaiResourceLedger>(TEXT("ResourceLedger"));
	if (InventoryComponent && ResourceLedger)
	{
		InventoryComponent->SetResourceLedger(ResourceLedger);
	}

	// Press-to-pickup focus tracking (US-079) — pickups register on overlap,
	// Interact input picks up the focused one
	PickupInteractionComponent = CreateDefaultSubobject<UMordecaiPickupInteractionComponent>(TEXT("PickupInteractionComponent"));

	// Default starting weapons for the arena slice (US-078). Designer can override per-BP.
	StartingWeapons.Add(TSoftObjectPtr<UMordecaiWeaponDataAsset>(FSoftObjectPath(TEXT("/MordecaiCore/Weapons/DA_Weapon_Longsword.DA_Weapon_Longsword"))));
	StartingWeapons.Add(TSoftObjectPtr<UMordecaiWeaponDataAsset>(FSoftObjectPath(TEXT("/MordecaiCore/Weapons/DA_Weapon_Dagger.DA_Weapon_Dagger"))));
	StartingWeapons.Add(TSoftObjectPtr<UMordecaiWeaponDataAsset>(FSoftObjectPath(TEXT("/MordecaiCore/Weapons/DA_Weapon_Greatsword.DA_Weapon_Greatsword"))));
	StartingWeapons.Add(TSoftObjectPtr<UMordecaiWeaponDataAsset>(FSoftObjectPath(TEXT("/MordecaiCore/Weapons/DA_Weapon_Spear.DA_Weapon_Spear"))));
	StartingWeapons.Add(TSoftObjectPtr<UMordecaiWeaponDataAsset>(FSoftObjectPath(TEXT("/MordecaiCore/Weapons/DA_Weapon_Mace.DA_Weapon_Mace"))));

	// Arrow component for facing direction visualization (AC-2.1.5)
	FacingArrowComponent = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrowComponent->SetupAttachment(RootComponent);
	FacingArrowComponent->ArrowColor = FColor::Green;
	FacingArrowComponent->ArrowSize = 1.5f;
	FacingArrowComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
#if UE_BUILD_SHIPPING
	FacingArrowComponent->SetHiddenInGame(false);
#else
	FacingArrowComponent->SetHiddenInGame(
		FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture")));
#endif

	// Placeholder visual mesh — cylinder body + sphere head (replace with skeletal mesh when art is ready)
	PlaceholderBodyComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBodyComponent->SetupAttachment(RootComponent);
	PlaceholderBodyComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PlaceholderHeadComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderHead"));
	PlaceholderHeadComponent->SetupAttachment(RootComponent);
	PlaceholderHeadComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	if (CylinderFinder.Succeeded())
	{
		PlaceholderBodyComponent->SetStaticMesh(CylinderFinder.Object);
		// Engine cylinder is 100 units radius, 100 units half-height by default
		// Scale to match capsule: ~35 radius, ~70 half-height (body portion below head)
		PlaceholderBodyComponent->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.4f));
		PlaceholderBodyComponent->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	}

	if (SphereFinder.Succeeded())
	{
		PlaceholderHeadComponent->SetStaticMesh(SphereFinder.Object);
		// Sphere head on top of body
		PlaceholderHeadComponent->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.5f));
		PlaceholderHeadComponent->SetRelativeLocation(FVector(0.f, 0.f, 65.f));
	}

	// Twin-stick: character rotation independent of movement (AC-2.1.2)
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// Configure CharacterMovementComponent for twin-stick (AC-2.1.1, AC-2.1.6)
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->bOrientRotationToMovement = false;
		// Aim input owns actor yaw. The fixed camera keeps control yaw at zero, so controller-desired
		// rotation would overwrite mouse/right-stick facing every movement update.
		CMC->bUseControllerDesiredRotation = false;
		CMC->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
		CMC->MaxWalkSpeed = WalkSpeed;
		CMC->MaxAcceleration = GroundAcceleration;
		CMC->BrakingDecelerationWalking = GroundDeceleration;
		CMC->GravityScale = 1.75f;
		CMC->JumpZVelocity = 600.0f;
		CMC->AirControl = 0.2f;
	}
}

void AMordecaiCharacter::SetAimFacingDirection(FVector AimDirection)
{
	if (!CanUpdateAimFacing())
	{
		return;
	}

	AimDirection.Z = 0.f;
	if (AimDirection.ContainsNaN() || !AimDirection.Normalize())
	{
		return;
	}

	// Apply immediately for the owning player, then let the authority replicate the character's
	// normal actor rotation. This keeps local aim responsive without making camera rotation the
	// movement/facing source again.
	const float AimYaw = AimDirection.Rotation().Yaw;
	ApplyAimFacingDirection(AimDirection);
	if (!HasAuthority()
		&& (!bHasSentAimFacingYaw
			|| ShouldSendAimFacingRPC(LastSentAimFacingYaw, AimYaw)))
	{
		ServerSetAimFacingDirection(AimDirection);
		LastSentAimFacingYaw = AimYaw;
		bHasSentAimFacingYaw = true;
	}
}

bool AMordecaiCharacter::ShouldSendAimFacingRPC(float PreviousYaw, float NewYaw)
{
	return FMath::Abs(FMath::FindDeltaAngleDegrees(PreviousYaw, NewYaw)) > 1.f;
}

bool AMordecaiCharacter::CanUpdateAimFacing() const
{
	if (const AController* OwningController = GetController();
		OwningController && OwningController->IsLookInputIgnored())
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	return !IsDead()
		&& (!ASC
			|| (!ASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_MicroStunned)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_KnockedDown)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Dodging)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Parrying)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_AttackCommitted)));
}

bool AMordecaiCharacter::CanAcceptMovementInput() const
{
	if (const AController* OwningController = GetController();
		OwningController && OwningController->IsMoveInputIgnored())
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	return !IsDead()
		&& (!ASC
			|| (!ASC->HasMatchingGameplayTag(MordecaiGameplayTags::Status_MicroStunned)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_PostureBroken)
				&& !ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_KnockedDown)));
}

bool AMordecaiCharacter::CanJumpInternal_Implementation() const
{
	return CanAcceptMovementInput() && Super::CanJumpInternal_Implementation();
}

void AMordecaiCharacter::ServerSetAimFacingDirection_Implementation(FVector AimDirection)
{
	if (!CanUpdateAimFacing())
	{
		return;
	}

	AimDirection.Z = 0.f;
	if (AimDirection.ContainsNaN() || !AimDirection.Normalize())
	{
		return;
	}

	ApplyAimFacingDirection(AimDirection);
	ForceNetUpdate();
}

void AMordecaiCharacter::ApplyAimFacingDirection(const FVector& AimDirection)
{
	SetActorRotation(FRotator(0.f, AimDirection.Rotation().Yaw, 0.f));
}

void AMordecaiCharacter::SetSprinting(bool bNewSprinting)
{
	// The owning client predicts the speed change; the server owns the replicated
	// state, ASC tag, and all stamina mutation.
	// TODO(DECISION): this immediate client-side toggle is not carried in a
	// CharacterMovementComponent saved move. Remote-client sprint and movement
	// prediction need the multiplayer follow-up tracked on issue #95.
	ApplySprintingState(bNewSprinting);
	if (!HasAuthority())
	{
		ServerSetSprinting(bNewSprinting);
	}
}

void AMordecaiCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	ApplySprintingState(bNewSprinting);
}

void AMordecaiCharacter::ApplySprintingState(bool bNewSprinting)
{
	// An interrupt already in progress cannot be bypassed by pressing the
	// sprint toggle after its 0->1 listener fired.
	if (bNewSprinting && HasSprintInterrupt(GetAbilitySystemComponent()))
	{
		return;
	}

	const bool bChanged = bIsSprinting != bNewSprinting;
	bIsSprinting = bNewSprinting;

	if (HasAuthority())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			ASC->SetLooseGameplayTagCount(
				MordecaiGameplayTags::State_Sprinting,
				bIsSprinting ? 1 : 0,
				EGameplayTagReplicationState::TagOnly);
		}
	}

	if (bChanged)
	{
		RefreshSprintSpeed();
	}
}

void AMordecaiCharacter::OnRep_IsSprinting()
{
	RefreshSprintSpeed();
}

void AMordecaiCharacter::RefreshSprintSpeed()
{
	UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (!CMC || AppliedSprintSpeedFactor <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float NewFactor = bIsSprinting ? SprintSpeedMultiplier : 1.f;

	// Rescale rather than overwrite: Block scales MaxWalkSpeed independently and
	// sprint toggles must continue to compose with it.
	CMC->MaxWalkSpeed = CMC->MaxWalkSpeed / AppliedSprintSpeedFactor * NewFactor;
	AppliedSprintSpeedFactor = NewFactor;
}

// ---------------------------------------------------------------------------
// Death / Respawn (US-053)
// ---------------------------------------------------------------------------

void AMordecaiCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Override camera delegate to always use diorama camera (permanent, no asset dependency)
	if (ULyraCameraComponent* CameraComp = FindComponentByClass<ULyraCameraComponent>())
	{
		CameraComp->DetermineCameraModeDelegate.BindUObject(this, &AMordecaiCharacter::DetermineDioramaCameraMode);
	}
}

// ---------------------------------------------------------------------------
// US-078: Weapon System
// ---------------------------------------------------------------------------

void AMordecaiCharacter::InitializeWeaponLoadout()
{
	if (!EquipmentComponent)
	{
		return;
	}

	// Populate AvailableWeapons from StartingWeapons (synchronous load — assets are small)
	for (const TSoftObjectPtr<UMordecaiWeaponDataAsset>& SoftWeapon : StartingWeapons)
	{
		if (UMordecaiWeaponDataAsset* WeaponAsset = SoftWeapon.LoadSynchronous())
		{
			EquipmentComponent->AddAvailableWeapon(WeaponAsset);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("MORDECAI: Failed to load starting weapon %s"),
				*SoftWeapon.ToSoftObjectPath().ToString());
		}
	}

	// Auto-equip the first weapon
	if (EquipmentComponent->GetAvailableWeaponCount() > 0)
	{
		EquipmentComponent->CycleNextWeapon();
	}

	UE_LOG(LogTemp, Warning, TEXT("MORDECAI: Weapon loadout initialized — %d weapons available"),
		EquipmentComponent->GetAvailableWeaponCount());
}

void AMordecaiCharacter::CycleNextWeapon()
{
	if (EquipmentComponent)
	{
		EquipmentComponent->CycleNextWeapon();
	}
}

void AMordecaiCharacter::CyclePrevWeapon()
{
	if (EquipmentComponent)
	{
		EquipmentComponent->CyclePrevWeapon();
	}
}

void AMordecaiCharacter::ClientShowPerfectDodgeFeedback_Implementation()
{
	++PerfectDodgeFeedbackCount;

	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(
		this,
		Widgets,
		UMordecaiCombatFeedbackWidget::StaticClass(),
		false);
	for (UUserWidget* Widget : Widgets)
	{
		UMordecaiCombatFeedbackWidget* Feedback =
			Cast<UMordecaiCombatFeedbackWidget>(Widget);
		APlayerController* OwningPlayer =
			Feedback ? Feedback->GetOwningPlayer() : nullptr;
		if (Feedback && (!OwningPlayer || OwningPlayer->GetPawn() == this))
		{
			Feedback->ShowFeedback(
				UMordecaiCombatFeedbackWidget::GetFeedbackTextForTag(
					MordecaiGameplayTags::State_PerfectDodge),
				UMordecaiCombatFeedbackWidget::GetFeedbackColorForTag(
					MordecaiGameplayTags::State_PerfectDodge));
		}
	}
}

TSubclassOf<ULyraCameraMode> AMordecaiCharacter::DetermineDioramaCameraMode() const
{
	return UMordecaiCameraMode_Diorama::StaticClass();
}

void AMordecaiCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// US-078: Populate weapons and create HUD widget once we have a controller.
	// PossessedBy runs after BeginPlay and after the controller is set.
	// Works for standalone/listen server; PlayerController is valid client-side too.
	if (NewController && NewController->IsLocalController())
	{
		InitializeWeaponLoadout();
	}
}

void AMordecaiCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UE_LOG(LogTemp, Warning, TEXT("MORDECAI: SetupPlayerInputComponent called. PlayerInputComponent=%s, Controller=%s"),
		PlayerInputComponent ? *PlayerInputComponent->GetClass()->GetName() : TEXT("NULL"),
		GetController() ? *GetController()->GetClass()->GetName() : TEXT("NULL"));

	APlayerController* PC = Cast<APlayerController>(GetController());

	// Ensure IMC_Mordecai is added and movement input is bound.
	if (HeroComponent && PC)
	{
		UE_LOG(LogTemp, Warning, TEXT("MORDECAI: Calling EnsureMordecaiInputBound"));
		HeroComponent->EnsureMordecaiInputBound(PC);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("MORDECAI: Cannot bind input! HeroComponent=%s, PC=%s"),
			HeroComponent ? TEXT("valid") : TEXT("NULL"),
			PC ? TEXT("valid") : TEXT("NULL"));
	}
}

void AMordecaiCharacter::OnAbilitySystemInitialized()
{
	Super::OnAbilitySystemInitialized();
	// The PlayerState ASC outlives pawns. Never inherit the old pawn's toggle.
	ApplySprintingState(false);
	BindToASC();
	if (EquipmentComponent)
	{
		EquipmentComponent->RefreshWeaponEffects();
	}

	// Movement-mode changes before the ASC was attached found no ASC: seed Airborne from the current mode
	UMordecaiHitDetectionSubsystem::SyncAirborneTag(GetAbilitySystemComponent(), this);
}

void AMordecaiCharacter::OnAbilitySystemUninitialized()
{
	// Clear both the pawn flag and the persistent PlayerState ASC tag before
	// ALyraCharacter detaches the actor info.
	ApplySprintingState(false);
	if (HasAuthority())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			ASC->SetLooseGameplayTagCount(
				MordecaiGameplayTags::State_Sprinting,
				0,
				EGameplayTagReplicationState::TagOnly);
		}
	}
	UnbindFromASC();
	if (EquipmentComponent)
	{
		EquipmentComponent->ClearWeaponEffects();
	}

	// The ASC lives on the PlayerState and outlives this pawn: leave no Airborne on it
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetLooseGameplayTagCount(MordecaiGameplayTags::State_Airborne, 0);
	}
	Super::OnAbilitySystemUninitialized();
}

void AMordecaiCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
	UMordecaiHitDetectionSubsystem::SyncAirborneTag(GetAbilitySystemComponent(), this);
}

void AMordecaiCharacter::BindToASC()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC || HealthBoundASC.Get() == ASC)
	{
		return;
	}

	UnbindFromASC();
	HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute())
		.AddUObject(this, &AMordecaiCharacter::OnHealthChanged);
	for (const FGameplayTag& InterruptTag : GetSprintInterruptTags())
	{
		SprintInterruptTagHandles.Add(
			InterruptTag,
			ASC->RegisterGameplayTagEvent(
				InterruptTag, EGameplayTagEventType::NewOrRemoved)
				.AddUObject(this, &AMordecaiCharacter::OnSprintInterruptTagChanged));
	}
	HealthBoundASC = ASC;
	for (const FGameplayTag& InterruptTag : GetSprintInterruptTags())
	{
		if (ASC->HasMatchingGameplayTag(InterruptTag))
		{
			ApplySprintingState(false);
			break;
		}
	}
	RefreshSprintSpeed();
}

void AMordecaiCharacter::UnbindFromASC()
{
	if (UAbilitySystemComponent* ASC = HealthBoundASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute()).Remove(HealthChangedHandle);
		for (const TPair<FGameplayTag, FDelegateHandle>& Pair : SprintInterruptTagHandles)
		{
			ASC->RegisterGameplayTagEvent(
				Pair.Key, EGameplayTagEventType::NewOrRemoved)
				.Remove(Pair.Value);
		}
	}
	HealthChangedHandle.Reset();
	SprintInterruptTagHandles.Reset();
	HealthBoundASC.Reset();
}

void AMordecaiCharacter::OnSprintInterruptTagChanged(
	const FGameplayTag Tag,
	int32 NewCount)
{
	if (NewCount > 0 && bIsSprinting)
	{
		SetSprinting(false);
	}
}

void AMordecaiCharacter::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	// AC-053.11: death is decided on the server (clients bind too, once their PlayerState replicates)
	if (!HasAuthority())
	{
		return;
	}

	if (Data.NewValue <= 0.f && !bDeathHandled)
	{
		HandlePlayerDeath();
	}
}

bool AMordecaiCharacter::IsDead() const
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		return ASC->HasMatchingGameplayTag(MordecaiGameplayTags::State_Dead);
	}
	return bDeathHandled;
}

void AMordecaiCharacter::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMordecaiCharacter, bIsSprinting);
}

void AMordecaiCharacter::HandlePlayerDeath()
{
	if (bDeathHandled)
	{
		return;
	}
	bDeathHandled = true;
	ApplySprintingState(false);

	// Notify game mode for respawn flow (AC-053.4). First: it also ends the life's kill count (issue #6), which the
	// death screen shows when State_Dead goes on below.
	AMordecaiGameMode* GM = GetWorld() ? Cast<AMordecaiGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	if (GM)
	{
		GM->NotifyPlayerDeath(this);
	}

	// AC-053.1: Apply State_Dead tag and broadcast Event_PlayerDeath
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetLooseGameplayTagCount(
			MordecaiGameplayTags::State_Riposte,
			0,
			EGameplayTagReplicationState::TagOnly);
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_Dead);

		// AC-053.3: Broadcast Event_PlayerDeath gameplay event
		FGameplayEventData EventData;
		EventData.EventTag = MordecaiGameplayTags::Event_PlayerDeath;
		EventData.Instigator = this;
		EventData.Target = this;
		ASC->HandleGameplayEvent(MordecaiGameplayTags::Event_PlayerDeath, &EventData);
	}

	// AC-053.2: Disable movement
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->StopMovementImmediately();
		CMC->SetMovementMode(MOVE_None);
	}

	// AC-053.2: Disable input on controller
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		DisableInput(PC);
	}
}

void AMordecaiCharacter::HandlePlayerRespawn()
{
	bDeathHandled = false;
	ApplySprintingState(false);

	// AC-053.5: Remove State_Dead tag and restore attributes
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_Dead);

		const UMordecaiAttributeSet* AttrSet = ASC->GetSet<UMordecaiAttributeSet>();
		if (AttrSet)
		{
			ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), AttrSet->GetMaxHealth());
			ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetStaminaAttribute(), AttrSet->GetMaxStamina());
			ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetPostureAttribute(), AttrSet->GetMaxPosture());
			ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), AttrSet->GetMaxSpellPoints());
		}
	}

	// AC-053.6: Re-enable movement
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->SetMovementMode(MOVE_Walking);
	}

	// AC-053.6: Re-enable input
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		EnableInput(PC);
	}
}
