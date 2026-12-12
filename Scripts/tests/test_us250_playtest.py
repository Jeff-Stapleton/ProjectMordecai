"""Offline unit tests for Scripts/playtests/us250_pause_veil_ring.py (no game launched)."""

import os
import sys
import tempfile
import unittest

from PIL import Image, ImageDraw

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
PLAYTESTS_DIR = os.path.join(SCRIPTS_DIR, "playtests")
for p in (SCRIPTS_DIR, PLAYTESTS_DIR, TESTS_DIR):
    if p not in sys.path:
        sys.path.insert(0, p)

import us250_pause_veil_ring as us250  # noqa: E402


class TestUs250PromptPixelCheck(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.prompt_box = [460.0, 656.0, 480.0, 40.0]

    def tearDown(self):
        self.tmp.cleanup()

    def _make_frame(self, name, *, bg_rgb, draw_enamel_prompt=False, draw_veiled_prompt=False):
        path = os.path.join(self.tmp.name, name)
        img = Image.new("RGB", (1280, 720), bg_rgb)
        draw = ImageDraw.Draw(img)
        px, py, pw, ph = self.prompt_box
        x0 = int(px + pw * us250.PROMPT_TAG_X0_FRAC) + 4
        x1 = int(px + pw * us250.PROMPT_TAG_X1_FRAC) - 4
        if draw_enamel_prompt:
            draw.rectangle([x0, int(py) + 4, x1, int(py + ph) - 4], fill=(244, 236, 216), outline=(28, 23, 18), width=2)
        elif draw_veiled_prompt:
            # Simulates an unhidden enamel prompt bleeding through a 72% dark pause veil.
            draw.rectangle([x0, int(py) + 4, x1, int(py + ph) - 4], fill=(92, 86, 78), outline=(18, 15, 12), width=2)
        img.save(path)
        return path

    def test_pre_pause_enamel_prompt_detected_visible(self):
        path = self._make_frame("pre.png", bg_rgb=(90, 82, 74), draw_enamel_prompt=True)
        metrics = us250.measure_prompt_tag_pixels(path, self.prompt_box)
        self.assertTrue(metrics["prompt_visible"], msg=f"expected visible prompt: {metrics}")
        self.assertFalse(metrics["prompt_hidden"], msg=f"visible prompt must not pass hidden check: {metrics}")

    def test_clean_veiled_floor_detected_hidden(self):
        path = self._make_frame("paused_clean.png", bg_rgb=(36, 32, 28), draw_enamel_prompt=False)
        metrics = us250.measure_prompt_tag_pixels(path, self.prompt_box)
        self.assertTrue(metrics["prompt_hidden"], msg=f"clean veiled floor should pass hidden check: {metrics}")
        self.assertFalse(metrics["prompt_visible"], msg=f"clean veiled floor must not appear visible: {metrics}")

    def test_veiled_prompt_bleed_through_fails_hidden_check(self):
        path = self._make_frame("paused_bleed.png", bg_rgb=(36, 32, 28), draw_veiled_prompt=True)
        metrics = us250.measure_prompt_tag_pixels(path, self.prompt_box)
        self.assertFalse(metrics["prompt_hidden"], msg=f"veiled prompt bleed-through must FAIL hidden check: {metrics}")


class TestUs250PlanAndStateChecks(unittest.TestCase):
    def test_plan_covers_all_five_acs(self):
        proven = {ac for step in us250.PauseVeilAndRingPlaytest.PLAN for ac in step.proves}
        self.assertEqual(proven, {"AC-250.1", "AC-250.2", "AC-250.3", "AC-250.4", "AC-250.5"})

    def test_state_checker_detects_visible_and_hidden_correctly(self):
        run = us250.PauseVeilAndRingPlaytest.__new__(us250.PauseVeilAndRingPlaytest)
        visible_state = {
            "pickups": {
                "prompt": {
                    "visible": True,
                    "text": "Pick up Health Potion",
                    "hint_visible": True,
                    "interact_keycap": {"visible": True},
                }
            },
            "actors": [{
                "label": us250.HEALTH_POTION_LABEL,
                "text_labels": [{"component": "NameTag", "visible": True, "state": "focused", "text": "Health Potion"}],
            }],
        }
        self.assertEqual(run._check_prompt_and_nametag_state(visible_state, expect_visible=True), [])
        self.assertNotEqual(run._check_prompt_and_nametag_state(visible_state, expect_visible=False), [])

        hidden_state = {
            "pickups": {
                "prompt": {
                    "visible": False,
                    "text": "Pick up Health Potion",
                    "hint_visible": True,
                    "interact_keycap": {"visible": False},
                }
            },
            "actors": [{
                "label": us250.HEALTH_POTION_LABEL,
                "text_labels": [{"component": "NameTag", "visible": False, "state": "focused", "text": "Health Potion"}],
            }],
        }
        self.assertEqual(run._check_prompt_and_nametag_state(hidden_state, expect_visible=False), [])
        self.assertNotEqual(run._check_prompt_and_nametag_state(hidden_state, expect_visible=True), [])


if __name__ == "__main__":
    unittest.main()
