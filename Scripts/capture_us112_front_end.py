#!/usr/bin/env python3
"""Capture and numerically verify US-112 Tin Tally front-end gallery fixtures in both themes.

Captures TitleScreen, ExpeditionSelect, and LoadingScreen at 1920x1080 in both
diorama and high-contrast themes from the packaged game, verifies:
  - exact 1920x1080 dimensions
  - non-blank pixel statistics (max channel stddev >= 8.0)
  - zero debug green/yellow pixels and zero machine-name / Lyra text
  - widget geometry normalized to 1920x1080 against documented card boxes
  - per-theme visual distinction (diorama vs high-contrast)
  - ordered text dumps proving exact required copy
Optionally populates a marketing/us112/ folder with the 3 diorama 1080p stills and manifest.md.
"""

import argparse
from collections import deque
import json
import math
import os
import shutil
import socket
import subprocess
import sys
import time

from PIL import Image, ImageChops, ImageStat

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPTS_DIR = os.path.join(REPO_ROOT, "Scripts")
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import capture_dpi  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_kit as kit  # noqa: E402
import verify_marketing_media as vmm  # noqa: E402

US112_COMPONENTS = ("TitleScreen", "ExpeditionSelect", "LoadingScreen")
THEMES = ("diorama", "high-contrast")

FORBIDDEN_SUBSTRINGS = (
    "lyra",
    "show replay",
    "add player",
    "player 1:",
    "player 2:",
    "ue5-cl-0",
    "elimination",
    "exploder",
)


def image_stats(path):
    with Image.open(path) as img:
        rgb = img.convert("RGB")
        stat = ImageStat.Stat(rgb)
        w, h = rgb.size
        dbg = vmm.debug_color_stats(rgb)
        return {
            "path": os.path.abspath(path),
            "width": w,
            "height": h,
            "mean_rgb": [round(v, 2) for v in stat.mean],
            "stddev_rgb": [round(v, 2) for v in stat.stddev],
            "max_stddev": round(max(stat.stddev), 2),
            "non_blank": max(stat.stddev) >= 8.0 and w == 1920 and h == 1080,
            "debug_colors": dbg,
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
            "psnr_db": "inf" if math.isinf(psnr) else round(psnr, 3),
            "changed_pixel_pct": round(100.0 * changed / total, 3),
            "distinct": (changed / total) >= 0.01,
        }


def region_diff(path_a, path_b, box):
    """Compare two PNGs restricted to (left, top, right, bottom) to verify theme-invariant backdrop/art (V6/D8)."""
    with Image.open(path_a) as ia, Image.open(path_b) as ib:
        a = ia.convert("RGB").crop(box)
        b = ib.convert("RGB").crop(box)
        diff = ImageChops.difference(a, b)
        stat = ImageStat.Stat(diff)
        mean_a = ImageStat.Stat(a).mean
        mean_b = ImageStat.Stat(b).mean
        gray = diff.convert("L")
        hist = gray.histogram()
        total = float(sum(hist)) or 1.0
        changed = sum(hist[2:])
        return {
            "box": list(box),
            "rms_rgb": [round(v, 3) for v in stat.rms],
            "mean_a": [round(v, 2) for v in mean_a],
            "mean_b": [round(v, 2) for v in mean_b],
            "changed_pixel_pct": round(100.0 * changed / total, 3),
            "invariant": changed == 0,
        }


def measure_focus_ring_pixels(png_path, rect_1080, theme, band_out=22, band_bottom_extra=8, band_in=4):
    """Sample pixels in a hollow perimeter ring around rect_1080 and count Tin Tally Focus color pixels (F1).

    Diorama Colors.Focus is pure white #FFFFFF (distinct from cream enamel #EFE6D1 and dark backdrop).
    High Contrast Colors.Focus is pure yellow #FFFF00 (distinct from black/white high-contrast chrome).
    """
    if not rect_1080 or len(rect_1080) != 4:
        return {"count": 0, "outer_box": None, "inner_box": None, "error": "missing rect"}
    x, y, w, h = [int(round(v)) for v in rect_1080]
    with Image.open(png_path) as img:
        rgb = img.convert("RGB")
        iw, ih = rgb.size
        ox0 = max(0, x - band_out)
        oy0 = max(0, y - band_out)
        ox1 = min(iw, x + w + band_out)
        oy1 = min(ih, y + h + band_out + band_bottom_extra)
        ix0 = max(ox0, x + band_in)
        iy0 = max(oy0, y + band_in)
        ix1 = min(ox1, x + w - band_in)
        iy1 = min(oy1, y + h - band_in)

        px = rgb.load()
        count = 0
        is_hc = (theme == "high-contrast")
        for py in range(oy0, oy1):
            in_y = (iy0 <= py < iy1)
            for pxx in range(ox0, ox1):
                if in_y and (ix0 <= pxx < ix1):
                    continue
                r, g, b = px[pxx, py]
                if is_hc:
                    if r >= 230 and g >= 230 and b <= 35:
                        count += 1
                else:
                    if r >= 245 and g >= 245 and b >= 245:
                        count += 1
        return {
            "count": count,
            "outer_box": [ox0, oy0, ox1, oy1],
            "inner_box": [ix0, iy0, ix1, iy1],
            "theme": theme,
        }


def debug_color_stats_excluding_ring(png_path, outer_box, inner_box):
    """Run vmm.debug_color_stats with ONLY the hollow focus-ring band masked out (K2 / S8).

    Masks outer_box minus inner_box (top, bottom, left, right strips) so intentional High Contrast
    #FFFF00 focus-ring pixels are excluded while any debug green/yellow pixel inside the focused
    card or tag (inner_box) still fails the check.
    """
    with Image.open(png_path) as img:
        rgb = img.convert("RGB")
        raw = vmm.debug_color_stats(rgb)
        masked = rgb.copy()
        iw, ih = masked.size
        if outer_box and len(outer_box) == 4:
            ox0, oy0, ox1, oy1 = [max(0, int(v)) for v in outer_box]
            ox1 = min(iw, ox1)
            oy1 = min(ih, oy1)
            if inner_box and len(inner_box) == 4:
                ix0, iy0, ix1, iy1 = [int(v) for v in inner_box]
                ix0 = max(ox0, min(ox1, ix0))
                iy0 = max(oy0, min(oy1, iy0))
                ix1 = max(ix0, min(ox1, ix1))
                iy1 = max(iy0, min(oy1, iy1))
                strips = (
                    (ox0, oy0, ox1, iy0),
                    (ox0, iy1, ox1, oy1),
                    (ox0, iy0, ix0, iy1),
                    (ix1, iy0, ox1, iy1),
                )
            else:
                strips = ((ox0, oy0, ox1, oy1),)
            for sx0, sy0, sx1, sy1 in strips:
                if sx1 > sx0 and sy1 > sy0:
                    masked.paste((16, 16, 16), (sx0, sy0, sx1, sy1))
        res = vmm.debug_color_stats(masked)
        res["excluded_focus_outer_box"] = list(outer_box) if outer_box else None
        res["excluded_focus_inner_box"] = list(inner_box) if inner_box else None
        res["intentional_focus_yellow_pixels"] = max(
            0, int(raw.get("screen_debug_yellow_pixels", 0)) - int(res.get("screen_debug_yellow_pixels", 0))
        )
        return res


def measure_keycap_pixel_clearance(png_path, keycap_rect_1080, label_rect_1080):
    """Measure pixel clearance between keycap face/outer bounds and rendered glyph ink (K1 / R1 / S9).

    Both Diorama (#FBF3E1) and High Contrast (#FFFFFF) Tin Tally keycaps render dark glyph ink
    (<= 140 luma) on a bright face (>= 180 luma) enclosed by a watertight dark outline (< 180 luma).
    Flood-filling bright pixels (>= 180 luma) from the keycap center isolates the exact interior
    face (working identically on dark plates and on rotated tags/footers sitting over bright enamel);
    flood-filling non-face pixels from the outer AABB edges then isolates the exterior plus outline,
    leaving only the bright face and its enclosed glyph ink. Any clipped, cramped, or off-centre
    glyph collapses face_clear_ltrb / outer_clear_ltrb or fails vertical/horizontal centring.
    """
    if not keycap_rect_1080 or len(keycap_rect_1080) != 4:
        return {"ink_pixels": 0, "error": "missing keycap_rect"}
    x, y, w, h = [int(round(v)) for v in keycap_rect_1080]
    if w <= 4 or h <= 4:
        return {"ink_pixels": 0, "error": "degenerate keycap_rect"}

    with Image.open(png_path) as img:
        rgb = img.convert("RGB")
        iw, ih = rgb.size
        if x < 0 or y < 0 or x + w > iw or y + h > ih:
            return {"ink_pixels": 0, "error": "keycap_rect out of bounds"}
        px = rgb.load()

        def luma(ix, iy):
            r, g, b = px[x + ix, y + iy]
            return 0.299 * r + 0.587 * g + 0.114 * b

        # 1. Find the keycap's bright interior face: the largest 4-connected component of bright
        #    pixels (luma >= 180) that does NOT touch the outer AABB edges. This is immune to both
        #    landing inside a letter counter (e.g. 'o'/'p'/'e'/'g') and bright enamel slivers
        #    outside rotated keycaps (TitlePlayConfirm, ExpeditionCardStart).
        visited = [[False] * w for _ in range(h)]
        best_comp = []
        best_any = []
        for sy in range(h):
            for sx in range(w):
                if visited[sy][sx] or luma(sx, sy) < 180.0:
                    continue
                comp = []
                touches_edge = False
                fq = deque([(sx, sy)])
                visited[sy][sx] = True
                while fq:
                    cx, cy = fq.popleft()
                    comp.append((cx, cy))
                    if cx == 0 or cx == w - 1 or cy == 0 or cy == h - 1:
                        touches_edge = True
                    for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
                        if 0 <= nx < w and 0 <= ny < h and not visited[ny][nx] and luma(nx, ny) >= 180.0:
                            visited[ny][nx] = True
                            fq.append((nx, ny))
                if not touches_edge and len(comp) > len(best_comp):
                    best_comp = comp
                if len(comp) > len(best_any):
                    best_any = comp

        face = [[False] * w for _ in range(h)]
        for fx, fy in (best_comp if best_comp else best_any):
            face[fy][fx] = True

        # 2. Flood-fill non-face pixels from the AABB perimeter to isolate exterior + dark outline.
        border = [[False] * w for _ in range(h)]
        q = deque()

        def try_push_outside(ix, iy):
            if not border[iy][ix] and not face[iy][ix]:
                border[iy][ix] = True
                q.append((ix, iy))

        for iy in range(h):
            try_push_outside(0, iy)
            try_push_outside(w - 1, iy)
        for ix in range(w):
            try_push_outside(ix, 0)
            try_push_outside(ix, h - 1)

        while q:
            cx, cy = q.popleft()
            for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
                if 0 <= nx < w and 0 <= ny < h:
                    try_push_outside(nx, ny)

        xs = []
        ys = []
        for iy in range(h):
            for ix in range(w):
                if not border[iy][ix] and luma(ix, iy) <= 140.0:
                    xs.append(ix)
                    ys.append(iy)

        if not xs:
            return {
                "ink_pixels": 0,
                "outer_clear_ltrb": None,
                "face_clear_ltrb": None,
            }

        min_x, max_x = min(xs), max(xs)
        min_y, max_y = min(ys), max(ys)
        mid_y = (min_y + max_y) // 2
        mid_x = (min_x + max_x) // 2
        face_l = next((ix for ix in range(w) if not border[mid_y][ix]), 0)
        face_r = next((ix for ix in range(w - 1, -1, -1) if not border[mid_y][ix]), w - 1)
        face_t = next((iy for iy in range(h) if not border[iy][mid_x]), 0)
        face_b = next((iy for iy in range(h - 1, -1, -1) if not border[iy][mid_x]), h - 1)

        outer_clear = [min_x, min_y, (w - 1) - max_x, (h - 1) - max_y]
        face_clear = [min_x - face_l, min_y - face_t, face_r - max_x, face_b - max_y]
        return {
            "ink_pixels": len(xs),
            "ink_bbox": [x + min_x, y + min_y, x + max_x, y + max_y],
            "face_bounds": [face_l, face_t, face_r, face_b],
            "outer_clear_ltrb": outer_clear,
            "face_clear_ltrb": face_clear,
        }


def verify_hint_keycaps(component, theme, png_path, geom, root, normalized, check, img_height=1080):
    """K1 + R1 PIXEL + geometry verification for every front-end keycap and adjacent hint-bar gaps."""
    entries = geom.get("hint_keycaps")
    if not isinstance(entries, list) or len(entries) == 0:
        check(f"{component}/{theme}: hint_keycaps metadata present (K1)", False, f"hint_keycaps={entries}")
        return

    rx, ry, rw, rh = [float(v) for v in root] if (isinstance(root, list) and len(root) == 4) else (0.0, 0.0, 1920.0, 1080.0)
    sx = 1920.0 / (rw if rw > 0.0 else 1920.0)
    sy = 1080.0 / (rh if rh > 0.0 else 1080.0)
    scale_vh = float(img_height) / 1080.0
    expected_cap_h = 32.0 * scale_vh
    cap_h_tol = 1.0 * scale_vh

    measured = []
    hint_bar_caps = []
    for entry in entries:
        name = str(entry.get("name") or "unknown")
        group = str(entry.get("group") or "")
        text = str(entry.get("text") or "")
        kr = normalize_rect(entry.get("keycap_rect"), root)
        lr = normalize_rect(entry.get("label_rect"), root)
        des = entry.get("desired_label_size")
        des_1080 = [round(float(des[0]) * sx, 1), round(float(des[1]) * sy, 1)] if (isinstance(des, list) and len(des) == 2) else None
        ls = entry.get("local_size")
        local_1080 = [round(float(ls[0]) * sx, 1), round(float(ls[1]) * sy, 1)] if (isinstance(ls, list) and len(ls) == 2) else None

        # Use unrotated local_size when exported (needed for tilted +3/+1 deg caps); fall back to AABB keycap_rect.
        cap_w = (local_1080[0] if local_1080 else (kr[2] if kr else 0.0)) * scale_vh
        cap_h = (local_1080[1] if local_1080 else (kr[3] if kr else 0.0)) * scale_vh

        geom_clear = None
        horiz_geom_ok = False
        sized_ok = False
        if kr and lr:
            pad_l = round(lr[0] - kr[0], 1)
            pad_t = round(lr[1] - kr[1], 1)
            pad_r = round((kr[0] + kr[2]) - (lr[0] + lr[2]), 1)
            pad_b = round((kr[1] + kr[3]) - (lr[1] + lr[3]), 1)
            geom_clear = [pad_l, pad_t, pad_r, pad_b]
            horiz_geom_ok = (pad_l >= 4.0 and pad_r >= 4.0)
            if des_1080:
                sized_ok = (cap_w >= (des_1080[0] + 12.0) * scale_vh and cap_w >= expected_cap_h - cap_h_tol)

        pix = measure_keycap_pixel_clearance(png_path, kr, lr)
        oc = pix.get("outer_clear_ltrb")
        fc = pix.get("face_clear_ltrb")
        horiz_pix_ok = (
            pix.get("ink_pixels", 0) >= 50
            and isinstance(oc, list) and len(oc) == 4 and oc[0] >= 4 and oc[2] >= 4 and oc[1] >= 4 and oc[3] >= 4
            and isinstance(fc, list) and len(fc) == 4 and fc[0] >= 4 and fc[2] >= 4 and fc[1] >= 2 and fc[3] >= 2
        )

        check(
            f"{component}/{theme}: keycap '{name}' ({text}) horizontal clearance >=4px, >=6px/side padding, >=32px min width (K1/D12)",
            horiz_geom_ok and sized_ok and horiz_pix_ok,
            f"cap_wh={[round(cap_w, 1), round(cap_h, 1)]} keycap={kr} label={lr} desired={des_1080} geom_clear_ltrb={geom_clear} pix_outer_ltrb={oc} pix_face_ltrb={fc} ink={pix.get('ink_pixels')}",
        )

        # R1 / D12: Cap height 32 +/- 1 px at 1080p (scaled by vh/1080). For non-tilted caps, check AABB height too.
        is_tilted = group in ("tag", "card")
        height_ok = abs(cap_h - expected_cap_h) <= cap_h_tol
        if not is_tilted and kr:
            height_ok = height_ok and (abs(kr[3] * scale_vh - expected_cap_h) <= cap_h_tol)
        check(
            f"{component}/{theme}: keycap '{name}' ({text}) height 32 +/- 1px at 1080p scaled by vh/1080 (R1/D12)",
            height_ok,
            f"measured_h={round(cap_h, 1)} aabb_h={round(kr[3] * scale_vh, 1) if kr else None} expected={round(expected_cap_h, 2)} tol={round(cap_h_tol, 2)} local_1080={local_1080}",
        )

        # R1: Label vertically centred inside face: |face_clear_t - face_clear_b| <= 2 px.
        v_diff = abs(fc[1] - fc[3]) if (isinstance(fc, list) and len(fc) == 4) else None
        check(
            f"{component}/{theme}: keycap '{name}' ({text}) label vertically centred inside face (|top-bottom| <= 2px) (R1)",
            v_diff is not None and v_diff <= 2,
            f"face_clear_ltrb={fc} v_diff={v_diff}",
        )

        # R1 / D12: Loading F cap is a 32x32 square with F centred both horizontally and vertically.
        if name == "LoadingTipKey":
            h_diff = abs(fc[0] - fc[2]) if (isinstance(fc, list) and len(fc) == 4) else None
            sq_ok = abs(cap_w - expected_cap_h) <= cap_h_tol and abs(cap_h - expected_cap_h) <= cap_h_tol
            check(
                f"{component}/{theme}: LoadingTipKey '{text}' is 32x32 square centred both ways (R1/D12)",
                sq_ok and (h_diff is not None and h_diff <= 2) and (v_diff is not None and v_diff <= 2),
                f"cap_wh={[round(cap_w, 1), round(cap_h, 1)]} expected={round(expected_cap_h, 2)}+/-{round(cap_h_tol, 2)} face_clear_ltrb={fc} h_diff={h_diff} v_diff={v_diff}",
            )

        rec = {
            "name": name,
            "group": group,
            "text": text,
            "keycap_rect": kr,
            "local_size": local_1080,
            "measured_wh": [round(cap_w, 1), round(cap_h, 1)],
            "label_rect": lr,
            "desired_label_size": des_1080,
            "geom_clear_ltrb": geom_clear,
            "pixel_outer_clear_ltrb": oc,
            "pixel_face_clear_ltrb": fc,
            "ink_pixels": pix.get("ink_pixels", 0),
        }
        measured.append(rec)
        if group == "hint_bar" and kr:
            hint_bar_caps.append(rec)

    hint_bar_caps.sort(key=lambda r: r["keycap_rect"][0])
    paired_hint_pairs = {
        ("TitleHintUp", "TitleHintDown"),
        ("ExpeditionHintLeft", "ExpeditionHintRight"),
    }
    gaps = []
    for i in range(len(hint_bar_caps) - 1):
        a = hint_bar_caps[i]
        b = hint_bar_caps[i + 1]
        gap = round(b["keycap_rect"][0] - (a["keycap_rect"][0] + a["keycap_rect"][2]), 1)
        gaps.append({"left": a["name"], "right": b["name"], "gap_px": gap})
        if (a["name"], b["name"]) in paired_hint_pairs:
            check(
                f"{component}/{theme}: paired hint keycap gap {a['name']}->{b['name']} is 8 +/- 1 px (D12)",
                7.0 <= gap <= 9.0,
                f"gap_px={gap} a={a['keycap_rect']} b={b['keycap_rect']}",
            )
        else:
            check(
                f"{component}/{theme}: hint keycap gap {a['name']}->{b['name']} >=6px and non-overlapping (K1)",
                gap >= 6.0,
                f"gap_px={gap} a={a['keycap_rect']} b={b['keycap_rect']}",
            )

    normalized["hint_keycaps"] = measured
    normalized["hint_keycap_gaps"] = gaps


def normalize_rect(rect, root_rect):
    if not (isinstance(rect, list) and len(rect) == 4 and isinstance(root_rect, list) and len(root_rect) == 4):
        return None
    rx, ry, rw, rh = [float(v) for v in root_rect]
    if rw <= 0.0 or rh <= 0.0:
        return None
    x, y, w, h = [float(v) for v in rect]
    sx = 1920.0 / rw
    sy = 1080.0 / rh
    return [
        round((x - rx) * sx, 1),
        round((y - ry) * sy, 1),
        round(w * sx, 1),
        round(h * sy, 1),
    ]


def check_box(actual, expected, tol=18.0):
    if actual is None:
        return False, "missing rect"
    deltas = []
    for idx, exp_val in enumerate(expected):
        if exp_val is None:
            continue
        diff = abs(actual[idx] - exp_val)
        deltas.append((idx, actual[idx], exp_val, round(diff, 1)))
        if diff > tol:
            return False, f"actual={actual} expected={expected} (tol={tol})"
    return True, f"actual={actual} expected={expected}"


def capture_gallery_sheet(exe, out_dir, component, theme, commit_sha):
    comp_dir = os.path.join(out_dir, "gallery", component)
    os.makedirs(comp_dir, exist_ok=True)
    out_png = os.path.join(comp_dir, f"{component}_{theme}.png")
    out_json = os.path.splitext(out_png)[0] + ".json"
    for p in (out_png, out_json):
        if os.path.exists(p):
            os.remove(p)

    cmd = [
        exe,
        kit.MOVEMENT_TEST_MAP,
        "-WINDOWED",
        "-ResX=1920",
        "-ResY=1080",
        "-NOSCREENMESSAGES",
        "-MordecaiMarketingCapture",
        "-TinTallyGallery",
        f"-TinTallyGalleryComponent={component}",
        f"-TinTallyGalleryTheme={theme}",
        "-TinTallyGalleryState=sheet",
        f"-TinTallyGalleryCommit={commit_sha}",
        f"-TinTallyGalleryOutput={out_png}",
    ]
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    deadline = time.monotonic() + 75.0
    try:
        while time.monotonic() < deadline:
            if os.path.isfile(out_png) and os.path.isfile(out_json) and os.path.getsize(out_png) > 1024:
                time.sleep(0.5)
                break
            if proc.poll() is not None:
                break
            time.sleep(0.25)
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=10.0)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=5.0)

    if not os.path.isfile(out_png):
        return {"error": f"gallery output missing for {component}/{theme}", "path": out_png}
    stats = image_stats(out_png)
    if os.path.isfile(out_json):
        with open(out_json, encoding="utf-8") as fh:
            stats["metadata"] = json.load(fh)
    return stats


def verify_component_geometry_and_text(component, theme, stats, check):
    meta = stats.get("metadata") if isinstance(stats.get("metadata"), dict) else {}
    geom = meta.get("gallery_geometry") if isinstance(meta.get("gallery_geometry"), dict) else {}
    root = geom.get("root_rect")
    texts = geom.get("texts") if isinstance(geom.get("texts"), list) else []
    hostname = socket.gethostname().lower()

    # No forbidden Lyra or machine-name text
    lower_joined = " | ".join(str(t) for t in texts).lower()
    bad_hits = [tok for tok in FORBIDDEN_SUBSTRINGS if tok in lower_joined]
    if hostname and len(hostname) >= 4 and hostname in lower_joined:
        bad_hits.append(f"hostname:{hostname}")
    check(
        f"{component}/{theme}: no forbidden/debug/machine text",
        len(bad_hits) == 0,
        f"hits={bad_hits} texts={texts}",
    )

    normalized = {}
    if component == "TitleScreen":
        expected_texts = [
            "Project Mordecai",
            "Everything counts. Nothing lasts.",
            "Play",
            "Options",
            "Credits",
            "Quit",
            "Move",
            "Select",
        ]
        missing = [t for t in expected_texts if t not in texts]
        check(f"TitleScreen/{theme}: required copy present (visible only)", len(missing) == 0, f"missing={missing} texts={texts}")
        # V8: Collapsed version stamp text must NOT leak into visible texts
        check(
            f"TitleScreen/{theme}: collapsed Dev version stamp not in visible texts (V8)",
            "Dev" not in texts,
            f"texts={texts}",
        )
        # D6: Stock CommonInput KBM has no arrow glyphs; keyboard arrow keycaps render as text Up/Down
        check(
            f"TitleScreen/{theme}: arrow keycaps use text fallback Up/Down per Jeff's keycap decision (D6)",
            "Up" in texts and "Down" in texts,
            f"texts={texts}",
        )
        check(
            f"TitleScreen/{theme}: version stamp hidden",
            geom.get("version_stamp_visible") is False,
            f"version_stamp_visible={geom.get('version_stamp_visible')}",
        )
        # Documented 1920x1080 boxes from TitleScreen/README.md (760x368 plate accepted per D9)
        boxes = {
            "wordmark_plate_rect": (160, 120, 760, 368),
            "rail_rect": (136, 536, 408, 20),
            "play_button_rect": (160, 600, 360, 64),
            "options_button_rect": (160, 692, 360, 64),
            "credits_button_rect": (160, 784, 360, 64),
            "quit_button_rect": (160, 876, 360, 64),
        }
        for key, exp in boxes.items():
            norm = normalize_rect(geom.get(key), root)
            normalized[key] = norm
            ok, detail = check_box(norm, exp, tol=24.0)
            check(f"TitleScreen/{theme}: {key} matches card box", ok, detail)

        # F1 / S4 / S8: PIXEL check that the focus ring is visibly drawn around PlayButton (~half measured) + unfocused negative control.
        # band_in=24 accounts for the +3.0 deg rotated tag's vertical slant inside its AABB so outer_box minus inner_box
        # covers the entire rotated ring band while leaving the tag interior unmasked for S8 debug_colors (#256).
        play_rect = normalized.get("play_button_rect")
        focus_sample = measure_focus_ring_pixels(stats["path"], play_rect, theme, band_out=22, band_bottom_extra=22, band_in=24)
        normalized["play_focus_ring_pixels"] = focus_sample
        play_min = 1200 if theme == "high-contrast" else 350
        check(
            f"TitleScreen/{theme}: focus ring pixels visible around PlayButton (F1/S4)",
            focus_sample["count"] >= play_min,
            f"count={focus_sample['count']} min={play_min} outer={focus_sample['outer_box']} theme={theme}",
        )
        quit_rect = normalized.get("quit_button_rect")
        quit_neg = measure_focus_ring_pixels(stats["path"], quit_rect, theme, band_out=22, band_bottom_extra=22, band_in=24)
        normalized["quit_unfocused_ring_pixels"] = quit_neg
        check(
            f"TitleScreen/{theme}: unfocused QuitButton has ~0 focus ring pixels (S4 negative control)",
            quit_neg["count"] <= 10,
            f"count={quit_neg['count']} max=10 outer={quit_neg['outer_box']} theme={theme}",
        )

        # V1: Title & tagline must sit fully inside wordmark plate with padding on all four sides
        plate = normalized.get("wordmark_plate_rect")
        title_r = normalize_rect(geom.get("title_text_rect"), root)
        tag_r = normalize_rect(geom.get("tagline_text_rect"), root)
        normalized["title_text_rect"] = title_r
        normalized["tagline_text_rect"] = tag_r
        if plate and tag_r:
            pad_l = round(tag_r[0] - plate[0], 1)
            pad_t = round(tag_r[1] - plate[1], 1)
            pad_r = round((plate[0] + plate[2]) - (tag_r[0] + tag_r[2]), 1)
            pad_b = round((plate[1] + plate[3]) - (tag_r[1] + tag_r[3]), 1)
            inside = pad_l >= 16.0 and pad_t >= 16.0 and pad_r >= 16.0 and pad_b >= 16.0
            check(
                f"TitleScreen/{theme}: tagline sits fully inside wordmark plate with >=16px padding (V1)",
                inside,
                f"plate={plate} tagline={tag_r} pads=(L={pad_l},T={pad_t},R={pad_r},B={pad_b})",
            )
        else:
            check(
                f"TitleScreen/{theme}: tagline sits fully inside wordmark plate with >=16px padding (V1)",
                False,
                f"plate={plate} tagline={tag_r}",
            )

    elif component == "ExpeditionSelect":
        expected_texts = [
            "Choose an Expedition",
            "EXPEDITION",
            "Mordecai Arena",
            "Dev test arena",
            "MovementTestMap",
            "An enemy-free floor with steps.",
            "CombatTestMap",
            "A passive TestDummy and a fixed-cadence TestAttacker.",
            "Start",
            "SAVE",
            "Continue",
            "New Game",
            "Coming Soon",
            "Move",
            "Back",
        ]
        missing = [t for t in expected_texts if t not in texts]
        check(f"ExpeditionSelect/{theme}: required copy present (visible only)", len(missing) == 0, f"missing={missing} texts={texts}")
        # D6: Stock CommonInput KBM has no arrow glyphs; keyboard arrow keycaps render as text Left/Right
        check(
            f"ExpeditionSelect/{theme}: arrow keycaps use text fallback Left/Right per Jeff's keycap decision (D6)",
            "Left" in texts and "Right" in texts,
            f"texts={texts}",
        )
        # V5: Primary playlist card has default focus on open with visible Start hint
        check(
            f"ExpeditionSelect/{theme}: default card focused on open (V5)",
            geom.get("default_card_focused") is True,
            f"default_card_focused={geom.get('default_card_focused')}",
        )
        start_hint_norm = normalize_rect(geom.get("focused_start_hint_rect"), root)
        normalized["focused_start_hint_rect"] = start_hint_norm
        check(
            f"ExpeditionSelect/{theme}: focused card Start hint has positive geometry (V5)",
            start_hint_norm is not None and start_hint_norm[2] > 10.0 and start_hint_norm[3] > 10.0,
            f"focused_start_hint_rect={start_hint_norm}",
        )
        check(
            f"ExpeditionSelect/{theme}: empty state hidden when playlist present",
            geom.get("empty_state_visible") is False,
            f"empty_state_visible={geom.get('empty_state_visible')}",
        )
        boxes = {
            "header_tag_rect": (160, 72, None, None),
            "rail_rect": (136, 200, 1648, 20),
            "locked_slot_rect": (800, 252, 360, 604),
        }
        for key, exp in boxes.items():
            norm = normalize_rect(geom.get(key), root)
            normalized[key] = norm
            ok, detail = check_box(norm, exp, tol=24.0)
            check(f"ExpeditionSelect/{theme}: {key} matches card box", ok, detail)
        prim = geom.get("primary_card_rects") or []
        prim0 = normalize_rect(prim[0], root) if prim else None
        normalized["primary_card_0"] = prim0
        ok, detail = check_box(prim0, (160, 252, 600, 604), tol=24.0)
        check(f"ExpeditionSelect/{theme}: primary_card_0 matches card box", ok, detail)

        # F1 / S4 / S8: PIXEL check that the focus ring is visibly drawn around focused Expedition card (~half measured) + unfocused negative control.
        # band_in=18 accounts for the +1.0 deg rotated card's slant inside its AABB so outer_box minus inner_box
        # covers the entire rotated ring band while leaving the card interior unmasked for S8 debug_colors (#256).
        card_focus_sample = measure_focus_ring_pixels(stats["path"], prim0, theme, band_out=22, band_bottom_extra=12, band_in=18)
        normalized["primary_card_0_focus_ring_pixels"] = card_focus_sample
        card_min = 3500 if theme == "high-contrast" else 2000
        check(
            f"ExpeditionSelect/{theme}: focus ring pixels visible around primary_card_0 (F1/S4)",
            card_focus_sample["count"] >= card_min,
            f"count={card_focus_sample['count']} min={card_min} outer={card_focus_sample['outer_box']} theme={theme}",
        )

        devs = geom.get("dev_card_rects") or []
        if len(devs) >= 2:
            d0 = normalize_rect(devs[0], root)
            d1 = normalize_rect(devs[1], root)
            normalized["dev_card_0"] = d0
            normalized["dev_card_1"] = d1
            ok0, det0 = check_box(d0, (1200, 252, 560, 272), tol=24.0)
            ok1, det1 = check_box(d1, (1200, 584, 560, 272), tol=24.0)
            check(f"ExpeditionSelect/{theme}: dev_card_0 matches card box", ok0, det0)
            check(f"ExpeditionSelect/{theme}: dev_card_1 matches card box", ok1, det1)
            dev0_neg = measure_focus_ring_pixels(stats["path"], d0, theme, band_out=22, band_bottom_extra=12, band_in=18)
            normalized["dev_card_0_unfocused_ring_pixels"] = dev0_neg
            check(
                f"ExpeditionSelect/{theme}: unfocused dev_card_0 has ~0 focus ring pixels (S4 negative control)",
                dev0_neg["count"] <= 10,
                f"count={dev0_neg['count']} max=10 outer={dev0_neg['outer_box']} theme={theme}",
            )
        else:
            check(
                f"ExpeditionSelect/{theme}: dev_card_0 and dev_card_1 rects present (S10)",
                False,
                f"expected >=2 dev_card_rects, got {len(devs)}: {devs}",
            )
            check(
                f"ExpeditionSelect/{theme}: unfocused dev_card_0 has ~0 focus ring pixels (S4/S10 negative control)",
                False,
                f"cannot run negative control: fewer than 2 dev_card_rects reported (got {len(devs)})",
            )

    elif component == "LoadingScreen":
        expected_texts = [
            "Project Mordecai",
            "Loading...",
            "Tip",
            "Pick up items. You can carry everything you find.",
        ]
        missing = [t for t in expected_texts if t not in texts]
        check(f"LoadingScreen/{theme}: required copy present", len(missing) == 0, f"missing={missing} texts={texts}")
        check(
            f"LoadingScreen/{theme}: tip visible",
            geom.get("tip_visible") is True,
            f"tip_visible={geom.get('tip_visible')}",
        )
        check(
            f"LoadingScreen/{theme}: throbber frame == 3",
            geom.get("throbber_frame") == 3,
            f"throbber_frame={geom.get('throbber_frame')}",
        )
        bg = normalize_rect(geom.get("background_rect"), root)
        title = normalize_rect(geom.get("title_text_rect"), root)
        tip = normalize_rect(geom.get("tip_border_rect"), root)
        normalized["background_rect"] = bg
        normalized["title_text_rect"] = title
        normalized["tip_border_rect"] = tip
        ok_bg, det_bg = check_box(bg, (0, 0, 1920, 1080), tol=4.0)
        check(f"LoadingScreen/{theme}: full-screen opaque background", ok_bg, det_bg)
        ok_title, det_title = check_box(title, (None, 432, None, None), tol=24.0)
        check(f"LoadingScreen/{theme}: wordmark top near y=432", ok_title, det_title)
        if tip:
            tip_bottom = round(tip[1] + tip[3], 1)
            normalized["tip_bottom_y"] = tip_bottom
            check(
                f"LoadingScreen/{theme}: tip bottom edge near y=984",
                abs(tip_bottom - 984.0) <= 24.0,
                f"tip_bottom={tip_bottom} expected=984.0",
            )
        else:
            check(f"LoadingScreen/{theme}: tip bottom edge near y=984", False, "missing tip_border_rect")

    # K1 / R1: PIXEL + geometry verification for every front-end keycap and adjacent hint-bar gaps
    verify_hint_keycaps(component, theme, stats["path"], geom, root, normalized, check, img_height=stats.get("height", 1080))

    return {"normalized_boxes_1080p": normalized, "texts": texts}


def write_marketing_bundle(report, marketing_dir):
    os.makedirs(marketing_dir, exist_ok=True)
    stills = [
        ("TitleScreen", "us112_title_screen_diorama_1080p.png",
         "Tin Tally title screen gallery fixture over diorama world-token backdrop: riveted enamel wordmark plate "
         "containing 'Project Mordecai' and 'Everything counts. Nothing lasts.' with inset padding, teal rail "
         "with four perforated menu tags on a threaded cord (Play focused with visible focus ring and Enter "
         "keycap, Options and Credits as dark translucent locked tags with lock glyphs and the cord occluded "
         "behind them, Quit below), and a bottom-right Move/Select hint bar with Up/Down and Enter keycaps."),
        ("ExpeditionSelect", "us112_expedition_select_diorama_1080p.png",
         "Tin Tally expedition select gallery fixture over a veiled world-token backdrop: 'Choose an Expedition' hanging "
         "header tag with grommet eyelet and front cord, wide teal rail, default-focused 'Mordecai Arena' card "
         "with visible focus ring, front cord, thumbnail slot, and Start Enter hint, dashed locked 'SAVE' "
         "slot showing 'Continue', 'New Game', and an enamel 'Coming Soon' tag, right-hand dev test cards "
         "('MovementTestMap' and 'CombatTestMap' loaded from packaged playlist definitions), and a bottom-right Move/Start/Back hint bar."),
        ("LoadingScreen", "us112_loading_screen_diorama_1080p.png",
         "Opaque Tin Tally loading screen on dark teal ground: 'Project Mordecai' wordmark centered above the "
         "tally-mark throbber (three lit strokes over dotted ghost strokes) beside 'Loading...', and a bottom "
         "'Tip' strip showing the centered F keycap and 'Pick up items. You can carry everything you find.'."),
    ]
    copied = []
    for comp, fname, look_for in stills:
        src = (report["gallery"].get(comp, {}).get("diorama") or {}).get("path")
        dst = os.path.join(marketing_dir, fname)
        if src and os.path.isfile(src):
            shutil.copy2(src, dst)
            st = image_stats(dst)
            copied.append({"component": comp, "file": fname, "path": os.path.abspath(dst), "look_for": look_for, "stats": st})

    video_note = (
        "Gallery fixture capture only; live packaged front-end stills and motion clips are produced by "
        "Scripts/capture_us118_marketing.py."
    )
    lines = [
        "# US-112 Front-End Gallery Manifest",
        "",
        "NOT ON CAMERA: Live 3D front-end level camera (captured separately in Scripts/capture_us118_marketing.py); dark translucent locked Options and Credits tags (screens deferred to US-113+).",
        "",
        "## Stills (1920x1080, Diorama Theme)",
        "",
    ]
    for item in copied:
        st = item["stats"]
        lines.append(f"### `{item['file']}`")
        lines.append(f"- Dimensions: {st['width']}x{st['height']} (max_stddev={st['max_stddev']}, debug_colors_passed={st['debug_colors']['passed']})")
        lines.append(f"- Look for: {item['look_for']}")
        lines.append("")
    lines += [
        "## Motion Clip",
        "",
        video_note,
        "",
    ]
    manifest_path = os.path.join(marketing_dir, "manifest.md")
    with open(manifest_path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines))
    return {"manifest": os.path.abspath(manifest_path), "stills": copied, "video": video_note}


def load_existing_gallery_sheet(src_dir, component, theme):
    """Load an existing gallery capture PNG + JSON sidecar without launching the game (for --verify-existing)."""
    out_png = os.path.join(src_dir, "gallery", component, f"{component}_{theme}.png")
    out_json = os.path.splitext(out_png)[0] + ".json"
    if not os.path.isfile(out_png):
        return {"error": f"existing gallery output missing for {component}/{theme}", "path": out_png}
    stats = image_stats(out_png)
    if os.path.isfile(out_json):
        with open(out_json, encoding="utf-8") as fh:
            stats["metadata"] = json.load(fh)
    return stats


def main():
    parser = argparse.ArgumentParser(description="Capture and verify US-112 front-end gallery fixtures.")
    parser.add_argument("--out-dir", required=True)
    parser.add_argument("--commit", default="unknown")
    parser.add_argument("--marketing-dir", default=None)
    parser.add_argument(
        "--verify-existing",
        default=None,
        help="Verify existing gallery PNG+JSON captures in this directory instead of launching the game.",
    )
    args = parser.parse_args()

    dpi_info = capture_dpi.make_dpi_aware()
    print(f"[US-112 Capture] DPI awareness: {dpi_info}")
    os.makedirs(args.out_dir, exist_ok=True)

    exe = pb.DEFAULT_EXE
    report = {
        "commit": args.commit,
        "verified_existing_dir": os.path.abspath(args.verify_existing) if args.verify_existing else None,
        "dpi": dpi_info,
        "gallery": {},
        "gallery_diffs": {},
        "geometry_and_text": {},
        "assertions": [],
        "passed": True,
    }

    def check(name, ok, detail):
        report["assertions"].append({"name": name, "passed": bool(ok), "detail": detail})
        if not ok:
            report["passed"] = False

    for comp in US112_COMPONENTS:
        report["gallery"][comp] = {}
        report["geometry_and_text"][comp] = {}
        for theme in THEMES:
            if args.verify_existing:
                print(f"[US-112 Capture] Verifying existing {comp} ({theme}) from {args.verify_existing}...")
                st = load_existing_gallery_sheet(args.verify_existing, comp, theme)
            else:
                print(f"[US-112 Capture] Capturing {comp} ({theme})...")
                st = capture_gallery_sheet(exe, args.out_dir, comp, theme, args.commit)
            report["gallery"][comp][theme] = st
            ok = "error" not in st and bool(st.get("non_blank"))
            check(
                f"gallery/{comp}/{theme}: 1920x1080 non-blank",
                ok,
                str(st.get("error") or f"{st.get('width')}x{st.get('height')} stddev={st.get('max_stddev')}"),
            )
            if "error" not in st:
                geom_res = verify_component_geometry_and_text(comp, theme, st, check)
                report["geometry_and_text"][comp][theme] = geom_res
            else:
                geom_res = {}

            if theme == "high-contrast" and comp in ("TitleScreen", "ExpeditionSelect") and "error" not in st:
                # K2 / S8: High Contrast Colors.Focus is intentional #FFFF00 around the focused control;
                # mask ONLY the hollow ring band (outer_box minus inner_box) so debug colors inside
                # the focused card/tag or anywhere else on the sheet still fail.
                norm_boxes = (geom_res.get("normalized_boxes_1080p") or {})
                focus_key = "play_focus_ring_pixels" if comp == "TitleScreen" else "primary_card_0_focus_ring_pixels"
                focus_info = norm_boxes.get(focus_key) or {}
                st["debug_colors"] = debug_color_stats_excluding_ring(
                    st["path"],
                    focus_info.get("outer_box"),
                    focus_info.get("inner_box"),
                )

            dbg = st.get("debug_colors") if isinstance(st.get("debug_colors"), dict) else {}
            check(
                f"gallery/{comp}/{theme}: debug_colors passed with 0 stray debug green/yellow pixels (K2)",
                bool(dbg.get("passed"))
                and int(dbg.get("world_debug_green_pixels", -1)) == 0
                and int(dbg.get("screen_debug_yellow_pixels", -1)) == 0,
                str(dbg),
            )

        sa = report["gallery"][comp].get("diorama") or {}
        sb = report["gallery"][comp].get("high-contrast") or {}
        if "error" not in sa and "error" not in sb:
            diff = image_diff(sa["path"], sb["path"])
            report["gallery_diffs"][comp] = diff
            check(
                f"gallery_diff/{comp}: diorama vs high-contrast distinct",
                diff["distinct"],
                f"changed={diff['changed_pixel_pct']}% psnr={diff['psnr_db']}dB",
            )
            # D8 / V6: Theme invariance applies to thumbnails and level-art stand-ins ONLY (not the veil)
            if comp == "TitleScreen":
                standin = region_diff(sa["path"], sb["path"], (1060, 260, 1740, 820))
                backdrop = region_diff(sa["path"], sb["path"], (1800, 80, 1900, 180))
                diff["v6_standin"] = standin
                diff["v6_backdrop"] = backdrop
                check(
                    "gallery_diff/TitleScreen: stand-in level art unchanged in high-contrast (D8/V6)",
                    standin["invariant"],
                    f"changed={standin['changed_pixel_pct']}% rms={standin['rms_rgb']}",
                )
                check(
                    "gallery_diff/TitleScreen: backdrop unchanged in high-contrast (D8/V6)",
                    backdrop["invariant"],
                    f"changed={backdrop['changed_pixel_pct']}% rms={backdrop['rms_rgb']}",
                )
            elif comp == "ExpeditionSelect":
                thumb = region_diff(sa["path"], sb["path"], (220, 360, 700, 580))
                veil = region_diff(sa["path"], sb["path"], (20, 920, 140, 1060))
                diff["d8_thumbnail"] = thumb
                diff["d8_veil"] = veil
                check(
                    "gallery_diff/ExpeditionSelect: card thumbnail unchanged in high-contrast (D8)",
                    thumb["invariant"],
                    f"changed={thumb['changed_pixel_pct']}% rms={thumb['rms_rgb']}",
                )
                hc_darker = sum(veil["mean_b"]) < sum(veil["mean_a"])
                check(
                    "gallery_diff/ExpeditionSelect: High Contrast veil follows Colors.Veil black 0.85 token (D8)",
                    (not veil["invariant"]) and hc_darker,
                    f"changed={veil['changed_pixel_pct']}% mean_diorama={veil['mean_a']} mean_hc={veil['mean_b']}",
                )

    if args.marketing_dir:
        report["marketing"] = write_marketing_bundle(report, args.marketing_dir)

    out_json = os.path.join(args.out_dir, "us112_gallery_report.json")
    with open(out_json, "w", encoding="utf-8") as fh:
        json.dump(report, fh, indent=2)
        fh.write("\n")

    lines = [
        "# US-112 Front-End Gallery Captures",
        "",
        f"- Passed: **{report['passed']}**",
        f"- Commit: `{args.commit}`",
        "",
        "## Gallery Sheets",
        "",
    ]
    for comp in US112_COMPONENTS:
        for theme in THEMES:
            st = report["gallery"][comp][theme]
            lines.append(
                f"- `{st.get('path')}` — {comp} ({theme}): {st.get('width')}x{st.get('height')}, "
                f"stddev={st.get('max_stddev')}, non_blank={st.get('non_blank')}"
            )
    lines += ["", "## Assertions", ""]
    for a in report["assertions"]:
        lines.append(f"- [{'PASS' if a['passed'] else 'FAIL'}] {a['name']}: {a['detail']}")

    out_md = os.path.join(args.out_dir, "us112_gallery_report.md")
    with open(out_md, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")

    print(f"[US-112 Capture] Done. passed={report['passed']} report={out_json}")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
