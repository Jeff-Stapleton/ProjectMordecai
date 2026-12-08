#!/usr/bin/env python3
"""Capture US-108 MovementTestMap pause shell screenshots in both themes and verify numerically.

Captures (in both Diorama and HighContrast themes, using -MordecaiMarketingCapture
and -NOSCREENMESSAGES for clean frames with zero on-screen debug text):
  - hud_before_<theme>.png
  - pause_<theme>_{character,skills,feats,inventory,settings}.png (all 5 tabs)
  - pause_<theme>_focus_tab.png + pause_<theme>_focus_closeup.png (focused tab + .tt-focus--own ring)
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


def image_diff(path_a, path_b):
    with Image.open(path_a) as ia, Image.open(path_b) as ib:
        a = ia.convert("RGB")
        b = ib.convert("RGB")
        if a.size != b.size:
            b = b.resize(a.size)
        diff = ImageChops.difference(a, b)
        stat = ImageStat.Stat(diff)
        mse = sum(v * v for v in stat.rms) / 3.0
        psnr = math.inf if mse <= 0.0 else 20.0 * math.log10(255.0 / math.sqrt(mse))
        gray = diff.convert("L")
        hist = gray.histogram()
        total = float(sum(hist)) or 1.0
        changed = sum(hist[5:])
        return {
            "file_a": os.path.abspath(path_a),
            "file_b": os.path.abspath(path_b),
            "rms_rgb": [round(v, 3) for v in stat.rms],
            "mean_abs_rgb": [round(v, 3) for v in stat.mean],
            "psnr_db": "inf" if math.isinf(psnr) else round(psnr, 3),
            "changed_pixel_pct": round(100.0 * changed / total, 3),
            "distinct": changed / total >= 0.02,
        }


def crop_focus_closeup(src_path, dst_path, tab_box_px, theme):
    """Crop around the focused tab + its open-bottom focus ring and verify ring pixels numerically."""
    with Image.open(src_path) as img:
        rgb = img.convert("RGB")
        w, h = rgb.size
        if isinstance(tab_box_px, list) and len(tab_box_px) >= 4:
            bx, by, bw, bh = [float(v) for v in tab_box_px[:4]]
            left, top, right, bottom = bx, by, bx + bw, by + bh
        else:
            sx, sy = w / 1920.0, h / 1080.0
            left, top, right, bottom = 900 * sx, 220 * sy, 1120 * sx, 276 * sy

        pad_x = max(56, int(round((right - left) * 0.35)))
        pad_top = max(36, int(round((bottom - top) * 0.65)))
        pad_bottom = max(44, int(round((bottom - top) * 0.8)))
        x0 = max(0, int(math.floor(left)) - pad_x)
        y0 = max(0, int(math.floor(top)) - pad_top)
        x1 = min(w, int(math.ceil(right)) + pad_x)
        y1 = min(h, int(math.ceil(bottom)) + pad_bottom)
        crop = rgb.crop((x0, y0, x1, y1))

        # Check focus-ring pixels directly above the focused tab's top edge (within 8 px above top).
        target = THEME_FOCUS_RGB.get(theme, (255, 255, 255))
        ring_y0 = max(0, int(math.floor(top)) - 8)
        ring_y1 = max(ring_y0 + 1, int(math.floor(top)) + 1)
        ring_x0 = max(0, int(math.floor(left)) + 8)
        ring_x1 = min(w, int(math.ceil(right)) - 8)
        matching_px = 0
        total_px = 0
        for py in range(ring_y0, ring_y1):
            for px in range(ring_x0, ring_x1):
                r, g, b = rgb.getpixel((px, py))
                total_px += 1
                if abs(r - target[0]) <= 30 and abs(g - target[1]) <= 30 and abs(b - target[2]) <= 30:
                    matching_px += 1

        # Save 2x nearest-neighbor zoom so the 3 px focus stroke & 2 px ink keyline are razor sharp.
        zoomed = crop.resize((crop.width * 2, crop.height * 2), Image.Resampling.NEAREST)
        zoomed.save(dst_path)

        stats = image_stats(dst_path)
        stats["source_crop_px"] = [x0, y0, x1, y1]
        stats["tab_box_px"] = [round(left, 1), round(top, 1), round(right, 1), round(bottom, 1)]
        stats["focus_ring_target_rgb"] = list(target)
        stats["focus_ring_matching_px"] = matching_px
        stats["focus_ring_band_px"] = total_px
        stats["focus_ring_detected"] = matching_px >= max(30, int((ring_x1 - ring_x0) * 0.5))
        return stats


def extract_widget_summary(state):
    widgets = state.get("widgets") or []
    summary = []
    for w in widgets:
        if not isinstance(w, dict):
            continue
        summary.append({
            "class": w.get("class"),
            "name": w.get("name"),
            "visible": w.get("visible"),
            "box": w.get("box"),
            "texts": (w.get("texts") or [])[:40],
            "buttons": [
                {
                    "id": b.get("id"),
                    "label": b.get("label"),
                    "center": b.get("center"),
                    "box": b.get("box"),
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

    def norm_box(box):
        if not isinstance(box, list) or len(box) < 4:
            return None
        return [round(float(v) / scale, 1) for v in box[:4]]

    widgets = state.get("widgets") or []
    hud_widgets = [w for w in widgets if "combathud" in str(w.get("class") or "").lower()]
    pause_widgets = [w for w in widgets if "pausemenu" in str(w.get("class") or "").lower()]

    tab_buttons = {}
    filter_buttons = {}
    for w in widgets:
        cls = str(w.get("class") or "").lower()
        for b in (w.get("buttons") or []):
            if not isinstance(b, dict):
                continue
            bid = str(b.get("id") or "").lower()
            entry = {
                "label": b.get("label"),
                "center_px": b.get("center"),
                "box_px": b.get("box"),
                "center_1080": [round(float(v) / scale, 1) for v in (b.get("center") or [0, 0])[:2]],
                "box_1080": norm_box(b.get("box")),
                "enabled": b.get("enabled"),
            }
            if "pausemenu" in cls and bid in TABS:
                tab_buttons[bid] = entry
            elif "inventory" in cls and bid in [f.lower() for f in EXPECTED_FILTERS]:
                filter_buttons[bid] = entry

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

        # Keyboard focus close-up: from Settings, navigate Left to Inventory and select with Enter
        # so the focused Inventory tab stays focused and shows the open-bottom .tt-focus--own ring.
        bridge.tap("Left", hold_s=0.08)
        bridge.wait(0.2)
        bridge.tap("Enter", hold_s=0.08)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
        bridge.wait(0.3)
        focus_full_shot = os.path.join(theme_dir, f"pause_{theme}_focus_tab.png")
        bridge.screenshot(focus_full_shot)
        focus_state = bridge.state(["game", "pause_menu", "focus", "widgets"])
        focus_geom = measure_geometry(focus_state)
        inv_tab_box = (focus_geom.get("tab_buttons") or {}).get("inventory", {}).get("box_px")
        closeup_shot = os.path.join(theme_dir, f"pause_{theme}_focus_closeup.png")
        result["screenshots"]["focus_tab"] = image_stats(focus_full_shot)
        result["screenshots"]["focus_closeup"] = crop_focus_closeup(
            focus_full_shot, closeup_shot, inv_tab_box, theme
        )
        result["focus_probe"] = {
            "active_tab": (focus_state.get("pause_menu") or {}).get("active_tab"),
            "focus": focus_state.get("focus"),
            "tab_box_px": inv_tab_box,
        }

        # Gamepad inventory capture in BOTH themes: switch to Gamepad via RB -> Settings, then LB -> Inventory.
        bridge.tap("Gamepad_RightShoulder", hold_s=0.1)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="settings"', timeout_s=5.0)
        bridge.wait(0.2)
        bridge.tap("Gamepad_LeftShoulder", hold_s=0.1)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
        bridge.wait(0.3)
        gp_shot = os.path.join(theme_dir, f"pause_{theme}_gamepad_inventory.png")
        bridge.screenshot(gp_shot)
        gp_state = bridge.state(["game", "pause_menu", "focus", "widgets"])
        result["screenshots"]["gamepad_inventory"] = image_stats(gp_shot)
        result["gamepad_probe"] = {
            "active_tab": (gp_state.get("pause_menu") or {}).get("active_tab"),
            "focus": gp_state.get("focus"),
            "geometry": measure_geometry(gp_state),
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
            min_w = 200 if key == "focus_closeup" else 1280
            min_h = 100 if key == "focus_closeup" else 720
            assert_check(
                f"{theme}/{key}: non-blank image",
                st["non_blank"] and st["width"] >= min_w and st["height"] >= min_h,
                f"{st['width']}x{st['height']} max_stddev={st['max_stddev']}",
            )
        if "focus_closeup" in tdata["screenshots"]:
            fc = tdata["screenshots"]["focus_closeup"]
            assert_check(
                f"{theme}/focus_closeup: .tt-focus--own ring pixels detected above focused tab",
                bool(fc.get("focus_ring_detected")),
                f"matching_px={fc.get('focus_ring_matching_px')}/{fc.get('focus_ring_band_px')} "
                f"target_rgb={fc.get('focus_ring_target_rgb')}",
            )
        assert_check(
            f"{theme}/gamepad_inventory: captured on inventory tab",
            "gamepad_inventory" in tdata["screenshots"]
            and (tdata.get("gamepad_probe") or {}).get("active_tab") == "inventory",
            f"active_tab={(tdata.get('gamepad_probe') or {}).get('active_tab')}",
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
                f"{theme}/{tab}: HUD stays under veil",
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

    # Cross-theme diffs for all 5 tabs + gamepad inventory
    for key in (*TABS, "gamepad_inventory"):
        sa = report["themes"]["Diorama"]["screenshots"].get(key)
        sb = report["themes"]["HighContrast"]["screenshots"].get(key)
        if sa and sb:
            diff = image_diff(sa["path"], sb["path"])
            report["theme_diffs"][key] = diff
            assert_check(
                f"theme_diff/{key}: Diorama vs HighContrast visually distinct",
                diff["distinct"],
                f"changed={diff['changed_pixel_pct']}% psnr={diff['psnr_db']}dB rms={diff['rms_rgb']}",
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
