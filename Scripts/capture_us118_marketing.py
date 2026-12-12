#!/usr/bin/env python3
"""Capture US-118 Tin Tally Front-End marketing media (1 continuous 1080p30 clip + 6 stills + manifest).

Uses the DPI-aware -MordecaiMarketingCapture path and fixed-timestep 30 fps Unreal
frame capture (-BENCHMARK -FPS=30 -MarketingFrameCapture) from the live packaged front end
(L_LyraFrontEnd -> B_LyraFrontEnd_Experience -> UMordecaiTitleScreenWidget):
  - us118_frontend_flow.mp4: one continuous 1080p30 take (5-20s, mpdecimate unique_ratio >= 0.90,
    zero black segments) showing Title -> Expedition Select dolly-in & card navigation ->
    Start -> Loading -> live HUD-up DevTestMap arena movement (never ending on YOU DIED).
  - still_01_title_diorama.png: TitleScreen (Diorama) over the live toy-island diorama backdrop.
  - still_02_expedition_select_diorama.png: ExpeditionSelect (Diorama) with Mordecai Arena + dev cards.
  - still_03_quit_dialog_diorama.png: Quit confirmation dialog over the live diorama.
  - still_04_loading_diorama.png: Mordecai LoadingScreen (PROJECT MORDECAI, Loading..., Tip).
  - still_05_arena_hud_diorama.png: DevTestMap arena with live player and Combat HUD up (alive).
  - still_06_title_high_contrast.png: TitleScreen in High Contrast theme on the real front-end map.

Verifies every asset numerically (1920x1080, non-blank stddev, debug-color free, label_proof,
ffprobe, mpdecimate >= 0.90, blackdetect, player alive, sha256) and writes manifest.json + manifest.md
with Look for and NOT ON CAMERA captions.
"""

import argparse
import glob
import hashlib
import json
import math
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
MIN_UNIQUE_RATIO = 0.90
MIN_CLIP_DURATION_S = 5.0
MAX_CLIP_DURATION_S = 20.0

DEBUG_TEXT_MARKERS = (
    "ability activated",
    "ability log",
    "debug:",
    "input action:",
    "lyra",
    "show replay",
    "ue5-cl",
    "add player",
    "passloadingscreenwindowbacktogame",
)

STILL_CAPTIONS = {
    "still_01_title_diorama": {
        "look_for": (
            "Tin Tally TitleScreen (Diorama) on the left over the live toy-island diorama on the right "
            "(x>=980, -50 deg pitch, brass counting machine relic with moss and ticket, warm post-process vignette); "
            "Play focused, Options/Credits dimmed, single bound action bar (Move, Select)."
        ),
        "not_on_camera": (
            "No Lyra lobby or sci-fi character, no UE roundel or hostname/CL stamp, no point-light pool, "
            "no yellow screen messages, no debug capsules or labels."
        ),
    },
    "still_02_expedition_select_diorama": {
        "look_for": (
            "ExpeditionSelect header ('Choose an Expedition'), primary 'Mordecai Arena' card focused, "
            "locked Continue/New Game slot, exact P4 dev column ('MovementTestMap' / 'An enemy-free floor with steps.', "
            "'CombatTestMap' / 'A passive TestDummy and a fixed-cadence TestAttacker.'), single non-duplicated "
            "bound action bar (Move, Start, Back), and dollying diorama backdrop at x>=980."
        ),
        "not_on_camera": (
            "No duplicated action bar entries, no Lyra ShooterCore/TopDownArena playlists, "
            "no yellow engine text, no debug capsules or labels."
        ),
    },
    "still_03_quit_dialog_diorama": {
        "look_for": (
            "Tin Tally modal Quit confirmation dialog ('Quit to desktop?' / 'The Tally will keep count.') "
            "with plain 'Yes' on the left, primary 'No' focused on the right, and live diorama visible behind the veil."
        ),
        "not_on_camera": (
            "No Lyra default dialog copy ('Exit Game'), no clipped hint bar, no yellow screen messages, "
            "no debug overlays."
        ),
    },
    "still_04_loading_diorama": {
        "look_for": (
            "Tin Tally LoadingScreen ('PROJECT MORDECAI', 'Loading...' with animated throbber, "
            "'Tip' strip showing one of the exact 4 LoadingScreen card tips) during front-end to arena transition."
        ),
        "not_on_camera": (
            "No stock Lyra loading screen, no invented/wrong-binding tips, no yellow engine text, no debug overlays."
        ),
    },
    "still_05_arena_hud_diorama": {
        "look_for": (
            "Live DevTestMap diorama arena reached from ExpeditionSelect ('Mordecai Arena') with the player alive "
            "and Tin Tally Combat HUD bars/slots visibly rendered on screen."
        ),
        "not_on_camera": (
            "No YOU DIED overlay, no Lyra shooter HUD, no melee debug hit shapes or capsules, "
            "no yellow screen messages or floating debug labels."
        ),
    },
    "still_06_title_high_contrast": {
        "look_for": (
            "Tin Tally TitleScreen in High Contrast theme over the real L_LyraFrontEnd toy-island diorama, "
            "confirming high-contrast chrome/focus legibility against the real level."
        ),
        "not_on_camera": (
            "No gallery placeholder background, no Lyra lobby chrome, no yellow screen messages, no debug overlays."
        ),
    },
}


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
        top_band = rgb.crop((0, 0, w, min(160, h)))
        top_dbg = vmm.debug_color_stats(top_band)
        dbg["top_band_yellow_pixels"] = top_dbg["screen_debug_yellow_pixels"]
        return {
            "file": os.path.basename(path),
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


def _marketing_extra_args(movie_dir=None, capture_dir=None, theme="Diorama"):
    exec_cmds = ab.pb.quote_value(
        "r.EnableDrawDebugHelpers 0,"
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
    if capture_dir is not None:
        args.extend([
            "-PlaytestCapture",
            "-PlaytestShots=0",
            f"-PlaytestShotDir={ab.pb.quote_value(capture_dir)}",
        ])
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
        time.sleep(0.03)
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


def _choose_safe_move_keys(state):
    """Pick WASD direction moving away from the nearest enemy so the player stays alive."""
    player = state.get("player") or {}
    ploc = player.get("location") or [0.0, 0.0, 0.0]
    actors_sec = state.get("actors")
    enemies = (actors_sec.get("enemies") if isinstance(actors_sec, dict) else None) or state.get("enemies") or []
    if not enemies:
        return ("W", "D")
    px, py = float(ploc[0]), float(ploc[1])
    nearest = min(
        enemies,
        key=lambda e: math.hypot(
            float((e.get("location") or [0, 0])[0]) - px,
            float((e.get("location") or [0, 0])[1]) - py,
        ),
    )
    eloc = nearest.get("location") or [0.0, 0.0]
    dx = px - float(eloc[0])
    dy = py - float(eloc[1])
    # Diorama camera looks +X (W=+X, S=-X, D=+Y, A=-Y)
    k_x = "W" if dx >= 0 else "S"
    k_y = "D" if dy >= 0 else "A"
    return (k_x, k_y)


def capture_frontend_clip(out_dir):
    """Capture one continuous 1080p30 clip + Loading still + Arena-with-HUD still.

    Starts input immediately on Title (no 2.5s static hold), navigates ExpeditionSelect with
    smooth diorama dolly-in, starts Mordecai Arena through LoadingScreen, and walks safely
    in DevTestMap with the Combat HUD up (never dying / never ending on YOU DIED).
    """
    movie_dir = os.path.join(out_dir, "_tmp_frames")
    session_dir = os.path.join(out_dir, "_tmp_clip_session")
    cap_dir = os.path.join(out_dir, "_tmp_playtest_cap")
    for d in (movie_dir, session_dir, cap_dir):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d, exist_ok=True)

    bridge = None
    proof_title = None
    proof_arena = None
    arena_alive = False
    arena_hud_present = False
    loading_still_src = None
    arena_still_path = os.path.join(out_dir, "still_05_arena_hud_diorama.png")
    loading_still_path = os.path.join(out_dir, "still_04_loading_diorama.png")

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
        proof_title = label_proof(st0)
        if not proof_title["passed"]:
            raise RuntimeError(f"marketing presentation check failed on TitleScreen: {proof_title}")

        # Start immediately once frame capture begins (no 2.5s static hold on Title!)
        _wait_frames(movie_dir, 1, timeout_s=30.0)
        title_start_frame = _count_frames(movie_dir)
        _wait_frames(movie_dir, 2)

        # Quick Title focus change -> open ExpeditionSelect (triggers smooth camera dolly-in)
        bridge.tap("Down", hold_s=0.04)
        _wait_frames(movie_dir, 2)
        bridge.tap("Up", hold_s=0.04)
        _wait_frames(movie_dir, 2)
        bridge.tap("Enter", hold_s=0.04)
        bridge.wait_for(lambda s: _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
        # Capture the smooth dolly-in while navigating cards with minimal static pauses
        _wait_frames(movie_dir, 6)
        bridge.tap("Right", hold_s=0.04)
        _wait_frames(movie_dir, 4)
        bridge.tap("Down", hold_s=0.04)
        _wait_frames(movie_dir, 4)
        bridge.tap("Left", hold_s=0.04)
        _wait_frames(movie_dir, 4)

        # Start Mordecai Arena -> LoadingScreen -> DevTestMap live gameplay
        pre_travel_frame = _count_frames(movie_dir)
        bridge.request("key", action="tap", key="Enter", hold_s=0.04, timeout=60.0)
        bridge.wait_until(f'game.experience=="{kit.DEFAULT_EXPERIENCE}"', timeout_s=60.0)
        bridge.wait_until("player.valid==true", timeout_s=30.0)
        post_travel_frame = _count_frames(movie_dir)

        # Move continuously & safely away from enemies for ~6s of game time (180 frames at 30 fps)
        # using frame-counted press/release so -BENCHMARK -FPS=30 captures continuous smooth motion
        st_arena0 = bridge.state(["game", "player", "actors", "widgets"])
        k1, k2 = _choose_safe_move_keys(st_arena0)
        opp = {"W": "S", "S": "W", "A": "D", "D": "A"}
        legs = [(k1, 48), (k2, 48), (opp[k1], 48), (opp[k2], 42)]
        for move_key, leg_frames in legs:
            bridge.press(move_key)
            try:
                _wait_frames(movie_dir, leg_frames, timeout_s=120.0)
            finally:
                bridge.release(move_key)

        st_end = bridge.state(["game", "player", "widgets"])
        proof_arena = label_proof(st_end)
        player_end = st_end.get("player") or {}
        player_attrs = player_end.get("attributes") or {}
        player_health = float(player_attrs.get("health", player_end.get("health", 0.0)) or 0.0)
        player_is_dead = bool(player_end.get("is_dead"))
        arena_alive = bool(player_end.get("valid")) and not player_is_dead and player_health > 0.0
        arena_hud_present = _has_widget(st_end, "combathud")

        # Capture crisp Arena-with-HUD still while alive with HUD up
        bridge.screenshot(arena_still_path)
        _wait_frames(movie_dir, 2)

        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    # Fallback Loading still from mid-travel frame if not captured separately via -PlaytestCapture
    mid = max(1, (pre_travel_frame + post_travel_frame) // 2)
    cand = os.path.join(movie_dir, f"frame_{mid:06d}.png")
    if os.path.isfile(cand):
        shutil.copy2(cand, loading_still_path)
        loading_still_src = f"frame_{mid:06d}.png"

    frames = sorted(glob.glob(os.path.join(movie_dir, "frame_*.png")))
    total = len(frames)
    if total < FPS * 5:
        raise RuntimeError(f"too few frames captured for clip: {total}")

    start_idx = max(1, title_start_frame)
    end_idx = min(total, start_idx + int(FPS * 14.0))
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
    decimate = vmm.mpdecimate_stats(clip_path, minimum_unique_ratio=MIN_UNIQUE_RATIO)
    black = _blackdetect(clip_path)
    clip_sha = sha256_file(clip_path)

    for d in (movie_dir, slice_dir, session_dir, cap_dir):
        shutil.rmtree(d, ignore_errors=True)

    return {
        "file": os.path.basename(clip_path),
        "sha256": clip_sha,
        "total_captured_frames": total,
        "slice_frames": end_idx - start_idx + 1,
        "probe": probe,
        "mpdecimate": decimate,
        "blackdetect": black,
        "label_proof_title": proof_title,
        "label_proof_arena": proof_arena,
        "arena_alive": arena_alive,
        "arena_player_health": player_health,
        "arena_player_is_dead": player_is_dead,
        "arena_hud_present": arena_hud_present,
        "loading_still_source": loading_still_src,
    }


def capture_loading_still_1080p(out_dir):
    """Capture the real Tin Tally LoadingScreen natively at 1920x1080 via -PlaytestCapture.

    Launching directly with -ResX=1920 -ResY=1080 (without playtest_boot's default 1280x720
    prefix) ensures engine_loading.png is captured at native 1920x1080 during boot.
    """
    cap_dir = os.path.join(out_dir, "_tmp_loading_cap")
    shutil.rmtree(cap_dir, ignore_errors=True)
    os.makedirs(cap_dir, exist_ok=True)
    exe = ab.pb.resolve_exe(ab.pb.DEFAULT_EXE)
    log_path = os.path.join(cap_dir, "loading_game.log")
    cmd = [
        exe,
        "-windowed",
        f"-ResX={OUTPUT_SIZE[0]}",
        f"-ResY={OUTPUT_SIZE[1]}",
        "-log",
        f"-abslog={log_path}",
        "-nosplash",
        "-nosound",
        "-MordecaiMarketingCapture",
        "-NOSCREENMESSAGES",
        "-MordecaiUITheme=Diorama",
        "-PlaytestCapture",
        "-PlaytestShots=0",
        f"-PlaytestShotDir={cap_dir}",
    ]
    native_loading = os.path.join(cap_dir, "engine_loading.png")
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        deadline = time.monotonic() + 45.0
        while time.monotonic() < deadline:
            if os.path.isfile(native_loading) and os.path.getsize(native_loading) > 1024:
                time.sleep(0.3)
                break
            if proc.poll() is not None:
                break
            time.sleep(0.1)
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
    dst = os.path.join(out_dir, "still_04_loading_diorama.png")
    if not os.path.isfile(native_loading):
        shutil.rmtree(cap_dir, ignore_errors=True)
        raise RuntimeError("engine_loading.png was not captured during 1080p boot")
    shutil.copy2(native_loading, dst)
    shutil.rmtree(cap_dir, ignore_errors=True)
    return dst


def capture_frontend_stills(out_dir):
    """Capture Title, ExpeditionSelect, Quit dialog, Loading, and High Contrast Title stills (1080p)."""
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
        b.wait(0.4)
        p1 = os.path.join(out_dir, "still_01_title_diorama.png")
        b.screenshot(p1)
        stills["still_01_title_diorama"] = image_stats(p1)

        # Open Expedition Select and wait for dolly-in to settle
        b.tap("Enter", hold_s=0.1)
        b.wait_for(lambda s: _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
        b.wait(0.8)
        p2 = os.path.join(out_dir, "still_02_expedition_select_diorama.png")
        b.screenshot(p2)
        stills["still_02_expedition_select_diorama"] = image_stats(p2)

        # Back to Title -> Escape -> Quit dialog
        b.tap("Escape", hold_s=0.1)
        b.wait_for(lambda s: not _has_widget(s, "mordecaiexpeditionselectscreen"), timeout_s=10.0, sections=["widgets"])
        b.wait(0.3)
        b.tap("Escape", hold_s=0.1)
        b.wait_for(lambda s: _has_widget(s, "mordecaiconfirmationdialog"), timeout_s=10.0, sections=["widgets"])
        b.wait(0.3)
        p3 = os.path.join(out_dir, "still_03_quit_dialog_diorama.png")
        b.screenshot(p3)
        stills["still_03_quit_dialog_diorama"] = image_stats(p3)
        b.quit()
        b = None
    finally:
        if b is not None:
            b.close()
        shutil.rmtree(session_diorama, ignore_errors=True)

    # Native 1920x1080 LoadingScreen still
    capture_loading_still_1080p(out_dir)

    # High Contrast Title still on the real front-end level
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
        b.wait(0.4)
        p6 = os.path.join(out_dir, "still_06_title_high_contrast.png")
        b.screenshot(p6)
        stills["still_06_title_high_contrast"] = image_stats(p6)
        b.quit()
        b = None
    finally:
        if b is not None:
            b.close()
        shutil.rmtree(session_hc, ignore_errors=True)

    # Stats for the Loading and Arena-with-HUD stills captured during the clip run
    for key, fname in (
        ("still_04_loading_diorama", "still_04_loading_diorama.png"),
        ("still_05_arena_hud_diorama", "still_05_arena_hud_diorama.png"),
    ):
        fpath = os.path.join(out_dir, fname)
        if os.path.isfile(fpath):
            stills[key] = image_stats(fpath)
        else:
            stills[key] = {"file": fname, "non_blank": False, "error": "file missing"}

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

    if not (clip_info["label_proof_title"] or {}).get("passed"):
        all_passed = False
        failures.append(f"clip title label_proof failed: {clip_info['label_proof_title']}")
    if not (clip_info["label_proof_arena"] or {}).get("passed"):
        all_passed = False
        failures.append(f"clip arena label_proof failed: {clip_info['label_proof_arena']}")
    if not clip_info["arena_alive"]:
        all_passed = False
        failures.append("clip ended with player dead or invalid (YOU DIED forbidden)")
    if not clip_info["arena_hud_present"]:
        all_passed = False
        failures.append("clip arena end missing Combat HUD widget")
    if not clip_info["blackdetect"]["passed"]:
        all_passed = False
        failures.append(f"clip blackdetect failed: {clip_info['blackdetect']}")
    if not clip_info["mpdecimate"].get("passed"):
        all_passed = False
        failures.append(f"clip mpdecimate failed (< {MIN_UNIQUE_RATIO}): {clip_info['mpdecimate']}")

    dur = float(clip_info["probe"].get("duration_seconds") or 0.0)
    if clip_info["probe"].get("width") != 1920 or clip_info["probe"].get("height") != 1080:
        all_passed = False
        failures.append(f"clip dimensions != 1920x1080: {clip_info['probe']}")
    if not (MIN_CLIP_DURATION_S <= dur <= MAX_CLIP_DURATION_S):
        all_passed = False
        failures.append(f"clip duration {dur:.2f}s outside [{MIN_CLIP_DURATION_S}, {MAX_CLIP_DURATION_S}]s")

    for name in sorted(STILL_CAPTIONS.keys()):
        st = stills_info.get(name) or {}
        if not st.get("non_blank"):
            all_passed = False
            failures.append(f"still {name} failed non_blank/1080p: {st}")
        if name == "still_06_title_high_contrast":
            dbg = st.get("debug_colors") or {}
            if dbg.get("world_debug_green_pixels", 999) > 100 or dbg.get("top_band_yellow_pixels", 999) > 100:
                all_passed = False
                failures.append(f"still {name} debug_colors failed: {dbg}")
        elif not (st.get("debug_colors") or {}).get("passed", False):
            all_passed = False
            failures.append(f"still {name} debug_colors failed: {st.get('debug_colors')}")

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
        "",
        "## Clips",
        "",
        f"### `us118_frontend_flow.mp4`",
        f"- **Specs:** {clip_info['probe'].get('width')}x{clip_info['probe'].get('height')}, "
        f"{clip_info['probe'].get('frame_rate')} fps, {clip_info['probe'].get('duration_seconds')}s, "
        f"mpdecimate unique_frame_ratio={clip_info['mpdecimate'].get('unique_frame_ratio')} "
        f"(min {MIN_UNIQUE_RATIO}, {'PASS' if clip_info['mpdecimate'].get('passed') else 'FAIL'}), "
        f"blackdetect={'PASS' if clip_info['blackdetect']['passed'] else 'FAIL'}, "
        f"arena_alive={clip_info['arena_alive']} (hp={clip_info.get('arena_player_health')}), "
        f"arena_hud={clip_info['arena_hud_present']}, "
        f"sha256 `{clip_info['sha256'][:16]}...`",
        "- **Look for:** Immediate TitleScreen over the right-hand toy-island diorama (pitch -50, brass counting machine relic), "
        "smooth forward dolly-in to ExpeditionSelect with Mordecai Arena and P4 dev cards, Tin Tally LoadingScreen transition, "
        "and live HUD-up arena movement in DevTestMap ending with the player alive.",
        "- **NOT ON CAMERA:** No 2.5s static Title stall, no Lyra lobby/character/shooter HUD, no duplicated action bar, "
        "no YOU DIED overlay, no debug capsules/labels, no yellow engine screen messages.",
        "",
        "## Stills",
        "",
    ]
    for name in sorted(STILL_CAPTIONS.keys()):
        st = stills_info.get(name) or {}
        cap = STILL_CAPTIONS[name]
        md_lines.extend([
            f"### `{name}.png`",
            f"- **Specs:** {st.get('width')}x{st.get('height')}, max_stddev={st.get('max_stddev')}, "
            f"non_blank={st.get('non_blank')}, sha256 `{str(st.get('sha256', ''))[:16]}...`",
            f"- **Look for:** {cap['look_for']}",
            f"- **NOT ON CAMERA:** {cap['not_on_camera']}",
            "",
        ])
    if failures:
        md_lines.extend(["## Failures"] + [f"- {f}" for f in failures])
    with open(os.path.join(args.out_dir, "manifest.md"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(md_lines) + "\n")

    print(f"[US118Marketing] Wrote {manifest_json} (passed={all_passed})")
    if not all_passed:
        for f in failures:
            print(f"[US118Marketing] FAIL: {f}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
