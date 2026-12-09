// Project Mordecai — Tin Tally World Labels Tests (US-110)
// NullRHI-compatible headless tests covering AC-110.1 through AC-110.7:
//   1. Mordecai.UI.EnemyTag.ReviveRefreshesValues
//   2. Mordecai.UI.DamageNumber.PoolCapAndFormatting
//   3. Mordecai.UI.PickupLabel.FocusAndFacing
//   4. Mordecai.UI.WorldLabels.GallerySheetsRegistered

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Misc/CommandLine.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/Playtest/MordecaiAgentBridgeState.h"
#include "Mordecai/Playtest/MordecaiPlaytestCaptureSubsystem.h"
#include "Mordecai/UI/MordecaiCombatHUDWidget.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/UI/MordecaiDamagePopWidget.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorComponent.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"
#include "Mordecai/UI/MordecaiPickupLabelWidget.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTallyWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTinTallyGallerySubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Tests/Recovery/MordecaiRecoveryTestEnv.h"
#include "UI/IndicatorSystem/IndicatorDescriptor.h"
#include "UI/IndicatorSystem/LyraIndicatorManagerComponent.h"
#include "UObject/UnrealType.h"

namespace MordecaiWorldUITestHelpers
{
	using namespace MordecaiRecoveryTest;

	static UMordecaiItemDefinition* MakePickupDef(
		const TCHAR* Id,
		const TCHAR* DisplayName,
		EMordecaiItemRarity Rarity = EMordecaiItemRarity::Common,
		bool bStartsUnidentified = false)
	{
		UMordecaiItemDefinition* Def = NewObject<UMordecaiItemDefinition>(GetTransientPackage());
		Def->ItemId = FName(Id);
		Def->DisplayName = FText::FromString(DisplayName);
		Def->ItemType = EMordecaiItemType::Consumable;
		Def->Rarity = Rarity;
		Def->UsesIdentification = bStartsUnidentified;
		Def->DefaultIdentificationState = bStartsUnidentified
			? EMordecaiIdentificationState::Unidentified
			: EMordecaiIdentificationState::Identified;
		if (bStartsUnidentified)
		{
			Def->ItemType = EMordecaiItemType::MagicalItem;
			Def->Subtype = FName(TEXT("Amulet"));
		}
		return Def;
	}

	static TArray<TSharedPtr<FJsonValue>> JsonArray(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj.IsValid() && Obj->TryGetArrayField(Field, Arr) && Arr)
		{
			return *Arr;
		}
		return {};
	}

	static bool JsonIsNull(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		const TSharedPtr<FJsonValue> Val = Obj.IsValid() ? Obj->TryGetField(Field) : nullptr;
		return !Val.IsValid() || Val->Type == EJson::Null;
	}

	static FString JsonString(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		FString Out;
		if (Obj.IsValid())
		{
			Obj->TryGetStringField(Field, Out);
		}
		return Out;
	}

	static double JsonNumber(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		double Out = 0.0;
		if (Obj.IsValid())
		{
			Obj->TryGetNumberField(Field, Out);
		}
		return Out;
	}
}

// ===========================================================================
// 1. Mordecai.UI.EnemyTag.ReviveRefreshesValues (AC-110.1, AC-110.2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_ReviveRefreshesValues,
	"Mordecai.UI.EnemyTag.ReviveRefreshesValues",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_ReviveRefreshesValues::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	// AC-110.1: Enemy character exposes tier metadata and indicator exposes far LOD threshold (1400 cm)
	TestNotNull("AMordecaiEnemyCharacter exposes EnemyTier property",
		AMordecaiEnemyCharacter::StaticClass()->FindPropertyByName(TEXT("EnemyTier")));
	TestNotNull("AMordecaiEnemyCharacter exposes EnemyDisplayName property",
		AMordecaiEnemyCharacter::StaticClass()->FindPropertyByName(TEXT("EnemyDisplayName")));
	TestNotNull("UMordecaiEnemyIndicatorComponent exposes IndicatorFarThreshold property",
		UMordecaiEnemyIndicatorComponent::StaticClass()->FindPropertyByName(TEXT("IndicatorFarThreshold")));

	AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(500.f, 0.f, 0.f), { MakeStubProfile() });
	UMordecaiEnemyIndicatorComponent* Comp = Enemy
		? Enemy->FindComponentByClass<UMordecaiEnemyIndicatorComponent>()
		: nullptr;
	ULyraIndicatorManagerComponent* Manager = NewObject<ULyraIndicatorManagerComponent>(
		Env.PC, ULyraIndicatorManagerComponent::StaticClass(), TEXT("EnemyTagManager"));
	if (Manager)
	{
		Manager->RegisterComponent();
	}
	if (!TestNotNull("enemy spawned", Enemy)
		|| !TestNotNull("indicator component present", Comp)
		|| !TestNotNull("indicator manager present", Manager))
	{
		Env.TeardownWithController();
		return true;
	}

	Comp->NotifyDamageReceived();
	UIndicatorDescriptor* Descriptor = Manager->GetIndicators().Num() > 0 ? Manager->GetIndicators()[0] : nullptr;
	UMordecaiEnemyIndicatorWidget* Widget = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	if (!TestNotNull("descriptor created", Descriptor) || !TestNotNull("enemy tag widget created", Widget))
	{
		Env.TeardownWithController();
		return true;
	}

	// Required existing + Tin Tally EnemyTag widget bindings
	UTextBlock* NameText = Widget->WidgetTree ? Widget->WidgetTree->FindWidget<UTextBlock>(TEXT("NameText")) : nullptr;
	UProgressBar* HealthBar = Widget->WidgetTree ? Widget->WidgetTree->FindWidget<UProgressBar>(TEXT("HealthProgressBar")) : nullptr;
	UProgressBar* PostureBar = Widget->WidgetTree ? Widget->WidgetTree->FindWidget<UProgressBar>(TEXT("PostureProgressBar")) : nullptr;
	UHorizontalBox* StatusBox = Widget->WidgetTree ? Widget->WidgetTree->FindWidget<UHorizontalBox>(TEXT("StatusIconContainer")) : nullptr;
	UWidget* TierMarks = Widget->WidgetTree ? Widget->WidgetTree->FindWidget(TEXT("TierMarks")) : nullptr;
	UWidget* StateChip = Widget->WidgetTree ? Widget->WidgetTree->FindWidget(TEXT("StateChip")) : nullptr;
	UTextBlock* StateText = Widget->WidgetTree ? Widget->WidgetTree->FindWidget<UTextBlock>(TEXT("StateText")) : nullptr;

	TestNotNull("NameText exists", NameText);
	TestNotNull("HealthProgressBar exists", HealthBar);
	TestNotNull("PostureProgressBar exists for Tin Tally EnemyTag", PostureBar);
	TestNotNull("StatusIconContainer exists", StatusBox);
	TestNotNull("TierMarks exists for Tin Tally EnemyTag", TierMarks);
	TestNotNull("StateChip exists for posture-broken/knockdown readout", StateChip);
	TestNotNull("StateText exists for posture-broken/knockdown readout", StateText);

	Widget->BindIndicator_Implementation(Descriptor);

	// Empty EnemyDisplayName must collapse the name pill instead of leaking internal actor GetName()
	if (NameText)
	{
		TestNotEqual("EnemyTag never leaks internal Enemy->GetName() into NameText",
			NameText->GetText().ToString(), Enemy->GetName());
	}

	// Damage health + posture, break posture, apply a burning debuff
	FRecoveryTestEnv::ApplyHealthDelta(Env.GetPlayerASC(), Enemy, -40.f);
	if (UMordecaiAttributeSet* EnemyAttrs = Enemy->GetMordecaiAttributeSet())
	{
		EnemyAttrs->SetPosture(EnemyAttrs->GetMaxPosture() * 0.25f);
	}
	Enemy->EnterPostureBrokenState();
	if (UAbilitySystemComponent* EnemyASC = Enemy->GetAbilitySystemComponent())
	{
		EnemyASC->AddLooseGameplayTag(MordecaiGameplayTags::Status_Burning);
	}

	if (HealthBar)
	{
		TestTrue("Health bar reflects pre-death damage", HealthBar->GetPercent() < 0.9f);
	}
	if (StateChip)
	{
		TestTrue("StateChip becomes visible when posture is broken",
			StateChip->GetVisibility() != ESlateVisibility::Collapsed && StateChip->GetVisibility() != ESlateVisibility::Hidden);
	}

	// Kill and revive via US-092 arena reset (#81)
	Enemy->EnterDeathState();
	TestFalse("Death unregisters EnemyTag indicator", Comp->IsIndicatorRegistered());

	Enemy->ResetForArena();
	TestTrue("Revive re-registers EnemyTag indicator", Comp->IsIndicatorRegistered());
	UIndicatorDescriptor* RevivedDescriptor = Manager->GetIndicators().Num() > 0 ? Manager->GetIndicators()[0] : nullptr;
	TestNotNull("Revived enemy has a fresh descriptor", RevivedDescriptor);

	if (RevivedDescriptor)
	{
		Widget->UnbindIndicator_Implementation(Descriptor);
		Widget->BindIndicator_Implementation(RevivedDescriptor);
	}

	if (HealthBar)
	{
		TestEqual("Revived EnemyTag health bar is restored to full", HealthBar->GetPercent(), 1.0f);
	}
	if (PostureBar)
	{
		TestEqual("Revived EnemyTag posture bar is restored to full", PostureBar->GetPercent(), 1.0f);
	}
	if (StateChip)
	{
		TestTrue("Revived EnemyTag hides stale StateChip",
			StateChip->GetVisibility() == ESlateVisibility::Collapsed || StateChip->GetVisibility() == ESlateVisibility::Hidden);
	}
	if (StatusBox)
	{
		TestEqual("Revived EnemyTag has no stale status tokens", StatusBox->GetChildrenCount(), 0);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 2. Mordecai.UI.DamageNumber.PoolCapAndFormatting (AC-110.3, AC-110.4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_PoolCapAndFormatting,
	"Mordecai.UI.DamageNumber.PoolCapAndFormatting",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_PoolCapAndFormatting::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	// AC-110.3: UMordecaiDamagePopWidget class exists and HUD root canvas owns a preallocated pool of 20
	UClass* PopWidgetClass = FindObject<UClass>(nullptr, TEXT("/Script/LyraGame.MordecaiDamagePopWidget"));
	TestNotNull("UMordecaiDamagePopWidget UClass exists", PopWidgetClass);

	UMordecaiCombatHUDWidget* HUD = Env.MakeWidget<UMordecaiCombatHUDWidget>();
	UCanvasPanel* DamagePopCanvas = HUD && HUD->WidgetTree
		? HUD->WidgetTree->FindWidget<UCanvasPanel>(TEXT("DamagePopCanvas"))
		: nullptr;
	TestNotNull("Combat HUD owns DamagePopCanvas inside its one root", DamagePopCanvas);

	TArray<UWidget*> InitialPoolWidgets;
	if (DamagePopCanvas)
	{
		TestEqual("DamagePopCanvas preallocates exactly 20 damage pop widgets",
			DamagePopCanvas->GetChildrenCount(), 20);
		for (int32 i = 0; i < DamagePopCanvas->GetChildrenCount(); ++i)
		{
			UWidget* Child = DamagePopCanvas->GetChildAt(i);
			InitialPoolWidgets.Add(Child);
			if (PopWidgetClass)
			{
				TestTrue("Pooled child is a UMordecaiDamagePopWidget", Child && Child->IsA(PopWidgetClass));
			}
		}
	}

	// AC-110.4: Tin Tally Diorama damage tokens & per-target cap / outward drift properties
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiDamagePopComponent* PopComp = NewObject<UMordecaiDamagePopComponent>(Env.PC);
	PopComp->RegisterComponent();
	if (HUD)
	{
		HUD->BindToDamagePopComponent(PopComp);
	}

	TestNotNull("UMordecaiDamagePopComponent exposes MaxPopsPerTarget",
		UMordecaiDamagePopComponent::StaticClass()->FindPropertyByName(TEXT("MaxPopsPerTarget")));
	TestNotNull("UMordecaiDamagePopComponent exposes PopDriftSpeed",
		UMordecaiDamagePopComponent::StaticClass()->FindPropertyByName(TEXT("PopDriftSpeed")));

	const FLinearColor PhysicalColor = PopComp->GetColorForDamageType(MordecaiGameplayTags::Damage_Physical);
	TestTrue("Physical damage uses Tin Tally DamagePhysical token",
		PhysicalColor.Equals(Diorama.DamagePhysical, 0.01f));
	const FLinearColor FireColor = PopComp->GetColorForDamageType(MordecaiGameplayTags::Damage_Fire);
	TestTrue("Fire damage uses Tin Tally DamageFire token",
		FireColor.Equals(Diorama.DamageFire, 0.01f));
	const FLinearColor FrostColor = PopComp->GetColorForDamageType(MordecaiGameplayTags::Damage_Frost);
	TestTrue("Frost damage uses Tin Tally DamageFrost token",
		FrostColor.Equals(Diorama.DamageFrost, 0.01f));
	TestTrue("HealingColor uses Tin Tally Heal token",
		PopComp->HealingColor.Equals(Diorama.Heal, 0.01f));

	// Firing 30 hits recycles oldest deterministically and constructs 0 new widgets in DamagePopCanvas
	Env.World->TimeSeconds = 1.0;
	for (int32 i = 1; i <= 30; ++i)
	{
		PopComp->RequestDamagePop(i * 10, MordecaiGameplayTags::Damage_Physical, FVector(300.f, 0.f, 50.f), (i % 5) == 0);
	}
	TestEqual("Active pops capped at 20", PopComp->GetActivePopCount(), 20);
	if (PopComp->GetActivePopCount() == 20)
	{
		TestEqual("Oldest retained pop after 30 hits is hit #11 (110)", PopComp->GetActivePops()[0].DamageAmount, 110);
		TestEqual("Newest retained pop after 30 hits is hit #30 (300)", PopComp->GetActivePops().Last().DamageAmount, 300);
	}

	// Tick the HUD so UpdateDamagePops ACTUALLY runs and binds the 20 preallocated widgets
	if (HUD)
	{
		HUD->TakeWidget()->Tick(FGeometry(), 0.0, 0.016f);
	}

	if (DamagePopCanvas && InitialPoolWidgets.Num() == 20)
	{
		TestEqual("DamagePopCanvas child count remains 20 after 30 hits", DamagePopCanvas->GetChildrenCount(), 20);
		bool bSameInstances = true;
		int32 VisiblePopWidgets = 0;
		for (int32 i = 0; i < 20; ++i)
		{
			UWidget* Child = DamagePopCanvas->GetChildAt(i);
			if (Child != InitialPoolWidgets[i])
			{
				bSameInstances = false;
			}
			if (UMordecaiDamagePopWidget* PopWidget = Cast<UMordecaiDamagePopWidget>(Child))
			{
				if (PopWidget->GetVisibility() == ESlateVisibility::HitTestInvisible)
				{
					++VisiblePopWidgets;
				}
			}
		}
		TestTrue("No damage pop widget was constructed or replaced per hit", bSameInstances);
		TestEqual("UpdateDamagePops activated all 20 pooled widgets", VisiblePopWidgets, 20);
		if (UMordecaiDamagePopWidget* FirstPop = Cast<UMordecaiDamagePopWidget>(DamagePopCanvas->GetChildAt(0)))
		{
			TestEqual("Slot 0 renders oldest retained pop (110)",
				FirstPop->GetDigitsText() ? FirstPop->GetDigitsText()->GetText().ToString() : FString(),
				FString(TEXT("110")));
		}
		if (UMordecaiDamagePopWidget* LastPop = Cast<UMordecaiDamagePopWidget>(DamagePopCanvas->GetChildAt(19)))
		{
			TestEqual("Slot 19 renders newest retained crit pop (300!)",
				LastPop->GetDigitsText() ? LastPop->GetDigitsText()->GetText().ToString() : FString(),
				FString(TEXT("300!")));
		}

		// Advancing past lifespan collapses all pooled widgets without destroying them
		Env.World->TimeSeconds = 10.0;
		if (HUD)
		{
			HUD->TakeWidget()->Tick(FGeometry(), 0.0, 0.016f);
		}
		int32 VisibleAfterExpiry = 0;
		for (int32 i = 0; i < 20; ++i)
		{
			if (DamagePopCanvas->GetChildAt(i)->GetVisibility() != ESlateVisibility::Collapsed)
			{
				++VisibleAfterExpiry;
			}
		}
		TestEqual("Expired pops collapse all 20 pooled widgets", VisibleAfterExpiry, 0);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 3. Mordecai.UI.PickupLabel.FocusAndFacing (AC-110.5, AC-110.6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_FocusAndFacing,
	"Mordecai.UI.PickupLabel.FocusAndFacing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_FocusAndFacing::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	// AC-110.5: UMordecaiPickupLabelWidget class exists with exact 6 required bindings
	UClass* LabelWidgetClass = FindObject<UClass>(nullptr, TEXT("/Script/LyraGame.MordecaiPickupLabelWidget"));
	TestNotNull("UMordecaiPickupLabelWidget UClass exists", LabelWidgetClass);

	AMordecaiItemPickup* Pickup = Env.World->SpawnActor<AMordecaiItemPickup>(
		AMordecaiItemPickup::StaticClass(), FVector(400.f, 0.f, 30.f), FRotator(0.f, 90.f, 0.f));
	if (!TestNotNull("pickup spawned", Pickup))
	{
		Env.TeardownWithController();
		return true;
	}
	Pickup->ItemDefinition = MakePickupDef(TEXT("TestItem_Amulet"), TEXT("Mysterious Amulet"), EMordecaiItemRarity::Purple, true);
	Pickup->DispatchBeginPlay();

	// AC-110.6: No duplicate UTextRenderComponent remains on AMordecaiItemPickup
	TInlineComponentArray<UTextRenderComponent*> TextRenders(Pickup);
	TestEqual("AMordecaiItemPickup has zero UTextRenderComponent instances", TextRenders.Num(), 0);

	// AC-110.5: NameTag UWidgetComponent in Screen space hosting UMordecaiPickupLabelWidget
	UWidgetComponent* NameTag = Cast<UWidgetComponent>(Pickup->GetDefaultSubobjectByName(TEXT("NameTag")));
	TestNotNull("Pickup owns NameTag UWidgetComponent", NameTag);
	if (NameTag)
	{
		TestEqual("NameTag uses Screen space for camera-facing readability",
			NameTag->GetWidgetSpace(), EWidgetSpace::Screen);
		if (LabelWidgetClass)
		{
			TestTrue("NameTag widget class is UMordecaiPickupLabelWidget",
				NameTag->GetWidgetClass() && NameTag->GetWidgetClass()->IsChildOf(LabelWidgetClass));
		}
	}

	// Verify standalone widget tree has all 6 exact bindings
	if (LabelWidgetClass)
	{
		UUserWidget* LabelWidget = CreateWidget<UUserWidget>(Env.PC, LabelWidgetClass);
		if (TestNotNull("PickupLabel widget created", LabelWidget) && LabelWidget->WidgetTree)
		{
			for (const TCHAR* BindingName : { TEXT("RarityBand"), TEXT("RaritySocket"), TEXT("UnknownMark"), TEXT("NameText"), TEXT("InteractKey"), TEXT("FocusRing") })
			{
				TestNotNull(*FString::Printf(TEXT("PickupLabel binding '%s' exists"), BindingName),
					LabelWidget->WidgetTree->FindWidget(FName(BindingName)));
			}
		}
	}

	// AC-110.6: Bridge actors[].text_labels reads the widget NameText honestly (and NOT actors[].widgets)
	const FVector Origin = FVector::ZeroVector;
	const FRotator DioramaView(-50.0, 0.0, 0.0);
	const TSharedRef<FJsonObject> ActorEntry = MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin, &DioramaView);
	TestEqual("NameTag is emitted in text_labels, not actors[].widgets",
		JsonArray(ActorEntry, TEXT("widgets")).Num(), 0);
	const TArray<TSharedPtr<FJsonValue>> Labels = JsonArray(ActorEntry, TEXT("text_labels"));
	if (TestEqual("Bridge emits one text_labels entry for PickupLabel", Labels.Num(), 1))
	{
		const TSharedPtr<FJsonObject> LabelObj = Labels[0]->AsObject();
		TestEqualSensitive("text_labels component is NameTag", JsonString(LabelObj, TEXT("component")), FString(TEXT("NameTag")));
		TestEqualSensitive("text_labels text matches widget NameText",
			JsonString(LabelObj, TEXT("text")), Pickup->GetItemDisplayName().ToString());
		TestEqualSensitive("Screen-space NameTag declares space=screen",
			JsonString(LabelObj, TEXT("space")), FString(TEXT("screen")));
		TestTrue("Screen-space NameTag omits fabricated facing", JsonIsNull(LabelObj, TEXT("facing")));
		TestTrue("Screen-space NameTag omits fabricated upright", JsonIsNull(LabelObj, TEXT("upright")));
	}

	// Missing widget MUST report visible:false and empty text (no fallback to GetItemDisplayName)
	if (NameTag)
	{
		NameTag->SetWidget(nullptr);
		const TSharedRef<FJsonObject> MissingEntry = MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin, &DioramaView);
		const TArray<TSharedPtr<FJsonValue>> MissingLabels = JsonArray(MissingEntry, TEXT("text_labels"));
		if (TestEqual("Missing widget still emits component entry", MissingLabels.Num(), 1))
		{
			const TSharedPtr<FJsonObject> LabelObj = MissingLabels[0]->AsObject();
			TestFalse("Missing widget reports visible=false", LabelObj.IsValid() && LabelObj->GetBoolField(TEXT("visible")));
			TestEqualSensitive("Missing widget reports empty text (no GetItemDisplayName fallback)",
				JsonString(LabelObj, TEXT("text")), FString());
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 4. Mordecai.UI.WorldLabels.GallerySheetsRegistered (AC-110.7)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_WorldLabels_GallerySheetsRegistered,
	"Mordecai.UI.WorldLabels.GallerySheetsRegistered",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_WorldLabels_GallerySheetsRegistered::RunTest(const FString& Parameters)
{
	for (const TCHAR* Component : { TEXT("EnemyTag"), TEXT("DamageNumber"), TEXT("PickupLabel") })
	{
		for (const TCHAR* Theme : { TEXT("diorama"), TEXT("high-contrast") })
		{
			TestTrue(*FString::Printf(TEXT("Gallery registers %s in %s"), Component, Theme),
				UMordecaiTinTallyGallerySubsystem::IsValidSelection(Component, Theme, TEXT("sheet")));
		}
	}
	return true;
}

// ===========================================================================
// 5. Mordecai.UI.EnemyTag.TiersStatusOverflowAndBossExclusion (AC-110.1, AC-110.2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_TiersStatusOverflowAndBossExclusion,
	"Mordecai.UI.EnemyTag.TiersStatusOverflowAndBossExclusion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_TiersStatusOverflowAndBossExclusion::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	ULyraIndicatorManagerComponent* Manager = NewObject<ULyraIndicatorManagerComponent>(
		Env.PC, ULyraIndicatorManagerComponent::StaticClass(), TEXT("BossCheckManager"));
	if (Manager)
	{
		Manager->RegisterComponent();
	}

	// Boss tier never registers a world EnemyTag (uses screen-top BossBar instead)
	AMordecaiEnemyCharacter* Boss = Env.SpawnEnemy(FVector(500.f, 0.f, 0.f), { MakeStubProfile() });
	Boss->EnemyTier = EMordecaiEnemyTier::Boss;
	Boss->EnemyDisplayName = FText::FromString(TEXT("Cinder Sovereign"));
	UMordecaiEnemyIndicatorComponent* BossComp = Boss->FindComponentByClass<UMordecaiEnemyIndicatorComponent>();
	BossComp->NotifyDamageReceived();
	TestFalse("Boss tier does not register a world EnemyTag", BossComp->IsIndicatorRegistered());

	// Elite enemy with 5 statuses caps at 3 discs + "+2" overflow chip, shows Broken/Down state chips, and obeys Far LOD
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	const TArray<FGameplayTag> FiveStatuses = {
		MordecaiGameplayTags::Status_Burning,
		MordecaiGameplayTags::Status_Bleeding,
		MordecaiGameplayTags::Status_Frostbitten,
		MordecaiGameplayTags::Status_Poisoned,
		MordecaiGameplayTags::Status_Shocked,
	};
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Elite, FText::FromString(TEXT("Iron Frontliner")),
		0.6f, 0.8f, 0.0f, /*bBroken=*/true, /*bKnockedDown=*/false,
		FiveStatuses, /*bFar=*/false, EMordecaiUITheme::Diorama);

	UTextBlock* NameText = Tag->WidgetTree->FindWidget<UTextBlock>(TEXT("NameText"));
	UTextBlock* StateText = Tag->WidgetTree->FindWidget<UTextBlock>(TEXT("StateText"));
	UHorizontalBox* StatusBox = Tag->WidgetTree->FindWidget<UHorizontalBox>(TEXT("StatusIconContainer"));
	UProgressBar* PostureBar = Tag->WidgetTree->FindWidget<UProgressBar>(TEXT("PostureProgressBar"));
	if (TestNotNull("NameText", NameText))
	{
		TestEqual("Elite displays EnemyDisplayName", NameText->GetText().ToString(), FString(TEXT("Iron Frontliner")));
	}
	if (TestNotNull("StateText", StateText))
	{
		TestTrue("Posture broken shows Broken multiplier readout",
			StateText->GetText().ToString().Contains(TEXT("Broken")));
	}
	if (TestNotNull("StatusIconContainer", StatusBox))
	{
		// 3 visible status discs + 1 overflow chip ("+2") = 4 children
		TestEqual("5 statuses cap to 3 discs + 1 overflow chip", StatusBox->GetChildrenCount(), 4);
	}

	// Knocked down shows Down multiplier readout
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Champion, FText::FromString(TEXT("Oathbreaker")),
		0.4f, 0.4f, 0.0f, /*bBroken=*/false, /*bKnockedDown=*/true,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
	if (StateText)
	{
		TestTrue("Knocked down shows Down multiplier readout",
			StateText->GetText().ToString().Contains(TEXT("Down")));
	}

	// Far LOD collapses posture lane and status container
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Elite, FText::FromString(TEXT("Iron Frontliner")),
		0.7f, 0.7f, 0.5f, false, false,
		FiveStatuses, /*bFar=*/true, EMordecaiUITheme::Diorama);
	if (StatusBox)
	{
		TestEqual("Far LOD collapses status container", StatusBox->GetVisibility(), ESlateVisibility::Collapsed);
	}
	if (PostureBar)
	{
		TestEqual("Far LOD collapses posture bar", PostureBar->GetVisibility(), ESlateVisibility::Collapsed);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 6. Mordecai.UI.DamageNumber.PhysicalNoGlyphAndSpecialTypes (AC-110.3, AC-110.4, D15)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_PhysicalNoGlyphAndSpecialTypes,
	"Mordecai.UI.DamageNumber.PhysicalNoGlyphAndSpecialTypes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_PhysicalNoGlyphAndSpecialTypes::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	// D15: Physical and its subtypes (and untagged) have NO type glyph; all 8 elemental/magic types have glyphs
	TestFalse("Physical has no type glyph (D15)", UMordecaiDamagePopWidget::ShouldShowTypeGlyph(MordecaiGameplayTags::Damage_Physical));
	TestFalse("Slash has no type glyph (D15)", UMordecaiDamagePopWidget::ShouldShowTypeGlyph(MordecaiGameplayTags::Damage_Physical_Slash));
	TestFalse("Pierce has no type glyph (D15)", UMordecaiDamagePopWidget::ShouldShowTypeGlyph(MordecaiGameplayTags::Damage_Physical_Pierce));
	TestFalse("Blunt has no type glyph (D15)", UMordecaiDamagePopWidget::ShouldShowTypeGlyph(MordecaiGameplayTags::Damage_Physical_Blunt));
	TestFalse("Untagged has no type glyph (D15)", UMordecaiDamagePopWidget::ShouldShowTypeGlyph(FGameplayTag()));

	const TArray<FGameplayTag> TypedTags = {
		MordecaiGameplayTags::Damage_Fire.GetTag(),
		MordecaiGameplayTags::Damage_Frost.GetTag(),
		MordecaiGameplayTags::Damage_Lightning.GetTag(),
		MordecaiGameplayTags::Damage_Poison.GetTag(),
		MordecaiGameplayTags::Damage_Corrosive.GetTag(),
		MordecaiGameplayTags::Damage_Arcane.GetTag(),
		MordecaiGameplayTags::Damage_Shadow.GetTag(),
		MordecaiGameplayTags::Damage_Radiant.GetTag(),
	};
	for (const FGameplayTag& TypedTag : TypedTags)
	{
		TestTrue(*FString::Printf(TEXT("Typed damage %s has type glyph"), *TypedTag.ToString()),
			UMordecaiDamagePopWidget::ShouldShowTypeGlyph(TypedTag));
	}

	// Formatting + special Shadow/Radiant halo + Crit burst + Blocked + Heal + Immune
	UMordecaiDamagePopWidget* Pop = Env.MakeWidget<UMordecaiDamagePopWidget>();
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();

	FMordecaiDamagePopEntry PhysEntry;
	PhysEntry.DamageAmount = 14;
	PhysEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Physical_Slash;
	Pop->ApplyPopEntry(PhysEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Normal physical formats as integer", Pop->GetDigitsText()->GetText().ToString(), FString(TEXT("14")));
	TestEqual("Physical collapses TypeGlyphImage", Pop->GetTypeGlyphImage()->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual("Physical collapses HaloText", Pop->GetHaloText()->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual("Non-crit collapses BurstContainer", Pop->GetBurstContainer()->GetVisibility(), ESlateVisibility::Collapsed);

	FMordecaiDamagePopEntry CritEntry;
	CritEntry.DamageAmount = 42;
	CritEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Fire;
	CritEntry.bIsCritical = true;
	Pop->ApplyPopEntry(CritEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Crit formats with bang", Pop->GetDigitsText()->GetText().ToString(), FString(TEXT("42!")));
	TestEqual("Crit shows BurstContainer", Pop->GetBurstContainer()->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual("Fire shows TypeGlyphImage", Pop->GetTypeGlyphImage()->GetVisibility(), ESlateVisibility::HitTestInvisible);

	FMordecaiDamagePopEntry ShadowEntry;
	ShadowEntry.DamageAmount = 31;
	ShadowEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Shadow;
	Pop->ApplyPopEntry(ShadowEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Shadow enables HaloText keyline", Pop->GetHaloText()->GetVisibility(), ESlateVisibility::HitTestInvisible);

	FMordecaiDamagePopEntry RadiantEntry;
	RadiantEntry.DamageAmount = 35;
	RadiantEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Radiant;
	Pop->ApplyPopEntry(RadiantEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Radiant enables HaloText keyline", Pop->GetHaloText()->GetVisibility(), ESlateVisibility::HitTestInvisible);

	FMordecaiDamagePopEntry HealEntry;
	HealEntry.DamageAmount = 40;
	HealEntry.bIsHealing = true;
	Pop->ApplyPopEntry(HealEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Heal formats with + prefix", Pop->GetDigitsText()->GetText().ToString(), FString(TEXT("+40")));

	FMordecaiDamagePopEntry ImmuneEntry;
	ImmuneEntry.bImmune = true;
	Pop->ApplyPopEntry(ImmuneEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Immune formats as Immune", Pop->GetDigitsText()->GetText().ToString(), FString(TEXT("Immune")));

	// Per-target cap of 5 recycles oldest for TargetA without evicting TargetB; drift alternates -1/+1
	UMordecaiDamagePopComponent* PopComp = NewObject<UMordecaiDamagePopComponent>(Env.PC);
	PopComp->RegisterComponent();
	AActor* TargetA = Env.World->SpawnActor<AActor>(AActor::StaticClass(), FVector(200.f, 0.f, 0.f), FRotator::ZeroRotator);
	AActor* TargetB = Env.World->SpawnActor<AActor>(AActor::StaticClass(), FVector(400.f, 0.f, 0.f), FRotator::ZeroRotator);

	PopComp->RequestDamagePopEx(99, MordecaiGameplayTags::Damage_Fire, FVector::ZeroVector, false, false, 0, false, TargetB);
	for (int32 i = 1; i <= 7; ++i)
	{
		PopComp->RequestDamagePopEx(i, MordecaiGameplayTags::Damage_Physical, FVector::ZeroVector, false, false, 0, false, TargetA);
	}
	int32 CountA = 0, CountB = 0;
	float FirstDrift = 0.f, SecondDrift = 0.f;
	for (const FMordecaiDamagePopEntry& E : PopComp->GetActivePops())
	{
		if (E.TargetActor.Get() == TargetA)
		{
			if (CountA == 0) FirstDrift = E.DriftDirection;
			else if (CountA == 1) SecondDrift = E.DriftDirection;
			++CountA;
		}
		else if (E.TargetActor.Get() == TargetB)
		{
			++CountB;
		}
	}
	TestEqual("TargetA capped at MaxPopsPerTarget (5)", CountA, 5);
	TestEqual("TargetB untouched by TargetA recycling", CountB, 1);
	TestEqual("Consecutive hits on TargetA alternate drift direction", FirstDrift, -SecondDrift);

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 7. Mordecai.UI.PickupLabel.StatesRaritiesAndUnidentified (AC-110.5, AC-110.6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_StatesRaritiesAndUnidentified,
	"Mordecai.UI.PickupLabel.StatesRaritiesAndUnidentified",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_StatesRaritiesAndUnidentified::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiPickupLabelWidget* Tag = Env.MakeWidget<UMordecaiPickupLabelWidget>();
	Tag->ConfigureItem(FText::FromString(TEXT("Unidentified Purple Amulet")), EMordecaiItemRarity::Purple, /*bUnidentified=*/true);

	TestEqual("Purple rarity tally count is 3", UMordecaiPickupLabelWidget::GetTallyCountForRarity(EMordecaiItemRarity::Purple), 3);
	TestEqual("Gold rarity tally count is 5", UMordecaiPickupLabelWidget::GetTallyCountForRarity(EMordecaiItemRarity::Gold), 5);

	// Near state: NameText + UnknownMark visible, InteractKey collapsed
	Tag->SetLabelState(EMordecaiPickupLabelState::Near);
	TestEqual("Near shows NameText", Tag->GetNameText()->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual("Near shows UnknownMark for unidentified item", Tag->GetUnknownMark()->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual("Near hides InteractKey", Tag->GetInteractKey()->GetVisibility(), ESlateVisibility::Collapsed);

	// Focused state: InteractKey becomes visible
	Tag->SetLabelState(EMordecaiPickupLabelState::Focused);
	TestEqual("Focused shows InteractKey", Tag->GetInteractKey()->GetVisibility(), ESlateVisibility::HitTestInvisible);

	// Far state: NameText, UnknownMark, and InteractKey collapse
	Tag->SetLabelState(EMordecaiPickupLabelState::Far);
	TestEqual("Far collapses NameText", Tag->GetNameText()->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual("Far collapses UnknownMark", Tag->GetUnknownMark()->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual("Far collapses InteractKey", Tag->GetInteractKey()->GetVisibility(), ESlateVisibility::Collapsed);

	// Interaction focus on the local player's pawn drives AMordecaiItemPickup::SetLabelFocused automatically
	AMordecaiItemPickup* Pickup = Env.World->SpawnActor<AMordecaiItemPickup>(
		AMordecaiItemPickup::StaticClass(), FVector(200.f, 0.f, 30.f), FRotator::ZeroRotator);
	Pickup->ItemDefinition = MakePickupDef(TEXT("TestItem_Potion"), TEXT("Health Potion"), EMordecaiItemRarity::Common, false);
	Pickup->DispatchBeginPlay();

	APawn* Collector = Env.World->SpawnActor<APawn>(APawn::StaticClass(), FVector(210.f, 0.f, 30.f), FRotator::ZeroRotator);
	Env.PC->Possess(Collector);
	UMordecaiPickupInteractionComponent* Interaction = NewObject<UMordecaiPickupInteractionComponent>(Collector);
	Interaction->RegisterComponent();

	Interaction->RegisterPickup(Pickup);
	TestEqual("Local pawn interaction focus transitions PickupLabel to Focused", Pickup->GetLabelState(), EMordecaiPickupLabelState::Focused);

	Interaction->UnregisterPickup(Pickup);
	TestEqual("Clearing focus returns PickupLabel to Near", Pickup->GetLabelState(), EMordecaiPickupLabelState::Near);

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 8. Mordecai.UI.EnemyTag.MarketingCaptureSuppressed (US-125 AC8 / Review #2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_MarketingCaptureSuppressed,
	"Mordecai.UI.EnemyTag.MarketingCaptureSuppressed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_MarketingCaptureSuppressed::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	const FString SavedCmdLine(FCommandLine::Get());
	struct FRestoreCmdLine
	{
		FString Saved;
		~FRestoreCmdLine() { FCommandLine::Set(*Saved); }
	} Guard{ SavedCmdLine };

	FCommandLine::Set(*(SavedCmdLine + TEXT(" -MordecaiMarketingCapture")));

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	ULyraIndicatorManagerComponent* Manager = NewObject<ULyraIndicatorManagerComponent>(
		Env.PC, ULyraIndicatorManagerComponent::StaticClass(), TEXT("MarketingCheckManager"));
	if (Manager)
	{
		Manager->RegisterComponent();
	}

	AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(500.f, 0.f, 0.f), { MakeStubProfile() });
	if (Enemy)
	{
		if (UStaticMeshComponent* Body = FindObject<UStaticMeshComponent>(Enemy, TEXT("BodyMesh")))
		{
			Body->SetStaticMesh(NewObject<UStaticMesh>(GetTransientPackage()));
		}
		FRecoveryTestEnv::BeginEnemyPlay(Enemy);
	}
	UMordecaiEnemyIndicatorComponent* Comp = Enemy
		? Enemy->FindComponentByClass<UMordecaiEnemyIndicatorComponent>()
		: nullptr;
	if (TestNotNull("indicator component present", Comp))
	{
		TestTrue("EnemyTag is suppressed under -MordecaiMarketingCapture", Comp->IsSuppressedForMarketingCapture());
		TestFalse("EnemyTag does not register on spawn under -MordecaiMarketingCapture", Comp->IsIndicatorRegistered());
		Comp->NotifyDamageReceived();
		TestFalse("EnemyTag stays suppressed after damage under -MordecaiMarketingCapture", Comp->IsIndicatorRegistered());
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 9. Mordecai.UI.EnemyTag.NoBracketsOnLowHealthAndUniqueRebuildNames (Review)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_NoBracketsOnLowHealthAndUniqueRebuildNames,
	"Mordecai.UI.EnemyTag.NoBracketsOnLowHealthAndUniqueRebuildNames",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_NoBracketsOnLowHealthAndUniqueRebuildNames::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	const TArray<FGameplayTag> FiveStatuses = {
		MordecaiGameplayTags::Status_Burning,
		MordecaiGameplayTags::Status_Bleeding,
		MordecaiGameplayTags::Status_Frostbitten,
		MordecaiGameplayTags::Status_Poisoned,
		MordecaiGameplayTags::Status_Shocked,
	};

	// Low health (<=25%) with intact posture must NOT show CriticalBrackets (brackets are for riposte window only)
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Summon, FText::FromString(TEXT("Echo Clone")),
		0.18f, 0.18f, 0.90f, /*bBroken=*/false, /*bKnockedDown=*/false,
		FiveStatuses, /*bFar=*/false, EMordecaiUITheme::Diorama);

	UWidget* CriticalBrackets = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("CriticalBrackets")) : nullptr;
	if (TestNotNull("CriticalBrackets widget exists", CriticalBrackets))
	{
		TestEqual("CriticalBrackets stays collapsed at <=25% HP when posture is intact",
			CriticalBrackets->GetVisibility(), ESlateVisibility::Collapsed);
	}

	// Rebuild dynamically constructed children with NAME_None (never fixed colliding names)
	if (UHorizontalBox* TierMarks = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UHorizontalBox>(TEXT("TierMarks")) : nullptr)
	{
		if (TestTrue("Summon TierMarks has a child glyph", TierMarks->GetChildrenCount() == 1))
		{
			TestNotEqual("Summon glyph does not hardcode fixed name SummonTierGlyph",
				TierMarks->GetChildAt(0)->GetFName(), FName(TEXT("SummonTierGlyph")));
		}
	}
	if (UHorizontalBox* StatusBox = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UHorizontalBox>(TEXT("StatusIconContainer")) : nullptr)
	{
		if (TestEqual("5 statuses produce 3 tokens + 1 overflow chip", StatusBox->GetChildrenCount(), 4))
		{
			TestNotEqual("Overflow chip does not hardcode fixed name StatusOverflowChip",
				StatusBox->GetChildAt(3)->GetFName(), FName(TEXT("StatusOverflowChip")));
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 10. Mordecai.UI.DamageNumber.StampSpecAndColorOverride (Review)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_StampSpecAndColorOverride,
	"Mordecai.UI.DamageNumber.StampSpecAndColorOverride",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_StampSpecAndColorOverride::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiDamagePopWidget* Pop = Env.MakeWidget<UMordecaiDamagePopWidget>();
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	const FMordecaiUIThemeColors HC = FMordecaiUIThemeColors::MakeHighContrast();

	// 1. Normal Fire stamp: ink capsule fill + Fire-colored 22px type glyph
	FMordecaiDamagePopEntry FireEntry;
	FireEntry.DamageAmount = 25;
	FireEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Fire;
	Pop->ApplyPopEntry(FireEntry, EMordecaiUITheme::Diorama, Diorama);
	TestTrue("Normal stamp fill is Colors.Ink (not FaceColor)",
		Pop->GetStampBorder()->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Ink, 0.01f));
	TestTrue("Normal type glyph is tinted FaceColor (DamageFire)",
		Pop->GetTypeGlyphImage()->GetColorAndOpacity().Equals(Diorama.DamageFire, 0.01f));
	TestEqual("Normal type glyph size is 22px",
		Pop->GetTypeGlyphImage()->GetBrush().ImageSize.X, 22.f);

	// 2. Blocked Fire pop: keeps Fire face color (not TextMuted), 20px modifier glyph in Colors.Text
	FMordecaiDamagePopEntry BlockedEntry;
	BlockedEntry.DamageAmount = 8;
	BlockedEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Fire;
	BlockedEntry.bBlocked = true;
	Pop->ApplyPopEntry(BlockedEntry, EMordecaiUITheme::Diorama, Diorama);
	TestTrue("Blocked pop preserves damage-type face color (DamageFire)",
		Pop->GetDigitsText()->GetColorAndOpacity().GetSpecifiedColor().Equals(Diorama.DamageFire, 0.01f));
	TestTrue("Modifier glyph in ink stamp is Colors.Text",
		Pop->GetModifierGlyphImage()->GetColorAndOpacity().Equals(Diorama.Text, 0.01f));

	// 3. Immune Fire pop: keeps attempted Fire type glyph alongside immune glyph
	FMordecaiDamagePopEntry ImmuneEntry;
	ImmuneEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Fire;
	ImmuneEntry.bImmune = true;
	Pop->ApplyPopEntry(ImmuneEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Immune preserves attempted Fire type glyph",
		Pop->GetTypeGlyphImage()->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual("Immune shows immune modifier glyph",
		Pop->GetModifierGlyphImage()->GetVisibility(), ESlateVisibility::HitTestInvisible);

	// 4. Shadow inverted print: outline 3 (4 HC) in DamageShadowEdge, Digits drops shadow, Halo carries (0,3), stamp fill is DamageShadowEdge
	FMordecaiDamagePopEntry ShadowEntry;
	ShadowEntry.DamageAmount = 16;
	ShadowEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Shadow;
	Pop->ApplyPopEntry(ShadowEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("Shadow Digits outline is 3 in Diorama", Pop->GetDigitsText()->GetFont().OutlineSettings.OutlineSize, 3);
	TestEqual("Shadow Digits drops its own shadow", Pop->GetDigitsText()->GetShadowOffset(), FVector2D::ZeroVector);
	TestEqual("Shadow HaloText carries (0,3) print shadow", Pop->GetHaloText()->GetShadowOffset(), FVector2D(0.f, 3.f));
	TestTrue("Shadow stamp fill is DamageShadowEdge",
		Pop->GetStampBorder()->Background.TintColor.GetSpecifiedColor().Equals(Diorama.DamageShadowEdge, 0.01f));
	TestTrue("Shadow type glyph is DamageShadow",
		Pop->GetTypeGlyphImage()->GetColorAndOpacity().Equals(Diorama.DamageShadow, 0.01f));

	Pop->ApplyPopEntry(ShadowEntry, EMordecaiUITheme::HighContrast, HC);
	TestEqual("Shadow Digits outline is 4 in High Contrast", Pop->GetDigitsText()->GetFont().OutlineSettings.OutlineSize, 4);

	// 5. Custom Entry.Color override from DamageTypeColors is honored
	FMordecaiDamagePopEntry CustomEntry;
	CustomEntry.DamageAmount = 19;
	CustomEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Fire;
	const FLinearColor CustomMagenta(0.92f, 0.10f, 0.85f, 1.0f);
	CustomEntry.Color = CustomMagenta;
	Pop->ApplyPopEntry(CustomEntry, EMordecaiUITheme::Diorama, Diorama);
	TestTrue("Custom Entry.Color overrides default theme damage color",
		Pop->GetDigitsText()->GetColorAndOpacity().GetSpecifiedColor().Equals(CustomMagenta, 0.01f));

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 11. Mordecai.UI.DamageNumber.ClampClearsAllEnemyTags (Review #6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_ClampClearsAllEnemyTags,
	"Mordecai.UI.DamageNumber.ClampClearsAllEnemyTags",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_ClampClearsAllEnemyTags::RunTest(const FString& Parameters)
{
	// Pop size 84x40 with (0.5, 0.5) alignment -> HalfW=42, HalfH=20.
	// Tag A: [400..550] x [100..160]. Tag B (different enemy directly below): [420..570] x [180..240].
	const FVector2D PopSize(84.f, 40.f);
	const TArray<FBox2D> Tags = {
		FBox2D(FVector2D(400.f, 100.f), FVector2D(550.f, 160.f)),
		FBox2D(FVector2D(420.f, 180.f), FVector2D(570.f, 240.f)),
	};

	// Pop center at (450, 150) overlaps Tag A, and pushing below Tag A (160+8+20=188) would overlap Tag B;
	// multi-pass clamp must push its top edge cleanly below Tag B's bottom + 8px (240 + 8 = 248 -> center Y = 268).
	const FVector2D Clamped = UMordecaiCombatHUDWidget::ClampPopPositionBelowTags(
		FVector2D(450.f, 150.f), PopSize, Tags, 8.f);
	TestTrue("Pop top clears Tag B bottom + 8px clearance",
		(Clamped.Y - PopSize.Y * 0.5f) >= 248.f - 0.01f);

	// Pop horizontally clear of all tags is untouched
	const FVector2D Clear = UMordecaiCombatHUDWidget::ClampPopPositionBelowTags(
		FVector2D(200.f, 130.f), PopSize, Tags, 8.f);
	TestEqual("Unrelated X pop stays untouched", Clear.Y, 130.0);

	return true;
}

// ===========================================================================
// 12. Mordecai.UI.PickupLabel.VisualConformanceChipOrderAndFont (Round 3 #5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_VisualConformanceChipOrderAndFont,
	"Mordecai.UI.PickupLabel.VisualConformanceChipOrderAndFont",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_VisualConformanceChipOrderAndFont::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiPickupLabelWidget* Label = Env.MakeWidget<UMordecaiPickupLabelWidget>();
	Label->ConfigureItem(FText::FromString(TEXT("Sunforged Blade")), EMordecaiItemRarity::Blue, false);
	Label->SetLabelState(EMordecaiPickupLabelState::Focused);

	// 1. Dark Ink rarity chip wrapping RaritySocket with real configured stroke brushes (not NoDrawType)
	UBorder* RarityChip = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("RarityChipBorder")) : nullptr;
	TestNotNull("Dark rarity chip border exists (RarityChipBorder)", RarityChip);
	if (RarityChip)
	{
		const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
		TestTrue("RarityChipBorder uses Colors.Ink fill",
			RarityChip->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Ink, 0.02f));
	}

	// 2. InteractKey sits on the LEFT of RarityChip / RaritySocket inside ContentRow (per PickupLabel card)
	UHorizontalBox* ContentRow = Label->WidgetTree ? Label->WidgetTree->FindWidget<UHorizontalBox>(TEXT("ContentRow")) : nullptr;
	if (TestNotNull("ContentRow exists", ContentRow)
		&& TestNotNull("InteractKey exists", Label->GetInteractKey())
		&& TestNotNull("RaritySocket exists", Label->GetRaritySocket()))
	{
		int32 KeyIndex = INDEX_NONE;
		int32 RarityIndex = INDEX_NONE;
		int32 NameIndex = INDEX_NONE;
		for (int32 i = 0; i < ContentRow->GetChildrenCount(); ++i)
		{
			UWidget* Child = ContentRow->GetChildAt(i);
			if (Child == Label->GetInteractKey() || (Cast<UPanelWidget>(Child) && Cast<UPanelWidget>(Child)->HasChild(Label->GetInteractKey())))
			{
				KeyIndex = i;
			}
			if (Child == Label->GetRaritySocket() || (RarityChip && Child == RarityChip))
			{
				RarityIndex = i;
			}
			if (Child == Label->GetNameText())
			{
				NameIndex = i;
			}
		}
		TestTrue("InteractKey precedes RarityChip (F keycap on LEFT)", KeyIndex != INDEX_NONE && RarityIndex != INDEX_NONE && KeyIndex < RarityIndex);
		TestTrue("RarityChip precedes NameText", RarityIndex != INDEX_NONE && NameIndex != INDEX_NONE && RarityIndex < NameIndex);
	}

	// 3. NameText keeps 15 pt font size in Near and Focused states (not shrunk to 12/14)
	TestEqual("Focused NameText font size is 15 pt", Label->GetNameText()->GetFont().Size, 15.f);
	Label->SetLabelState(EMordecaiPickupLabelState::Near);
	TestEqual("Near NameText font size is 15 pt", Label->GetNameText()->GetFont().Size, 15.f);

	// 4. Far state keeps dark RarityChipBorder visible (not blank cream rectangle)
	Label->SetLabelState(EMordecaiPickupLabelState::Far);
	if (RarityChip)
	{
		TestEqual("Far state keeps RarityChipBorder visible",
			RarityChip->GetVisibility(), ESlateVisibility::HitTestInvisible);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 13. Mordecai.UI.EnemyTag.VisualConformancePillRibbonTrailAndBrackets (Round 3 #6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_VisualConformancePillRibbonTrailAndBrackets,
	"Mordecai.UI.EnemyTag.VisualConformancePillRibbonTrailAndBrackets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_VisualConformancePillRibbonTrailAndBrackets::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Miniboss, FText::FromString(TEXT("Hollow Warden")),
		0.58f, 0.72f, 0.60f, /*bBroken=*/false, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);

	// 1. NamePill uses RoundedBox with Rim outline (>=2px)
	UBorder* NamePill = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("NamePill")) : nullptr;
	if (TestNotNull("NamePill exists", NamePill))
	{
		TestEqual("NamePill draws as RoundedBox", NamePill->Background.DrawAs.GetValue(), ESlateBrushDrawType::RoundedBox);
		TestTrue("NamePill has >=2px Rim outline", NamePill->Background.OutlineSettings.Width >= 2.f);
	}

	// 2. TierMarks sit INSIDE NamePill (not sibling outside)
	UWidget* TierMarks = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("TierMarks")) : nullptr;
	if (TestNotNull("TierMarks exists", TierMarks) && NamePill)
	{
		bool bInsideNamePill = false;
		for (UPanelWidget* Parent = TierMarks->GetParent(); Parent != nullptr; Parent = Parent->GetParent())
		{
			if (Parent == NamePill)
			{
				bInsideNamePill = true;
				break;
			}
		}
		TestTrue("TierMarks is placed INSIDE NamePill", bInsideNamePill);
	}

	// 3. Miniboss ribbon ends visible on Miniboss, collapsed on Basic
	UWidget* RibbonLeft = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("MinibossRibbonLeft")) : nullptr;
	UWidget* RibbonRight = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("MinibossRibbonRight")) : nullptr;
	TestNotNull("MinibossRibbonLeft exists", RibbonLeft);
	TestNotNull("MinibossRibbonRight exists", RibbonRight);
	if (RibbonLeft && RibbonRight)
	{
		TestEqual("MinibossRibbonLeft visible for Miniboss", RibbonLeft->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual("MinibossRibbonRight visible for Miniboss", RibbonRight->GetVisibility(), ESlateVisibility::HitTestInvisible);
	}

	// 4. Preview state freezes DamageTrail across a 1.0s gallery settle tick
	UProgressBar* TrailBar = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UProgressBar>(TEXT("HealthTrailBar")) : nullptr;
	if (TestNotNull("HealthTrailBar exists", TrailBar))
	{
		Tag->TakeWidget()->Tick(FGeometry(), 0.0, 1.0f);
		TestTrue("Frozen preview DamageTrail stays at 0.72 after 1.0s tick",
			TrailBar->GetPercent() >= 0.71f);
	}

	// 5. Positive test (SHOULD-FIX): CriticalBrackets appear on posture break; ribbon hides on Basic
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
	UWidget* CriticalBrackets = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("CriticalBrackets")) : nullptr;
	if (TestNotNull("CriticalBrackets exists", CriticalBrackets))
	{
		TestEqual("CriticalBrackets visible when PostureBroken",
			CriticalBrackets->GetVisibility(), ESlateVisibility::HitTestInvisible);
	}
	if (RibbonLeft && RibbonRight)
	{
		TestEqual("MinibossRibbonLeft collapsed for Basic", RibbonLeft->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("MinibossRibbonRight collapsed for Basic", RibbonRight->GetVisibility(), ESlateVisibility::Collapsed);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 14. Mordecai.UI.DamageNumber.FadeNoGreyShadowAndCapsuleHeight (Round 3 #7)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_FadeNoGreyShadowAndCapsuleHeight,
	"Mordecai.UI.DamageNumber.FadeNoGreyShadowAndCapsuleHeight",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_FadeNoGreyShadowAndCapsuleHeight::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiDamagePopWidget* Pop = Env.MakeWidget<UMordecaiDamagePopWidget>();
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();

	// 1. Capsule height is 30px normal, 26px blocked (SHOULD-FIX)
	FMordecaiDamagePopEntry FireEntry;
	FireEntry.DamageAmount = 25;
	FireEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Fire;
	Pop->ApplyPopEntry(FireEntry, EMordecaiUITheme::Diorama, Diorama);
	USizeBox* StampSize = Pop->WidgetTree ? Pop->WidgetTree->FindWidget<USizeBox>(TEXT("StampSizeBox")) : nullptr;
	if (TestNotNull("StampSizeBox exists", StampSize))
	{
		TestEqual("Normal stamp capsule height is 30px", StampSize->GetHeightOverride(), 30.f);
	}

	FMordecaiDamagePopEntry BlockedEntry;
	BlockedEntry.DamageAmount = 8;
	BlockedEntry.bBlocked = true;
	Pop->ApplyPopEntry(BlockedEntry, EMordecaiUITheme::Diorama, Diorama);
	if (StampSize)
	{
		TestEqual("Blocked stamp capsule height is 26px", StampSize->GetHeightOverride(), 26.f);
	}

	// 2. Oldest pop fading via HUD tick separates fill alpha and clears drop-shadow alpha (no muddy grey)
	UMordecaiCombatHUDWidget* HUD = Env.MakeWidget<UMordecaiCombatHUDWidget>();
	UMordecaiDamagePopComponent* PopComp = NewObject<UMordecaiDamagePopComponent>(Env.PC);
	PopComp->RegisterComponentWithWorld(Env.World);
	HUD->BindToDamagePopComponent(PopComp);
	PopComp->RequestDamagePopEx(12, MordecaiGameplayTags::Damage_Physical_Slash, FVector(200.f, 200.f, 0.f), false);

	// Advance world time to 1.38s (inside last 300ms fade of 1.5s lifespan -> alpha ~ 0.4)
	Env.World->TimeSeconds += 1.38f;
	HUD->TakeWidget()->Tick(FGeometry(), 0.0, 0.016f);

	UCanvasPanel* PopCanvas = HUD->GetDamagePopCanvas();
	UMordecaiDamagePopWidget* ActivePop = (PopCanvas && PopCanvas->GetChildrenCount() > 0)
		? Cast<UMordecaiDamagePopWidget>(PopCanvas->GetChildAt(0))
		: nullptr;
	if (TestNotNull("Active fading pop widget found", ActivePop))
	{
		TestTrue("Fading pop RenderOpacity < 0.9", ActivePop->GetRenderOpacity() < 0.9f);
		TestTrue("Fading pop enables bSeparateFillAlpha to prevent ink outline bleeding through fill",
			ActivePop->GetDigitsText()->GetFont().OutlineSettings.bSeparateFillAlpha);
		TestEqual("Fading pop clears drop-shadow alpha so oldest pop fades cleanly without grey shadow",
			ActivePop->GetDigitsText()->GetShadowColorAndOpacity().A, 0.f);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 15. Mordecai.UI.DamageNumber.ClampAllEnemiesLoopNotOwnTargetOnly (Round 3 SHOULD-FIX)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_ClampAllEnemiesLoopNotOwnTargetOnly,
	"Mordecai.UI.DamageNumber.ClampAllEnemiesLoopNotOwnTargetOnly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_ClampAllEnemiesLoopNotOwnTargetOnly::RunTest(const FString& Parameters)
{
	// Pop spawned for OwnTarget pushes below OwnTargetTag (y 100..140) directly into NeighborEnemyTag (y 155..195).
	const FBox2D OwnTargetTag(FVector2D(100.f, 100.f), FVector2D(250.f, 140.f));
	const FBox2D NeighborEnemyTag(FVector2D(100.f, 155.f), FVector2D(250.f, 195.f));
	const FVector2D PopSize(84.f, 40.f);
	const FVector2D StartCenter(175.f, 120.f);

	const FVector2D OwnOnlyClamped = UMordecaiCombatHUDWidget::ClampPopPositionBelowTags(
		StartCenter, PopSize, { OwnTargetTag }, 8.f);
	const FVector2D AllEnemiesClamped = UMordecaiCombatHUDWidget::ClampPopPositionBelowTags(
		StartCenter, PopSize, { OwnTargetTag, NeighborEnemyTag }, 8.f);

	// Own-target-only clamp lands inside NeighborEnemyTag (top = 168 - 20 = 148 < 195).
	TestTrue("Own-target-only clamp would overlap NeighborEnemyTag",
		(OwnOnlyClamped.Y - PopSize.Y * 0.5f) < NeighborEnemyTag.Max.Y);
	// All-enemies clamp clears NeighborEnemyTag completely (top >= 195 + 8 = 203).
	TestTrue("All-enemies clamp clears NeighborEnemyTag with >=8px margin",
		(AllEnemiesClamped.Y - PopSize.Y * 0.5f) >= NeighborEnemyTag.Max.Y + 8.f - 0.1f);
	return true;
}

// ===========================================================================
// 16. Mordecai.UI.DamageNumber.TargetAlternatingSidePrunesDestroyedTargets (Round 3 SHOULD-FIX)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_TargetAlternatingSidePrunesDestroyedTargets,
	"Mordecai.UI.DamageNumber.TargetAlternatingSidePrunesDestroyedTargets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_TargetAlternatingSidePrunesDestroyedTargets::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiDamagePopComponent* PopComp = NewObject<UMordecaiDamagePopComponent>(Env.PC);
	PopComp->RegisterComponentWithWorld(Env.World);

	AActor* Ephemeral = Env.World->SpawnActor<AActor>(FVector(100.f, 0.f, 0.f), FRotator::ZeroRotator);
	AActor* Survivor = Env.World->SpawnActor<AActor>(FVector(300.f, 0.f, 0.f), FRotator::ZeroRotator);
	if (TestNotNull("Ephemeral actor spawned", Ephemeral) && TestNotNull("Survivor actor spawned", Survivor))
	{
		PopComp->RequestDamagePopEx(10, MordecaiGameplayTags::Damage_Physical_Slash, FVector::ZeroVector, false, false, 0, false, Ephemeral);
		TestEqual("TargetAlternatingSide tracks Ephemeral", PopComp->GetTrackedTargetCount(), 1);

		Ephemeral->Destroy();
		CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);

		PopComp->RequestDamagePopEx(12, MordecaiGameplayTags::Damage_Physical_Slash, FVector::ZeroVector, false, false, 0, false, Survivor);
		TestEqual("Destroyed Ephemeral entry pruned leaving only Survivor", PopComp->GetTrackedTargetCount(), 1);
	}

	Env.TeardownWithController();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
