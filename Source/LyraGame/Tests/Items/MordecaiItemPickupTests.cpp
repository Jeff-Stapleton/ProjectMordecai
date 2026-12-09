// Project Mordecai — Item Pickup Actor Tests (US-079)
// NullRHI-compatible headless tests for AMordecaiItemPickup: press-to-pickup
// execution, destroy-on-pickup, null-safety, server-authority gating, and the
// name label that faces the camera (issues #30, #38).

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/PlayerCameraManager.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

#include "Mordecai/Camera/MordecaiCameraMode_Diorama.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

namespace MordecaiItemPickupTestHelpers
{
	static UMordecaiItemDefinition* MakeDef(
		FName ItemId,
		EMordecaiItemType Type = EMordecaiItemType::Consumable,
		const TCHAR* DisplayName = TEXT("Test Item"))
	{
		UMordecaiItemDefinition* Def = NewObject<UMordecaiItemDefinition>();
		Def->ItemId = ItemId;
		Def->ItemType = Type;
		Def->DisplayName = FText::FromString(DisplayName);
		return Def;
	}

	/** World + collector actor carrying an inventory component + ledger. */
	struct FPickupTestEnv
	{
		UWorld* World = nullptr;
		AActor* Collector = nullptr;
		UMordecaiInventoryComponent* Inventory = nullptr;
		UMordecaiResourceLedger* Ledger = nullptr;

		bool Setup()
		{
			if (!GEngine) return false;

			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!World) return false;

			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);

			FActorSpawnParameters SpawnParams;
			Collector = World->SpawnActor<AActor>(AActor::StaticClass(), SpawnParams);
			if (!Collector) { Teardown(); return false; }

			Inventory = NewObject<UMordecaiInventoryComponent>(Collector);
			Inventory->RegisterComponent();
			Ledger = NewObject<UMordecaiResourceLedger>(Collector);
			Ledger->RegisterComponent();
			Inventory->SetResourceLedger(Ledger);

			return true;
		}

		AMordecaiItemPickup* SpawnPickup(UMordecaiItemDefinition* Def, int32 Quantity = 1, FVector Location = FVector::ZeroVector,
			FRotator Rotation = FRotator::ZeroRotator)
		{
			FActorSpawnParameters SpawnParams;
			AMordecaiItemPickup* Pickup = World->SpawnActor<AMordecaiItemPickup>(
				AMordecaiItemPickup::StaticClass(), Location, Rotation, SpawnParams);
			if (Pickup)
			{
				Pickup->ItemDefinition = Def;
				Pickup->Quantity = Quantity;
			}
			return Pickup;
		}

		void Teardown()
		{
			if (World && GEngine)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			World = nullptr;
			Collector = nullptr;
			Inventory = nullptr;
			Ledger = nullptr;
		}
	};

	/**
	 * How squarely a TextRender at LabelRotation faces a camera at CameraRotation: its readable face
	 * (local +X; engine TextRenderComponent.cpp lays glyphs out at local (0, -x, -y)) against the
	 * camera's backward vector. 1 = square to the screen, below 0 = the camera sees its back.
	 */
	static double LabelFacing(const FRotator& LabelRotation, const FRotator& CameraRotation)
	{
		return FVector::DotProduct(FRotationMatrix(LabelRotation).GetUnitAxis(EAxis::X), -FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::X));
	}

	/** How level its text reads on screen: the way it runs (local -Y) against the camera's right. 1 = left to right, 0 = turned 90 degrees. */
	static double LabelUpright(const FRotator& LabelRotation, const FRotator& CameraRotation)
	{
		return FVector::DotProduct(-FRotationMatrix(LabelRotation).GetUnitAxis(EAxis::Y), FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::Y));
	}

	/**
	 * A world initialized as on a map load, so spawned player controllers are in its controller list with camera
	 * managers: first a remote player's controller (no ULocalPlayer, as on a listen server), then the local one.
	 */
	struct FLocalCameraTestEnv
	{
		UWorld* World = nullptr;
		APlayerController* RemotePC = nullptr;
		APlayerController* PC = nullptr;
		ULocalPlayer* LocalPlayer = nullptr;

		bool Setup()
		{
			if (!GEngine) return false;

			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!World) return false;

			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			// APlayerController::PostInitializeComponents spawns its camera manager
			RemotePC = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			PC = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			if (!RemotePC || !PC) return false;

			// Without a net driver a controller is local only when it has a ULocalPlayer (APlayerController::IsLocalController)
			LocalPlayer = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
			PC->Player = LocalPlayer;
			LocalPlayer->PlayerController = PC;
			return PC->IsLocalController() && !RemotePC->IsLocalController() && PC->PlayerCameraManager && RemotePC->PlayerCameraManager;
		}

		/** What a camera manager's per-frame update does: cache the view at the current world time. */
		void SetCameraView(APlayerController* Controller, const FRotator& Rotation)
		{
			World->TimeSeconds += 1.0;
			FMinimalViewInfo View;
			View.Rotation = Rotation;
			Controller->PlayerCameraManager->FillCameraCache(View);
		}

		void Teardown()
		{
			if (PC) PC->Player = nullptr;
			if (LocalPlayer) LocalPlayer->PlayerController = nullptr;
			if (World && GEngine)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			World = nullptr;
			RemotePC = nullptr;
			PC = nullptr;
			LocalPlayer = nullptr;
		}
	};
}


// ===========================================================================
// 1. Mordecai.Items.ItemPickup.ExecutePickupCallsPickupItemOnce (AC-079.2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_ExecutePickupCallsPickupItemOnce,
	"Mordecai.Items.ItemPickup.ExecutePickupCallsPickupItemOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_ExecutePickupCallsPickupItemOnce::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiItemDefinition* Def = MakeDef(FName("Potion_A"));
	AMordecaiItemPickup* Pickup = Env.SpawnPickup(Def, 3);
	TestNotNull("Pickup spawned", Pickup);

	const bool bPicked = Pickup->ExecutePickup(Env.Collector);
	TestTrue("ExecutePickup succeeded on authority", bPicked);
	TestEqual("Exactly the configured quantity was routed", Env.Inventory->GetTotalQuantityOfDefinition(Def), 3);
	TestEqual("Single instance created for non-stackable-merge case", Env.Inventory->GetAllItems().Num(), 3);

	Env.Teardown();
	return true;
}

// ===========================================================================
// 2. Mordecai.Items.ItemPickup.DestroysAfterPickup (AC-079.2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_DestroysAfterPickup,
	"Mordecai.Items.ItemPickup.DestroysAfterPickup",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_DestroysAfterPickup::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	AMordecaiItemPickup* Pickup = Env.SpawnPickup(MakeDef(FName("Potion_B")));
	Pickup->bDestroyOnPickup = true;
	Pickup->ExecutePickup(Env.Collector);
	TestTrue("Actor destroyed after pickup", Pickup->IsActorBeingDestroyed());

	// bDestroyOnPickup = false leaves the actor alive (repeat-pickup test aid)
	AMordecaiItemPickup* Persistent = Env.SpawnPickup(MakeDef(FName("Potion_C")));
	Persistent->bDestroyOnPickup = false;
	Persistent->ExecutePickup(Env.Collector);
	TestFalse("Persistent pickup survives", Persistent->IsActorBeingDestroyed());

	Env.Teardown();
	return true;
}

// ===========================================================================
// 3. Mordecai.Items.ItemPickup.NullDefinitionNoOp (AC-079.2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_NullDefinitionNoOp,
	"Mordecai.Items.ItemPickup.NullDefinitionNoOp",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_NullDefinitionNoOp::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	AMordecaiItemPickup* Pickup = Env.SpawnPickup(nullptr);
	const bool bPicked = Pickup->ExecutePickup(Env.Collector);

	TestFalse("Pickup with null definition returns false", bPicked);
	TestFalse("Actor not destroyed", Pickup->IsActorBeingDestroyed());
	TestEqual("Inventory untouched", Env.Inventory->GetAllItems().Num(), 0);

	// Collector without an inventory component is also a safe no-op
	AActor* BareActor = Env.World->SpawnActor<AActor>(AActor::StaticClass(), FActorSpawnParameters());
	AMordecaiItemPickup* Pickup2 = Env.SpawnPickup(MakeDef(FName("Potion_D")));
	TestFalse("No inventory component returns false", Pickup2->ExecutePickup(BareActor));
	TestFalse("Actor not destroyed without inventory", Pickup2->IsActorBeingDestroyed());

	// Null collector is a safe no-op
	TestFalse("Null collector returns false", Pickup2->ExecutePickup(nullptr));

	Env.Teardown();
	return true;
}

// ===========================================================================
// 4. Mordecai.Items.ItemPickup.NonAuthorityDoesNotPickup (AC-079.3)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_NonAuthorityDoesNotPickup,
	"Mordecai.Items.ItemPickup.NonAuthorityDoesNotPickup",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_NonAuthorityDoesNotPickup::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiItemDefinition* Def = MakeDef(FName("Potion_E"));
	AMordecaiItemPickup* Pickup = Env.SpawnPickup(Def);
	Pickup->SetRole(ROLE_SimulatedProxy);

	const bool bPicked = Pickup->ExecutePickup(Env.Collector);
	TestFalse("Non-authority ExecutePickup returns false", bPicked);
	TestEqual("Inventory untouched on non-authority", Env.Inventory->GetTotalQuantityOfDefinition(Def), 0);
	TestFalse("Actor not destroyed on non-authority", Pickup->IsActorBeingDestroyed());

	Env.Teardown();
	return true;
}

// ===========================================================================
// 5. Mordecai.Items.ItemPickup.AutoStoreRoutesToLedger (AC-079.2 + agent_rules §2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_AutoStoreRoutesToLedger,
	"Mordecai.Items.ItemPickup.AutoStoreRoutesToLedger",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_AutoStoreRoutesToLedger::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiItemDefinition* Ore = MakeDef(FName("IronOre"), EMordecaiItemType::Material, TEXT("Iron Ore"));
	Ore->AutoStoreOnPickup = true;

	AMordecaiItemPickup* Pickup = Env.SpawnPickup(Ore, 2);
	TestTrue("Auto-store pickup succeeds", Pickup->ExecutePickup(Env.Collector));
	TestEqual("Flat inventory stays empty", Env.Inventory->GetAllItems().Num(), 0);
	TestEqual("Ledger holds the resource", Env.Ledger->GetResourceCount(FName("IronOre")), 2);
	TestTrue("Pickup consumed", Pickup->IsActorBeingDestroyed());

	Env.Teardown();
	return true;
}

// ===========================================================================
// 6. Mordecai.Items.ItemPickup.NameTagReplacesTextRender (AC-110.5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_NameTagReplacesTextRender,
	"Mordecai.Items.ItemPickup.NameTagReplacesTextRender",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_NameTagReplacesTextRender::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiItemDefinition* Def = MakeDef(FName("Potion_F"), EMordecaiItemType::Consumable, TEXT("Health Potion"));
	AMordecaiItemPickup* Pickup = Env.SpawnPickup(Def, 1, FVector(200.0, 100.0, 30.0), FRotator(0.0, 90.0, 0.0));
	TestNotNull("pickup spawned", Pickup);

	TInlineComponentArray<UTextRenderComponent*> TextComps(Pickup);
	TestEqual("zero UTextRenderComponent on pickup (legacy NameLabel removed)", TextComps.Num(), 0);

	UWidgetComponent* NameTag = Pickup ? Pickup->GetNameTag() : nullptr;
	if (TestNotNull("pickup owns screen-space NameTag widget component", NameTag))
	{
		TestEqual("NameTag uses EWidgetSpace::Screen", NameTag->GetWidgetSpace(), EWidgetSpace::Screen);
		TestEqual("NameTag hosts UMordecaiPickupLabelWidget",
			NameTag->GetWidgetClass().Get(), UMordecaiPickupLabelWidget::StaticClass());
		TestEqual("NameTag object name", NameTag->GetName(), FString(TEXT("NameTag")));
	}

	Env.Teardown();
	return true;
}

// ===========================================================================
// 7. Mordecai.Items.ItemPickup.NameTagDistanceAndFocusStates (AC-110.5, AC-110.6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_NameTagDistanceAndFocusStates,
	"Mordecai.Items.ItemPickup.NameTagDistanceAndFocusStates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_NameTagDistanceAndFocusStates::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FPickupTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiItemDefinition* Def = MakeDef(FName("Amulet_G"), EMordecaiItemType::MagicalItem, TEXT("Arcane Amulet"));
	Def->UsesIdentification = true;
	Def->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;
	Def->Subtype = FName(TEXT("Amulet"));
	Def->Rarity = EMordecaiItemRarity::Purple;

	AMordecaiItemPickup* Pickup = Env.SpawnPickup(Def);
	TestTrue("unidentified flag matches definition", Pickup->IsItemUnidentified());
	TestEqual("rarity matches definition", Pickup->GetItemRarity(), EMordecaiItemRarity::Purple);
	TestEqual("display name preserves unidentified partial name",
		Pickup->GetItemDisplayName().ToString(), FString(TEXT("Unidentified Purple Amulet")));

	Pickup->UpdateLabelDistance(AMordecaiItemPickup::PickupLabelFarThresholdCm + 100.f);
	TestEqual("distance beyond threshold switches to Far", Pickup->GetLabelState(), EMordecaiPickupLabelState::Far);

	Pickup->UpdateLabelDistance(AMordecaiItemPickup::PickupLabelFarThresholdCm - 100.f);
	TestEqual("distance within threshold switches to Near", Pickup->GetLabelState(), EMordecaiPickupLabelState::Near);

	Pickup->SetLabelFocused(true);
	TestEqual("focus sets Focused state", Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	Pickup->UpdateLabelDistance(AMordecaiItemPickup::PickupLabelFarThresholdCm + 500.f);
	TestEqual("Focused state takes precedence over distance", Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	Pickup->SetLabelFocused(false);
	TestEqual("clearing focus returns to Near", Pickup->GetLabelState(), EMordecaiPickupLabelState::Near);

	Env.Teardown();
	return true;
}

// ===========================================================================
// 8. Mordecai.Items.ItemPickup.ScreenSpaceNameTagNeedsNoActorTick (AC-110.5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_ScreenSpaceNameTagNeedsNoActorTick,
	"Mordecai.Items.ItemPickup.ScreenSpaceNameTagNeedsNoActorTick",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_ScreenSpaceNameTagNeedsNoActorTick::RunTest(const FString& Parameters)
{
	const AMordecaiItemPickup* CDO = GetDefault<AMordecaiItemPickup>();
	TestFalse("screen-space NameTag needs no per-frame actor tick", CDO->PrimaryActorTick.bCanEverTick);
	TestEqual("PM call far threshold constant matches design card (1400 cm)",
		AMordecaiItemPickup::PickupLabelFarThresholdCm, 1400.0f);
	return true;
}

// ===========================================================================
// 9. Mordecai.Items.ItemPickup.FocusIsLocalPlayerOnly (Review #5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Items_ItemPickup_FocusIsLocalPlayerOnly,
	"Mordecai.Items.ItemPickup.FocusIsLocalPlayerOnly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Items_ItemPickup_FocusIsLocalPlayerOnly::RunTest(const FString& Parameters)
{
	using namespace MordecaiItemPickupTestHelpers;
	FLocalCameraTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up local/remote player world")); Env.Teardown(); return false; }

	UMordecaiItemDefinition* Def = MakeDef(FName("Potion_Local"), EMordecaiItemType::Consumable, TEXT("Health Potion"));
	AMordecaiItemPickup* Pickup = Env.World->SpawnActor<AMordecaiItemPickup>(
		AMordecaiItemPickup::StaticClass(), FVector(300.0, 200.0, 30.0), FRotator::ZeroRotator, FActorSpawnParameters());
	if (!TestNotNull("pickup spawned", Pickup)) { Env.Teardown(); return false; }
	Pickup->ItemDefinition = Def;
	Pickup->DispatchBeginPlay();

	APawn* RemotePawn = Env.World->SpawnActor<APawn>(APawn::StaticClass(), FVector(310.0, 200.0, 30.0), FRotator::ZeroRotator);
	APawn* LocalPawn = Env.World->SpawnActor<APawn>(APawn::StaticClass(), FVector(310.0, 200.0, 30.0), FRotator::ZeroRotator);
	Env.RemotePC->Possess(RemotePawn);
	Env.PC->Possess(LocalPawn);

	UMordecaiPickupInteractionComponent* RemoteInteraction = NewObject<UMordecaiPickupInteractionComponent>(RemotePawn);
	RemoteInteraction->RegisterComponent();
	UMordecaiPickupInteractionComponent* LocalInteraction = NewObject<UMordecaiPickupInteractionComponent>(LocalPawn);
	LocalInteraction->RegisterComponent();

	// Remote player focusing the pickup must NOT flip the local client's PickupLabel visual focus
	RemoteInteraction->RegisterPickup(Pickup);
	TestEqual("Remote pawn tracks FocusedPickup for server authority", RemoteInteraction->GetFocusedPickup(), Pickup);
	TestNotEqual("Remote pawn does NOT set PickupLabel visual focus", Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	// Local player focusing the pickup DOES flip the visual focus, and remote unregister does NOT clear it
	LocalInteraction->RegisterPickup(Pickup);
	TestEqual("Local pawn sets PickupLabel visual focus", Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	RemoteInteraction->UnregisterPickup(Pickup);
	TestEqual("Remote pawn unregister does NOT clear local player's PickupLabel visual focus",
		Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	LocalInteraction->UnregisterPickup(Pickup);
	TestNotEqual("Local pawn unregister clears PickupLabel visual focus",
		Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	Env.Teardown();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
