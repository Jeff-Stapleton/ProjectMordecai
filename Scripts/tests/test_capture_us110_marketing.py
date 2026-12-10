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


if __name__ == "__main__":
    unittest.main()
