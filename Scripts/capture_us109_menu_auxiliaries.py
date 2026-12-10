#!/usr/bin/env python3
"""Capture US-109 both-theme gallery sheets (5 components) and live captures, verified numerically.

Gallery sheets (both Diorama and HighContrast):
  - DeathScreen
  - Dialog (Confirmation + Error + ControllerDisconnected)
  - ItemCard (Identified compare + Unidentified + Legendary)
  - SpellCard (Fireball + Stone Skin)
  - StatusTooltip (Stone Skin + Focused + Burning + Frostbitten)

Live captures (both Diorama and HighContrast):
  - Front-End Quit Confirmation Dialog (L_LyraFrontEnd)
  - DevTestMap Inventory ItemCard (unidentified & identified)
  - CombatTestMap DeathScreen over the arena (letting TestAttacker defeat the player)
"""

import argparse
import json
import math
import os
import subprocess
import sys
import time

from PIL import Image, ImageChops, ImageStat

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPTS_DIR = os.path.join(REPO_ROOT, "Scripts")
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import agent_bridge as ab  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_kit as kit  # noqa: E402

GALLERY_COMPONENTS = ("DeathScreen", "Dialog", "ItemCard", "SpellCard", "StatusTooltip")
GALLERY_THEMES = ("diorama", "high-contrast")
LIVE_THEMES = ("Diorama", "HighContrast")


def image_stats(path):
    with Image.open(path) as img:
        rgb = img.convert("RGB")
        stat = ImageStat.Stat(rgb)
        w, h = rgb.size
        return {
            "path": os.path.abspath(path),
            "width": w,
            "height": h,
            "mean_rgb": [round(v, 2) for v in stat.mean],
            "stddev_rgb": [round(v, 2) for v in stat.stddev],
            "max_stddev": round(max(stat.stddev), 2),
            "non_blank": max(stat.stddev) >= 8.0 and w >= 800 and h >= 600,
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
            "distinct": changed / total >= 0.01,
        }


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
    deadline = time.monotonic() + 60.0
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


def _rect_inside(inner, outer, tol=2.0):
    if not (isinstance(inner, list) and len(inner) == 4 and isinstance(outer, list) and len(outer) == 4):
        return False
    ix, iy, iw, ih = [float(v) for v in inner]
    ox, oy, ow, oh = [float(v) for v in outer]
    if iw <= 0.0 or ih <= 0.0 or ow <= 0.0 or oh <= 0.0:
        return False
    return (
        ix >= ox - tol
        and iy >= oy - tol
        and (ix + iw) <= (ox + ow) + tol
        and (iy + ih) <= (oy + oh) + tol
    )


def capture_live_surfaces(out_dir, theme):
    live_dir = os.path.join(out_dir, "live", theme.lower())
    os.makedirs(live_dir, exist_ok=True)
    extra_args = (
        "-MordecaiMarketingCapture",
        "-NOSCREENMESSAGES",
        "-ResX=1920",
        "-ResY=1080",
        "-WINDOWED",
        f"-ExecCmds={pb.quote_value('r.SetRes 1920x1080w')}",
        f"-MordecaiUITheme={theme}",
    )
    out = {"theme": theme, "screenshots": {}, "geometry": {}, "errors": []}

    # 1. Front-end Quit dialog
    b = None
    try:
        b = ab.Bridge.launch(
            frontend=True,
            expect_experience=kit.FRONTEND_EXPERIENCE,
            run_suffix=f"us109live-fe-{theme.lower()}",
            run_dir=os.path.join(live_dir, "session_fe"),
            extra_args=extra_args,
        )
        b.wait_until('focus.input_type=="MouseAndKeyboard"', timeout_s=8.0)
        b.wait(0.4)
        for _ in range(4):
            b.tap("Gamepad_DPad_Down", hold_s=0.1)
        b.tap("Gamepad_FaceButton_Bottom", hold_s=0.1)
        b.wait_for(
            lambda s: any(
                "mordecaiconfirmationdialog" in str(w.get("class") or "").lower()
                for w in (s.get("widgets") or []) if isinstance(w, dict)
            ),
            timeout_s=5.0,
            sections=["widgets"],
        )
        b.tap("Right", hold_s=0.1)  # switch hints cleanly back to KBM while keeping safe focus
        b.wait(0.3)
        st_dlg = b.state(["widgets"])
        dlg_w = next(
            (w for w in (st_dlg.get("widgets") or [])
             if isinstance(w, dict) and "mordecaiconfirmationdialog" in str(w.get("class") or "").lower()),
            None,
        )
        dlg_meta = (dlg_w or {}).get("dialog") if isinstance(dlg_w, dict) else None
        if isinstance(dlg_meta, dict):
            pr = dlg_meta.get("plate_rect")
            hr = dlg_meta.get("hint_bar_rect")
            out["geometry"]["live_dialog"] = {
                "plate_rect": pr,
                "hint_bar_rect": hr,
                "hint_bar_inside_plate": _rect_inside(hr, pr),
            }
        fe_shot = os.path.join(live_dir, f"live_dialog_{theme}.png")
        b.screenshot(fe_shot)
        out["screenshots"]["live_dialog"] = image_stats(fe_shot)
        b.tap("Escape", hold_s=0.1)
        b.wait(0.2)
    except Exception as exc:
        out["errors"].append(f"live_dialog: {exc}")
    finally:
        if b is not None:
            b.close()

    # 2. DevTestMap Inventory ItemCard (unidentified -> identified)
    b = None
    try:
        b = ab.Bridge.launch(
            map=kit.DEFAULT_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix=f"us109live-inv-{theme.lower()}",
            run_dir=os.path.join(live_dir, "session_inv"),
            extra_args=extra_args,
        )
        b.wait_until("pickups.prompt.hint_visible==true", timeout_s=10.0)
        b.walk_to(-400.0, 0.0, tol=60.0, timeout_s=10.0)
        b.wait_until('pickups.focused.label=="TestPickup_MysteriousAmulet"', timeout_s=4.0)
        b.tap("F", hold_s=0.1)
        b.wait_until("inventory.count>=1", timeout_s=4.0)
        b.tap("I", hold_s=0.1)
        b.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
        b.wait(0.3)
        st_unid = b.state(["widgets"])
        card_w = next(
            (w for w in (st_unid.get("widgets") or [])
             if isinstance(w, dict) and "mordecaiitemcardwidget" in str(w.get("class") or "").lower()),
            None,
        )
        card_meta = (card_w or {}).get("item_card") if isinstance(card_w, dict) else None
        if isinstance(card_meta, dict):
            cr = card_meta.get("card_rect")
            lr = card_meta.get("last_text_rect")
            out["geometry"]["live_itemcard_unid"] = {
                "card_rect": cr,
                "last_text": card_meta.get("last_text"),
                "last_text_rect": lr,
                "all_texts_inside_card": bool(card_meta.get("all_texts_inside_card")) and _rect_inside(lr, cr),
            }
        inv_unid = os.path.join(live_dir, f"live_itemcard_unid_{theme}.png")
        b.screenshot(inv_unid)
        out["screenshots"]["live_itemcard_unid"] = image_stats(inv_unid)

        st = b.state(["pause_menu"])
        rows = kit.section(kit.section(st, "pause_menu"), "inventory_tab").get("rows") or []
        id_btn = next((r.get("identify_button") for r in rows if isinstance(r, dict) and r.get("identify_button")), None)
        if id_btn and len(id_btn.get("center") or []) >= 2:
            c = id_btn["center"]
            b.click(float(c[0]), float(c[1]), button="Left")
            b.wait(0.4)
            st_id = b.state(["widgets"])
            card_w2 = next(
                (w for w in (st_id.get("widgets") or [])
                 if isinstance(w, dict) and "mordecaiitemcardwidget" in str(w.get("class") or "").lower()),
                None,
            )
            card_meta2 = (card_w2 or {}).get("item_card") if isinstance(card_w2, dict) else None
            if isinstance(card_meta2, dict):
                cr2 = card_meta2.get("card_rect")
                lr2 = card_meta2.get("last_text_rect")
                out["geometry"]["live_itemcard_id"] = {
                    "card_rect": cr2,
                    "last_text": card_meta2.get("last_text"),
                    "last_text_rect": lr2,
                    "all_texts_inside_card": bool(card_meta2.get("all_texts_inside_card")) and _rect_inside(lr2, cr2),
                }
            inv_id = os.path.join(live_dir, f"live_itemcard_id_{theme}.png")
            b.screenshot(inv_id)
            out["screenshots"]["live_itemcard_id"] = image_stats(inv_id)
    except Exception as exc:
        out["errors"].append(f"live_itemcard: {exc}")
    finally:
        if b is not None:
            b.close()

    # 3. CombatTestMap DeathScreen over the arena
    b = None
    try:
        b = ab.Bridge.launch(
            map=kit.COMBAT_TEST_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix=f"us109live-death-{theme.lower()}",
            run_dir=os.path.join(live_dir, "session_death"),
            extra_args=extra_args,
        )
        b.wait_until("player.valid==true", timeout_s=10.0)
        # Walk up to TestAttacker at (2100, 0) on CombatTestMap and wait for arena death
        st = b.state(["actors"], radius=3000.0)
        attacker = next(
            (a for a in (st.get("actors") or [])
             if isinstance(a, dict) and "attacker" in str(a.get("label") or "").lower()),
            None,
        )
        if attacker and isinstance(attacker.get("location"), list) and len(attacker["location"]) >= 2:
            ax, ay = float(attacker["location"][0]), float(attacker["location"][1])
            b.walk_to(ax - 100.0, ay, tol=70.0, timeout_s=25.0)
        else:
            b.walk_to(2000.0, 0.0, tol=70.0, timeout_s=25.0)
        b.wait_until("player.is_dead==true", timeout_s=45.0)
        b.wait(0.4)
        death_shot = os.path.join(live_dir, f"live_death_{theme}.png")
        b.screenshot(death_shot)
        out["screenshots"]["live_death"] = image_stats(death_shot)
    except Exception as exc:
        out["errors"].append(f"live_death: {exc}")
    finally:
        if b is not None:
            b.close()

    return out


def main():
    parser = argparse.ArgumentParser(description="Capture US-109 both-theme gallery and live screenshots.")
    parser.add_argument("--out-dir", required=True)
    parser.add_argument("--commit", default="unknown")
    parser.add_argument("--skip-live", action="store_true")
    args = parser.parse_args()
    os.makedirs(args.out_dir, exist_ok=True)

    exe = pb.DEFAULT_EXE
    report = {
        "commit": args.commit,
        "gallery": {},
        "gallery_diffs": {},
        "live": {},
        "live_diffs": {},
        "assertions": [],
        "passed": True,
    }

    def check(name, ok, detail):
        report["assertions"].append({"name": name, "passed": bool(ok), "detail": detail})
        if not ok:
            report["passed"] = False

    # Gallery sheets in both themes
    for comp in GALLERY_COMPONENTS:
        report["gallery"][comp] = {}
        for theme in GALLERY_THEMES:
            print(f"[US-109 Capture] Gallery {comp} ({theme})...")
            st = capture_gallery_sheet(exe, args.out_dir, comp, theme, args.commit)
            report["gallery"][comp][theme] = st
            ok = "error" not in st and bool(st.get("non_blank"))
            check(f"gallery/{comp}/{theme}: non-blank", ok, str(st.get("error") or f"{st.get('width')}x{st.get('height')} stddev={st.get('max_stddev')}"))
            meta_geom = (st.get("metadata") or {}).get("gallery_geometry") if isinstance(st.get("metadata"), dict) else None
            if comp == "Dialog":
                inside = isinstance(meta_geom, dict) and bool(meta_geom.get("hint_bar_inside_plate"))
                check(f"gallery/Dialog/{theme}: hint bar inside plate", inside, str(meta_geom))
            elif comp == "ItemCard":
                cards = meta_geom.get("cards") if isinstance(meta_geom, dict) else None
                for cname in ("GalleryRealItemCard_Rare", "GalleryRealItemCard_Unid", "GalleryRealItemCard_Gold"):
                    cinfo = cards.get(cname) if isinstance(cards, dict) else None
                    c_ok = (
                        isinstance(cinfo, dict)
                        and bool(cinfo.get("all_texts_inside_card"))
                        and _rect_inside(cinfo.get("last_text_rect"), cinfo.get("card_rect"))
                    )
                    check(f"gallery/ItemCard/{theme}/{cname}: last text inside card", c_ok, str(cinfo))
        sa = report["gallery"][comp].get("diorama") or {}
        sb = report["gallery"][comp].get("high-contrast") or {}
        if "error" not in sa and "error" not in sb:
            diff = image_diff(sa["path"], sb["path"])
            report["gallery_diffs"][comp] = diff
            check(f"gallery_diff/{comp}: themes visually distinct", diff["distinct"],
                  f"changed={diff['changed_pixel_pct']}% psnr={diff['psnr_db']}dB")

    # Live captures in both themes
    if not args.skip_live:
        for theme in LIVE_THEMES:
            print(f"[US-109 Capture] Live surfaces ({theme})...")
            res = capture_live_surfaces(args.out_dir, theme)
            report["live"][theme] = res
            check(f"live/{theme}: no errors", len(res["errors"]) == 0, str(res["errors"]))
            for key, st in res["screenshots"].items():
                check(f"live/{theme}/{key}: non-blank", bool(st.get("non_blank")),
                      f"{st.get('width')}x{st.get('height')} stddev={st.get('max_stddev')}")
            dlg_g = (res.get("geometry") or {}).get("live_dialog")
            check(f"live/{theme}/live_dialog: hint bar inside plate",
                  isinstance(dlg_g, dict) and bool(dlg_g.get("hint_bar_inside_plate")), str(dlg_g))
            for card_key in ("live_itemcard_unid", "live_itemcard_id"):
                cg = (res.get("geometry") or {}).get(card_key)
                check(f"live/{theme}/{card_key}: last text inside card",
                      isinstance(cg, dict) and bool(cg.get("all_texts_inside_card")), str(cg))
        for key in ("live_dialog", "live_itemcard_unid", "live_itemcard_id", "live_death"):
            sa = (report["live"].get("Diorama") or {}).get("screenshots", {}).get(key)
            sb = (report["live"].get("HighContrast") or {}).get("screenshots", {}).get(key)
            if sa and sb:
                diff = image_diff(sa["path"], sb["path"])
                report["live_diffs"][key] = diff
                check(f"live_diff/{key}: themes visually distinct", diff["distinct"],
                      f"changed={diff['changed_pixel_pct']}% psnr={diff['psnr_db']}dB")

    out_json = os.path.join(args.out_dir, "us109_captures_report.json")
    with open(out_json, "w", encoding="utf-8") as fh:
        json.dump(report, fh, indent=2)
        fh.write("\n")

    lines = ["# US-109 Menu Auxiliaries Both-Theme Captures", "", f"- Passed: **{report['passed']}**", f"- Commit: `{args.commit}`", ""]
    lines += ["## Gallery Sheets", ""]
    for comp in GALLERY_COMPONENTS:
        for theme in GALLERY_THEMES:
            st = report["gallery"][comp][theme]
            lines.append(f"- `{st.get('path')}` — {comp} ({theme}): {st.get('width')}x{st.get('height')}, stddev={st.get('max_stddev')}, non_blank={st.get('non_blank')}")
    lines += ["", "## Live Captures", ""]
    for theme, res in report["live"].items():
        for key, st in res.get("screenshots", {}).items():
            lines.append(f"- `{st.get('path')}` — {theme}/{key}: {st.get('width')}x{st.get('height')}, stddev={st.get('max_stddev')}, non_blank={st.get('non_blank')}")
    lines += ["", "## Assertions", ""]
    for a in report["assertions"]:
        lines.append(f"- [{'PASS' if a['passed'] else 'FAIL'}] {a['name']}: {a['detail']}")

    out_md = os.path.join(args.out_dir, "us109_captures_report.md")
    with open(out_md, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")

    print(f"[US-109 Capture] Done. passed={report['passed']} report={out_json}")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
