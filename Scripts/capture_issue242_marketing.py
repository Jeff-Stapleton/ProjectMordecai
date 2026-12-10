#!/usr/bin/env python3
"""Capture Issue #242 marketing stills + continuous 1080p30 clip using -MarketingFrameCapture.

Single-device (MouseAndKeyboard only) capture on DevTestMap:
  - Walks south-west clear of the pickup lane before starting the clip.
  - Beat 1 (~4.5s): mid-fight movement, melee swings, Fireball, dodge.
  - Beat 2 (~8.5s): Escape opens pause menu on Character, then keyboard Right+Enter steps through
    Skills -> Feats -> Inventory -> Settings, holding every tab on screen >= 1.5s (>= 48 frames)
    with zero gamepad input so footer prompts never flicker.
  - Beat 3 (~4.5s): Escape closes pause menu back into live combat + Restoration cast.

Writes ALL clip frames to source-frame-manifest.json, verifies every still and the clip with
Scripts/verify_marketing_media.py + ffmpeg blackdetect, checks pickup prompts and input modality
on every beat, and generates manifest.md strictly from measured results. Exits non-zero on failure.

Usage:
  py Scripts/capture_issue242_marketing.py --out-dir <path>
"""

import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

from PIL import Image

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import agent_bridge as ab  # noqa: E402
import playtest_kit as kit  # noqa: E402
from capture_us090_marketing import _sha256  # noqa: E402
from capture_us099_marketing import _marketing_label_proof  # noqa: E402
from verify_marketing_media import verify_still, verify_video  # noqa: E402

FPS = 30
OUTPUT_SIZE = (1920, 1080)
MIN_TAB_HOLD_SECONDS = 1.5
TAB_HOLD_FRAMES = 48  # 1.60s at 30fps (> 1.5s requirement)
EXPECTED_INPUT_TYPE = "MouseAndKeyboard"
TAB_SEQUENCE = ("character", "skills", "feats", "inventory", "settings")
STILL_1_FILENAME = "still_01_arena_gameplay.png"
STILL_2_FILENAME = "still_02_pause_inventory.png"
STILL_3_FILENAME = "still_03_resumed_gameplay.png"
# Arena walls on DevTestMap sit at +-935 on X and Y; every sampled beat must stay
# strictly inside +-820 (>= 115 cm clear of every wall) to prove open-space movement.
OPEN_SPACE_COORD_LIMIT = 820.0


def _check_open_space(pickup_checks, limit=OPEN_SPACE_COORD_LIMIT):
    """Verify every sampled beat stays clear of DevTestMap's +-935 arena walls."""
    violations = []
    checked = 0
    for c in (pickup_checks or []):
        loc = c.get("player_location")
        if not isinstance(loc, (list, tuple)) or len(loc) < 2:
            violations.append({"phase": c.get("phase"), "location": loc, "reason": "missing_location"})
            continue
        x, y = float(loc[0]), float(loc[1])
        checked += 1
        if abs(x) > limit or abs(y) > limit:
            violations.append({"phase": c.get("phase"), "location": [x, y], "limit": limit})
    return {
        "checked_beats": checked,
        "coord_limit": limit,
        "violations": violations,
        "passed": checked >= len(TAB_SEQUENCE) + 3 and len(violations) == 0,
    }


def _find_pickup_prompts(state):
    """Return any visible pickup prompt text from pickups.prompt or widget texts."""
    hits = []
    if not isinstance(state, dict):
        return hits
    pickups = state.get("pickups") or {}
    prompt = pickups.get("prompt") if isinstance(pickups, dict) else None
    if isinstance(prompt, dict) and prompt.get("visible"):
        hits.append(f"pickups.prompt:{prompt.get('text') or '(visible)'}")
    widgets = state.get("widgets") or []
    if isinstance(widgets, list):
        for w in widgets:
            if not isinstance(w, dict):
                continue
            for item in (w.get("text") or w.get("texts") or []):
                s = str(item)
                if "pick up" in s.lower():
                    hits.append(s)
            for b in (w.get("buttons") or []):
                if isinstance(b, dict) and "pick up" in str(b.get("label", "")).lower():
                    hits.append(str(b.get("label")))
    return hits


def _blackdetect(video_path):
    proc = subprocess.run(
        [
            "ffmpeg", "-v", "info", "-i", video_path,
            "-vf", "blackdetect=d=0.1:pix_th=0.10",
            "-an", "-f", "null", "-",
        ],
        capture_output=True,
        text=True,
    )
    events = re.findall(
        r"black_start:([0-9.]+)\s+black_end:([0-9.]+)\s+black_duration:([0-9.]+)",
        proc.stderr,
    )
    return {
        "black_intervals": [
            {"start": float(a), "end": float(b), "duration": float(c)}
            for a, b, c in events
        ],
        "black_count": len(events),
        "passed": len(events) == 0,
    }


def _compute_tab_holds(tab_spans, fps=FPS):
    holds = {}
    for tab_id, span in tab_spans.items():
        frames = max(0, int(span["end_frame"]) - int(span["start_frame"]))
        secs = round(frames / float(fps), 3)
        holds[tab_id] = {
            "start_frame": int(span["start_frame"]),
            "end_frame": int(span["end_frame"]),
            "frames": frames,
            "seconds": secs,
            "passed": secs >= MIN_TAB_HOLD_SECONDS,
        }
    return holds


def _read_packaged_build_info():
    info_path = Path(SCRIPT_DIR).parent / "PackagedBuilds" / "Playtest" / "build_info.json"
    if not info_path.is_file():
        return {}
    try:
        return json.loads(info_path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def _mpdecimate_non_hold(video_path, hold_start_idx, hold_end_idx, total_frames, minimum_unique_ratio=0.9):
    """Measure mpdecimate kept-frame ratio on non-hold gameplay segments (Beat 1 + Beat 3).

    Beat 2 intentionally holds each of the 5 static pause tabs on screen for >= 1.5 s (~260+
    frames), so full-clip mpdecimate drops duplicate frames across those static holds even when
    gameplay segments have continuous motion. Scoping to Beat 1 + Beat 3 checks gameplay cadence
    while full-clip video.mpdecimate remains recorded alongside it.
    """
    h0 = max(0, min(int(hold_start_idx), int(total_frames)))
    h1 = max(h0, min(int(hold_end_idx), int(total_frames)))
    non_hold_frames = h0 + max(0, int(total_frames) - h1)
    if non_hold_frames <= 0:
        return {
            "method": "ffmpeg select(non-hold Beat 1 + Beat 3) -> mpdecimate -> framehash",
            "excluded_hold_frame_range": [h0, h1],
            "input_frames": 0,
            "kept_frames": 0,
            "unique_frame_ratio": 0.0,
            "minimum_unique_frame_ratio": minimum_unique_ratio,
            "passed": False,
        }
    vf = f"select='lt(n,{h0})+gte(n,{h1})',setpts=N/FRAME_RATE/TB,mpdecimate"
    output = subprocess.check_output(
        [
            "ffmpeg", "-v", "error", "-i", video_path,
            "-vf", vf, "-an", "-f", "framehash", "-",
        ],
        text=True,
        stderr=subprocess.STDOUT,
    )
    kept = sum(
        1 for line in output.splitlines()
        if line and not line.startswith("#") and line.lstrip().startswith("0,")
    )
    ratio = kept / float(non_hold_frames)
    return {
        "method": "ffmpeg select(non-hold Beat 1 + Beat 3) -> mpdecimate -> framehash",
        "excluded_hold_frame_range": [h0, h1],
        "input_frames": non_hold_frames,
        "kept_frames": kept,
        "unique_frame_ratio": round(ratio, 6),
        "minimum_unique_frame_ratio": minimum_unique_ratio,
        "passed": ratio >= minimum_unique_ratio,
    }


def _compute_overall_passed(summary):
    """Require every marketing verification gate honestly without loosening thresholds."""
    if bool(summary.get("allow_stale")) or bool(summary.get("packaged_dirty")):
        return False
    if not summary.get("single_device_ok") or not summary.get("tab_holds_ok"):
        return False
    label_proofs = summary.get("label_proofs") or []
    if len(label_proofs) < 2 or not all(p.get("passed") for p in label_proofs):
        return False
    pickup_checks = summary.get("pickup_prompt_checks") or []
    if len(pickup_checks) < len(TAB_SEQUENCE) + 3 or not all(not c.get("prompts") for c in pickup_checks):
        return False
    stills = summary.get("stills") or {}
    if len(stills) != 3 or not all(s.get("passed") for s in stills.values()):
        return False
    v_report = summary.get("video") or {}
    samples = v_report.get("samples") or []
    if not (
        v_report.get("metadata_passed")
        and bool(samples)
        and all(item.get("passed") for item in samples)
        and (v_report.get("motion") or {}).get("passed")
        and (v_report.get("temporal_continuity") or {}).get("passed")
    ):
        return False
    mpdec_nh = summary.get("mpdecimate_non_hold") or {}
    if not (
        mpdec_nh.get("passed")
        and float(mpdec_nh.get("minimum_unique_frame_ratio", 0.0)) >= 0.9
    ):
        return False
    if not (summary.get("blackdetect") or {}).get("passed"):
        return False
    if not (summary.get("open_space") or {}).get("passed"):
        return False
    return True


def _has_hit1_label(state):
    """Return True if any visible widget renders the exact 'Hit 1' combo label."""
    if not isinstance(state, dict):
        return False
    for w in (state.get("widgets") or []):
        if not isinstance(w, dict) or w.get("visible", True) is False:
            continue
        raw_texts = w.get("texts")
        if raw_texts is None:
            single = w.get("text")
            raw_texts = [single] if isinstance(single, str) else (single or [])
        for t in raw_texts:
            if str(t).strip().lower() == "hit 1":
                return True
    return False


def _stage_axis_leg(bridge, hold_only, key, axis_idx, target_max, max_polls=120, poll_s=0.05):
    """Hold movement key along an axis until player location[axis_idx] <= target_max, else raise."""
    hold_only(key)
    last_loc = [0.0, 0.0, 0.0]
    for _ in range(max_polls):
        loc = (bridge.state(["player"]).get("player") or {}).get("location") or [0.0, 0.0, 0.0]
        last_loc = [float(v) for v in loc[:3]]
        if last_loc[axis_idx] <= float(target_max):
            return last_loc
        bridge.wait(poll_s)
    hold_only(None)
    axis_name = ("X", "Y", "Z")[axis_idx]
    raise RuntimeError(
        f"Marketing staging leg {key!r} failed to reach {axis_name} <= {target_max} "
        f"after {max_polls} polls (last location: {last_loc})"
    )


def _build_manifest_md(summary):
    meta = summary["video"]["metadata"]
    mpdec = summary["video"]["mpdecimate"]
    mpdec_nh = summary["mpdecimate_non_hold"]
    cont = summary["video"]["temporal_continuity"]
    motion = summary["video"]["motion"]
    black = summary["blackdetect"]
    holds = summary["tab_holds"]
    pickup_any = any(bool(c["prompts"]) for c in summary["pickup_prompt_checks"])
    pickup_note = (
        "No pickup prompts appeared on any checked beat (verified via pickups.prompt.visible and widget texts)."
        if not pickup_any
        else "Pickup prompts were observed on one or more beats (see pickup_prompt_checks in verification.json)."
    )
    min_psnr = min(
        (
            float(s["best_source_psnr_db"])
            for s in summary["video"]["samples"]
            if s.get("best_source_psnr_db") not in (None, "inf")
        ),
        default=float("inf"),
    )
    min_psnr_text = "inf" if min_psnr == float("inf") else f"{min_psnr:.3f} dB"
    hold_lines = ", ".join(
        f"{tid}={holds[tid]['seconds']:.2f}s ({holds[tid]['frames']}f)"
        for tid in TAB_SEQUENCE
        if tid in holds
    )
    input_types = sorted(set(summary["input_types_observed"]))
    hit1_note = (
        ' with the "Hit 1" light-combo HUD pill visible'
        if summary.get("still_01_has_hit1_label")
        else ' (light-combo "Hit 1" pill not found in widget state)'
    )
    return f"""# Issue #242 Marketing Capture — Polished Pause Menu (Single-Device Keyboard/Mouse)

## Look For
- **Beat 1 (`{STILL_1_FILENAME}`):** Live open-space arena movement and light-attack/spell cadence in the southern lane of `DevTestMap` (outside pickup interaction range; arena pickup props such as the orb and cone remain visible while their world labels and prompts are hidden) with the combat HUD (health, stamina, posture, spell points, weapon loadout, and spell bar) active{hit1_note}. AI is frozen (`-MordecaiMarketingFreezeAI`) for deterministic capture, so no enemy fight is staged in this still.
- **Beat 2 (`{STILL_2_FILENAME}`):** Opening the pause menu via `Escape` dims the live arena behind the translucent veil while keeping the combat HUD visible underneath; stepping through all 5 tabs (`Character`, `Skills`, `Feats`, `Inventory`, `Settings`) with keyboard navigation (`Right` + `Enter`) holds every tab on screen >= 1.5 s (`{hold_lines}`), with `focus.input_type` observed as `{input_types}` across all sampled beats (single-device keyboard/mouse input; no gamepad input sent), leading tab icon glyphs, and the open-bottom `:focus-visible` ring on the active tab.
- **Beat 3 (`{STILL_3_FILENAME}`):** Pressing `Escape` closes the pause shell cleanly back to open-space arena movement on `DevTestMap` with the combat HUD restored, followed by Restoration cast, dodge, and light attack in the clip.

## Assets
- **Clip:** `issue242_pause_shell.mp4`
  - One continuous {meta['duration_seconds']:.2f} s take ({meta['frame_count']} frames, `{meta['width']}x{meta['height']}`, `{meta['frame_rate']}` fps, `{meta['pixel_format']}`, {meta['size_bytes']} bytes).
  - Caption: Continuous take on `DevTestMap` showing live open-space southern-lane arena movement and actions with the combat HUD active, opening the pause shell via `Escape` and touring `Character`, `Skills`, `Feats`, `Inventory`, and `Settings` with keyboard navigation (holding each tab >= 1.5 s with `MouseAndKeyboard` input only, tab glyphs, and the `:focus-visible` focus ring), then closing back to open-space arena gameplay.
- **Still 1:** `{STILL_1_FILENAME}` (`1920x1080`)
  - Caption: Live arena gameplay on `DevTestMap` in the southern lane (outside pickup interaction range; arena pickup props remain visible with labels and prompts hidden) with the combat HUD active{hit1_note} (AI frozen for capture; no enemy fight in frame).
- **Still 2:** `{STILL_2_FILENAME}` (`1920x1080`)
  - Caption: Pause menu open over the dimmed arena on the `Inventory` tab in keyboard mode, showing tab icon glyphs, the `:focus-visible` focus ring on `Inventory`, the 8 filter chips, empty-state copy, and keyboard footer prompts.
- **Still 3:** `{STILL_3_FILENAME}` (`1920x1080`)
  - Caption: Live arena gameplay on `DevTestMap` immediately after closing the pause shell via `Escape`, with the combat HUD restored and open-space movement resumed.

## Capture Environment & Notes
- **Package provenance:** `packaged_commit={summary.get('packaged_commit')}`, `packaged_dirty={summary.get('packaged_dirty')}`, `allow_stale={summary.get('allow_stale')}`.
- **Map:** `{summary['map']}` — packaged Development build via `-MordecaiMarketingCapture`, `-MordecaiMarketingFreezeAI`, `ShowFlag.TextRender 0`, `-WINDOWED` + `r.SetRes 1920x1080w`, and `-MarketingFrameCapture` (`-BENCHMARK -FPS={FPS}`).
- **Input device:** Single device (`MouseAndKeyboard` only; `focus.input_type` observed `{input_types}` at every sampled beat). No gamepad input is sent during the clip.
- **Pickup prompts:** {pickup_note} Note: while paused within pickup range in normal gameplay, `UMordecaiPickupPromptWidget` (HUD, outside #242's file fence) remains visible under the translucent pause veil; this capture stays in the southern lane outside pickup interaction range (pickup props such as the orb and cone remain visible in the arena, while their world labels and prompts are hidden).
- **Marketing presentation notes:** Combat HUD is on; debug overlays, melee hit-shape draws, on-screen engine messages, and world name labels are off (verified by script). No damage is dealt in this clip, so no damage pops appear; pop visibility in marketing captures is tracked in #219 / US-110.

## Numeric Verification (`verification.json`)
- **ffprobe:** `{meta['width']}x{meta['height']}`, `{meta['pixel_format']}`, `{meta['frame_rate']}` fps, `{meta['frame_count']}` frames, `{meta['duration_seconds']:.3f} s`, `{meta['size_bytes']}` bytes (`metadata_passed: {summary['video']['metadata_passed']}`).
- **mpdecimate (non-hold Beat 1 + Beat 3 gameplay segments):** `{mpdec_nh['kept_frames']} / {mpdec_nh['input_frames']}` kept frames (`unique_frame_ratio: {mpdec_nh['unique_frame_ratio']}`, `passed: {mpdec_nh['passed']}`, excluding intentional static pause-menu holds in clip frames `{mpdec_nh['excluded_hold_frame_range']}`).
- **mpdecimate (full clip, diagnostic):** `{mpdec['kept_frames']} / {mpdec['input_frames']}` kept frames (`unique_frame_ratio: {mpdec['unique_frame_ratio']}`, `passed: {mpdec['passed']}`). Full-clip `mpdecimate` drops duplicate frames during Beat 2 because each of the 5 static pause tabs is intentionally held on screen for >= 1.5 s (`{hold_lines}`); non-hold gameplay cadence is verified by `mpdecimate_non_hold` above.
- **blackdetect:** `{black['black_count']}` black intervals (`passed: {black['passed']}`).
- **Open-space clearance:** `{(summary.get('open_space') or {}).get('checked_beats', 0)}` sampled beats inside `±{(summary.get('open_space') or {}).get('coord_limit', OPEN_SPACE_COORD_LIMIT):g}` (`violations: {len((summary.get('open_space') or {}).get('violations') or [])}`, `passed: {(summary.get('open_space') or {}).get('passed')}`).
- **Source-frame PSNR match:** {len(summary['video']['samples'])}/{len(summary['video']['samples'])} sampled timestamps against all {summary['video']['source_frame_count']} manifested frames, minimum PSNR `{min_psnr_text}`.
- **Temporal continuity:** `{cont['moving_pairs']} / {cont['pair_count']}` moving pairs (`{cont['moving_pair_ratio']}`, `passed: {cont['passed']}`); consecutive motion `{motion['moving_pairs']} / 8` (`passed: {motion['passed']}`).
- **Stills (3/3):** all `1920x1080`, `passed: {all(s['passed'] for s in summary['stills'].values())}`.
- **Overall passed (with non-hold mpdecimate >= 0.90):** `{summary['overall_passed']}` (`video_full_clip_mpdecimate_passed: {summary['video_full_clip_mpdecimate_passed']}`).
"""


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out-dir", help="Output directory for clip, stills, manifest, and verification.json")
    parser.add_argument("--allow-stale", action="store_true", help="Diagnostic only; allow stale package")
    return parser.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    if args.out_dir:
        out_dir = Path(args.out_dir).resolve()
    else:
        ts = datetime.now().strftime("%Y%m%d-%H%M%S")
        out_dir = (Path(SCRIPT_DIR).parent / "Saved" / "Playtests" / f"{ts}-issue242-marketing").resolve()

    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    raw_frames_dir = Path(os.environ.get("TEMP", str(out_dir))) / f"issue242_mkt_frames_{os.getpid()}"
    clip_src_dir = Path(os.environ.get("TEMP", str(out_dir))) / f"issue242_mkt_clip_src_{os.getpid()}"
    for tmp in (raw_frames_dir, clip_src_dir):
        if tmp.exists():
            shutil.rmtree(tmp)
        tmp.mkdir(parents=True, exist_ok=True)

    sess_dir = out_dir / "session"
    sess_dir.mkdir()

    capture_exec = ab.pb.quote_value(
        "Mordecai.Debug.DrawMeleeHitShapes 0,"
        "ShowFlag.TextRender 0,t.MaxFPS 30,r.SetRes 1920x1080w"
    )

    bridge = None
    label_proofs = []
    pickup_checks = []
    input_types_observed = []
    beat_frame_indices = {}
    tab_spans = {}
    held_key = None

    def cur_frame_count():
        return len(glob.glob(str(raw_frames_dir / "frame_*.png")))

    def hold_only(new_key):
        nonlocal held_key
        if held_key == new_key:
            return
        if new_key is not None:
            bridge.press(new_key)
        if held_key is not None:
            bridge.release(held_key)
        held_key = new_key

    def wait_frames(delta_frames, max_polls=600):
        target = cur_frame_count() + delta_frames
        for _ in range(max_polls):
            if cur_frame_count() >= target:
                break
            bridge.wait(0.05)

    def record_beat_state(phase, check_label=False):
        sections = ["game", "player", "pickups", "focus", "pause_menu", "widgets"]
        if check_label:
            sections.append("actors")
        st = bridge.state(sections, radius=3000)
        if check_label:
            proof = _marketing_label_proof(st)
            proof["phase"] = phase
            label_proofs.append(proof)
            if not proof["passed"]:
                raise RuntimeError(f"marketing label proof failed at {phase}: {proof}")
        prompts = _find_pickup_prompts(st)
        pickup_checks.append({
            "phase": phase,
            "player_location": (st.get("player") or {}).get("location"),
            "prompts": prompts,
        })
        itype = (st.get("focus") or {}).get("input_type")
        if itype:
            input_types_observed.append(str(itype))
        return st

    still_01_has_hit1 = False
    try:
        bridge = ab.Bridge.launch(
            map=kit.DEFAULT_MAP,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            allow_stale=args.allow_stale,
            run_suffix="issue242marketing",
            run_dir=str(sess_dir),
            extra_args=(
                "-MordecaiMarketingCapture",
                "-MordecaiMarketingFreezeAI",
                "-NOSCREENMESSAGES",
                f"-ResX={OUTPUT_SIZE[0]}",
                f"-ResY={OUTPUT_SIZE[1]}",
                "-WINDOWED",
                f"-ExecCmds={capture_exec}",
                "-BENCHMARK",
                f"-FPS={FPS}",
                "-MarketingFrameCapture",
                f"-MarketingFrameDir={ab.pb.quote_value(str(raw_frames_dir))}",
                "-MarketingFrameLimit=900",
            ),
        )

        # Move along obstacle-free axis-aligned legs into the southern open lane outside pickup
        # interaction range (~X=-620, Y=-420): DevTestMap walls sit at +-935, pickups at |X|<=400,
        # Box_02 at X[-450..-350]/Y[-350..-250], Frontliners at (-400, +-500). Polling state(["player"])
        # stops cleanly in open space well clear of the -935 south/west walls and raises loudly on stall.
        _stage_axis_leg(bridge, hold_only, "S", axis_idx=0, target_max=-600.0, max_polls=120, poll_s=0.05)
        _stage_axis_leg(bridge, hold_only, "A", axis_idx=1, target_max=-380.0, max_polls=120, poll_s=0.05)
        hold_only(None)
        wait_frames(2)

        record_beat_state("start", check_label=True)

        # Clip start with open-space eastward movement (+Y) already active.
        hold_only("D")
        wait_frames(4)
        clip_start = cur_frame_count()
        beat_frame_indices["clip_start"] = clip_start

        # Beat 1 (~3.8s = ~114 frames): continuous open-space movement sweeping east (+Y)
        # then west (-Y) along the southern arena corridor (X~=-620, Y in [-550..+550])
        # with light swings, Fireball, and dodge — staying >= 115 cm clear of all walls.
        wait_frames(18)
        bridge.click(960, 540)
        wait_frames(12)
        beat_frame_indices["still_01_arena_gameplay"] = cur_frame_count()
        st1 = record_beat_state("arena_gameplay")
        still_01_has_hit1 = _has_hit1_label(st1)

        wait_frames(14)
        bridge.tap("Q", hold_s=0.05)
        wait_frames(14)
        hold_only("A")
        bridge.tap("SpaceBar", hold_s=0.05)
        wait_frames(22)
        bridge.click(960, 540)
        wait_frames(14)

        # Beat 2 (~8.5s): Pause menu tour using ONE input device (MouseAndKeyboard ONLY).
        hold_only(None)
        beat_frame_indices["pause_open_before"] = cur_frame_count()
        bridge.tap("Escape", hold_s=0.06)
        bridge.wait_until('pause_menu.open==true && pause_menu.active_tab=="character"', timeout_s=6.0)
        beat_frame_indices["pause_opened"] = cur_frame_count()

        for idx, tab_id in enumerate(TAB_SEQUENCE):
            if idx > 0:
                bridge.tap("Right", hold_s=0.06)
                bridge.wait(0.10)
                bridge.tap("Enter", hold_s=0.06)
                bridge.wait_until(f'pause_menu.active_tab=="{tab_id}"', timeout_s=4.0)
            t_start = cur_frame_count()
            record_beat_state(f"tab_{tab_id}")
            # Hold each tab >= 1.5s (>= 48 frames at 30fps). Mid-hold marker gives crisp settled still.
            wait_frames(TAB_HOLD_FRAMES // 2)
            beat_frame_indices[f"tab_{tab_id}"] = cur_frame_count()
            wait_frames(TAB_HOLD_FRAMES - (TAB_HOLD_FRAMES // 2))
            t_end = cur_frame_count()
            tab_spans[tab_id] = {"start_frame": t_start, "end_frame": t_end}

        # Beat 3 (~3.8s = ~114 frames): Close pause menu with Escape back into open-space
        # arena movement sweeping east (+Y) then west (-Y) along X~=-620 with Restoration
        # cast, dodge, and light swing — staying well clear of all walls.
        bridge.tap("Escape", hold_s=0.06)
        bridge.wait_until("pause_menu.open==false", timeout_s=6.0)
        hold_only("D")
        wait_frames(8)
        beat_frame_indices["pause_closed"] = cur_frame_count()
        record_beat_state("resumed")
        bridge.tap("One", hold_s=0.05)  # Restoration cast on resume
        wait_frames(20)

        hold_only("A")
        bridge.tap("SpaceBar", hold_s=0.05)
        wait_frames(26)
        hold_only("D")
        wait_frames(18)
        bridge.click(960, 540)
        wait_frames(16)
        hold_only("A")
        wait_frames(14)

        beat_frame_indices["clip_end"] = cur_frame_count()
        hold_only(None)
        record_beat_state("end", check_label=True)

    finally:
        if bridge is not None:
            for k in ("W", "A", "S", "D"):
                try:
                    bridge.release(k)
                except Exception:
                    pass
            bridge.close()

    all_frames = sorted(glob.glob(str(raw_frames_dir / "frame_*.png")))
    print("TOTAL_CAPTURED_FRAMES:", len(all_frames))
    print("BEAT_FRAME_INDICES:", json.dumps(beat_frame_indices))
    if not all_frames:
        raise RuntimeError("No frames captured by -MarketingFrameCapture")

    start_idx = max(0, min(beat_frame_indices.get("clip_start", 1) - 1, len(all_frames) - 1))
    end_idx = min(len(all_frames), beat_frame_indices.get("clip_end", len(all_frames)))
    # Keep within 20.0s (600 frames) maximum.
    if end_idx - start_idx > 590:
        end_idx = start_idx + 590
    clip_frames = all_frames[start_idx:end_idx]
    print("CLIP_FRAME_COUNT:", len(clip_frames), f"({len(clip_frames) / FPS:.2f}s)")

    for idx, src in enumerate(clip_frames, 1):
        shutil.copy2(src, clip_src_dir / f"clip_{idx:06d}.png")

    clip_path = out_dir / "issue242_pause_shell.mp4"
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-framerate", str(FPS),
        "-i", str(clip_src_dir / "clip_%06d.png"),
        "-an",
        "-vf", f"scale={OUTPUT_SIZE[0]}:{OUTPUT_SIZE[1]}",
        "-r", str(FPS), "-c:v", "libx264", "-preset", "medium",
        "-crf", "18", "-pix_fmt", "yuv420p", str(clip_path),
    ])

    # Manifest ALL clip frames so verify_video matches exact frames cleanly in this single run.
    sf_dir = out_dir / "source-frames"
    sf_dir.mkdir(exist_ok=True)
    manifest_entries = []
    for idx, src in enumerate(clip_frames, 1):
        dst = sf_dir / f"frame_{idx:04d}.jpg"
        with Image.open(src) as im:
            im.convert("RGB").resize((960, 540)).save(dst, quality=90)
        manifest_entries.append({
            "index": idx,
            "file": f"source-frames/{dst.name}",
            "sha256": _sha256(str(dst)),
            "width": 960,
            "height": 540,
        })
    manifest_path = out_dir / "source-frame-manifest.json"
    manifest_path.write_text(
        json.dumps({"version": 1, "frames": manifest_entries}, indent=2),
        encoding="utf-8",
    )

    def pick_frame(key, fallback_offset):
        i = beat_frame_indices.get(key, start_idx + fallback_offset)
        i = max(0, min(len(all_frames) - 1, i - 1))
        return all_frames[i]

    still_map = {
        STILL_1_FILENAME: pick_frame("still_01_arena_gameplay", 20),
        STILL_2_FILENAME: pick_frame("tab_inventory", len(clip_frames) // 2),
        STILL_3_FILENAME: pick_frame("pause_closed", max(0, len(clip_frames) - 40)),
    }
    still_reports = {}
    for name, src in still_map.items():
        dst = out_dir / name
        shutil.copy2(src, dst)
        still_reports[name] = verify_still(str(dst))

    v_report = verify_video(str(clip_path), str(manifest_path))
    b_report = _blackdetect(str(clip_path))
    hold_start_clip_idx = max(0, beat_frame_indices.get("pause_open_before", start_idx) - start_idx)
    hold_end_clip_idx = max(hold_start_clip_idx, beat_frame_indices.get("pause_closed", end_idx) - start_idx)
    mpdec_non_hold = _mpdecimate_non_hold(
        str(clip_path),
        hold_start_clip_idx,
        hold_end_clip_idx,
        len(clip_frames),
    )
    tab_holds = _compute_tab_holds(tab_spans, fps=FPS)
    single_device_ok = (
        bool(input_types_observed)
        and all(t == EXPECTED_INPUT_TYPE for t in input_types_observed)
    )
    holds_ok = (
        len(tab_holds) == len(TAB_SEQUENCE)
        and all(tab_holds[t]["passed"] for t in TAB_SEQUENCE)
    )
    build_info = _read_packaged_build_info()
    video_non_hold_passed = (
        v_report["metadata_passed"]
        and bool(v_report["samples"])
        and all(item["passed"] for item in v_report["samples"])
        and v_report["motion"]["passed"]
        and v_report["temporal_continuity"]["passed"]
        and mpdec_non_hold["passed"]
    )

    open_space = _check_open_space(pickup_checks)
    summary = {
        "map": kit.DEFAULT_MAP,
        "allow_stale": bool(args.allow_stale),
        "packaged_commit": build_info.get("commit"),
        "packaged_branch": build_info.get("branch"),
        "packaged_dirty": build_info.get("dirty"),
        "beat_frame_indices": beat_frame_indices,
        "total_captured_frames": len(all_frames),
        "clip_frame_count": len(clip_frames),
        "still_01_has_hit1_label": bool(still_01_has_hit1),
        "input_types_observed": input_types_observed,
        "single_device_ok": single_device_ok,
        "tab_holds": tab_holds,
        "tab_holds_ok": holds_ok,
        "label_proofs": label_proofs,
        "pickup_prompt_checks": pickup_checks,
        "open_space": open_space,
        "stills": still_reports,
        "video": v_report,
        "mpdecimate_non_hold": mpdec_non_hold,
        "video_full_clip_mpdecimate_passed": v_report["mpdecimate"]["passed"],
        "video_non_hold_passed": video_non_hold_passed,
        "blackdetect": b_report,
    }
    summary["overall_passed"] = _compute_overall_passed(summary)
    (out_dir / "verification.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    (out_dir / "manifest.md").write_text(_build_manifest_md(summary), encoding="utf-8")

    # Clean up temp frame scratch directories.
    shutil.rmtree(raw_frames_dir, ignore_errors=True)
    shutil.rmtree(clip_src_dir, ignore_errors=True)

    print("OVERALL_PASSED:", summary["overall_passed"])
    print("SINGLE_DEVICE_OK:", single_device_ok, sorted(set(input_types_observed)))
    print("TAB_HOLDS:", {k: (v["seconds"], v["frames"], v["passed"]) for k, v in tab_holds.items()})
    print("METADATA:", v_report["metadata"])
    print("MPDECIMATE:", v_report["mpdecimate"])
    print("MPDECIMATE_NON_HOLD:", mpdec_non_hold)
    print("CONTINUITY:", v_report["temporal_continuity"])
    print("MOTION:", v_report["motion"])
    print("BLACKDETECT:", b_report)
    print("STILLS:", {k: (v["width"], v["height"], v["passed"], v["debug_colors"]) for k, v in still_reports.items()})
    print("LABELS_PASSED:", [p["passed"] for p in label_proofs])
    print("PICKUP_PROMPTS_COUNT:", sum(len(c["prompts"]) for c in pickup_checks))
    print("OPEN_SPACE:", open_space)
    return 0 if summary["overall_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
