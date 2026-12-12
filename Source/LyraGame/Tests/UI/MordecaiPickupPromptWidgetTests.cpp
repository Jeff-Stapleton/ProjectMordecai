// Project Mordecai — Pickup Prompt Widget Tests (US-079)
// NullRHI-compatible headless tests for UMordecaiPickupPromptWidget: binding
// lifecycle, prompt composition ("[F] Pick up <name>"), identification-aware
// names, hidden-when-unfocused, and the persistent inventory assist hint.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"

#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/UI/MordecaiPauseMenuSubsystem.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
#include "Widgets/SWidget.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

namespace MordecaiPickupPromptTestHelpers
{
	static UMordecaiItemDefinition* MakeDef(FName ItemId, const TCHAR* DisplayName)
	{
		UMordecaiItemDefinition* Def = NewObject<UMordecaiItemDefinition>();
		Def->ItemId = ItemId;
		Def->ItemType = EMordecaiItemType::Consumable;
		Def->DisplayName = FText::FromString(DisplayName);
		return Def;
	}

	struct FPromptTestEnv
	{
		UWorld* World = nullptr;
		AActor* Owner = nullptr;
		UMordecaiPickupInteractionComponent* Interaction = nullptr;

		bool Setup()
		{
			if (!GEngine) return false;

			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!World) return false;

			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);

			FActorSpawnParameters SpawnParams;
			Owner = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
			if (!Owner) { Teardown(); return false; }

			Interaction = NewObject<UMordecaiPickupInteractionComponent>(Owner);
			Interaction->RegisterComponent();
			return true;
		}

		AMordecaiItemPickup* SpawnPickup(UMordecaiItemDefinition* Def, FVector Location = FVector(100, 0, 0))
		{
			FActorSpawnParameters SpawnParams;
			AMordecaiItemPickup* Pickup = World->SpawnActor<AMordecaiItemPickup>(
				AMordecaiItemPickup::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams);
			if (Pickup)
			{
				Pickup->ItemDefinition = Def;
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
			Owner = nullptr;
			Interaction = nullptr;
		}
	};

	static UMordecaiPickupPromptWidget* MakeWidget()
	{
		return NewObject<UMordecaiPickupPromptWidget>(GetTransientPackage());
	}
}


// ===========================================================================
// 1. Mordecai.UI.PickupPrompt.BindsAndUnbinds (AC-079.18)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupPrompt_BindsAndUnbinds,
	"Mordecai.UI.PickupPrompt.BindsAndUnbinds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupPrompt_BindsAndUnbinds::RunTest(const FString& Parameters)
{
	using namespace MordecaiPickupPromptTestHelpers;
	FPromptTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiPickupPromptWidget* Widget = MakeWidget();
	Widget->BindToInteraction(Env.Interaction);
	TestTrue("Bound to interaction component", Widget->IsBoundToInteraction());

	// Focus change while bound propagates
	AMordecaiItemPickup* Pickup = Env.SpawnPickup(MakeDef(FName("Ore"), TEXT("Iron Ore")));
	Env.Interaction->RegisterPickup(Pickup);
	TestTrue("Prompt visible after focus gained", Widget->IsPromptVisible());

	// Unbind — further focus changes do NOT propagate
	Widget->Unbind();
	TestFalse("Not bound after Unbind", Widget->IsBoundToInteraction());
	Env.Interaction->UnregisterPickup(Pickup);
	TestTrue("Prompt state frozen after unbind", Widget->IsPromptVisible());

	Env.Teardown();
	return true;
}

// ===========================================================================
// 2. Mordecai.UI.PickupPrompt.PromptTextIncludesKeyAndName (AC-079.18)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupPrompt_PromptTextIncludesKeyAndName,
	"Mordecai.UI.PickupPrompt.PromptTextIncludesKeyAndName",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupPrompt_PromptTextIncludesKeyAndName::RunTest(const FString& Parameters)
{
	using namespace MordecaiPickupPromptTestHelpers;
	FPromptTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiPickupPromptWidget* Widget = MakeWidget();
	Widget->BindToInteraction(Env.Interaction);

	AMordecaiItemPickup* Pickup = Env.SpawnPickup(MakeDef(FName("Ore"), TEXT("Iron Ore")));
	Env.Interaction->RegisterPickup(Pickup);

	const FString Prompt = Widget->GetPromptText().ToString();
	TestEqual("Prompt composes verb + item name without bracketed key", Prompt, FString(TEXT("Pick up Iron Ore")));
	TestTrue("Prompt visible", Widget->IsPromptVisible());

	Env.Teardown();
	return true;
}

// ===========================================================================
// 3. Mordecai.UI.PickupPrompt.UnidentifiedShowsPartialName (AC-079.18)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupPrompt_UnidentifiedShowsPartialName,
	"Mordecai.UI.PickupPrompt.UnidentifiedShowsPartialName",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupPrompt_UnidentifiedShowsPartialName::RunTest(const FString& Parameters)
{
	using namespace MordecaiPickupPromptTestHelpers;
	FPromptTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	UMordecaiItemDefinition* Amulet = NewObject<UMordecaiItemDefinition>();
	Amulet->ItemId = FName("MysteriousAmulet");
	Amulet->ItemType = EMordecaiItemType::MagicalItem;
	Amulet->Rarity = EMordecaiItemRarity::Purple;
	Amulet->Subtype = FName("Amulet");
	Amulet->DisplayName = FText::FromString(TEXT("Mysterious Amulet"));
	Amulet->UsesIdentification = true;
	Amulet->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;

	AMordecaiItemPickup* Pickup = Env.SpawnPickup(Amulet);

	// The pickup's own display name must be identification-aware
	const FString PickupName = Pickup->GetItemDisplayName().ToString();
	TestFalse("Unidentified pickup hides its true name", PickupName.Contains(TEXT("Mysterious Amulet")));
	TestTrue("Unidentified pickup shows partial info", PickupName.Contains(TEXT("Unidentified")));

	// ...and the prompt uses that partial name
	UMordecaiPickupPromptWidget* Widget = MakeWidget();
	Widget->BindToInteraction(Env.Interaction);
	Env.Interaction->RegisterPickup(Pickup);

	const FString Prompt = Widget->GetPromptText().ToString();
	TestTrue("Prompt uses partial name", Prompt.Contains(TEXT("Unidentified")));
	TestFalse("Prompt does not leak identified name", Prompt.Contains(TEXT("Mysterious Amulet")));

	Env.Teardown();
	return true;
}

// ===========================================================================
// 4. Mordecai.UI.PickupPrompt.HiddenWhenNoFocus (AC-079.18)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupPrompt_HiddenWhenNoFocus,
	"Mordecai.UI.PickupPrompt.HiddenWhenNoFocus",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupPrompt_HiddenWhenNoFocus::RunTest(const FString& Parameters)
{
	using namespace MordecaiPickupPromptTestHelpers;
	FPromptTestEnv Env;
	if (!Env.Setup()) { AddError(TEXT("Failed to set up test world")); return false; }

	// Unbound widget: hidden prompt, but the assist hint is always available
	UMordecaiPickupPromptWidget* Widget = MakeWidget();
	TestFalse("Prompt hidden while unbound", Widget->IsPromptVisible());
	TestTrue("Prompt text empty while unbound", Widget->GetPromptText().IsEmpty());
	TestEqual("Inventory assist hint always present without bracketed key",
		UMordecaiPickupPromptWidget::GetInventoryHintText().ToString(), FString(TEXT("Inventory")));

	// Bound but nothing focused: still hidden
	Widget->BindToInteraction(Env.Interaction);
	TestFalse("Prompt hidden with no focus", Widget->IsPromptVisible());

	// Focus gained then lost: prompt hides again
	AMordecaiItemPickup* Pickup = Env.SpawnPickup(MakeDef(FName("Ore"), TEXT("Iron Ore")));
	Env.Interaction->RegisterPickup(Pickup);
	TestTrue("Prompt visible while focused", Widget->IsPromptVisible());
	Env.Interaction->UnregisterPickup(Pickup);
	TestFalse("Prompt hidden after focus lost", Widget->IsPromptVisible());
	TestTrue("Prompt text cleared after focus lost", Widget->GetPromptText().IsEmpty());

	Env.Teardown();
	return true;
}

// ===========================================================================
// 5. Mordecai.UI.PickupPrompt.HiddenWhilePauseMenuOpenAndRestoredOnClose (AC-250.1, AC-250.2)
// While the pause shell is open, the pickup interaction prompt and world pickup
// NameTag hide (keeping the D20 Inventory hint pill visible on UI.Layer.Game).
// Closing the pause shell restores both if the pickup is still focused, and
// keeps them hidden if focus was cleared while paused.
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupPrompt_HiddenWhilePauseMenuOpenAndRestoredOnClose,
	"Mordecai.UI.PickupPrompt.HiddenWhilePauseMenuOpenAndRestoredOnClose",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupPrompt_HiddenWhilePauseMenuOpenAndRestoredOnClose::RunTest(const FString& Parameters)
{
	using namespace MordecaiPickupPromptTestHelpers;

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue("test world with initialized GameInstance", WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return true;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	if (World)
	{
		World->InitializeActorsForPlay(FURL());
	}
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UMordecaiPauseMenuSubsystem* PauseSub = GameInstance ? GameInstance->GetSubsystem<UMordecaiPauseMenuSubsystem>() : nullptr;
	if (!TestNotNull("pause menu subsystem exists", PauseSub))
	{
		return true;
	}
	PauseSub->bCanPauseGame = false;

	FActorSpawnParameters SpawnParams;
	AActor* Owner = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull("owner actor spawned", Owner))
	{
		return true;
	}
	UMordecaiPickupInteractionComponent* Interaction = NewObject<UMordecaiPickupInteractionComponent>(Owner);
	Interaction->RegisterComponent();

	AMordecaiItemPickup* Pickup = World->SpawnActor<AMordecaiItemPickup>(
		AMordecaiItemPickup::StaticClass(), FVector(100.f, 0.f, 0.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull("pickup actor spawned", Pickup))
	{
		return true;
	}
	Pickup->ItemDefinition = MakeDef(FName("HealthPotion"), TEXT("Health Potion"));
	Pickup->DispatchBeginPlay();

	APlayerController* PC = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	if (!TestNotNull("player controller spawned", PC))
	{
		return true;
	}
	PC->Player = LocalPlayer;
	LocalPlayer->PlayerController = PC;

	UMordecaiPickupPromptWidget* Widget = NewObject<UMordecaiPickupPromptWidget>(World);
	if (!TestNotNull("pickup prompt widget created", Widget))
	{
		return true;
	}
	Widget->SetPlayerContext(FLocalPlayerContext(LocalPlayer, World));
	Widget->Initialize();
	TSharedRef<SWidget> PromptSlate = Widget->TakeWidget();
	(void)PromptSlate;
	Widget->BindToInteraction(Interaction);

	Interaction->RegisterPickup(Pickup);

	UWidget* PromptTag = Widget->WidgetTree ? Widget->WidgetTree->FindWidget(TEXT("PromptTag")) : nullptr;
	UWidget* PromptText = Widget->WidgetTree ? Widget->WidgetTree->FindWidget(TEXT("PromptText")) : nullptr;
	UWidget* InteractKey = Widget->WidgetTree ? Widget->WidgetTree->FindWidget(TEXT("InteractKey")) : nullptr;
	UWidget* HintPill = Widget->WidgetTree ? Widget->WidgetTree->FindWidget(TEXT("HintPill")) : nullptr;
	UWidgetComponent* NameTag = Pickup->GetNameTag();
	TestNotNull("PromptTag exists", PromptTag);
	TestNotNull("PromptText exists", PromptText);
	TestNotNull("InteractKey exists", InteractKey);
	TestNotNull("HintPill exists", HintPill);
	TestNotNull("Pickup NameTag exists", NameTag);

	// Before pause: prompt and world pickup NameTag are visible.
	TestTrue("Prompt visible while focused before pause", Widget->IsPromptVisible());
	if (PromptTag) { TestEqual("PromptTag visible before pause", PromptTag->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (PromptText) { TestEqual("PromptText visible before pause", PromptText->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (InteractKey) { TestEqual("InteractKey visible before pause", InteractKey->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (HintPill) { TestEqual("D20 HintPill visible before pause", HintPill->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (NameTag)
	{
		TestTrue("Pickup NameTag visible before pause", NameTag->IsVisible() && !NameTag->bHiddenInGame);
	}

	// Open pause shell: prompt and world NameTag MUST hide; D20 HintPill MUST remain visible.
	PauseSub->OpenPauseMenu();
	TestTrue("Pause menu is open", PauseSub->IsMenuOpen());
	TestFalse("Prompt hidden while pause shell is open (issue #250)", Widget->IsPromptVisible());
	if (PromptTag) { TestEqual("PromptTag collapsed while paused", PromptTag->GetVisibility(), ESlateVisibility::Collapsed); }
	if (PromptText) { TestEqual("PromptText collapsed while paused", PromptText->GetVisibility(), ESlateVisibility::Collapsed); }
	if (InteractKey) { TestEqual("InteractKey collapsed while paused", InteractKey->GetVisibility(), ESlateVisibility::Collapsed); }
	if (HintPill) { TestEqual("D20 HintPill stays visible under veil while paused", HintPill->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (NameTag)
	{
		TestFalse("Pickup NameTag hidden while paused (issue #250)", NameTag->IsVisible());
		TestTrue("Pickup NameTag HiddenInGame while paused (issue #250)", NameTag->bHiddenInGame);
	}

	// Close pause shell while still in range: prompt and world NameTag MUST restore immediately.
	PauseSub->ClosePauseMenu();
	TestFalse("Pause menu is closed", PauseSub->IsMenuOpen());
	TestTrue("Prompt restored after pause close while still in range", Widget->IsPromptVisible());
	if (PromptTag) { TestEqual("PromptTag restored after pause close", PromptTag->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (PromptText) { TestEqual("PromptText restored after pause close", PromptText->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (InteractKey) { TestEqual("InteractKey restored after pause close", InteractKey->GetVisibility(), ESlateVisibility::HitTestInvisible); }
	if (NameTag)
	{
		TestTrue("Pickup NameTag restored after pause close", NameTag->IsVisible() && !NameTag->bHiddenInGame);
	}

	// Re-open pause, lose pickup focus while paused, then close pause: prompt MUST stay hidden.
	PauseSub->OpenPauseMenu();
	Interaction->UnregisterPickup(Pickup);
	PauseSub->ClosePauseMenu();
	TestFalse("Prompt stays hidden on pause close when pickup focus was lost while paused", Widget->IsPromptVisible());
	if (PromptTag) { TestEqual("PromptTag stays collapsed when no longer in range", PromptTag->GetVisibility(), ESlateVisibility::Collapsed); }

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
