// Project Mordecai — Agent bridge state serialization tests (Specs/agent_bridge_v1.md §4 state)
// Headless tests for the read-only state gatherers, driven by NewObject'd components and actors.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ArrowComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Layout/Geometry.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Guid.h"

#include "AbilitySystem/Attributes/LyraHealthSet.h"
#include "GameModes/LyraGameState.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Combat/MordecaiProjectile.h"
#include "Mordecai/Enemy/MordecaiEnemyAIController.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/Items/MordecaiInventoryComponent.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/Items/MordecaiResourceLedger.h"
#include "Mordecai/Magic/MordecaiIllusionActor.h"
#include "Mordecai/MordecaiCharacter.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/MordecaiPlayerState.h"
#include "Mordecai/Playtest/MordecaiAgentBridgeProtocol.h"
#include "Mordecai/Playtest/MordecaiAgentBridgeState.h"
#include "Mordecai/UI/MordecaiCombatHUDWidget.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/UI/MordecaiDamagePopWidget.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/MordecaiInventoryWidget.h"
#include "Mordecai/UI/MordecaiPauseMenuWidget.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
#include "Mordecai/UI/MordecaiSpellCooldownWidget.h"
#include "Mordecai/UI/MordecaiTabButton.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "UI/Frontend/LyraFrontendStateComponent.h"
#include "UI/IndicatorSystem/IndicatorDescriptor.h"

namespace MordecaiAgentBridgeStateTestHelpers
{
	static UMordecaiItemDefinition* MakeDef(FName ItemId, const TCHAR* DisplayName, EMordecaiItemType Type,
		EMordecaiItemRarity Rarity = EMordecaiItemRarity::Common)
	{
		UMordecaiItemDefinition* Def = NewObject<UMordecaiItemDefinition>();
		Def->ItemId = ItemId;
		Def->DisplayName = FText::FromString(DisplayName);
		Def->ItemType = Type;
		Def->Rarity = Rarity;
		return Def;
	}

	static double Number(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		double Value = -1.0;
		return Object.IsValid() && Object->TryGetNumberField(Field, Value) ? Value : -12345.0;
	}

	static FVector VectorField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
		if (!Object.IsValid() || !Object->TryGetArrayField(Field, Array) || Array->Num() != 3)
		{
			return FVector(-12345.0);
		}
		return FVector((*Array)[0]->AsNumber(), (*Array)[1]->AsNumber(), (*Array)[2]->AsNumber());
	}

	static bool IsNullField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		return Object.IsValid() && Object->HasTypedField<EJson::Null>(Field);
	}

	/** A game world for actors that must be spawned (pickups). */
	struct FBridgeStateTestWorld
	{
		UWorld* World = nullptr;

		bool Setup()
		{
			if (!GEngine)
			{
				return false;
			}
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!World)
			{
				return false;
			}
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			return true;
		}

		void Teardown()
		{
			if (World && GEngine)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			World = nullptr;
		}
	};

	/**
	 * A game world whose actors are initialized as on a map load (InitializeActorsForPlay, so spawned
	 * actors run PostInitializeComponents and their ASCs register their attribute sets), an optional
	 * Lyra game state (Lyra player states require one), and a player controller with a ULocalPlayer so
	 * native user widgets get a valid player context and build their trees in NativeOnInitialized.
	 */
	struct FBridgeGameTestEnv
	{
		UWorld* World = nullptr;
		APlayerController* PC = nullptr;
		ULocalPlayer* LocalPlayer = nullptr;

		bool Setup(bool bWithGameState)
		{
			if (!GEngine)
			{
				return false;
			}
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!World)
			{
				return false;
			}
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			if (bWithGameState && !World->SpawnActor<ALyraGameState>(ALyraGameState::StaticClass()))
			{
				return false;
			}
			PC = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			if (!PC)
			{
				return false;
			}
			LocalPlayer = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
			PC->Player = LocalPlayer;
			LocalPlayer->PlayerController = PC;
			return FLocalPlayerContext(LocalPlayer, World).IsValid();
		}

		/** CreateWidget's path for a native widget: player context, then Initialize (runs NativeOnInitialized). */
		template <typename TWidget>
		TWidget* MakeUserWidget()
		{
			TWidget* Widget = NewObject<TWidget>(World);
			Widget->SetPlayerContext(FLocalPlayerContext(LocalPlayer, World));
			Widget->Initialize();
			return Widget;
		}

		void Teardown()
		{
			if (PC)
			{
				PC->Player = nullptr;
			}
			if (LocalPlayer)
			{
				LocalPlayer->PlayerController = nullptr;
			}
			if (World && GEngine)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			World = nullptr;
			PC = nullptr;
			LocalPlayer = nullptr;
		}
	};

	static TSharedPtr<FJsonObject> ObjectAt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		const TSharedPtr<FJsonObject>* Out = nullptr;
		return Object.IsValid() && Object->TryGetObjectField(Field, Out) ? *Out : nullptr;
	}

	static TArray<TSharedPtr<FJsonValue>> ArrayAt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		const TArray<TSharedPtr<FJsonValue>>* Out = nullptr;
		return Object.IsValid() && Object->TryGetArrayField(Field, Out) ? *Out : TArray<TSharedPtr<FJsonValue>>();
	}

	static FString StringAt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		FString Out;
		return Object.IsValid() && Object->TryGetStringField(Field, Out) ? Out : FString(TEXT("<missing>"));
	}

	/** An actors[] entry's first text_labels[] object, or null (a missing label fails its checks instead of crashing the run). */
	static TSharedPtr<FJsonObject> FirstTextLabel(const TSharedPtr<FJsonObject>& ActorEntry)
	{
		const TArray<TSharedPtr<FJsonValue>> Labels = ArrayAt(ActorEntry, TEXT("text_labels"));
		return Labels.Num() > 0 && Labels[0].IsValid() && Labels[0]->Type == EJson::Object ? Labels[0]->AsObject() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_InventoryAndLedger,
	"Mordecai.Playtest.AgentBridge.State.InventoryAndLedger",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_InventoryAndLedger::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	UMordecaiInventoryComponent* Inventory = NewObject<UMordecaiInventoryComponent>();
	UMordecaiResourceLedger* Ledger = NewObject<UMordecaiResourceLedger>();
	Inventory->SetResourceLedger(Ledger);

	UMordecaiItemDefinition* Potion = MakeDef(TEXT("TestItem_HealthPotion"), TEXT("Health Potion"), EMordecaiItemType::Consumable);
	Potion->Stackable = true;
	Potion->MaxStackSize = 10;
	UMordecaiItemDefinition* Sword = MakeDef(TEXT("TestItem_RustySword"), TEXT("Rusty Sword"), EMordecaiItemType::Weapon);
	UMordecaiItemDefinition* Amulet = MakeDef(TEXT("TestItem_MysteriousAmulet"), TEXT("Mysterious Amulet"), EMordecaiItemType::MagicalItem, EMordecaiItemRarity::Purple);
	Amulet->Subtype = TEXT("Amulet");
	Amulet->UsesIdentification = true;
	Amulet->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;
	UMordecaiItemDefinition* Ore = MakeDef(TEXT("TestItem_IronOre"), TEXT("Iron Ore"), EMordecaiItemType::Material);
	Ore->AutoStoreOnPickup = true;
	Ore->Stackable = true;
	Ore->MaxStackSize = 99;
	UMordecaiItemDefinition* Stone = MakeDef(TEXT("TestItem_TownStone"), TEXT("Town Stone"), EMordecaiItemType::TownResource);
	Stone->AutoStoreOnPickup = true;
	Stone->Stackable = true;
	Stone->MaxStackSize = 99;

	Inventory->PickupItem(Potion, 2);
	Inventory->PickupItem(Sword, 1);
	Inventory->PickupItem(Amulet, 1);
	Inventory->PickupItem(Ore, 3);
	Inventory->PickupItem(Stone, 1);

	const TSharedRef<FJsonObject> Section = MordecaiAgentBridge::State::GatherInventory(Inventory, Ledger);
	TestTrue("valid", Section->GetBoolField(TEXT("valid")));
	TestEqual("count (instances)", Number(Section, TEXT("count")), 3.0);
	TestEqual("ledger_count", Number(Section, TEXT("ledger_count")), 2.0);

	const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
	if (TestTrue("items array", Section->TryGetArrayField(TEXT("items"), Items)) && TestEqual("three items", Items->Num(), 3))
	{
		const TArray<FMordecaiItemInstance> Sorted = Inventory->GetSortedItems();
		// UI order (GetSortedItems): weapon, magical item, consumable
		const TSharedPtr<FJsonObject> First = (*Items)[0]->AsObject();
		TestEqual("first item_id", First->GetStringField(TEXT("item_id")), FString(TEXT("TestItem_RustySword")));
		TestEqual("first display_name", First->GetStringField(TEXT("display_name")), FString(TEXT("Rusty Sword")));
		TestEqual("first type", First->GetStringField(TEXT("type")), FString(TEXT("Weapon")));
		TestEqual("first rarity", First->GetStringField(TEXT("rarity")), FString(TEXT("Common")));
		TestTrue("first identified", First->GetBoolField(TEXT("identified")));
		TestFalse("first not equipped", First->GetBoolField(TEXT("equipped")));
		TestEqual("first quantity", Number(First, TEXT("quantity")), 1.0);
		TestEqual("instance_id is the 32-digit guid", First->GetStringField(TEXT("instance_id")), Sorted[0].InstanceId.ToString());

		const TSharedPtr<FJsonObject> Second = (*Items)[1]->AsObject();
		TestEqual("amulet item_id", Second->GetStringField(TEXT("item_id")), FString(TEXT("TestItem_MysteriousAmulet")));
		TestEqual("amulet shows the identification-aware name", Second->GetStringField(TEXT("display_name")), FString(TEXT("Unidentified Purple Amulet")));
		TestFalse("amulet unidentified", Second->GetBoolField(TEXT("identified")));
		TestEqual("amulet rarity", Second->GetStringField(TEXT("rarity")), FString(TEXT("Purple")));
		TestEqual("amulet type", Second->GetStringField(TEXT("type")), FString(TEXT("MagicalItem")));

		const TSharedPtr<FJsonObject> Third = (*Items)[2]->AsObject();
		TestEqual("potion item_id", Third->GetStringField(TEXT("item_id")), FString(TEXT("TestItem_HealthPotion")));
		TestEqual("potion stack quantity", Number(Third, TEXT("quantity")), 2.0);
	}

	const TArray<TSharedPtr<FJsonValue>>* LedgerEntries = nullptr;
	if (TestTrue("ledger array", Section->TryGetArrayField(TEXT("ledger"), LedgerEntries)) && TestEqual("two ledger entries", LedgerEntries->Num(), 2))
	{
		bool bFoundOre = false;
		for (const TSharedPtr<FJsonValue>& Entry : *LedgerEntries)
		{
			const TSharedPtr<FJsonObject> Object = Entry->AsObject();
			if (Object->GetStringField(TEXT("item_id")) == TEXT("TestItem_IronOre"))
			{
				bFoundOre = true;
				TestEqual("ore display_name", Object->GetStringField(TEXT("display_name")), FString(TEXT("Iron Ore")));
				TestEqual("ore count", Number(Object, TEXT("count")), 3.0);
			}
		}
		TestTrue("ore in the ledger", bFoundOre);
	}

	// Identification changes what is reported
	Inventory->SetInstanceIdentificationState(Inventory->GetSortedItems()[1].InstanceId, EMordecaiIdentificationState::Identified);
	const TSharedRef<FJsonObject> After = MordecaiAgentBridge::State::GatherInventory(Inventory, Ledger);
	const TArray<TSharedPtr<FJsonValue>>* AfterItems = nullptr;
	if (After->TryGetArrayField(TEXT("items"), AfterItems) && AfterItems->Num() == 3)
	{
		const TSharedPtr<FJsonObject> Amulet2 = (*AfterItems)[1]->AsObject();
		TestEqual("identified name", Amulet2->GetStringField(TEXT("display_name")), FString(TEXT("Mysterious Amulet")));
		TestTrue("identified", Amulet2->GetBoolField(TEXT("identified")));
	}

	// Missing sources are invalid, never invented
	const TSharedRef<FJsonObject> Missing = MordecaiAgentBridge::State::GatherInventory(nullptr, nullptr);
	TestFalse("no inventory -> invalid", Missing->GetBoolField(TEXT("valid")));
	TestFalse("invalid has a reason", Missing->GetStringField(TEXT("reason")).IsEmpty());
	TestFalse("invalid invents no count", Missing->HasField(TEXT("count")));

	const TSharedRef<FJsonObject> NoLedger = MordecaiAgentBridge::State::GatherInventory(Inventory, nullptr);
	TestTrue("inventory without a ledger is valid", NoLedger->GetBoolField(TEXT("valid")));
	TestTrue("ledger_count is null without a ledger", IsNullField(NoLedger, TEXT("ledger_count")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_Attributes,
	"Mordecai.Playtest.AgentBridge.State.Attributes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_Attributes::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	UMordecaiAttributeSet* Attributes = NewObject<UMordecaiAttributeSet>();
	Attributes->InitHealth(75.f);
	Attributes->InitMaxHealth(120.f);
	Attributes->InitStamina(-12.5f);
	Attributes->InitMaxStamina(100.f);
	Attributes->InitPosture(40.f);
	Attributes->InitMaxPosture(100.f);
	Attributes->InitSpellPoints(7.f);
	Attributes->InitMaxSpellPoints(10.f);

	const TSharedRef<FJsonObject> Json = MordecaiAgentBridge::State::MakeAttributes(Attributes);
	TestEqual("health", Number(Json, TEXT("health")), 75.0);
	TestEqual("max_health", Number(Json, TEXT("max_health")), 120.0);
	TestEqual("negative stamina is allowed", Number(Json, TEXT("stamina")), -12.5);
	TestEqual("max_stamina", Number(Json, TEXT("max_stamina")), 100.0);
	TestEqual("posture", Number(Json, TEXT("posture")), 40.0);
	TestEqual("max_posture", Number(Json, TEXT("max_posture")), 100.0);
	TestEqual("spell_points", Number(Json, TEXT("spell_points")), 7.0);
	TestEqual("max_spell_points", Number(Json, TEXT("max_spell_points")), 10.0);
	TestEqual(
		"spell_points_regen_multiplier",
		Number(Json, TEXT("spell_points_regen_multiplier")),
		1.0);
	TestEqual("exactly the nine resource fields", Json->Values.Num(), 9);

	const TSharedRef<FJsonObject> Missing = MordecaiAgentBridge::State::MakeAttributes(nullptr);
	TestFalse("no attribute set -> invalid", Missing->GetBoolField(TEXT("valid")));
	TestFalse("no invented health", Missing->HasField(TEXT("health")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_PickupEntries,
	"Mordecai.Playtest.AgentBridge.State.PickupEntries",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_PickupEntries::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	FBridgeStateTestWorld Env;
	if (!TestTrue("world created", Env.Setup()))
	{
		return true;
	}

	AMordecaiItemPickup* Pickup = Env.World->SpawnActor<AMordecaiItemPickup>(
		AMordecaiItemPickup::StaticClass(), FVector(400.0, 0.0, 30.0), FRotator::ZeroRotator, FActorSpawnParameters());
	if (!TestNotNull("pickup spawned", Pickup))
	{
		Env.Teardown();
		return true;
	}
	Pickup->ItemDefinition = MakeDef(TEXT("TestItem_HealthPotion"), TEXT("Health Potion"), EMordecaiItemType::Consumable);
	Pickup->DispatchBeginPlay(); // writes the display name into the name label
#if WITH_EDITOR
	Pickup->SetActorLabel(TEXT("TestPickup_HealthPotion"), /*bMarkDirty*/ false);
	const FString ExpectedLabel = TEXT("TestPickup_HealthPotion");
#else
	const FString ExpectedLabel = Pickup->GetActorNameOrLabel();
#endif

	const FVector Origin(0.0, 0.0, 92.0);
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakePickupEntry(Pickup, &Origin);
	TestEqual("label is GetActorNameOrLabel", Entry->GetStringField(TEXT("label")), ExpectedLabel);
	TestEqual("item_id", Entry->GetStringField(TEXT("item_id")), FString(TEXT("TestItem_HealthPotion")));
	TestEqual("display_name", Entry->GetStringField(TEXT("display_name")), FString(TEXT("Health Potion")));
	TestEqual("location", VectorField(Entry, TEXT("location")), FVector(400.0, 0.0, 30.0));
	TestEqual("distance from the origin", Number(Entry, TEXT("distance")), FVector::Dist(Origin, FVector(400.0, 0.0, 30.0)), 0.001);

	const TSharedRef<FJsonObject> NoOrigin = MordecaiAgentBridge::State::MakePickupEntry(Pickup, nullptr);
	TestTrue("distance is null without an origin", IsNullField(NoOrigin, TEXT("distance")));

	// The same pickup as an actors[] entry
	const TSharedRef<FJsonObject> Actor = MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin);
	TestEqual("actor label", Actor->GetStringField(TEXT("label")), ExpectedLabel);
	TestEqual("actor kind", Actor->GetStringField(TEXT("kind")), FString(TEXT("pickup")));
	TestEqual("actor native class", Actor->GetStringField(TEXT("native_class")), FString(TEXT("MordecaiItemPickup")));
	TestEqual("actor name", Actor->GetStringField(TEXT("name")), Pickup->GetName());
	TestTrue("pickup has no health", IsNullField(Actor, TEXT("health")));
	TestTrue("pickup has no is_dead", IsNullField(Actor, TEXT("is_dead")));
	TestTrue("pickup has no ai_state", IsNullField(Actor, TEXT("ai_state")));
	TestFalse("not hidden", Actor->GetBoolField(TEXT("hidden")));
	TestFalse("display mesh without a mesh is not visible", Actor->GetBoolField(TEXT("has_visible_mesh")));
	TestTrue("pickups are listed by default", MordecaiAgentBridge::State::IsInterestingActor(Pickup));

	// Its in-world name tag is a screen-space UWidgetComponent (NameTag): text_labels, not widgets (US-110, AC-110.5)
	TestEqual("pickup NameTag is reported in text_labels, not widgets", ArrayAt(Actor, TEXT("widgets")).Num(), 0);
	const TArray<TSharedPtr<FJsonValue>> Labels = ArrayAt(Actor, TEXT("text_labels"));
	if (TestEqual("one text label", Labels.Num(), 1))
	{
		const TSharedPtr<FJsonObject> Label = Labels[0]->AsObject();
		TestEqualSensitive("component", StringAt(Label, TEXT("component")), FString(TEXT("NameTag")));
		TestEqualSensitive("text is the rendered widget text", StringAt(Label, TEXT("text")), FString(TEXT("Health Potion")));
		TestEqualSensitive("state defaults to near", StringAt(Label, TEXT("state")), FString(TEXT("near")));
		TestEqualSensitive("screen-space widget declares space=screen", StringAt(Label, TEXT("space")), FString(TEXT("screen")));
		TestTrue("visible", Label.IsValid() && Label->GetBoolField(TEXT("visible")));
		TestTrue("screen-space widget omits fake facing", IsNullField(Label, TEXT("facing")));
		TestTrue("screen-space widget omits fake upright", IsNullField(Label, TEXT("upright")));
	}

	// Screen-space NameTag still reports space=screen and does not fabricate facing/upright even with a camera view.
	const FRotator DioramaView(-50.0, 0.0, 0.0);
	TSharedPtr<FJsonObject> Measured = FirstTextLabel(MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin, &DioramaView));
	TestEqualSensitive("screen-space NameTag space", StringAt(Measured, TEXT("space")), FString(TEXT("screen")));
	TestTrue("screen-space NameTag facing omitted", IsNullField(Measured, TEXT("facing")));
	TestTrue("screen-space NameTag upright omitted", IsNullField(Measured, TEXT("upright")));

	Pickup->SetLabelFocused(true);
	Measured = FirstTextLabel(MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin, &DioramaView));
	TestEqualSensitive("focused state reported", StringAt(Measured, TEXT("state")), FString(TEXT("focused")));
	Pickup->SetLabelFocused(false);

	// Missing widget MUST honestly report visible:false and empty text (never fall back to GetItemDisplayName)
	Pickup->GetNameTag()->SetWidget(nullptr);
	Measured = FirstTextLabel(MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin, &DioramaView));
	TestFalse("missing widget reports visible=false", Measured.IsValid() && Measured->GetBoolField(TEXT("visible")));
	TestEqualSensitive("missing widget reports empty text", StringAt(Measured, TEXT("text")), FString());
	Pickup->GetNameTag()->InitWidget();
	Pickup->SetLabelFocused(false);

	// UTextRenderComponent dot-product math remains intact for any actor that still owns a TextRender.
	AActor* TextActor = Env.World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, FActorSpawnParameters());
	UTextRenderComponent* TextComp = NewObject<UTextRenderComponent>(TextActor, TEXT("RawText"));
	TextComp->RegisterComponent();
	TextComp->SetText(FText::FromString(TEXT("Raw Label")));
	TextComp->SetWorldRotation(FRotator(45.0, 90.0, 0.0));
	TSharedPtr<FJsonObject> RawMeasured = MordecaiAgentBridge::State::MakeTextLabelEntry(TextComp, TextActor, &DioramaView);
	TestEqual("a TextRender turned 90 degrees: facing", Number(RawMeasured, TEXT("facing")), 0.542, 0.001);
	TestEqual("a TextRender turned 90 degrees: upright", Number(RawMeasured, TEXT("upright")), 0.0, 0.001);
	TextComp->SetWorldRotation(FRotator(50.0, 180.0, 0.0));
	RawMeasured = MordecaiAgentBridge::State::MakeTextLabelEntry(TextComp, TextActor, &DioramaView);
	TestEqual("a TextRender square to the camera: facing", Number(RawMeasured, TEXT("facing")), 1.0, 0.001);
	TestEqual("a TextRender reading left to right: upright", Number(RawMeasured, TEXT("upright")), 1.0, 0.001);
	TextComp->SetWorldRotation(FRotator(-50.0, 0.0, 0.0));
	RawMeasured = MordecaiAgentBridge::State::MakeTextLabelEntry(TextComp, TextActor, &DioramaView);
	TestEqual("a TextRender facing away: facing", Number(RawMeasured, TEXT("facing")), -1.0, 0.001);
	TestEqual("a TextRender right to left: upright", Number(RawMeasured, TEXT("upright")), -1.0, 0.001);

	Pickup->SetActorHiddenInGame(true);
	Measured = FirstTextLabel(MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin));
	TestTrue("a hidden pickup's label is not visible", Measured.IsValid() && !Measured->GetBoolField(TEXT("visible")));
	Pickup->SetActorHiddenInGame(false);
	Pickup->GetNameTag()->SetVisibility(false);
	Measured = FirstTextLabel(MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin));
	TestTrue("a hidden label is not visible", Measured.IsValid() && !Measured->GetBoolField(TEXT("visible")));

	AActor* Plain = Env.World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, FActorSpawnParameters());
	TestEqual("plain actor kind", MordecaiAgentBridge::State::ClassifyActorKind(Plain), FString(TEXT("other")));
	TestFalse("plain actors are level noise", MordecaiAgentBridge::State::IsInterestingActor(Plain));

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_EnemyActorEntry,
	"Mordecai.Playtest.AgentBridge.State.EnemyActorEntry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_EnemyActorEntry::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	// A NewObject'd enemy never ran InitializeComponent, so its ASC has no registered sets: this covers
	// the GetMordecaiAttributeSet() fallback. The ASC branch is EnemyHealthFromItsOwnASC below.
	AMordecaiEnemyCharacter* Enemy = NewObject<AMordecaiEnemyCharacter>();
	if (!TestNotNull("enemy created", Enemy) || !TestNotNull("enemy attribute set", Enemy->GetMordecaiAttributeSet()))
	{
		return true;
	}
	Enemy->GetMordecaiAttributeSet()->InitHealth(150.f);
	Enemy->GetMordecaiAttributeSet()->InitMaxHealth(200.f);
	TestNull("no set registered on the uninitialized ASC (fallback path)", Enemy->GetAbilitySystemComponent()->GetSet<UMordecaiAttributeSet>());

	float Current = 0.f;
	float Max = 0.f;
	TestTrue("enemy health found", MordecaiAgentBridge::State::GetActorHealth(Enemy, Current, Max));
	TestEqual("current health from the fallback set", Current, 150.f);
	TestEqual("max health from the fallback set", Max, 200.f);

	const FVector Origin(100.0, 0.0, 0.0);
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeActorEntry(Enemy, &Origin);
	TestEqual("kind", Entry->GetStringField(TEXT("kind")), FString(TEXT("enemy")));
	TestEqual("native_class", Entry->GetStringField(TEXT("native_class")), FString(TEXT("MordecaiEnemyCharacter")));
	TestEqual("class", Entry->GetStringField(TEXT("class")), FString(TEXT("MordecaiEnemyCharacter")));
	TestEqual("distance", Number(Entry, TEXT("distance")), 100.0);
	const TSharedPtr<FJsonObject>* Health = nullptr;
	if (TestTrue("health object", Entry->TryGetObjectField(TEXT("health"), Health)))
	{
		TestEqual("health.current", Number(*Health, TEXT("current")), 150.0);
		TestEqual("health.max", Number(*Health, TEXT("max")), 200.0);
	}
	TestTrue("is_dead is a bool for enemies", Entry->HasTypedField<EJson::Boolean>(TEXT("is_dead")) && !Entry->GetBoolField(TEXT("is_dead")));
	TestTrue("no AI controller -> ai_state null", IsNullField(Entry, TEXT("ai_state")));
	TestTrue("no AI controller -> spawn_location null", IsNullField(Entry, TEXT("spawn_location")));
	TestFalse("no mesh asset -> not visible", Entry->GetBoolField(TEXT("has_visible_mesh")));
	TestTrue("tags array", Entry->HasTypedField<EJson::Array>(TEXT("tags")));
	TestTrue("widgets array", Entry->HasTypedField<EJson::Array>(TEXT("widgets")));
	TestTrue("text_labels array", Entry->HasTypedField<EJson::Array>(TEXT("text_labels")));
	TestEqual("an enemy has no text labels", ArrayAt(Entry, TEXT("text_labels")).Num(), 0);
	TestTrue("enemies are listed by default", MordecaiAgentBridge::State::IsInterestingActor(Enemy));

	Enemy->EnterDeathState();
	const TSharedRef<FJsonObject> Dead = MordecaiAgentBridge::State::MakeActorEntry(Enemy, &Origin);
	TestTrue("is_dead after death", Dead->GetBoolField(TEXT("is_dead")));
	bool bDeadTag = false;
	for (const TSharedPtr<FJsonValue>& Tag : Dead->GetArrayField(TEXT("tags")))
	{
		bDeadTag |= Tag->AsString() == TEXT("Mordecai.State.Dead");
	}
	TestTrue("dead tag reported", bDeadTag);

	TestEqual("illusion kind", MordecaiAgentBridge::State::ClassifyActorKind(NewObject<AMordecaiIllusionActor>()), FString(TEXT("illusion")));
	TestEqual("projectile kind", MordecaiAgentBridge::State::ClassifyActorKind(NewObject<AMordecaiProjectile>()), FString(TEXT("projectile")));
	TestEqual("native class of a native class", MordecaiAgentBridge::State::GetNativeClassName(AMordecaiEnemyCharacter::StaticClass()), FString(TEXT("MordecaiEnemyCharacter")));
	TestFalse("null actor has no health", MordecaiAgentBridge::State::GetActorHealth(nullptr, Current, Max));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_EnemySpawnLocationSurvivesApproach,
	"Mordecai.Playtest.AgentBridge.State.EnemySpawnLocationSurvivesApproach",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_EnemySpawnLocationSurvivesApproach::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	FBridgeStateTestWorld Env;
	if (!TestTrue("world created", Env.Setup()))
	{
		return true;
	}

	const FVector SpawnLocation(600.0, 0.0, 92.0);
	AMordecaiEnemyCharacter* Enemy = Env.World->SpawnActor<AMordecaiEnemyCharacter>(
		AMordecaiEnemyCharacter::StaticClass(), SpawnLocation, FRotator::ZeroRotator, FActorSpawnParameters());
	AMordecaiEnemyAIController* AI = Env.World->SpawnActor<AMordecaiEnemyAIController>(
		AMordecaiEnemyAIController::StaticClass(), FTransform::Identity, FActorSpawnParameters());
	if (!TestNotNull("enemy spawned", Enemy) || !TestNotNull("AI spawned", AI))
	{
		Env.Teardown();
		return true;
	}

	AI->Possess(Enemy);
	Enemy->SetActorLocation(FVector(150.0, 0.0, 92.0));

	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeActorEntry(Enemy, nullptr);
	TestEqual("location follows the approached enemy", VectorField(Entry, TEXT("location")), FVector(150.0, 0.0, 92.0));
	TestEqual("spawn_location remains the possession location", VectorField(Entry, TEXT("spawn_location")), SpawnLocation);

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_PlayerAndEnemyFacingArrows,
	"Mordecai.Playtest.AgentBridge.State.PlayerAndEnemyFacingArrows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_PlayerAndEnemyFacingArrows::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	AMordecaiCharacter* Player = Env.World->SpawnActor<AMordecaiCharacter>(
		AMordecaiCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	AMordecaiEnemyCharacter* Enemy = Env.World->SpawnActor<AMordecaiEnemyCharacter>(
		AMordecaiEnemyCharacter::StaticClass(), FVector(300.0, 0.0, 0.0), FRotator::ZeroRotator);
	if (!TestNotNull("player spawned", Player) || !TestNotNull("enemy spawned", Enemy))
	{
		Env.Teardown();
		return true;
	}

	auto CheckArrowJson = [this](const TCHAR* Label, const TSharedPtr<FJsonObject>& Arrow)
	{
		if (!TestNotNull(FString::Printf(TEXT("%s arrow state"), Label), Arrow.Get()))
		{
			return;
		}
		TestFalse(FString::Printf(TEXT("%s arrow is not hidden in game"), Label),
			Arrow->GetBoolField(TEXT("hidden_in_game")));
		TestFalse(FString::Printf(TEXT("%s owner is not hidden"), Label),
			Arrow->GetBoolField(TEXT("owner_hidden")));
		TestTrue(FString::Printf(TEXT("%s scene-proxy field is present"), Label),
			Arrow->HasTypedField<EJson::Boolean>(TEXT("scene_proxy_present")));
		TestTrue(FString::Printf(TEXT("%s recently-rendered field is present"), Label),
			Arrow->HasTypedField<EJson::Boolean>(TEXT("was_recently_rendered")));
		TestEqual(FString::Printf(TEXT("%s arrow length"), Label), Number(Arrow, TEXT("arrow_length")), 80.0);
		TestEqual(FString::Printf(TEXT("%s arrow size"), Label), Number(Arrow, TEXT("arrow_size")), 1.5);
		TestFalse(FString::Printf(TEXT("%s arrow is not owner-only"), Label),
			Arrow->GetBoolField(TEXT("only_owner_see")));
		TestFalse(FString::Printf(TEXT("%s arrow is not hidden from its owner"), Label),
			Arrow->GetBoolField(TEXT("owner_no_see")));
	};

	FMordecaiAgentBridgeStateContext Context;
	Context.World = Env.World;
	Context.PlayerController = Env.PC;
	Context.Pawn = Player;
	const TSharedPtr<FJsonObject> PlayerState =
		MordecaiAgentBridge::State::GatherSection(Context, TEXT("player"), 1500.0, false)->AsObject();
	CheckArrowJson(TEXT("player"), ObjectAt(PlayerState, TEXT("facing_arrow")));

	const FVector PlayerLocation = Player->GetActorLocation();
	const TSharedRef<FJsonObject> EnemyState =
		MordecaiAgentBridge::State::MakeActorEntry(Enemy, &PlayerLocation);
	CheckArrowJson(TEXT("enemy"), ObjectAt(EnemyState, TEXT("facing_arrow")));

	UArrowComponent* PlayerArrow = Player->GetFacingArrow();
	UArrowComponent* EnemyArrow = Enemy->GetFacingArrow();
	TestTrue("Spawned player arrow is registered", PlayerArrow && PlayerArrow->IsRegistered());
	TestTrue("Spawned enemy arrow is registered", EnemyArrow && EnemyArrow->IsRegistered());
	if (EnemyArrow)
	{
		Enemy->EnterDeathState();
		const TSharedPtr<FJsonObject> DeadArrow =
			ObjectAt(MordecaiAgentBridge::State::MakeActorEntry(Enemy, nullptr), TEXT("facing_arrow"));
		TestFalse("A dead enemy does not hide its arrow", DeadArrow->GetBoolField(TEXT("hidden_in_game")));
	}

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_SectionsWithoutAGame,
	"Mordecai.Playtest.AgentBridge.State.SectionsWithoutAGame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_SectionsWithoutAGame::RunTest(const FString& Parameters)
{
	const FMordecaiAgentBridgeStateContext Empty;

	const TSharedRef<FJsonObject> All = MordecaiAgentBridge::State::GatherState(Empty, {}, 1500.0, false);
	for (const FString& Section : MordecaiAgentBridge::GetStateSectionNames())
	{
		const TSharedPtr<FJsonObject>* Object = nullptr;
		TestTrue(FString::Printf(TEXT("'%s' present as an object"), *Section), All->TryGetObjectField(Section, Object));
		if (Object)
		{
			TestFalse(FString::Printf(TEXT("'%s' invalid without a game"), *Section), (*Object)->GetBoolField(TEXT("valid")));
			TestFalse(FString::Printf(TEXT("'%s' says why"), *Section), (*Object)->GetStringField(TEXT("reason")).IsEmpty());
		}
	}
	TestEqual("all ten sections", All->Values.Num(), 10);

	const TSharedRef<FJsonObject> Subset = MordecaiAgentBridge::State::GatherState(Empty, { TEXT("inventory"), TEXT("game") }, 1500.0, false);
	TestEqual("only the requested sections", Subset->Values.Num(), 2);
	TestTrue("inventory present", Subset->HasField(TEXT("inventory")));
	TestTrue("game present", Subset->HasField(TEXT("game")));

	const TSharedRef<FJsonObject> Invalid = MordecaiAgentBridge::State::MakeInvalidSection(TEXT("no pawn"));
	TestFalse("invalid section", Invalid->GetBoolField(TEXT("valid")));
	TestEqual("reason", Invalid->GetStringField(TEXT("reason")), FString(TEXT("no pawn")));

	TestFalse("not ready without a game", MordecaiAgentBridge::State::GetReadiness(Empty).IsReady());
	TestFalse("no viewport transform without a viewport", FMordecaiAgentBridgeViewportTransform::FromViewportClient(nullptr).bValid);
	TestFalse("null widget is not on screen", MordecaiAgentBridge::State::IsWidgetOnScreen(nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_CameraOccluders,
	"Mordecai.Playtest.AgentBridge.State.CameraOccludersExposeFade",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_CameraOccluders::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeStateTestWorld Env;
	if (!TestTrue("Test world created", Env.Setup()))
	{
		return true;
	}

	AActor* Wall = Env.World->SpawnActor<AActor>();
	UStaticMeshComponent* Mesh = Wall
		? NewObject<UStaticMeshComponent>(Wall, TEXT("FadeMesh"))
		: nullptr;
	if (!TestNotNull("Wall actor spawned", Wall) || !TestNotNull("Wall mesh created", Mesh))
	{
		Env.Teardown();
		return true;
	}
	Wall->AddInstanceComponent(Mesh);
	Mesh->RegisterComponent();
	Mesh->ComponentTags.Add(TEXT("Mordecai.OcclusionFade"));
	Mesh->SetCollisionObjectType(ECC_WorldStatic);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));
	UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0);
	if (TestNotNull("Dynamic material created", Material))
	{
		Material->SetScalarParameterValue(TEXT("MordecaiOcclusionFade"), 0.25f);
	}

	UInstancedStaticMeshComponent* InstancedMesh =
		NewObject<UInstancedStaticMeshComponent>(Wall, TEXT("TaggedInstancedMesh"));
	Wall->AddInstanceComponent(InstancedMesh);
	InstancedMesh->RegisterComponent();
	InstancedMesh->ComponentTags.Add(TEXT("Mordecai.OcclusionFade"));
	InstancedMesh->SetCollisionObjectType(ECC_WorldStatic);
	InstancedMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	InstancedMesh->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));
	if (UMaterialInstanceDynamic* InstancedMaterial = InstancedMesh->CreateDynamicMaterialInstance(0))
	{
		InstancedMaterial->SetScalarParameterValue(TEXT("MordecaiOcclusionFade"), 0.5f);
	}

	UStaticMeshComponent* PawnMesh = NewObject<UStaticMeshComponent>(Wall, TEXT("TaggedPawnMesh"));
	Wall->AddInstanceComponent(PawnMesh);
	PawnMesh->RegisterComponent();
	PawnMesh->ComponentTags.Add(TEXT("Mordecai.OcclusionFade"));
	PawnMesh->SetCollisionObjectType(ECC_Pawn);
	PawnMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	PawnMesh->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));
	if (UMaterialInstanceDynamic* PawnMaterial = PawnMesh->CreateDynamicMaterialInstance(0))
	{
		PawnMaterial->SetScalarParameterValue(TEXT("MordecaiOcclusionFade"), 0.75f);
	}

	FMordecaiAgentBridgeStateContext Context;
	Context.World = Env.World;
	const TSharedPtr<FJsonObject> Camera =
		MordecaiAgentBridge::State::GatherSection(
			Context, TEXT("camera"), 1500.0, false)->AsObject();
	TestTrue("Camera section valid", Camera->GetBoolField(TEXT("valid")));
	const TArray<TSharedPtr<FJsonValue>>* Occluders = nullptr;
	if (TestTrue("Camera section has occluders", Camera->TryGetArrayField(TEXT("occluders"), Occluders))
		&& TestEqual("Only runtime-eligible tagged mesh is exposed", Occluders->Num(), 1))
	{
		const TSharedPtr<FJsonObject> Entry = (*Occluders)[0]->AsObject();
		TestEqual("Owning actor name exposed", Entry->GetStringField(TEXT("name")), Wall->GetActorNameOrLabel());
		TestEqual("Component name exposed", Entry->GetStringField(TEXT("component")), Mesh->GetName());
		TestEqual("Current fade exposed", static_cast<float>(Entry->GetNumberField(TEXT("fade"))), 0.25f);
	}

	Env.Teardown();
	return true;
}

// ===========================================================================
// Ids: a cooked game prints FNames in the first-registered case (§4)
// ===========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_PauseMenuTabIdsAreLowercase,
	"Mordecai.Playtest.AgentBridge.State.PauseMenuTabIdsAreLowercase",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_PauseMenuTabIdsAreLowercase::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	// The packaged game's tab id FName("inventory") prints "Inventory" because the UHT parameter
	// "Inventory" (BindToInventory) registered that spelling first; "character" likewise prints
	// "Character". This editor build preserves case, so the tabs are registered under the spellings
	// a cooked build hands back, and the bridge must still emit the canonical lowercase ids.
	const FName CookedInventory(TEXT("Inventory"));
	const FName CookedCharacter(TEXT("Character"));
	TestTrue("same FName as the tab id", CookedInventory == UMordecaiInventoryWidget::GetInventoryTabId());

	UMordecaiPauseMenuWidget* Menu = NewObject<UMordecaiPauseMenuWidget>(GetTransientPackage());
	Menu->RegisterTab(CookedCharacter, FText::FromString(TEXT("Character")), UUserWidget::StaticClass());
	Menu->RegisterTab(CookedInventory, FText::FromString(TEXT("Inventory")), UMordecaiInventoryWidget::StaticClass());
	Menu->SetActiveTab(CookedInventory);
	TestEqualSensitive("the widget reports the cooked spelling", Menu->GetActiveTabId().ToString(), FString(TEXT("Inventory")));

	const TSharedRef<FJsonObject> PauseMenu = MordecaiAgentBridge::State::GatherPauseMenuWidget(Menu, /*bOpen*/ true, FMordecaiAgentBridgeViewportTransform());
	TestTrue("valid", PauseMenu->GetBoolField(TEXT("valid")));
	TestTrue("open", PauseMenu->GetBoolField(TEXT("open")));
	TestEqualSensitive("active_tab is lowercase", StringAt(PauseMenu, TEXT("active_tab")), FString(TEXT("inventory")));
	const TArray<TSharedPtr<FJsonValue>> Tabs = ArrayAt(PauseMenu, TEXT("tabs"));
	if (TestEqual("two tabs", Tabs.Num(), 2))
	{
		TestEqualSensitive("tabs[0].id", StringAt(Tabs[0]->AsObject(), TEXT("id")), FString(TEXT("character")));
		TestEqualSensitive("tabs[0].name keeps its display case", StringAt(Tabs[0]->AsObject(), TEXT("name")), FString(TEXT("Character")));
		TestEqualSensitive("tabs[1].id", StringAt(Tabs[1]->AsObject(), TEXT("id")), FString(TEXT("inventory")));
	}

	const TSharedRef<FJsonObject> Closed = MordecaiAgentBridge::State::GatherPauseMenuWidget(nullptr, /*bOpen*/ false, FMordecaiAgentBridgeViewportTransform());
	TestFalse("closed", Closed->GetBoolField(TEXT("open")));
	TestTrue("no active tab while closed", IsNullField(Closed, TEXT("active_tab")));
	TestTrue("no inventory tab while closed", IsNullField(Closed, TEXT("inventory_tab")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_TabButtonIdsAreCanonical,
	"Mordecai.Playtest.AgentBridge.State.TabButtonIdsAreCanonical",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_TabButtonIdsAreCanonical::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	UMordecaiTabButton* TabButton = NewObject<UMordecaiTabButton>(GetTransientPackage());
	TabButton->InitButton(FName(TEXT("Inventory")));
	TestEqualSensitive("tab button id lowercase", StringAt(MordecaiAgentBridge::State::MakeButtonEntry(TabButton, FMordecaiAgentBridgeViewportTransform()), TEXT("id")), FString(TEXT("inventory")));

	// Identify buttons carry the instance GUID; whatever case the FName prints in, the id is the instance_id form
	const FGuid Guid = FGuid::NewGuid();
	UMordecaiTabButton* Identify = NewObject<UMordecaiTabButton>(GetTransientPackage());
	Identify->InitButton(FName(*Guid.ToString().ToLower()));
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeButtonEntry(Identify, FMordecaiAgentBridgeViewportTransform());
	TestEqualSensitive("identify button id == instance_id", StringAt(Entry, TEXT("id")), Guid.ToString());
	TestTrue("no label child -> null label", IsNullField(Entry, TEXT("label")));
	TestTrue("never painted -> null center", IsNullField(Entry, TEXT("center")));
	TestTrue("enabled", Entry->GetBoolField(TEXT("enabled")));
	return true;
}

// ===========================================================================
// Player attributes come from the PlayerState ASC's UMordecaiAttributeSet (§4 notes)
// ===========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_PlayerAttributesFromPlayerStateASC,
	"Mordecai.Playtest.AgentBridge.State.PlayerAttributesFromPlayerStateASC",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_PlayerAttributesFromPlayerStateASC::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with a game state and a local player controller", Env.Setup(/*bWithGameState*/ true)))
	{
		Env.Teardown();
		return true;
	}

	AMordecaiPlayerState* PlayerState = Env.World->SpawnActor<AMordecaiPlayerState>(AMordecaiPlayerState::StaticClass());
	APawn* Pawn = Env.World->SpawnActor<APawn>(APawn::StaticClass(), FVector(10.0, 20.0, 92.0), FRotator::ZeroRotator);
	if (!TestNotNull("player state spawned", PlayerState) || !TestNotNull("pawn spawned", Pawn))
	{
		Env.Teardown();
		return true;
	}
	Env.PC->PlayerState = PlayerState;

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerState);
	const UMordecaiAttributeSet* MordecaiSet = ASC ? ASC->GetSet<UMordecaiAttributeSet>() : nullptr;
	const ULyraHealthSet* LyraSet = ASC ? ASC->GetSet<ULyraHealthSet>() : nullptr;
	if (!TestNotNull("PlayerState ASC", ASC) || !TestNotNull("the ASC registered UMordecaiAttributeSet", MordecaiSet) || !TestNotNull("and Lyra's health set", LyraSet))
	{
		Env.Teardown();
		return true;
	}

	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetMaxHealthAttribute(), 150.f);
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), 37.f);
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetSpellPointsAttribute(), 4.f);
	TestNotEqual("the Lyra health set reads something else", LyraSet->GetHealth(), 37.f);

	FMordecaiAgentBridgeStateContext Context;
	Context.World = Env.World;
	Context.PlayerController = Env.PC;
	Context.Pawn = Pawn;

	TSharedPtr<FJsonObject> Player = MordecaiAgentBridge::State::GatherSection(Context, TEXT("player"), 1500.0, false)->AsObject();
	TestTrue("player section valid", Player.IsValid() && Player->GetBoolField(TEXT("valid")));
	TSharedPtr<FJsonObject> Attributes = ObjectAt(Player, TEXT("attributes"));
	TestEqual("health from the Mordecai set", Number(Attributes, TEXT("health")), 37.0);
	TestEqual("max_health from the Mordecai set", Number(Attributes, TEXT("max_health")), 150.0);
	TestEqual("spell_points", Number(Attributes, TEXT("spell_points")), 4.0);

	// The section follows the set
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), 12.f);
	Player = MordecaiAgentBridge::State::GatherSection(Context, TEXT("player"), 1500.0, false)->AsObject();
	TestEqual("health follows the set", Number(ObjectAt(Player, TEXT("attributes")), TEXT("health")), 12.0);

	// No PlayerState: attributes are invalid, never read from elsewhere
	Env.PC->PlayerState = nullptr;
	Player = MordecaiAgentBridge::State::GatherSection(Context, TEXT("player"), 1500.0, false)->AsObject();
	const TSharedPtr<FJsonObject> NoAttributes = ObjectAt(Player, TEXT("attributes"));
	TestTrue("no PlayerState -> attributes invalid", NoAttributes.IsValid() && !NoAttributes->GetBoolField(TEXT("valid")));

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_EnemyHealthFromItsOwnASC,
	"Mordecai.Playtest.AgentBridge.State.EnemyHealthFromItsOwnASC",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_EnemyHealthFromItsOwnASC::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	// Spawned (so InitializeComponent lets the ASC register its attribute set), without an AI controller
	const FTransform SpawnTransform(FVector(300.0, 0.0, 100.0));
	AMordecaiEnemyCharacter* Enemy = Env.World->SpawnActorDeferred<AMordecaiEnemyCharacter>(AMordecaiEnemyCharacter::StaticClass(), SpawnTransform);
	if (!TestNotNull("enemy spawned", Enemy))
	{
		Env.Teardown();
		return true;
	}
	Enemy->AutoPossessAI = EAutoPossessAI::Disabled;
	Enemy->FinishSpawning(SpawnTransform);

	UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent();
	const UMordecaiAttributeSet* Set = ASC ? ASC->GetSet<UMordecaiAttributeSet>() : nullptr;
	if (!TestNotNull("the enemy's own ASC registered UMordecaiAttributeSet", Set))
	{
		Env.Teardown();
		return true;
	}
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetMaxHealthAttribute(), 200.f);
	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), 150.f);

	float Current = 0.f;
	float Max = 0.f;
	TestTrue("health found", MordecaiAgentBridge::State::GetActorHealth(Enemy, Current, Max));
	TestEqual("current from the ASC set", Current, 150.f);
	TestEqual("max from the ASC set", Max, 200.f);

	const FVector Origin(0.0, 0.0, 100.0);
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeActorEntry(Enemy, &Origin);
	TestEqualSensitive("kind", StringAt(Entry, TEXT("kind")), FString(TEXT("enemy")));
	TestEqual("health.current", Number(ObjectAt(Entry, TEXT("health")), TEXT("current")), 150.0);
	TestEqual("health.max", Number(ObjectAt(Entry, TEXT("health")), TEXT("max")), 200.0);
	TestEqual("distance", Number(Entry, TEXT("distance")), 300.0);

	ASC->SetNumericAttributeBase(UMordecaiAttributeSet::GetHealthAttribute(), 25.f);
	TestEqual("health follows the ASC", Number(ObjectAt(MordecaiAgentBridge::State::MakeActorEntry(Enemy, &Origin), TEXT("health")), TEXT("current")), 25.0);

	Env.Teardown();
	return true;
}

// ===========================================================================
// actors[].text_labels[].facing / upright are measured against the local player's camera (issues #30, #38)
// ===========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_ActorsMeasureLabelsAgainstTheLocalCamera,
	"Mordecai.Playtest.AgentBridge.State.ActorsMeasureLabelsAgainstTheLocalCamera",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_ActorsMeasureLabelsAgainstTheLocalCamera::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world", Env.Setup(/*bWithGameState*/ false)) || !TestNotNull("camera manager", Env.PC->PlayerCameraManager.Get()))
	{
		Env.Teardown();
		return true;
	}

	AMordecaiItemPickup* Pickup = Env.World->SpawnActor<AMordecaiItemPickup>(
		AMordecaiItemPickup::StaticClass(), FVector(400.0, 0.0, 30.0), FRotator::ZeroRotator, FActorSpawnParameters());
	if (!TestNotNull("pickup spawned", Pickup))
	{
		Env.Teardown();
		return true;
	}
	Pickup->ItemDefinition = MakeDef(TEXT("TestItem_CameraCheck"), TEXT("Health Potion"), EMordecaiItemType::Consumable);
	Pickup->DispatchBeginPlay();

	// Also attach a controlled world-space UTextRenderComponent to prove GatherSection('actors')
	// measures real dot-product facing/upright against the local PlayerCameraManager's cached view.
	UTextRenderComponent* WorldText = NewObject<UTextRenderComponent>(Pickup, TEXT("WorldCheckText"));
	WorldText->RegisterComponent();
	WorldText->SetText(FText::FromString(TEXT("World Check")));
	WorldText->SetWorldRotation(FRotator(45.0, 90.0, 0.0));

	FMordecaiAgentBridgeStateContext Context;
	Context.World = Env.World;
	Context.PlayerController = Env.PC;

	auto FindLabelByComponent = [&Context](const TCHAR* ComponentName) -> TSharedPtr<FJsonObject>
	{
		const TSharedPtr<FJsonValue> Actors = MordecaiAgentBridge::State::GatherSection(Context, TEXT("actors"), 1500.0, false);
		const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
		if (Actors.IsValid() && Actors->TryGetArray(Array))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Array)
			{
				const TSharedPtr<FJsonObject> Entry = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
				if (Entry.IsValid() && StringAt(Entry, TEXT("kind")) == TEXT("pickup"))
				{
					for (const TSharedPtr<FJsonValue>& LblVal : ArrayAt(Entry, TEXT("text_labels")))
					{
						const TSharedPtr<FJsonObject> Lbl = LblVal.IsValid() ? LblVal->AsObject() : nullptr;
						if (Lbl.IsValid() && StringAt(Lbl, TEXT("component")) == ComponentName)
						{
							return Lbl;
						}
					}
				}
			}
		}
		return nullptr;
	};

	// The camera has never updated: no view, so world-space TextRender facing/upright are null (never a default camera)
	TSharedPtr<FJsonObject> NameTagLabel = FindLabelByComponent(TEXT("NameTag"));
	TestTrue("NameTag reported", NameTagLabel.IsValid());
	TestEqualSensitive("NameTag declares space=screen", StringAt(NameTagLabel, TEXT("space")), FString(TEXT("screen")));

	TSharedPtr<FJsonObject> Label = FindLabelByComponent(TEXT("WorldCheckText"));
	TestTrue("WorldCheckText label reported", Label.IsValid());
	TestTrue("facing null before the camera's first update", IsNullField(Label, TEXT("facing")));
	TestTrue("upright null before the camera's first update", IsNullField(Label, TEXT("upright")));

	// The camera's view as last computed (what APlayerCameraManager::UpdateCamera caches each frame)
	Env.World->TimeSeconds = 1.0;
	FMinimalViewInfo View;
	View.Rotation = FRotator(-50.0, 0.0, 0.0);
	Env.PC->PlayerCameraManager->FillCameraCache(View);
	Label = FindLabelByComponent(TEXT("WorldCheckText"));
	TestEqual("facing against the local camera", Number(Label, TEXT("facing")), 0.542, 0.001);
	TestEqual("upright against the local camera", Number(Label, TEXT("upright")), 0.0, 0.001);

	// Another camera, the same label: the bridge follows the real local camera, not a fixed default.
	Env.World->TimeSeconds = 2.0;
	View.Rotation = FRotator(-45.0, -90.0, 0.0);
	Env.PC->PlayerCameraManager->FillCameraCache(View);
	Label = FindLabelByComponent(TEXT("WorldCheckText"));
	TestEqual("facing against the moved camera", Number(Label, TEXT("facing")), 1.0, 0.001);
	TestEqual("upright against the moved camera", Number(Label, TEXT("upright")), 1.0, 0.001);

	Env.Teardown();
	return true;
}

// ===========================================================================
// pickups.prompt is read from the prompt widget's rendered text blocks (§4 notes)
// ===========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_PromptReadsRenderedTextBlocks,
	"Mordecai.Playtest.AgentBridge.State.PromptReadsRenderedTextBlocks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_PromptReadsRenderedTextBlocks::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with a local player", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	UMordecaiPickupPromptWidget* Prompt = Env.MakeUserWidget<UMordecaiPickupPromptWidget>();
	if (!TestNotNull("prompt widget", Prompt) || !TestNotNull("its tree was built", Prompt->WidgetTree ? Prompt->WidgetTree->FindWidget<UTextBlock>(TEXT("PromptText")) : nullptr))
	{
		Env.Teardown();
		return true;
	}

	AActor* Owner = Env.World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	UMordecaiPickupInteractionComponent* Interaction = NewObject<UMordecaiPickupInteractionComponent>(Owner);
	Interaction->RegisterComponent();
	AMordecaiItemPickup* Pickup = Env.World->SpawnActor<AMordecaiItemPickup>(AMordecaiItemPickup::StaticClass(), FVector(100.0, 0.0, 0.0), FRotator::ZeroRotator);
	Pickup->ItemDefinition = MakeDef(TEXT("TestItem_IronOre"), TEXT("Iron Ore"), EMordecaiItemType::Material);
	Prompt->BindToInteraction(Interaction);

	TSharedRef<FJsonObject> Section = MordecaiAgentBridge::State::GatherPromptWidget(Prompt);
	TestTrue("valid", Section->GetBoolField(TEXT("valid")));
	TestEqualSensitive("nothing focused -> empty prompt text", StringAt(Section, TEXT("text")), FString());
	TestEqualSensitive("hint text from its text block", StringAt(Section, TEXT("hint_text")), FString(TEXT("Inventory")));
	const TSharedPtr<FJsonObject>* HintKeycapObj = nullptr;
	TestTrue("hint_keycap object exposed", Section->TryGetObjectField(TEXT("hint_keycap"), HintKeycapObj) && HintKeycapObj && HintKeycapObj->IsValid());
	if (HintKeycapObj && HintKeycapObj->IsValid())
	{
		TestEqualSensitive("hint_keycap key on KBM", StringAt((*HintKeycapObj).ToSharedRef(), TEXT("key")), FString(TEXT("I")));
		TestEqualSensitive("hint_keycap label on KBM", StringAt((*HintKeycapObj).ToSharedRef(), TEXT("label")), FString(TEXT("I")));
	}

	Interaction->RegisterPickup(Pickup);
	Section = MordecaiAgentBridge::State::GatherPromptWidget(Prompt);
	TestEqualSensitive("focused -> rendered prompt", StringAt(Section, TEXT("text")), FString(TEXT("Pick up Iron Ore")));
	const TSharedPtr<FJsonObject>* InteractKeycapObj = nullptr;
	TestTrue("interact_keycap object exposed", Section->TryGetObjectField(TEXT("interact_keycap"), InteractKeycapObj) && InteractKeycapObj && InteractKeycapObj->IsValid());
	if (InteractKeycapObj && InteractKeycapObj->IsValid())
	{
		TestEqualSensitive("interact_keycap key on KBM", StringAt((*InteractKeycapObj).ToSharedRef(), TEXT("key")), FString(TEXT("F")));
		TestEqualSensitive("interact_keycap label on KBM", StringAt((*InteractKeycapObj).ToSharedRef(), TEXT("label")), FString(TEXT("F")));
	}
	// Headless there is no SWindow, so nothing is on screen; the real visibility is proven at Tier 4
	TestFalse("not on screen without a window", Section->GetBoolField(TEXT("visible")));
	TestFalse("hint not on screen without a window", Section->GetBoolField(TEXT("hint_visible")));

	// The text comes from the PromptText block, not from the widget's model
	Prompt->WidgetTree->FindWidget<UTextBlock>(TEXT("PromptText"))->SetText(FText::FromString(TEXT("drawn text")));
	TestEqual("the model still says the prompt", Prompt->GetPromptText().ToString(), FString(TEXT("Pick up Iron Ore")));
	TestEqualSensitive("state reports what the text block draws", StringAt(MordecaiAgentBridge::State::GatherPromptWidget(Prompt), TEXT("text")), FString(TEXT("drawn text")));

	TestFalse("no widget -> invalid", MordecaiAgentBridge::State::GatherPromptWidget(nullptr)->GetBoolField(TEXT("valid")));
	UMordecaiPickupPromptWidget* Bare = NewObject<UMordecaiPickupPromptWidget>(GetTransientPackage());
	TestFalse("no tree -> invalid", MordecaiAgentBridge::State::GatherPromptWidget(Bare)->GetBoolField(TEXT("valid")));

	Prompt->Unbind();
	Env.Teardown();
	return true;
}

// ===========================================================================
// pause_menu.inventory_tab rows come from the rendered ItemListBox (§4 notes)
// ===========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_InventoryTabRowsFromBoundWidget,
	"Mordecai.Playtest.AgentBridge.State.InventoryTabRowsFromBoundWidget",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_InventoryTabRowsFromBoundWidget::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with a local player", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	UMordecaiInventoryComponent* Inventory = NewObject<UMordecaiInventoryComponent>();
	UMordecaiResourceLedger* Ledger = NewObject<UMordecaiResourceLedger>();
	Inventory->SetResourceLedger(Ledger);
	UMordecaiItemDefinition* Sword = MakeDef(TEXT("TestItem_RustySword"), TEXT("Rusty Sword"), EMordecaiItemType::Weapon);
	UMordecaiItemDefinition* Amulet = MakeDef(TEXT("TestItem_MysteriousAmulet"), TEXT("Mysterious Amulet"), EMordecaiItemType::MagicalItem, EMordecaiItemRarity::Purple);
	Amulet->Subtype = TEXT("Amulet");
	Amulet->UsesIdentification = true;
	Amulet->DefaultIdentificationState = EMordecaiIdentificationState::Unidentified;
	UMordecaiItemDefinition* Potion = MakeDef(TEXT("TestItem_HealthPotion"), TEXT("Health Potion"), EMordecaiItemType::Consumable);
	UMordecaiItemDefinition* Ore = MakeDef(TEXT("TestItem_IronOre"), TEXT("Iron Ore"), EMordecaiItemType::Material);
	Ore->AutoStoreOnPickup = true;
	Ore->Stackable = true;
	Ore->MaxStackSize = 99;
	Inventory->PickupItem(Sword, 1);
	Inventory->PickupItem(Amulet, 1);
	Inventory->PickupItem(Potion, 1);
	Inventory->PickupItem(Ore, 3);

	UMordecaiInventoryWidget* Widget = Env.MakeUserWidget<UMordecaiInventoryWidget>();
	if (!TestNotNull("inventory widget", Widget) || !TestTrue("its tree was built", Widget->WidgetTree && Widget->WidgetTree->RootWidget))
	{
		Env.Teardown();
		return true;
	}
	Widget->BindToInventory(Inventory, Ledger);

	const TSharedPtr<FJsonObject> Items = MordecaiAgentBridge::State::GatherInventory(Inventory, Ledger);
	const TArray<TSharedPtr<FJsonValue>> ItemList = ArrayAt(Items, TEXT("items"));
	TSharedPtr<FJsonObject> Tab = MordecaiAgentBridge::State::GatherInventoryTab(Widget, FMordecaiAgentBridgeViewportTransform())->AsObject();
	if (!TestTrue("inventory_tab object", Tab.IsValid()))
	{
		Env.Teardown();
		return true;
	}
	TestFalse("not on screen without a window", Tab->GetBoolField(TEXT("visible")));
	const TArray<TSharedPtr<FJsonValue>> Rows = ArrayAt(Tab, TEXT("rows"));
	if (TestEqual("three rendered rows", Rows.Num(), 3) && TestEqual("three items", ItemList.Num(), 3))
	{
		const TSharedPtr<FJsonObject> Row0 = Rows[0]->AsObject();
		const TSharedPtr<FJsonObject> Row1 = Rows[1]->AsObject();
		const TSharedPtr<FJsonObject> Row2 = Rows[2]->AsObject();
		TestEqualSensitive("row 0 text as drawn", StringAt(Row0, TEXT("text")), FString(TEXT("Rusty Sword")));
		TestEqualSensitive("row 1 text as drawn (badge + unidentified name)", StringAt(Row1, TEXT("text")), FString(TEXT("? Unidentified Purple Amulet")));
		TestEqualSensitive("row 2 text", StringAt(Row2, TEXT("text")), FString(TEXT("Health Potion")));
		TestFalse("row 0 identified", Row0->GetBoolField(TEXT("unidentified")));
		TestTrue("row 1 unidentified", Row1->GetBoolField(TEXT("unidentified")));
		TestTrue("identified rows have no button", IsNullField(Row0, TEXT("identify_button")));
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("row %d instance_id == inventory.items[%d].instance_id"), Index, Index),
				StringAt(Rows[Index]->AsObject(), TEXT("instance_id")), StringAt(ItemList[Index]->AsObject(), TEXT("instance_id")));
		}
		const TSharedPtr<FJsonObject> Button = ObjectAt(Row1, TEXT("identify_button"));
		TestEqualSensitive("Identify label", StringAt(Button, TEXT("label")), FString(TEXT("Identify")));
		TestTrue("Identify enabled", Button.IsValid() && Button->GetBoolField(TEXT("enabled")));
		TestTrue("center null before the first paint", IsNullField(Button, TEXT("center")));
	}
	const TArray<TSharedPtr<FJsonValue>> LedgerRows = ArrayAt(Tab, TEXT("ledger_rows"));
	TestTrue("ledger row as drawn", LedgerRows.Num() == 1 && LedgerRows[0]->AsString() == TEXT("Iron Ore  x3"));

	// Identifying rebuilds the rows: the amulet row reads its real name and loses its button
	if (ItemList.Num() == 3)
	{
		const FString AmuletId = StringAt(ItemList[1]->AsObject(), TEXT("instance_id"));
		FGuid AmuletGuid;
		FGuid::Parse(AmuletId, AmuletGuid);
		Inventory->SetInstanceIdentificationState(AmuletGuid, EMordecaiIdentificationState::Identified);
		Tab = MordecaiAgentBridge::State::GatherInventoryTab(Widget, FMordecaiAgentBridgeViewportTransform())->AsObject();
		const TArray<TSharedPtr<FJsonValue>> After = ArrayAt(Tab, TEXT("rows"));
		if (TestEqual("still three rows", After.Num(), 3))
		{
			TestEqualSensitive("identified name drawn", StringAt(After[1]->AsObject(), TEXT("text")), FString(TEXT("Mysterious Amulet")));
			TestFalse("identified", After[1]->AsObject()->GetBoolField(TEXT("unidentified")));
			TestTrue("no Identify button", IsNullField(After[1]->AsObject(), TEXT("identify_button")));
			TestEqualSensitive("instance_id unchanged", StringAt(After[1]->AsObject(), TEXT("instance_id")), AmuletId);
		}
	}

	TestTrue("no widget -> null", MordecaiAgentBridge::State::GatherInventoryTab(nullptr, FMordecaiAgentBridgeViewportTransform())->IsNull());
	Widget->Unbind();
	Env.Teardown();
	return true;
}

// ===========================================================================
// Screen coordinates: painted geometry -> viewport pixels at DPI scale 1.5 (§4 units)
// ===========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_GeometryToViewportPixelsAtDpi150,
	"Mordecai.Playtest.AgentBridge.State.GeometryToViewportPixelsAtDpi150",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_GeometryToViewportPixelsAtDpi150::RunTest(const FString& Parameters)
{
	// The playtest window: a 1280x720 viewport drawn into a 1920x1080 client area at desktop (320,224)
	FMordecaiAgentBridgeViewportTransform Transform;
	Transform.bValid = true;
	Transform.AbsolutePosition = FVector2D(320.0, 224.0);
	Transform.AbsoluteSize = FVector2D(1920.0, 1080.0);
	Transform.ViewportSize = FIntPoint(1280, 720);

	// A 120x40 (local units) button laid out at scale 1.5 so its centre is viewport pixel (812, 402)
	const FVector2D LocalSize(120.0, 40.0);
	const FVector2D AbsoluteTopLeft = Transform.ToAbsolute(FVector2D(812.0 - 60.0, 402.0 - 20.0));
	const FGeometry Geometry = FGeometry::MakeRoot(LocalSize, FSlateLayoutTransform(1.5f, AbsoluteTopLeft));
	TestTrue("absolute size is scaled", FVector2D(Geometry.GetAbsoluteSize()).Equals(FVector2D(180.0, 60.0), 1e-3));

	const TSharedRef<FJsonValue> Center = MordecaiAgentBridge::State::GeometryCenter(Geometry, Transform);
	const TArray<TSharedPtr<FJsonValue>>* CenterArray = nullptr;
	if (TestTrue("center is [x,y]", Center->TryGetArray(CenterArray) && CenterArray->Num() == 2))
	{
		TestEqual("center x in viewport pixels", (*CenterArray)[0]->AsNumber(), 812.0, 0.05);
		TestEqual("center y in viewport pixels", (*CenterArray)[1]->AsNumber(), 402.0, 0.05);
	}
	const TSharedRef<FJsonValue> Rect = MordecaiAgentBridge::State::GeometryRect(Geometry, Transform);
	const TArray<TSharedPtr<FJsonValue>>* RectArray = nullptr;
	if (TestTrue("rect is [x,y,w,h]", Rect->TryGetArray(RectArray) && RectArray->Num() == 4))
	{
		TestEqual("rect x", (*RectArray)[0]->AsNumber(), 752.0, 0.05);
		TestEqual("rect y", (*RectArray)[1]->AsNumber(), 382.0, 0.05);
		TestEqual("rect w in viewport pixels (local size)", (*RectArray)[2]->AsNumber(), 120.0, 0.05);
		TestEqual("rect h", (*RectArray)[3]->AsNumber(), 40.0, 0.05);
	}

	// Round trip with the click path: the reported centre maps back to the absolute centre
	const FVector2D AbsoluteCenter = FVector2D(Geometry.GetAbsolutePosition()) + FVector2D(Geometry.GetAbsoluteSize()) * 0.5;
	TestTrue("click at the reported centre lands on the absolute centre",
		Transform.ToAbsolute(FVector2D(812.0, 402.0)).Equals(AbsoluteCenter, 1e-3));

	TestTrue("unpainted (zero size) -> null", MordecaiAgentBridge::State::GeometryCenter(FGeometry(), Transform)->IsNull());
	TestTrue("no viewport transform -> null", MordecaiAgentBridge::State::GeometryCenter(Geometry, FMordecaiAgentBridgeViewportTransform())->IsNull());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_HeldInputsReportHolders,
	"Mordecai.Playtest.AgentBridge.State.HeldInputsReportHolders",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_HeldInputsReportHolders::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FMordecaiAgentBridgeHeldInput Held;
	Held.Key = TEXT("W");
	Held.Kind = TEXT("key");
	Held.Value = 1.0;
	Held.Holders = 2;
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeHeldInputEntry(Held);
	TestEqualSensitive("key", StringAt(Entry, TEXT("key")), FString(TEXT("W")));
	TestEqualSensitive("kind", StringAt(Entry, TEXT("kind")), FString(TEXT("key")));
	TestEqual("value", Number(Entry, TEXT("value")), 1.0);
	TestEqual("holders", Number(Entry, TEXT("holders")), 2.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_PlayerDamagePopsReflectComponent,
	"Mordecai.Playtest.AgentBridge.State.PlayerDamagePopsReflectComponent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_PlayerDamagePopsReflectComponent::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with a game state and a local player controller", Env.Setup(/*bWithGameState*/ true)))
	{
		Env.Teardown();
		return true;
	}

	AMordecaiPlayerState* PlayerState = Env.World->SpawnActor<AMordecaiPlayerState>();
	APawn* Pawn = Env.World->SpawnActor<APawn>();
	if (!TestNotNull("player state spawned", PlayerState) || !TestNotNull("pawn spawned", Pawn))
	{
		Env.Teardown();
		return true;
	}
	Env.PC->PlayerState = PlayerState;

	UMordecaiDamagePopComponent* Pops = NewObject<UMordecaiDamagePopComponent>(Env.PC);
	Pops->RegisterComponent();
	Pops->RequestDamagePop(15, MordecaiGameplayTags::Damage_Physical, FVector(100.f, 200.f, 50.f), false);
	Pops->RequestHealingPop(8, FVector(100.f, 200.f, 50.f));

	FMordecaiAgentBridgeStateContext Context;
	Context.World = Env.World;
	Context.PlayerController = Env.PC;
	Context.Pawn = Pawn;

	TSharedPtr<FJsonObject> Player = MordecaiAgentBridge::State::GatherSection(Context, TEXT("player"), 1500.0, false)->AsObject();
	const TArray<TSharedPtr<FJsonValue>>* PopArray = nullptr;
	if (TestTrue("player.damage_pops array is present with 2 entries",
		Player.IsValid() && Player->TryGetArrayField(TEXT("damage_pops"), PopArray) && PopArray->Num() == 2))
	{
		const TSharedPtr<FJsonObject> First = (*PopArray)[0]->AsObject();
		const TSharedPtr<FJsonObject> Second = (*PopArray)[1]->AsObject();
		TestEqual("first pop amount", Number(First, TEXT("amount")), 15.0);
		TestFalse("first pop is not healing", First->GetBoolField(TEXT("is_healing")));
		TestFalse("first pop is not critical", First->GetBoolField(TEXT("is_critical")));
		TestEqualSensitive("first pop damage_type", StringAt(First, TEXT("damage_type")),
			MordecaiGameplayTags::Damage_Physical.GetTag().ToString());

		TestEqual("second pop amount", Number(Second, TEXT("amount")), 8.0);
		TestTrue("second pop is healing", Second->GetBoolField(TEXT("is_healing")));
		TestFalse("second pop is not critical", Second->GetBoolField(TEXT("is_critical")));
	}

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_FrontEndReadiness,
	"Mordecai.Playtest.AgentBridge.State.FrontEndReadiness",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_FrontEndReadiness::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	// Readiness must rely on bIsFrontEnd (ULyraFrontendStateComponent), not an experience-name substring.
	{
		FMordecaiAgentBridgeReadiness Ready;
		Ready.bExperienceLoaded = true;
		Ready.bLoadingScreen = false;
		Ready.bHasPawn = false;
		Ready.bIsFrontEnd = false;
		Ready.Experience = TEXT("B_LyraFrontEnd_Experience");
		TestFalse("experience name substring alone does not make readiness true without pawn or frontend component",
			Ready.IsReady());
	}
	{
		FMordecaiAgentBridgeReadiness Ready;
		Ready.bExperienceLoaded = true;
		Ready.bLoadingScreen = false;
		Ready.bHasPawn = false;
		Ready.bIsFrontEnd = true;
		Ready.Experience = TEXT("B_CustomMenu_Experience");
		TestTrue("front-end readiness is true without pawn when experience is loaded and loading screen is gone",
			Ready.IsReady());
	}
	{
		FMordecaiAgentBridgeReadiness Ready;
		Ready.bExperienceLoaded = true;
		Ready.bLoadingScreen = true;
		Ready.bHasPawn = false;
		Ready.bIsFrontEnd = true;
		TestFalse("loading screen blocks front-end readiness", Ready.IsReady());
	}
	{
		FMordecaiAgentBridgeReadiness Ready;
		Ready.bExperienceLoaded = false;
		Ready.bLoadingScreen = false;
		Ready.bHasPawn = false;
		Ready.bIsFrontEnd = true;
		TestFalse("unloaded experience blocks front-end readiness", Ready.IsReady());
	}
	{
		FMordecaiAgentBridgeReadiness Ready;
		Ready.bExperienceLoaded = true;
		Ready.bLoadingScreen = false;
		Ready.bHasPawn = true;
		Ready.bIsFrontEnd = false;
		TestTrue("gameplay readiness with pawn still succeeds", Ready.IsReady());
	}

	// Verify GetReadiness detects ULyraFrontendStateComponent on GameState.
	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with game state", Env.Setup(/*bWithGameState*/ true)))
	{
		Env.Teardown();
		return true;
	}

	FMordecaiAgentBridgeStateContext Context;
	Context.World = Env.World;
	Context.PlayerController = Env.PC;
	TestFalse("plain GameState has bIsFrontEnd=false",
		MordecaiAgentBridge::State::GetReadiness(Context).bIsFrontEnd);

	AGameStateBase* GameState = Env.World->GetGameState();
	UClass* FrontendCompClass = LoadClass<ULyraFrontendStateComponent>(
		nullptr, TEXT("/Game/UI/B_LyraFrontendStateComponent.B_LyraFrontendStateComponent_C"));
	if (TestNotNull("GameState present", GameState) && TestNotNull("B_LyraFrontendStateComponent class loaded", FrontendCompClass))
	{
		ULyraFrontendStateComponent* FrontendComp = NewObject<ULyraFrontendStateComponent>(GameState, FrontendCompClass);
		GameState->AddOwnedComponent(FrontendComp);
		TestTrue("GameState with ULyraFrontendStateComponent sets bIsFrontEnd=true",
			MordecaiAgentBridge::State::GetReadiness(Context).bIsFrontEnd);
	}

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_KeycapWidgetOwnerName,
	"Mordecai.Playtest.AgentBridge.State.KeycapWidgetOwnerName",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_KeycapWidgetOwnerName::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with local player", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	UMordecaiCombatHUDWidget* HUD = Env.MakeUserWidget<UMordecaiCombatHUDWidget>();
	if (TestNotNull("HUD created", HUD) && TestNotNull("HUD WidgetTree", HUD->WidgetTree.Get()))
	{
		UMordecaiSpellCooldownWidget* SlotC = HUD->WidgetTree->FindWidget<UMordecaiSpellCooldownWidget>(TEXT("SpellCooldownC"));
		UMordecaiKeycapWidget* CapC = SlotC ? SlotC->GetSlotKeycap() : nullptr;
		if (TestNotNull("SpellCooldownC found", SlotC) && TestNotNull("SpellCooldownC owns SlotKeycap", CapC))
		{
			TestEqualSensitive("slot keycap keeps its own widget name",
				CapC->GetName(), FString(TEXT("SlotKeycap")));
			TestEqualSensitive("embedded keycap reports owning SpellCooldownC widget",
				MordecaiAgentBridge::State::GetWidgetOwnerName(CapC), FString(TEXT("SpellCooldownC")));
			TestEqualSensitive("top-level HUD has no owning widget",
				MordecaiAgentBridge::State::GetWidgetOwnerName(HUD), FString());
		}
	}

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_EnemyIndicatorReportsBoundActor,
	"Mordecai.Playtest.AgentBridge.State.EnemyIndicatorReportsBoundActor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_EnemyIndicatorReportsBoundActor::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with local player", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	AMordecaiEnemyCharacter* Enemy = Env.World->SpawnActor<AMordecaiEnemyCharacter>(FVector(400.f, 0.f, 100.f), FRotator::ZeroRotator);
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeUserWidget<UMordecaiEnemyIndicatorWidget>();
	UIndicatorDescriptor* Descriptor = NewObject<UIndicatorDescriptor>(Env.World);
	if (TestNotNull("enemy spawned", Enemy) && TestNotNull("tag created", Tag) && TestNotNull("descriptor created", Descriptor))
	{
		Descriptor->SetDataObject(Enemy);
		Tag->BindIndicator_Implementation(Descriptor);

		const FMordecaiAgentBridgeViewportTransform EmptyTransform;
		const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeWidgetEntry(Tag, EmptyTransform);
		TestTrue("EnemyIndicator widget entry carries bound actor field",
			Entry->HasTypedField<EJson::String>(TEXT("actor")));
		FString ReportedActor;
		if (Entry->TryGetStringField(TEXT("actor"), ReportedActor))
		{
			TestEqualSensitive("EnemyIndicator actor field matches bound enemy GetName()",
				ReportedActor, Enemy->GetName());
		}
	}

	Env.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_Playtest_AgentBridge_State_DamagePopWidgetReportsSequenceId,
	"Mordecai.Playtest.AgentBridge.State.DamagePopWidgetReportsSequenceId",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_Playtest_AgentBridge_State_DamagePopWidgetReportsSequenceId::RunTest(const FString& Parameters)
{
	using namespace MordecaiAgentBridgeStateTestHelpers;

	FBridgeGameTestEnv Env;
	if (!TestTrue("test world with local player", Env.Setup(/*bWithGameState*/ false)))
	{
		Env.Teardown();
		return true;
	}

	UMordecaiDamagePopWidget* Pop = Env.MakeUserWidget<UMordecaiDamagePopWidget>();
	if (TestNotNull("damage pop widget created", Pop))
	{
		const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
		FMordecaiDamagePopEntry First;
		First.DamageAmount = 20;
		First.DamageTypeTag = MordecaiGameplayTags::Damage_Physical_Slash;
		First.SequenceId = 42;
		Pop->ApplyPopEntry(First, EMordecaiUITheme::Diorama, Diorama);

		const FMordecaiAgentBridgeViewportTransform EmptyTransform;
		const TSharedRef<FJsonObject> FirstEntry = MordecaiAgentBridge::State::MakeWidgetEntry(Pop, EmptyTransform);
		TestTrue("DamagePop widget entry carries additive sequence_id",
			FirstEntry->HasTypedField<EJson::Number>(TEXT("sequence_id")));
		int32 ReportedSeq = 0;
		if (FirstEntry->TryGetNumberField(TEXT("sequence_id"), ReportedSeq))
		{
			TestEqual("sequence_id matches first entry SequenceId", ReportedSeq, 42);
		}

		// Reusing the same pooled slot for a newer pop updates sequence_id
		FMordecaiDamagePopEntry Second = First;
		Second.SequenceId = 99;
		Pop->ApplyPopEntry(Second, EMordecaiUITheme::Diorama, Diorama);
		const TSharedRef<FJsonObject> SecondEntry = MordecaiAgentBridge::State::MakeWidgetEntry(Pop, EmptyTransform);
		int32 SecondSeq = 0;
		if (TestTrue("reused DamagePop entry still carries sequence_id",
			SecondEntry->TryGetNumberField(TEXT("sequence_id"), SecondSeq)))
		{
			TestEqual("sequence_id updates on slot reuse", SecondSeq, 99);
		}
	}

	Env.Teardown();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
