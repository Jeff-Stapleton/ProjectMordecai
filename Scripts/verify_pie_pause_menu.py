# PIE Smoke Test: Pause Menu Subsystem and tab content
# Run during PIE via ue_remote_exec.py to verify pause menu subsystem exists
# and responds to open/close.
#
# US-095 (issues #23, #32): the open menu has registered its CommonUI UI action
# bindings (LB previous tab, RB next tab, I press + I key-up close) with the live
# CommonUI action router, with no duplicates. Tier 1 has no action router, so this is the first tier that
# sees the real registration. Opening the menu and switching tabs here are direct
# calls ([LOGIC]); real LB / RB / I presses are accepted only by the Tier 4 run
# of Scripts/playtests/us069_pause_menu.py.
#
# Usage:
#   py ue_remote_exec.py "exec(open(r'Scripts/verify_pie_pause_menu.py').read())"
#
# NOTE: All PIE references are held inside _run() so they go out of scope
# when the function returns, avoiding GC reference leaks after PIE ends.

import unreal

# Keyed CommonUI actions -> how many bindings the menu registers for each (press arm + release close
# for every close action). NativeOnInitialized must add the Escape and B arms before the engine adds
# DefaultBack in NativeConstruct, or the engine closes on B's press and a held repeat leaks into Dodge.
EXPECTED_UI_ACTIONS = {"UI.Action.Mordecai.PauseMenu.PreviousTab": 1,
                       "UI.Action.Mordecai.PauseMenu.NextTab": 1,
                       "UI.Action.Mordecai.PauseMenu.Inventory": 2,
                       "UI.Action.Escape": 2,
                       "UI.Action.Mordecai.PauseMenu.Back": 2}
DEFAULT_BACK_ACTION = "DefaultBack"
TAB_ORDER = ("character", "skills", "feats", "inventory", "settings")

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
        # Direct gameplay/UI call: logic/diagnostic only, never acceptance of a player-facing AC
        check(f"[LOGIC] {name}", condition, detail)

    print("=" * 60)
    print("PIE SMOKE TEST: PAUSE MENU")
    print("=" * 60)

    # Get PIE world
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    check("PIE world exists", world is not None, "Start PIE before running this test")

    if not world:
        print(f"\nRESULT: {pass_count} passed, {fail_count} failed")
        if fail_count > 0:
            raise RuntimeError(f"PIE pause menu smoke test failed: {fail_count} failure(s)")
        return

    # Check that the subsystem class is registered in the engine
    has_class = hasattr(unreal, 'MordecaiPauseMenuSubsystem')
    check("MordecaiPauseMenuSubsystem class registered", has_class,
          "Class not found in unreal module")

    # Check that the widget class is registered
    has_widget = hasattr(unreal, 'MordecaiPauseMenuWidget')
    check("MordecaiPauseMenuWidget class registered", has_widget,
          "Class not found in unreal module")

    # Check placeholder widget class
    has_placeholder = hasattr(unreal, 'MordecaiPauseMenuPlaceholderWidget')
    check("MordecaiPauseMenuPlaceholderWidget class registered", has_placeholder,
          "Class not found in unreal module")

    # Get game instance and try to access subsystem
    gi = unreal.GameplayStatics.get_game_instance(world)
    check("Game instance exists", gi is not None)

    if gi and has_class:
        # GameInstance.get_subsystem isn't exposed to Python; find the PIE game instance's subsystem directly
        sub = next((s for s in unreal.ObjectIterator(unreal.MordecaiPauseMenuSubsystem)
                    if s.get_outer() == gi), None)
        check("PauseMenuSubsystem instance exists", sub is not None,
              "No MordecaiPauseMenuSubsystem on the PIE game instance")

        if sub is not None:

            # Check initial state: menu should be closed
            try:
                is_open = sub.is_menu_open()
                check("Menu initially closed", not is_open,
                      "Menu was open before any input")
            except Exception as e:
                check("is_menu_open callable", False, str(e))

            # Check bCanPauseGame defaults to true
            try:
                # Python drops the 'b' prefix: bCanPauseGame -> can_pause_game
                can_pause = sub.get_editor_property("can_pause_game")
                check("bCanPauseGame defaults to true", can_pause == True,
                      f"Got {can_pause}")
            except Exception as e:
                check("bCanPauseGame property accessible", False, str(e))

            # --- US-095: the open menu's CommonUI UI action bindings ---
            sub.open_pause_menu()
            logic("open_pause_menu opens the menu", sub.is_menu_open())
            menu = sub.get_active_menu_widget()
            logic("the menu widget was pushed", menu is not None,
                  "PrimaryGameLayout missing? Menu widget was not pushed")
            if menu is not None:
                names = [str(n) for n in menu.get_ui_action_binding_names()]
                for tag, count in EXPECTED_UI_ACTIONS.items():
                    check(f"UI action registered with the CommonUI router {count}x (no duplicates): {tag}",
                          names.count(tag) == count, f"Got {names}")
                # CommonUI exposes the engine action as either its row name or the
                # legacy data-table-qualified row name, depending on load context.
                default_back = [
                    i for i, name in enumerate(names)
                    if name == DEFAULT_BACK_ACTION or name.endswith(f"_{DEFAULT_BACK_ACTION}")
                ]
                close_arms = [
                    names.index(tag) for tag in
                    ("UI.Action.Escape", "UI.Action.Mordecai.PauseMenu.Back")
                    if tag in names
                ]
                check("Escape/B arm bindings registered before the engine back handler",
                      len(default_back) == 1 and len(close_arms) == 2
                      and max(close_arms) < default_back[0],
                      f"Binding order: {names}")

                huds = unreal.WidgetLibrary.get_all_widgets_of_class(
                    world, unreal.MordecaiCombatHUDWidget, False)
                hud_accessor = huds[0] if huds else None

                def named_widget(content, widget_name):
                    widget = None
                    errors = []
                    if hud_accessor:
                        try:
                            widget = hud_accessor.get_named_widget(content, widget_name)
                        except Exception as e:
                            errors.append(f"HUD accessor: {e}")
                    if content:
                        try:
                            tree = content.get_editor_property("widget_tree")
                            widget = widget or (tree.find_widget(widget_name) if tree else None)
                        except Exception as e:
                            errors.append(f"Widget tree: {e}")
                    if widget is None and errors:
                        check(
                            f"{widget_name}: widget lookup",
                            False,
                            "; ".join(errors),
                        )
                    return widget

                def named_text(content, widget_name):
                    widget = named_widget(content, widget_name)
                    return str(widget.get_text()) if widget else None

                # --- US-108: Tin Tally pause shell geometry/bindings & theme service ---
                for shell_widget in (
                    "BackgroundDim",
                    "TitlePlate",
                    "TitleText",
                    "NameplateStringLeft",
                    "NameplateStringRight",
                    "TabBarRow",
                    "TabBar",
                    "SelectedTabJoinBridge",
                    "TabFocusRing",
                    "TabFocusRingKeyline",
                    "TabFocusRingStroke",
                    "PrevTabKey",
                    "NextTabKey",
                    "ContentPlateOverlay",
                    "TabContentBorder",
                    "FooterBar",
                    "FooterBackKey",
                    "FooterCloseKey",
                    "FooterTabsPrevKey",
                    "FooterTabsNextKey",
                    "SpikePanel",
                    "SpikeList",
                ):
                    logic(
                        f"pause shell: {shell_widget} exists",
                        named_widget(menu, shell_widget) is not None,
                    )
                logic(
                    "pause shell: TitleText reads 'Paused'",
                    named_text(menu, "TitleText") == "Paused",
                    f"Got '{named_text(menu, 'TitleText')}'",
                )

                # US-242: every folder tab button carries its loaded Tin Tally leading glyph texture
                tab_bar = named_widget(menu, "TabBar")
                if tab_bar is not None:
                    glyph_ok = tab_bar.get_children_count() == len(TAB_ORDER)
                    glyph_missing = []
                    for idx in range(tab_bar.get_children_count()):
                        btn = tab_bar.get_child_at(idx)
                        tex = btn.get_leading_glyph_texture() if hasattr(btn, "get_leading_glyph_texture") else None
                        if tex is None:
                            glyph_ok = False
                            glyph_missing.append(idx)
                    logic(
                        "pause shell: all 5 tab buttons have loaded Tin Tally glyph textures",
                        glyph_ok,
                        f"count={tab_bar.get_children_count()} missing_indices={glyph_missing}",
                    )

                # Combat HUD remains visible/on screen underneath the translucent pause veil (US-108 AC-108.6 / D13)
                hud_visible = False
                hud_detail = "hud_accessor is None"
                if hud_accessor is not None:
                    vis = hud_accessor.get_visibility()
                    vis_ok = bool(hud_accessor.is_visible()) and vis in (
                        unreal.SlateVisibility.VISIBLE,
                        unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE,
                        unreal.SlateVisibility.HIT_TEST_INVISIBLE,
                    )
                    activated_ok = bool(hud_accessor.is_activated())
                    rendered_ok = bool(hud_accessor.is_rendered())
                    opacity = float(hud_accessor.get_render_opacity())
                    gauge = named_widget(hud_accessor, "GaugePlate")
                    gauge_ok = gauge is not None and bool(gauge.is_visible()) and bool(gauge.is_rendered())
                    bg_dim_check = named_widget(menu, "BackgroundDim")
                    veil_alpha = (
                        float(bg_dim_check.get_editor_property("brush_color").a)
                        if bg_dim_check is not None
                        else 1.0
                    )
                    veil_ok = 0.0 < veil_alpha < 1.0
                    hud_visible = vis_ok and activated_ok and rendered_ok and opacity > 0.0 and gauge_ok and veil_ok
                    hud_detail = (
                        f"vis={vis} is_visible={hud_accessor.is_visible()} activated={activated_ok} "
                        f"rendered={rendered_ok} opacity={opacity:.2f} "
                        f"gauge_ok={gauge_ok} veil_alpha={veil_alpha:.2f}"
                    )
                logic(
                    "pause shell: combat HUD remains visible on screen under the translucent veil",
                    hud_visible,
                    hud_detail,
                )

                def tab_content(tab_id, class_name):
                    menu.set_active_tab(tab_id)
                    logic(f"{tab_id}: selected", str(menu.get_active_tab_id()).lower() == tab_id)
                    content = menu.get_current_content_widget()
                    actual = content.get_class().get_name() if content else "None"
                    logic(f"{tab_id}: real {class_name} content", actual == class_name,
                          f"Got '{actual}'")
                    return content if actual == class_name else None

                character = tab_content("character", "MordecaiCharacterSheetWidget")
                if character:
                    for heading in ("Physical", "Resilience", "Magical"):
                        logic(f"character: {heading} heading",
                              named_text(character, f"GroupHeading_{heading}") == heading)
                    attributes = (
                        ("strength", "STR"), ("dexterity", "DEX"),
                        ("endurance", "END"), ("constitution", "CON"),
                        ("resistance", "RES"), ("discipline", "DIS"),
                        ("intelligence", "INT"), ("wisdom", "WIS"),
                        ("charisma", "CHA"),
                    )
                    for lookup_key, code in attributes:
                        value = named_text(character, f"PrimaryValue_{lookup_key}")
                        logic(f"character: {code} live value",
                              named_text(character, f"PrimaryLabel_{lookup_key}") == code
                              and value not in (None, "", "--"),
                              f"Got '{value}'")
                    for resource in ("health", "stamina", "spellpoints", "posture"):
                        value = named_text(character, f"ResourceValue_{resource}")
                        logic(f"character: {resource} current / max",
                              value is not None and " / " in value and "--" not in value,
                              f"Got '{value}'")

                skills = tab_content("skills", "MordecaiSkillTreeWidget")
                if skills:
                    logic("skills: bound to PlayerState SkillComponent",
                          skills.is_bound_to_component())
                    logic("skills: Weapon category rendered",
                          named_text(skills, "Category_Weapon") == "Weapon")
                    logic("skills: all 13 Weapon skills registered",
                          named_text(skills, "CategoryMetaText") == "Weapon · 13 skills",
                          f"Got '{named_text(skills, 'CategoryMetaText')}'")
                    visible = {
                        str(row.skill_name): row.current_rank
                        for row in skills.get_visible_skills()
                    }
                    logic("skills: Longswords starts at rank 0 / 20",
                          visible.get("Longswords") == 0,
                          f"Got {visible.get('Longswords')!r} / 20")

                feats = tab_content("feats", "MordecaiFeatDisplayWidget")
                if feats:
                    logic("feats: bound to PlayerState FeatComponent",
                          feats.is_bound_to_component())
                    logic("feats: summary matches the empty gameplay component",
                          named_text(feats, "FeatSummaryText")
                          == "Feats: 0 unlocked — 0 Common, 0 Rare, 0 Legendary",
                          f"Got '{named_text(feats, 'FeatSummaryText')}'")

                inventory = tab_content("inventory", "MordecaiInventoryWidget")
                if inventory:
                    filter_bar = named_widget(inventory, "FilterBar")
                    logic("inventory: FilterBar exists", filter_bar is not None)
                    if filter_bar is not None:
                        logic(
                            "inventory: FilterBar holds all 8 category filters",
                            filter_bar.get_children_count() == 8,
                            f"Got {filter_bar.get_children_count()}",
                        )
                    logic(
                        "inventory: ListEmptyTag exists",
                        named_widget(inventory, "ListEmptyTag") is not None,
                    )
                    logic(
                        "inventory: LedgerEmptyTag exists",
                        named_widget(inventory, "LedgerEmptyTag") is not None,
                    )
                    # Earlier PIE smoke tests in the same session may already have picked up items.
                    if inventory.get_visible_row_count() == 0:
                        logic(
                            "inventory: empty list placeholder",
                            named_text(inventory, "ListPlaceholder") == "Inventory is empty.",
                            f"Got '{named_text(inventory, 'ListPlaceholder')}'",
                        )
                    else:
                        prev_filter = inventory.get_filter()
                        inventory.set_filter(unreal.MordecaiInventoryFilter.ARMOR)
                        filtered_text = named_text(inventory, "ListPlaceholder")
                        logic(
                            "inventory: filtered-empty placeholder reads 'No items match this filter.'",
                            filtered_text == "No items match this filter.",
                            f"Got '{filtered_text}'",
                        )
                        inventory.set_filter(prev_filter)
                    if len(inventory.get_ledger_rows()) == 0:
                        logic(
                            "inventory: empty ledger placeholder",
                            named_text(inventory, "LedgerPlaceholder") == "No resources stored.",
                            f"Got '{named_text(inventory, 'LedgerPlaceholder')}'",
                        )
                    else:
                        logic(
                            "inventory: LedgerPlaceholder widget exists (ledger populated)",
                            named_widget(inventory, "LedgerPlaceholder") is not None,
                        )

                settings = tab_content("settings", "MordecaiPauseMenuPlaceholderWidget")
                if settings:
                    logic(
                        "settings: EmptyStateTag exists",
                        named_widget(settings, "EmptyStateTag") is not None,
                    )
                    logic(
                        "settings: placeholder reads 'Coming Soon'",
                        named_text(settings, "PlaceholderText") == "Coming Soon",
                        f"Got '{named_text(settings, 'PlaceholderText')}'",
                    )

                # Live theme switch while the pause shell is open (US-108 AC-108.6):
                # verify rendered widget brush/colors change and match theme tokens, not just subsystem state.
                theme_sub = (
                    unreal.MordecaiUIThemeSubsystem.resolve_for_widget(menu)
                    if hasattr(unreal, "MordecaiUIThemeSubsystem")
                    else None
                )
                logic("pause shell: local theme subsystem resolves", theme_sub is not None)
                if theme_sub is not None:
                    def _rgba(col):
                        return (round(float(col.r), 4), round(float(col.g), 4), round(float(col.b), 4), round(float(col.a), 4))

                    def _color_close(a, b, tol=0.01):
                        return all(abs(x - y) <= tol for x, y in zip(a, b))

                    def _border_brush_tint(widget):
                        brush = widget.get_editor_property("background")
                        return _rgba(brush.tint_color.specified_color)

                    def _border_outline_color(widget):
                        brush = widget.get_editor_property("background")
                        return _rgba(brush.outline_settings.color.specified_color)

                    bg_dim = named_widget(menu, "BackgroundDim")
                    plate_fill = named_widget(menu, "ContentPlateChrome_Fill")
                    focus_stroke = named_widget(menu, "TabFocusRingStroke")
                    logic(
                        "pause shell: theme-checked rendered widgets exist",
                        bg_dim is not None and plate_fill is not None and focus_stroke is not None,
                    )
                    if bg_dim is not None and plate_fill is not None and focus_stroke is not None:
                        prev_theme = theme_sub.get_active_theme()
                        before_veil = _rgba(bg_dim.get_editor_property("brush_color"))
                        before_plate = _border_brush_tint(plate_fill)

                        theme_sub.set_active_theme(unreal.MordecaiUITheme.HIGH_CONTRAST)
                        hc_colors = theme_sub.get_active_colors()
                        hc_veil = _rgba(bg_dim.get_editor_property("brush_color"))
                        hc_plate = _border_brush_tint(plate_fill)
                        hc_focus = _border_outline_color(focus_stroke)
                        expected_hc_veil = _rgba(hc_colors.veil)
                        expected_hc_plate = _rgba(hc_colors.plate)
                        expected_hc_focus = _rgba(hc_colors.focus)
                        logic(
                            "pause shell: HighContrast updates rendered BackgroundDim, Plate fill, and Focus stroke",
                            _color_close(hc_veil, expected_hc_veil)
                            and _color_close(hc_plate, expected_hc_plate)
                            and _color_close(hc_focus, expected_hc_focus)
                            and (not _color_close(before_veil, hc_veil) or not _color_close(before_plate, hc_plate)),
                            f"veil {before_veil}->{hc_veil} (exp {expected_hc_veil}), "
                            f"plate {before_plate}->{hc_plate} (exp {expected_hc_plate}), "
                            f"focus={hc_focus} (exp {expected_hc_focus})",
                        )

                        theme_sub.set_active_theme(prev_theme)
                        restored_veil = _rgba(bg_dim.get_editor_property("brush_color"))
                        restored_plate = _border_brush_tint(plate_fill)
                        logic(
                            "pause shell: restoring previous theme restores rendered widget colors",
                            _color_close(restored_veil, before_veil)
                            and _color_close(restored_plate, before_plate),
                            f"veil={restored_veil} (exp {before_veil}), plate={restored_plate} (exp {before_plate})",
                        )

                start = str(menu.get_active_tab_id()).lower()
                if start in TAB_ORDER:
                    i = TAB_ORDER.index(start)
                    menu.select_next_tab()
                    got = str(menu.get_active_tab_id()).lower()
                    want = TAB_ORDER[(i + 1) % len(TAB_ORDER)]
                    logic(f"select_next_tab: {start} -> {want}", got == want, f"Got '{got}'")
                    menu.select_previous_tab()
                    got = str(menu.get_active_tab_id()).lower()
                    logic(f"select_previous_tab: back to {start}", got == start, f"Got '{got}'")
                else:
                    check("the menu opened on a known tab", False, f"Got '{start}'")

            sub.close_pause_menu()
            logic("close_pause_menu closes the menu", not sub.is_menu_open())

    print("")
    print(f"RESULT: {pass_count} passed, {fail_count} failed")

    if fail_count > 0:
        raise RuntimeError(f"PIE pause menu smoke test failed: {fail_count} failure(s)")
    else:
        print("ALL CHECKS PASSED")

_run()
del _run
