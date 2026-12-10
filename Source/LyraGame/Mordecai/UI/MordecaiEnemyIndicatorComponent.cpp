// Project Mordecai — Enemy Indicator Component (US-064, US-110)

#include "Mordecai/UI/MordecaiEnemyIndicatorComponent.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/Playtest/MordecaiPlaytestCaptureSubsystem.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"
#include "UI/IndicatorSystem/LyraIndicatorManagerComponent.h"
#include "UI/IndicatorSystem/IndicatorDescriptor.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiEnemyIndicatorComponent)

UMordecaiEnemyIndicatorComponent::UMordecaiEnemyIndicatorComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	IndicatorWidgetClass = UMordecaiEnemyIndicatorWidget::StaticClass();
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorComponent::BeginPlay()
{
	Super::BeginPlay();

	// US-125 AC8 / label-free marketing rule: suppress world enemy tags during marketing captures,
	// unless -MordecaiMarketingShowCritWindow is explicitly passed to show only the critical window brackets/Riposte.
	bMarketingCritWindowOnly = FMordecaiPlaytestCaptureConfig::IsMarketingCritWindowRequested();
	bSuppressedForMarketingCapture = FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested() && !bMarketingCritWindowOnly;
	if (bSuppressedForMarketingCapture || !ShouldUseEnemyTag())
	{
		bIndicatorRequested = false;
		return;
	}

	// Living non-Boss enemies show their EnemyTag from spawn; UpdateVisibility retries if
	// the local IndicatorManagerComponent has not appeared yet.
	bIndicatorRequested = true;
	RegisterIndicator();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			VisibilityTimerHandle,
			this,
			&UMordecaiEnemyIndicatorComponent::UpdateVisibility,
			0.25f,
			/*bLoop=*/true
		);
	}
}

void UMordecaiEnemyIndicatorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bIndicatorRequested = false;
	UnregisterIndicator();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(VisibilityTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Registration Triggers (AC-064.2, AC-110.1)
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorComponent::NotifyDamageReceived()
{
	if (bSuppressedForMarketingCapture || !ShouldUseEnemyTag())
	{
		return;
	}
	bIndicatorRequested = true;
	RegisterIndicator();
}

void UMordecaiEnemyIndicatorComponent::NotifyAggroActivated()
{
	if (bSuppressedForMarketingCapture || !ShouldUseEnemyTag())
	{
		return;
	}
	bIndicatorRequested = true;
	RegisterIndicator();
}

void UMordecaiEnemyIndicatorComponent::NotifyArenaReset()
{
	if (bSuppressedForMarketingCapture || !ShouldUseEnemyTag())
	{
		UnregisterIndicator();
		return;
	}
	bIndicatorRequested = true;
	bIsCurrentlyFar = false;

	// Replacing the descriptor makes the newly created widget bind to the enemy's current
	// attributes, refreshing survivors as well as restoring an indicator removed on death (#81).
	UnregisterIndicator();
	RegisterIndicator();
}

// ---------------------------------------------------------------------------
// Death (AC-064.3)
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorComponent::NotifyDeath()
{
	bIndicatorRequested = false;
	UnregisterIndicator();
}

// ---------------------------------------------------------------------------
// Queries (AC-064.4, AC-110.1)
// ---------------------------------------------------------------------------

bool UMordecaiEnemyIndicatorComponent::IsWithinVisibilityRange(float Distance) const
{
	return Distance <= IndicatorVisibilityRange;
}

bool UMordecaiEnemyIndicatorComponent::IsFarDistance(float Distance) const
{
	return Distance > IndicatorFarThreshold;
}

void UMordecaiEnemyIndicatorComponent::RegisterBoundWidget(UMordecaiEnemyIndicatorWidget* Widget)
{
	BoundWidget = Widget;
	if (Widget)
	{
		Widget->SetFarLOD(bIsCurrentlyFar);
		Widget->SetMarketingCritWindowOnly(bMarketingCritWindowOnly);
	}
}

void UMordecaiEnemyIndicatorComponent::UnregisterBoundWidget(UMordecaiEnemyIndicatorWidget* Widget)
{
	if (BoundWidget.Get() == Widget)
	{
		BoundWidget.Reset();
	}
}

bool UMordecaiEnemyIndicatorComponent::ShouldUseEnemyTag() const
{
	if (const AMordecaiEnemyCharacter* Enemy = Cast<AMordecaiEnemyCharacter>(GetOwner()))
	{
		return Enemy->EnemyTier != EMordecaiEnemyTier::Boss;
	}
	return true;
}

// ---------------------------------------------------------------------------
// Registration / Unregistration
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorComponent::RegisterIndicator()
{
	const bool bMarketingSuppressedNow =
		FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested()
		&& !FMordecaiPlaytestCaptureConfig::IsMarketingCritWindowRequested();
	if (bSuppressedForMarketingCapture || bMarketingSuppressedNow
		|| !bIndicatorRequested || bIndicatorRegistered || !ShouldUseEnemyTag())
	{
		return;
	}

	ULyraIndicatorManagerComponent* Manager = FindIndicatorManager();
	if (!Manager)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	USceneComponent* RootComp = Owner->GetRootComponent();
	if (!RootComp)
	{
		return;
	}

	UIndicatorDescriptor* Descriptor = NewObject<UIndicatorDescriptor>(this);
	Descriptor->SetSceneComponent(RootComp);
	Descriptor->SetWorldPositionOffset(FVector(0.0, 0.0, IndicatorHeightOffset));
	Descriptor->SetAutoRemoveWhenIndicatorComponentIsNull(true);
	Descriptor->SetHAlign(HAlign_Center);
	Descriptor->SetVAlign(VAlign_Bottom);
	Descriptor->SetDataObject(Owner);

	if (!IndicatorWidgetClass.IsNull())
	{
		Descriptor->SetIndicatorClass(IndicatorWidgetClass);
	}

	Manager->AddIndicator(Descriptor);
	ActiveDescriptor = Descriptor;
	bIndicatorRegistered = true;
}

void UMordecaiEnemyIndicatorComponent::UnregisterIndicator()
{
	bIndicatorRegistered = false;
	BoundWidget.Reset();

	if (ActiveDescriptor)
	{
		ActiveDescriptor->UnregisterIndicator();
		ActiveDescriptor = nullptr;
	}
}

// ---------------------------------------------------------------------------
// Visibility & Far LOD (AC-064.4, AC-110.1)
// ---------------------------------------------------------------------------

void UMordecaiEnemyIndicatorComponent::UpdateVisibility()
{
	if (bIndicatorRequested && !bIndicatorRegistered)
	{
		RegisterIndicator();
	}

	if (!bIndicatorRegistered || !ActiveDescriptor)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC || !PC->GetPawn())
	{
		return;
	}

	const float Distance = FVector::Dist(Owner->GetActorLocation(), PC->GetPawn()->GetActorLocation());
	const bool bShouldBeVisible = IsWithinVisibilityRange(Distance);
	ActiveDescriptor->SetDesiredVisibility(bShouldBeVisible);

	const bool bFar = IsFarDistance(Distance);
	if (bFar != bIsCurrentlyFar)
	{
		bIsCurrentlyFar = bFar;
		if (UMordecaiEnemyIndicatorWidget* Widget = BoundWidget.Get())
		{
			Widget->SetFarLOD(bIsCurrentlyFar);
		}
	}
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

ULyraIndicatorManagerComponent* UMordecaiEnemyIndicatorComponent::FindIndicatorManager() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return nullptr;
	}

	return ULyraIndicatorManagerComponent::GetComponent(PC);
}
