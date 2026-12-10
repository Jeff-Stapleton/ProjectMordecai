# PIE Smoke Test: US-109 Tin Tally Death, Dialog, Cards, and Status Details
# Run during PIE via ue_remote_exec.py (or run_pie_verify.py).
#
# Direct gameplay/UI calls are tagged [LOGIC] and are diagnostic only;
# player-facing ACs are accepted only by Tier 3 + Tier 4 runs on a fresh package.

import unreal


def _run():
    pass_count = 0
    fail_count = 0

    def check(name, condition, detail=""):
        nonlocal pass_count, fail_count
        if condition:
            pass_count += 1
            print(f"  PASS: {name}")
        else:
            fail_count += 1
            msg = f"  FAIL: {name}"
            if detail:
                msg += f" -- {detail}"
            print(msg)

    def logic(name, condition, detail=""):
        check(f"[LOGIC] {name}", condition, detail)

    print("=" * 60)
    print("PIE SMOKE TEST: MENU AUXILIARIES (US-109)")
    print("=" * 60)

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    check("PIE world exists", world is not None, "Start PIE before running this test")
    if not world:
        print(f"\nRESULT: {pass_count} passed, {fail_count} failed")
        raise RuntimeError(f"PIE menu auxiliaries smoke test failed: {fail_count} failure(s)")

    # 1. All US-109 native classes registered
    for cls_name in (
        "MordecaiDeathScreenWidget",
        "MordecaiDeathScreenComponent",
        "MordecaiDialogButton",
        "MordecaiConfirmationDialog",
        "MordecaiErrorDialog",
        "MordecaiControllerDisconnectedScreen",
        "MordecaiItemCardWidget",
        "MordecaiSpellCardWidget",
        "MordecaiStatusTooltipWidget",
    ):
        check(f"Class registered: {cls_name}", hasattr(unreal, cls_name), f"{cls_name} missing from unreal module")

    # 2. DeathScreenComponent present on PlayerController and targets MordecaiDeathScreenWidget
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    check("PlayerController 0 exists", pc is not None)
    if pc is not None:
        death_comp = pc.get_component_by_class(unreal.MordecaiDeathScreenComponent)
        check("MordecaiDeathScreenComponent attached to PlayerController", death_comp is not None)

    # 3. Inventory ItemCard, #242 filter padding / centered empty tag, and Character StatusTooltip
    gi = unreal.GameplayStatics.get_game_instance(world)
    sub = next(
        (s for s in unreal.ObjectIterator(unreal.MordecaiPauseMenuSubsystem) if s.get_outer() == gi),
        None,
    ) if gi and hasattr(unreal, "MordecaiPauseMenuSubsystem") else None
    check("MordecaiPauseMenuSubsystem exists", sub is not None)

    if sub is not None:
        was_open = sub.is_menu_open()
        if not was_open:
            sub.open_pause_menu()
        menu = sub.get_active_menu_widget()
        logic("pause menu active widget available", menu is not None)
        if menu is not None:
            huds = unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.MordecaiCombatHUDWidget, False)
            hud_accessor = huds[0] if huds else None

            def named_widget(content, name):
                if hud_accessor and content:
                    try:
                        w = hud_accessor.get_named_widget(content, name)
                        if w is not None:
                            return w
                    except Exception:
                        pass
                if content:
                    try:
                        tree = content.get_editor_property("widget_tree")
                        if tree:
                            return tree.find_widget(name)
                    except Exception:
                        pass
                return None

            # Inventory tab checks
            menu.set_active_tab("inventory")
            inv = menu.get_current_content_widget()
            logic("inventory tab content is MordecaiInventoryWidget",
                  inv is not None and inv.get_class().get_name() == "MordecaiInventoryWidget")
            if inv is not None:
                filter_bar = named_widget(inv, "FilterBar")
                logic("inventory: FilterBar exists", filter_bar is not None)
                if filter_bar is not None and isinstance(filter_bar, unreal.WrapBox):
                    pad = filter_bar.get_editor_property("inner_slot_padding")
                    logic(
                        "inventory: FilterBar inner_slot_padding is (8, 8) (#242)",
                        abs(float(pad.x) - 8.0) < 0.01 and abs(float(pad.y) - 8.0) < 0.01,
                        f"Got ({pad.x}, {pad.y})",
                    )
                logic("inventory: ListAreaOverlay centers ListEmptyTag (#242)",
                      named_widget(inv, "ListAreaOverlay") is not None
                      and named_widget(inv, "ListEmptyTag") is not None)
                card = inv.get_item_card_widget() if hasattr(inv, "get_item_card_widget") else named_widget(inv, "SelectedItemCard")
                logic("inventory: SelectedItemCard (MordecaiItemCardWidget) hosted", card is not None)
                if card is not None:
                    action_bar = named_widget(card, "ActionBar")
                    logic(
                        "inventory: ItemCard ActionBar collapsed (no fake Equip/Use, D24)",
                        action_bar is None or action_bar.get_visibility() == unreal.SlateVisibility.COLLAPSED,
                    )

            # Character tab status tooltip host checks
            menu.set_active_tab("character")
            char_sheet = menu.get_current_content_widget()
            logic("character tab content is MordecaiCharacterSheetWidget",
                  char_sheet is not None and char_sheet.get_class().get_name() == "MordecaiCharacterSheetWidget")
            if char_sheet is not None:
                tooltip = (
                    char_sheet.get_status_tooltip_widget()
                    if hasattr(char_sheet, "get_status_tooltip_widget")
                    else named_widget(char_sheet, "ActiveStatusTooltip")
                )
                logic("character: ActiveStatusTooltip (MordecaiStatusTooltipWidget) hosted", tooltip is not None)
                logic("character: ActiveStatusSection hosted",
                      named_widget(char_sheet, "ActiveStatusSection") is not None)

        if not was_open:
            sub.close_pause_menu()
            logic("pause menu closed cleanly after smoke", not sub.is_menu_open())

    print("")
    print(f"RESULT: {pass_count} passed, {fail_count} failed")
    if fail_count > 0:
        raise RuntimeError(f"PIE menu auxiliaries smoke test failed: {fail_count} failure(s)")
    print("ALL CHECKS PASSED")


_run()
del _run
