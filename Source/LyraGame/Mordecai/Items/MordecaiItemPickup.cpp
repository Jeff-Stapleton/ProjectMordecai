// Project Mordecai — Item Pickup Actor (US-079, US-110)

#include "Mordecai/Items/MordecaiItemPickup.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemInstance.h"
#include "Mordecai/Items/MordecaiItemLibrary.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/Playtest/MordecaiPlaytestCaptureSubsystem.h"
#include "Mordecai/UI/MordecaiPauseMenuSubsystem.h"
#include "TimerManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiItemPickup)

AMordecaiItemPickup::AMordecaiItemPickup()
{
	// Screen-space UWidgetComponent faces the camera automatically; no per-frame actor tick needed.
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	PickupTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("PickupTrigger"));
	PickupTrigger->SetupAttachment(Root);
	PickupTrigger->InitSphereRadius(120.0f);
	PickupTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PickupTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	PickupTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	PickupTrigger->SetGenerateOverlapEvents(true);

	DisplayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DisplayMesh"));
	DisplayMesh->SetupAttachment(Root);
	DisplayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NameTag = CreateDefaultSubobject<UWidgetComponent>(TEXT("NameTag"));
	NameTag->SetupAttachment(Root);
	NameTag->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	NameTag->SetWidgetSpace(EWidgetSpace::Screen);
	NameTag->SetDrawAtDesiredSize(true);
	NameTag->SetPivot(FVector2D(0.5f, 1.0f));
	NameTag->SetWidgetClass(UMordecaiPickupLabelWidget::StaticClass());
	NameTag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NameTag->SetCanEverAffectNavigation(false);
}

void AMordecaiItemPickup::BeginPlay()
{
	Super::BeginPlay();

	BindPauseMenu();
	RefreshNameTag();

	if (PickupTrigger)
	{
		PickupTrigger->OnComponentBeginOverlap.AddDynamic(this, &AMordecaiItemPickup::OnTriggerBeginOverlap);
		PickupTrigger->OnComponentEndOverlap.AddDynamic(this, &AMordecaiItemPickup::OnTriggerEndOverlap);
	}

	if (UWorld* World = GetWorld())
	{
		EvaluateDistanceTimer();
		World->GetTimerManager().SetTimer(
			DistanceCheckTimer,
			this,
			&AMordecaiItemPickup::EvaluateDistanceTimer,
			0.25f,
			true);
	}
}

void AMordecaiItemPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindPauseMenu();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DistanceCheckTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool AMordecaiItemPickup::ExecutePickup(AActor* Collector)
{
	if (!HasAuthority() || !ItemDefinition || !Collector)
	{
		return false;
	}

	UMordecaiInventoryComponent* Inventory = Collector->FindComponentByClass<UMordecaiInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}

	// PickupItem handles the auto-store routing (materials/town resources -> ledger)
	Inventory->PickupItem(ItemDefinition, Quantity);

	// Drop out of the collector's focus set before (possibly) destroying
	if (UMordecaiPickupInteractionComponent* Interaction = Collector->FindComponentByClass<UMordecaiPickupInteractionComponent>())
	{
		Interaction->UnregisterPickup(this);
	}

	if (bDestroyOnPickup)
	{
		Destroy();
	}
	return true;
}

FText AMordecaiItemPickup::GetItemDisplayName() const
{
	if (!ItemDefinition)
	{
		return FText::GetEmpty();
	}

	// Transient instance so the library applies the identification display rules
	FMordecaiItemInstance Preview;
	Preview.ItemDefinition = ItemDefinition;
	Preview.Quantity = Quantity;
	Preview.IdentificationState = ItemDefinition->UsesIdentification
		? ItemDefinition->DefaultIdentificationState
		: EMordecaiIdentificationState::Identified;
	return UMordecaiItemLibrary::GetDisplayName(Preview);
}

bool AMordecaiItemPickup::IsItemUnidentified() const
{
	return ItemDefinition != nullptr
		&& ItemDefinition->UsesIdentification
		&& ItemDefinition->DefaultIdentificationState == EMordecaiIdentificationState::Unidentified;
}

EMordecaiItemRarity AMordecaiItemPickup::GetItemRarity() const
{
	return ItemDefinition ? ItemDefinition->Rarity : EMordecaiItemRarity::Common;
}

float AMordecaiItemPickup::GetTriggerRadius() const
{
	return PickupTrigger ? PickupTrigger->GetScaledSphereRadius() : 120.0f;
}

UMordecaiPickupLabelWidget* AMordecaiItemPickup::GetPickupLabelWidget() const
{
	if (!NameTag)
	{
		return nullptr;
	}
	return Cast<UMordecaiPickupLabelWidget>(NameTag->GetUserWidgetObject());
}

void AMordecaiItemPickup::SetLabelFocused(bool bInFocused)
{
	if (bLabelFocused == bInFocused)
	{
		return;
	}
	bLabelFocused = bInFocused;
	if (bLabelFocused)
	{
		LabelState = EMordecaiPickupLabelState::Focused;
	}
	else
	{
		// Re-evaluate Far vs Near when focus leaves
		LabelState = EMordecaiPickupLabelState::Near;
		EvaluateDistanceTimer();
	}
	RefreshNameTag();
}

void AMordecaiItemPickup::UpdateLabelDistance(float DistanceCm)
{
	if (bLabelFocused)
	{
		LabelState = EMordecaiPickupLabelState::Focused;
	}
	else
	{
		LabelState = (DistanceCm > PickupLabelFarThresholdCm)
			? EMordecaiPickupLabelState::Far
			: EMordecaiPickupLabelState::Near;
	}

	if (UMordecaiPickupLabelWidget* LabelWidget = GetPickupLabelWidget())
	{
		LabelWidget->SetLabelState(LabelState);
	}
}

void AMordecaiItemPickup::EvaluateDistanceTimer()
{
	if (bLabelFocused)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const APawn* LocalPawn = nullptr;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It && !LocalPawn; ++It)
	{
		const APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			LocalPawn = PC->GetPawn();
		}
	}

	if (!LocalPawn)
	{
		return;
	}

	const float DistCm = FVector::Dist(LocalPawn->GetActorLocation(), GetActorLocation());
	UpdateLabelDistance(DistCm);
}

void AMordecaiItemPickup::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}
	if (UMordecaiPickupInteractionComponent* Interaction = OtherActor->FindComponentByClass<UMordecaiPickupInteractionComponent>())
	{
		Interaction->RegisterPickup(this);
	}
}

void AMordecaiItemPickup::OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}
	if (UMordecaiPickupInteractionComponent* Interaction = OtherActor->FindComponentByClass<UMordecaiPickupInteractionComponent>())
	{
		Interaction->UnregisterPickup(this);
	}
}

void AMordecaiItemPickup::BindPauseMenu()
{
	UnbindPauseMenu();
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UMordecaiPauseMenuSubsystem* PauseSub = GI->GetSubsystem<UMordecaiPauseMenuSubsystem>())
		{
			BoundPauseMenuSubsystem = PauseSub;
			PauseMenuOpenChangedHandle = PauseSub->OnPauseMenuOpenChanged.AddUObject(
				this, &AMordecaiItemPickup::HandlePauseMenuOpenChanged);
			bSuppressedByPauseMenu = PauseSub->IsMenuOpen();
		}
	}
}

void AMordecaiItemPickup::UnbindPauseMenu()
{
	if (UMordecaiPauseMenuSubsystem* PauseSub = BoundPauseMenuSubsystem.Get())
	{
		if (PauseMenuOpenChangedHandle.IsValid())
		{
			PauseSub->OnPauseMenuOpenChanged.Remove(PauseMenuOpenChangedHandle);
		}
	}
	PauseMenuOpenChangedHandle.Reset();
	BoundPauseMenuSubsystem.Reset();
}

void AMordecaiItemPickup::HandlePauseMenuOpenChanged(bool bIsOpen)
{
	bSuppressedByPauseMenu = bIsOpen;
	RefreshNameTag();
}

void AMordecaiItemPickup::RefreshNameTag()
{
	if (!NameTag)
	{
		return;
	}
	if (FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested() || bSuppressedByPauseMenu)
	{
		NameTag->SetVisibility(false);
		NameTag->SetHiddenInGame(true);
		if (UMordecaiPickupLabelWidget* LabelWidget = GetPickupLabelWidget())
		{
			LabelWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}
	NameTag->SetVisibility(true);
	NameTag->SetHiddenInGame(false);
	if (!NameTag->GetUserWidgetObject() && GetWorld() && !IsRunningDedicatedServer())
	{
		NameTag->InitWidget();
	}
	if (UMordecaiPickupLabelWidget* LabelWidget = GetPickupLabelWidget())
	{
		LabelWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		LabelWidget->ConfigureItem(GetItemDisplayName(), GetItemRarity(), IsItemUnidentified());
		LabelWidget->SetLabelState(LabelState);
	}
}
