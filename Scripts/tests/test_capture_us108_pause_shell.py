"""Offline unit tests for Scripts/capture_us108_pause_shell.py (US-242 / issue #242).

Exercises image_stats, tightened image_diff, focus-ring column coverage detection
(keyboard focus visible vs mouse click hidden), real hud_present_under_veil state
checks, and pixel-level HUD-under-veil verification using synthetic Pillow PNGs.
Never launches the game or the editor.
"""

import os
import sys
import tempfile
import unittest

from PIL import Image, ImageDraw

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import capture_us108_pause_shell as cap  # noqa: E402


def _save_solid(path, size, rgb):
    img = Image.new("RGB", size, rgb)
    img.save(path)


def _save_tab_with_optional_ring(path, tab_box, ring_rgb=None, keyline_rgb=(15, 20, 24), bg_rgb=(22, 54, 52)):
    """Render a synthetic 1920x1080 frame with a pause tab and optional open-bottom focus ring."""
    img = Image.new("RGB", (1920, 1080), bg_rgb)
    draw = ImageDraw.Draw(img)
    # Add varied HUD-like block in top-left so image_stats reports non-blank
    draw.rectangle([32, 32, 488, 184], fill=(40, 90, 80), outline=(239, 226, 194), width=3)
    draw.rectangle([50, 60, 300, 84], fill=(220, 90, 120))
    bx, by, bw, bh = tab_box
    x0, y0, x1, y1 = int(bx), int(by), int(bx + bw), int(by + bh)
    # Draw tab body
    draw.rectangle([x0, y0, x1, y1], fill=(251, 243, 225), outline=(15, 20, 24), width=3)
    if ring_rgb is not None:
        # 2 px outer keyline at top-5..top-3, 3 px focus stroke at top-3..top
        draw.rectangle([x0 - 5, y0 - 5, x1 + 5, y0 - 3], fill=keyline_rgb)
        draw.rectangle([x0 - 3, y0 - 3, x1 + 3, y0], fill=ring_rgb)
    img.save(path)


class TestCaptureUs108PauseShell(unittest.TestCase):
    def test_image_diff_rejects_tiny_3pct_diff_and_accepts_real_theme_diff(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = os.path.join(tmp, "base.png")
            tiny = os.path.join(tmp, "tiny.png")
            other = os.path.join(tmp, "other.png")

            _save_solid(base, (200, 100), (22, 54, 52))
            img_tiny = Image.new("RGB", (200, 100), (22, 54, 52))
            # Mutate 3% of pixels (600 / 20000): must NOT pass tightened theme-distinct threshold
            ImageDraw.Draw(img_tiny).rectangle([0, 0, 29, 19], fill=(255, 255, 255))
            img_tiny.save(tiny)

            # High-contrast theme frame: nearly 100% pixels differ strongly
            _save_solid(other, (200, 100), (0, 0, 0))

            tiny_diff = cap.image_diff(base, tiny)
            self.assertFalse(
                tiny_diff["distinct"],
                f"3% diff must not count as distinct theme change: {tiny_diff}",
            )
            real_diff = cap.image_diff(base, other)
            self.assertTrue(
                real_diff["distinct"],
                f"Full Diorama vs HighContrast diff must count as distinct: {real_diff}",
            )
            self.assertGreaterEqual(cap.THEME_DISTINCT_MIN_RATIO, 0.25)

    def test_focus_closeup_detects_ring_on_keyboard_focus_and_rejects_mouse_click(self):
        tab_box = [900.0, 220.0, 200.0, 56.0]
        with tempfile.TemporaryDirectory() as tmp:
            diorama_on = os.path.join(tmp, "diorama_focus.png")
            hc_on = os.path.join(tmp, "hc_focus.png")
            mouse_off = os.path.join(tmp, "mouse_click.png")

            _save_tab_with_optional_ring(diorama_on, tab_box, ring_rgb=(255, 255, 255))
            _save_tab_with_optional_ring(hc_on, tab_box, ring_rgb=(255, 255, 0), bg_rgb=(0, 0, 0))
            _save_tab_with_optional_ring(mouse_off, tab_box, ring_rgb=None)

            d_stats = cap.crop_focus_closeup(diorama_on, os.path.join(tmp, "d_zoom.png"), tab_box, "Diorama")
            hc_stats = cap.crop_focus_closeup(hc_on, os.path.join(tmp, "hc_zoom.png"), tab_box, "HighContrast")
            m_stats = cap.crop_focus_closeup(mouse_off, os.path.join(tmp, "m_zoom.png"), tab_box, "Diorama")

            self.assertTrue(d_stats["focus_ring_detected"], d_stats)
            self.assertGreaterEqual(d_stats["focus_ring_coverage_pct"], 85.0)
            self.assertTrue(hc_stats["focus_ring_detected"], hc_stats)
            self.assertGreaterEqual(hc_stats["focus_ring_coverage_pct"], 85.0)

            self.assertFalse(m_stats["focus_ring_detected"], m_stats)
            self.assertLessEqual(m_stats["focus_ring_coverage_pct"], 5.0)

    def test_hud_present_under_veil_requires_visible_nonempty_hud_widget(self):
        # Hidden HUD widget or zero-sized box must NOT satisfy hud_present_under_veil.
        hidden_state = {
            "game": {"viewport_size": [1920, 1080]},
            "widgets": [
                {
                    "class": "MordecaiCombatHUDWidget",
                    "name": "HUD",
                    "visible": False,
                    "box": [0, 0, 1920, 1080],
                    "texts": ["100 / 100"],
                }
            ],
        }
        empty_box_state = {
            "game": {"viewport_size": [1920, 1080]},
            "widgets": [
                {
                    "class": "MordecaiCombatHUDWidget",
                    "name": "HUD",
                    "visible": True,
                    "box": [0, 0, 0, 0],
                    "texts": ["100 / 100"],
                }
            ],
        }
        live_state = {
            "game": {"viewport_size": [1920, 1080]},
            "widgets": [
                {
                    "class": "WBP_CombatHUD_C",
                    "name": "HUD",
                    "rect": [0, 0, 1920, 1080],
                    "texts": [],
                }
            ],
        }
        self.assertFalse(cap.measure_geometry(hidden_state)["hud_present_under_veil"])
        self.assertFalse(cap.measure_geometry(empty_box_state)["hud_present_under_veil"])
        self.assertTrue(cap.measure_geometry(live_state)["hud_present_under_veil"])

    def test_measure_geometry_derives_tab_box_from_live_center_when_rect_omitted(self):
        state = {
            "game": {"viewport_size": [1920, 1080]},
            "pause_menu": {"active_tab": "inventory"},
            "widgets": [
                {
                    "class": "MordecaiPauseMenuWidget",
                    "name": "Pause",
                    "rect": [0, 0, 1920, 1080],
                    "buttons": [
                        {"id": "character", "label": "Character", "center": [615.0, 251.0], "enabled": True},
                        {"id": "skills", "label": "Skills", "center": [792.5, 251.0], "enabled": True},
                        {"id": "feats", "label": "Feats", "center": [946.5, 251.0], "enabled": True},
                        {"id": "inventory", "label": "Inventory", "center": [1123.0, 248.0], "enabled": True},
                        {"id": "settings", "label": "Settings", "center": [1314.0, 251.0], "enabled": True},
                    ],
                }
            ],
        }
        geom = cap.measure_geometry(state)
        inv_box = geom["tab_buttons"]["inventory"]["box_px"]
        self.assertIsNotNone(inv_box)
        self.assertAlmostEqual(inv_box[1], 220.0, delta=0.5)
        self.assertAlmostEqual(inv_box[3], 56.0, delta=0.5)
        self.assertGreater(inv_box[0], 1020.0)
        self.assertLess(inv_box[0] + inv_box[2], 1230.0)

    def test_verify_hud_under_veil_pixels_distinguishes_translucent_veil_from_opaque_cover(self):
        with tempfile.TemporaryDirectory() as tmp:
            hud_path = os.path.join(tmp, "hud.png")
            veiled_path = os.path.join(tmp, "veiled.png")
            opaque_path = os.path.join(tmp, "opaque.png")

            # Live HUD with bright GaugePlate at top-left (32..450, 32..184)
            hud = Image.new("RGB", (1920, 1080), (140, 160, 130))
            d = ImageDraw.Draw(hud)
            d.rectangle([32, 32, 440, 184], fill=(22, 54, 52), outline=(239, 226, 194), width=4)
            d.rectangle([60, 60, 360, 86], fill=(255, 111, 145))
            d.rectangle([60, 100, 320, 118], fill=(76, 203, 110))
            hud.save(hud_path)

            # Translucent veil (72% dark ink over live HUD): darkened but preserves HUD contrast
            veiled = Image.blend(hud, Image.new("RGB", (1920, 1080), (15, 20, 24)), 0.72)
            veiled.save(veiled_path)

            # Solid opaque veil that hides the HUD completely
            _save_solid(opaque_path, (1920, 1080), (15, 20, 24))

            ok_res = cap.verify_hud_under_veil_pixels(hud_path, veiled_path)
            bad_res = cap.verify_hud_under_veil_pixels(hud_path, opaque_path)
            self.assertTrue(ok_res["hud_visible_under_veil"], ok_res)
            self.assertFalse(bad_res["hud_visible_under_veil"], bad_res)


if __name__ == "__main__":
    unittest.main()
