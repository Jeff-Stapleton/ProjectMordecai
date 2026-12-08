"""Tier 2 PIE smoke test for US-104 Tin Tally Device-aware Keycaps.

Verifies:
1. Stock CommonInput controller data assets load for KBM, Xbox (XSX), and PlayStation (PS5).
2. Live UMordecaiKeycapWidget instances are mounted across the Combat HUD (InteractKey, HintKey,
   SpellCooldownA..D SlotKeycap, EquippedWeapon SwapKeycapWidget).
3. [LOGIC] Switching UCommonInputSubsystem between MouseAndKeyboard, Gamepad (XSX), Gamepad (PS5),
   and back to MouseAndKeyboard reactively updates every registered HUD keycap, swaps the
   Inventory hint label between "Inventory" and "Menu", and shows Stone Skin (Spell C) as Unbound
   on gamepad without advertising a usable cap.
"""

import unreal


def get_pie_world():
    subsys = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = subsys.get_game_world()
    if world:
        return world
    for ctx in unreal.SystemLibrary.get_world_contexts():
        w = ctx.get_world()
        if w and str(w.get_name()).startswith("UEDPIE"):
            return w
    return None


def main():
    world = get_pie_world()
    if not world:
        print("FAIL: No PIE world found! Start PIE first.")
        raise RuntimeError("No PIE world found")

    results = []

    def check(name, condition, detail=""):
        status = "PASS" if condition else "FAIL"
        msg = f"{status}: {name}"
        if detail:
            msg += f" ({detail})"
        print(msg)
        results.append((name, condition, detail))

    def logic(name, condition, detail=""):
        status = "PASS" if condition else "FAIL"
        msg = f"{status} [LOGIC]: {name}"
        if detail:
            msg += f" ({detail})"
        print(msg)
        results.append((f"[LOGIC] {name}", condition, detail))

    # 1. Verify stock CommonInput controller data assets exist and load
    stock_assets = {
        "KBM": "/Game/UI/Foundation/Platform/Input/KeyboardMouse/CommonInput_KeyboardMouse.CommonInput_KeyboardMouse_C",
        "Xbox": "/Game/UI/Foundation/Platform/Input/GamepadXboxSeriesX/CommonInput_Gamepad_XSX.CommonInput_Gamepad_XSX_C",
        "PlayStation": "/Game/UI/Foundation/Platform/Input/GamepadPS5/CommonInput_Gamepad_PS5.CommonInput_Gamepad_PS5_C",
    }
    for label, path in stock_assets.items():
        cls = unreal.load_class(None, path)
        check(f"Stock CommonInput controller data loads ({label})", cls is not None, path)

    # 2. Find live HUD widgets
    prompts = unreal.WidgetLibrary.get_all_widgets_of_class(
        world, unreal.MordecaiPickupPromptWidget, False)
    check("Live MordecaiPickupPromptWidget mounted", len(prompts) >= 1, f"found {len(prompts)}")
    prompt = prompts[0] if prompts else None

    spells = unreal.WidgetLibrary.get_all_widgets_of_class(
        world, unreal.MordecaiSpellCooldownWidget, False)
    check("Live MordecaiSpellCooldownWidget slots mounted", len(spells) >= 4, f"found {len(spells)}")

    weapons = unreal.WidgetLibrary.get_all_widgets_of_class(
        world, unreal.MordecaiEquippedWeaponWidget, False)
    check("Live MordecaiEquippedWeaponWidget mounted", len(weapons) >= 1, f"found {len(weapons)}")
    weapon = weapons[0] if weapons else None

    keycaps = unreal.WidgetLibrary.get_all_widgets_of_class(
        world, unreal.MordecaiKeycapWidget, False)
    check("Registered HUD MordecaiKeycapWidget instances present (>= 7)",
          len(keycaps) >= 7, f"found {len(keycaps)}")

    common_input = next(
        (
            s
            for s in unreal.ObjectIterator(unreal.CommonInputSubsystem)
            if not str(s.get_name()).startswith("Default__")
            and (s.get_world() == world or (s.get_outer() and s.get_outer().get_world() == world))
        ),
        None,
    )
    if common_input is None:
        common_input = next(
            (
                s
                for s in unreal.ObjectIterator(unreal.CommonInputSubsystem)
                if not str(s.get_name()).startswith("Default__")
            ),
            None,
        )
    check("UCommonInputSubsystem available on LocalPlayer", common_input is not None)

    if common_input and prompt and weapon and len(spells) >= 4:
        interact_cap = prompt.get_interact_keycap()
        hint_cap = prompt.get_hint_keycap()
        swap_cap = weapon.get_swap_keycap_widget()
        check("Prompt and weapon expose keycap widgets",
              interact_cap is not None and hint_cap is not None and swap_cap is not None)

        # Locate Stone Skin slot (bound to R on KBM, unbound on gamepad)
        stone_skin_cap = None
        for s in spells:
            cap = s.get_slot_keycap()
            if cap and str(cap.get_keyboard_mouse_key().get_editor_property("key_name")) == "R":
                stone_skin_cap = cap
                break
        if stone_skin_cap is None:
            for s in spells:
                cap = s.get_slot_keycap()
                if cap and str(cap.get_display_text()) == "R":
                    stone_skin_cap = cap
                    break
        check("Stone Skin (R) spell slot keycap found", stone_skin_cap is not None)

        orig_type = common_input.get_current_input_type()
        orig_pad = common_input.get_current_gamepad_name()

        huds = unreal.WidgetLibrary.get_all_widgets_of_class(
            world, unreal.MordecaiCombatHUDWidget, False)
        hud_widget = huds[0] if huds else None

        def current_hint_label():
            if hud_widget is not None:
                tb = hud_widget.get_named_widget(prompt, "InventoryHintText")
                if tb is not None:
                    return str(tb.get_text())
            return ""

        try:
            # KBM check
            common_input.set_current_input_type(unreal.CommonInputType.MOUSE_AND_KEYBOARD)
            logic("KBM: InteractKey shows F",
                  interact_cap.get_active_device_family() == unreal.MordecaiKeycapDeviceFamily.KEYBOARD_MOUSE
                  and str(interact_cap.get_display_text()) == "F",
                  f"family={interact_cap.get_active_device_family()}, label={interact_cap.get_display_text()}")
            logic("KBM: HintKey shows I and label is 'Inventory'",
                  str(hint_cap.get_display_text()) == "I"
                  and current_hint_label() == "Inventory",
                  f"key={hint_cap.get_display_text()}, hint={current_hint_label()}")
            if stone_skin_cap:
                logic("KBM: Stone Skin slot is bound to R",
                      stone_skin_cap.is_bound_for_active_device()
                      and str(stone_skin_cap.get_display_text()) == "R",
                      f"bound={stone_skin_cap.is_bound_for_active_device()}, label={stone_skin_cap.get_display_text()}")

            # Xbox check
            common_input.set_gamepad_input_type("XSX")
            common_input.set_current_input_type(unreal.CommonInputType.GAMEPAD)
            logic("Xbox: InteractKey switches to XSX stock glyph",
                  interact_cap.get_active_device_family() == unreal.MordecaiKeycapDeviceFamily.XBOX
                  and "T_XB1_X" in str(interact_cap.get_glyph_asset_path()),
                  f"family={interact_cap.get_active_device_family()}, glyph={interact_cap.get_glyph_asset_path()}")
            logic("Xbox: HintKey switches to Menu glyph and label is 'Menu'",
                  "T_XB1_Menu" in str(hint_cap.get_glyph_asset_path())
                  and current_hint_label() == "Menu",
                  f"glyph={hint_cap.get_glyph_asset_path()}, hint={current_hint_label()}")
            logic("Xbox: SwapKeycap switches to Y stock glyph",
                  "T_XB1_Y" in str(swap_cap.get_glyph_asset_path()),
                  f"glyph={swap_cap.get_glyph_asset_path()}")
            if stone_skin_cap:
                logic("Xbox: Stone Skin slot shows Unbound (never usable cap)",
                      not stone_skin_cap.is_bound_for_active_device()
                      and stone_skin_cap.get_effective_state() == unreal.MordecaiKeycapState.UNBOUND
                      and str(stone_skin_cap.get_display_text()) == ""
                      and str(stone_skin_cap.get_glyph_asset_path()) == "",
                      f"state={stone_skin_cap.get_effective_state()}, glyph={stone_skin_cap.get_glyph_asset_path()}")

            # PlayStation check
            common_input.set_gamepad_input_type("PS5")
            common_input.set_current_input_type(unreal.CommonInputType.GAMEPAD)
            logic("PlayStation: InteractKey switches to PS5 stock glyph (Square)",
                  interact_cap.get_active_device_family() == unreal.MordecaiKeycapDeviceFamily.PLAY_STATION
                  and "T_PS4_Square" in str(interact_cap.get_glyph_asset_path()),
                  f"family={interact_cap.get_active_device_family()}, glyph={interact_cap.get_glyph_asset_path()}")
            logic("PlayStation: HintKey switches to Options glyph and label is 'Menu'",
                  "T_PS4_Options" in str(hint_cap.get_glyph_asset_path())
                  and current_hint_label() == "Menu",
                  f"glyph={hint_cap.get_glyph_asset_path()}, hint={current_hint_label()}")
            if stone_skin_cap:
                logic("PlayStation: Stone Skin slot stays Unbound",
                      not stone_skin_cap.is_bound_for_active_device()
                      and stone_skin_cap.get_effective_state() == unreal.MordecaiKeycapState.UNBOUND,
                      f"state={stone_skin_cap.get_effective_state()}")
        finally:
            common_input.set_gamepad_input_type(orig_pad)
            common_input.set_current_input_type(orig_type)

    passed = sum(1 for _, ok, _ in results if ok)
    failed = sum(1 for _, ok, _ in results if not ok)
    print(f"\n=== KEYCAPS PIE VERIFY: {passed} passed, {failed} failed ===")
    if failed > 0:
        raise RuntimeError(f"Keycaps PIE verify failed: {failed} checks failed")


if __name__ == "__main__":
    main()
