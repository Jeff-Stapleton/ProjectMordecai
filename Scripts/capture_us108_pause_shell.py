#!/usr/bin/env python3
"""Capture US-108 MovementTestMap pause shell screenshots in both themes and verify numerically.

Captures (in both Diorama and HighContrast themes, using -MordecaiMarketingCapture
and -NOSCREENMESSAGES for clean frames with zero on-screen debug text):
  - hud_before_<theme>.png
  - pause_<theme>_{character,skills,feats,inventory,settings}.png (all 5 tabs)
  - pause_<theme>_focus_tab.png + pause_<theme>_focus_closeup.png (keyboard focus: .tt-focus--own ring visible)
  - pause_<theme>_mouse_tab.png + pause_<theme>_mouse_closeup.png (mouse click: :focus-visible ring hidden)
  - pause_<theme>_gamepad_inventory.png (gamepad mode with LB/RB shoulder caps + gamepad footer)
  - hud_after_close_<theme>.png
"""

import argparse
import json
import math
import os
import sys

from PIL import Image, ImageChops, ImageStat

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPTS_DIR = os.path.join(REPO_ROOT, "Scripts")
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import agent_bridge as ab  # noqa: E402
import playtest_kit as kit  # noqa: E402

TABS = ("character", "skills", "feats", "inventory", "settings")
EXPECTED_TAB_LABELS = ["Character", "Skills", "Feats", "Inventory", "Settings"]
EXPECTED_FILTERS = [
    "All", "Weapons", "Armor", "Trinkets",
    "Consumables", "Materials", "Quest", "Magical",
]
THEMES = ("Diorama", "HighContrast")
# Expected Tin Tally Focus ring sRGB colors (MordecaiUITheme.cpp)
THEME_FOCUS_RGB = {
    "Diorama": (255, 255, 255),
    "HighContrast": (255, 255, 0),
}
# Expected Tin Tally Ink outline sRGB colors and per-channel tolerances (keyed by THEMES).
THEME_INK_SPEC = {
    "Diorama": {"rgb": (15, 20, 24), "tol": 18},
    "HighContrast": {"rgb": (0, 0, 0), "tol": 12},
}
# Meaningful theme-distinct thresholds (US-242 / issue #242): reject tiny <25% or low-RMS diffs.
THEME_DISTINCT_MIN_RATIO = 0.25
THEME_DISTINCT_MIN_RMS = 8.0
FOCUS_RING_MIN_COVERAGE_PCT = 80.0
FOCUS_RING_MAX_HIDDEN_COVERAGE_PCT = 5.0
# S5: plate + tab-bar crop in 1920x1080 coordinates so background-only diffs cannot pass theme_distinct.
PAUSE_UI_CROP_1080 = (460, 220, 1460, 860)
# S5: translucent veil must darken meaningfully without collapsing into an opaque black cover.
VEIL_MIN_DARKENING_RATIO = 0.05
VEIL_MAX_DARKENING_RATIO = 0.70
# S6: minimum RGB channel stddev inside a tab's leading glyph region to confirm a drawn Tin Tally glyph.
TAB_GLYPH_MIN_STDDEV = 10.0


def image_stats(path):
    with Image.open(path) as img:
        rgb = img.convert("RGB")
        stat = ImageStat.Stat(rgb)
        w, h = rgb.size
        corner = rgb.crop((40, 40, min(120, w), min(120, h)))
        cstat = ImageStat.Stat(corner)
        sx, sy = w / 1920.0, h / 1080.0
        center = rgb.crop((int(700 * sx), int(400 * sy), int(1220 * sx), int(700 * sy)))
        mstat = ImageStat.Stat(center)
        return {
            "path": os.path.abspath(path),
            "width": w,
            "height": h,
            "mean_rgb": [round(v, 2) for v in stat.mean],
            "stddev_rgb": [round(v, 2) for v in stat.stddev],
            "max_stddev": round(max(stat.stddev), 2),
            "non_blank": max(stat.stddev) >= 8.0,
            "corner_mean_rgb": [round(v, 2) for v in cstat.mean],
            "center_mean_rgb": [round(v, 2) for v in mstat.mean],
        }


def image_diff(
    path_a,
    path_b,
    min_ratio=THEME_DISTINCT_MIN_RATIO,
    min_rms=THEME_DISTINCT_MIN_RMS,
    crop_box_1080=None,
):
    with Image.open(path_a) as ia, Image.open(path_b) as ib:
        a = ia.convert("RGB")
        b = ib.convert("RGB")
        if a.size != b.size:
            b = b.resize(a.size)
        crop_px = None
        if crop_box_1080 is not None:
            w, h = a.size
            sx, sy = w / 1920.0, h / 1080.0
            crop_px = (
                max(0, int(round(crop_box_1080[0] * sx))),
                max(0, int(round(crop_box_1080[1] * sy))),
                min(w, int(round(crop_box_1080[2] * sx))),
                min(h, int(round(crop_box_1080[3] * sy))),
            )
            a = a.crop(crop_px)
            b = b.crop(crop_px)
        diff = ImageChops.difference(a, b)
        stat = ImageStat.Stat(diff)
        rms_avg = math.sqrt(sum(v * v for v in stat.rms) / 3.0)
        psnr = math.inf if rms_avg <= 0.0 else 20.0 * math.log10(255.0 / rms_avg)
        gray = diff.convert("L")
        hist = gray.histogram()
        total = float(sum(hist)) or 1.0
        changed = sum(hist[5:])
        ratio = changed / total
        return {
            "file_a": os.path.abspath(path_a),
            "file_b": os.path.abspath(path_b),
            "crop_box_1080": list(crop_box_1080) if crop_box_1080 is not None else None,
            "crop_px": list(crop_px) if crop_px is not None else None,
            "rms_rgb": [round(v, 3) for v in stat.rms],
            "rms_avg": round(rms_avg, 3),
            "mean_abs_rgb": [round(v, 3) for v in stat.mean],
            "psnr_db": "inf" if math.isinf(psnr) else round(psnr, 3),
            "changed_pixel_pct": round(100.0 * ratio, 3),
            "distinct": ratio >= min_ratio and rms_avg >= min_rms,
        }


def _measure_focus_ring_on_rgb(rgb, tab_box_px, theme):
    w, h = rgb.size
    sx, sy = w / 1920.0, h / 1080.0
    if isinstance(tab_box_px, list) and len(tab_box_px) >= 4:
        bx, by, bw, bh = [float(v) for v in tab_box_px[:4]]
        left, top, right, bottom = bx, by, bx + bw, by + bh
    else:
        left, top, right, bottom = 900 * sx, 220 * sy, 1120 * sx, 276 * sy

    target = THEME_FOCUS_RGB.get(theme, (255, 255, 255))
    outset_above = max(4, int(math.ceil(5.0 * sy)))
    outset_below = max(1, int(math.ceil(1.0 * sy)))
    ring_y0 = max(0, int(math.floor(top)) - outset_above)
    ring_y1 = min(h, max(ring_y0 + 1, int(math.floor(top)) + outset_below))
    inset = min(max(4, int(round(14.0 * sx))), max(4, int(round((right - left) * 0.12))))
    ring_x0 = max(0, int(math.floor(left)) + inset)
    ring_x1 = min(w, int(math.ceil(right)) - inset)
    tol = 35 if h >= 1000 else 55
    matching_px = 0
    total_px = 0
    covered_cols = 0
    total_cols = max(0, ring_x1 - ring_x0)
    for px in range(ring_x0, ring_x1):
        col_hit = False
        for py in range(ring_y0, ring_y1):
            r, g, b = rgb.getpixel((px, py))
            total_px += 1
            if abs(r - target[0]) <= tol and abs(g - target[1]) <= tol and abs(b - target[2]) <= tol:
                matching_px += 1
                col_hit = True
        if col_hit:
            covered_cols += 1

    coverage_pct = (100.0 * covered_cols / total_cols) if total_cols > 0 else 0.0
    min_cols = 14 if h < 1000 else 20
    return {
        "tab_box_px": [round(left, 1), round(top, 1), round(right, 1), round(bottom, 1)],
        "focus_ring_target_rgb": list(target),
        "focus_ring_matching_px": matching_px,
        "focus_ring_band_px": total_px,
        "focus_ring_covered_cols": covered_cols,
        "focus_ring_total_cols": total_cols,
        "focus_ring_coverage_pct": round(coverage_pct, 2),
        "focus_ring_detected": total_cols >= min_cols and coverage_pct >= FOCUS_RING_MIN_COVERAGE_PCT,
    }


def _pixel_luma(rgb_tuple):
    return 0.299 * rgb_tuple[0] + 0.587 * rgb_tuple[1] + 0.114 * rgb_tuple[2]


def _measure_tab_ink_outline_on_rgb(rgb, tab_box_px, theme="Diorama"):
    """Positive evidence that the Tin Tally tab ink outline and interior are actually drawn.

    Requires each counted column to match the theme's Ink color within tolerance AND show
    positive luminance contrast into the tab fill directly below the top ink stroke so
    veil-darkened scene noise cannot satisfy tab_bar_present.
    """
    w, h = rgb.size
    sx, sy = w / 1920.0, h / 1080.0
    left, top, bw, bh = [float(v) for v in tab_box_px[:4]]
    right = left + bw
    bottom = top + bh

    if theme not in THEMES or theme not in THEME_INK_SPEC:
        raise ValueError(f"Unknown theme {theme!r}; expected one of {THEMES}")
    ink_spec = THEME_INK_SPEC[theme]
    ink_rgb = ink_spec["rgb"]
    ink_tol = ink_spec["tol"]

    margin_x = max(2, int(round(3.0 * sx)))
    x_start = max(0, int(math.floor(left)) + margin_x)
    x_end = min(w - 1, int(math.ceil(right)) - margin_x)
    y_top_lo = max(0, int(math.floor(top)) - max(1, int(math.ceil(1.0 * sy))))
    y_top_hi = min(h - 1, int(math.ceil(top)) + max(4, int(math.ceil(5.0 * sy))))
    below_offset = max(2, int(round(4.0 * sy)))
    min_edge_contrast = 16.0

    total_cols = max(0, x_end - x_start + 1)
    covered_cols = 0
    for x in range(x_start, x_end + 1):
        col_hit = False
        for y in range(y_top_lo, y_top_hi + 1):
            px = rgb.getpixel((x, y))
            if (
                abs(px[0] - ink_rgb[0]) <= ink_tol
                and abs(px[1] - ink_rgb[1]) <= ink_tol
                and abs(px[2] - ink_rgb[2]) <= ink_tol
            ):
                y_in = min(h - 1, y + below_offset)
                in_px = rgb.getpixel((x, y_in))
                if (_pixel_luma(in_px) - _pixel_luma(px)) >= min_edge_contrast:
                    col_hit = True
                    break
        if col_hit:
            covered_cols += 1

    ink_cov_pct = (100.0 * covered_cols / total_cols) if total_cols > 0 else 0.0
    ix0 = max(0, int(round(left + 8.0 * sx)))
    iy0 = max(0, int(round(top + 8.0 * sy)))
    ix1 = min(w, int(round(right - 8.0 * sx)))
    iy1 = min(h, int(round(bottom - 8.0 * sy)))
    interior_mean_luma = 0.0
    if ix1 > ix0 + 1 and iy1 > iy0 + 1:
        interior = rgb.crop((ix0, iy0, ix1, iy1)).convert("L")
        interior_mean_luma = round(ImageStat.Stat(interior).mean[0], 2)

    min_cols = 14 if h < 1000 else 20
    return {
        "ink_outline_target_rgb": list(ink_rgb),
        "ink_outline_coverage_pct": round(ink_cov_pct, 2),
        "interior_mean_luma": interior_mean_luma,
        "tab_outline_present": (
            total_cols >= min_cols
            and ink_cov_pct >= 75.0
            and interior_mean_luma >= 40.0
        ),
    }


def measure_tab_bar_focus_rings(src_path, tab_boxes_px, theme="Diorama"):
    """Measure .tt-focus--own stroke coverage across ALL tabs in the tab bar (S5)."""
    with Image.open(src_path) as img:
        rgb = img.convert("RGB")
        frame_max_stddev = round(max(ImageStat.Stat(rgb).stddev), 2)
        frame_non_blank = frame_max_stddev >= 5.0
        per_tab = {}
        for tid, box in tab_boxes_px.items():
            entry = _measure_focus_ring_on_rgb(rgb, box, theme)
            entry.update(_measure_tab_ink_outline_on_rgb(rgb, box, theme=theme))
            per_tab[tid] = entry
        detected_tabs = [tid for tid, m in per_tab.items() if m["focus_ring_detected"]]
        max_cov = max((m["focus_ring_coverage_pct"] for m in per_tab.values()), default=0.0)
        tab_bar_present = (
            frame_non_blank
            and len(per_tab) == 5
            and all(m["tab_outline_present"] for m in per_tab.values())
        )
        all_hidden = (
            tab_bar_present
            and len(detected_tabs) == 0
            and max_cov <= FOCUS_RING_MAX_HIDDEN_COVERAGE_PCT
        )
        return {
            "path": os.path.abspath(src_path),
            "theme": theme,
            "frame_max_stddev": frame_max_stddev,
            "frame_non_blank": frame_non_blank,
            "tab_bar_present": tab_bar_present,
            "per_tab": per_tab,
            "detected_tabs": detected_tabs,
            "max_coverage_pct": round(max_cov, 2),
            "all_hidden": all_hidden,
        }


def verify_tab_glyph_regions(src_path, tab_boxes_px, min_stddev=TAB_GLYPH_MIN_STDDEV):
    """Verify each tab's leading 24x24 Tin Tally glyph region renders non-flat pixels (S6)."""
    with Image.open(src_path) as img:
        rgb = img.convert("RGB")
        w, h = rgb.size
        sx, sy = w / 1920.0, h / 1080.0
        per_tab = {}
        for tid, box in tab_boxes_px.items():
            bx, by, bw, bh = [float(v) for v in box[:4]]
            # Leading glyph sits strictly inside [x+16..x+40] (16 px padding + 24x24 glyph),
            # stopping cleanly before the 8 px gap and tab label at x+48.
            gx0 = max(0, int(round(bx + 16.0 * sx)))
            gy0 = max(0, int(round(by + 10.0 * sy)))
            gx1 = min(w, int(round(bx + min(bw - 16.0 * sx, 40.0 * sx))))
            gy1 = min(h, int(round(by + bh - 10.0 * sy)))
            if gx1 <= gx0 + 2 or gy1 <= gy0 + 2:
                per_tab[tid] = {"roi_px": [gx0, gy0, gx1, gy1], "max_stddev": 0.0, "glyph_present": False}
                continue
            roi = rgb.crop((gx0, gy0, gx1, gy1))
            stat = ImageStat.Stat(roi)
            max_sd = round(max(stat.stddev), 2)
            per_tab[tid] = {
                "roi_px": [gx0, gy0, gx1, gy1],
                "max_stddev": max_sd,
                "glyph_present": max_sd >= min_stddev,
            }
        return {
            "path": os.path.abspath(src_path),
            "per_tab": per_tab,
            "all_glyphs_present": len(per_tab) > 0 and all(v["glyph_present"] for v in per_tab.values()),
        }


def crop_focus_closeup(src_path, dst_path, tab_box_px, theme):
    """Crop around a tab and measure horizontal column coverage of the .tt-focus--own stroke."""
    with Image.open(src_path) as img:
        rgb = img.convert("RGB")
        w, h = rgb.size
        ring = _measure_focus_ring_on_rgb(rgb, tab_box_px, theme)
        left, top, right, bottom = ring["tab_box_px"]

        pad_x = max(56, int(round((right - left) * 0.35)))
        pad_top = max(36, int(round((bottom - top) * 0.65)))
        pad_bottom = max(44, int(round((bottom - top) * 0.8)))
        x0 = max(0, int(math.floor(left)) - pad_x)
        y0 = max(0, int(math.floor(top)) - pad_top)
        x1 = min(w, int(math.ceil(right)) + pad_x)
        y1 = min(h, int(math.ceil(bottom)) + pad_bottom)
        crop = rgb.crop((x0, y0, x1, y1))

        # Save 2x nearest-neighbor zoom so the 3 px focus stroke & 2 px ink keyline are razor sharp.
        zoomed = crop.resize((crop.width * 2, crop.height * 2), Image.Resampling.NEAREST)
        zoomed.save(dst_path)

        stats = image_stats(dst_path)
        stats["source_crop_px"] = [x0, y0, x1, y1]
        stats.update(ring)
        return stats


def verify_hud_under_veil_pixels(hud_before_path, pause_path):
    """Verify the top-left GaugePlate HUD region remains visibly rendered through the translucent veil.

    Compares the top-left HUD region (scaled to image dimensions, 1920x1080 region x 24..460, y 24..190)
    between the live gameplay frame and the paused frame: requires both real darkening (darkening_ratio
    in [0.05, 0.70]) and preserved HUD contrast (pause_max_stddev >= 5.0).
    """
    with Image.open(hud_before_path) as ih, Image.open(pause_path) as ip:
        hud_img = ih.convert("RGB")
        pause_img = ip.convert("RGB")
        if hud_img.size != pause_img.size:
            pause_img = pause_img.resize(hud_img.size)
        w, h = hud_img.size
        sx, sy = w / 1920.0, h / 1080.0
        box = (int(24 * sx), int(24 * sy), int(460 * sx), int(190 * sy))
        hud_roi = hud_img.crop(box)
        pause_roi = pause_img.crop(box)

        hud_stat = ImageStat.Stat(hud_roi)
        pause_stat = ImageStat.Stat(pause_roi)
        hud_luma = sum(hud_stat.mean) / 3.0
        pause_luma = sum(pause_stat.mean) / 3.0
        pause_max_stddev = max(pause_stat.stddev)
        darkening_ratio = (pause_luma / hud_luma) if hud_luma > 1.0 else 1.0
        darkened = (
            pause_luma < hud_luma - 2.0
            and VEIL_MIN_DARKENING_RATIO <= darkening_ratio <= VEIL_MAX_DARKENING_RATIO
        )
        visible = pause_max_stddev >= 5.0 and darkened
        return {
            "roi_px": list(box),
            "hud_mean_luma": round(hud_luma, 2),
            "pause_mean_luma": round(pause_luma, 2),
            "darkening_ratio": round(darkening_ratio, 3),
            "pause_max_stddev": round(pause_max_stddev, 2),
            "darkened_by_veil": darkened,
            "hud_visible_under_veil": visible,
        }


def extract_widget_summary(state):
    widgets = state.get("widgets") or []
    summary = []
    for w in widgets:
        if not isinstance(w, dict):
            continue
        summary.append({
            "class": w.get("class"),
            "name": w.get("name"),
            "visible": w.get("visible", True),
            "rect": w.get("rect") or w.get("box"),
            "texts": (w.get("texts") or [])[:40],
            "buttons": [
                {
                    "id": b.get("id"),
                    "label": b.get("label"),
                    "center": b.get("center"),
                    "rect": b.get("rect") or b.get("box"),
                    "enabled": b.get("enabled"),
                }
                for b in (w.get("buttons") or [])
                if isinstance(b, dict)
            ],
            "keycap": w.get("keycap"),
        })
    return summary


def measure_geometry(state):
    """Measure pause shell widget boxes against documented 1920x1080 coordinates."""
    game = state.get("game") or {}
    vp = game.get("viewport_size") or [1920, 1080]
    vw, vh = float(vp[0]), float(vp[1])
    scale = vh / 1080.0 if vh > 0 else 1.0
    active_tab = str((state.get("pause_menu") or {}).get("active_tab") or "").lower()

    def norm_box(box):
        if not isinstance(box, list) or len(box) < 4:
            return None
        return [round(float(v) / scale, 1) for v in box[:4]]

    def is_visible_onscreen_hud(w):
        if "combathud" not in str(w.get("class") or "").lower():
            return False
        # The live bridge only emits visible widgets (omitting "visible"); reject explicit False.
        if w.get("visible", True) is not True:
            return False
        rect = w.get("rect") or w.get("box")
        if not isinstance(rect, list) or len(rect) < 4:
            return False
        return float(rect[2]) > 100.0 and float(rect[3]) > 100.0

    widgets = state.get("widgets") or []
    hud_widgets = [w for w in widgets if is_visible_onscreen_hud(w)]
    pause_widgets = [w for w in widgets if "pausemenu" in str(w.get("class") or "").lower()]

    tab_buttons = {}
    filter_buttons = {}
    for w in widgets:
        cls = str(w.get("class") or "").lower()
        for b in (w.get("buttons") or []):
            if not isinstance(b, dict):
                continue
            bid = str(b.get("id") or "").lower()
            raw_box = b.get("rect") or b.get("box")
            entry = {
                "label": b.get("label"),
                "center_px": b.get("center"),
                "box_px": raw_box,
                "center_1080": [round(float(v) / scale, 1) for v in (b.get("center") or [0, 0])[:2]],
                "box_1080": norm_box(raw_box),
                "enabled": b.get("enabled"),
            }
            if "pausemenu" in cls and bid in TABS:
                tab_buttons[bid] = entry
            elif "inventory" in cls and bid in [f.lower() for f in EXPECTED_FILTERS]:
                filter_buttons[bid] = entry

    # Live bridge emits button "center" without "rect"/"box". Derive exact tab bounding boxes
    # from measured center + neighbor spacing so focus-ring crops always lock onto the real tab.
    ordered_centers = sorted(
        (float(entry["center_px"][0]), tid)
        for tid, entry in tab_buttons.items()
        if isinstance(entry.get("center_px"), list) and len(entry["center_px"]) >= 2
    )
    for idx, (cx, tid) in enumerate(ordered_centers):
        entry = tab_buttons[tid]
        if entry["box_px"] is not None:
            continue
        cy = float(entry["center_px"][1])
        dists = []
        if idx > 0:
            dists.append(cx - ordered_centers[idx - 1][0])
        if idx + 1 < len(ordered_centers):
            dists.append(ordered_centers[idx + 1][0] - cx)
        neighbor_gap = min(dists) if dists else 160.0 * scale
        half_w = max(65.0 * scale, min(100.0 * scale, (neighbor_gap - 6.0 * scale) * 0.5))
        cy_1080 = cy / scale
        if tid == active_tab:
            tab_h_1080 = 56.0
        elif cy_1080 <= 250.25:
            tab_h_1080 = 53.0
        else:
            tab_h_1080 = 50.0
        tab_h = tab_h_1080 * scale
        derived = [round(cx - half_w, 1), round(cy - tab_h * 0.5, 1), round(2.0 * half_w, 1), round(tab_h, 1)]
        entry["box_px"] = derived
        entry["box_1080"] = norm_box(derived)

    tab_y_centers = [tab_buttons[t]["center_1080"][1] for t in TABS if t in tab_buttons]
    tab_x_centers = [tab_buttons[t]["center_1080"][0] for t in TABS if t in tab_buttons]
    return {
        "viewport_px": [vw, vh],
        "hud_present_under_veil": len(hud_widgets) > 0,
        "pause_widget_count": len(pause_widgets),
        "tab_button_count": len(tab_buttons),
        "tab_order_left_to_right": tab_x_centers == sorted(tab_x_centers) and len(tab_x_centers) == 5,
        "tab_centers_in_220_276_band": all(215.0 <= y <= 281.0 for y in tab_y_centers) and len(tab_y_centers) == 5,
        "tab_centers_in_460_1460_span": all(460.0 <= x <= 1460.0 for x in tab_x_centers) and len(tab_x_centers) == 5,
        "tab_buttons": tab_buttons,
        "filter_buttons": filter_buttons,
    }


def capture_theme(out_dir, theme):
    theme_dir = os.path.join(out_dir, theme.lower())
    session_dir = os.path.join(theme_dir, "session")
    os.makedirs(session_dir, exist_ok=True)
    extra_args = [
        "-MordecaiMarketingCapture",
        "-NOSCREENMESSAGES",
        "-ResX=1920",
        "-ResY=1080",
        "-WINDOWED",
        f"-ExecCmds={ab.pb.quote_value('r.SetRes 1920x1080w')}",
        f"-MordecaiUITheme={theme}",
    ]

    result = {
        "theme": theme,
        "marketing_presentation_clean": None,
        "screenshots": {},
        "tabs": {},
        "focus_probe": {},
        "mouse_probe": {},
        "hud_veil_pixels": {},
        "tab_glyph_regions": {},
        "gamepad_probe": {},
        "errors": [],
    }
    bridge = None
    try:
        bridge = ab.Bridge.launch(
            map=kit.MOVEMENT_TEST_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix=f"us108cap-{theme.lower()}",
            run_dir=session_dir,
            extra_args=tuple(extra_args),
        )
        bridge.wait_until("pickups.prompt.hint_visible==true", timeout_s=10.0)
        bridge.wait(0.5)

        boot_state = bridge.state(["game"])
        result["marketing_presentation_clean"] = (boot_state.get("game") or {}).get(
            "marketing_presentation_clean"
        )

        hud_shot = os.path.join(theme_dir, f"hud_before_{theme}.png")
        bridge.screenshot(hud_shot)
        result["screenshots"]["hud_before"] = image_stats(hud_shot)

        # Open pause menu via real Escape key
        bridge.tap("Escape", hold_s=0.1)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="character"', timeout_s=5.0)
        bridge.wait(0.3)

        for tab in TABS:
            if tab != "character":
                bridge.click_button(button_id=tab)
                bridge.wait_until(f'pause_menu.open==true && pause_menu.active_tab=="{tab}"', timeout_s=5.0)
                bridge.wait(0.3)

            shot_path = os.path.join(theme_dir, f"pause_{theme}_{tab}.png")
            bridge.screenshot(shot_path)
            st = bridge.state(["game", "pause_menu", "focus", "widgets"])
            result["screenshots"][tab] = image_stats(shot_path)
            result["tabs"][tab] = {
                "active_tab": (st.get("pause_menu") or {}).get("active_tab"),
                "tabs_model": (st.get("pause_menu") or {}).get("tabs"),
                "inventory_tab": (st.get("pause_menu") or {}).get("inventory_tab"),
                "focus": st.get("focus"),
                "geometry": measure_geometry(st),
                "widgets": extract_widget_summary(st),
            }

        # Pixel check: HUD remains visible through the translucent veil on Character tab
        result["hud_veil_pixels"] = verify_hud_under_veil_pixels(
            hud_shot, result["screenshots"]["character"]["path"]
        )
        # S6: Numeric glyph-region verification across all 5 tabs on Character capture
        char_tab_boxes = {
            tid: tb["box_px"]
            for tid, tb in (result["tabs"]["character"]["geometry"].get("tab_buttons") or {}).items()
            if tb.get("box_px")
        }
        result["tab_glyph_regions"] = verify_tab_glyph_regions(
            result["screenshots"]["character"]["path"], char_tab_boxes
        )

        # Keyboard focus close-up: from Settings, navigate Left to Inventory and select with Enter
        # so the focused Inventory tab shows the open-bottom .tt-focus--own ring (:focus-visible).
        bridge.tap("Left", hold_s=0.08)
        bridge.wait(0.2)
        bridge.tap("Enter", hold_s=0.08)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
        bridge.wait(0.3)
        focus_full_shot = os.path.join(theme_dir, f"pause_{theme}_focus_tab.png")
        bridge.screenshot(focus_full_shot)
        focus_state = bridge.state(["game", "pause_menu", "focus", "widgets"])
        focus_geom = measure_geometry(focus_state)
        focus_tab_boxes = {
            tid: tb["box_px"]
            for tid, tb in (focus_geom.get("tab_buttons") or {}).items()
            if tb.get("box_px")
        }
        inv_tab_box = focus_tab_boxes.get("inventory")
        closeup_shot = os.path.join(theme_dir, f"pause_{theme}_focus_closeup.png")
        result["screenshots"]["focus_tab"] = image_stats(focus_full_shot)
        result["screenshots"]["focus_closeup"] = crop_focus_closeup(
            focus_full_shot, closeup_shot, inv_tab_box, theme
        )
        result["focus_probe"] = {
            "active_tab": (focus_state.get("pause_menu") or {}).get("active_tab"),
            "focus": focus_state.get("focus"),
            "tab_box_px": inv_tab_box,
            "tab_bar_rings": measure_tab_bar_focus_rings(focus_full_shot, focus_tab_boxes, theme),
            "settings_center_1080": (focus_geom.get("tab_buttons") or {}).get("settings", {}).get("center_1080"),
        }

        # Post-mouse-click close-up: click Feats with mouse; :focus-visible hides the focus ring across ALL 5 tabs.
        bridge.click_button(button_id="feats")
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="feats"', timeout_s=5.0)
        bridge.wait(0.3)
        mouse_full_shot = os.path.join(theme_dir, f"pause_{theme}_mouse_tab.png")
        bridge.screenshot(mouse_full_shot)
        mouse_state = bridge.state(["game", "pause_menu", "focus", "widgets"])
        mouse_geom = measure_geometry(mouse_state)
        mouse_tab_boxes = {
            tid: tb["box_px"]
            for tid, tb in (mouse_geom.get("tab_buttons") or {}).items()
            if tb.get("box_px")
        }
        feats_tab_box = mouse_tab_boxes.get("feats")
        mouse_closeup_shot = os.path.join(theme_dir, f"pause_{theme}_mouse_closeup.png")
        result["screenshots"]["mouse_tab"] = image_stats(mouse_full_shot)
        result["screenshots"]["mouse_closeup"] = crop_focus_closeup(
            mouse_full_shot, mouse_closeup_shot, feats_tab_box, theme
        )
        result["mouse_probe"] = {
            "active_tab": (mouse_state.get("pause_menu") or {}).get("active_tab"),
            "focus": mouse_state.get("focus"),
            "tab_box_px": feats_tab_box,
            "tab_bar_rings": measure_tab_bar_focus_rings(mouse_full_shot, mouse_tab_boxes, theme),
        }

        # Gamepad inventory capture in BOTH themes: switch to Gamepad via RB -> Inventory.
        bridge.tap("Gamepad_RightShoulder", hold_s=0.1)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
        bridge.wait(0.3)
        gp_shot = os.path.join(theme_dir, f"pause_{theme}_gamepad_inventory.png")
        bridge.screenshot(gp_shot)
        gp_state = bridge.state(["game", "pause_menu", "focus", "widgets"])
        gp_geom = measure_geometry(gp_state)
        gp_tab_boxes = {
            tid: tb["box_px"]
            for tid, tb in (gp_geom.get("tab_buttons") or {}).items()
            if tb.get("box_px")
        }
        result["screenshots"]["gamepad_inventory"] = image_stats(gp_shot)
        result["gamepad_probe"] = {
            "active_tab": (gp_state.get("pause_menu") or {}).get("active_tab"),
            "focus": gp_state.get("focus"),
            "geometry": gp_geom,
            "tab_bar_rings": measure_tab_bar_focus_rings(gp_shot, gp_tab_boxes, theme),
            "widgets": extract_widget_summary(gp_state),
        }

        # Close via Escape
        bridge.tap("Escape", hold_s=0.1)
        bridge.wait_until("pause_menu.open==false", timeout_s=5.0)
        bridge.wait(0.3)
        after_shot = os.path.join(theme_dir, f"hud_after_close_{theme}.png")
        bridge.screenshot(after_shot)
        result["screenshots"]["hud_after_close"] = image_stats(after_shot)
    except Exception as exc:
        result["errors"].append(str(exc))
    finally:
        if bridge is not None:
            bridge.close()
    return result


def main():
    parser = argparse.ArgumentParser(
        description="Capture US-108 MovementTestMap pause shell screenshots in Diorama and HighContrast."
    )
    parser.add_argument("--out-dir", required=True, help="Directory where theme subfolders and reports are written.")
    args = parser.parse_args()
    os.makedirs(args.out_dir, exist_ok=True)

    report = {
        "map": kit.MOVEMENT_TEST_MAP,
        "themes": {},
        "theme_diffs": {},
        "veil_diffs": {},
        "assertions": [],
        "passed": True,
    }

    for theme in THEMES:
        print(f"[US-108 Capture] Running theme={theme}...")
        report["themes"][theme] = capture_theme(args.out_dir, theme)
        if report["themes"][theme]["errors"]:
            report["passed"] = False

    def assert_check(name, ok, detail):
        report["assertions"].append({"name": name, "passed": bool(ok), "detail": detail})
        if not ok:
            report["passed"] = False

    for theme in THEMES:
        tdata = report["themes"][theme]
        assert_check(f"{theme}: no runtime errors", len(tdata["errors"]) == 0, str(tdata["errors"]))
        assert_check(
            f"{theme}: marketing_presentation_clean (no on-screen debug text)",
            tdata.get("marketing_presentation_clean") is True,
            f"marketing_presentation_clean={tdata.get('marketing_presentation_clean')}",
        )
        for key, st in tdata["screenshots"].items():
            is_closeup = key in ("focus_closeup", "mouse_closeup")
            min_w = 200 if is_closeup else 1280
            min_h = 100 if is_closeup else 720
            assert_check(
                f"{theme}/{key}: non-blank image",
                st["non_blank"] and st["width"] >= min_w and st["height"] >= min_h,
                f"{st['width']}x{st['height']} max_stddev={st['max_stddev']}",
            )
        fc = tdata["screenshots"].get("focus_closeup") or {}
        assert_check(
            f"{theme}/focus_closeup: .tt-focus--own ring visible on keyboard focus (>=80% horizontal coverage)",
            bool(fc.get("focus_ring_detected")),
            f"coverage={fc.get('focus_ring_coverage_pct')}% "
            f"({fc.get('focus_ring_covered_cols')}/{fc.get('focus_ring_total_cols')} cols, "
            f"{fc.get('focus_ring_matching_px')}/{fc.get('focus_ring_band_px')} px) "
            f"target_rgb={fc.get('focus_ring_target_rgb')}",
        )
        mc = tdata["screenshots"].get("mouse_closeup") or {}
        assert_check(
            f"{theme}/mouse_closeup: :focus-visible hides ring after mouse click (<=5% horizontal coverage)",
            bool(mc)
            and (not bool(mc.get("focus_ring_detected")))
            and float(mc.get("focus_ring_coverage_pct", 100.0)) <= FOCUS_RING_MAX_HIDDEN_COVERAGE_PCT,
            f"coverage={mc.get('focus_ring_coverage_pct')}% "
            f"({mc.get('focus_ring_covered_cols')}/{mc.get('focus_ring_total_cols')} cols) "
            f"target_rgb={mc.get('focus_ring_target_rgb')}",
        )
        mouse_rings = (tdata.get("mouse_probe") or {}).get("tab_bar_rings") or {}
        assert_check(
            f"{theme}/mouse_tab: S5 whole-tab-bar mouse ring check (all 5 tabs <=5% coverage)",
            bool(mouse_rings.get("tab_bar_present")) and bool(mouse_rings.get("all_hidden")),
            f"tab_bar_present={mouse_rings.get('tab_bar_present')} "
            f"detected={mouse_rings.get('detected_tabs')} max_cov={mouse_rings.get('max_coverage_pct')}%",
        )
        focus_probe = tdata.get("focus_probe") or {}
        settings_c = focus_probe.get("settings_center_1080")
        assert_check(
            f"{theme}/focus_tab: stale hover on Settings cleared after keyboard nav (center_y >= 250.5)",
            isinstance(settings_c, list) and len(settings_c) >= 2 and float(settings_c[1]) >= 250.5,
            f"settings_center_1080={settings_c}",
        )
        hv = tdata.get("hud_veil_pixels") or {}
        assert_check(
            f"{theme}: HUD pixels remain visible under translucent veil (darkening_ratio in [0.05, 0.70])",
            bool(hv.get("hud_visible_under_veil")),
            f"hud_luma={hv.get('hud_mean_luma')} pause_luma={hv.get('pause_mean_luma')} "
            f"ratio={hv.get('darkening_ratio')} pause_stddev={hv.get('pause_max_stddev')} "
            f"darkened={hv.get('darkened_by_veil')}",
        )
        tg = tdata.get("tab_glyph_regions") or {}
        assert_check(
            f"{theme}: S6 leading glyph pixels drawn on all 5 tabs",
            bool(tg.get("all_glyphs_present")),
            str({k: v["max_stddev"] for k, v in (tg.get("per_tab") or {}).items()}),
        )
        assert_check(
            f"{theme}/gamepad_inventory: captured on inventory tab",
            "gamepad_inventory" in tdata["screenshots"]
            and (tdata.get("gamepad_probe") or {}).get("active_tab") == "inventory",
            f"active_tab={(tdata.get('gamepad_probe') or {}).get('active_tab')}",
        )
        gp_rings = (tdata.get("gamepad_probe") or {}).get("tab_bar_rings") or {}
        gp_per = gp_rings.get("per_tab") or {}
        inv_cov = float((gp_per.get("inventory") or {}).get("focus_ring_coverage_pct", 0.0))
        feats_cov = float((gp_per.get("feats") or {}).get("focus_ring_coverage_pct", 100.0))
        assert_check(
            f"{theme}/gamepad_inventory: focus ring is on active Inventory tab (>=80%), not previous Feats (<=5%)",
            bool(gp_rings)
            and gp_rings.get("detected_tabs") == ["inventory"]
            and inv_cov >= FOCUS_RING_MIN_COVERAGE_PCT
            and feats_cov <= FOCUS_RING_MAX_HIDDEN_COVERAGE_PCT,
            f"detected={gp_rings.get('detected_tabs')} inventory={inv_cov}% feats={feats_cov}%",
        )
        if "hud_before" in tdata["screenshots"] and "character" in tdata["screenshots"]:
            vd = image_diff(tdata["screenshots"]["hud_before"]["path"], tdata["screenshots"]["character"]["path"])
            report["veil_diffs"][theme] = vd
            assert_check(
                f"{theme}: pause veil+shell changes frame over live HUD",
                vd["distinct"],
                f"changed={vd['changed_pixel_pct']}% rms={vd['rms_rgb']}",
            )
        for tab in TABS:
            tb = tdata["tabs"].get(tab)
            if not tb:
                assert_check(f"{theme}/{tab}: captured", False, "missing tab data")
                continue
            geom = tb["geometry"]
            assert_check(
                f"{theme}/{tab}: HUD stays under veil (visible + non-empty box)",
                geom["hud_present_under_veil"],
                f"hud_present={geom['hud_present_under_veil']}",
            )
            assert_check(
                f"{theme}/{tab}: 5 tabs in documented 220..276 x 460..1460 band",
                geom["tab_button_count"] == 5
                and geom["tab_order_left_to_right"]
                and geom["tab_centers_in_220_276_band"]
                and geom["tab_centers_in_460_1460_span"],
                f"count={geom['tab_button_count']} order={geom['tab_order_left_to_right']} "
                f"y_ok={geom['tab_centers_in_220_276_band']} x_ok={geom['tab_centers_in_460_1460_span']}",
            )
            tab_labels = [t.get("name") for t in (tb.get("tabs_model") or []) if isinstance(t, dict)]
            assert_check(
                f"{theme}/{tab}: exact tab labels/order",
                tab_labels == EXPECTED_TAB_LABELS,
                f"got={tab_labels}",
            )
            all_texts = [t for w in tb["widgets"] for t in (w.get("texts") or [])]
            assert_check(
                f"{theme}/{tab}: title 'Paused' visible",
                "Paused" in all_texts,
                f"has Paused={'Paused' in all_texts}",
            )
            if tab == "inventory":
                inv_tab = tb.get("inventory_tab") or {}
                fb = geom["filter_buttons"]
                got_filters = [fb[k]["label"] for k in [f.lower() for f in EXPECTED_FILTERS] if k in fb]
                assert_check(
                    f"{theme}/inventory: all 8 filter labels exact",
                    got_filters == EXPECTED_FILTERS,
                    f"got={got_filters}",
                )
                assert_check(
                    f"{theme}/inventory: exact empty-state copy",
                    inv_tab.get("list_placeholder") == "Inventory is empty."
                    and "No resources stored." in all_texts,
                    f"list_placeholder={inv_tab.get('list_placeholder')!r}",
                )
            elif tab == "settings":
                assert_check(
                    f"{theme}/settings: exact 'Coming Soon' placeholder",
                    "Coming Soon" in all_texts,
                    f"texts_sample={all_texts[:20]}",
                )

    # Cross-theme diffs for all 5 tabs + gamepad inventory (full frame AND S5 plate+tab-bar crop)
    for key in (*TABS, "gamepad_inventory"):
        sa = report["themes"]["Diorama"]["screenshots"].get(key)
        sb = report["themes"]["HighContrast"]["screenshots"].get(key)
        if sa and sb:
            diff = image_diff(sa["path"], sb["path"])
            ui_diff = image_diff(sa["path"], sb["path"], crop_box_1080=PAUSE_UI_CROP_1080)
            report["theme_diffs"][key] = diff
            report["theme_diffs"][f"{key}_ui"] = ui_diff
            assert_check(
                f"theme_diff/{key}: Diorama vs HighContrast visually distinct (>=25% & RMS>=8)",
                diff["distinct"],
                f"changed={diff['changed_pixel_pct']}% psnr={diff['psnr_db']}dB rms={diff['rms_rgb']}",
            )
            assert_check(
                f"theme_diff/{key}_ui: S5 plate+tab-bar crop Diorama vs HighContrast distinct (>=25% & RMS>=8)",
                ui_diff["distinct"],
                f"changed={ui_diff['changed_pixel_pct']}% psnr={ui_diff['psnr_db']}dB rms={ui_diff['rms_rgb']}",
            )

    json_path = os.path.join(args.out_dir, "pause_captures_report.json")
    with open(json_path, "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
        f.write("\n")

    md_lines = [
        "# US-108 MovementTestMap Pause Shell Captures (Both Themes)",
        "",
        f"- Passed: **{report['passed']}**",
        f"- Map: `{report['map']}`",
        "",
        "## Screenshots",
        "",
    ]
    for theme in THEMES:
        for key, st in report["themes"][theme]["screenshots"].items():
            md_lines.append(
                f"- `{st['path']}` — {theme} `{key}` ({st['width']}x{st['height']}, "
                f"mean={st['mean_rgb']}, max_stddev={st['max_stddev']}, non_blank={st['non_blank']})"
            )
    md_lines += ["", "## Theme Diffs (Diorama vs HighContrast)", ""]
    for key, d in report["theme_diffs"].items():
        md_lines.append(
            f"- `{key}`: changed={d['changed_pixel_pct']}%, PSNR={d['psnr_db']} dB, "
            f"RMS={d['rms_rgb']}, distinct={d['distinct']}"
        )
    md_lines += ["", "## Assertions", ""]
    for a in report["assertions"]:
        md_lines.append(f"- [{'PASS' if a['passed'] else 'FAIL'}] {a['name']}: {a['detail']}")

    md_path = os.path.join(args.out_dir, "pause_captures_report.md")
    with open(md_path, "w", encoding="utf-8") as f:
        f.write("\n".join(md_lines) + "\n")

    print(f"[US-108 Capture] Done. passed={report['passed']} report={json_path}")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
