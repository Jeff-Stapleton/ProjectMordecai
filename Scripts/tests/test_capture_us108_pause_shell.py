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

    def test_s5_veil_darkening_factor_rejects_undimmed_and_pitch_black(self):
        with tempfile.TemporaryDirectory() as tmp:
            hud_path = os.path.join(tmp, "hud.png")
            undimmed_path = os.path.join(tmp, "undimmed.png")
            pitch_black_path = os.path.join(tmp, "black.png")
            hud = Image.new("RGB", (1920, 1080), (140, 160, 130))
            d = ImageDraw.Draw(hud)
            d.rectangle([32, 32, 440, 184], fill=(60, 100, 95), outline=(239, 226, 194), width=4)
            hud.save(hud_path)
            # Barely darkened (0.95x luma): not a real translucent veil
            Image.blend(hud, Image.new("RGB", (1920, 1080), (0, 0, 0)), 0.04).save(undimmed_path)
            # Pitch black (0.01x luma): opaque cover
            Image.blend(hud, Image.new("RGB", (1920, 1080), (0, 0, 0)), 0.99).save(pitch_black_path)
            u_res = cap.verify_hud_under_veil_pixels(hud_path, undimmed_path)
            b_res = cap.verify_hud_under_veil_pixels(hud_path, pitch_black_path)
            self.assertIn("darkening_ratio", u_res)
            self.assertFalse(u_res["hud_visible_under_veil"], u_res)
            self.assertFalse(b_res["hud_visible_under_veil"], b_res)

    def test_s5_whole_tab_bar_mouse_ring_catches_ring_on_other_tab(self):
        tab_boxes = {
            "character": [529.0, 226.0, 171.0, 50.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 220.0, 148.0, 56.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        with tempfile.TemporaryDirectory() as tmp:
            stray = os.path.join(tmp, "stray_ring.png")
            # Clicked Feats (no ring on Feats), but stray ring lingers on Inventory!
            _save_tab_with_optional_ring(stray, tab_boxes["inventory"], ring_rgb=(255, 255, 255))
            res = cap.measure_tab_bar_focus_rings(stray, tab_boxes, "Diorama")
            self.assertFalse(res["all_hidden"], res)
            self.assertGreaterEqual(res["per_tab"]["inventory"]["focus_ring_coverage_pct"], 80.0)
            self.assertLessEqual(res["per_tab"]["feats"]["focus_ring_coverage_pct"], 5.0)

    def test_s5_theme_diff_plate_and_tab_bar_rejects_background_only_diff(self):
        with tempfile.TemporaryDirectory() as tmp:
            a = os.path.join(tmp, "a.png")
            b = os.path.join(tmp, "b.png")
            img_a = Image.new("RGB", (1920, 1080), (10, 20, 30))
            img_b = Image.new("RGB", (1920, 1080), (220, 220, 220))
            # Identical pause shell plate & tab bar (460..1460, 220..860) in both images!
            for im in (img_a, img_b):
                ImageDraw.Draw(im).rectangle([460, 220, 1460, 860], fill=(30, 62, 60))
            img_a.save(a)
            img_b.save(b)
            ui_diff = cap.image_diff(a, b, crop_box_1080=cap.PAUSE_UI_CROP_1080)
            self.assertFalse(ui_diff["distinct"], f"Background-only diff must fail plate+tab-bar check: {ui_diff}")

    def test_s6_tab_glyph_regions_detect_drawn_glyphs_and_reject_blank_tabs(self):
        tab_boxes = {
            "character": [529.0, 220.0, 171.0, 56.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 226.0, 148.0, 50.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        with tempfile.TemporaryDirectory() as tmp:
            blank = os.path.join(tmp, "blank_tabs.png")
            with_glyphs = os.path.join(tmp, "glyph_tabs.png")
            img_blank = Image.new("RGB", (1920, 1080), (22, 54, 52))
            img_glyph = Image.new("RGB", (1920, 1080), (22, 54, 52))
            db = ImageDraw.Draw(img_blank)
            dg = ImageDraw.Draw(img_glyph)
            for tid, (bx, by, bw, bh) in tab_boxes.items():
                fill = (251, 243, 225) if tid == "character" else (34, 72, 70)
                db.rectangle([bx, by, bx + bw, by + bh], fill=fill)
                dg.rectangle([bx, by, bx + bw, by + bh], fill=fill)
                # Draw a high-contrast 24x24 glyph on the left inside each tab
                gx = int(bx + 18)
                gy = int(by + (bh - 24) / 2)
                gcol = (15, 20, 24) if tid == "character" else (210, 220, 215)
                dg.ellipse([gx, gy, gx + 24, gy + 24], fill=gcol)
            img_blank.save(blank)
            img_glyph.save(with_glyphs)
            bad = cap.verify_tab_glyph_regions(blank, tab_boxes)
            good = cap.verify_tab_glyph_regions(with_glyphs, tab_boxes)
            self.assertFalse(bad["all_glyphs_present"], bad)
            self.assertTrue(good["all_glyphs_present"], good)

    def test_measure_geometry_hovered_inactive_tab_is_53px_not_56px_active(self):
        state = {
            "game": {"viewport_size": [1920, 1080]},
            "pause_menu": {"active_tab": "character"},
            "widgets": [
                {
                    "class": "MordecaiPauseMenuWidget",
                    "name": "Pause",
                    "rect": [0, 0, 1920, 1080],
                    "buttons": [
                        {"id": "character", "label": "Character", "center": [615.0, 248.0], "enabled": True},
                        {"id": "skills", "label": "Skills", "center": [792.5, 249.5], "enabled": True},
                        {"id": "feats", "label": "Feats", "center": [946.5, 251.0], "enabled": True},
                        {"id": "inventory", "label": "Inventory", "center": [1123.0, 251.0], "enabled": True},
                        {"id": "settings", "label": "Settings", "center": [1314.0, 251.0], "enabled": True},
                    ],
                }
            ],
        }
        geom = cap.measure_geometry(state)
        skills_box = geom["tab_buttons"]["skills"]["box_px"]
        self.assertAlmostEqual(skills_box[3], 53.0, delta=0.5, msg=f"Hovered inactive tab must be 53 px, not 56 px: {skills_box}")
        self.assertAlmostEqual(skills_box[1], 223.0, delta=0.5, msg=f"Hovered inactive tab top must be 223 px: {skills_box}")

    def test_s5_whole_tab_bar_mouse_ring_rejects_blank_and_uniform_frames(self):
        tab_boxes = {
            "character": [529.0, 226.0, 171.0, 50.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 220.0, 148.0, 56.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        with tempfile.TemporaryDirectory() as tmp:
            for name, rgb in (("black", (0, 0, 0)), ("grey", (128, 128, 128))):
                with self.subTest(frame=name):
                    p = os.path.join(tmp, f"{name}.png")
                    _save_solid(p, (1920, 1080), rgb)
                    res = cap.measure_tab_bar_focus_rings(p, tab_boxes, "Diorama")
                    self.assertFalse(res["all_hidden"], f"Blank {name} frame must NOT pass all_hidden: {res}")
                    self.assertFalse(res.get("tab_bar_present"), f"Blank {name} frame must NOT report tab_bar_present: {res}")

    def test_s6_tab_glyph_regions_rejects_label_without_glyph(self):
        tab_boxes = {
            "character": [529.0, 220.0, 171.0, 56.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 226.0, 148.0, 50.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        with tempfile.TemporaryDirectory() as tmp:
            p = os.path.join(tmp, "label_only.png")
            img = Image.new("RGB", (1920, 1080), (22, 54, 52))
            draw = ImageDraw.Draw(img)
            for tid, (bx, by, bw, bh) in tab_boxes.items():
                fill = (251, 243, 225) if tid == "character" else (34, 72, 70)
                draw.rectangle([bx, by, bx + bw, by + bh], fill=fill, outline=(15, 20, 24), width=3)
                # Draw high-contrast label starting at x+48, with NO glyph in [x+16..x+40].
                lcol = (15, 20, 24) if tid == "character" else (255, 248, 234)
                draw.rectangle([bx + 48, by + 16, bx + bw - 16, by + bh - 16], fill=lcol)
            img.save(p)
            res = cap.verify_tab_glyph_regions(p, tab_boxes)
            self.assertFalse(res["all_glyphs_present"], f"Label at x+48 without glyph must fail S6: {res}")

    def test_main_assertions_fail_unconditionally_when_probes_missing(self):
        import json
        from unittest import mock

        empty_theme = {
            "theme": "Diorama",
            "marketing_presentation_clean": True,
            "screenshots": {},
            "tabs": {},
            "focus_probe": {},
            "mouse_probe": {},
            "hud_veil_pixels": {},
            "tab_glyph_regions": {},
            "gamepad_probe": {},
            "errors": [],
        }
        with tempfile.TemporaryDirectory() as tmp:
            with mock.patch.object(cap, "capture_theme", side_effect=lambda _d, t: dict(empty_theme, theme=t)), \
                    mock.patch.object(sys, "argv", ["capture_us108_pause_shell.py", "--out-dir", tmp]):
                rc = cap.main()
            self.assertEqual(rc, 1)
            with open(os.path.join(tmp, "pause_captures_report.json"), encoding="utf-8") as f:
                rep = json.load(f)
            failed_names = [a["name"] for a in rep["assertions"] if not a["passed"]]
            for needle in (
                "Diorama/focus_closeup: .tt-focus--own ring visible on keyboard focus",
                "Diorama/mouse_closeup: :focus-visible hides ring after mouse click",
                "Diorama/mouse_tab: S5 whole-tab-bar mouse ring check",
                "Diorama/focus_tab: stale hover on Settings cleared",
                "Diorama: HUD pixels remain visible under translucent veil",
                "Diorama: S6 leading glyph pixels drawn on all 5 tabs",
                "Diorama/gamepad_inventory: focus ring is on active Inventory tab",
            ):
                self.assertTrue(
                    any(needle in name for name in failed_names),
                    f"Expected unconditional FAIL assertion matching {needle!r}; got {failed_names}",
                )

    def test_s5_tab_bar_present_rejects_veil_tinted_noise_without_tab_bar(self):
        import random

        tab_boxes = {
            "character": [529.0, 226.0, 171.0, 50.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 220.0, 148.0, 56.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        rng = random.Random(24204)
        # Non-uniform veil-tinted scene noise (no tab bar drawn): bright veiled HUD + arena
        # background make frame_non_blank=True, while the tab-bar band contains noisy veil-darkened
        # pixels (mean luma >= 40, frequent pixels <= 45) that fooled the old loose ink check.
        img = Image.new("RGB", (1920, 1080), (42, 46, 48))
        draw = ImageDraw.Draw(img)
        draw.rectangle([32, 32, 488, 184], fill=(40, 90, 80), outline=(239, 226, 194), width=3)
        draw.rectangle([0, 540, 1920, 1080], fill=(70, 74, 72))
        px = img.load()
        for y in range(200, 300):
            for x in range(500, 1450):
                base = 38 + rng.randint(-20, 24)
                r = max(0, min(255, base + rng.randint(-4, 4)))
                g = max(0, min(255, base + 4 + rng.randint(-4, 4)))
                b = max(0, min(255, base + 6 + rng.randint(-4, 4)))
                px[x, y] = (r, g, b)
        with tempfile.TemporaryDirectory() as tmp:
            noise_path = os.path.join(tmp, "veil_noise.png")
            img.save(noise_path)
            res = cap.measure_tab_bar_focus_rings(noise_path, tab_boxes, "Diorama")
            self.assertTrue(res["frame_non_blank"], res)
            self.assertFalse(
                res["tab_bar_present"],
                f"Non-uniform veil-tinted noise with no tab bar must fail tab_bar_present: {res}",
            )
            self.assertFalse(res["all_hidden"], res)

    def test_s5_tab_bar_present_pins_ink_outline_coverage_criterion(self):
        tab_boxes = {
            "character": [529.0, 226.0, 171.0, 50.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 220.0, 148.0, 56.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        with tempfile.TemporaryDirectory() as tmp:
            # 1) All 5 tabs drawn with proper Diorama ink outline (15, 20, 24) + interior contrast -> PASS.
            good_path = os.path.join(tmp, "all_five_outlined.png")
            img_good = Image.new("RGB", (1920, 1080), (60, 63, 64))
            dg = ImageDraw.Draw(img_good)
            for tid, (bx, by, bw, bh) in tab_boxes.items():
                fill = (251, 243, 225) if tid == "feats" else (28, 64, 62)
                dg.rectangle([bx, by, bx + bw, by + bh], fill=fill, outline=(15, 20, 24), width=3)
            img_good.save(good_path)
            good_res = cap.measure_tab_bar_focus_rings(good_path, tab_boxes, "Diorama")
            self.assertTrue(good_res["tab_bar_present"], good_res)
            self.assertTrue(good_res["all_hidden"], good_res)

            # 2) Same 5 tabs with interior fills, but Feats is missing its top ink outline -> FAIL.
            missing_ink_path = os.path.join(tmp, "missing_feats_ink.png")
            img_bad = img_good.copy()
            db = ImageDraw.Draw(img_bad)
            bx, by, bw, bh = tab_boxes["feats"]
            db.rectangle([bx, by, bx + bw, by + bh], fill=(251, 243, 225))
            img_bad.save(missing_ink_path)
            bad_res = cap.measure_tab_bar_focus_rings(missing_ink_path, tab_boxes, "Diorama")
            self.assertFalse(bad_res["per_tab"]["feats"]["tab_outline_present"], bad_res["per_tab"]["feats"])
            self.assertFalse(bad_res["tab_bar_present"], bad_res)
            self.assertFalse(bad_res["all_hidden"], bad_res)

            # 3) Partial ink outline (< 75% coverage on Skills) -> FAIL.
            partial_ink_path = os.path.join(tmp, "partial_skills_ink.png")
            img_part = img_good.copy()
            dp = ImageDraw.Draw(img_part)
            sx0, sy0, sw, sh = tab_boxes["skills"]
            # Erase right 60% of Skills top border with interior fill so ink coverage is ~40%.
            dp.rectangle([sx0 + int(sw * 0.40), sy0, sx0 + sw, sy0 + 6], fill=(28, 64, 62))
            img_part.save(partial_ink_path)
            part_res = cap.measure_tab_bar_focus_rings(partial_ink_path, tab_boxes, "Diorama")
            self.assertFalse(part_res["per_tab"]["skills"]["tab_outline_present"], part_res["per_tab"]["skills"])
            self.assertFalse(part_res["tab_bar_present"], part_res)
            self.assertFalse(part_res["all_hidden"], part_res)

    def test_s5_tab_bar_present_high_contrast_positive_negative_and_unknown_theme(self):
        import random

        tab_boxes = {
            "character": [529.0, 226.0, 171.0, 50.0],
            "skills": [718.0, 226.0, 148.0, 50.0],
            "feats": [872.0, 220.0, 148.0, 56.0],
            "inventory": [1037.0, 226.0, 170.0, 50.0],
            "settings": [1221.0, 226.0, 185.0, 50.0],
        }
        # Ink lookup table must cover every theme declared in THEMES.
        self.assertEqual(set(cap.THEME_INK_SPEC.keys()), set(cap.THEMES))

        with tempfile.TemporaryDirectory() as tmp:
            # 1) HighContrast positive: 5 tabs outlined in (0, 0, 0) with high-contrast fill -> PASS.
            hc_good_path = os.path.join(tmp, "hc_good.png")
            img_hc_good = Image.new("RGB", (1920, 1080), (20, 20, 20))
            dh = ImageDraw.Draw(img_hc_good)
            for tid, (bx, by, bw, bh) in tab_boxes.items():
                fill = (255, 255, 255) if tid == "feats" else (180, 180, 180)
                dh.rectangle([bx, by, bx + bw, by + bh], fill=fill, outline=(0, 0, 0), width=3)
            img_hc_good.save(hc_good_path)
            hc_res = cap.measure_tab_bar_focus_rings(hc_good_path, tab_boxes, "HighContrast")
            self.assertTrue(hc_res["tab_bar_present"], hc_res)
            self.assertTrue(hc_res["all_hidden"], hc_res)

            # 2) HighContrast negative: veil-tinted noise without tab bar -> FAIL.
            rng = random.Random(24205)
            hc_noise_path = os.path.join(tmp, "hc_noise.png")
            img_hc_noise = Image.new("RGB", (1920, 1080), (14, 14, 14))
            dn = ImageDraw.Draw(img_hc_noise)
            dn.rectangle([32, 32, 488, 184], fill=(220, 220, 220), outline=(0, 0, 0), width=3)
            px = img_hc_noise.load()
            for y in range(200, 300):
                for x in range(500, 1450):
                    v = max(0, min(255, 20 + rng.randint(-18, 22)))
                    px[x, y] = (v, v, v)
            img_hc_noise.save(hc_noise_path)
            hc_noise_res = cap.measure_tab_bar_focus_rings(hc_noise_path, tab_boxes, "HighContrast")
            self.assertTrue(hc_noise_res["frame_non_blank"], hc_noise_res)
            self.assertFalse(hc_noise_res["tab_bar_present"], hc_noise_res)
            self.assertFalse(hc_noise_res["all_hidden"], hc_noise_res)

            # 3) HighContrast negative: Diorama ink (15, 20, 24) falls outside HC (0, 0, 0)+-12 -> FAIL.
            hc_wrong_ink_path = os.path.join(tmp, "hc_diorama_ink.png")
            img_wrong = Image.new("RGB", (1920, 1080), (20, 20, 20))
            dw = ImageDraw.Draw(img_wrong)
            for tid, (bx, by, bw, bh) in tab_boxes.items():
                fill = (255, 255, 255) if tid == "feats" else (180, 180, 180)
                dw.rectangle([bx, by, bx + bw, by + bh], fill=fill, outline=(15, 20, 24), width=3)
            img_wrong.save(hc_wrong_ink_path)
            wrong_res = cap.measure_tab_bar_focus_rings(hc_wrong_ink_path, tab_boxes, "HighContrast")
            self.assertFalse(wrong_res["tab_bar_present"], wrong_res)
            self.assertFalse(wrong_res["all_hidden"], wrong_res)

            # 4) Unknown theme must raise ValueError instead of silently falling back to Diorama.
            with self.assertRaises(ValueError):
                cap.measure_tab_bar_focus_rings(hc_good_path, tab_boxes, "UnknownTheme")
            with Image.open(hc_good_path) as im:
                with self.assertRaises(ValueError):
                    cap._measure_tab_ink_outline_on_rgb(im.convert("RGB"), tab_boxes["feats"], theme="UnknownTheme")


if __name__ == "__main__":
    unittest.main()
