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


def _is_text_render_label(entry):
    """True only for viewport-suppressed TextRenderComponent labels (never PickupLabel NameTag)."""
    label = entry.get("label") if isinstance(entry, dict) else None
    if not isinstance(label, dict):
        return False
    comp = str(label.get("component") or "")
    if comp == "NameTag" or label.get("space") == "screen" or "state" in label:
        return False
    return True


def _check_no_pink_edge_frame(image_path):
    """Reject low-health vital-pink (#FF6F91 / #FF8FAB) borders around the still edges."""
    with Image.open(image_path) as img:
        rgb = img.convert("RGB")
        w, h = rgb.size
        px = rgb.load()
        pink_edge_px = 0
        total_edge_px = 0
        for x in range(w):
            for y in (0, 1, 2, h - 3, h - 2, h - 1):
                r, g, b = px[x, y]
                total_edge_px += 1
                if r >= 220 and 85 <= g <= 165 and 120 <= b <= 190 and (r - g) >= 75:
                    pink_edge_px += 1
        for y in range(3, h - 3):
            for x in (0, 1, 2, w - 3, w - 2, w - 1):
                r, g, b = px[x, y]
                total_edge_px += 1
                if r >= 220 and 85 <= g <= 165 and 120 <= b <= 190 and (r - g) >= 75:
                    pink_edge_px += 1
    ratio = pink_edge_px / float(max(1, total_edge_px))
    return {
        "pink_edge_pixels": pink_edge_px,
        "total_edge_pixels": total_edge_px,
        "ratio": round(ratio, 5),
        "passed": pink_edge_px <= 16,
    }


def _marketing_label_proof(state, allow_crit_brackets=False, require_damage_pops=False):
    """Verify marketing cleanliness: HUD on, enemy/pickup/prompt/debug labels off, pops on."""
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
    # Filter out ONLY TextRender entries (suppressed by ShowFlag.TextRender 0).
    # Visible PickupLabel NameTag widgets MUST stay in text_label_violations and FAIL!
    raw_text_labels = list(proof.get("text_label_violations") or [])
    text_render_suppressed = [e for e in raw_text_labels if _is_text_render_label(e)]
    remaining_label_violations = [e for e in raw_text_labels if not _is_text_render_label(e)]
    proof["text_label_components_suppressed_by_show_flag"] = text_render_suppressed
    proof["text_label_violations"] = remaining_label_violations

    # Reject any visible "Pick up" interaction prompt in marketing capture (PM decision)
    pickup_prompt_violations = []
    for widget in (state.get("widgets") or []):
        if not isinstance(widget, dict) or widget.get("visible", True) is False:
            continue
        cls = str(widget.get("class") or "")
        texts = [str(t) for t in (widget.get("texts") or []) if t]
        if "PickupPrompt" in cls or any("pick up" in t.lower() for t in texts):
            if any("pick up" in t.lower() for t in texts):
                pickup_prompt_violations.append({"widget": widget.get("name") or cls, "texts": texts})
    player_prompt = ((state.get("player") or {}).get("pickup_prompt")
                     if isinstance(state.get("player"), dict) else None)
    if isinstance(player_prompt, dict) and player_prompt.get("visible") is True:
        pickup_prompt_violations.append({"player_pickup_prompt": player_prompt})

    allowed_crit_texts = {
        "riposte", "lmb", "rmb", "mmb", "rt", "lt", "r2", "l2", "rb", "lb", "r1", "l1",
    }
    enemy_indicator_violations = list(proof.get("enemy_indicator_widgets") or [])
    crit_brackets_shown = False
    riposte_shown = False
    if allow_crit_brackets:
        all_enemy_widgets = [
            w for w in (state.get("widgets") or [])
            if isinstance(w, dict)
            and "MordecaiEnemyIndicatorWidget" in str(w.get("class") or "")
            and w.get("visible", True) is not False
        ]
        crit_widgets = []
        crit_violations = []
        for w in all_enemy_widgets:
            texts = [str(t).strip() for t in (w.get("texts") or []) if str(t).strip()]
            bad_texts = [t for t in texts if t.lower() not in allowed_crit_texts]
            has_riposte_text = any(t.lower() == "riposte" for t in texts)
            rect = w.get("rect")
            zero_rect = (
                isinstance(rect, list)
                and len(rect) == 4
                and float(rect[2]) <= 0.0
                and float(rect[3]) <= 0.0
            )
            if (w.get("critical_brackets_visible") is True
                    and w.get("riposte_visible") is True
                    and has_riposte_text
                    and w.get("tag_column_visible") is False
                    and not bad_texts):
                crit_widgets.append(w)
            elif (w.get("critical_brackets_visible") is False
                    and w.get("riposte_visible") is False
                    and w.get("tag_column_visible") is False
                    and not texts
                    and zero_rect):
                # Collapsed zero-footprint non-crit enemy indicator (nothing rendered on screen).
                continue
            else:
                crit_violations.append({
                    "name": w.get("name"),
                    "critical_brackets_visible": w.get("critical_brackets_visible"),
                    "riposte_visible": w.get("riposte_visible"),
                    "has_riposte_text": has_riposte_text,
                    "tag_column_visible": w.get("tag_column_visible"),
                    "unexpected_texts": bad_texts,
                })
        crit_brackets_shown = bool(crit_widgets)
        riposte_shown = bool(crit_widgets)
        enemy_indicator_violations = crit_violations
        proof["crit_brackets_widgets"] = [w.get("name") for w in crit_widgets]
        proof["crit_window_violations"] = crit_violations

    proof["pickup_prompt_violations"] = pickup_prompt_violations
    proof["combat_hud_widgets"] = visible_huds
    proof["combat_hud_visible"] = bool(visible_huds)
    proof["visible_damage_pops"] = len(damage_pops)
    proof["text_render_show_flag"] = False
    proof["crit_brackets_shown"] = crit_brackets_shown
    proof["riposte_shown"] = riposte_shown
    proof["passed"] = (
        bool(visible_huds)
        and (not require_damage_pops or len(damage_pops) > 0)
        and (not allow_crit_brackets or (crit_brackets_shown and riposte_shown))
        and not any((
            proof["actor_widget_violations"],
            proof["text_label_violations"],
            proof["pickup_prompt_violations"],
            proof["rendered_actor_name_violations"],
            enemy_indicator_violations,
            proof["debug_text_violations"],
            proof["presentation_violations"],
            proof["facing_arrow_violations"],
        ))
    )
    return proof


def _actor_is_dead(actor):
    if actor is None or actor.get("is_dead"):
        return True
    health = actor.get("health")
    if isinstance(health, dict):
        cur = health.get("current")
        return cur is not None and float(cur) <= 0.0
    if isinstance(health, (int, float)):
        return float(health) <= 0.0
    return False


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


def _capture_extra_args(
    movie_dir=None, frame_limit=MAX_CAPTURE_FRAMES, freeze_ai=True, show_crit_window=False
):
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
    if show_crit_window:
        args.append("-MordecaiMarketingShowCritWindow")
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
    """Drive continuous movement, dodging, and melee skirmish in the DevTestMap grey-box test map."""
    st0 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
    proof0 = _marketing_label_proof(st0)
    proof0["phase"] = "clip01_arena_start"
    proofs.append(proof0)
    if not proof0["passed"]:
        raise RuntimeError(f"clip01 label proof failed: {proof0}")

    # Wait until first marketing frame lands (post warmup)
    _wait_for_frames(movie_dir, 1, timeout_s=60.0)

    # Frame-paced continuous route through the grey-box test map arena with strikes and dodges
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

    # Execute combo strikes while gently strafing/weaving so every frame moves
    # and live Tin Tally damage pops stay continuously visible on screen.
    legs = [
        ("D", 16, True),
        ("A", 16, True),
        ("W", 14, True),
        ("S", 14, False),
        ("A", 16, True),
        ("D", 16, True),
        ("W", 14, True),
        ("S", 14, False),
    ]
    idx = 0
    while _frame_count(movie_dir) < TARGET_CLIP_FRAMES and idx < 24:
        key, delta_frames, do_hit = legs[idx % len(legs)]
        _hold_for_frames(
            bridge, movie_dir, key, delta_frames, TARGET_CLIP_FRAMES,
            click_at_mid=do_hit,
        )
        if do_hit and _frame_count(movie_dir) < TARGET_CLIP_FRAMES:
            bridge.click(960, 220, button="Left")
        idx += 1

    st1 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
    proof1 = _marketing_label_proof(st1)
    proof1["phase"] = "clip02_combat_end"
    proofs.append(proof1)
    if not proof1["passed"]:
        raise RuntimeError(f"clip02 end label proof failed: {proof1}")


ATTACKER_VIA = (1200.0, 0.0)
ATTACKER_FIGHT_SPOT = (2000.0, 0.0)
PARRY_DELAY_S = 0.35
TAG_BLOCKING = "Mordecai.State.Blocking"
TAG_PARRY_WHIFF = "Mordecai.State.ParryWhiff"
TAG_POSTURE_BROKEN = "Mordecai.State.PostureBroken"


def _verify_still_with_border(image_path):
    """Run verify_still plus the vital-pink low-health frame border check."""
    chk = verify_still(image_path)
    border = _check_no_pink_edge_frame(image_path)
    chk["pink_edge_frame"] = border
    chk["passed"] = bool(chk["passed"] and border["passed"])
    return chk


def _is_gold_starburst_pixel(r, g, b):
    return r >= 220 and 175 <= g <= 235 and 45 <= b <= 130 and (r - b) >= 120


def _count_crit_starburst_gold_pixels(image_path):
    """Count gold starburst (#F2C94C / #FFE066) pixels in the central gameplay frame."""
    with Image.open(image_path) as img:
        rgb = img.convert("RGB")
        w, h = rgb.size
        px = rgb.load()
        gold = 0
        # Exclude HUD margins (top 110px, bottom 160px, left/right 120px)
        for y in range(110, h - 160):
            for x in range(120, w - 120):
                r, g, b = px[x, y]
                if _is_gold_starburst_pixel(r, g, b):
                    gold += 1
    return gold


def _check_starburst_non_yellow_background(image_path, starburst_rect=None):
    """Verify the crit starburst sits over a non-yellow background (not over a yellow enemy/surface)."""
    with Image.open(image_path) as img:
        rgb = img.convert("RGB")
        w, h = rgb.size
        px = rgb.load()
        if (isinstance(starburst_rect, (list, tuple)) and len(starburst_rect) == 4
                and starburst_rect[2] > 0 and starburst_rect[3] > 0):
            x0 = max(120, int(round(starburst_rect[0])))
            y0 = max(110, int(round(starburst_rect[1])))
            x1 = min(w - 121, int(round(starburst_rect[0] + starburst_rect[2])))
            y1 = min(h - 161, int(round(starburst_rect[1] + starburst_rect[3])))
            gold_count = 0
            for y in range(max(0, y0 - 8), min(h, y1 + 8)):
                for x in range(max(0, x0 - 8), min(w, x1 + 8)):
                    r, g, b = px[x, y]
                    if _is_gold_starburst_pixel(r, g, b):
                        gold_count += 1
        else:
            xs, ys = [], []
            for y in range(110, h - 160):
                for x in range(120, w - 120):
                    r, g, b = px[x, y]
                    if _is_gold_starburst_pixel(r, g, b):
                        xs.append(x)
                        ys.append(y)
            gold_count = len(xs)
            if not xs:
                return {
                    "gold_pixels": 0,
                    "ring_pixels": 0,
                    "yellow_bg_pixels": 0,
                    "yellow_bg_ratio": 1.0,
                    "passed": False,
                }
            x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)

        inner_pad = 2
        outer_pad = 14
        ring_total = 0
        yellow_bg = 0
        for y in range(max(110, y0 - outer_pad), min(h - 160, y1 + outer_pad + 1)):
            for x in range(max(120, x0 - outer_pad), min(w - 120, x1 + outer_pad + 1)):
                if (x0 - inner_pad) <= x <= (x1 + inner_pad) and (y0 - inner_pad) <= y <= (y1 + inner_pad):
                    continue
                r, g, b = px[x, y]
                if _is_gold_starburst_pixel(r, g, b):
                    continue
                ring_total += 1
                if r >= 200 and g >= 175 and b <= 195 and (r - b) >= 45:
                    yellow_bg += 1
        inside_non_gold = 0
        inside_yellow = 0
        for y in range(max(110, y0), min(h - 160, y1 + 1)):
            for x in range(max(120, x0), min(w - 120, x1 + 1)):
                r, g, b = px[x, y]
                if _is_gold_starburst_pixel(r, g, b):
                    continue
                inside_non_gold += 1
                if r >= 200 and g >= 175 and b <= 195 and (r - b) >= 45:
                    inside_yellow += 1
        ratio = yellow_bg / float(max(1, ring_total))
        inside_ratio = inside_yellow / float(max(1, inside_non_gold)) if inside_non_gold > 0 else 0.0
        return {
            "gold_pixels": gold_count,
            "starburst_bbox": [x0, y0, x1 - x0 + 1, y1 - y0 + 1],
            "ring_pixels": ring_total,
            "yellow_bg_pixels": yellow_bg,
            "yellow_bg_ratio": round(ratio, 4),
            "inside_non_gold_pixels": inside_non_gold,
            "inside_yellow_bg_pixels": inside_yellow,
            "inside_yellow_bg_ratio": round(inside_ratio, 4),
            "passed": bool(gold_count >= 80 and ring_total > 0 and ratio <= 0.15 and inside_ratio <= 0.08),
        }


def _starburst_overlaps_bracket_corner(starburst_rect, brackets_rect, corner_px=24.0, pad=4.0):
    """Return True if starburst_rect intersects any of the 4 corner L-brackets of brackets_rect."""
    if not (isinstance(starburst_rect, (list, tuple)) and len(starburst_rect) == 4
            and isinstance(brackets_rect, (list, tuple)) and len(brackets_rect) == 4):
        return False
    sx, sy, sw, sh = [float(v) for v in starburst_rect]
    bx, by, bw, bh = [float(v) for v in brackets_rect]
    if sw <= 0 or sh <= 0 or bw <= 0 or bh <= 0:
        return False
    c = min(float(corner_px), bw * 0.45, bh * 0.45)
    corners = (
        (bx - pad, by - pad, bx + c + pad, by + c + pad),
        (bx + bw - c - pad, by - pad, bx + bw + pad, by + c + pad),
        (bx - pad, by + bh - c - pad, bx + c + pad, by + bh + pad),
        (bx + bw - c - pad, by + bh - c - pad, bx + bw + pad, by + bh + pad),
    )
    sx2, sy2 = sx + sw, sy + sh
    for cx0, cy0, cx1, cy1 in corners:
        if sx < cx1 and sx2 > cx0 and sy < cy1 and sy2 > cy0:
            return True
    return False


def _capture_stills(output_dir, proofs, allow_stale=False):
    """Capture 4 verified 1920x1080 PNG stills across DevTestMap and CombatTestMap (grey-box test maps)."""
    stills = []

    # Session A: DevTestMap (grey-box test map, AI frozen so player stays healthy with no pink low-HP border)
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
            extra_args=_capture_extra_args(movie_dir=None, freeze_ai=True),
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
            "description": "DevTestMap grey-box test map overview with HUD on, cursor hidden, and enemy/pickup/prompt/debug labels suppressed",
            "sha256": _sha256(s1),
            "check": _verify_still_with_border(s1),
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
            "description": "DevTestMap grey-box test map melee skirmish with HUD on and world labels suppressed",
            "sha256": _sha256(s2),
            "check": _verify_still_with_border(s2),
        })
        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    # Session B: CombatTestMap (grey-box test map) -> still_03 (normal damage pop) and still_04 (crit starburst)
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

        # Light attack -> wait for live DamagePop (PM decision: pops ON) and require visible_damage_pops > 0.
        s3 = os.path.join(output_dir, "still_03_combat_damage_pop.png")
        st3 = None
        p3 = None
        for _s3_attempt in range(4):
            bridge.click(960, 220, button="Left")
            pop_end = time.monotonic() + 0.65
            while time.monotonic() < pop_end:
                st_try = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
                p_try = _marketing_label_proof(st_try, require_damage_pops=True)
                if p_try["visible_damage_pops"] > 0:
                    st3, p3 = st_try, p_try
                    break
                bridge.wait(0.04)
            if p3 is not None and p3["passed"]:
                bridge.screenshot(s3)
                break
            bridge.wait(0.35)
        if p3 is None:
            st3 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
            p3 = _marketing_label_proof(st3, require_damage_pops=True)
            bridge.screenshot(s3)
        p3["phase"] = "still03_combat_pop"
        proofs.append(p3)
        if not p3["passed"] or p3["visible_damage_pops"] <= 0:
            raise RuntimeError(f"still03 label proof failed (require visible_damage_pops > 0): {p3}")
        chk3 = _verify_still_with_border(s3)
        chk3["visible_damage_pops"] = p3["visible_damage_pops"]
        chk3["passed"] = bool(chk3["passed"] and p3["visible_damage_pops"] > 0)
        stills.append({
            "file": os.path.basename(s3),
            "map": kit.COMBAT_TEST_MAP,
            "description": "CombatTestMap grey-box test map melee hit with live Tin Tally damage pop visible (HUD on, enemy/pickup labels suppressed)",
            "visible_damage_pops": p3["visible_damage_pops"],
            "sha256": _sha256(s3),
            "check": chk3,
        })
        bridge.quit()
        bridge = None
    finally:
        if bridge is not None:
            bridge.close()

    # Session C: CombatTestMap -> still_04 (crit starburst + critical brackets framing TestAttacker, KBM glyphs)
    # Uses -MordecaiMarketingShowCritWindow so ONLY CriticalBrackets + RiposteTag draw (TagColumn stays collapsed).
    # Parries TestAttacker (LT+RT, since agent bridge rejects RMB hold — gap B2), then immediately switches back
    # to KeyboardMouse via mouse aim + LMB click at (960, 220) so HUD & RiposteTag render KBM glyphs matching stills 1-3.
    # Retries up to 3 fresh sessions (2 posture-break windows each) so TestAttacker never runs out of HP across retries.
    s4 = os.path.join(output_dir, "still_04_combat_crit_starburst.png")
    best_p4 = None
    best_chk4 = None
    attempt_num = 0
    for _session_try in range(3):
        crit_session = os.path.join(output_dir, f"stills-crit-session-{_session_try + 1}")
        os.makedirs(crit_session, exist_ok=True)
        bridge = None
        try:
            bridge = ab.Bridge.launch(
                map=kit.COMBAT_TEST_MAP,
                expect_experience=kit.DEFAULT_EXPERIENCE,
                run_suffix="us110marketing_stills_crit",
                run_dir=crit_session,
                allow_stale=allow_stale,
                extra_args=_capture_extra_args(movie_dir=None, freeze_ai=False, show_crit_window=True),
            )
            bridge.wait(1.0)
            bridge.walk_to(ATTACKER_VIA[0], ATTACKER_VIA[1], tol=100.0, timeout_s=18.0)
            bridge.walk_to(ATTACKER_FIGHT_SPOT[0], ATTACKER_FIGHT_SPOT[1], tol=40.0, timeout_s=18.0)
            bridge.mouse(960, 221)
            bridge.mouse(960, 220)

            def _find_attacker(state):
                for actor in (state.get("actors") or ()):
                    if isinstance(actor, dict) and "TestAttacker" in str(actor.get("name") or ""):
                        return actor
                return None

            st_att0 = bridge.state(["actors"], radius=3000)
            att0 = _find_attacker(st_att0)
            att_name = (att0 or {}).get("name") or "TestAttacker"

            def _wait_att_ai(attacking, timeout_s):
                op = "==" if attacking else "!="
                expr = " || ".join(
                    f"(actors[{i}].name=={kit.lit(att_name)} && actors[{i}].ai_state{op}\"Attack\" "
                    f"&& actors[{i}].ai_state!=null)"
                    for i in range(12)
                )
                return bridge.wait_until(expr, timeout_s=timeout_s, poll_s=0.0)

            def _find_crit_pop_and_enemy_bounds(state):
                pop_w = None
                enemy_bounds = None
                brackets_rect = None
                crit_window_live = False
                for w in (state.get("widgets") or ()):
                    if not isinstance(w, dict):
                        continue
                    if str(w.get("class") or "") == "MordecaiEnemyIndicatorWidget":
                        if "TestAttacker" in str(w.get("actor") or ""):
                            eb = w.get("enemy_projected_bounds")
                            if isinstance(eb, list) and len(eb) == 4:
                                enemy_bounds = eb
                            br = w.get("critical_brackets_rect")
                            if isinstance(br, list) and len(br) == 4:
                                brackets_rect = br
                            texts = [str(t).strip().lower() for t in (w.get("texts") or ())]
                            if (w.get("critical_brackets_visible") is True
                                    and w.get("riposte_visible") is True
                                    and "riposte" in texts):
                                crit_window_live = True
                    if str(w.get("name") or "").startswith("DamagePop_") and w.get("visible", True) is not False:
                        if any(str(t).endswith("!") for t in (w.get("texts") or ())) and pop_w is None:
                            pop_w = w
                return pop_w, enemy_bounds, brackets_rect, crit_window_live

            for _win_try in range(2):
                attempt_num += 1
                if _win_try > 0:
                    clear_end = time.monotonic() + 2.5
                    while time.monotonic() < clear_end:
                        att_c = _find_attacker(bridge.state(["actors"], radius=3000))
                        if _actor_is_dead(att_c):
                            break
                        if TAG_POSTURE_BROKEN not in (att_c.get("tags") or ()):
                            break
                        bridge.wait(0.1)
                    att_c = _find_attacker(bridge.state(["actors"], radius=3000))
                    if _actor_is_dead(att_c):
                        break

                broken = False
                for _attempt in range(8):
                    st_pre = bridge.state(["player", "actors"], radius=3000)
                    att = _find_attacker(st_pre)
                    if _actor_is_dead(att):
                        break
                    if TAG_POSTURE_BROKEN in ((att or {}).get("tags") or ()):
                        broken = True
                        break
                    w_end = time.monotonic() + 2.0
                    while time.monotonic() < w_end:
                        if TAG_PARRY_WHIFF not in ((bridge.state(["player"]).get("player") or {}).get("tags") or ()):
                            break
                        bridge.wait(0.05)
                    _wait_att_ai(False, 4.0)
                    bridge.axis({"Gamepad_LeftTriggerAxis": 1.0})
                    try:
                        blk_end = time.monotonic() + 1.2
                        while time.monotonic() < blk_end:
                            if TAG_BLOCKING in ((bridge.state(["player"]).get("player") or {}).get("tags") or ()):
                                break
                            bridge.wait(0.03)
                        _wait_att_ai(True, 6.0)
                        bridge.wait(PARRY_DELAY_S)
                        bridge.axis({"Gamepad_RightTriggerAxis": 1.0}, hold_s=0.1)
                        p_end = time.monotonic() + 1.2
                        while time.monotonic() < p_end:
                            st_p = bridge.state(["actors"], radius=3000)
                            att_p = _find_attacker(st_p)
                            if TAG_POSTURE_BROKEN in ((att_p or {}).get("tags") or ()):
                                broken = True
                                break
                            bridge.wait(0.03)
                    finally:
                        bridge.axis({"Gamepad_LeftTriggerAxis": 0.0})
                    if broken:
                        break

                if not broken:
                    print(f"[marketing] still04 attempt {attempt_num}: failed to posture-break TestAttacker, retrying...")
                    continue

                # Switch back to KeyboardMouse via mouse aim at (960, 220), then ensure ONE crit strike
                # pop is live. Wait until the starburst clears TestAttacker's projected bounds AND has
                # >= 6px daylight from every CriticalBrackets corner, capped at 1.18s so the 1.5s pop
                # and posture-break window stay live through screenshot capture.
                bridge.mouse(960, 221)
                bridge.mouse(960, 220)

                st_check = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
                pop0, _, _, _ = _find_crit_pop_and_enemy_bounds(st_check)
                if pop0 is None:
                    bridge.click(960, 220, button="Left")

                crit_seen = False
                crit_pop_rect = None
                crit_brackets_rect = None
                crit_spawn_t = None
                c_end = time.monotonic() + 1.55
                st4 = None
                while time.monotonic() < c_end:
                    st4 = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
                    crit_widget, enemy_bounds, brackets_rect, crit_window_live = _find_crit_pop_and_enemy_bounds(st4)
                    if crit_widget is not None:
                        crit_seen = True
                        crit_pop_rect = crit_widget.get("rect")
                        crit_brackets_rect = brackets_rect
                        if crit_spawn_t is None:
                            crit_spawn_t = time.monotonic()
                        elapsed = time.monotonic() - crit_spawn_t
                        clear_of_enemy = False
                        if (isinstance(crit_pop_rect, list) and len(crit_pop_rect) == 4
                                and isinstance(enemy_bounds, list) and len(enemy_bounds) == 4):
                            px0, py0, pw, ph = crit_pop_rect
                            ex0, ey0, ew, eh = enemy_bounds
                            clear_of_enemy = (
                                (px0 + pw <= ex0)
                                or (px0 >= ex0 + ew)
                                or (py0 + ph <= ey0)
                            )
                        clear_of_corners = not _starburst_overlaps_bracket_corner(
                            crit_pop_rect, brackets_rect, pad=6.0
                        )
                        if (crit_window_live and clear_of_enemy and clear_of_corners) or elapsed >= 1.18:
                            break
                    bridge.wait(0.03)

                bridge.screenshot(s4)
                st4_post = bridge.state(["game", "player", "actors", "widgets"], radius=3000)
                st4_eval = st4 if st4 is not None else st4_post
                p4 = _marketing_label_proof(st4_eval, allow_crit_brackets=True, require_damage_pops=True)
                p4["phase"] = "still04_combat_crit_starburst"
                p4["attempt"] = attempt_num
                gold_px = _count_crit_starburst_gold_pixels(s4)
                non_yellow_bg = _check_starburst_non_yellow_background(s4, starburst_rect=crit_pop_rect)
                starburst_clears_corners = not _starburst_overlaps_bracket_corner(
                    non_yellow_bg.get("starburst_bbox") or crit_pop_rect, crit_brackets_rect
                )
                keycap_devices = sorted({
                    str((w.get("keycap") or {}).get("device_family") or (w.get("keycap") or {}).get("device") or "")
                    for w in (st4_eval.get("widgets") or ())
                    if isinstance(w, dict) and isinstance(w.get("keycap"), dict)
                    and ((w.get("keycap") or {}).get("device_family") or (w.get("keycap") or {}).get("device"))
                })
                kbm_only = bool(keycap_devices) and all(d.lower() in ("kbm", "keyboardmouse") for d in keycap_devices)
                chk4 = _verify_still_with_border(s4)
                chk4["crit_starburst"] = {
                    "attempt": attempt_num,
                    "crit_pop_text_observed": crit_seen,
                    "crit_pop_rect": crit_pop_rect,
                    "crit_brackets_rect": crit_brackets_rect,
                    "starburst_clears_bracket_corners": starburst_clears_corners,
                    "gold_starburst_pixels": gold_px,
                    "non_yellow_background": non_yellow_bg,
                    "crit_brackets_shown": p4.get("crit_brackets_shown", False),
                    "riposte_shown": p4.get("riposte_shown", False),
                    "keycap_devices": keycap_devices,
                    "kbm_glyphs_only": kbm_only,
                    "passed": bool(
                        crit_seen and gold_px >= 80
                        and non_yellow_bg["passed"]
                        and starburst_clears_corners
                        and p4.get("crit_brackets_shown")
                        and p4.get("riposte_shown")
                        and kbm_only
                    ),
                }
                chk4["passed"] = bool(chk4["passed"] and chk4["crit_starburst"]["passed"])
                best_p4, best_chk4 = p4, chk4
                if p4["passed"] and chk4["passed"]:
                    break
                print(
                    f"[marketing] still04 attempt {attempt_num} failed: "
                    f"proof={p4['passed']} chk={chk4['crit_starburst']}, retrying..."
                )

            bridge.quit()
            bridge = None
        finally:
            if bridge is not None:
                bridge.close()

        if best_p4 and best_p4["passed"] and best_chk4 and best_chk4["passed"]:
            break

    proofs.append(best_p4)
    if not best_p4 or not best_p4["passed"]:
        raise RuntimeError(f"still04 label proof failed after retries: {best_p4}")
    stills.append({
        "file": os.path.basename(s4),
        "map": kit.COMBAT_TEST_MAP,
        "description": (
            "CombatTestMap grey-box test map posture-break critical strike with live Tin Tally "
            "gold starburst over non-yellow grey floor, CriticalBrackets framing TestAttacker, "
            "Riposte pill visible, and KBM glyphs matching stills 1-3"
        ),
        "visible_damage_pops": best_p4["visible_damage_pops"],
        "sha256": _sha256(s4),
        "check": best_chk4,
    })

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

    # Clip 1: DevTestMap (grey-box test map arena skirmish, 8s @ 30 fps)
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
        "- Scene: Grey-box test maps (`DevTestMap`, `CombatTestMap`).",
        "- Capture method: In-engine fixed-timestep UE viewport frames (`-MordecaiMarketingCapture -BENCHMARK -FPS=30 -MarketingFrameCapture` for clips; game-owned Agent Bridge viewport screenshots for stills). No desktop capture.",
        f"- Resolution / FPS: `{OUTPUT_SIZE[0]}x{OUTPUT_SIZE[1]}`, `{FPS}` fps (`yuv420p`, H.264).",
        "- HUD & Label policy: Combat HUD ON, Tin Tally damage pops ON (PM decision, `Specs/design_decisions_log.md`), mouse cursor / enemy tags / pickup labels / 'Pick up' prompts / facing arrows / debug overlays OFF.",
        "- Content verification: `content-check.json` verifies non-uniformity, HUD structure, debug-color absence (`<= 100 px`), vital-pink edge-frame absence (`<= 16 px`), crit starburst gold pixels (`>= 80 px` on `still_04_combat_crit_starburst.png`), SHA256 source-frame PSNR (`>= 24 dB`), 10 fps temporal continuity (`>= 0.60`), and `ffmpeg mpdecimate` (`>= 25` unique fps and `>= 0.90` unique ratio) to reject lock-screen and static frames.",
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
