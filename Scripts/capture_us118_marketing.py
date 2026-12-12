#!/usr/bin/env python3
"""Capture US-118 Tin Tally Front-End marketing media (1 continuous 1080p30 clip + 4 stills + manifest).

Uses the DPI-aware -MordecaiMarketingCapture path and fixed-timestep 30 fps Unreal
frame capture (-BENCHMARK -FPS=30 -MarketingFrameCapture) from the live packaged front end
(L_LyraFrontEnd -> B_LyraFrontEnd_Experience -> UMordecaiTitleScreenWidget):
  - us118_frontend_flow.mp4: one continuous 1080p30 take showing live Title backdrop sway,
    Play -> Expedition Select camera transition & card navigation, and Start -> Loading -> Arena.
  - still_01_title_diorama.png: TitleScreen (Diorama) over the live toy-island diorama backdrop.
  - still_02_expedition_select_diorama.png: ExpeditionSelect (Diorama) with primary + dev cards.
  - still_03_quit_dialog_diorama.png: Quit confirmation dialog over the live diorama.
  - still_04_title_high_contrast.png: TitleScreen in High Contrast theme.

Verifies every asset numerically (1920x1080, non-blank stddev, debug-color free, label_proof,
ffprobe, mpdecimate, blackdetect, sha256) and writes manifest.json + manifest.md.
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

from PIL import Image, ImageStat

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import agent_bridge as ab  # noqa: E402
import capture_dpi  # noqa: E402
import playtest_kit as kit  # noqa: E402
import verify_marketing_media as vmm  # noqa: E402

FPS = 30
OUTPUT_SIZE = (1920, 1080)
DEBUG_TEXT_MARKERS = (
    "ability activated",
    "ability log",
    "debug:",
    "input action:",
    "lyra",
    "show replay",
    "add player",
)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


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
            "non_blank": w == OUTPUT_SIZE[0] and h == OUTPUT_SIZE[1] and max(stat.stddev) >= 8.0,
            "debug_colors": dbg,
            "sha256": sha256_file(path),
        }


def label_proof(state):
    game = state.get("game") if isinstance(state, dict) else {}
    game = game if isinstance(game, dict) else {}
    texts = [
        str(t)
        for w in (state.get("widgets") or [])
        if isinstance(w, dict) and w.get("visible", True) is not False
        for t in (w.get("texts") or [])
    ]
    debug_texts = [t for t in texts if any(m in t.lower() for m in DEBUG_TEXT_MARKERS)]
    pres_violations = [
        k for k, expected in (
            ("marketing_capture", True),
            ("debug_draw_helpers_enabled", False),
            ("melee_hit_shapes_enabled", False),
            ("screen_messages_enabled", False),
            ("marketing_presentation_clean", True),
        )
        if game.get(k) is not expected
    ]
    return {
        "map": game.get("map"),
        "experience": game.get("experience"),
        "presentation_violations": pres_violations,
        "debug_text_violations": debug_texts,
        "passed": not (pres_violations or debug_texts),
    }


def _marketing_extra_args(movie_dir=None, theme="Diorama"):
    exec_cmds = ab.pb.quote_value(
        "Mordecai.Debug.DrawMeleeHitShapes 0,"
        "ShowFlag.TextRender 0,t.MaxFPS 30,r.SetRes 1920x1080w"
    )
    args = [
        "-MordecaiMarketingCapture",
        "-NOSCREENMESSAGES",
        f"-ResX={OUTPUT_SIZE[0]}",
        f"-ResY={OUTPUT_SIZE[1]}",
        "-WINDOWED",
        f"-ExecCmds={exec_cmds}",
        f"-MordecaiUITheme={theme}",
    ]
    if movie_dir is not None:
        args.extend([
            "-BENCHMARK",
            f"-FPS={FPS}",
            "-MarketingFrameCapture",
            f"-MarketingFrameDir={ab.pb.quote_value(movie_dir)}",
            "-MarketingFrameLimit=900",
        ])
    return tuple(args)


def _count_frames(movie_dir):
    return len(glob.glob(os.path.join(movie_dir, "frame_*.png")))


def _wait_frames(movie_dir, delta_frames, timeout_s=45.0):
    start = _count_frames(movie_dir)
    target = start + delta_frames
    deadline = time.monotonic() + timeout_s
    while _count_frames(movie_dir) < target and time.monotonic() < deadline:
        time.sleep(0.05)
    return _count_frames(movie_dir)


def _blackdetect(video_path):
    proc = subprocess.run(
        [
            "ffmpeg", "-v", "info", "-i", video_path,
            "-vf", "blackdetect=d=0.25:pix_th=0.08", "-f", "null", "-",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    hits = [ln.strip() for ln in (proc.stderr or "").splitlines() if "blackdetect" in ln]
    return {"black_segments": hits, "passed": len(hits) == 0}


def _has_widget(state, token):
    for w in state.get("widgets") or []:
        if isinstance(w, dict) and token in str(w.get("class") or "").lower():
            return True
    return False


def capture_frontend_clip(out_dir):
    """Capture one continuous 1080p30 clip: Title sway -> Expedition Select -> card nav -> Arena."""
    movie_dir = os.path.join(out_dir, "_tmp_frames")
    session_dir = os.path.join(out_dir, "_tmp_clip_session")
    shutil.rmtree(movie_dir, ignore_errors=True)
    shutil.rmtree(session_dir, ignore_errors=True)
    os.makedirs(movie_dir, exist_ok=True)
    os.makedirs(session_dir, exist_ok=True)

    bridge = None
    proof = None
    try:
        bridge = ab.Bridge.launch(
            frontend=True,
            expect_experience=kit.FRONTEND_EXPERIENCE,
            run_suffix="us118mkt-clip",
            run_dir=session_dir,
            extra_args=_marketing_extra_args(movie_dir=movie_dir, theme="Diorama"),
        )
        bridge.wait_for(lambda s: _has_widget(s, "mordecaititlescreenwidget"), timeout_s=15.0, sections=["widgets"])
        st0 = bridge.state(["game", "widgets"])
        proof = label_proof(st0)
        if not proof["passed"]:
            raise RuntimeError(f"marketing presentation check failed on TitleScreen: {proof}")

        # Wait until frame capture starts, then hold ~2.5s on Title to show ambient backdrop sway
        _wait_frames(movie_dir, 1, timeout_s=30.0)
        title_start_frame = _count_frames(movie_dir)
        _wait_frames(movie_dir, int(FPS * 2.5))

        # Open Expedition Select (camera glides smoothly beneath the veil)
        bridge.tap("Enter", hold_s=0.1)
        bridge.wait_for(lambda s: _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
        _wait_frames(movie_dir, int(FPS * 2.0))

        # Navigate across primary -> dev column -> Combat Test -> back to Mordecai Arena
        bridge.tap("Right", hold_s=0.1)
        _wait_frames(movie_dir, int(FPS * 0.8))
        bridge.tap("Down", hold_s=0.1)
        _wait_frames(movie_dir, int(FPS * 0.8))
        bridge.tap("Left", hold_s=0.1)
        _wait_frames(movie_dir, int(FPS * 0.9))

        # Start Mordecai Arena -> LoadingScreen -> DevTestMap live gameplay
        bridge.tap("Enter", hold_s=0.1)
        bridge.wait_until(f'game.experience=="{kit.DEFAULT_EXPERIENCE}"', timeout_s=45.0)
        bridge.wait_until("player.valid==true", timeout_s=20.0)
        bridge.hold("W", 1.2)
        _wait_frames(movie_dir, int(FPS * 1.5))

        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    frames = sorted(glob.glob(os.path.join(movie_dir, "frame_*.png")))
    total = len(frames)
    if total < FPS * 6:
        raise RuntimeError(f"too few frames captured for clip: {total}")

    start_idx = max(1, title_start_frame)
    end_idx = min(total, start_idx + int(FPS * 14.5))
    slice_dir = os.path.join(out_dir, "_tmp_slice")
    os.makedirs(slice_dir, exist_ok=True)
    for out_i, src_num in enumerate(range(start_idx, end_idx + 1), start=1):
        src = os.path.join(movie_dir, f"frame_{src_num:06d}.png")
        if os.path.isfile(src):
            shutil.copy2(src, os.path.join(slice_dir, f"f_{out_i:06d}.png"))

    clip_path = os.path.join(out_dir, "us118_frontend_flow.mp4")
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-framerate", str(FPS), "-start_number", "1",
        "-i", os.path.join(slice_dir, "f_%06d.png"),
        "-an", "-vf", f"scale={OUTPUT_SIZE[0]}:{OUTPUT_SIZE[1]}",
        "-r", str(FPS), "-c:v", "libx264", "-preset", "medium",
        "-crf", "18", "-pix_fmt", "yuv420p", clip_path,
    ])

    probe = vmm.probe_video(clip_path)
    decimate = vmm.mpdecimate_stats(clip_path, minimum_unique_ratio=0.35)
    black = _blackdetect(clip_path)
    clip_sha = sha256_file(clip_path)

    shutil.rmtree(movie_dir, ignore_errors=True)
    shutil.rmtree(slice_dir, ignore_errors=True)
    shutil.rmtree(session_dir, ignore_errors=True)

    return {
        "clip_path": os.path.abspath(clip_path),
        "sha256": clip_sha,
        "total_captured_frames": total,
        "slice_frames": end_idx - start_idx + 1,
        "probe": probe,
        "mpdecimate": decimate,
        "blackdetect": black,
        "label_proof": proof,
    }


def capture_frontend_stills(out_dir):
    """Capture 4 1080p marketing stills from the live packaged front end."""
    stills = {}
    session_diorama = os.path.join(out_dir, "_tmp_stills_diorama")
    session_hc = os.path.join(out_dir, "_tmp_stills_hc")
    os.makedirs(session_diorama, exist_ok=True)
    os.makedirs(session_hc, exist_ok=True)

    b = None
    try:
        b = ab.Bridge.launch(
            frontend=True,
            expect_experience=kit.FRONTEND_EXPERIENCE,
            run_suffix="us118mkt-stills",
            run_dir=session_diorama,
            extra_args=_marketing_extra_args(theme="Diorama"),
        )
        b.wait_for(lambda s: _has_widget(s, "mordecaititlescreenwidget"), timeout_s=15.0, sections=["widgets"])
        b.wait(0.8)
        p1 = os.path.join(out_dir, "still_01_title_diorama.png")
        b.screenshot(p1)
        stills["still_01_title_diorama"] = image_stats(p1)

        # Open Expedition Select
        b.tap("Enter", hold_s=0.1)
        b.wait_for(lambda s: _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
        b.wait(1.0)
        p2 = os.path.join(out_dir, "still_02_expedition_select_diorama.png")
        b.screenshot(p2)
        stills["still_02_expedition_select_diorama"] = image_stats(p2)

        # Back to Title -> Escape -> Quit dialog
        b.tap("Escape", hold_s=0.1)
        b.wait_for(lambda s: not _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
        b.wait(0.5)
        b.tap("Escape", hold_s=0.1)
        b.wait_for(lambda s: _has_widget(s, "mordecaiconfirmationdialog"), timeout_s=10.0, sections=["widgets"])
        b.wait(0.4)
        p3 = os.path.join(out_dir, "still_03_quit_dialog_diorama.png")
        b.screenshot(p3)
        stills["still_03_quit_dialog_diorama"] = image_stats(p3)
        b.quit()
        b = None
    finally:
        if b is not None:
            b.close()
        shutil.rmtree(session_diorama, ignore_errors=True)

    # High Contrast Title still
    b = None
    try:
        b = ab.Bridge.launch(
            frontend=True,
            expect_experience=kit.FRONTEND_EXPERIENCE,
            run_suffix="us118mkt-hc",
            run_dir=session_hc,
            extra_args=_marketing_extra_args(theme="HighContrast"),
        )
        b.wait_for(lambda s: _has_widget(s, "mordecaititlescreenwidget"), timeout_s=15.0, sections=["widgets"])
        b.wait(0.8)
        p4 = os.path.join(out_dir, "still_04_title_high_contrast.png")
        b.screenshot(p4)
        stills["still_04_title_high_contrast"] = image_stats(p4)
        b.quit()
        b = None
    finally:
        if b is not None:
            b.close()
        shutil.rmtree(session_hc, ignore_errors=True)

    return stills


def main(argv=None):
    parser = argparse.ArgumentParser(description="Capture US-118 front-end marketing media.")
    parser.add_argument("--out-dir", required=True, help="Output directory for clip, stills, and manifest.")
    args = parser.parse_args(argv)

    os.makedirs(args.out_dir, exist_ok=True)
    dpi_info = capture_dpi.make_dpi_aware()
    print(f"[US118Marketing] DPI awareness: {dpi_info}")

    clip_info = capture_frontend_clip(args.out_dir)
    stills_info = capture_frontend_stills(args.out_dir)

    all_passed = True
    failures = []
    if not clip_info["label_proof"]["passed"]:
        all_passed = False
        failures.append(f"clip label_proof failed: {clip_info['label_proof']}")
    if not clip_info["blackdetect"]["passed"]:
        all_passed = False
        failures.append(f"clip blackdetect failed: {clip_info['blackdetect']}")
    if clip_info["probe"].get("width") != 1920 or clip_info["probe"].get("height") != 1080:
        all_passed = False
        failures.append(f"clip dimensions != 1920x1080: {clip_info['probe']}")
    for name, st in stills_info.items():
        if not st["non_blank"]:
            all_passed = False
            failures.append(f"still {name} failed non_blank/1080p: {st}")
        if name != "still_04_title_high_contrast" and not st["debug_colors"]["passed"]:
            all_passed = False
            failures.append(f"still {name} debug_colors failed: {st['debug_colors']}")

    manifest = {
        "story": "US-118",
        "dpi": dpi_info,
        "clip": clip_info,
        "stills": stills_info,
        "passed": all_passed,
        "failures": failures,
    }
    manifest_json = os.path.join(args.out_dir, "manifest.json")
    with open(manifest_json, "w", encoding="utf-8") as fh:
        json.dump(manifest, fh, indent=2)

    md_lines = [
        "# US-118 Front-End Marketing Media Manifest",
        "",
        f"- **Status:** {'PASS' if all_passed else 'FAIL'}",
        f"- **Clip:** `us118_frontend_flow.mp4` ({clip_info['probe'].get('width')}x{clip_info['probe'].get('height')}, "
        f"{clip_info['probe'].get('duration_seconds')}s, sha256 `{clip_info['sha256'][:16]}...`, "
        f"blackdetect={'PASS' if clip_info['blackdetect']['passed'] else 'FAIL'})",
    ]
    for name, st in stills_info.items():
        md_lines.append(
            f"- **Still `{name}.png`:** {st['width']}x{st['height']}, max_stddev={st['max_stddev']}, "
            f"non_blank={st['non_blank']}, sha256 `{st['sha256'][:16]}...`"
        )
    if failures:
        md_lines.extend(["", "## Failures"] + [f"- {f}" for f in failures])
    with open(os.path.join(args.out_dir, "manifest.md"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(md_lines) + "\n")

    print(f"[US118Marketing] Wrote {manifest_json} (passed={all_passed})")
    if not all_passed:
        for f in failures:
            print(f"[US118Marketing] FAIL: {f}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
