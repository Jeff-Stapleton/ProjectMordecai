// Project Mordecai — Tin Tally World Labels Tests (US-110)
// NullRHI-compatible headless tests covering AC-110.1 through AC-110.7:
//   1. Mordecai.UI.EnemyTag.ReviveRefreshesValues
//   2. Mordecai.UI.DamageNumber.PoolCapAndFormatting
//   3. Mordecai.UI.PickupLabel.FocusAndFacing
//   4. Mordecai.UI.WorldLabels.GallerySheetsRegistered

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/Playtest/MordecaiAgentBridgeState.h"
#include "Mordecai/UI/MordecaiCombatHUDWidget.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorComponent.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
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
	if (DamagePopCanvas && InitialPoolWidgets.Num() == 20)
	{
		TestEqual("DamagePopCanvas child count remains 20 after 30 hits", DamagePopCanvas->GetChildrenCount(), 20);
		bool bSameInstances = true;
		for (int32 i = 0; i < 20; ++i)
		{
			if (DamagePopCanvas->GetChildAt(i) != InitialPoolWidgets[i])
			{
				bSameInstances = false;
				break;
			}
		}
		TestTrue("No damage pop widget was constructed or replaced per hit", bSameInstances);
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

	// AC-110.6: Bridge actors[].text_labels reads the widget NameText (and NOT actors[].widgets)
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
		TestEqualSensitive("text_labels text matches GetItemDisplayName()",
			JsonString(LabelObj, TEXT("text")), Pickup->GetItemDisplayName().ToString());
		TestEqual("Screen-space NameTag facing is 1.0", JsonNumber(LabelObj, TEXT("facing")), 1.0, 0.001);
		TestEqual("Screen-space NameTag upright is 1.0", JsonNumber(LabelObj, TEXT("upright")), 1.0, 0.001);
	}

	// Without camera view, facing/upright remain null
	const TSharedRef<FJsonObject> NoViewEntry = MordecaiAgentBridge::State::MakeActorEntry(Pickup, &Origin, nullptr);
	const TArray<TSharedPtr<FJsonValue>> NoViewLabels = JsonArray(NoViewEntry, TEXT("text_labels"));
	if (NoViewLabels.Num() == 1)
	{
		const TSharedPtr<FJsonObject> LabelObj = NoViewLabels[0]->AsObject();
		TestTrue("facing is null without camera view", JsonIsNull(LabelObj, TEXT("facing")));
		TestTrue("upright is null without camera view", JsonIsNull(LabelObj, TEXT("upright")));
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

#endif // WITH_DEV_AUTOMATION_TESTS
