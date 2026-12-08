// Project Mordecai — Tin Tally Device-Aware Keycap Tests (US-104)

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Mordecai/Items/MordecaiItemDefinition.h"
#include "Mordecai/Items/MordecaiItemPickup.h"
#include "Mordecai/Items/MordecaiItemTypes.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/UI/MordecaiCombatHUDWidget.h"
#include "Mordecai/UI/MordecaiEquippedWeaponWidget.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
#include "Mordecai/UI/MordecaiSpellCooldownWidget.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Tests/Recovery/MordecaiRecoveryTestEnv.h"

namespace MordecaiKeycapTestHelpers
{
	template <typename TWidget>
	TWidget* Find(UUserWidget* Owner, FName Name)
	{
		return Owner && Owner->WidgetTree
			? Cast<TWidget>(Owner->WidgetTree->FindWidget(Name))
			: nullptr;
	}

	const FMordecaiUIPrimitiveLayer* FindLayer(const FMordecaiUIPrimitiveSpec& Spec, FName Name)
	{
		for (const FMordecaiUIPrimitiveLayer& Layer : Spec.Layers)
		{
			if (Layer.Name == Name)
			{
				return &Layer;
			}
		}
		return nullptr;
	}

	bool HasDashedLayer(const FMordecaiUIPrimitiveSpec& Spec)
	{
		for (const FMordecaiUIPrimitiveLayer& Layer : Spec.Layers)
		{
			if (Layer.Name.ToString().StartsWith(TEXT("Dash")))
			{
				return true;
			}
		}
		return false;
	}
}

// ===========================================================================
// 1. Mordecai.UI.Keycap.DeviceFamilyAndState (AC-104.2, AC-104.3, AC-104.4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Keycap_DeviceFamilyAndState,
	"Mordecai.UI.Keycap.DeviceFamilyAndState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Keycap_DeviceFamilyAndState::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiKeycapTestHelpers;

	FRecoveryControlledTestEnv Env;
	bool bPlayerAdded = false;
	UGameViewportClient* ViewportClient = nullptr;
	ON_SCOPE_EXIT
	{
		if (bPlayerAdded && Env.LocalPlayer)
		{
			Env.LocalPlayer->PlayerRemoved();
		}
		if (Env.World && GEngine)
		{
			if (FWorldContext* Context = GEngine->GetWorldContextFromWorld(Env.World))
			{
				if (Context->GameViewport == ViewportClient)
				{
					Context->GameViewport = nullptr;
				}
			}
		}
		Env.TeardownWithController();
	};
	if (!TestTrue("controlled player world", Env.SetupWithController()))
	{
		return true;
	}
	ViewportClient = NewObject<UGameViewportClient>(GEngine);
	if (FWorldContext* Context = GEngine->GetWorldContextFromWorld(Env.World))
	{
		ViewportClient->Init(*Context, nullptr, false);
		Context->GameViewport = ViewportClient;
	}
	Env.LocalPlayer->PlayerAdded(ViewportClient, FPlatformMisc::GetPlatformUserForUserIndex(0));
	bPlayerAdded = true;

	UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(Env.LocalPlayer);
	if (!TestNotNull("CommonInputSubsystem exists for LocalPlayer", CommonInput))
	{
		return true;
	}

	// Start in Keyboard/Mouse
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

	// 1) Reactive subscription & device-family switching across KBM, Xbox (XSX), PlayStation (PS5)
	UMordecaiKeycapWidget* InteractCap = Env.MakeWidget<UMordecaiKeycapWidget>();
	InteractCap->SetAction(EMordecaiKeycapAction::Interact);
	TSharedRef<SWidget> InteractSlate = InteractCap->TakeWidget();

	TestTrue("keycap subscribes to CommonInputSubsystem (no polling)", InteractCap->IsSubscribedToCommonInput());
	TestEqual("initial device family is KeyboardMouse",
		InteractCap->GetActiveDeviceFamily(), EMordecaiKeycapDeviceFamily::KeyboardMouse);
	TestEqual("KBM Interact key is F", InteractCap->GetActiveKey(), EKeys::F);
	TestEqual("KBM Interact shape is Square", InteractCap->GetActiveShape(), EMordecaiKeycapShape::Square);
	TestEqual("KBM Interact state is Normal", InteractCap->GetEffectiveState(), EMordecaiKeycapState::Normal);
	TestEqual("KBM Interact display text is F", InteractCap->GetDisplayText().ToString(), FString(TEXT("F")));
	TestFalse("KBM letter key has no stock texture brush (renders Mono label)", InteractCap->HasStockGlyphBrush());

	// Switch to Gamepad (Xbox XSX)
	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	TestEqual("Xbox switch updates device family", InteractCap->GetActiveDeviceFamily(), EMordecaiKeycapDeviceFamily::Xbox);
	TestEqual("Xbox Interact key is Gamepad_FaceButton_Left", InteractCap->GetActiveKey(), EKeys::Gamepad_FaceButton_Left);
	TestEqual("Xbox Interact shape is Round", InteractCap->GetActiveShape(), EMordecaiKeycapShape::Round);
	TestTrue("Xbox Interact uses stock CommonInput glyph brush", InteractCap->HasStockGlyphBrush());
	TestTrue("Xbox Interact glyph path is stock T_XB1_X",
		InteractCap->GetGlyphAssetPath().Contains(TEXT("T_XB1_X")));

	// Switch to PlayStation (PS5)
	CommonInput->SetGamepadInputType(TEXT("PS5"));
	TestEqual("PS5 switch updates device family", InteractCap->GetActiveDeviceFamily(), EMordecaiKeycapDeviceFamily::PlayStation);
	TestTrue("PS5 Interact uses stock CommonInput glyph brush", InteractCap->HasStockGlyphBrush());
	TestTrue("PS5 Interact glyph path is stock T_PS4_Square",
		InteractCap->GetGlyphAssetPath().Contains(TEXT("T_PS4_Square")));

	// Mouse button resolves Mouse shape + stock Mouse1_T brush on KBM
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	UMordecaiKeycapWidget* AttackCap = Env.MakeWidget<UMordecaiKeycapWidget>();
	AttackCap->SetAction(EMordecaiKeycapAction::LightAttack);
	TSharedRef<SWidget> AttackSlate = AttackCap->TakeWidget();
	TestEqual("KBM LightAttack shape is Mouse", AttackCap->GetActiveShape(), EMordecaiKeycapShape::Mouse);
	TestTrue("KBM LightAttack uses stock Mouse1_T brush",
		AttackCap->HasStockGlyphBrush() && AttackCap->GetGlyphAssetPath().Contains(TEXT("Mouse1_T")));

	// D-Pad action resolves DPad shape + stock DPad brush on Xbox and PlayStation
	UMordecaiKeycapWidget* Spell4Cap = Env.MakeWidget<UMordecaiKeycapWidget>();
	Spell4Cap->SetAction(EMordecaiKeycapAction::Spell4);
	TSharedRef<SWidget> Spell4Slate = Spell4Cap->TakeWidget();
	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	TestEqual("Xbox Spell4 shape is DPad", Spell4Cap->GetActiveShape(), EMordecaiKeycapShape::DPad);
	TestTrue("Xbox Spell4 uses stock T_XB1_DPad_Up",
		Spell4Cap->HasStockGlyphBrush() && Spell4Cap->GetGlyphAssetPath().Contains(TEXT("T_XB1_DPad_Up")));
	CommonInput->SetGamepadInputType(TEXT("PS5"));
	TestTrue("PS5 Spell4 uses stock T_PS4_DPad_Up",
		Spell4Cap->HasStockGlyphBrush() && Spell4Cap->GetGlyphAssetPath().Contains(TEXT("T_PS4_DPad_Up")));

	// 2) Primitive states (Normal, Pressed, Disabled, Unbound) across both themes
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	const FMordecaiUIThemeColors HighContrast = FMordecaiUIThemeColors::MakeHighContrast();
	for (const TPair<EMordecaiUITheme, FMordecaiUIThemeColors>& ThemePair : {
		TPair<EMordecaiUITheme, FMordecaiUIThemeColors>(EMordecaiUITheme::Diorama, Diorama),
		TPair<EMordecaiUITheme, FMordecaiUIThemeColors>(EMordecaiUITheme::HighContrast, HighContrast) })
	{
		const FMordecaiUIPrimitiveSpec Normal = FMordecaiUIPrimitiveBuilder::Keycap(
			ThemePair.Value, EMordecaiKeycapShape::Square, EMordecaiKeycapState::Normal, ThemePair.Key);
		const FMordecaiUIPrimitiveSpec Pressed = FMordecaiUIPrimitiveBuilder::Keycap(
			ThemePair.Value, EMordecaiKeycapShape::Square, EMordecaiKeycapState::Pressed, ThemePair.Key);
		const FMordecaiUIPrimitiveSpec Disabled = FMordecaiUIPrimitiveBuilder::Keycap(
			ThemePair.Value, EMordecaiKeycapShape::Square, EMordecaiKeycapState::Disabled, ThemePair.Key);
		const FMordecaiUIPrimitiveSpec Unbound = FMordecaiUIPrimitiveBuilder::Keycap(
			ThemePair.Value, EMordecaiKeycapShape::Square, EMordecaiKeycapState::Unbound, ThemePair.Key);

		const FMordecaiUIPrimitiveLayer* NormalFace = FindLayer(Normal, TEXT("Face"));
		const FMordecaiUIPrimitiveLayer* PressedFace = FindLayer(Pressed, TEXT("Face"));
		const FMordecaiUIPrimitiveLayer* DisabledFace = FindLayer(Disabled, TEXT("Face"));
		TestTrue("Pressed drops keycap face down and shrinks bottom lip",
			NormalFace && PressedFace
			&& PressedFace->Padding.Top > NormalFace->Padding.Top
			&& PressedFace->Padding.Bottom < NormalFace->Padding.Bottom);
		TestTrue("Disabled face tint differs from Normal enamel",
			NormalFace && DisabledFace
			&& !DisabledFace->Brush.TintColor.GetSpecifiedColor().Equals(
				NormalFace->Brush.TintColor.GetSpecifiedColor()));
		TestTrue("Unbound uses dashed outline layers", HasDashedLayer(Unbound));
	}

	// 3) AC-104.4 + Decision #5: PickupPrompt separates keycap and label, swaps Inventory <-> Menu on gamepad
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	TestEqual("MakePromptText omits [F] prefix",
		UMordecaiPickupPromptWidget::MakePromptText(FText::FromString(TEXT("Iron Ore"))).ToString(),
		FString(TEXT("Pick up Iron Ore")));
	TestEqual("GetInventoryHintText omits [I] prefix",
		UMordecaiPickupPromptWidget::GetInventoryHintText().ToString(),
		FString(TEXT("Inventory")));

	UMordecaiPickupPromptWidget* Prompt = Env.MakeWidget<UMordecaiPickupPromptWidget>();
	TSharedRef<SWidget> PromptSlate = Prompt->TakeWidget();
	UMordecaiKeycapWidget* PromptInteractKey = Find<UMordecaiKeycapWidget>(Prompt, TEXT("InteractKey"));
	UMordecaiKeycapWidget* PromptHintKey = Find<UMordecaiKeycapWidget>(Prompt, TEXT("HintKey"));
	UTextBlock* PromptHintText = Find<UTextBlock>(Prompt, TEXT("InventoryHintText"));

	TestNotNull("PickupPrompt InteractKey is a live UMordecaiKeycapWidget", PromptInteractKey);
	TestNotNull("PickupPrompt HintKey is a live UMordecaiKeycapWidget", PromptHintKey);
	TestEqual("KBM HintText is Inventory", PromptHintText ? PromptHintText->GetText().ToString() : FString(), FString(TEXT("Inventory")));
	TestEqual("KBM HintKey is I", PromptHintKey ? PromptHintKey->GetActiveKey() : FKey(), EKeys::I);

	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	TestEqual("Gamepad HintText switches to Menu (never Inventory)",
		PromptHintText ? PromptHintText->GetText().ToString() : FString(), FString(TEXT("Menu")));
	TestEqual("Gamepad HintKey switches to Gamepad_Special_Right (Start/Menu)",
		PromptHintKey ? PromptHintKey->GetActiveKey() : FKey(), EKeys::Gamepad_Special_Right);
	TestTrue("Gamepad HintKey uses stock T_XB1_Menu",
		PromptHintKey && PromptHintKey->GetGlyphAssetPath().Contains(TEXT("T_XB1_Menu")));
	TestTrue("Gamepad InteractKey uses stock T_XB1_X",
		PromptInteractKey && PromptInteractKey->GetGlyphAssetPath().Contains(TEXT("T_XB1_X")));

	CommonInput->SetGamepadInputType(TEXT("PS5"));
	TestEqual("PS5 HintText stays Menu",
		PromptHintText ? PromptHintText->GetText().ToString() : FString(), FString(TEXT("Menu")));
	TestTrue("PS5 HintKey uses stock T_PS4_Options",
		PromptHintKey && PromptHintKey->GetGlyphAssetPath().Contains(TEXT("T_PS4_Options")));

	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	TestEqual("Returning to KBM restores HintText to Inventory",
		PromptHintText ? PromptHintText->GetText().ToString() : FString(), FString(TEXT("Inventory")));
	TestEqual("Returning to KBM restores HintKey to I",
		PromptHintKey ? PromptHintKey->GetActiveKey() : FKey(), EKeys::I);

	return true;
}

// ===========================================================================
// 2. Mordecai.UI.Keycap.UnboundNeverAdvertised (AC-104.3, Decision #4)
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMordecai_UI_Keycap_UnboundNeverAdvertised,
	"Mordecai.UI.Keycap.UnboundNeverAdvertised",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMordecai_UI_Keycap_UnboundNeverAdvertised::RunTest(const FString& Parameters)
{
	using namespace MordecaiRecoveryTest;
	using namespace MordecaiKeycapTestHelpers;

	FRecoveryControlledTestEnv Env;
	bool bPlayerAdded = false;
	UGameViewportClient* ViewportClient = nullptr;
	ON_SCOPE_EXIT
	{
		if (bPlayerAdded && Env.LocalPlayer)
		{
			Env.LocalPlayer->PlayerRemoved();
		}
		if (Env.World && GEngine)
		{
			if (FWorldContext* Context = GEngine->GetWorldContextFromWorld(Env.World))
			{
				if (Context->GameViewport == ViewportClient)
				{
					Context->GameViewport = nullptr;
				}
			}
		}
		Env.TeardownWithController();
	};
	if (!TestTrue("controlled player world", Env.SetupWithController()))
	{
		return true;
	}
	ViewportClient = NewObject<UGameViewportClient>(GEngine);
	if (FWorldContext* Context = GEngine->GetWorldContextFromWorld(Env.World))
	{
		ViewportClient->Init(*Context, nullptr, false);
		Context->GameViewport = ViewportClient;
	}
	Env.LocalPlayer->PlayerAdded(ViewportClient, FPlatformMisc::GetPlatformUserForUserIndex(0));
	bPlayerAdded = true;

	UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(Env.LocalPlayer);
	if (!TestNotNull("CommonInputSubsystem exists for LocalPlayer", CommonInput))
	{
		return true;
	}

	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

	// Direct Spell3 (Stone Skin: R on KBM, UNBOUND on gamepad per Decision #4)
	UMordecaiKeycapWidget* StoneSkinCap = Env.MakeWidget<UMordecaiKeycapWidget>();
	StoneSkinCap->SetAction(EMordecaiKeycapAction::Spell3);
	TSharedRef<SWidget> StoneSkinSlate = StoneSkinCap->TakeWidget();

	TestTrue("Stone Skin is bound on KBM", StoneSkinCap->IsBoundForActiveDevice());
	TestEqual("Stone Skin KBM key is R", StoneSkinCap->GetActiveKey(), EKeys::R);
	TestEqual("Stone Skin KBM state is Normal", StoneSkinCap->GetEffectiveState(), EMordecaiKeycapState::Normal);

	for (const FName GamepadName : { FName(TEXT("XSX")), FName(TEXT("PS5")) })
	{
		CommonInput->SetGamepadInputType(GamepadName);
		CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
		StoneSkinCap->SetVisualState(EMordecaiKeycapState::Normal);

		TestFalse(*FString::Printf(TEXT("Stone Skin is unbound on %s"), *GamepadName.ToString()),
			StoneSkinCap->IsBoundForActiveDevice());
		TestEqual(*FString::Printf(TEXT("Stone Skin effective state is Unbound on %s"), *GamepadName.ToString()),
			StoneSkinCap->GetEffectiveState(), EMordecaiKeycapState::Unbound);
		TestTrue(*FString::Printf(TEXT("Stone Skin never invents display text on %s"), *GamepadName.ToString()),
			StoneSkinCap->GetDisplayText().IsEmpty());
		TestTrue(*FString::Printf(TEXT("Stone Skin never invents a glyph asset on %s"), *GamepadName.ToString()),
			StoneSkinCap->GetGlyphAssetPath().IsEmpty());
		TestFalse(*FString::Printf(TEXT("Stone Skin has no stock glyph brush on %s"), *GamepadName.ToString()),
			StoneSkinCap->HasStockGlyphBrush());

		// Even Pressed state cannot advertise an unbound action as usable
		StoneSkinCap->SetVisualState(EMordecaiKeycapState::Pressed);
		TestEqual(*FString::Printf(TEXT("Pressed cannot override Unbound on %s"), *GamepadName.ToString()),
			StoneSkinCap->GetEffectiveState(), EMordecaiKeycapState::Unbound);
	}

	// HUD spell slots match MordecaiHeroComponent exactly: LB=Q, RB=E, R=Unbound, D-pad Up=1
	CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
	UMordecaiCombatHUDWidget* HUD = Env.MakeWidget<UMordecaiCombatHUDWidget>();
	TSharedRef<SWidget> HUDSlate = HUD->TakeWidget();

	UMordecaiSpellCooldownWidget* SlotA = Find<UMordecaiSpellCooldownWidget>(HUD, TEXT("SpellCooldownA"));
	UMordecaiSpellCooldownWidget* SlotB = Find<UMordecaiSpellCooldownWidget>(HUD, TEXT("SpellCooldownB"));
	UMordecaiSpellCooldownWidget* SlotC = Find<UMordecaiSpellCooldownWidget>(HUD, TEXT("SpellCooldownC"));
	UMordecaiSpellCooldownWidget* SlotD = Find<UMordecaiSpellCooldownWidget>(HUD, TEXT("SpellCooldownD"));
	UMordecaiKeycapWidget* CapA = Find<UMordecaiKeycapWidget>(SlotA, TEXT("SlotKeycap"));
	UMordecaiKeycapWidget* CapB = Find<UMordecaiKeycapWidget>(SlotB, TEXT("SlotKeycap"));
	UMordecaiKeycapWidget* CapC = Find<UMordecaiKeycapWidget>(SlotC, TEXT("SlotKeycap"));
	UMordecaiKeycapWidget* CapD = Find<UMordecaiKeycapWidget>(SlotD, TEXT("SlotKeycap"));

	if (TestNotNull("SpellCooldownA owns SlotKeycap", CapA)
		&& TestNotNull("SpellCooldownB owns SlotKeycap", CapB)
		&& TestNotNull("SpellCooldownC owns SlotKeycap", CapC)
		&& TestNotNull("SpellCooldownD owns SlotKeycap", CapD))
	{
		CommonInput->SetGamepadInputType(TEXT("XSX"));
		CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
		TestEqual("Xbox SlotA is LB", CapA->GetActiveKey(), EKeys::Gamepad_LeftShoulder);
		TestEqual("Xbox SlotB is RB", CapB->GetActiveKey(), EKeys::Gamepad_RightShoulder);
		TestEqual("Xbox SlotC (Stone Skin) is Unbound", CapC->GetEffectiveState(), EMordecaiKeycapState::Unbound);
		TestFalse("Xbox SlotC is not bound", CapC->IsBoundForActiveDevice());
		TestEqual("Xbox SlotD is D-pad Up", CapD->GetActiveKey(), EKeys::Gamepad_DPad_Up);

		CommonInput->SetGamepadInputType(TEXT("PS5"));
		TestTrue("PS5 SlotA uses T_PS4_L1", CapA->GetGlyphAssetPath().Contains(TEXT("T_PS4_L1")));
		TestTrue("PS5 SlotB uses T_PS4_R1", CapB->GetGlyphAssetPath().Contains(TEXT("T_PS4_R1")));
		TestEqual("PS5 SlotC (Stone Skin) is Unbound", CapC->GetEffectiveState(), EMordecaiKeycapState::Unbound);
		TestTrue("PS5 SlotD uses T_PS4_DPad_Up", CapD->GetGlyphAssetPath().Contains(TEXT("T_PS4_DPad_Up")));
	}

	// Direct Inventory action on gamepad is Unbound (PickupPrompt maps hint to Pause/Menu instead)
	UMordecaiKeycapWidget* DirectInvCap = Env.MakeWidget<UMordecaiKeycapWidget>();
	DirectInvCap->SetAction(EMordecaiKeycapAction::Inventory);
	TSharedRef<SWidget> DirectInvSlate = DirectInvCap->TakeWidget();
	CommonInput->SetGamepadInputType(TEXT("XSX"));
	CommonInput->SetCurrentInputType(ECommonInputType::Gamepad);
	TestFalse("Direct Inventory action is unbound on gamepad", DirectInvCap->IsBoundForActiveDevice());
	TestEqual("Direct Inventory action shows Unbound on gamepad",
		DirectInvCap->GetEffectiveState(), EMordecaiKeycapState::Unbound);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
