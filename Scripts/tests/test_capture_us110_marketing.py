"""Offline unit tests for Scripts/capture_us110_marketing.py."""

import os
import sys
import unittest

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
for p in (SCRIPTS_DIR, TESTS_DIR):
    if p not in sys.path:
        sys.path.insert(0, p)

import capture_us110_marketing as cm  # noqa: E402


def _clean_marketing_state(widgets=None):
    base_widgets = [
        {"name": "WBP_CombatHUD", "class": "MordecaiCombatHUDWidget", "visible": True, "texts": []},
    ]
    if widgets:
        base_widgets.extend(widgets)
    return {
        "game": {
            "map": "CombatTestMap",
            "experience": "B_MordecaiArenaExperience",
            "marketing_capture": True,
            "debug_draw_helpers_enabled": False,
            "melee_hit_shapes_enabled": False,
            "screen_messages_enabled": False,
            "marketing_presentation_clean": True,
        },
        "player": {
            "valid": True,
            "facing_arrow": {"hidden_in_game": True},
        },
        "actors": [
            {
                "label": "TestDummy",
                "name": "TestDummy_0",
                "class": "AMordecaiEnemyCharacter",
                "facing_arrow": {"hidden_in_game": True},
                "widgets": [],
                "text_labels": [],
            },
        ],
        "widgets": base_widgets,
    }


class CaptureUS110MarketingTests(unittest.TestCase):
    def test_marketing_label_proof_allows_live_damage_pops(self):
        state = _clean_marketing_state(widgets=[
            {
                "name": "DamagePop_00",
                "class": "MordecaiDamagePopWidget",
                "visible": True,
                "texts": ["20"],
                "sequence_id": 1,
            },
        ])
        proof = cm._marketing_label_proof(state)
        self.assertTrue(proof["passed"], msg=f"damage pops must be allowed: {proof}")
        self.assertEqual(proof["visible_damage_pops"], 1)
        self.assertTrue(proof["combat_hud_visible"])

    def test_marketing_label_proof_rejects_visible_enemy_indicator(self):
        state = _clean_marketing_state(widgets=[
            {
                "name": "EnemyIndicator_0",
                "class": "MordecaiEnemyIndicatorWidget",
                "visible": True,
                "texts": ["Ash-Guard"],
            },
        ])
        proof = cm._marketing_label_proof(state)
        self.assertFalse(proof["passed"])
        self.assertTrue(proof["enemy_indicator_widgets"])

    def test_validate_source_frame_sequence_rejects_gaps(self):
        self.assertEqual(
            cm._validate_source_frame_sequence(["frame_000001.png", "frame_000002.png"]),
            [],
        )
        problems = cm._validate_source_frame_sequence(["frame_000001.png", "frame_000003.png"])
        self.assertTrue(any("frame_000002.png" in p for p in problems))

    def test_source_duration_enforces_5_to_20_seconds(self):
        self.assertAlmostEqual(cm._source_duration_seconds(240), 8.0)
        with self.assertRaises(RuntimeError):
            cm._source_duration_seconds(90)  # 3.0s < 5s
        with self.assertRaises(RuntimeError):
            cm._source_duration_seconds(700)  # 23.3s > 20s

    def test_marketing_label_proof_rejects_visible_nametag(self):
        state = _clean_marketing_state()
        state["actors"].append({
            "label": "Iron Ore",
            "name": "MordecaiItemPickup_0",
            "class": "AMordecaiItemPickup",
            "widgets": [],
            "text_labels": [{
                "component": "NameTag",
                "text": "Iron Ore",
                "visible": True,
                "space": "screen",
                "state": "near",
            }],
        })
        proof = cm._marketing_label_proof(state)
        self.assertFalse(proof["passed"], msg=f"visible NameTag must FAIL: {proof}")
        self.assertEqual(len(proof["text_label_violations"]), 1)

    def test_marketing_label_proof_filters_only_text_render_entries(self):
        state = _clean_marketing_state()
        state["actors"].append({
            "label": "PropSign",
            "name": "PropSign_0",
            "class": "AActor",
            "widgets": [],
            "text_labels": [{
                "component": "NameLabel",
                "text": "Arena",
                "visible": True,
            }],
        })
        proof = cm._marketing_label_proof(state)
        self.assertTrue(proof["passed"], msg=f"TextRender-only entry should be filtered: {proof}")
        self.assertEqual(proof["text_label_violations"], [])
        self.assertEqual(len(proof["text_label_components_suppressed_by_show_flag"]), 1)

    def test_marketing_label_proof_rejects_visible_pickup_prompt(self):
        state = _clean_marketing_state(widgets=[
            {
                "name": "PickupPrompt",
                "class": "MordecaiPickupPromptWidget",
                "visible": True,
                "texts": ["Pick up Iron Ore", "Inventory"],
            },
        ])
        proof = cm._marketing_label_proof(state)
        self.assertFalse(proof["passed"], msg=f"visible Pick up prompt must FAIL: {proof}")
        self.assertTrue(proof.get("pickup_prompt_violations"))

    def test_manifest_uses_grey_box_test_map_not_dressed(self):
        src_path = os.path.join(SCRIPTS_DIR, "capture_us110_marketing.py")
        with open(src_path, encoding="utf-8") as stream:
            src = stream.read()
        self.assertNotIn("dressed", src.lower(), "manifest must describe grey-box test map, not dressed")

    def test_capture_extra_args_sets_marketing_and_benchmark_flags(self):
        args = cm._capture_extra_args(movie_dir="C:/tmp/raw", frame_limit=270, freeze_ai=True)
        self.assertIn("-MordecaiMarketingCapture", args)
        self.assertIn("-NOSCREENMESSAGES", args)
        self.assertIn("-BENCHMARK", args)
        self.assertIn("-FPS=30", args)
        self.assertIn("-MarketingFrameCapture", args)
        self.assertIn("-MarketingFrameLimit=270", args)

    def test_check_no_pink_edge_frame_passes_clean_and_rejects_vital_pink_border(self):
        import tempfile
        from PIL import Image

        with tempfile.TemporaryDirectory() as tmp:
            clean_path = os.path.join(tmp, "clean.png")
            Image.new("RGB", (120, 80), (160, 155, 148)).save(clean_path)
            res_clean = cm._check_no_pink_edge_frame(clean_path)
            self.assertTrue(res_clean["passed"], res_clean)
            self.assertEqual(res_clean["pink_edge_pixels"], 0)

            pink_path = os.path.join(tmp, "pink.png")
            img = Image.new("RGB", (120, 80), (160, 155, 148))
            px = img.load()
            for x in range(120):
                px[x, 0] = (255, 111, 145)  # Tin Tally vital pink (#FF6F91)
                px[x, 1] = (255, 143, 171)  # #FF8FAB
            img.save(pink_path)
            res_pink = cm._check_no_pink_edge_frame(pink_path)
            self.assertFalse(res_pink["passed"], res_pink)
            self.assertGreater(res_pink["pink_edge_pixels"], 16)

    def test_count_crit_starburst_gold_pixels_counts_central_gold_and_ignores_hud_margins(self):
        import tempfile
        from PIL import Image

        with tempfile.TemporaryDirectory() as tmp:
            # Gold only in top HUD margin (y < 110) must not be counted
            hud_only = os.path.join(tmp, "hud_only.png")
            img = Image.new("RGB", (600, 400), (165, 160, 154))
            px = img.load()
            for y in range(20, 80):
                for x in range(200, 260):
                    px[x, y] = (242, 201, 76)  # #F2C94C
            img.save(hud_only)
            self.assertEqual(cm._count_crit_starburst_gold_pixels(hud_only), 0)

            # Gold starburst in central gameplay region must be counted
            center_gold = os.path.join(tmp, "center_gold.png")
            img2 = Image.new("RGB", (600, 400), (165, 160, 154))
            px2 = img2.load()
            for y in range(150, 170):
                for x in range(250, 270):
                    px2[x, y] = (255, 224, 102)  # #FFE066
            img2.save(center_gold)
            self.assertEqual(cm._count_crit_starburst_gold_pixels(center_gold), 400)

    def test_check_starburst_non_yellow_background_passes_grey_and_rejects_yellow(self):
        import tempfile
        from PIL import Image

        with tempfile.TemporaryDirectory() as tmp:
            grey_bg = os.path.join(tmp, "grey_bg.png")
            img = Image.new("RGB", (600, 400), (170, 165, 158))
            px = img.load()
            for y in range(160, 180):
                for x in range(250, 270):
                    px[x, y] = (242, 201, 76)
            img.save(grey_bg)
            res_ok = cm._check_starburst_non_yellow_background(grey_bg)
            self.assertTrue(res_ok["passed"], res_ok)

            yellow_bg = os.path.join(tmp, "yellow_bg.png")
            img2 = Image.new("RGB", (600, 400), (255, 239, 156))
            px2 = img2.load()
            for y in range(160, 180):
                for x in range(250, 270):
                    px2[x, y] = (242, 201, 76)
            img2.save(yellow_bg)
            res_bad = cm._check_starburst_non_yellow_background(yellow_bg)
            self.assertFalse(res_bad["passed"], res_bad)

    def test_check_starburst_non_yellow_background_enforces_008_inside_threshold(self):
        import tempfile
        from PIL import Image

        with tempfile.TemporaryDirectory() as tmp:
            # 100x100 starburst region (10000 px): 4000 gold + 540 yellow (~9.0% of 6000 non-gold) + 5460 grey.
            # Must FAIL under tightened inside_yellow_bg_ratio <= 0.08 (would have passed at 0.10).
            p = os.path.join(tmp, "inside_009.png")
            img = Image.new("RGB", (600, 400), (170, 165, 158))
            px = img.load()
            for dy in range(100):
                for dx in range(100):
                    x, y = 220 + dx, 140 + dy
                    if dy < 40:
                        px[x, y] = (242, 201, 76)  # gold
                    elif dy == 40 and dx < 100 or (41 <= dy <= 44 and dx < 100) or (dy == 45 and dx < 40):
                        px[x, y] = (255, 239, 156)  # yellow bg: 540 / 6000 = 0.09
            img.save(p)
            res = cm._check_starburst_non_yellow_background(p, starburst_rect=[220, 140, 100, 100])
            self.assertGreater(res["inside_yellow_bg_ratio"], 0.08, res)
            self.assertLess(res["inside_yellow_bg_ratio"], 0.10, res)
            self.assertFalse(res["passed"], res)

    def test_marketing_label_proof_crit_window_requires_collapsed_tag_column_and_riposte_only(self):
        # Valid: critical_brackets_visible=True, tag_column_visible=False, Riposte/keycap text only
        good_state = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Attacker",
                "visible": True,
                "critical_brackets_visible": True,
                "riposte_visible": True,
                "tag_column_visible": False,
                "texts": ["Riposte"],
            },
        ])
        ok = cm._marketing_label_proof(good_state, allow_crit_brackets=True)
        self.assertTrue(ok["passed"], ok)

        # Invalid: tag_column_visible=True (enemy tag column not collapsed)
        bad_col = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Attacker",
                "visible": True,
                "critical_brackets_visible": True,
                "tag_column_visible": True,
                "texts": ["Riposte"],
            },
        ])
        res_col = cm._marketing_label_proof(bad_col, allow_crit_brackets=True)
        self.assertFalse(res_col["passed"], res_col)

        # Invalid: non-Riposte text leaked (enemy name / Broken x1.5 / overflow)
        for leaked in ("Frontliner", "Broken \u00d71.5", "Down \u00d72.0", "+2"):
            bad_txt = _clean_marketing_state(widgets=[
                {
                    "class": "MordecaiEnemyIndicatorWidget",
                    "name": "EnemyTag_Attacker",
                    "visible": True,
                    "critical_brackets_visible": True,
                    "tag_column_visible": False,
                    "texts": ["Riposte", leaked],
                },
            ])
            res_txt = cm._marketing_label_proof(bad_txt, allow_crit_brackets=True)
            self.assertFalse(res_txt["passed"], f"leaked text {leaked!r} should fail: {res_txt}")

        # Invalid: another visible EnemyIndicatorWidget without critical brackets
        bad_extra = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Attacker",
                "visible": True,
                "critical_brackets_visible": True,
                "tag_column_visible": False,
                "texts": ["Riposte"],
            },
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Dummy",
                "visible": True,
                "critical_brackets_visible": False,
                "tag_column_visible": True,
                "texts": ["Test Dummy"],
            },
        ])
        res_extra = cm._marketing_label_proof(bad_extra, allow_crit_brackets=True)
        self.assertFalse(res_extra["passed"], res_extra)

        # Collapsed zero-footprint non-crit enemy indicator alongside live crit indicator passes
        with_collapsed_dummy = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "MordecaiEnemyIndicatorWidget_Dummy",
                "actor": "BP_MordecaiEnemy_TestDummy_C_1",
                "visible": True,
                "critical_brackets_visible": False,
                "riposte_visible": False,
                "tag_column_visible": False,
                "rect": [2157.4, 564.2, 0, 0],
                "texts": [],
            },
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "MordecaiEnemyIndicatorWidget_Attacker",
                "actor": "BP_MordecaiEnemy_TestAttacker_C_1",
                "visible": True,
                "critical_brackets_visible": True,
                "riposte_visible": True,
                "tag_column_visible": False,
                "rect": [960, 276.6, 0, 0],
                "texts": ["Riposte"],
            },
        ])
        res_collapsed = cm._marketing_label_proof(with_collapsed_dummy, allow_crit_brackets=True)
        self.assertTrue(res_collapsed["passed"], res_collapsed)

    def test_starburst_overlaps_bracket_corner_detects_corner_hit_and_clear_space(self):
        brackets = [900, 400, 120, 160]
        # Overlaps top-left corner [900..924, 400..424]
        self.assertTrue(cm._starburst_overlaps_bracket_corner([860, 360, 60, 60], brackets))
        # Cleanly clear above brackets
        self.assertFalse(cm._starburst_overlaps_bracket_corner([930, 300, 60, 60], brackets))
        # Cleanly clear to the left of brackets
        self.assertFalse(cm._starburst_overlaps_bracket_corner([800, 440, 60, 60], brackets))

    def test_marketing_label_proof_crit_window_requires_riposte_visible_and_text(self):
        # Missing riposte_visible (False) must FAIL even when critical_brackets_visible is True
        no_riposte_flag = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Attacker",
                "visible": True,
                "critical_brackets_visible": True,
                "riposte_visible": False,
                "tag_column_visible": False,
                "texts": ["Riposte"],
            },
        ])
        res_flag = cm._marketing_label_proof(no_riposte_flag, allow_crit_brackets=True)
        self.assertFalse(res_flag["passed"], f"riposte_visible=False must FAIL: {res_flag}")
        self.assertFalse(res_flag.get("riposte_shown", False))

        # Missing "Riposte" text must FAIL even when riposte_visible is True
        no_riposte_text = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Attacker",
                "visible": True,
                "critical_brackets_visible": True,
                "riposte_visible": True,
                "tag_column_visible": False,
                "texts": ["F"],
            },
        ])
        res_text = cm._marketing_label_proof(no_riposte_text, allow_crit_brackets=True)
        self.assertFalse(res_text["passed"], f"missing 'Riposte' text must FAIL: {res_text}")
        self.assertFalse(res_text.get("riposte_shown", False))

        # Valid: critical_brackets_visible=True, riposte_visible=True, tag_column_visible=False, "Riposte" present
        valid = _clean_marketing_state(widgets=[
            {
                "class": "MordecaiEnemyIndicatorWidget",
                "name": "EnemyTag_Attacker",
                "visible": True,
                "critical_brackets_visible": True,
                "riposte_visible": True,
                "tag_column_visible": False,
                "texts": ["Riposte"],
            },
        ])
        res_ok = cm._marketing_label_proof(valid, allow_crit_brackets=True)
        self.assertTrue(res_ok["passed"], res_ok)
        self.assertTrue(res_ok.get("riposte_shown"))

    def test_marketing_label_proof_require_damage_pops_rejects_zero_pops(self):
        no_pops = _clean_marketing_state(widgets=[])
        res_zero = cm._marketing_label_proof(no_pops, require_damage_pops=True)
        self.assertFalse(res_zero["passed"], f"zero damage pops must FAIL when required: {res_zero}")
        self.assertEqual(res_zero["visible_damage_pops"], 0)

        one_pop = _clean_marketing_state(widgets=[
            {
                "name": "DamagePop_00",
                "class": "MordecaiDamagePopWidget",
                "visible": True,
                "texts": ["20"],
                "sequence_id": 1,
            },
        ])
        res_one = cm._marketing_label_proof(one_pop, require_damage_pops=True)
        self.assertTrue(res_one["passed"], res_one)
        self.assertEqual(res_one["visible_damage_pops"], 1)

    def test_actor_is_dead_handles_dict_and_numeric_health(self):
        self.assertTrue(cm._actor_is_dead(None))
        self.assertTrue(cm._actor_is_dead({"is_dead": True, "health": {"current": 100, "max": 200}}))
        self.assertTrue(cm._actor_is_dead({"health": {"current": 0, "max": 200}}))
        self.assertFalse(cm._actor_is_dead({"health": {"current": 180, "max": 200}}))
        self.assertTrue(cm._actor_is_dead({"health": 0}))
        self.assertFalse(cm._actor_is_dead({"health": 50.0}))


if __name__ == "__main__":
    unittest.main()
