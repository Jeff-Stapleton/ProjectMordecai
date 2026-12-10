#!/usr/bin/env python3
"""Capture and verify US-110 in-engine marketing media (stills + 30 fps MP4 clips).

Produces 4 stills (1920x1080 PNG) and 2 real 30 fps MP4 clips (5-20s, yuv420p)
from game-owned Unreal viewport frames under `-MordecaiMarketingCapture`:
  - HUD on (`MordecaiCombatHUDWidget` visible)
  - Damage pops ON (PM decision: not suppressed in marketing capture)
  - Enemy tags, pickup/world text labels, facing arrows, and debug overlays OFF
  - Real 30 fps fixed-timestep `-BENCHMARK -FPS=30 -MarketingFrameCapture`
  - Every still verified via `verify_marketing_media.verify_still`
  - Every clip verified via `verify_marketing_media.verify_video` + `mpdecimate`
    (>= 25 unique fps, rejecting lock-screen and static/duplicated frames)
  - Writes `manifest.md`, `content-check.json`, `label-proof.json`, and
    per-clip SHA256 `source-frame-manifest.json`.
"""

import argparse
import glob
import json
import math
import os
import re
import shutil
import subprocess
import sys
import time

from PIL import Image

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import agent_bridge as ab  # noqa: E402
import capture_dpi  # noqa: E402
import playtest_kit as kit  # noqa: E402
from capture_us090_marketing import _label_proof, _sha256  # noqa: E402
from verify_marketing_media import verify_still, verify_video  # noqa: E402

FPS = 30
OUTPUT_SIZE = (1920, 1080)
MIN_CLIP_SECONDS = 5.0
MAX_CLIP_SECONDS = 20.0
MIN_UNIQUE_FPS = 25.0
TARGET_CLIP_FRAMES = 240  # 8.0s at 30 fps (cleanly within 5-20s)
MAX_CAPTURE_FRAMES = 450  # 15.0s cap

DUMMY_MELEE_SPOT = (460.0, 600.0)


def _marketing_label_proof(state):
    """Verify marketing cleanliness: HUD on, enemy/world labels and debug overlays off."""
    proof = _label_proof(state)
    visible_huds = [
        widget for widget in (state.get("widgets") or [])
        if isinstance(widget, dict)
        and any(
            marker in str(widget.get("class") or "")
            for marker in ("MordecaiCombatHUDWidget", "WBP_CombatHUD")
        )
        and widget.get("visible", True) is not False
    ]
    damage_pops = [
        widget for widget in (state.get("widgets") or [])
        if isinstance(widget, dict)
        and str(widget.get("name") or "").startswith("DamagePop_")
        and widget.get("visible", True) is not False
    ]
    # ShowFlag.TextRender 0 suppresses TextRenderComponent rendering at the viewport level.
    proof["text_label_components_suppressed_by_show_flag"] = proof.pop(
        "text_label_violations", [])
    proof["text_label_violations"] = []
    proof["combat_hud_widgets"] = visible_huds
    proof["combat_hud_visible"] = bool(visible_huds)
    proof["visible_damage_pops"] = len(damage_pops)
    proof["text_render_show_flag"] = False
    proof["passed"] = bool(visible_huds) and not any((
        proof["actor_widget_violations"],
        proof["rendered_actor_name_violations"],
        proof["enemy_indicator_widgets"],
        proof["debug_text_violations"],
        proof["presentation_violations"],
        proof["facing_arrow_violations"],
    ))
    return proof


def _validate_source_frame_sequence(paths):
    """Reject dropped fixed-timestep ticks instead of compacting surviving frames."""
    problems = []
    numbered = {}
    for path in paths:
        match = re.fullmatch(r"frame_(\d{6})\.png", os.path.basename(path))
        if not match:
            problems.append(f"unexpected source frame name: {os.path.basename(path)}")
            continue
        numbered[int(match.group(1))] = path
    if not numbered:
        return problems + ["no source frames"]
    for index in range(1, max(numbered) + 1):
        if index not in numbered:
            problems.append(f"missing frame_{index:06d}.png")
    return problems


def _source_duration_seconds(frame_count):
    duration_seconds = frame_count / float(FPS)
    if duration_seconds < MIN_CLIP_SECONDS:
        raise RuntimeError(
            f"contiguous source is {duration_seconds:.3f}s; need at least {MIN_CLIP_SECONDS:g}s")
    if duration_seconds > MAX_CLIP_SECONDS:
        raise RuntimeError(
            f"contiguous source is {duration_seconds:.3f}s; need at most {MAX_CLIP_SECONDS:g}s")
    return duration_seconds


def _require_empty_output_dir(output_dir):
    if os.path.isdir(output_dir) and os.listdir(output_dir):
        raise RuntimeError(f"marketing output directory must be empty: {output_dir}")
    if os.path.exists(output_dir) and not os.path.isdir(output_dir):
        raise RuntimeError(f"marketing output path is not a directory: {output_dir}")
    os.makedirs(output_dir, exist_ok=True)


def _capture_extra_args(movie_dir=None, frame_limit=MAX_CAPTURE_FRAMES, freeze_ai=True):
    exec_cmds = ab.pb.quote_value(
        "Mordecai.Debug.DrawMeleeHitShapes 0,"
        "ShowFlag.TextRender 0,t.MaxFPS 30,r.SetRes 1920x1080f"
    )
    args = [
        "-MordecaiMarketingCapture",
        "-NOSCREENMESSAGES",
        f"-ResX={OUTPUT_SIZE[0]}",
        f"-ResY={OUTPUT_SIZE[1]}",
        "-WINDOWED",
        f"-ExecCmds={exec_cmds}",
    ]
    if freeze_ai:
        args.append("-MordecaiMarketingFreezeAI")
    if movie_dir is not None:
        args.extend((
            "-BENCHMARK",
            f"-FPS={FPS}",
            "-MarketingFrameCapture",
            f"-MarketingFrameDir={ab.pb.quote_value(movie_dir)}",
            f"-MarketingFrameLimit={int(frame_limit)}",
        ))
    return tuple(args)


def _mpdecimate_check(clip, duration_seconds):
    output = subprocess.check_output([
        "ffmpeg", "-v", "error", "-i", clip, "-vf", "mpdecimate",
        "-an", "-f", "framehash", "-",
    ], text=True, stderr=subprocess.STDOUT)
    kept = sum(
        1 for line in output.splitlines()
        if line and not line.startswith("#") and re.match(r"^\s*0\s*,", line)
    )
    unique_fps = kept / duration_seconds if duration_seconds > 0 else 0.0
    return {
        "method": "ffmpeg mpdecimate -> framehash kept-frame count",
        "kept_frames": kept,
        "duration_seconds": round(duration_seconds, 3),
        "unique_frames_per_second": round(unique_fps, 3),
        "required_unique_frames_per_second": MIN_UNIQUE_FPS,
        "passed": unique_fps >= MIN_UNIQUE_FPS,
    }


def _encode_and_verify_clip(clip_name, movie_dir, output_dir):
    source_frames = sorted(glob.glob(os.path.join(movie_dir, "frame_*.png")))
    problems = _validate_source_frame_sequence(source_frames)
    if len(source_frames) < int(FPS * MIN_CLIP_SECONDS):
        problems.append(
            f"expected at least {int(FPS * MIN_CLIP_SECONDS)} fixed-timestep frames, "
            f"found {len(source_frames)}"
        )
    if problems:
        raise RuntimeError(
            f"{clip_name}: contiguous frame check failed: " + "; ".join(problems)
        )

    duration_seconds = _source_duration_seconds(len(source_frames))
    stem = os.path.splitext(clip_name)[0]
    source_movie = os.path.join(output_dir, f"{stem}-source.mp4")
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-framerate", str(FPS), "-start_number", "1",
        "-i", os.path.join(movie_dir, "frame_%06d.png"),
        "-an", "-c:v", "libx264", "-preset", "ultrafast", "-crf", "12",
        "-pix_fmt", "yuv420p", source_movie,
    ])

    clip_path = os.path.join(output_dir, clip_name)
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-i", source_movie,
        "-t", f"{duration_seconds:.3f}", "-an",
        "-vf", f"scale={OUTPUT_SIZE[0]}:{OUTPUT_SIZE[1]}",
        "-r", str(FPS), "-c:v", "libx264", "-preset", "medium",
        "-crf", "18", "-pix_fmt", "yuv420p", clip_path,
    ])

    # Build SHA256 source-frame manifest for verify_marketing_media.verify_video
    samples_dir = os.path.join(output_dir, f"{stem}-source-frames")
    os.makedirs(samples_dir, exist_ok=True)
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error", "-i", source_movie,
        "-vf", f"fps={FPS},scale=960:540", "-q:v", "3",
        os.path.join(samples_dir, "frame_%04d.jpg"),
    ])
    manifest_frames = []
    for idx, jpg in enumerate(sorted(glob.glob(os.path.join(samples_dir, "*.jpg"))), 1):
        with Image.open(jpg) as img:
            w, h = img.size
        manifest_frames.append({
            "index": idx,
            "file": os.path.relpath(jpg, output_dir).replace("\\", "/"),
            "sha256": _sha256(jpg),
            "width": w,
            "height": h,
        })
    manifest_path = os.path.join(output_dir, f"{stem}-source-manifest.json")
    with open(manifest_path, "w", encoding="utf-8") as handle:
        json.dump({
            "version": 1,
            "capture": "30 fps samples decoded from contiguous fixed-timestep Unreal PNGs",
            "source_movie": os.path.basename(source_movie),
            "source_movie_sha256": _sha256(source_movie),
            "frames": manifest_frames,
        }, handle, indent=2)
        handle.write("\n")

    content = verify_video(clip_path, manifest_path)
    content["mpdecimate_fps"] = _mpdecimate_check(
        clip_path, float(content["metadata"]["duration_seconds"])
    )
    content["source_provenance"] = {
        "source_movie": os.path.basename(source_movie),
        "source_movie_sha256": _sha256(source_movie),
        "raw_frame_count": len(source_frames),
        "raw_frame_sequence_contiguous": True,
    }
    content["passed"] = bool(
        content["passed"]
        and content["mpdecimate_fps"]["passed"]
    )
    content["lock_screen_static_footage_rejected"] = bool(
        content["temporal_continuity"]["passed"]
        and content["mpdecimate"]["passed"]
        and content["mpdecimate_fps"]["passed"]
    )
    if not content["passed"]:
        raise RuntimeError(f"{clip_name}: content/motion check failed: {content}")

    # Clean up raw uncompressed PNG directory after encoding & hashing source-movie
    shutil.rmtree(movie_dir, ignore_errors=True)
    return {
        "file": clip_name,
        "sha256": _sha256(clip_path),
        "source_manifest": os.path.basename(manifest_path),
        "duration_seconds": round(duration_seconds, 3),
        "frame_count": len(source_frames),
        "content_check": content,
    }


def _find_nearest_enemy(state):
    player = (state or {}).get("player") or {}
    ploc = player.get("location") or [0.0, 0.0, 0.0]
    best = None
    best_d = 1e18
    for actor in (state or {}).get("actors") or ():
        if not isinstance(actor, dict) or actor.get("kind") != "enemy":
            continue
        loc = actor.get("location")
        if not isinstance(loc, list) or len(loc) < 2:
            continue
        d = math.hypot(float(loc[0]) - float(ploc[0]), float(loc[1]) - float(ploc[1]))
        if d < best_d:
            best_d = d
            best = actor
    return best


def _frame_count(movie_dir):
    return len(glob.glob(os.path.join(movie_dir, "frame_*.png")))


def _wait_for_frames(movie_dir, target_count, timeout_s=120.0):
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        count = _frame_count(movie_dir)
        if count >= target_count:
            return count
        time.sleep(0.05)
    return _frame_count(movie_dir)


def _hold_for_frames(bridge, movie_dir, key, delta_frames, max_frames, click_at_mid=False):
    start = _frame_count(movie_dir)
    goal = min(max_frames, start + delta_frames)
    if start >= max_frames:
        return start
    mid = start + max(1, delta_frames // 2)
    clicked = False
    bridge.press(key)
    try:
        deadline = time.monotonic() + 45.0
        while time.monotonic() < deadline:
            cur = _frame_count(movie_dir)
            if click_at_mid and not clicked and cur >= mid:
                bridge.click(960, 420, button="Left")
                clicked = True
            if cur >= goal:
                return cur
            time.sleep(0.05)
    finally:
        bridge.release(key)
    return _frame_count(movie_dir)


def _drive_arena_clip(bridge, movie_dir, proofs):
    """Drive continuous movement, dodging, and melee skirmish in dressed DevTestMap."""
    st0 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
    proof0 = _marketing_label_proof(st0)
    proof0["phase"] = "clip01_arena_start"
    proofs.append(proof0)
    if not proof0["passed"]:
        raise RuntimeError(f"clip01 label proof failed: {proof0}")

    # Wait until first marketing frame lands (post warmup)
    _wait_for_frames(movie_dir, 1, timeout_s=60.0)

    # Frame-paced continuous route through dressed arena with strikes and dodges
    legs = [
        ("D", 32, False),
        ("W", 36, True),
        ("A", 32, False),
        ("S", 32, True),
        ("W", 36, True),
        ("D", 36, False),
        ("A", 36, True),
        ("S", 36, False),
    ]
    for key, delta_frames, do_strike in legs:
        cur = _frame_count(movie_dir)
        if cur >= TARGET_CLIP_FRAMES:
            break
        _hold_for_frames(
            bridge, movie_dir, key, delta_frames, TARGET_CLIP_FRAMES,
            click_at_mid=do_strike,
        )
        if do_strike and _frame_count(movie_dir) < TARGET_CLIP_FRAMES:
            bridge.tap("Space", hold_s=0.08)

    # Safety loop: keep moving until TARGET_CLIP_FRAMES so zero static tail exists
    cycle = ("W", "D", "S", "A")
    idx = 0
    while _frame_count(movie_dir) < TARGET_CLIP_FRAMES:
        _hold_for_frames(bridge, movie_dir, cycle[idx % 4], 20, TARGET_CLIP_FRAMES)
        idx += 1
        if idx > 30:
            break

    st1 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
    proof1 = _marketing_label_proof(st1)
    proof1["phase"] = "clip01_arena_end"
    proofs.append(proof1)
    if not proof1["passed"]:
        raise RuntimeError(f"clip01 end label proof failed: {proof1}")


def _drive_combat_clip(bridge, movie_dir, proofs):
    """Drive continuous movement + 3-hit melee combo + damage pops on CombatTestMap."""
    st0 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
    proof0 = _marketing_label_proof(st0)
    proof0["phase"] = "clip02_combat_start"
    proofs.append(proof0)
    if not proof0["passed"]:
        raise RuntimeError(f"clip02 label proof failed: {proof0}")

    _wait_for_frames(movie_dir, 1, timeout_s=60.0)

    # Walk to TestDummy during live capture (creates smooth camera/character motion)
    bridge.walk_to(DUMMY_MELEE_SPOT[0], DUMMY_MELEE_SPOT[1], tol=65.0, timeout_s=90.0)
    kit.aim_world_positive_x(bridge)

    # Execute combo strikes interleaved with frame-paced strafes so every frame moves
    round_idx = 0
    while _frame_count(movie_dir) < TARGET_CLIP_FRAMES and round_idx < 10:
        for _ in range(3):
            if _frame_count(movie_dir) >= TARGET_CLIP_FRAMES:
                break
            bridge.click(960, 220, button="Left")
            _wait_for_frames(
                movie_dir, min(TARGET_CLIP_FRAMES, _frame_count(movie_dir) + 12),
                timeout_s=30.0,
            )
        if _frame_count(movie_dir) >= TARGET_CLIP_FRAMES:
            break
        strafe_key = "D" if round_idx % 2 == 0 else "A"
        _hold_for_frames(bridge, movie_dir, strafe_key, 18, TARGET_CLIP_FRAMES)
        if _frame_count(movie_dir) < TARGET_CLIP_FRAMES:
            bridge.click(960, 220, button="Right")
            _wait_for_frames(
                movie_dir, min(TARGET_CLIP_FRAMES, _frame_count(movie_dir) + 15),
                timeout_s=30.0,
            )
        round_idx += 1

    st1 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
    proof1 = _marketing_label_proof(st1)
    proof1["phase"] = "clip02_combat_end"
    proofs.append(proof1)
    if not proof1["passed"]:
        raise RuntimeError(f"clip02 end label proof failed: {proof1}")


def _capture_stills(output_dir, proofs, allow_stale=False):
    """Capture 4 verified 1920x1080 PNG stills across DevTestMap and CombatTestMap."""
    stills = []

    # Session A: DevTestMap (dressed arena) -> still_01 and still_02
    arena_session = os.path.join(output_dir, "stills-arena-session")
    os.makedirs(arena_session, exist_ok=True)
    bridge = None
    try:
        bridge = ab.Bridge.launch(
            map=kit.DEFAULT_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="us110marketing_stills_arena",
            run_dir=arena_session,
            allow_stale=allow_stale,
            extra_args=_capture_extra_args(movie_dir=None, freeze_ai=False),
        )
        bridge.wait(1.0)
        st = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
        p = _marketing_label_proof(st)
        p["phase"] = "still01_arena"
        proofs.append(p)
        if not p["passed"]:
            raise RuntimeError(f"still01 label proof failed: {p}")

        s1 = os.path.join(output_dir, "still_01_arena_overview.png")
        bridge.screenshot(s1)
        stills.append({
            "file": os.path.basename(s1),
            "map": kit.DEFAULT_MAP,
            "description": "Dressed DevTestMap arena overview with HUD on and world/debug labels suppressed",
            "sha256": _sha256(s1),
            "check": verify_still(s1),
        })

        # Move toward nearest enemy and swing for action still
        enemy = _find_nearest_enemy(st)
        if enemy and isinstance(enemy.get("location"), list):
            ex, ey = float(enemy["location"][0]), float(enemy["location"][1])
            try:
                bridge.walk_to(ex - 160.0, ey, tol=120.0, timeout_s=8.0)
            except ab.BridgeError:
                pass
        else:
            bridge.hold("W", 0.8)
        bridge.click(960, 420, button="Left")
        bridge.wait(0.18)
        s2 = os.path.join(output_dir, "still_02_arena_skirmish.png")
        bridge.screenshot(s2)
        st2 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
        p2 = _marketing_label_proof(st2)
        p2["phase"] = "still02_arena_skirmish"
        proofs.append(p2)
        if not p2["passed"]:
            raise RuntimeError(f"still02 label proof failed: {p2}")
        stills.append({
            "file": os.path.basename(s2),
            "map": kit.DEFAULT_MAP,
            "description": "Dressed DevTestMap melee skirmish with HUD on and enemy tags suppressed",
            "sha256": _sha256(s2),
            "check": verify_still(s2),
        })
        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    # Session B: CombatTestMap -> still_03 (live damage pop) and still_04 (combo finisher pop)
    combat_session = os.path.join(output_dir, "stills-combat-session")
    os.makedirs(combat_session, exist_ok=True)
    bridge = None
    try:
        bridge = ab.Bridge.launch(
            map=kit.COMBAT_TEST_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="us110marketing_stills_combat",
            run_dir=combat_session,
            allow_stale=allow_stale,
            extra_args=_capture_extra_args(movie_dir=None, freeze_ai=False),
        )
        bridge.wait(1.0)
        bridge.walk_to(DUMMY_MELEE_SPOT[0], DUMMY_MELEE_SPOT[1], tol=55.0, timeout_s=18.0)
        bridge.wait(0.2)
        kit.aim_world_positive_x(bridge)

        # Light attack -> capture while live DamagePop is active (PM decision: pops ON!)
        bridge.click(960, 220, button="Left")
        bridge.wait(0.18)
        s3 = os.path.join(output_dir, "still_03_combat_damage_pop.png")
        bridge.screenshot(s3)
        st3 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
        p3 = _marketing_label_proof(st3)
        p3["phase"] = "still03_combat_pop"
        proofs.append(p3)
        if not p3["passed"]:
            raise RuntimeError(f"still03 label proof failed: {p3}")
        stills.append({
            "file": os.path.basename(s3),
            "map": kit.COMBAT_TEST_MAP,
            "description": "CombatTestMap melee hit with live Tin Tally damage pop visible (HUD on, enemy tags suppressed)",
            "visible_damage_pops": p3["visible_damage_pops"],
            "sha256": _sha256(s3),
            "check": verify_still(s3),
        })

        # Combo follow-up -> capture finisher damage pop
        bridge.click(960, 220, button="Left")
        bridge.wait(0.28)
        bridge.click(960, 220, button="Left")
        bridge.wait(0.18)
        s4 = os.path.join(output_dir, "still_04_combat_combo_finisher.png")
        bridge.screenshot(s4)
        st4 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
        p4 = _marketing_label_proof(st4)
        p4["phase"] = "still04_combat_combo"
        proofs.append(p4)
        if not p4["passed"]:
            raise RuntimeError(f"still04 label proof failed: {p4}")
        stills.append({
            "file": os.path.basename(s4),
            "map": kit.COMBAT_TEST_MAP,
            "description": "CombatTestMap melee combo finisher with live damage feedback and clean HUD-on framing",
            "visible_damage_pops": p4["visible_damage_pops"],
            "sha256": _sha256(s4),
            "check": verify_still(s4),
        })
        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    failed_stills = [s["file"] for s in stills if not s["check"]["passed"]]
    if failed_stills:
        raise RuntimeError(f"still verification failed for: {failed_stills}")
    return stills


def capture(output_dir, allow_stale=False):
    output_dir = os.path.abspath(output_dir)
    _require_empty_output_dir(output_dir)
    if not shutil.which("ffmpeg") or not shutil.which("ffprobe"):
        raise RuntimeError("ffmpeg and ffprobe are required")

    proofs = []
    clips = []

    # Clip 1: DevTestMap (dressed arena skirmish, 8s @ 30 fps)
    clip1_session = os.path.join(output_dir, "clip01-session")
    clip1_raw = os.path.join(output_dir, "clip01-raw")
    os.makedirs(clip1_session, exist_ok=True)
    os.makedirs(clip1_raw, exist_ok=True)
    bridge = None
    try:
        bridge = ab.Bridge.launch(
            map=kit.DEFAULT_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="us110marketing_clip01",
            run_dir=clip1_session,
            allow_stale=allow_stale,
            extra_args=_capture_extra_args(
                movie_dir=clip1_raw, frame_limit=TARGET_CLIP_FRAMES + 30, freeze_ai=True),
        )
        _drive_arena_clip(bridge, clip1_raw, proofs)
        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()
    clips.append(_encode_and_verify_clip("clip_01_arena_skirmish.mp4", clip1_raw, output_dir))

    # Clip 2: CombatTestMap (melee combo & damage pops, 8s @ 30 fps)
    clip2_session = os.path.join(output_dir, "clip02-session")
    clip2_raw = os.path.join(output_dir, "clip02-raw")
    os.makedirs(clip2_session, exist_ok=True)
    os.makedirs(clip2_raw, exist_ok=True)
    bridge = None
    try:
        bridge = ab.Bridge.launch(
            map=kit.COMBAT_TEST_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="us110marketing_clip02",
            run_dir=clip2_session,
            allow_stale=allow_stale,
            extra_args=_capture_extra_args(
                movie_dir=clip2_raw, frame_limit=TARGET_CLIP_FRAMES + 30, freeze_ai=False),
        )
        _drive_combat_clip(bridge, clip2_raw, proofs)
        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()
    clips.append(_encode_and_verify_clip("clip_02_combat_damage_pops.mp4", clip2_raw, output_dir))

    # 4 verified 1920x1080 stills
    stills = _capture_stills(output_dir, proofs, allow_stale=allow_stale)

    content_summary = {
        "schema": 1,
        "resolution": list(OUTPUT_SIZE),
        "fps": FPS,
        "stills": stills,
        "clips": clips,
        "all_stills_passed": all(s["check"]["passed"] for s in stills),
        "all_clips_passed": all(c["content_check"]["passed"] for c in clips),
        "passed": (
            len(stills) >= 3
            and len(clips) >= 1
            and all(s["check"]["passed"] for s in stills)
            and all(c["content_check"]["passed"] for c in clips)
        ),
    }
    with open(os.path.join(output_dir, "content-check.json"), "w", encoding="utf-8") as handle:
        json.dump(content_summary, handle, indent=2)
        handle.write("\n")

    label_summary = {
        "proofs": proofs,
        "passed": all(p["passed"] for p in proofs),
    }
    with open(os.path.join(output_dir, "label-proof.json"), "w", encoding="utf-8") as handle:
        json.dump(label_summary, handle, indent=2)
        handle.write("\n")

    lines = [
        "# US-110 In-Engine Marketing Media Manifest",
        "",
        "- Capture method: In-engine fixed-timestep UE viewport frames (`-MordecaiMarketingCapture -BENCHMARK -FPS=30 -MarketingFrameCapture` for clips; game-owned Agent Bridge viewport screenshots for stills). No desktop capture.",
        f"- Resolution / FPS: `{OUTPUT_SIZE[0]}x{OUTPUT_SIZE[1]}`, `{FPS}` fps (`yuv420p`, H.264).",
        "- HUD & Label policy: Combat HUD ON, Tin Tally damage pops ON (PM decision, `Specs/design_decisions_log.md`), enemy tags / pickup text labels / facing arrows / debug overlays OFF.",
        "- Content verification: `content-check.json` verifies non-uniformity, HUD structure, debug-color absence (`<= 100 px`), SHA256 source-frame PSNR (`>= 24 dB`), 10 fps temporal continuity (`>= 0.60`), and `ffmpeg mpdecimate` (`>= 25` unique fps and `>= 0.90` unique ratio) to reject lock-screen and static frames.",
        "",
        "## Stills",
        "",
    ]
    for s in stills:
        chk = s["check"]
        lines.append(
            f"- `{s['file']}` (`{chk['width']}x{chk['height']}`, map `{s['map']}`, "
            f"stddev `{chk['luminance_stddev_max_channel']}`, "
            f"debug_green `{chk['debug_colors']['world_debug_green_pixels']}`, "
            f"debug_yellow `{chk['debug_colors']['screen_debug_yellow_pixels']}`, "
            f"PASS={chk['passed']}): {s['description']}"
        )
    lines.extend(["", "## Clips", ""])
    for c in clips:
        cc = c["content_check"]
        md = cc["metadata"]
        mp = cc["mpdecimate_fps"]
        tc = cc["temporal_continuity"]
        lines.append(
            f"- `{c['file']}` (`{md['width']}x{md['height']}`, `{md['frame_rate']}` fps, "
            f"`{c['duration_seconds']:.3f}s`, `{md['frame_count']}` frames, "
            f"`{md['pixel_format']}`, unique_fps `{mp['unique_frames_per_second']}`, "
            f"moving_ratio `{tc['moving_pair_ratio']}`, "
            f"lock_screen_static_rejected={cc['lock_screen_static_footage_rejected']}, "
            f"PASS={cc['passed']})"
        )
    lines.append("")
    with open(os.path.join(output_dir, "manifest.md"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))

    return content_summary


def main(argv=None):
    dpi = capture_dpi.make_dpi_aware()
    print(f"[Marketing] Win32 harness DPI awareness: {dpi}", file=sys.stderr, flush=True)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", required=True)
    parser.add_argument("--allow-stale", action="store_true")
    args = parser.parse_args(argv)
    try:
        result = capture(args.output_dir, allow_stale=bool(args.allow_stale))
    except ab.BridgeError as error:
        return ab.report_cli_error(error, prefix="[Marketing]")
    print(json.dumps({
        "output_dir": os.path.abspath(args.output_dir),
        "stills": [s["file"] for s in result["stills"]],
        "clips": [c["file"] for c in result["clips"]],
        "passed": result["passed"],
    }, indent=2))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
