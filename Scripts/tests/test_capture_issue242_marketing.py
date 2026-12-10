"""Offline unit tests for Scripts/capture_issue242_marketing.py (US-242 Round 4).

Verifies manifest captions (#219 damage numbers visible, no 'midfight' mislabel,
'Hit 1' label mention) and honest overall_passed gating without launching the game.
"""

import os
import sys
import unittest

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import capture_issue242_marketing as mkt  # noqa: E402


def _make_passing_summary():
    return {
        "map": "/MordecaiCore/Game/Maps/DevTestMap",
        "allow_stale": False,
        "packaged_commit": "abcdef123456",
        "packaged_branch": "cursor/issue242-pause-polish",
        "packaged_dirty": False,
        "input_types_observed": ["MouseAndKeyboard"] * 9,
        "single_device_ok": True,
        "tab_holds": {
            tid: {"start_frame": i * 50, "end_frame": i * 50 + 49, "frames": 49, "seconds": 1.633, "passed": True}
            for i, tid in enumerate(mkt.TAB_SEQUENCE)
        },
        "tab_holds_ok": True,
        "label_proofs": [{"phase": "start", "passed": True}, {"phase": "end", "passed": True}],
        "pickup_prompt_checks": [
            {"phase": f"p{i}", "player_location": [-620.0, -200.0 + i * 50.0, 92.15], "prompts": []}
            for i in range(9)
        ],
        "open_space": {"checked_beats": 9, "coord_limit": 820.0, "violations": [], "passed": True},
        "stills": {
            mkt.STILL_1_FILENAME: {"passed": True, "width": 1920, "height": 1080},
            "still_02_pause_inventory.png": {"passed": True, "width": 1920, "height": 1080},
            "still_03_resumed_gameplay.png": {"passed": True, "width": 1920, "height": 1080},
        },
        "video": {
            "metadata": {
                "width": 1920,
                "height": 1080,
                "pixel_format": "yuv420p",
                "frame_rate": "30/1",
                "frame_count": 560,
                "duration_seconds": 18.667,
                "size_bytes": 1234567,
            },
            "metadata_passed": True,
            "samples": [{"passed": True, "best_source_psnr_db": 45.0}] * 9,
            "source_frame_count": 560,
            "motion": {"moving_pairs": 8, "passed": True},
            "temporal_continuity": {"moving_pairs": 180, "pair_count": 185, "moving_pair_ratio": 0.973, "passed": True},
            "mpdecimate": {"kept_frames": 260, "input_frames": 560, "unique_frame_ratio": 0.464, "passed": False},
            "passed": False,
        },
        "mpdecimate_non_hold": {
            "excluded_hold_frame_range": [130, 410],
            "input_frames": 280,
            "kept_frames": 266,
            "unique_frame_ratio": 0.95,
            "minimum_unique_frame_ratio": 0.9,
            "passed": True,
        },
        "video_full_clip_mpdecimate_passed": False,
        "blackdetect": {"black_count": 0, "passed": True},
        "still_01_has_hit1_label": True,
        "overall_passed": True,
    }


class TestCaptureIssue242Marketing(unittest.TestCase):
    def test_still_01_not_named_midfight_and_mentions_hit1_and_correct_219_note(self):
        self.assertNotIn("midfight", mkt.STILL_1_FILENAME.lower())
        summary = _make_passing_summary()
        md = mkt._build_manifest_md(summary)
        self.assertNotIn("midfight", md.lower(), "Manifest must not call still 1 'midfight' without a fight")
        self.assertIn("Hit 1", md, "Manifest must mention the 'Hit 1' combo label")
        self.assertIn(
            "No damage is dealt in this clip, so no damage pops appear; pop visibility in marketing captures is tracked in #219 / US-110.",
            md,
            "Manifest must accurately state no damage is dealt and track pop visibility in #219 / US-110",
        )
        self.assertNotIn("damage numbers stay visible", md.lower())
        self.assertNotIn("damage and heal popups are hidden", md.lower())
        self.assertNotIn("fixes #219", md.lower())
        self.assertNotIn("closes #219", md.lower())
        self.assertNotIn("pickup-free", md.lower(), "Southern lane has visible pickup props; only labels/prompts are hidden")
        self.assertIn("pickup props", md.lower())

    def test_hit1_label_requires_exact_match_and_fallback_caption_says_not_found(self):
        self.assertTrue(mkt._has_hit1_label({"widgets": [{"visible": True, "texts": ["Hit 1"]}]}))
        self.assertTrue(mkt._has_hit1_label({"widgets": [{"visible": True, "texts": ["  HIT 1  "]}]}))
        self.assertFalse(mkt._has_hit1_label({"widgets": [{"visible": True, "texts": ["Hit 10"]}]}))
        self.assertFalse(mkt._has_hit1_label({"widgets": [{"visible": True, "texts": ["Hit 11"]}]}))
        self.assertFalse(mkt._has_hit1_label({"widgets": [{"visible": True, "texts": ["Hit 2"]}]}))
        self.assertFalse(mkt._has_hit1_label({"widgets": [{"visible": False, "texts": ["Hit 1"]}]}))

        summary = _make_passing_summary()
        summary["still_01_has_hit1_label"] = False
        md = mkt._build_manifest_md(summary)
        self.assertIn("not found", md.lower(), "Fallback caption must explicitly say Hit 1 pill was not found")

    def test_stage_axis_leg_raises_loudly_when_target_not_reached(self):
        class _FakeBridge:
            def __init__(self, locations):
                self._locations = list(locations)
                self._idx = 0
                self.waits = 0

            def state(self, sections):
                loc = self._locations[min(self._idx, len(self._locations) - 1)]
                self._idx += 1
                return {"player": {"location": loc}}

            def wait(self, _s):
                self.waits += 1

        held = []
        # Never reaches X <= -600.0 -> must raise RuntimeError loudly.
        stuck_bridge = _FakeBridge([[-100.0, 0.0, 92.0]] * 5)
        with self.assertRaises(RuntimeError):
            mkt._stage_axis_leg(
                stuck_bridge,
                held.append,
                "S",
                axis_idx=0,
                target_max=-600.0,
                max_polls=5,
                poll_s=0.0,
            )

        # Reaches Y <= -380.0 on poll 3 -> returns location cleanly.
        moving_bridge = _FakeBridge([[-620.0, -100.0, 92.0], [-620.0, -250.0, 92.0], [-620.0, -410.0, 92.0]])
        loc = mkt._stage_axis_leg(
            moving_bridge,
            held.append,
            "A",
            axis_idx=1,
            target_max=-380.0,
            max_polls=5,
            poll_s=0.0,
        )
        self.assertEqual(loc, [-620.0, -410.0, 92.0])

    def test_compute_overall_passed_requires_all_gates_honestly(self):
        base = _make_passing_summary()
        self.assertTrue(mkt._compute_overall_passed(base))

        # Failing any gate must fail overall_passed.
        cases = [
            ("allow_stale", lambda s: s.__setitem__("allow_stale", True)),
            ("packaged_dirty", lambda s: s.__setitem__("packaged_dirty", True)),
            ("single_device_ok", lambda s: s.__setitem__("single_device_ok", False)),
            ("tab_holds_ok", lambda s: s.__setitem__("tab_holds_ok", False)),
            ("empty_label_proofs", lambda s: s.__setitem__("label_proofs", [])),
            ("pickup_prompt_visible", lambda s: s["pickup_prompt_checks"][0].__setitem__("prompts", ["Pick up Sword"])),
            ("missing_still", lambda s: s["stills"].pop("still_03_resumed_gameplay.png")),
            ("metadata_passed_false", lambda s: s["video"].__setitem__("metadata_passed", False)),
            ("empty_samples", lambda s: s["video"].__setitem__("samples", [])),
            (
                "sample_failed",
                lambda s: s["video"].__setitem__(
                    "samples",
                    [{"passed": True, "best_source_psnr_db": 45.0}, {"passed": False, "best_source_psnr_db": 10.0}],
                ),
            ),
            ("mpdecimate_non_hold_failed", lambda s: s["mpdecimate_non_hold"].__setitem__("passed", False)),
            ("mpdecimate_non_hold_below_090", lambda s: s["mpdecimate_non_hold"].__setitem__("minimum_unique_frame_ratio", 0.7)),
            ("blackdetect_failed", lambda s: s["blackdetect"].__setitem__("passed", False)),
            ("motion_failed", lambda s: s["video"]["motion"].__setitem__("passed", False)),
            ("continuity_failed", lambda s: s["video"]["temporal_continuity"].__setitem__("passed", False)),
            ("open_space_failed", lambda s: s["open_space"].__setitem__("passed", False)),
        ]
        for name, mutate in cases:
            with self.subTest(gate=name):
                s = _make_passing_summary()
                mutate(s)
                self.assertFalse(mkt._compute_overall_passed(s), f"Gate {name} must fail overall_passed")

    def test_check_open_space_rejects_wall_pinned_coordinates(self):
        wall_checks = [
            {"phase": f"p{i}", "player_location": [-934.867, -200.0 + i * 50.0, 92.15], "prompts": []}
            for i in range(9)
        ]
        res = mkt._check_open_space(wall_checks)
        self.assertFalse(res["passed"])
        self.assertEqual(len(res["violations"]), 9)

        open_checks = [
            {"phase": f"p{i}", "player_location": [-620.0, -400.0 + i * 80.0, 92.15], "prompts": []}
            for i in range(9)
        ]
        res_ok = mkt._check_open_space(open_checks)
        self.assertTrue(res_ok["passed"])
        self.assertEqual(res_ok["violations"], [])


if __name__ == "__main__":
    unittest.main()
