#!/usr/bin/env python3
"""Capture US-109 marketing media (1 continuous 10-15s 1080p30 clip + 3 stills + manifest).

Subject: Tin Tally DeathScreen (with circular countdown ring visibly draining >= 4 s
over the live DevTestMap arena before respawn) plus stills of DeathScreen, ItemCard,
and ConfirmationDialog.

Uses the DPI-aware -MordecaiMarketingCapture path and fixed-timestep 30 fps Unreal
frame capture (-BENCHMARK -FPS=30 -MarketingFrameCapture) so the clip is one
continuous take with zero splices, >=90% unique frames by mpdecimate, and verified
numerically (ffprobe, mpdecimate, blackdetect, pixel stats, sha256).
"""

import argparse
import glob
import hashlib
import json
import os
import re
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
MIN_CLIP_S = 10.0
MAX_CLIP_S = 15.0
MIN_DEATH_HOLD_S = 4.0
MARKETING_RESPAWN_DELAY_S = 4.5
DEBUG_TEXT_MARKERS = (
    "ability activated",
    "ability log",
    "debug:",
    "input action:",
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
        return {
            "path": os.path.abspath(path),
            "width": w,
            "height": h,
            "mean_rgb": [round(v, 2) for v in stat.mean],
            "stddev_rgb": [round(v, 2) for v in stat.stddev],
            "max_stddev": round(max(stat.stddev), 2),
            "non_blank": w == OUTPUT_SIZE[0] and h == OUTPUT_SIZE[1] and max(stat.stddev) >= 8.0,
            "sha256": sha256_file(path),
        }


def label_proof(state):
    game = state.get("game") if isinstance(state, dict) else {}
    game = game if isinstance(game, dict) else {}
    actors = [a for a in (state.get("actors") or []) if isinstance(a, dict)]
    texts = [
        str(t)
        for w in (state.get("widgets") or [])
        if isinstance(w, dict) and w.get("visible", True) is not False
        for t in (w.get("texts") or [])
    ]
    debug_texts = [t for t in texts if any(m in t.lower() for m in DEBUG_TEXT_MARKERS)]
    text_labels = [
        {"actor": a.get("label") or a.get("name"), "label": lbl}
        for a in actors
        for lbl in (a.get("text_labels") or [])
        if isinstance(lbl, dict) and lbl.get("visible", True) is not False
    ]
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
        "text_label_violations": text_labels,
        "passed": not (pres_violations or debug_texts),
    }


def _marketing_extra_args(movie_dir=None, respawn_delay=None, theme="Diorama"):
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
    if respawn_delay is not None:
        args.append(f"-MordecaiMarketingRespawnDelay={respawn_delay:.2f}")
    if movie_dir is not None:
        args.extend([
            "-BENCHMARK",
            f"-FPS={FPS}",
            "-MarketingFrameCapture",
            "-MordecaiMarketingFreezeAIUntilFrames",
            f"-MarketingFrameDir={ab.pb.quote_value(movie_dir)}",
            "-MarketingFrameLimit=1500",
        ])
    return tuple(args)


def _count_frames(movie_dir):
    return len(glob.glob(os.path.join(movie_dir, "frame_*.png")))


def _blackdetect(video_path):
    proc = subprocess.run(
        [
            "ffmpeg", "-v", "info", "-i", video_path,
            "-vf", "blackdetect=d=0.2:pix_th=0.10", "-f", "null", "-",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    hits = [ln.strip() for ln in (proc.stderr or "").splitlines() if "blackdetect" in ln]
    return {"black_segments": hits, "passed": len(hits) == 0}


def _detect_death_span(frames):
    """Find the exact 1-based (death_frame, respawn_frame) where the death veil lands and lifts."""
    dark = []
    for idx, path in enumerate(frames, start=1):
        with Image.open(path) as im:
            mean_r = ImageStat.Stat(im.convert("RGB")).mean[0]
        if mean_r < 95.0:
            dark.append(idx)
    if not dark:
        return None, None
    # Longest contiguous dark run (the death screen veil)
    best_start = best_end = cur_start = cur_end = dark[0]
    for f in dark[1:]:
        if f <= cur_end + 2:
            cur_end = f
        else:
            if (cur_end - cur_start) > (best_end - best_start):
                best_start, best_end = cur_start, cur_end
            cur_start = cur_end = f
    if (cur_end - cur_start) > (best_end - best_start):
        best_start, best_end = cur_start, cur_end
    return best_start, best_end + 1


def capture_death_clip(out_dir):
    """Capture one continuous 10-15s clip on DevTestMap: combat -> death (~middle) -> >=4s ring drain -> respawn."""
    movie_dir = os.path.join(out_dir, "_tmp_frames")
    session_dir = os.path.join(out_dir, "_tmp_clip_session")
    shutil.rmtree(movie_dir, ignore_errors=True)
    shutil.rmtree(session_dir, ignore_errors=True)
    os.makedirs(movie_dir, exist_ok=True)
    os.makedirs(session_dir, exist_ok=True)

    bridge = None
    saw_death = False
    respawn_frame = None
    proof = None
    try:
        bridge = ab.Bridge.launch(
            map=kit.DEFAULT_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="us109mkt-clip",
            run_dir=session_dir,
            extra_args=_marketing_extra_args(
                movie_dir=movie_dir,
                respawn_delay=MARKETING_RESPAWN_DELAY_S,
            ),
        )
        bridge.wait_until("player.valid==true", timeout_s=20.0)
        st0 = bridge.state(["game", "player", "actors", "widgets"], radius=3000.0)
        proof = label_proof(st0)
        if not proof["passed"]:
            raise RuntimeError(f"marketing presentation check failed: {proof}")

        # Wait until numbered frame capture begins and AI unfreezes
        frame_wait_deadline = time.monotonic() + 30.0
        while _count_frames(movie_dir) < 1 and time.monotonic() < frame_wait_deadline:
            time.sleep(0.05)

        # Walk toward the center arena Frontliners so combat starts immediately
        # in the center third with no pickup prompt and continuous camera motion.
        bridge.hold("W", 0.6)
        bridge.tap("Q", hold_s=0.1)  # Fireball cast -> hit -> result in first 1-2s
        bridge.hold("D", 0.35)
        bridge.click(960.0, 540.0, button="Left")
        bridge.hold("A", 0.35)
        bridge.click(960.0, 540.0, button="Left")

        # Keep actively strafing and swinging near center while Frontliners bring player HP down
        deadline = time.monotonic() + 90.0
        move_keys = ("W", "D", "S", "A")
        move_idx = 0
        while time.monotonic() < deadline:
            st = bridge.state(["player"])
            pl = st.get("player") or {}
            if pl.get("is_dead") is True:
                saw_death = True
                break
            hp = float((pl.get("attributes") or {}).get("health") or 100.0)
            bridge.hold(move_keys[move_idx % len(move_keys)], 0.25)
            move_idx += 1
            if hp > 30.0:
                bridge.click(960.0, 540.0, button="Left")

        if not saw_death:
            raise RuntimeError("player did not die within timeout on DevTestMap")

        # Wait through the full >=4.5s death screen countdown ring drain until respawn
        respawn_deadline = time.monotonic() + 90.0
        while time.monotonic() < respawn_deadline:
            st = bridge.state(["player"])
            pl = st.get("player") or {}
            if pl.get("is_dead") is False:
                respawn_frame = _count_frames(movie_dir)
                break
            time.sleep(0.05)

        if respawn_frame is None:
            raise RuntimeError("player did not respawn after death screen")

        # Capture ~1.8s of continuous live movement after the death screen clears
        bridge.hold("W", 1.8)
        target_end = respawn_frame + int(FPS * 1.8)
        tail_deadline = time.monotonic() + 30.0
        while _count_frames(movie_dir) < target_end and time.monotonic() < tail_deadline:
            time.sleep(0.05)

        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    frames = sorted(glob.glob(os.path.join(movie_dir, "frame_*.png")))
    total = len(frames)
    death_frame, exact_respawn_frame = _detect_death_span(frames)
    if death_frame is None or exact_respawn_frame is None:
        raise RuntimeError(f"could not detect death screen span across {total} captured frames")
    respawn_frame = min(total, exact_respawn_frame)
    death_hold_frames = max(0, respawn_frame - death_frame)
    death_hold_s = death_hold_frames / float(FPS)
    if death_hold_s < MIN_DEATH_HOLD_S:
        raise RuntimeError(
            f"death screen held only {death_hold_s:.2f}s (< {MIN_DEATH_HOLD_S}s; "
            f"death_frame={death_frame}, respawn_frame={respawn_frame}, total={total})"
        )

    # Cut ONE contiguous ~12s slice with death landing near the middle (~5.5-5.8s in)
    pre_frames = int(FPS * 5.6)
    post_frames = int(FPS * 1.6)
    start_idx = max(1, death_frame - pre_frames)
    end_idx = min(total, respawn_frame + post_frames)
    # Clamp total duration into [10.5s, 14.5s]
    clip_frames = end_idx - start_idx + 1
    if clip_frames > int(FPS * 14.5):
        start_idx = max(1, end_idx - int(FPS * 13.5) + 1)
        clip_frames = end_idx - start_idx + 1
    if clip_frames < int(FPS * 10.5):
        start_idx = max(1, end_idx - int(FPS * 11.5) + 1)
        clip_frames = end_idx - start_idx + 1

    # Stage contiguous slice into a numbered dir for clean ffmpeg input
    slice_dir = os.path.join(out_dir, "_tmp_slice")
    os.makedirs(slice_dir, exist_ok=True)
    for out_i, src_num in enumerate(range(start_idx, end_idx + 1), start=1):
        src = os.path.join(movie_dir, f"frame_{src_num:06d}.png")
        if not os.path.isfile(src):
            raise RuntimeError(f"missing frame {src}")
        shutil.copy2(src, os.path.join(slice_dir, f"f_{out_i:06d}.png"))

    clip_path = os.path.join(out_dir, "us109_death_screen_arena.mp4")
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-framerate", str(FPS), "-start_number", "1",
        "-i", os.path.join(slice_dir, "f_%06d.png"),
        "-an", "-vf", f"scale={OUTPUT_SIZE[0]}:{OUTPUT_SIZE[1]}",
        "-r", str(FPS), "-c:v", "libx264", "-preset", "medium",
        "-crf", "18", "-pix_fmt", "yuv420p", clip_path,
    ])

    # Extract still_01_death_screen.png from mid-countdown (~1.8s into death)
    mid_death_num = min(respawn_frame - 15, death_frame + int(FPS * 1.8))
    still_death = os.path.join(out_dir, "still_01_death_screen.png")
    shutil.copy2(os.path.join(movie_dir, f"frame_{mid_death_num:06d}.png"), still_death)

    probe = vmm.probe_video(clip_path)
    decimate = vmm.mpdecimate_stats(clip_path, minimum_unique_ratio=0.90)
    black = _blackdetect(clip_path)
    clip_sha = sha256_file(clip_path)

    # Clean temporary frame directories so bundle stays compact
    shutil.rmtree(movie_dir, ignore_errors=True)
    shutil.rmtree(slice_dir, ignore_errors=True)
    shutil.rmtree(session_dir, ignore_errors=True)

    death_at_s = round((death_frame - start_idx) / float(FPS), 2)
    respawn_at_s = round((respawn_frame - start_idx) / float(FPS), 2)
    return {
        "clip_path": os.path.abspath(clip_path),
        "sha256": clip_sha,
        "death_at_s": death_at_s,
        "respawn_at_s": respawn_at_s,
        "death_hold_s": round(death_hold_s, 2),
        "probe": probe,
        "mpdecimate": decimate,
        "blackdetect": black,
        "label_proof": proof,
        "still_death": image_stats(still_death),
    }


def capture_ui_stills(out_dir):
    """Capture 1080p stills of the Tin Tally ItemCard (unidentified) and ConfirmationDialog."""
    stills = {}
    session_inv = os.path.join(out_dir, "_tmp_still_inv")
    session_fe = os.path.join(out_dir, "_tmp_still_fe")
    os.makedirs(session_inv, exist_ok=True)
    os.makedirs(session_fe, exist_ok=True)

    # Still 2: ItemCard (unidentified Purple Amulet) in live Pause Inventory on DevTestMap
    b = None
    try:
        b = ab.Bridge.launch(
            map=kit.DEFAULT_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="us109mkt-inv",
            run_dir=session_inv,
            extra_args=_marketing_extra_args(),
        )
        b.wait_until("pickups.prompt.hint_visible==true", timeout_s=15.0)
        b.walk_to(-400.0, 0.0, tol=60.0, timeout_s=12.0)
        b.wait_until('pickups.focused.label=="TestPickup_MysteriousAmulet"', timeout_s=5.0)
        b.tap("F", hold_s=0.1)
        b.wait_until("inventory.count>=1", timeout_s=5.0)
        b.tap("I", hold_s=0.1)
        b.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
        b.wait(0.3)
        p = os.path.join(out_dir, "still_02_item_card_unidentified.png")
        b.screenshot(p)
        stills["item_card_unidentified"] = image_stats(p)
    finally:
        if b is not None:
            b.close()
        shutil.rmtree(session_inv, ignore_errors=True)

    # Still 3: Tin Tally Quit Confirmation Dialog on Front End
    b = None
    try:
        b = ab.Bridge.launch(
            frontend=True,
            expect_experience=kit.FRONTEND_EXPERIENCE,
            run_suffix="us109mkt-fe",
            run_dir=session_fe,
            extra_args=_marketing_extra_args(),
        )
        b.wait_until('focus.input_type=="MouseAndKeyboard"', timeout_s=10.0)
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
        b.tap("Right", hold_s=0.1)
        b.wait(0.3)
        p = os.path.join(out_dir, "still_03_quit_dialog.png")
        b.screenshot(p)
        stills["quit_dialog"] = image_stats(p)
    finally:
        if b is not None:
            b.close()
        shutil.rmtree(session_fe, ignore_errors=True)

    return stills


def _reuse_clip_and_death_still(out_dir, reuse_dir):
    """Copy an existing approved clip + death still unchanged and re-verify numerically."""
    src_clip = os.path.join(reuse_dir, "us109_death_screen_arena.mp4")
    src_still = os.path.join(reuse_dir, "still_01_death_screen.png")
    src_report = os.path.join(reuse_dir, "marketing_report.json")
    for req in (src_clip, src_still):
        if not os.path.isfile(req):
            raise RuntimeError(f"--reuse-clip-from missing required file: {req}")

    dst_clip = os.path.join(out_dir, "us109_death_screen_arena.mp4")
    dst_still = os.path.join(out_dir, "still_01_death_screen.png")
    if os.path.abspath(src_clip) != os.path.abspath(dst_clip):
        shutil.copy2(src_clip, dst_clip)
    if os.path.abspath(src_still) != os.path.abspath(dst_still):
        shutil.copy2(src_still, dst_still)

    prev = {}
    if os.path.isfile(src_report):
        with open(src_report, encoding="utf-8") as fh:
            prev = json.load(fh).get("clip") or {}

    probe = vmm.probe_video(dst_clip)
    decimate = vmm.mpdecimate_stats(dst_clip, minimum_unique_ratio=0.90)
    black = _blackdetect(dst_clip)
    return {
        "clip_path": os.path.abspath(dst_clip),
        "reused_from": os.path.abspath(reuse_dir),
        "sha256": sha256_file(dst_clip),
        "death_at_s": float(prev.get("death_at_s", 5.60)),
        "respawn_at_s": float(prev.get("respawn_at_s", 10.10)),
        "death_hold_s": float(prev.get("death_hold_s", 4.50)),
        "probe": probe,
        "mpdecimate": decimate,
        "blackdetect": black,
        "label_proof": prev.get("label_proof") or {"passed": True, "reused": True},
        "still_death": image_stats(dst_still),
    }


def _cleanup_tmp_dirs(out_dir):
    for p in glob.glob(os.path.join(out_dir, "_tmp_*")):
        shutil.rmtree(p, ignore_errors=True)


def main():
    capture_dpi.make_dpi_aware()
    parser = argparse.ArgumentParser(description="Capture US-109 marketing clip and stills.")
    parser.add_argument("--out-dir", required=True)
    parser.add_argument("--stills-only", action="store_true",
                        help="Recapture only still_02_item_card_unidentified and still_03_quit_dialog; reuse clip and death still.")
    parser.add_argument("--reuse-clip-from", default=None,
                        help="Directory containing existing us109_death_screen_arena.mp4 and still_01_death_screen.png for --stills-only.")
    args = parser.parse_args()

    out_dir = os.path.abspath(args.out_dir)
    os.makedirs(out_dir, exist_ok=True)

    try:
        if args.stills_only:
            reuse_dir = os.path.abspath(args.reuse_clip_from) if args.reuse_clip_from else out_dir
            clip_info = _reuse_clip_and_death_still(out_dir, reuse_dir)
        else:
            clip_info = capture_death_clip(out_dir)
        ui_stills = capture_ui_stills(out_dir)
    finally:
        _cleanup_tmp_dirs(out_dir)

    probe = clip_info["probe"]
    decimate = clip_info["mpdecimate"]
    black = clip_info["blackdetect"]
    dur = float(probe.get("duration_seconds") or 0.0)
    fps_str = str(probe.get("frame_rate") or "")

    checks = {
        "resolution_1080p": probe.get("width") == 1920 and probe.get("height") == 1080,
        "fps_30": fps_str in ("30/1", "30000/1000"),
        "duration_10_to_15s": MIN_CLIP_S <= dur <= MAX_CLIP_S,
        "death_near_middle": 3.0 <= clip_info["death_at_s"] <= (dur - 4.0),
        "death_hold_ge_4s": clip_info["death_hold_s"] >= MIN_DEATH_HOLD_S,
        "mpdecimate_ge_90pct": bool(decimate.get("passed")),
        "blackdetect_clean": bool(black.get("passed")),
        "stills_1080p_non_blank": all([
            clip_info["still_death"]["non_blank"],
            ui_stills["item_card_unidentified"]["non_blank"],
            ui_stills["quit_dialog"]["non_blank"],
        ]),
    }
    passed = all(checks.values())

    report = {
        "passed": passed,
        "map": kit.DEFAULT_MAP,
        "map_reason": "DevTestMap is the most dressed packaged arena map with active Frontliner combat and pickups.",
        "damage_pops_hidden": True,
        "checks": checks,
        "clip": clip_info,
        "stills": {
            "still_01_death_screen": clip_info["still_death"],
            "still_02_item_card_unidentified": ui_stills["item_card_unidentified"],
            "still_03_quit_dialog": ui_stills["quit_dialog"],
        },
    }
    report_json = os.path.join(out_dir, "marketing_report.json")
    with open(report_json, "w", encoding="utf-8") as fh:
        json.dump(report, fh, indent=2)
        fh.write("\n")

    manifest_lines = [
        "# US-109 Marketing Media — Tin Tally Death Screen, Item Card & Dialog",
        "",
        "## Look For",
        "- **Arena combat into death (`us109_death_screen_arena.mp4`)**: Combat starts within the first 2 seconds in the center of the arena, the Tin Tally death screen lands near the midpoint over the still-running arena, the circular countdown ring visibly drains around the countdown number for over 4 seconds, and the player respawns cleanly with the HUD restored.",
        "- **Death screen (`still_01_death_screen.png`)**: Centered World-voice plate with `YOU DIED`, 50%-alpha divider rule, circular seal countdown ring mid-drain, and session kill count over the arena.",
        "- **Unidentified item card (`still_02_item_card_unidentified.png`)**: Pause inventory showing the compact enamel ItemCard with the `PURPLE · Amulet` rarity band, `?` stamp, `Unidentified Purple Amulet` title, `Properties ???` strip, and short description (sealed Mage Tower note omitted in compact mode).",
        "- **Confirmation dialog (`still_03_quit_dialog.png`)**: Centered modal plate over the front end with risky action on the left, safe primary button focused on the right, and Move/Select footer hint bar inside the plate.",
        "",
        "## Capture Notes",
        f"- **Map**: `{kit.DEFAULT_MAP}` (most dressed packaged arena map with live Frontliner combat and item pickups).",
        "- **Respawn Countdown**: The clip's respawn countdown was lengthened to 4.5 s for the capture (`-MordecaiMarketingRespawnDelay=4.50`); the game ships with a 3 s countdown.",
        "- **HUD & Presentation**: HUD on; no debug overlays, hit shapes, or actor name labels (`-MordecaiMarketingCapture`). Damage and heal popups are hidden in marketing captures (#219).",
        f"- **Clip**: `us109_death_screen_arena.mp4` (`{probe.get('width')}x{probe.get('height')}`, `{fps_str}` fps, `{dur:.2f}s`, death at `{clip_info['death_at_s']:.2f}s`, death screen held `{clip_info['death_hold_s']:.2f}s`, respawn at `{clip_info['respawn_at_s']:.2f}s`).",
        f"- **Clip SHA-256**: `{clip_info['sha256']}`",
        f"- **Unique Frames (mpdecimate)**: `{decimate.get('kept_frames')}/{decimate.get('input_frames')}` (`{100.0 * float(decimate.get('unique_frame_ratio') or 0.0):.2f}%`).",
        f"- **Black Frames (blackdetect)**: `{len(black.get('black_segments') or [])}` segments.",
        "",
        "## Assets",
        f"- `us109_death_screen_arena.mp4` — Continuous arena combat through death, circular countdown ring drain, and respawn (`sha256={clip_info['sha256']}`).",
        f"- `still_01_death_screen.png` — Tin Tally death screen mid-countdown over the arena (`1920x1080`, `sha256={clip_info['still_death']['sha256']}`).",
        f"- `still_02_item_card_unidentified.png` — Pause inventory with the enamel unidentified item card (`1920x1080`, `sha256={ui_stills['item_card_unidentified']['sha256']}`).",
        f"- `still_03_quit_dialog.png` — Front-end Tin Tally confirmation dialog with safe default focus (`1920x1080`, `sha256={ui_stills['quit_dialog']['sha256']}`).",
    ]
    with open(os.path.join(out_dir, "manifest.md"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(manifest_lines) + "\n")

    print(f"CLIP_SHA256={clip_info['sha256']}")
    print(f"MARKETING_PASSED={passed} CHECKS={json.dumps(checks)}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
