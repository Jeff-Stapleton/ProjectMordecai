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
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Input/HittestGrid.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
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
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "Rendering/DrawElements.h"
#include "Tests/Recovery/MordecaiRecoveryTestEnv.h"
#include "Types/PaintArgs.h"
#include "UI/IndicatorSystem/IndicatorDescriptor.h"
#include "UI/IndicatorSystem/LyraIndicatorManagerComponent.h"
#include "UObject/UnrealType.h"
#include "Widgets/SVirtualWindow.h"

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
			if (Child == Label->GetRaritySocket()
				|| (RarityChip && (Child == RarityChip || (Cast<UPanelWidget>(Child) && Cast<UPanelWidget>(Child)->HasChild(RarityChip)))))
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

	// 5. Positive test (MUST-FIX #1): CriticalBrackets uses a DRAWN brush and RiposteTag is visible during posture break; hidden outside
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
	UBorder* CriticalBrackets = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("CriticalBrackets")) : nullptr;
	UBorder* RiposteTagWidget = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("RiposteTag")) : nullptr;
	if (TestNotNull("CriticalBrackets exists", CriticalBrackets))
	{
		TestEqual("CriticalBrackets visible when PostureBroken",
			CriticalBrackets->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestNotEqual("CriticalBrackets uses a DRAWN brush (not NoDrawType)",
			CriticalBrackets->Background.DrawAs.GetValue(), ESlateBrushDrawType::NoDrawType);
		TestNotNull("CriticalBrackets carries a drawn texture resource",
			Cast<UTexture2D>(CriticalBrackets->Background.GetResourceObject()));
	}
	if (TestNotNull("RiposteTag exists", RiposteTagWidget))
	{
		TestEqual("RiposteTag visible when PostureBroken",
			RiposteTagWidget->GetVisibility(), ESlateVisibility::HitTestInvisible);
	}
	// Outside the window (healthy, <=25% HP without break, Far LOD): both hidden
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.20f, 0.20f, 0.80f, /*bBroken=*/false, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
	if (CriticalBrackets && RiposteTagWidget)
	{
		TestEqual("CriticalBrackets hidden outside critical window (<=25% HP without break)",
			CriticalBrackets->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("RiposteTag hidden outside critical window (<=25% HP without break)",
			RiposteTagWidget->GetVisibility(), ESlateVisibility::Collapsed);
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
		const float FadingShadowA = ActivePop->GetDigitsText()->GetShadowColorAndOpacity().A;
		TestTrue("Fading pop scales drop-shadow alpha proportionally to RenderOpacity",
			FMath::IsNearlyEqual(FadingShadowA, ActivePop->GetRenderOpacity() * Diorama.Ink.A, 0.05f));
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

// ===========================================================================
// 17. Mordecai.UI.PlayerHygiene.ErrorsAndWarningsOnHUDRestored (Round 5 MUST-FIX #3)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PlayerHygiene_ErrorsAndWarningsOnHUDRestored,
	"Mordecai.UI.PlayerHygiene.ErrorsAndWarningsOnHUDRestored",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PlayerHygiene_ErrorsAndWarningsOnHUDRestored::RunTest(const FString& Parameters)
{
	float Duration = 0.0f;
	const bool bFound = GConfig && GConfig->GetFloat(
		TEXT("/Script/Engine.Engine"),
		TEXT("DurationOfErrorsAndWarningsOnHUD"),
		Duration,
		GEngineIni);
	TestTrue("DurationOfErrorsAndWarningsOnHUD is configured in Engine.ini", bFound);
	TestTrue("DurationOfErrorsAndWarningsOnHUD is restored (> 0, not hidden with =0)",
		Duration > 0.f);
	return true;
}

// ===========================================================================
// 18. Mordecai.UI.EnemyTag.MinibossRibbonHasNotchedTails (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_MinibossRibbonHasNotchedTails,
	"Mordecai.UI.EnemyTag.MinibossRibbonHasNotchedTails",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_MinibossRibbonHasNotchedTails::RunTest(const FString& Parameters)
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

	UImage* RibbonLeft = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UImage>(TEXT("MinibossRibbonLeft")) : nullptr;
	UImage* RibbonRight = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UImage>(TEXT("MinibossRibbonRight")) : nullptr;
	if (TestNotNull("MinibossRibbonLeft is a UImage (not a flat UBorder rectangle)", RibbonLeft)
		&& TestNotNull("MinibossRibbonRight is a UImage (not a flat UBorder rectangle)", RibbonRight))
	{
		UTexture2D* LeftTex = Cast<UTexture2D>(RibbonLeft->GetBrush().GetResourceObject());
		UTexture2D* RightTex = Cast<UTexture2D>(RibbonRight->GetBrush().GetResourceObject());
		if (TestNotNull("Left ribbon carries a procedural swallowtail texture", LeftTex)
			&& TestNotNull("Right ribbon carries a procedural swallowtail texture", RightTex))
		{
			const int32 W = LeftTex->GetSizeX();
			const int32 H = LeftTex->GetSizeY();
			TestTrue("Swallowtail texture has non-trivial resolution", W >= 24 && H >= 24);
			FTexture2DMipMap& Mip = LeftTex->GetPlatformData()->Mips[0];
			const FColor* Pixels = static_cast<const FColor*>(Mip.BulkData.LockReadOnly());
			if (TestNotNull("Swallowtail texture pixel data readable", Pixels))
			{
				// Left ribbon outer edge is x=0: top-left corner and bottom-left corner are opaque,
				// while the vertical center at the outer edge (x=1, y=H/2) is carved out by the V-notch.
				const FColor OuterTopCorner = Pixels[2 * W + 2];
				const FColor OuterMidNotch = Pixels[(H / 2) * W + 1];
				const FColor InnerMidFill = Pixels[(H / 2) * W + (W - 3)];
				TestTrue("Left ribbon outer top tip is opaque", OuterTopCorner.A > 200);
				TestEqual("Left ribbon outer vertical midpoint is carved out (transparent notch)", OuterMidNotch.A, static_cast<uint8>(0));
				TestTrue("Left ribbon inner edge is solid/opaque", InnerMidFill.A > 200);
			}
			Mip.BulkData.Unlock();
		}
		TestEqual("Left ribbon brush ImageSize width matches 24px tail", RibbonLeft->GetBrush().ImageSize.X, 24.f);
		TestEqual("Right ribbon brush ImageSize width matches 24px tail", RibbonRight->GetBrush().ImageSize.X, 24.f);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 19. Mordecai.UI.EnemyTag.PostureBrokenUsesDiagonalHatching (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_PostureBrokenUsesDiagonalHatching,
	"Mordecai.UI.EnemyTag.PostureBrokenUsesDiagonalHatching",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_PostureBrokenUsesDiagonalHatching::RunTest(const FString& Parameters)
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
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);

	UImage* StripeOverlay = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UImage>(TEXT("PostureStripeOverlay")) : nullptr;
	if (TestNotNull("PostureStripeOverlay exists", StripeOverlay))
	{
		TestEqual("PostureStripeOverlay visible when broken",
			StripeOverlay->GetVisibility(), ESlateVisibility::HitTestInvisible);
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(StripeOverlay->GetBrush().GetResourceObject());
		if (TestNotNull("PostureStripeOverlay uses M_UI_PatternFill MID", MID))
		{
			float Angle = -1.f;
			float LineWidth = 0.f;
			MID->GetScalarParameterValue(TEXT("Angle"), Angle);
			MID->GetScalarParameterValue(TEXT("LineWidth"), LineWidth);
			// T_UI_Hatch16 is natively 45 deg diagonal; rotating by +45 deg (0.785 rad) makes vertical ticks!
			// Rotating by 0 rad (/) or PI/2 rad (\) preserves 45 deg diagonal hatching.
			const bool bIsDiagonal = FMath::IsNearlyEqual(Angle, 0.f, 0.05f)
				|| FMath::IsNearlyEqual(Angle, HALF_PI, 0.05f);
			TestTrue("PostureStripeMID Angle preserves 45-deg diagonal hatching (0 or PI/2, not PI/4 vertical ticks)",
				bIsDiagonal);
			TestTrue("PostureStripeMID LineWidth is full-strength (>= 0.95)", LineWidth >= 0.95f);
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 20. Mordecai.UI.EnemyTag.StateChipIsPillAndGaugeHasNoYellowRim (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_StateChipIsPillAndGaugeHasNoYellowRim,
	"Mordecai.UI.EnemyTag.StateChipIsPillAndGaugeHasNoYellowRim",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_StateChipIsPillAndGaugeHasNoYellowRim::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	UBorder* StateChip = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("StateChip")) : nullptr;
	UTextBlock* StateChipText = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UTextBlock>(TEXT("StateText")) : nullptr;
	UBorder* CriticalBrackets = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("CriticalBrackets")) : nullptr;

	if (TestNotNull("StateChip exists", StateChip)
		&& TestNotNull("StateText exists", StateChipText)
		&& TestNotNull("CriticalBrackets exists", CriticalBrackets))
	{
		// Normal state: StateChip collapsed
		Tag->ConfigurePreviewState(
			EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
			0.80f, 0.80f, 0.80f, false, false, {}, false, EMordecaiUITheme::Diorama);
		TestEqual("StateChip collapsed in normal state", StateChip->GetVisibility(), ESlateVisibility::Collapsed);

		// Broken state: full pill (HalfHeightRadius), "Broken ×1.5" label, DRAWN CriticalBrackets + visible RiposteTag
		UBorder* RiposteTag = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("RiposteTag")) : nullptr;
		Tag->ConfigurePreviewState(
			EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
			0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
			{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
		TestEqual("StateChip visible when Broken", StateChip->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestTrue("StateChip text contains Broken", StateChipText->GetText().ToString().ToUpper().Contains(TEXT("BROKEN")));
		TestEqual("StateChip uses full-pill HalfHeightRadius rounding when Broken",
			StateChip->Background.OutlineSettings.RoundingType.GetValue(), ESlateBrushRoundingType::HalfHeightRadius);
		TestEqual("CriticalBrackets visible when Broken",
			CriticalBrackets->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual("CriticalBrackets uses drawn Image brush when Broken",
			CriticalBrackets->Background.DrawAs.GetValue(), ESlateBrushDrawType::Image);
		TestNotNull("CriticalBrackets holds a drawn 4-corner bracket texture when Broken",
			Cast<UTexture2D>(CriticalBrackets->Background.GetResourceObject()));
		if (TestNotNull("RiposteTag exists when Broken", RiposteTag))
		{
			TestEqual("RiposteTag visible when Broken", RiposteTag->GetVisibility(), ESlateVisibility::HitTestInvisible);
		}

		// Knocked Down state: full pill (HalfHeightRadius), "Down ×2.0" label, DRAWN CriticalBrackets + visible RiposteTag
		Tag->ConfigurePreviewState(
			EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
			0.40f, 0.40f, 0.0f, /*bBroken=*/false, /*bKnockedDown=*/true,
			{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
		TestEqual("StateChip visible when KnockedDown", StateChip->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestTrue("StateChip text contains Down", StateChipText->GetText().ToString().ToUpper().Contains(TEXT("DOWN")));
		TestEqual("StateChip uses full-pill HalfHeightRadius rounding when Down",
			StateChip->Background.OutlineSettings.RoundingType.GetValue(), ESlateBrushRoundingType::HalfHeightRadius);
		TestEqual("CriticalBrackets visible when Down",
			CriticalBrackets->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual("CriticalBrackets uses drawn Image brush when Down",
			CriticalBrackets->Background.DrawAs.GetValue(), ESlateBrushDrawType::Image);
		if (RiposteTag)
		{
			TestEqual("RiposteTag visible when Down", RiposteTag->GetVisibility(), ESlateVisibility::HitTestInvisible);
		}

		// Far state hides StateChip, CriticalBrackets, and RiposteTag
		Tag->ConfigurePreviewState(
			EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
			0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
			{}, /*bFar=*/true, EMordecaiUITheme::Diorama);
		TestEqual("StateChip collapsed in Far state", StateChip->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual("CriticalBrackets collapsed in Far state", CriticalBrackets->GetVisibility(), ESlateVisibility::Collapsed);
		if (RiposteTag)
		{
			TestEqual("RiposteTag collapsed in Far state", RiposteTag->GetVisibility(), ESlateVisibility::Collapsed);
		}
	}
	(void)Diorama;

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 21. Mordecai.UI.EnemyTag.RipostePromptIsCreamPillWithInkOutline (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_RipostePromptIsCreamPillWithInkOutline,
	"Mordecai.UI.EnemyTag.RipostePromptIsCreamPillWithInkOutline",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_RipostePromptIsCreamPillWithInkOutline::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);

	UBorder* RiposteTag = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("RiposteTag")) : nullptr;
	if (TestNotNull("RiposteTag exists", RiposteTag))
	{
		const FLinearColor Fill = RiposteTag->Background.TintColor.GetSpecifiedColor();
		const FLinearColor Outline = RiposteTag->Background.OutlineSettings.Color.GetSpecifiedColor();
		TestEqual("RiposteTag is visible during critical window",
			RiposteTag->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestTrue("RiposteTag fill is cream Enamel (not dark Plate)", Fill.Equals(Diorama.Enamel, 0.02f));
		TestEqual("RiposteTag uses plain rounded-rect FixedRadius rounding (per EnemyTag.css:87)",
			RiposteTag->Background.OutlineSettings.RoundingType.GetValue(), ESlateBrushRoundingType::FixedRadius);
		TestTrue("RiposteTag has >= 3px Ink outline",
			RiposteTag->Background.OutlineSettings.Width >= 3.f && Outline.Equals(Diorama.Ink, 0.02f));
		UMordecaiKeycapWidget* RiposteKeycap = Tag->WidgetTree->FindWidget<UMordecaiKeycapWidget>(TEXT("RiposteKeycap"));
		if (TestNotNull("RiposteKeycap (mouse/RT icon) exists inside RiposteTag", RiposteKeycap))
		{
			bool bInsideRiposte = false;
			for (UPanelWidget* P = RiposteKeycap->GetParent(); P != nullptr; P = P->GetParent())
			{
				if (P == RiposteTag)
				{
					bInsideRiposte = true;
					break;
				}
			}
			TestTrue("RiposteKeycap sits inside RiposteTag pill", bInsideRiposte);
			TestEqual("RiposteKeycap KBM binding is LeftMouseButton",
				RiposteKeycap->GetKeyboardMouseKey(), EKeys::LeftMouseButton);
			const FKey PadKey = RiposteKeycap->GetGamepadKey();
			TestTrue("RiposteKeycap Gamepad binding is RT (Gamepad_RightTrigger or Gamepad_RightTriggerAxis)",
				PadKey == EKeys::Gamepad_RightTrigger || PadKey == EKeys::Gamepad_RightTriggerAxis);
		}
		UTextBlock* RiposteText = Tag->WidgetTree->FindWidget<UTextBlock>(TEXT("RiposteText"));
		if (TestNotNull("RiposteText exists inside RiposteTag", RiposteText))
		{
			const FLinearColor TextColor = RiposteText->GetColorAndOpacity().GetSpecifiedColor();
			TestTrue("RiposteText uses Ink on cream pill", TextColor.Equals(Diorama.Ink, 0.02f));
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 22. Mordecai.UI.EnemyTag.GaugeInnerInkAndSummonGlyphInsidePill (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_GaugeInnerInkAndSummonGlyphInsidePill,
	"Mordecai.UI.EnemyTag.GaugeInnerInkAndSummonGlyphInsidePill",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_GaugeInnerInkAndSummonGlyphInsidePill::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Summon, FText::FromString(TEXT("Bone Hound")),
		0.72f, 0.72f, 0.50f, false, false, {}, false, EMordecaiUITheme::Diorama);

	// 1. Gauge inner ink framing border
	UBorder* GaugeInnerInk = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("GaugeInnerInk")) : nullptr;
	if (TestNotNull("GaugeInnerInk exists inside GaugeRimBorder", GaugeInnerInk))
	{
		TestTrue("GaugeInnerInk uses Ink tint",
			GaugeInnerInk->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Ink, 0.02f));
		TestTrue("GaugeInnerInk has 2px framing padding", GaugeInnerInk->GetPadding().Left >= 2.f);
	}

	// 2. Summon glyph lives inside NamePill with explicit Brush.ImageSize (not 32x32 default)
	UBorder* NamePill = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("NamePill")) : nullptr;
	UHorizontalBox* TierMarks = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UHorizontalBox>(TEXT("TierMarks")) : nullptr;
	if (TestNotNull("NamePill exists", NamePill) && TestNotNull("TierMarks exists", TierMarks))
	{
		bool bInsidePill = false;
		for (UPanelWidget* P = TierMarks->GetParent(); P != nullptr; P = P->GetParent())
		{
			if (P == NamePill)
			{
				bInsidePill = true;
				break;
			}
		}
		TestTrue("Summon TierMarks sits inside NamePill", bInsidePill);
		TestEqual("Summon TierMarks is visible", TierMarks->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestTrue("Summon TierMarks has a child glyph image", TierMarks->GetChildrenCount() >= 1);
		UImage* SummonGlyph = TierMarks->GetChildrenCount() > 0 ? Cast<UImage>(TierMarks->GetChildAt(0)) : nullptr;
		if (TestNotNull("Summon glyph is UImage", SummonGlyph))
		{
			TestNotNull("Summon glyph has texture loaded", SummonGlyph->GetBrush().GetResourceObject());
			TestEqual("Summon glyph Brush.ImageSize.X is 20 (not default 32)",
				static_cast<float>(SummonGlyph->GetBrush().ImageSize.X), 20.f);
			TestEqual("Summon glyph Brush.ImageSize.Y is 20 (not default 32)",
				static_cast<float>(SummonGlyph->GetBrush().ImageSize.Y), 20.f);
		}
		// Lighter pill fill for Summon vs Basic Plate
		const FLinearColor SummonFill = NamePill->Background.TintColor.GetSpecifiedColor();
		TestFalse("Summon NamePill uses lighter fill than raw Plate", SummonFill.Equals(Diorama.Plate, 0.005f));
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 23. Mordecai.UI.PickupLabel.FarBadgeCreamFrameNoBracketSliversAndAllRarities (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_FarBadgeCreamFrameNoBracketSliversAndAllRarities,
	"Mordecai.UI.PickupLabel.FarBadgeCreamFrameNoBracketSliversAndAllRarities",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_FarBadgeCreamFrameNoBracketSliversAndAllRarities::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiPickupLabelWidget* Label = Env.MakeWidget<UMordecaiPickupLabelWidget>();

	UBorder* FocusOuterInk = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("FocusOuterInk")) : nullptr;
	UBorder* FocusRing = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("FocusRing")) : nullptr;
	UBorder* TagBody = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("TagBody")) : nullptr;
	UBorder* RarityBand = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("RarityBand")) : nullptr;
	UBorder* RarityChipBorder = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("RarityChipBorder")) : nullptr;

	if (TestNotNull("FocusOuterInk", FocusOuterInk)
		&& TestNotNull("FocusRing", FocusRing)
		&& TestNotNull("TagBody", TagBody)
		&& TestNotNull("RarityBand", RarityBand)
		&& TestNotNull("RarityChipBorder", RarityChipBorder))
	{
		const EMordecaiItemRarity Rarities[] = {
			EMordecaiItemRarity::Common,
			EMordecaiItemRarity::Green,
			EMordecaiItemRarity::Blue,
			EMordecaiItemRarity::Purple,
			EMordecaiItemRarity::Red,
			EMordecaiItemRarity::Gold,
		};
		for (int32 Idx = 0; Idx < UE_ARRAY_COUNT(Rarities); ++Idx)
		{
			const EMordecaiItemRarity Rarity = Rarities[Idx];
			Label->ApplyTheme(EMordecaiUITheme::Diorama, Diorama);
			Label->ConfigureItem(FText::FromString(TEXT("Test Item")), Rarity, /*bInUnidentified=*/false);
			Label->SetLabelState(EMordecaiPickupLabelState::Far);

			// No stray white bracket slivers when unfocused: FocusOuterInk and FocusRing must be NoDrawType
			TestEqual("Unfocused Far FocusOuterInk uses NoDrawType",
				FocusOuterInk->Background.DrawAs.GetValue(), ESlateBrushDrawType::NoDrawType);
			TestEqual("Unfocused Far FocusRing uses NoDrawType",
				FocusRing->Background.DrawAs.GetValue(), ESlateBrushDrawType::NoDrawType);

			// Far badge keeps cream Enamel frame with asymmetric radii (4,10,10,4)
			TestTrue("Far badge TagBody keeps cream Enamel fill",
				TagBody->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Enamel, 0.02f));
			TestEqual("Far badge TagBody uses asymmetric left-4 / right-10 radii",
				TagBody->Background.OutlineSettings.CornerRadii, FVector4(4.f, 10.f, 10.f, 4.f));

			// Per-rarity band color and socket visibility
			const FLinearColor ExpectedBand = UMordecaiPickupLabelWidget::GetRarityBandColor(Rarity, Diorama);
			TestTrue("Far badge RarityBand matches rarity theme token",
				RarityBand->Background.TintColor.GetSpecifiedColor().Equals(ExpectedBand, 0.02f));
			TestEqual("Far badge RarityChipBorder remains visible",
				RarityChipBorder->GetVisibility(), ESlateVisibility::HitTestInvisible);
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 24. Mordecai.UI.PickupLabel.CompactRarityChipCenteredStrokesRingPinAndNoFocusBand (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_CompactRarityChipCenteredStrokesRingPinAndNoFocusBand,
	"Mordecai.UI.PickupLabel.CompactRarityChipCenteredStrokesRingPinAndNoFocusBand",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_CompactRarityChipCenteredStrokesRingPinAndNoFocusBand::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiPickupLabelWidget* Label = Env.MakeWidget<UMordecaiPickupLabelWidget>();
	Label->ApplyTheme(EMordecaiUITheme::Diorama, Diorama);
	Label->ConfigureItem(FText::FromString(TEXT("Sun-Forged Halberd")), EMordecaiItemRarity::Green, false);
	Label->SetLabelState(EMordecaiPickupLabelState::Near);

	// 1. Compact rarity chip with tight cropped UV stroke region centered in socket
	UBorder* RarityChipBorder = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("RarityChipBorder")) : nullptr;
	UMordecaiTallyWidget* RaritySocket = Label->GetRaritySocket();
	if (TestNotNull("RarityChipBorder", RarityChipBorder) && TestNotNull("RaritySocket", RaritySocket))
	{
		TestTrue("RarityChipBorder uses compact horizontal padding (<= 4px)", RarityChipBorder->GetPadding().Left <= 4.f);
		TestTrue("RarityChipBorder uses compact vertical padding (<= 3px)", RarityChipBorder->GetPadding().Top <= 3.f);
		const TArray<FSlateBrush>& Frames = RaritySocket->GetBundleFrames();
		if (TestTrue("RaritySocket has 6 rarity tally frames", Frames.Num() >= 6))
		{
			const FBox2D UV = Frames[1].GetUVRegion();
			// Single-stroke Green frame (cell 1 of 6) must crop tightly around stroke 1 (width < 0.09 of full atlas,
			// not the full 1/6 = 0.1667 cell which pushes the stroke off-center to the left!).
			TestTrue("Single-stroke Green tally uses tight cropped UV width (< 0.09) so stroke centers in socket",
				UV.bIsValid && (UV.Max.X - UV.Min.X) < 0.09);
			TestTrue("Rarity tally height matches card spec (16..18px)", Frames[1].ImageSize.Y >= 16.f && Frames[1].ImageSize.Y <= 18.f);
		}
	}

	// 2. Pin head (grommet) is a 3-layer concentric ring (Ink -> EnamelShade -> Well), not a solid dot
	UBorder* GrommetOuter = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("GrommetOuter")) : nullptr;
	UBorder* GrommetRing = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("GrommetRing")) : nullptr;
	UBorder* GrommetInner = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("GrommetInner")) : nullptr;
	if (TestNotNull("GrommetOuter exists", GrommetOuter)
		&& TestNotNull("GrommetRing exists (visible ring layer between outer ink and inner hole)", GrommetRing)
		&& TestNotNull("GrommetInner exists", GrommetInner))
	{
		TestTrue("GrommetOuter uses Ink color",
			GrommetOuter->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Ink, 0.02f));
		TestTrue("GrommetRing uses EnamelShade ring color",
			GrommetRing->Background.TintColor.GetSpecifiedColor().Equals(Diorama.EnamelShade, 0.02f));
		TestTrue("GrommetInner uses Well hole color",
			GrommetInner->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Well, 0.02f));
	}

	// 3. Focused card has NO heavy dark bottom band inside FocusRing
	Label->ConfigureItem(FText::FromString(TEXT("Sun-Forged Halberd")), EMordecaiItemRarity::Gold, false);
	Label->SetLabelState(EMordecaiPickupLabelState::Focused);
	UBorder* ShadowBorder = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("TagShadow")) : nullptr;
	if (TestNotNull("TagShadow exists", ShadowBorder))
	{
		const bool bNoDarkBottomBand = (ShadowBorder->GetPadding().Bottom <= 0.1f)
			|| (ShadowBorder->Background.DrawAs == ESlateBrushDrawType::NoDrawType);
		TestTrue("Focused card removes heavy dark bottom band from TagShadow", bNoDarkBottomBand);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 25. Mordecai.UI.DamageNumber.CritStarburstAndRoundedGalleryTiles (Round 4 #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_CritStarburstAndRoundedGalleryTiles,
	"Mordecai.UI.DamageNumber.CritStarburstAndRoundedGalleryTiles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_CritStarburstAndRoundedGalleryTiles::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiDamagePopWidget* Pop = Env.MakeWidget<UMordecaiDamagePopWidget>();
	FMordecaiDamagePopEntry CritEntry;
	CritEntry.DamageAmount = 42;
	CritEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Physical_Slash;
	CritEntry.bIsCritical = true;
	Pop->ApplyPopEntry(CritEntry, EMordecaiUITheme::Diorama, Diorama);

	UOverlay* BurstContainer = Pop->WidgetTree ? Pop->WidgetTree->FindWidget<UOverlay>(TEXT("BurstContainer")) : nullptr;
	UImage* BurstInkImage = Pop->WidgetTree ? Pop->WidgetTree->FindWidget<UImage>(TEXT("BurstInkImage")) : nullptr;
	UImage* BurstFaceImage = Pop->WidgetTree ? Pop->WidgetTree->FindWidget<UImage>(TEXT("BurstFaceImage")) : nullptr;
	if (TestNotNull("BurstContainer", BurstContainer)
		&& TestNotNull("BurstInkImage", BurstInkImage)
		&& TestNotNull("BurstFaceImage", BurstFaceImage))
	{
		TestEqual("BurstContainer visible for crit pop", BurstContainer->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestNotNull("BurstInkImage carries starburst texture", BurstInkImage->GetBrush().GetResourceObject());
		TestNotNull("BurstFaceImage carries starburst texture", BurstFaceImage->GetBrush().GetResourceObject());
		// Must set Brush.ImageSize directly (SetDesiredSizeOverride is a silent no-op before RebuildWidget!)
		TestEqual("BurstInkImage Brush.ImageSize.X is 96 (not default 32)",
			static_cast<float>(BurstInkImage->GetBrush().ImageSize.X), 96.f);
		TestEqual("BurstInkImage Brush.ImageSize.Y is 96 (not default 32)",
			static_cast<float>(BurstInkImage->GetBrush().ImageSize.Y), 96.f);
		TestEqual("BurstFaceImage Brush.ImageSize.X is 84 (not default 32)",
			static_cast<float>(BurstFaceImage->GetBrush().ImageSize.X), 84.f);
		TestEqual("BurstFaceImage Brush.ImageSize.Y is 84 (not default 32)",
			static_cast<float>(BurstFaceImage->GetBrush().ImageSize.Y), 84.f);
		TestTrue("BurstFaceImage tint is gold Colors.Good",
			BurstFaceImage->GetColorAndOpacity().Equals(Diorama.Good, 0.02f));
	}

	// Verify DamageNumber gallery floor tiles use procedural dot/grid UTexture2D (no M_UI_PatternFill hatching!)
	// and keep rounded corners on rounded tiles + translucent shadow on Evaded dummy (MUST-FIX #5)
	UMordecaiTinTallyGalleryWidget* Sheet = NewObject<UMordecaiTinTallyGalleryWidget>(Env.PC);
	if (TestNotNull("DamageNumber gallery sheet created", Sheet))
	{
		Sheet->SetFixtureSelectionForTest(TEXT("DamageNumber"), TEXT("diorama"));
		Sheet->Initialize();
	}
	if (Sheet && Sheet->WidgetTree)
	{
		TArray<UWidget*> AllWidgets;
		Sheet->WidgetTree->GetAllWidgets(AllWidgets);
		int32 HatchFloorMaterials = 0;
		int32 RoundedPatternTextures = 0;
		int32 TranslucentShadows = 0;
		for (UWidget* W : AllWidgets)
		{
			const FSlateBrush* BrushPtr = nullptr;
			if (const UImage* Img = Cast<UImage>(W))
			{
				BrushPtr = &Img->GetBrush();
			}
			else if (const UBorder* B = Cast<UBorder>(W))
			{
				BrushPtr = &B->Background;
			}
			if (!BrushPtr)
			{
				continue;
			}
			if (Cast<UMaterialInstanceDynamic>(BrushPtr->GetResourceObject()))
			{
				++HatchFloorMaterials;
			}
			if (const UTexture2D* Tex = Cast<UTexture2D>(BrushPtr->GetResourceObject()))
			{
				if (BrushPtr->DrawAs == ESlateBrushDrawType::RoundedBox
					&& BrushPtr->Tiling == ESlateBrushTileType::Both
					&& (BrushPtr->OutlineSettings.CornerRadii.X >= 8.f
						|| BrushPtr->OutlineSettings.CornerRadii.Z >= 8.f))
				{
					++RoundedPatternTextures;
				}
			}
			if (BrushPtr->DrawAs == ESlateBrushDrawType::RoundedBox
				&& BrushPtr->TintColor.GetSpecifiedColor().A < 0.99f
				&& BrushPtr->TintColor.GetSpecifiedColor().A > 0.05f
				&& BrushPtr->OutlineSettings.bUseBrushTransparency)
			{
				++TranslucentShadows;
			}
		}
		TestEqual("DamageNumber gallery floor uses dot/grid textures, zero M_UI_PatternFill hatch MIDs",
			HatchFloorMaterials, 0);
		TestTrue("DamageNumber gallery rounded floor tiles use tiled dot/grid UTexture2D with >= 8px corners",
			RoundedPatternTextures >= 10);
		TestTrue("DamageNumber gallery translucent ground shadows enable bUseBrushTransparency",
			TranslucentShadows >= 2);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 26. Mordecai.UI.DamageNumber.FadeScalesShadowAlphaSmoothly (Round 4 SHOULD-FIX)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_FadeScalesShadowAlphaSmoothly,
	"Mordecai.UI.DamageNumber.FadeScalesShadowAlphaSmoothly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_FadeScalesShadowAlphaSmoothly::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiDamagePopWidget* Pop = Env.MakeWidget<UMordecaiDamagePopWidget>();
	FMordecaiDamagePopEntry Entry;
	Entry.DamageAmount = 24;
	Entry.DamageTypeTag = MordecaiGameplayTags::Damage_Physical_Slash;
	Pop->ApplyPopEntry(Entry, EMordecaiUITheme::Diorama, Diorama);

	Pop->SetFadeAlpha(0.5f);
	const float MidShadowA = Pop->GetDigitsText()->GetShadowColorAndOpacity().A;
	TestTrue("SetFadeAlpha(0.5) scales shadow alpha smoothly (~0.5, not switched off to 0)",
		FMath::IsNearlyEqual(MidShadowA, 0.5f * Diorama.Ink.A, 0.05f));

	Pop->SetFadeAlpha(0.0f);
	TestEqual("SetFadeAlpha(0.0) reaches 0 shadow alpha",
		Pop->GetDigitsText()->GetShadowColorAndOpacity().A, 0.f);

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 27. Mordecai.UI.EnemyTag.GaugeRimAndRibbonCacheConformance (Round 5 #5 / SHOULD-FIX)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_GaugeRimAndRibbonCacheConformance,
	"Mordecai.UI.EnemyTag.GaugeRimAndRibbonCacheConformance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_GaugeRimAndRibbonCacheConformance::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Miniboss, FText::FromString(TEXT("Drowned Automaton")),
		0.64f, 0.64f, 0.80f, /*bBroken=*/false, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);

	// 1. Gauge has outer ink frame + explicit 2px inner Rim outline and enough height so rim isn't crushed
	UBorder* GaugeRim = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("GaugeRimBorder")) : nullptr;
	USizeBox* HealthBarSize = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<USizeBox>(TEXT("HealthBarSize")) : nullptr;
	if (TestNotNull("GaugeRimBorder exists", GaugeRim))
	{
		TestTrue("GaugeRimBorder draws >= 2px Rim outline around Ink interior",
			GaugeRim->Background.OutlineSettings.Width >= 2.f
			&& GaugeRim->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(Diorama.Rim, 0.02f)
			&& GaugeRim->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Ink, 0.02f));
	}
	if (TestNotNull("HealthBarSize exists", HealthBarSize))
	{
		TestTrue("Normal gauge height >= 34px so outer ink + rim + lanes fit without crushing",
			HealthBarSize->GetHeightOverride() >= 34.f);
	}
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Miniboss, FText::FromString(TEXT("Drowned Automaton")),
		0.40f, 0.40f, 0.0f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama);
	if (HealthBarSize)
	{
		TestTrue("Broken gauge height >= 37px so 8px posture lane + rim fit",
			HealthBarSize->GetHeightOverride() >= 37.f);
	}

	// 2. Miniboss ribbon textures are cached across redundant ApplyTheme refreshes (SHOULD-FIX)
	UImage* RibbonLeft = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UImage>(TEXT("MinibossRibbonLeft")) : nullptr;
	UImage* RibbonRight = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UImage>(TEXT("MinibossRibbonRight")) : nullptr;
	if (TestNotNull("MinibossRibbonLeft exists", RibbonLeft) && TestNotNull("MinibossRibbonRight exists", RibbonRight))
	{
		UObject* LeftBefore = RibbonLeft->GetBrush().GetResourceObject();
		UObject* RightBefore = RibbonRight->GetBrush().GetResourceObject();
		Tag->ApplyTheme(EMordecaiUITheme::Diorama, Diorama);
		TestEqual("MinibossRibbonLeft texture is reused on redundant ApplyTheme",
			RibbonLeft->GetBrush().GetResourceObject(), LeftBefore);
		TestEqual("MinibossRibbonRight texture is reused on redundant ApplyTheme",
			RibbonRight->GetBrush().GetResourceObject(), RightBefore);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 28. Mordecai.UI.DamageNumber.StarburstSharedAndHudPoolShiftUint64 (Round 5 SHOULD-FIX)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_DamageNumber_StarburstSharedAndHudPoolShiftUint64,
	"Mordecai.UI.DamageNumber.StarburstSharedAndHudPoolShiftUint64",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_DamageNumber_StarburstSharedAndHudPoolShiftUint64::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();

	// 1. Two pop widgets share the exact same starburst texture resource
	UMordecaiDamagePopWidget* PopA = Env.MakeWidget<UMordecaiDamagePopWidget>();
	UMordecaiDamagePopWidget* PopB = Env.MakeWidget<UMordecaiDamagePopWidget>();
	UImage* FaceA = PopA->WidgetTree ? PopA->WidgetTree->FindWidget<UImage>(TEXT("BurstFaceImage")) : nullptr;
	UImage* FaceB = PopB->WidgetTree ? PopB->WidgetTree->FindWidget<UImage>(TEXT("BurstFaceImage")) : nullptr;
	if (TestNotNull("BurstFaceImage A exists", FaceA) && TestNotNull("BurstFaceImage B exists", FaceB))
	{
		TestNotNull("Starburst texture A non-null", FaceA->GetBrush().GetResourceObject());
		TestEqual("Starburst texture is shared across pop widget instances",
			FaceA->GetBrush().GetResourceObject(), FaceB->GetBrush().GetResourceObject());
	}

	// 2. ActiveSequenceId does not narrow uint64 to int32
	constexpr uint64 HighSeq = (1ULL << 33) + 7ULL;
	FMordecaiDamagePopEntry HighEntry;
	HighEntry.DamageAmount = 42;
	HighEntry.DamageTypeTag = MordecaiGameplayTags::Damage_Physical_Slash;
	HighEntry.SequenceId = HighSeq;
	PopA->ApplyPopEntry(HighEntry, EMordecaiUITheme::Diorama, Diorama);
	TestEqual("ActiveSequenceId preserves full 64-bit uint64 without int32 narrowing",
		static_cast<uint64>(PopA->GetActiveSequenceId()), HighSeq);

	// 3. HUD-level pool slot shift preserves original sequence_id when oldest pop is evicted
	UMordecaiDamagePopComponent* PopComp = NewObject<UMordecaiDamagePopComponent>(Env.PC);
	PopComp->MaxConcurrentPops = 2;
	PopComp->RegisterComponent();
	UMordecaiCombatHUDWidget* Hud = Env.MakeWidget<UMordecaiCombatHUDWidget>();
	Hud->BindToDamagePopComponent(PopComp);

	PopComp->RequestDamagePop(10, MordecaiGameplayTags::Damage_Physical_Slash, FVector(100.f, 100.f, 0.f), false);
	PopComp->RequestDamagePop(20, MordecaiGameplayTags::Damage_Physical_Slash, FVector(120.f, 100.f, 0.f), false);
	const uint64 Seq1 = PopComp->GetActivePops()[0].SequenceId;
	const uint64 Seq2 = PopComp->GetActivePops()[1].SequenceId;
	Hud->TakeWidget()->Tick(FGeometry(), 0.0, 0.016f);

	UCanvasPanel* PopCanvas = Hud->GetDamagePopCanvas();
	if (TestNotNull("HUD DamagePopCanvas exists", PopCanvas) && TestTrue("Pool has >= 2 widgets", PopCanvas->GetChildrenCount() >= 2))
	{
		UMordecaiDamagePopWidget* Slot0 = Cast<UMordecaiDamagePopWidget>(PopCanvas->GetChildAt(0));
		UMordecaiDamagePopWidget* Slot1 = Cast<UMordecaiDamagePopWidget>(PopCanvas->GetChildAt(1));
		if (TestNotNull("Slot0 widget", Slot0) && TestNotNull("Slot1 widget", Slot1))
		{
			TestEqual("Before shift: Slot0 holds Seq1", static_cast<uint64>(Slot0->GetActiveSequenceId()), Seq1);
			TestEqual("Before shift: Slot1 holds Seq2", static_cast<uint64>(Slot1->GetActiveSequenceId()), Seq2);

			// Pushing a 3rd pop evicts Pop 1 so Pop 2 shifts from Slot1 into Slot0
			PopComp->RequestDamagePop(30, MordecaiGameplayTags::Damage_Physical_Slash, FVector(140.f, 100.f, 0.f), false);
			const uint64 Seq3 = PopComp->GetActivePops()[1].SequenceId;
			Hud->TakeWidget()->Tick(FGeometry(), 0.0, 0.016f);

			TestEqual("After shift: Slot0 keeps Pop 2's original SequenceId (Seq2)",
				static_cast<uint64>(Slot0->GetActiveSequenceId()), Seq2);
			TestEqual("After shift: Slot0 text matches Pop 2 ('20')",
				Slot0->GetDigitsText()->GetText().ToString(), FString(TEXT("20")));
			TestEqual("After shift: Slot1 holds Pop 3 (Seq3)",
				static_cast<uint64>(Slot1->GetActiveSequenceId()), Seq3);
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 29. Mordecai.UI.PickupLabel.SocketCompactAndGalleryMarkers (Round 5 #5)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_SocketCompactAndGalleryMarkers,
	"Mordecai.UI.PickupLabel.SocketCompactAndGalleryMarkers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_SocketCompactAndGalleryMarkers::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	// 1. Socket chip centers strokes and keeps 1-stroke compact relative to 5-stroke
	UMordecaiPickupLabelWidget* LabelGreen = Env.MakeWidget<UMordecaiPickupLabelWidget>();
	LabelGreen->ConfigureItem(FText::FromString(TEXT("Oak Charm")), EMordecaiItemRarity::Green, false);
	UMordecaiPickupLabelWidget* LabelGold = Env.MakeWidget<UMordecaiPickupLabelWidget>();
	LabelGold->ConfigureItem(FText::FromString(TEXT("Sun Relic")), EMordecaiItemRarity::Gold, false);

	UBorder* ChipGreen = LabelGreen->WidgetTree ? LabelGreen->WidgetTree->FindWidget<UBorder>(TEXT("RarityChipBorder")) : nullptr;
	if (TestNotNull("RarityChipBorder exists", ChipGreen))
	{
		TestEqual("RarityChipBorder centers content horizontally", ChipGreen->GetHorizontalAlignment(), HAlign_Center);
		TestEqual("RarityChipBorder centers content vertically", ChipGreen->GetVerticalAlignment(), VAlign_Center);
	}
	UMordecaiTallyWidget* TallyGreen = LabelGreen->WidgetTree ? LabelGreen->WidgetTree->FindWidget<UMordecaiTallyWidget>(TEXT("RaritySocket")) : nullptr;
	UMordecaiTallyWidget* TallyGold = LabelGold->WidgetTree ? LabelGold->WidgetTree->FindWidget<UMordecaiTallyWidget>(TEXT("RaritySocket")) : nullptr;
	UImage* FillGreen = (TallyGreen && TallyGreen->WidgetTree) ? TallyGreen->WidgetTree->FindWidget<UImage>(TEXT("TallyFill_0")) : nullptr;
	UImage* FillGold = (TallyGold && TallyGold->WidgetTree) ? TallyGold->WidgetTree->FindWidget<UImage>(TEXT("TallyFill_0")) : nullptr;
	if (TestNotNull("Green TallyFill_0 exists", FillGreen) && TestNotNull("Gold TallyFill_0 exists", FillGold))
	{
		const float GreenW = FillGreen->GetBrush().ImageSize.X;
		const float GoldW = FillGold->GetBrush().ImageSize.X;
		TestTrue("Green 1-stroke brush is compact and thick (<= 6.5px wide)", GreenW > 0.f && GreenW <= 6.5f);
		TestTrue("Green 1-stroke is strictly narrower than Gold 5-stroke (< 35% of Gold width)",
			GreenW < GoldW * 0.35f);
	}

	// 2. PickupLabel gallery sheet uses sphere/cone marker textures and dot/grid floor textures (zero hatch MIDs)
	UMordecaiTinTallyGalleryWidget* PickupSheet = NewObject<UMordecaiTinTallyGalleryWidget>(Env.PC);
	if (TestNotNull("PickupLabel gallery sheet created", PickupSheet))
	{
		PickupSheet->SetFixtureSelectionForTest(TEXT("PickupLabel"), TEXT("diorama"));
		PickupSheet->Initialize();
	}
	if (PickupSheet && PickupSheet->WidgetTree)
	{
		TArray<UWidget*> AllWidgets;
		PickupSheet->WidgetTree->GetAllWidgets(AllWidgets);
		int32 HatchMids = 0;
		int32 ConeOrSphereMarkers = 0;
		for (UWidget* W : AllWidgets)
		{
			if (const UImage* Img = Cast<UImage>(W))
			{
				if (Cast<UMaterialInstanceDynamic>(Img->GetBrush().GetResourceObject()))
				{
					++HatchMids;
				}
				if (W->GetName().Contains(TEXT("MarkerHead")))
				{
					if (Cast<UTexture2D>(Img->GetBrush().GetResourceObject()))
					{
						++ConeOrSphereMarkers;
					}
				}
			}
			else if (const UBorder* B = Cast<UBorder>(W))
			{
				if (Cast<UMaterialInstanceDynamic>(B->Background.GetResourceObject()))
				{
					++HatchMids;
				}
			}
		}
		TestEqual("PickupLabel gallery uses zero M_UI_PatternFill hatch MIDs", HatchMids, 0);
		TestTrue("PickupLabel gallery renders procedural cone/sphere marker heads (>= 2)", ConeOrSphereMarkers >= 2);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 30. Mordecai.UI.EnemyTag.CriticalBracketsPlacementAndRiposteLayout (Round 6 #1)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_CriticalBracketsPlacementAndRiposteLayout,
	"Mordecai.UI.EnemyTag.CriticalBracketsPlacementAndRiposteLayout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_CriticalBracketsPlacementAndRiposteLayout::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama, /*bShowCritWindow=*/true);

	UWidget* CriticalBrackets = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("CriticalBrackets")) : nullptr;
	UWidget* GaugeOuterOverlay = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("GaugeOuterOverlay")) : nullptr;
	UWidget* RiposteTag = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("RiposteTag")) : nullptr;
	UWidget* StateChip = Tag->WidgetTree ? Tag->WidgetTree->FindWidget(TEXT("StateChip")) : nullptr;

	if (TestNotNull("CriticalBrackets exists", CriticalBrackets)
		&& TestNotNull("GaugeOuterOverlay exists", GaugeOuterOverlay)
		&& TestNotNull("RiposteTag exists", RiposteTag)
		&& TestNotNull("StateChip exists", StateChip))
	{
		// 1. CriticalBrackets MUST NOT live inside GaugeOuterOverlay (frames enemy bounds + 12 px, not the gauge)
		bool bBracketsInsideGauge = false;
		for (UWidget* P = CriticalBrackets->GetParent(); P != nullptr; P = P->GetParent())
		{
			if (P == GaugeOuterOverlay)
			{
				bBracketsInsideGauge = true;
				break;
			}
		}
		TestFalse("CriticalBrackets is NOT inside GaugeOuterOverlay", bBracketsInsideGauge);

		// 2. RiposteTag MUST NOT stack inside the same VBox as StateChip
		TestNotEqual("RiposteTag does not share StateChip's parent VBox",
			static_cast<UWidget*>(RiposteTag->GetParent()),
			static_cast<UWidget*>(StateChip->GetParent()));

		// 3. Both CriticalBrackets and RiposteTag sit in a UCanvasPanel overlay positioned relative to enemy bounds
		UCanvasPanelSlot* BracketsSlot = Cast<UCanvasPanelSlot>(CriticalBrackets->Slot);
		UCanvasPanelSlot* RiposteSlot = Cast<UCanvasPanelSlot>(RiposteTag->Slot);
		if (TestNotNull("CriticalBrackets uses UCanvasPanelSlot", BracketsSlot)
			&& TestNotNull("RiposteTag uses UCanvasPanelSlot", RiposteSlot))
		{
			const FVector2D BPos = BracketsSlot->GetPosition();
			const FVector2D BSize = BracketsSlot->GetSize();
			const FVector2D RPos = RiposteSlot->GetPosition();
			const FVector2D RAlign = RiposteSlot->GetAlignment();
			const float BracketsRight = BPos.X + BSize.X;
			const float BracketsCenterY = BPos.Y + BSize.Y * 0.5f;

			TestTrue("CriticalBrackets sits below the tag anchor over the enemy body (BPos.Y + BSize.Y > 40)",
				BPos.Y + BSize.Y > 40.f && BSize.X >= 48.f && BSize.Y >= 48.f);
			TestTrue("RiposteTag sits to the right of CriticalBrackets",
				RPos.X >= BracketsRight);
			TestTrue("RiposteTag is vertically centred on CriticalBrackets (alignment Y == 0.5 and pos Y == center)",
				FMath::IsNearlyEqual(RAlign.Y, 0.5f, 0.01f)
				&& FMath::IsNearlyEqual(RPos.Y, BracketsCenterY, 2.0f));
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 31. Mordecai.UI.EnemyTag.CriticalWindowParriedBrokenDownAndUnbind (Round 6 #2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_CriticalWindowParriedBrokenDownAndUnbind,
	"Mordecai.UI.EnemyTag.CriticalWindowParriedBrokenDownAndUnbind",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_CriticalWindowParriedBrokenDownAndUnbind::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	AMordecaiEnemyCharacter* Enemy = Env.SpawnEnemy(FVector(500.f, 0.f, 0.f), { MakeStubProfile() });
	UAbilitySystemComponent* ASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	UIndicatorDescriptor* Descriptor = NewObject<UIndicatorDescriptor>(Env.PC);
	if (TestNotNull("Enemy spawned", Enemy) && TestNotNull("ASC present", ASC)
		&& TestNotNull("Tag created", Tag) && TestNotNull("Descriptor created", Descriptor))
	{
		Descriptor->SetDataObject(Enemy);
		IIndicatorWidgetInterface::Execute_BindIndicator(Tag, Descriptor);

		// Initially outside all critical states: both off
		TestFalse("Initially brackets OFF", Tag->IsCriticalBracketsVisible());
		TestFalse("Initially Riposte OFF", Tag->IsRiposteTagVisible());

		// 1. State_Parried -> BOTH on; removed -> BOTH off
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_Parried);
		TestTrue("State_Parried turns brackets ON", Tag->IsCriticalBracketsVisible());
		TestTrue("State_Parried turns Riposte ON", Tag->IsRiposteTagVisible());
		ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_Parried);
		TestFalse("Ending State_Parried turns brackets OFF", Tag->IsCriticalBracketsVisible());
		TestFalse("Ending State_Parried turns Riposte OFF", Tag->IsRiposteTagVisible());

		// 2. State_PostureBroken -> BOTH on; removed -> BOTH off
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_PostureBroken);
		TestTrue("State_PostureBroken turns brackets ON", Tag->IsCriticalBracketsVisible());
		TestTrue("State_PostureBroken turns Riposte ON", Tag->IsRiposteTagVisible());
		ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_PostureBroken);
		TestFalse("Ending State_PostureBroken turns brackets OFF", Tag->IsCriticalBracketsVisible());
		TestFalse("Ending State_PostureBroken turns Riposte OFF", Tag->IsRiposteTagVisible());

		// 3. State_KnockedDown -> BOTH on; Far LOD hides both; Near LOD restores; removed -> BOTH off
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_KnockedDown);
		TestTrue("State_KnockedDown turns brackets ON", Tag->IsCriticalBracketsVisible());
		TestTrue("State_KnockedDown turns Riposte ON", Tag->IsRiposteTagVisible());
		Tag->SetFarLOD(true);
		TestFalse("Far LOD hides brackets during KnockedDown", Tag->IsCriticalBracketsVisible());
		TestFalse("Far LOD hides Riposte during KnockedDown", Tag->IsRiposteTagVisible());
		Tag->SetFarLOD(false);
		TestTrue("Near LOD restores brackets during KnockedDown", Tag->IsCriticalBracketsVisible());
		TestTrue("Near LOD restores Riposte during KnockedDown", Tag->IsRiposteTagVisible());
		ASC->RemoveLooseGameplayTag(MordecaiGameplayTags::State_KnockedDown);
		TestFalse("Ending State_KnockedDown turns brackets OFF", Tag->IsCriticalBracketsVisible());
		TestFalse("Ending State_KnockedDown turns Riposte OFF", Tag->IsRiposteTagVisible());

		// 4. UnbindFromASC collapses both CriticalBrackets and RiposteTag
		ASC->AddLooseGameplayTag(MordecaiGameplayTags::State_PostureBroken);
		TestTrue("PostureBroken active before unbind", Tag->IsCriticalBracketsVisible() && Tag->IsRiposteTagVisible());
		IIndicatorWidgetInterface::Execute_UnbindIndicator(Tag, Descriptor);
		TestFalse("UnbindFromASC collapses CriticalBrackets", Tag->IsCriticalBracketsVisible());
		TestFalse("UnbindFromASC collapses RiposteTag", Tag->IsRiposteTagVisible());
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 32. Mordecai.UI.EnemyTag.GalleryCritColumnRealWidgetAndCaption (Round 6 #1)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_GalleryCritColumnRealWidgetAndCaption,
	"Mordecai.UI.EnemyTag.GalleryCritColumnRealWidgetAndCaption",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_GalleryCritColumnRealWidgetAndCaption::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiTinTallyGalleryWidget* Sheet = NewObject<UMordecaiTinTallyGalleryWidget>(Env.PC);
	if (TestNotNull("EnemyTag gallery sheet created", Sheet))
	{
		Sheet->SetPlayerContext(FLocalPlayerContext(Env.PC));
		Sheet->SetFixtureSelectionForTest(TEXT("EnemyTag"), TEXT("diorama"));
		Sheet->Initialize();
	}
	if (Sheet && Sheet->WidgetTree)
	{
		UMordecaiEnemyIndicatorWidget* CritTag = Sheet->WidgetTree->FindWidget<UMordecaiEnemyIndicatorWidget>(TEXT("ET_Crit"));
		if (TestNotNull("ET_Crit real widget exists", CritTag))
		{
			TestTrue("ET_Crit renders real CriticalBrackets (bShowCritWindow=true)", CritTag->IsCriticalBracketsVisible());
			TestTrue("ET_Crit renders real RiposteTag (bShowCritWindow=true)", CritTag->IsRiposteTagVisible());
		}

		// Hand-drawn stand-in widgets MUST be deleted
		TestNull("Hand-drawn ET_Riposte_Pill stand-in deleted", Sheet->WidgetTree->FindWidget(TEXT("ET_Riposte_Pill")));
		TestNull("Hand-drawn ET_Riposte_LMB stand-in deleted", Sheet->WidgetTree->FindWidget(TEXT("ET_Riposte_LMB")));

		// Caption must say "Posture Broken · 1.5 s" (not stale "1 s")
		TArray<UWidget*> AllWidgets;
		Sheet->WidgetTree->GetAllWidgets(AllWidgets);
		bool bFound15s = false;
		bool bFoundStale1s = false;
		for (UWidget* W : AllWidgets)
		{
			if (const UTextBlock* TB = Cast<UTextBlock>(W))
			{
				const FString Text = TB->GetText().ToString();
				if (Text.Contains(TEXT("Posture Broken")) && Text.Contains(TEXT("1.5 s")))
				{
					bFound15s = true;
				}
				if (Text.Contains(TEXT("Posture Broken")) && Text.Contains(TEXT("1 s")) && !Text.Contains(TEXT("1.5 s")))
				{
					bFoundStale1s = true;
				}
			}
		}
		TestTrue("EnemyTag gallery caption reads 'Posture Broken · 1.5 s'", bFound15s);
		TestFalse("EnemyTag gallery has no stale 'Posture Broken · 1 s' caption", bFoundStale1s);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 33. Mordecai.UI.EnemyTag.BridgeEmitsCriticalGeometry (Round 6 #1, Round 7 W5/W6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_BridgeEmitsCriticalGeometry,
	"Mordecai.UI.EnemyTag.BridgeEmitsCriticalGeometry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_BridgeEmitsCriticalGeometry::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FVector2D ViewportSize(1280.f, 720.f);
	const float Scale = ViewportSize.Y / 1080.f; // 0.666667
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.55f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama, /*bShowCritWindow=*/true);

	const FBox2D PreviewEnemyRel(FVector2D(-45.f, 18.f), FVector2D(45.f, 138.f));
	Tag->SetPreviewEnemyBounds(PreviewEnemyRel);

	// Paint the widget at 720p DPI scale so Slate populates real CachedGeometry for brackets and Riposte.
	TSharedRef<SWidget> SlateRoot = Tag->TakeWidget();
	const FVector2D LocalTagSize(220.f, 140.f);
	const FVector2D TagTopLeftViewport(530.f, 120.f);
	TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(ViewportSize);
	Window->SetContent(SlateRoot);
	Window->Resize(ViewportSize);
	Tag->ForceLayoutPrepass();
	SlateRoot->SlatePrepass(Scale);

	const FGeometry RootGeo = FGeometry::MakeRoot(
		LocalTagSize, FSlateLayoutTransform(Scale, TagTopLeftViewport));
	const FSlateRect CullingRect(0.f, 0.f, ViewportSize.X, ViewportSize.Y);
	FHittestGrid HitTestGrid;
	HitTestGrid.SetHittestArea(CullingRect.GetTopLeft(), CullingRect.GetSize());
	FSlateWindowElementList DrawElements(Window);
	const FPaintArgs PaintArgs(
		nullptr, HitTestGrid, FVector2D::ZeroVector, FApp::GetCurrentTime(), 0.f);
	SlateRoot->Paint(PaintArgs, RootGeo, CullingRect, DrawElements, 0, FWidgetStyle(), true);

	FMordecaiAgentBridgeViewportTransform Transform;
	Transform.bValid = true;
	Transform.AbsolutePosition = FVector2D::ZeroVector;
	Transform.AbsoluteSize = ViewportSize;
	Transform.ViewportSize = FIntPoint(1280, 720);
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeWidgetEntry(Tag, Transform);

	bool bTagColVisible = false;
	TestTrue("Bridge entry emits tag_column_visible=true normally",
		Entry->TryGetBoolField(TEXT("tag_column_visible"), bTagColVisible) && bTagColVisible);

	auto ReadRect = [&](const TCHAR* Field, FVector4& Out) -> bool
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Entry->TryGetArrayField(Field, Arr) || !Arr || Arr->Num() != 4)
		{
			return false;
		}
		Out.X = static_cast<float>((*Arr)[0]->AsNumber());
		Out.Y = static_cast<float>((*Arr)[1]->AsNumber());
		Out.Z = static_cast<float>((*Arr)[2]->AsNumber());
		Out.W = static_cast<float>((*Arr)[3]->AsNumber());
		return Out.Z > 1.f && Out.W > 1.f;
	};

	FVector4 BracketsRect(0.f), RiposteRect(0.f), EnemyBounds(0.f);
	const bool bHasBrackets = ReadRect(TEXT("critical_brackets_rect"), BracketsRect);
	const bool bHasRiposte = ReadRect(TEXT("riposte_rect"), RiposteRect);
	const bool bHasBounds = ReadRect(TEXT("enemy_projected_bounds"), EnemyBounds);
	TestTrue("critical_brackets_rect is a non-null positive [x,y,w,h]", bHasBrackets);
	TestTrue("riposte_rect is a non-null positive [x,y,w,h]", bHasRiposte);
	TestTrue("enemy_projected_bounds is a non-null positive [x,y,w,h]", bHasBounds);

	if (bHasBrackets && bHasBounds)
	{
		const float ExpectedPad = UMordecaiEnemyIndicatorWidget::CriticalBracketsPaddingPx * (ViewportSize.Y / 1080.f);
		const float PadLeft = EnemyBounds.X - BracketsRect.X;
		const float PadTop = EnemyBounds.Y - BracketsRect.Y;
		const float PadRight = (BracketsRect.X + BracketsRect.Z) - (EnemyBounds.X + EnemyBounds.Z);
		const float PadBottom = (BracketsRect.Y + BracketsRect.W) - (EnemyBounds.Y + EnemyBounds.W);
		TestEqual("brackets left padding equals 12 * (vh/1080)", PadLeft, ExpectedPad, 0.5f);
		TestEqual("brackets top padding equals 12 * (vh/1080)", PadTop, ExpectedPad, 0.5f);
		TestEqual("brackets right padding equals 12 * (vh/1080)", PadRight, ExpectedPad, 0.5f);
		TestEqual("brackets bottom padding equals 12 * (vh/1080)", PadBottom, ExpectedPad, 0.5f);
	}
	if (bHasBrackets && bHasRiposte)
	{
		const float BracketsRight = BracketsRect.X + BracketsRect.Z;
		const float BracketsCenterY = BracketsRect.Y + BracketsRect.W * 0.5f;
		const float RiposteCenterY = RiposteRect.Y + RiposteRect.W * 0.5f;
		TestTrue("riposte_rect sits to the right of critical_brackets_rect", RiposteRect.X >= BracketsRight - 0.5f);
		TestTrue("riposte_rect is vertically centred on critical_brackets_rect",
			FMath::Abs(RiposteCenterY - BracketsCenterY) <= 2.0f);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 34. Mordecai.UI.Gallery.AddPatternSetsBrushImageSize (Round 6 #6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Gallery_AddPatternSetsBrushImageSize,
	"Mordecai.UI.Gallery.AddPatternSetsBrushImageSize",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Gallery_AddPatternSetsBrushImageSize::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	UMordecaiTinTallyGalleryWidget* Sheet = NewObject<UMordecaiTinTallyGalleryWidget>(Env.PC);
	if (TestNotNull("HUDLayout gallery sheet created", Sheet))
	{
		Sheet->SetFixtureSelectionForTest(TEXT("HUDLayout"), TEXT("diorama"));
		Sheet->Initialize();
	}
	if (Sheet && Sheet->WidgetTree)
	{
		TArray<UWidget*> AllWidgets;
		Sheet->WidgetTree->GetAllWidgets(AllWidgets);
		int32 CheckedPatterns = 0;
		for (UWidget* W : AllWidgets)
		{
			if (const UImage* Img = Cast<UImage>(W))
			{
				if (Cast<UMaterialInstanceDynamic>(Img->GetBrush().GetResourceObject()))
				{
					if (const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Img->Slot))
					{
						++CheckedPatterns;
						const FVector2D SlotSize = Slot->GetSize();
						const FVector2D BrushSize = Img->GetBrush().ImageSize;
						TestTrue("AddPattern Brush.ImageSize matches canvas slot dimensions",
							FMath::IsNearlyEqual(BrushSize.X, SlotSize.X, 1.0f)
							&& FMath::IsNearlyEqual(BrushSize.Y, SlotSize.Y, 1.0f));
					}
				}
			}
		}
		TestTrue("Found at least one AddPattern image in HUDLayout sheet", CheckedPatterns >= 1);
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 35. Mordecai.UI.PickupLabel.CompactSocketSquareNoGhostInflation (Round 7 W1)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_PickupLabel_CompactSocketSquareNoGhostInflation,
	"Mordecai.UI.PickupLabel.CompactSocketSquareNoGhostInflation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_PickupLabel_CompactSocketSquareNoGhostInflation::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	const FMordecaiUIThemeColors HC = FMordecaiUIThemeColors::MakeHighContrast();
	UMordecaiPickupLabelWidget* Label = Env.MakeWidget<UMordecaiPickupLabelWidget>();

	for (int32 ThemeIdx = 0; ThemeIdx < 2; ++ThemeIdx)
	{
		const EMordecaiUITheme Theme = (ThemeIdx == 0) ? EMordecaiUITheme::Diorama : EMordecaiUITheme::HighContrast;
		const FMordecaiUIThemeColors& Colors = (ThemeIdx == 0) ? Diorama : HC;
		const float InkWidth = (Theme == EMordecaiUITheme::HighContrast) ? 4.f : 3.f;
		Label->ApplyTheme(Theme, Colors);
		Label->ConfigureItem(FText::FromString(TEXT("Upgrade Key")), EMordecaiItemRarity::Blue, false);

		// Far state: compact ink square socket (no 32px GhostImage inflation, full vertical cream frame)
		Label->SetLabelState(EMordecaiPickupLabelState::Far);
		UMordecaiTallyWidget* Socket = Label->GetRaritySocket();
		if (TestNotNull("RaritySocket exists", Socket) && Socket->WidgetTree)
		{
			UImage* Ghost = Socket->WidgetTree->FindWidget<UImage>(TEXT("TallyGhost_0"));
			if (TestNotNull("TallyGhost_0 exists", Ghost))
			{
				TestEqual("Unused TallyGhost_0 is Collapsed so it never inflates socket to 32px",
					Ghost->GetVisibility(), ESlateVisibility::Collapsed);
			}
			const TArray<FSlateBrush>& Frames = Socket->GetBundleFrames();
			if (TestTrue("Socket has 6 frames", Frames.Num() >= 6))
			{
				TestEqual("Far tally badge height is 16px per PickupLabel card", static_cast<double>(Frames[2].ImageSize.Y), 16.0, 0.5);
				TestTrue("Far Blue 2-stroke badge width is thick and compact (9..14px)",
					Frames[2].ImageSize.X >= 9.f && Frames[2].ImageSize.X <= 14.f);
			}
		}

		USizeBox* ChipSizeBox = Label->WidgetTree ? Label->WidgetTree->FindWidget<USizeBox>(TEXT("RarityChipSizeBox")) : nullptr;
		if (TestNotNull("RarityChipSizeBox exists for compact square socket", ChipSizeBox))
		{
			TestTrue("Far RarityChipSizeBox MinDesiredWidth is compact square (20..24px)",
				ChipSizeBox->GetMinDesiredWidth() >= 20.f && ChipSizeBox->GetMinDesiredWidth() <= 24.f);
			TestTrue("Far RarityChipSizeBox MinDesiredHeight is compact square (20..24px)",
				ChipSizeBox->GetMinDesiredHeight() >= 20.f && ChipSizeBox->GetMinDesiredHeight() <= 24.f);
		}
		UBorder* ChipBorder = Label->WidgetTree ? Label->WidgetTree->FindWidget<UBorder>(TEXT("RarityChipBorder")) : nullptr;
		if (TestNotNull("RarityChipBorder exists", ChipBorder))
		{
			TestEqual("RarityChipBorder uses radius 6 per .tt-socket",
				ChipBorder->Background.OutlineSettings.CornerRadii, FVector4(6.f, 6.f, 6.f, 6.f));
		}
		USizeBox* TagHeightBox = Label->WidgetTree ? Label->WidgetTree->FindWidget<USizeBox>(TEXT("TagHeightBox")) : nullptr;
		if (TestNotNull("TagHeightBox exists", TagHeightBox))
		{
			// Enamel interior is 30px (Far) + 2*InkWidth outer ink outline so top/bottom cream frames chip cleanly
			TestEqual("Far TagHeightBox height includes outer ink outline (30 + 2*InkWidth)",
				TagHeightBox->GetHeightOverride(), 30.f + 2.f * InkWidth, 0.5f);
		}

		// Near state: 18px badge, 36 + 2*InkWidth total height
		Label->SetLabelState(EMordecaiPickupLabelState::Near);
		if (Socket)
		{
			const TArray<FSlateBrush>& Frames = Socket->GetBundleFrames();
			if (Frames.Num() >= 6)
			{
				TestEqual("Near tally badge height is 18px per PickupLabel card", static_cast<double>(Frames[2].ImageSize.Y), 18.0, 0.5);
			}
		}
		if (TagHeightBox)
		{
			TestEqual("Near TagHeightBox height includes outer ink outline (36 + 2*InkWidth)",
				TagHeightBox->GetHeightOverride(), 36.f + 2.f * InkWidth, 0.5f);
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 36. Mordecai.UI.EnemyTag.RipostePlainTagAndUnclippedMouseKeycap (Round 7 W2)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_RipostePlainTagAndUnclippedMouseKeycap,
	"Mordecai.UI.EnemyTag.RipostePlainTagAndUnclippedMouseKeycap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_RipostePlainTagAndUnclippedMouseKeycap::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.0f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama, /*bShowCritWindow=*/true);

	UBorder* RiposteTag = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("RiposteTag")) : nullptr;
	if (TestNotNull("RiposteTag exists", RiposteTag))
	{
		TestEqual("RiposteTag uses FixedRadius rounded-rect tag (NOT full-pill HalfHeightRadius)",
			RiposteTag->Background.OutlineSettings.RoundingType.GetValue(), ESlateBrushRoundingType::FixedRadius);
		TestEqual("RiposteTag uses plain tag asymmetric corner radii (4, 10, 10, 4)",
			RiposteTag->Background.OutlineSettings.CornerRadii, FVector4(4.f, 10.f, 10.f, 4.f));
	}

	// Mouse keycap primitive must be a rounded square (radius 8 outer / 6 inner), NOT near-circular (10,10,12,12)
	const FMordecaiUIPrimitiveSpec MouseSpec = FMordecaiUIPrimitiveBuilder::Keycap(
		Diorama, EMordecaiKeycapShape::Mouse, EMordecaiKeycapState::Normal, EMordecaiUITheme::Diorama);
	if (TestTrue("Mouse keycap spec has lip and face layers", MouseSpec.Layers.Num() >= 2))
	{
		TestEqual("Mouse keycap outer frame is a rounded square (radius 8)",
			MouseSpec.Layers[0].Brush.OutlineSettings.CornerRadii, FVector4(8.f, 8.f, 8.f, 8.f));
		TestEqual("Mouse keycap inner face is a rounded square (radius 6)",
			MouseSpec.Layers[1].Brush.OutlineSettings.CornerRadii, FVector4(6.f, 6.f, 6.f, 6.f));
	}

	// RiposteKeycap mouse glyph inside 32x32 RiposteKeyBox must be scaled down / fit without vertical clipping
	UMordecaiKeycapWidget* RiposteKeycap = Tag->WidgetTree
		? Tag->WidgetTree->FindWidget<UMordecaiKeycapWidget>(TEXT("RiposteKeycap")) : nullptr;
	if (TestNotNull("RiposteKeycap exists", RiposteKeycap) && RiposteKeycap->WidgetTree)
	{
		UImage* Glyph = RiposteKeycap->WidgetTree->FindWidget<UImage>(TEXT("KeycapGlyph"));
		if (TestNotNull("KeycapGlyph exists", Glyph))
		{
			UScaleBox* GlyphScale = Cast<UScaleBox>(Glyph->GetParent());
			TestNotNull("KeycapGlyph is wrapped in UScaleBox so 32x32 RiposteKeyBox never clips mouse glyph", GlyphScale);
			if (GlyphScale)
			{
				TestEqual("GlyphScale uses ScaleToFit", GlyphScale->GetStretch(), EStretch::ScaleToFit);
				TestEqual("GlyphScale uses DownOnly so 40px caps stay 1:1", GlyphScale->GetStretchDirection(), EStretchDirection::DownOnly);
			}
		}
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 37. Mordecai.UI.EnemyTag.GaugeLaneLipOutlinesAndMonospaceMultiplier (Round 7 W3/W4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_GaugeLaneLipOutlinesAndMonospaceMultiplier,
	"Mordecai.UI.EnemyTag.GaugeLaneLipOutlinesAndMonospaceMultiplier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_GaugeLaneLipOutlinesAndMonospaceMultiplier::RunTest(const FString& Parameters)
{
	using namespace MordecaiWorldUITestHelpers;

	FRecoveryControlledTestEnv Env;
	if (!TestTrue("controlled world setup", Env.SetupWithController()))
	{
		Env.TeardownWithController();
		return true;
	}

	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	UMordecaiEnemyIndicatorWidget* Tag = Env.MakeWidget<UMordecaiEnemyIndicatorWidget>();
	Tag->ConfigurePreviewState(
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.0f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama, /*bShowCritWindow=*/true);

	// W3: GaugeWellBorder is Ink gap; HealthLaneBorder & PostureLaneBorder have Well fill + Lip outlines
	UBorder* GaugeWell = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("GaugeWellBorder")) : nullptr;
	UBorder* HealthLane = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("HealthLaneBorder")) : nullptr;
	UBorder* PostureLane = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UBorder>(TEXT("PostureLaneBorder")) : nullptr;
	if (TestNotNull("GaugeWellBorder exists", GaugeWell))
	{
		TestTrue("GaugeWellBorder uses Ink fill between lanes",
			GaugeWell->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Ink, 0.02f));
	}
	if (TestNotNull("HealthLaneBorder exists (W3 inner well/lip outline)", HealthLane))
	{
		TestTrue("HealthLaneBorder fill is Well",
			HealthLane->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Well, 0.02f));
		TestTrue("HealthLaneBorder outline is Lip",
			HealthLane->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(Diorama.Lip, 0.02f));
		TestEqual("HealthLaneBorder outline width is 2px",
			HealthLane->Background.OutlineSettings.Width, 2.f, 0.05f);
	}
	if (TestNotNull("PostureLaneBorder exists (W3 inner well/lip outline)", PostureLane))
	{
		TestTrue("PostureLaneBorder fill is Well",
			PostureLane->Background.TintColor.GetSpecifiedColor().Equals(Diorama.Well, 0.02f));
		TestTrue("PostureLaneBorder outline is Lip",
			PostureLane->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(Diorama.Lip, 0.02f));
		TestEqual("PostureLaneBorder outline width is 1px",
			PostureLane->Background.OutlineSettings.Width, 1.f, 0.05f);
	}

	// W4: Broken / Down multiplier ("×1.5", "×2.0") uses monospace font (num_s)
	UTextBlock* StateText = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UTextBlock>(TEXT("StateText")) : nullptr;
	UTextBlock* MultText = Tag->WidgetTree ? Tag->WidgetTree->FindWidget<UTextBlock>(TEXT("StateMultiplierText")) : nullptr;
	if (TestNotNull("StateText exists", StateText) && TestNotNull("StateMultiplierText exists (W4 monospace multiplier)", MultText))
	{
		TestEqual("Broken StateText is 'Broken'", StateText->GetText().ToString(), FString(TEXT("Broken")));
		TestEqual("Broken StateMultiplierText is '×1.5'", MultText->GetText().ToString(), FString(TEXT("\u00D71.5")));

		UTextBlock* RefMono = Tag->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RefMonoProbe"));
		MordecaiUITypography::Apply(RefMono, TEXT("num_s"));
		TestEqual("StateMultiplierText uses num_s monospace font object",
			MultText->GetFont().FontObject.Get(), RefMono->GetFont().FontObject.Get());
		TestNotEqual("StateMultiplierText font differs from ui_label sans font",
			MultText->GetFont().FontObject.Get(), StateText->GetFont().FontObject.Get());

		Tag->ConfigurePreviewState(
			EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
			0.40f, 0.40f, 0.0f, /*bBroken=*/false, /*bKnockedDown=*/true,
			{}, /*bFar=*/false, EMordecaiUITheme::Diorama, /*bShowCritWindow=*/true);
		TestEqual("Down StateText is 'Down'", StateText->GetText().ToString(), FString(TEXT("Down")));
		TestEqual("Down StateMultiplierText is '×2.0'", MultText->GetText().ToString(), FString(TEXT("\u00D72.0")));
	}

	Env.TeardownWithController();
	return true;
}

// ===========================================================================
// 38. Mordecai.UI.EnemyTag.CritPaddingExactAndMarketingCritWindowOnly (Round 7 W5/W6)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_EnemyTag_CritPaddingExactAndMarketingCritWindowOnly,
	"Mordecai.UI.EnemyTag.CritPaddingExactAndMarketingCritWindowOnly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_EnemyTag_CritPaddingExactAndMarketingCritWindowOnly::RunTest(const FString& Parameters)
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
		EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
		0.40f, 0.40f, 0.0f, /*bBroken=*/true, /*bKnockedDown=*/false,
		{}, /*bFar=*/false, EMordecaiUITheme::Diorama, /*bShowCritWindow=*/true);

	// W5: exact +12 design px padding per side in design space
	const FBox2D Bounds(FVector2D(-40.f, 20.f), FVector2D(40.f, 140.f));
	Tag->SetPreviewEnemyBounds(Bounds);
	if (UWidget* Brackets = Tag->GetCriticalBracketsWidget())
	{
		if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Brackets->Slot))
		{
			const FVector2D Pos = Slot->GetPosition();
			const FVector2D Size = Slot->GetSize();
			TestEqual("Design-space bracket left = Bounds.Min.X - 12", Pos.X, Bounds.Min.X - 12.0, 0.01);
			TestEqual("Design-space bracket top = Bounds.Min.Y - 12", Pos.Y, Bounds.Min.Y - 12.0, 0.01);
			TestEqual("Design-space bracket width = Bounds.W + 24", Size.X, Bounds.GetSize().X + 24.0, 0.01);
			TestEqual("Design-space bracket height = Bounds.H + 24", Size.Y, Bounds.GetSize().Y + 24.0, 0.01);
		}
	}

	// W5: scaled padding helper matches 12 * (vh / 1080)
	TestEqual("ComputeScaledCriticalBracketsPaddingPx(1080) == 12",
		UMordecaiEnemyIndicatorWidget::ComputeScaledCriticalBracketsPaddingPx(1080.f), 12.f, 0.01f);
	TestEqual("ComputeScaledCriticalBracketsPaddingPx(720) == 8",
		UMordecaiEnemyIndicatorWidget::ComputeScaledCriticalBracketsPaddingPx(720.f), 8.f, 0.01f);

	// W6: SetMarketingCritWindowOnly(true) collapses TagColumn, sets tag_column_visible=false, and emits Riposte only
	Tag->SetMarketingCritWindowOnly(true);
	const FVector2D ViewportSize(1280.f, 720.f);
	TSharedRef<SWidget> SlateRoot = Tag->TakeWidget();
	TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(ViewportSize);
	Window->SetContent(SlateRoot);
	Window->Resize(ViewportSize);
	Tag->ForceLayoutPrepass();
	SlateRoot->SlatePrepass(1.f);
	const FGeometry RootGeo = FGeometry::MakeRoot(FVector2D(220.f, 140.f), FSlateLayoutTransform(1.f, FVector2D(400.f, 200.f)));
	const FSlateRect CullingRect(0.f, 0.f, ViewportSize.X, ViewportSize.Y);
	FHittestGrid HitTestGrid;
	HitTestGrid.SetHittestArea(CullingRect.GetTopLeft(), CullingRect.GetSize());
	FSlateWindowElementList DrawElements(Window);
	const FPaintArgs PaintArgs(nullptr, HitTestGrid, FVector2D::ZeroVector, FApp::GetCurrentTime(), 0.f);
	SlateRoot->Paint(PaintArgs, RootGeo, CullingRect, DrawElements, 0, FWidgetStyle(), true);

	FMordecaiAgentBridgeViewportTransform Transform;
	Transform.bValid = true;
	Transform.AbsolutePosition = FVector2D::ZeroVector;
	Transform.AbsoluteSize = ViewportSize;
	Transform.ViewportSize = FIntPoint(1280, 720);
	const TSharedRef<FJsonObject> Entry = MordecaiAgentBridge::State::MakeWidgetEntry(Tag, Transform);

	bool bTagColVis = true;
	TestTrue("MarketingCritWindowOnly emits tag_column_visible=false",
		Entry->TryGetBoolField(TEXT("tag_column_visible"), bTagColVis) && !bTagColVis);
	bool bBracketsVis = false;
	TestTrue("MarketingCritWindowOnly keeps critical_brackets_visible=true",
		Entry->TryGetBoolField(TEXT("critical_brackets_visible"), bBracketsVis) && bBracketsVis);
	const TArray<TSharedPtr<FJsonValue>>* Texts = nullptr;
	if (TestTrue("Entry has texts array", Entry->TryGetArrayField(TEXT("texts"), Texts) && Texts))
	{
		bool bSawRiposte = false;
		for (const TSharedPtr<FJsonValue>& Val : *Texts)
		{
			const FString S = Val->AsString();
			if (S == TEXT("Riposte"))
			{
				bSawRiposte = true;
			}
			else
			{
				TestFalse(*FString::Printf(TEXT("MarketingCritWindowOnly leaked non-Riposte text '%s'"), *S), true);
			}
		}
		TestTrue("MarketingCritWindowOnly includes 'Riposte'", bSawRiposte);
	}

	Env.TeardownWithController();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
