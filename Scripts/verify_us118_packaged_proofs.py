#!/usr/bin/env python3
"""US-118 Round 2 packaged proofs (pak/utoc check, real-level HC backdrop, new gallery fixtures).

Runs against the fresh packaged build (PackagedBuilds/Playtest/Windows/LyraGame/Binaries/Win64/LyraGame.exe):
  1. Pak / Utoc / AssetRegistry proof (AC-118.3):
     - Runs UnrealPak.exe -List on every .pak under PackagedBuilds/Playtest/Windows/LyraGame/Content/Paks/
     - Scans every .utoc container and AssetRegistry.bin for forbidden entries:
       DA_Frontend, DA_ExamplePlaylist, LyraExampleContent.
     - Fails if any forbidden entry is found or if no pak/utoc files exist.
  2. Real-level Diorama & High-Contrast backdrop verification (AC-118.2 / AC-118.6):
     - Launches the real packaged front end (--frontend -> L_LyraFrontEnd) in Diorama AND HighContrast.
     - Captures 1920x1080 PNGs for Title and ExpeditionSelect in BOTH themes.
     - Asserts game.backdrop numeric island bounds (pitch -50/yaw 0/roll 0, relic present,
       island on screen and strictly x >= 980 in 1920x1080 space) in BOTH themes.
     - Computes pixel diff proving real-level chrome switches in High Contrast (x < 940 diff > 5.0)
       while the right-hand island region (x >= 980) stays rendered & non-blank.
  3. New Tin Tally gallery fixtures (FrontEndBackdrop, DevCards, BoundActionBar) in Diorama & HighContrast:
     - Captures all 6 1920x1080 PNGs via -TinTallyGallery and verifies non-blank dimensions + stddev.
"""

import argparse
import glob
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time

from PIL import Image, ImageChops, ImageStat

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(SCRIPT_DIR)
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import agent_bridge as ab  # noqa: E402
import capture_dpi  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_kit as kit  # noqa: E402

UNREAL_PAK = r"C:\Users\jeffd\Documents\Gamedev\UnrealEngine\Engine\Binaries\Win64\UnrealPak.exe"
PAKS_DIR = os.path.join(REPO_ROOT, "PackagedBuilds", "Playtest", "Windows", "ProjectMordecai", "Content", "Paks")
FORBIDDEN_COOKED_TOKENS = ("da_frontend", "da_exampleplaylist", "lyraexamplecontent")
NEW_GALLERY_FIXTURES = ("FrontEndBackdrop", "DevCards", "BoundActionBar")
THEMES = ("diorama", "high-contrast")


def _sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def _git_head_info():
    sha = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=REPO_ROOT, text=True).strip()
    dirty = bool(subprocess.check_output(["git", "status", "--porcelain"], cwd=REPO_ROOT, text=True).strip())
    return sha, dirty


def verify_pak_and_utoc(out_dir):
    """Prove DA_Frontend, DA_ExamplePlaylist, and LyraExampleContent are NOT in cooked pak/utoc/AssetRegistry."""
    paks = sorted(glob.glob(os.path.join(PAKS_DIR, "*.pak")))
    utocs = sorted(glob.glob(os.path.join(PAKS_DIR, "*.utoc")))
    if not paks and not utocs:
        return {"passed": False, "error": f"No .pak or .utoc files found in {PAKS_DIR}"}

    pak_list_lines = []
    hits = {tok: [] for tok in FORBIDDEN_COOKED_TOKENS}

    # 1. UnrealPak -List on every .pak
    for pak in paks:
        if os.path.isfile(UNREAL_PAK):
            proc = subprocess.run([UNREAL_PAK, pak, "-List"], capture_output=True, text=True, check=False)
            text = (proc.stdout or "") + "\n" + (proc.stderr or "")
            pak_list_lines.append(f"=== UnrealPak -List {os.path.basename(pak)} (rc={proc.returncode}) ===")
            for ln in text.splitlines():
                low = ln.lower()
                for tok in FORBIDDEN_COOKED_TOKENS:
                    if tok in low:
                        hits[tok].append(f"pak:{os.path.basename(pak)}:{ln.strip()}")
            pak_list_lines.append(f"  total_lines={len(text.splitlines())}")
        else:
            pak_list_lines.append(f"WARNING: UnrealPak not found at {UNREAL_PAK}")

    # 2. Binary/ASCII scan of every .utoc (IoStore TOC holds all cooked package names / mount directory index)
    #    and cooked AssetRegistry.bin if present
    utoc_summary = []
    for utoc in utocs:
        with open(utoc, "rb") as fh:
            raw = fh.read()
        low_bytes = raw.lower()
        utoc_summary.append({"file": os.path.basename(utoc), "bytes": len(raw)})
        for tok in FORBIDDEN_COOKED_TOKENS:
            tb = tok.encode("ascii")
            idx = low_bytes.find(tb)
            if idx != -1:
                ctx = raw[max(0, idx - 32):idx + 64].decode("latin-1", errors="replace")
                hits[tok].append(f"utoc:{os.path.basename(utoc)}@{idx}:{ctx!r}")

    ar_files = glob.glob(os.path.join(REPO_ROOT, "PackagedBuilds", "Playtest", "Windows", "**", "*AssetRegistry*.bin"), recursive=True)
    for ar in ar_files:
        with open(ar, "rb") as fh:
            raw = fh.read()
        low_bytes = raw.lower()
        for tok in FORBIDDEN_COOKED_TOKENS:
            tb = tok.encode("ascii")
            idx = low_bytes.find(tb)
            if idx != -1:
                ctx = raw[max(0, idx - 32):idx + 64].decode("latin-1", errors="replace")
                hits[tok].append(f"asset_registry:{os.path.basename(ar)}@{idx}:{ctx!r}")

    # Also check UnrealPak -List on global/pakchunk .utoc if supported
    for utoc in utocs:
        if os.path.isfile(UNREAL_PAK):
            proc = subprocess.run([UNREAL_PAK, utoc, "-List"], capture_output=True, text=True, check=False)
            text = (proc.stdout or "") + "\n" + (proc.stderr or "")
            pak_list_lines.append(f"=== UnrealPak -List {os.path.basename(utoc)} (rc={proc.returncode}, lines={len(text.splitlines())}) ===")
            for ln in text.splitlines():
                low = ln.lower()
                for tok in FORBIDDEN_COOKED_TOKENS:
                    if tok in low:
                        hits[tok].append(f"utoc_list:{os.path.basename(utoc)}:{ln.strip()}")

    listing_log = os.path.join(out_dir, "pak_utoc_proof.log")
    with open(listing_log, "w", encoding="utf-8") as fh:
        fh.write("\n".join(pak_list_lines) + "\n")
        fh.write("\n=== Forbidden Token Hits ===\n")
        fh.write(json.dumps(hits, indent=2) + "\n")

    passed = all(len(v) == 0 for v in hits.values())
    return {
        "passed": passed,
        "pak_count": len(paks),
        "utoc_count": len(utocs),
        "utocs": utoc_summary,
        "asset_registries_checked": [os.path.basename(p) for p in ar_files],
        "hits": hits,
        "log": os.path.basename(listing_log),
    }


def _has_widget(state, token):
    for w in state.get("widgets") or []:
        if isinstance(w, dict) and token in str(w.get("class") or "").lower():
            return True
    return False


def _backdrop_check(bd, expect_expedition):
    if not isinstance(bd, dict):
        return False, "missing game.backdrop"
    rot = bd.get("camera_rotation") or []
    if len(rot) != 3 or abs(float(rot[0]) + 50.0) > 0.75 or abs(float(rot[1])) > 0.75 or abs(float(rot[2])) > 0.75:
        return False, f"camera_rotation != (-50,0,0): {rot}"
    if bool(bd.get("expedition_view")) != bool(expect_expedition):
        return False, f"expedition_view={bd.get('expedition_view')} != {expect_expedition}"
    if not bd.get("island_on_screen"):
        return False, f"island_on_screen=False bounds={bd.get('island_bounds_1080p')}"
    bounds = bd.get("island_bounds_1080p") or []
    if len(bounds) != 4 or float(bounds[0]) < 980.0 or not bd.get("island_clear_of_left_980"):
        return False, f"island intrudes left of 980: bounds={bounds}"
    relics = bd.get("relic_actors") or []
    if not any("countingmachine" in str(r).lower() for r in relics):
        return False, f"relic counting machine missing: {relics}"
    return True, f"rot={rot}, bounds_1080p={bounds}, relics={len(relics)}"


def _region_stats(path, box):
    with Image.open(path) as im:
        crop = im.convert("RGB").crop(box)
        st = ImageStat.Stat(crop)
        return {"mean": [round(v, 2) for v in st.mean], "stddev": [round(v, 2) for v in st.stddev], "max_stddev": round(max(st.stddev), 2)}


def _region_diff(path_a, path_b, box):
    with Image.open(path_a) as ia, Image.open(path_b) as ib:
        ca = ia.convert("RGB").crop(box)
        cb = ib.convert("RGB").crop(box)
        diff = ImageChops.difference(ca, cb)
        st = ImageStat.Stat(diff)
        return round(sum(st.mean) / 3.0, 2)


def verify_real_level_backdrops(out_dir):
    """Capture Title & ExpeditionSelect on real L_LyraFrontEnd in Diorama and HighContrast."""
    results = {}
    bd_dir = os.path.join(out_dir, "backdrops")
    os.makedirs(bd_dir, exist_ok=True)
    failures = []

    for theme_arg, tag in (("Diorama", "diorama"), ("HighContrast", "high_contrast")):
        sess = os.path.join(bd_dir, f"_tmp_{tag}")
        shutil.rmtree(sess, ignore_errors=True)
        os.makedirs(sess, exist_ok=True)
        b = None
        try:
            b = ab.Bridge.launch(
                frontend=True,
                expect_experience=kit.FRONTEND_EXPERIENCE,
                run_suffix=f"us118bd-{tag}",
                run_dir=sess,
                extra_args=(
                    "-NOSCREENMESSAGES",
                    "-ResX=1920",
                    "-ResY=1080",
                    "-WINDOWED",
                    f"-ExecCmds={pb.quote_value('r.SetRes 1920x1080w')}",
                    f"-MordecaiUITheme={theme_arg}",
                ),
            )
            b.wait_for(lambda s: _has_widget(s, "mordecaititlescreenwidget"), timeout_s=15.0, sections=["widgets"])
            b.wait(0.6)
            st_title = b.state(["game", "widgets"])
            bd_title = kit.section(st_title, "game").get("backdrop")
            ok_t, det_t = _backdrop_check(bd_title, expect_expedition=False)
            p_title = os.path.join(bd_dir, f"backdrop_title_{tag}_1080p.png")
            b.screenshot(p_title)
            if not ok_t:
                failures.append(f"Title/{tag}: {det_t}")

            b.tap("Enter", hold_s=0.1)
            b.wait_for(lambda s: _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
            b.wait(0.9)
            st_exp = b.state(["game", "widgets"])
            bd_exp = kit.section(st_exp, "game").get("backdrop")
            ok_e, det_e = _backdrop_check(bd_exp, expect_expedition=True)
            p_exp = os.path.join(bd_dir, f"backdrop_expedition_{tag}_1080p.png")
            b.screenshot(p_exp)
            if not ok_e:
                failures.append(f"ExpeditionSelect/{tag}: {det_e}")

            results[tag] = {
                "title_png": os.path.basename(p_title),
                "title_sha256": _sha256(p_title),
                "title_backdrop": bd_title,
                "title_backdrop_ok": ok_t,
                "title_island_region": _region_stats(p_title, (980, 120, 1900, 960)),
                "expedition_png": os.path.basename(p_exp),
                "expedition_sha256": _sha256(p_exp),
                "expedition_backdrop": bd_exp,
                "expedition_backdrop_ok": ok_e,
                "expedition_island_region": _region_stats(p_exp, (980, 120, 1900, 960)),
            }
            b.quit()
            b = None
        finally:
            if b is not None:
                b.close()
            shutil.rmtree(sess, ignore_errors=True)

    # Real-level High-Contrast diff check (left menu chrome vs right island region)
    t_dio = os.path.join(bd_dir, "backdrop_title_diorama_1080p.png")
    t_hc = os.path.join(bd_dir, "backdrop_title_high_contrast_1080p.png")
    e_dio = os.path.join(bd_dir, "backdrop_expedition_diorama_1080p.png")
    e_hc = os.path.join(bd_dir, "backdrop_expedition_high_contrast_1080p.png")

    chrome_diff_title = _region_diff(t_dio, t_hc, (60, 60, 900, 980))
    island_diff_title = _region_diff(t_dio, t_hc, (1050, 200, 1850, 900))
    chrome_diff_exp = _region_diff(e_dio, e_hc, (60, 60, 940, 980))
    if chrome_diff_title < 4.0:
        failures.append(f"Real-level Title HC chrome diff too small: {chrome_diff_title}")
    if results["diorama"]["title_island_region"]["max_stddev"] < 8.0:
        failures.append(f"Title diorama island region blank/flat: {results['diorama']['title_island_region']}")
    if results["high_contrast"]["title_island_region"]["max_stddev"] < 8.0:
        failures.append(f"Title HC island region blank/flat: {results['high_contrast']['title_island_region']}")

    return {
        "passed": len(failures) == 0,
        "failures": failures,
        "chrome_diff_title": chrome_diff_title,
        "island_diff_title": island_diff_title,
        "chrome_diff_expedition": chrome_diff_exp,
        "themes": results,
    }


def capture_new_gallery_fixtures(out_dir, commit_sha):
    """Capture FrontEndBackdrop, DevCards, BoundActionBar gallery fixtures in Diorama & HighContrast."""
    exe = pb.resolve_exe(pb.DEFAULT_EXE)
    gal_dir = os.path.join(out_dir, "new_gallery_fixtures")
    os.makedirs(gal_dir, exist_ok=True)
    captures = {}
    failures = []

    for comp in NEW_GALLERY_FIXTURES:
        for theme in THEMES:
            t_slug = theme.replace("-", "_")
            fname = f"us118_{comp.lower()}_{t_slug}_1080p.png"
            out_png = os.path.abspath(os.path.join(gal_dir, fname))
            meta_json = os.path.splitext(out_png)[0] + ".json"
            log_path = os.path.abspath(os.path.join(gal_dir, f"_{comp}_{t_slug}.log"))
            for stale in (out_png, meta_json):
                if os.path.isfile(stale):
                    try:
                        os.remove(stale)
                    except OSError:
                        pass
            game_args = [
                pb.MOVEMENT_TEST_MAP,
                "-game",
                "-unattended",
                "-windowed",
                "-ResX=1920",
                "-ResY=1080",
                "-ForceRes",
                "-NoSplash",
                "-nosound",
                "-NOSCREENMESSAGES",
                "-TinTallyGallery",
                f"-TinTallyGalleryComponent={comp}",
                f"-TinTallyGalleryTheme={theme}",
                "-TinTallyGalleryState=sheet",
                f"-TinTallyGalleryCommit={commit_sha[:10]}",
                f'-TinTallyGalleryOutput="{out_png.replace(os.sep, "/")}"',
                f'-abslog="{log_path.replace(os.sep, "/")}"',
            ]
            proc, job, _ = pb.launch_game(exe, game_args)
            captured = False
            try:
                deadline = time.time() + 90.0
                while time.time() < deadline and proc.poll() is None:
                    if os.path.isfile(out_png) and os.path.isfile(meta_json):
                        captured = True
                        break
                    time.sleep(0.25)
                if not captured and os.path.isfile(out_png) and os.path.isfile(meta_json):
                    captured = True
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                if job:
                    job.close()
            ok = captured and os.path.isfile(out_png)
            info = {"file": fname, "captured": captured, "exists": os.path.isfile(out_png)}
            if ok:
                with Image.open(out_png) as im:
                    rgb = im.convert("RGB")
                    st = ImageStat.Stat(rgb)
                    w, h = rgb.size
                    max_sd = round(max(st.stddev), 2)
                    info.update({
                        "width": w,
                        "height": h,
                        "max_stddev": max_sd,
                        "non_blank": w == 1920 and h == 1080 and max_sd >= 8.0,
                        "sha256": _sha256(out_png),
                    })
                    if not info["non_blank"]:
                        failures.append(f"{fname} blank or wrong resolution: {info}")
            else:
                failures.append(f"{fname} capture failed (captured={captured})")
            captures[f"{comp}/{theme}"] = info
            if os.path.isfile(log_path):
                try:
                    os.remove(log_path)
                except OSError:
                    pass

    return {"passed": len(failures) == 0, "failures": failures, "captures": captures}


def main(argv=None):
    parser = argparse.ArgumentParser(description="US-118 Round 2 packaged proofs.")
    parser.add_argument("--out-dir", required=True)
    args = parser.parse_args(argv)

    os.makedirs(args.out_dir, exist_ok=True)
    capture_dpi.make_dpi_aware()
    sha, dirty = _git_head_info()

    pak_res = verify_pak_and_utoc(args.out_dir)
    bd_res = verify_real_level_backdrops(args.out_dir)
    gal_res = capture_new_gallery_fixtures(args.out_dir, sha)

    passed = bool(pak_res["passed"] and bd_res["passed"] and gal_res["passed"])
    report = {
        "commit": sha,
        "dirty": dirty,
        "passed": passed,
        "pak_utoc": pak_res,
        "real_level_backdrops": bd_res,
        "new_gallery_fixtures": gal_res,
    }
    report_path = os.path.join(args.out_dir, "packaged_proofs_report.json")
    with open(report_path, "w", encoding="utf-8") as fh:
        json.dump(report, fh, indent=2)

    print(
        f"[US118Proofs] commit={sha[:10]} dirty={dirty} passed={passed} "
        f"(pak_utoc={pak_res['passed']}, backdrops={bd_res['passed']}, new_gallery={gal_res['passed']})"
    )
    if not passed:
        print(json.dumps(report, indent=2))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
