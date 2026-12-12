# PIE Smoke Test: US-112 / US-118 Tin Tally Front-End Screens & Saved Content
# Run during PIE via ue_remote_exec.py (or run_pie_verify.py).
#
# Direct UI construction and action calls are tagged [LOGIC] and are diagnostic only;
# player-facing playability is proven by Tier 4 (Scripts/playtests/us118_front_end.py).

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
    print("PIE SMOKE TEST: TIN TALLY FRONT-END SCREENS (US-112 / US-118)")
    print("=" * 60)

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    check("PIE world exists", world is not None, "Start PIE before running this test")
    if not world:
        print(f"\nRESULT: {pass_count} passed, {fail_count} failed")
        raise RuntimeError(f"PIE front-end smoke test failed: {fail_count} failure(s)")

    # 1. All US-112 / US-118 native classes registered
    for cls_name in (
        "MordecaiMenuTagButton",
        "MordecaiTitleScreenWidget",
        "MordecaiExpeditionCard",
        "MordecaiExpeditionSelectScreen",
        "MordecaiLoadingScreenWidget",
        "MordecaiBoundActionBar",
        "MordecaiBoundActionButton",
        "MordecaiFrontEndBackdropCamera",
    ):
        check(f"Class registered: {cls_name}", hasattr(unreal, cls_name), f"{cls_name} missing from unreal module")

    # 2. Loading screen & saved US-118 front-end assets load cleanly
    cfg_cls = unreal.MordecaiLoadingScreenWidget.get_configured_loading_screen_widget_class()
    check(
        "CommonLoadingScreenSettings targets MordecaiLoadingScreenWidget",
        cfg_cls is not None and cfg_cls.get_name() == "MordecaiLoadingScreenWidget",
        f"Got {cfg_cls}",
    )

    fe_state_cls = unreal.load_class(None, "/Game/UI/B_LyraFrontendStateComponent.B_LyraFrontendStateComponent_C")
    if fe_state_cls is not None:
        fe_cdo = unreal.get_default_object(fe_state_cls)
        main_cls = fe_cdo.get_editor_property("main_screen_class")
        press_cls = fe_cdo.get_editor_property("press_start_screen_class")
        check(
            "B_LyraFrontendStateComponent.MainScreenClass == MordecaiTitleScreenWidget",
            main_cls is not None and "MordecaiTitleScreenWidget" in str(main_cls),
            f"Got {main_cls}",
        )
        check(
            "B_LyraFrontendStateComponent.PressStartScreenClass drops W_LyraStartup",
            press_cls is None or "W_LyraStartup" not in str(press_cls),
            f"Got {press_cls}",
        )
    else:
        check("B_LyraFrontendStateComponent loads", False, "Blueprint class returned None")

    exp_bp_cls = unreal.load_class(None, "/Game/System/FrontEnd/B_LyraFrontEnd_Experience.B_LyraFrontEnd_Experience_C")
    if exp_bp_cls is not None:
        exp_cdo = unreal.get_default_object(exp_bp_cls)
        actions = list(exp_cdo.get_editor_property("actions") or [])
        has_split = any(a and a.get_class().get_name() == "GameFeatureAction_SplitscreenConfig" for a in actions)
        check("B_LyraFrontEnd_Experience has no SplitscreenConfig action (#61)", not has_split)
    else:
        check("B_LyraFrontEnd_Experience loads", False, "Blueprint class returned None")

    for asset_path in (
        "/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas",
        "/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_seal",
        "/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_lock",
        "/MordecaiCore/UI/TinTally/Fonts/F_Tally_Display",
        "/MordecaiCore/UI/TinTally/Fonts/F_Tally_UI",
        "/MordecaiCore/System/Playlists/DA_Mordecai_Arena",
        "/MordecaiCore/System/Playlists/DA_Mordecai_MovementTest",
        "/MordecaiCore/System/Playlists/DA_Mordecai_CombatTest",
        "/MordecaiCore/UI/TinTally/DT_MordecaiFrontEndActions",
        "/MordecaiCore/UI/TinTally/DT_LoadingTips",
    ):
        check(f"Cooked front-end asset loads: {asset_path}", unreal.load_asset(asset_path) is not None)

    tips_dt = unreal.load_asset("/MordecaiCore/UI/TinTally/DT_LoadingTips")
    if tips_dt is not None:
        tip_names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(tips_dt)]
        expected_tips = {"Tip_Pickup", "Tip_Inventory", "Tip_HeavyAttack", "Tip_Stamina"}
        check(
            "DT_LoadingTips has exact 4 LoadingScreen card rows (P8)",
            len(tip_names) == 4 and set(tip_names) == expected_tips,
            f"Got {tip_names}",
        )

    # If PIE is running on L_LyraFrontEnd, check backdrop camera (-50,0,0), zero point lights, relic, and no B_LoadRandomLobbyBackground
    map_name = world.get_name()
    if "L_LyraFrontEnd" in map_name:
        cams = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.MordecaiFrontEndBackdropCamera)
        check("L_LyraFrontEnd has AMordecaiFrontEndBackdropCamera", len(cams) >= 1, f"Got {len(cams)}")
        if cams:
            rot = cams[0].get_actor_rotation()
            check(
                "BackdropCamera rotation is exact diorama (-50, 0, 0) (P1)",
                abs(rot.pitch - (-50.0)) < 0.25 and abs(rot.yaw) < 0.25 and abs(rot.roll) < 0.25,
                f"Got pitch={rot.pitch:.2f}, yaw={rot.yaw:.2f}, roll={rot.roll:.2f}",
            )
        all_actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
        lobby_bg = [a for a in all_actors if "LoadRandomLobbyBackground" in a.get_class().get_name()]
        check("L_LyraFrontEnd has no B_LoadRandomLobbyBackground", len(lobby_bg) == 0, f"Found {len(lobby_bg)}")
        point_lights = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PointLight)
        check("L_LyraFrontEnd diorama has zero PointLight actors (P1)", len(point_lights) == 0, f"Found {len(point_lights)}")
        relic_actors = [a for a in all_actors if "CountingMachine" in a.get_name() or "CountingMachine" in a.get_actor_label()]
        check("L_LyraFrontEnd diorama has counting-machine relic actors (P1)", len(relic_actors) >= 3, f"Found {len(relic_actors)}")

    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    check("PlayerController 0 exists", pc is not None)
    if pc is None:
        print(f"\nRESULT: {pass_count} passed, {fail_count} failed")
        raise RuntimeError(f"PIE front-end smoke test failed: {fail_count} failure(s)")

    lp = unreal.CommonUIExtensions.get_local_player_from_controller(pc)
    check("LocalPlayer resolves from PlayerController", lp is not None)
    if lp is None:
        print(f"\nRESULT: {pass_count} passed, {fail_count} failed")
        raise RuntimeError(f"PIE front-end smoke test failed: {fail_count} failure(s)")

    menu_tag = unreal.GameplayTag()
    menu_tag.import_text('(TagName="UI.Layer.Menu")')

    # 3. Native construction, focus, and action smoke on UMordecaiTitleScreenWidget (via real UI.Layer.Menu)
    title = unreal.CommonUIExtensions.push_content_to_layer_for_player(
        lp, menu_tag, unreal.MordecaiTitleScreenWidget
    )
    logic("UMordecaiTitleScreenWidget pushed natively to UI.Layer.Menu", title is not None)
    try:
        if title is not None:
            title.set_suppress_process_quit(True)
            buttons = title.get_menu_buttons()
            logic("Title has 4 menu tag buttons", len(buttons) == 4, f"Got {len(buttons)}")
            if len(buttons) == 4:
                labels = [str(b.get_label_text()) for b in buttons]
                logic(
                    "Title buttons match Play/Options/Credits/Quit",
                    labels == ["Play", "Options", "Credits", "Quit"],
                    f"Got {labels}",
                )
                logic("Play enabled & not unavailable", buttons[0].get_is_enabled() and not buttons[0].is_unavailable())
                logic("Options disabled & unavailable", not buttons[1].get_is_enabled() and buttons[1].is_unavailable())
                logic("Credits disabled & unavailable", not buttons[2].get_is_enabled() and buttons[2].is_unavailable())
                logic("Quit enabled & not unavailable", buttons[3].get_is_enabled() and not buttons[3].is_unavailable())
            logic("Version stamp hidden by default", not title.is_version_stamp_visible())

            focus_target = title.get_desired_focus_target()
            logic(
                "Title desired focus target is PlayButton",
                focus_target is not None and len(buttons) >= 1 and focus_target == buttons[0],
                f"Got {focus_target}",
            )

            # Action bindings: zero Lyra routes
            bindings = title.get_registered_action_bindings()
            logic("Title exposes >= 4 action bindings", len(bindings) >= 4, f"Got {len(bindings)}")
            forbidden = ("host", "join", "quickplay", "replay", "add player", "lyra")
            bad_routes = []
            for b in bindings:
                combined = f"{b.action_id} {b.display_label} {b.route_target}".lower()
                if any(tok in combined for tok in forbidden):
                    bad_routes.append(combined)
            logic("Title has zero forbidden Lyra routes", len(bad_routes) == 0, f"Found {bad_routes}")

            # Play opens ExpeditionSelect; Back closes it cleanly
            title.handle_play_clicked()
            exp = title.get_active_expedition_screen()
            logic("Play opens UMordecaiExpeditionSelectScreen", exp is not None)
            if exp is not None:
                exp.set_suppress_default_session_start(True)
                exp.trigger_back_to_title()
                logic("Back on ExpeditionSelect returns to Title", title.get_active_expedition_screen() is None)

            # Quit opens UMordecaiConfirmationDialog with safe default; cancelling does not quit
            title.handle_quit_requested()
            dlg = title.get_active_quit_dialog()
            logic("Quit opens UMordecaiConfirmationDialog", dlg is not None)
            if dlg is not None:
                safe_btn = dlg.get_safe_default_button()
                logic("Quit dialog has safe default button", safe_btn is not None)
                dlg.trigger_safe_cancel()
                logic("Cancelling quit dialog does not quit", not title.was_quit_executed())
    finally:
        if title is not None:
            unreal.CommonUIExtensions.pop_content_from_layer(title)

    # 4. Native construction, playlist filtering, empty state, and Start action on ExpeditionSelect
    exp_screen = unreal.CommonUIExtensions.push_content_to_layer_for_player(
        lp, menu_tag, unreal.MordecaiExpeditionSelectScreen
    )
    logic("UMordecaiExpeditionSelectScreen pushed natively to UI.Layer.Menu", exp_screen is not None)
    try:
        if exp_screen is not None:
            exp_screen.set_suppress_default_session_start(True)
            logic("Locked slot is non-focusable", not exp_screen.is_locked_slot_focusable())

            # Empty state check
            exp_screen.set_expeditions([])
            logic("Empty state shown when 0 playlists", exp_screen.is_empty_state_visible())

            # Path filter rejects Lyra and accepts /MordecaiCore/
            desc_ok = unreal.MordecaiExpeditionDescriptor()
            desc_ok.asset_path = "/MordecaiCore/System/Playlists/DA_Mordecai_SmokeTest"
            desc_ok.tile_title = "Mordecai Arena"
            desc_ok.tile_sub_title = "Dev test arena"
            desc_ok.tile_description = "PIE smoke test descriptor"
            desc_ok.is_default_experience = True
            desc_ok.show_in_front_end = True
            desc_ok.is_dev_only = False

            desc_lyra = unreal.MordecaiExpeditionDescriptor()
            desc_lyra.asset_path = "/ShooterCore/System/Playlists/DA_Elimination"
            desc_lyra.tile_title = "Elimination"
            desc_lyra.show_in_front_end = True

            exp_screen.set_expeditions([desc_ok, desc_lyra])
            cards = exp_screen.get_expedition_cards()
            logic("Filtering keeps only Mordecai playlist (1 card)", len(cards) == 1, f"Got {len(cards)}")
            logic("Empty state hidden once playlist populated", not exp_screen.is_empty_state_visible())
            exp_focus = exp_screen.get_desired_focus_target()
            logic(
                "ExpeditionSelect focuses default experience card",
                exp_focus is not None and len(cards) == 1 and exp_focus == cards[0],
            )

            # Start action fires hook with descriptor
            exp_screen.trigger_start_for_descriptor(desc_ok)
            logic(
                "Start action records started descriptor",
                exp_screen.has_started_expedition()
                and str(exp_screen.get_last_started_descriptor().tile_title) == "Mordecai Arena",
            )
    finally:
        if exp_screen is not None:
            unreal.CommonUIExtensions.pop_content_from_layer(exp_screen)

    print("")
    print(f"RESULT: {pass_count} passed, {fail_count} failed")
    if fail_count > 0:
        raise RuntimeError(f"PIE front-end smoke test failed: {fail_count} failure(s)")
    print("ALL CHECKS PASSED")


_run()
del _run
