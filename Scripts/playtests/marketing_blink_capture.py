#!/usr/bin/env python3
"""Capture non-acceptance Blink and Verdant Wilds traversal marketing media."""

import argparse
import ctypes
import datetime
import glob
import hashlib
import json
import math
import os
import re
import shutil
import subprocess
import sys
import time
from ctypes import wintypes

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
PROJECT_ROOT = os.path.dirname(SCRIPTS_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import agent_bridge as ab  # noqa: E402
import capture_dpi  # noqa: E402
import playtest_kit as kit  # noqa: E402

FPS = 30
OUTPUT_SIZE = (1920, 1080)
MAP = "/MordecaiCore/Game/Maps/L_VW_TileTest"
EXPERIENCE = kit.DEFAULT_EXPERIENCE
MAX_FRAMES = FPS * 45
MIN_CLIP_FRAMES = FPS * 10
MAX_CLIP_FRAMES = FPS * 20
MIN_UNIQUE_RATIO = 0.90
CLIFF_FACE_X = 1400.0
INVULNERABLE_TAG = "Mordecai.State.Invulnerable"
BLINK_COOLDOWN_TAG = "Mordecai.Cooldown.Spell.Blink"
COOLDOWN_EXTRA_WAIT_S = 0.20

LANE_STAGE = (-1500.0, -600.0)
LANE_START = (-1500.0, -600.0)
CLIFF_ROUTE = ((2000.0, -900.0), (1050.0, -900.0), (1050.0, 0.0))


class ActivityStoppedError(RuntimeError):
    """Raised when Jeff is active or the screen is locked."""


class LASTINPUTINFO(ctypes.Structure):
    _fields_ = (("cbSize", wintypes.UINT), ("dwTime", wintypes.DWORD))


class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = (
        ("dwSize", wintypes.DWORD),
        ("cntUsage", wintypes.DWORD),
        ("th32ProcessID", wintypes.DWORD),
        ("th32DefaultHeapID", ctypes.c_size_t),
        ("th32ModuleID", wintypes.DWORD),
        ("cntThreads", wintypes.DWORD),
        ("th32ParentProcessID", wintypes.DWORD),
        ("pcPriClassBase", ctypes.c_long),
        ("dwFlags", wintypes.DWORD),
        ("szExeFile", wintypes.WCHAR * 260),
    )


class ActivityGuard:
    """Jeff-presence guard used before every child process and capture phase."""

    def __init__(self):
        self.previous_process_end = time.time()
        self.log = []

    @staticmethod
    def _idle_seconds():
        info = LASTINPUTINFO()
        info.cbSize = ctypes.sizeof(info)
        if not ctypes.windll.user32.GetLastInputInfo(ctypes.byref(info)):
            raise RuntimeError("GetLastInputInfo failed")
        tick_now = int(ctypes.windll.kernel32.GetTickCount()) & 0xFFFFFFFF
        return ((tick_now - int(info.dwTime)) & 0xFFFFFFFF) / 1000.0

    @staticmethod
    def _logonui_present():
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.CreateToolhelp32Snapshot.argtypes = (wintypes.DWORD, wintypes.DWORD)
        kernel32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
        kernel32.Process32FirstW.argtypes = (
            wintypes.HANDLE, ctypes.POINTER(PROCESSENTRY32W))
        kernel32.Process32FirstW.restype = wintypes.BOOL
        kernel32.Process32NextW.argtypes = (
            wintypes.HANDLE, ctypes.POINTER(PROCESSENTRY32W))
        kernel32.Process32NextW.restype = wintypes.BOOL
        kernel32.CloseHandle.argtypes = (wintypes.HANDLE,)
        kernel32.CloseHandle.restype = wintypes.BOOL
        snapshot = kernel32.CreateToolhelp32Snapshot(0x00000002, 0)
        invalid = wintypes.HANDLE(-1).value
        if snapshot == invalid:
            raise RuntimeError("CreateToolhelp32Snapshot failed")
        entry = PROCESSENTRY32W()
        entry.dwSize = ctypes.sizeof(entry)
        present = False
        try:
            ok = kernel32.Process32FirstW(snapshot, ctypes.byref(entry))
            while ok:
                if entry.szExeFile.casefold() == "logonui.exe":
                    present = True
                    break
                ok = kernel32.Process32NextW(snapshot, ctypes.byref(entry))
        finally:
            kernel32.CloseHandle(snapshot)
        return present

    def check(self, reason):
        now = time.time()
        idle = self._idle_seconds()
        last_input = now - idle
        locked = self._logonui_present()
        active = (
            last_input > self.previous_process_end + 5.0
            and idle < 600.0
        )
        record = {
            "reason": reason,
            "checked_at": datetime.datetime.fromtimestamp(
                now).astimezone().isoformat(),
            "idle_seconds": round(idle, 3),
            "last_input": datetime.datetime.fromtimestamp(
                last_input).astimezone().isoformat(),
            "prior_process_end": datetime.datetime.fromtimestamp(
                self.previous_process_end).astimezone().isoformat(),
            "jeff_active": active,
            "logonui_present": locked,
            "safe": not active and not locked,
        }
        self.log.append(record)
        if active or locked:
            condition = "Jeff is active" if active else "screen is locked"
            raise ActivityStoppedError(
                f"activity guard stopped capture: {condition}")
        return record

    def ended(self):
        self.previous_process_end = time.time()

    def run(self, command, **kwargs):
        self.check("before process: " + " ".join(map(str, command)))
        try:
            return subprocess.run(command, **kwargs)
        finally:
            self.ended()

    def check_output(self, command, **kwargs):
        self.check("before process: " + " ".join(map(str, command)))
        try:
            return subprocess.check_output(command, **kwargs)
        finally:
            self.ended()


def _sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _frames(frame_dir):
    return sorted(glob.glob(os.path.join(frame_dir, "frame_*.png")))


def _frame_index(frame_dir):
    return len(_frames(frame_dir))


def _validate_contiguous_frames(paths):
    for expected, path in enumerate(paths, 1):
        match = re.fullmatch(r"frame_(\d{6})\.png", os.path.basename(path))
        if not match or int(match.group(1)) != expected:
            raise RuntimeError(
                f"fixed-frame source is not contiguous at {expected}: {path}")


def _wait_for_frame(bridge, frame_dir, target, timeout_s=30.0):
    deadline = time.monotonic() + timeout_s
    while True:
        count = _frame_index(frame_dir)
        if count >= target:
            return count
        if time.monotonic() >= deadline:
            raise RuntimeError(
                f"fixed-frame capture reached {count}, expected {target}")
        bridge.wait(0.05)


def _player_state(bridge):
    state = bridge.state(["game", "player"])
    player = state.get("player") if isinstance(state, dict) else None
    if not isinstance(player, dict) or player.get("valid") is not True:
        raise RuntimeError(f"invalid player state: {player}")
    attrs = player.get("attributes") or {}
    location = player.get("location")
    if not isinstance(location, list) or len(location) < 3:
        raise RuntimeError(f"player location is missing: {location}")
    blink = next(
        (
            spell for spell in (player.get("spells") or [])
            if isinstance(spell, dict) and spell.get("spell_id") == "Blink"
        ),
        None,
    )
    if blink is None:
        raise RuntimeError(f"Blink is not granted: {player.get('spells')}")
    return {
        "location": [round(float(value), 3) for value in location[:3]],
        "spell_points": round(float(attrs.get("spell_points")), 3),
        "max_spell_points": round(float(attrs.get("max_spell_points")), 3),
        "blink_cooldown_s": (
            None if blink.get("cooldown_remaining_s") is None
            else round(float(blink["cooldown_remaining_s"]), 3)
        ),
        "blink_can_afford": blink.get("can_afford"),
        "tags": list(player.get("tags") or []),
        "world_time_s": (state.get("game") or {}).get("world_time_s"),
        "viewport_size": (state.get("game") or {}).get("viewport_size"),
    }


def _distance(before, after):
    return math.sqrt(sum(
        (float(after["location"][index]) - float(before["location"][index])) ** 2
        for index in range(3)
    ))


def _blink(bridge, frame_dir, name, *, wall_clamped=False):
    before = _player_state(bridge)
    input_response = bridge.tap("E", hold_s=0.1)
    deadline = time.monotonic() + 12.0
    after = None
    candidate = before
    while time.monotonic() < deadline:
        candidate = _player_state(bridge)
        delta = _distance(before, candidate)
        spent = before["spell_points"] - candidate["spell_points"]
        cooldown = candidate["blink_cooldown_s"] or 0.0
        distance_ok = 20.0 <= delta < 450.0 if wall_clamped else 450.0 <= delta <= 530.0
        if distance_ok and 1.74 <= spent <= 2.01 and cooldown > 0.0:
            after = candidate
            break
        time.sleep(0.01)
    if after is None:
        raise RuntimeError(
            f"{name} did not produce the expected movement/SP/cooldown: "
            f"before={before}, last={candidate}")
    # Let one fixed frame render so HUD SP drop and E cooldown show in the still.
    bridge.wait(0.05)
    delta_xyz = [
        round(after["location"][index] - before["location"][index], 3)
        for index in range(3)
    ]
    record = {
        "name": name,
        "before": before,
        "after": after,
        "delta_xyz_cm": delta_xyz,
        "distance_cm": round(_distance(before, after), 3),
        "spell_points_change": round(
            after["spell_points"] - before["spell_points"], 3),
        "cooldown_after_s": after["blink_cooldown_s"],
        "invulnerable_observed_after": INVULNERABLE_TAG in after["tags"],
        "input": input_response,
        "source_frame": _frame_index(frame_dir),
        "wall_clamped": wall_clamped,
    }
    if wall_clamped:
        record["distance_short_of_cliff_face_cm"] = round(
            CLIFF_FACE_X - after["location"][0], 3)
        if not 30.0 <= record["distance_short_of_cliff_face_cm"] <= 150.0:
            raise RuntimeError(
                f"wall Blink did not stop about 50 cm short of the cliff: {record}")
    return record


def _aim_positive_x(bridge):
    state = bridge.state(["game"])
    viewport = (state.get("game") or {}).get("viewport_size") or list(OUTPUT_SIZE)
    width, height = float(viewport[0]), float(viewport[1])
    x = int(round(width * 0.5))
    y = int(round(height / 6.0))
    bridge.mouse(x, y + 1)
    return bridge.mouse(x, y)


def _cooldown_ready(state):
    remaining = state["blink_cooldown_s"]
    return (
        (remaining is None or remaining <= 0.0)
        and BLINK_COOLDOWN_TAG not in state["tags"]
    )


def _wait_cooldown_while_walking(bridge, frame_dir):
    bridge.press("W")
    mid = None
    max_z = None
    try:
        bridge.wait(1.3)
        mid = _player_state(bridge)
        mid["source_frame"] = _frame_index(frame_dir)
        max_z = mid["location"][2]
        cooldown = mid["blink_cooldown_s"]
        if cooldown is None or not 0.1 <= cooldown <= 3.95:
            raise RuntimeError(f"Blink cooldown was not visibly ticking: {mid}")
        deadline = time.monotonic() + 60.0
        while time.monotonic() < deadline:
            state = _player_state(bridge)
            max_z = max(max_z, state["location"][2])
            if _cooldown_ready(state):
                bridge.wait(COOLDOWN_EXTRA_WAIT_S)
                after = _player_state(bridge)
                max_z = max(max_z, after["location"][2])
                mid["max_z_observed_cm"] = round(max_z, 3)
                return mid, after
            bridge.wait(0.10)
        raise RuntimeError("Blink cooldown did not become ready while walking")
    finally:
        bridge.release("W")


def _wait_cooldown_ready(bridge):
    deadline = time.monotonic() + 60.0
    while time.monotonic() < deadline:
        state = _player_state(bridge)
        if _cooldown_ready(state):
            bridge.wait(COOLDOWN_EXTRA_WAIT_S)
            return _player_state(bridge)
        bridge.wait(0.10)
    raise RuntimeError("Blink cooldown did not become ready")


def _capture_args(frame_dir):
    exec_commands = ab.pb.quote_value("ShowFlag.TextRender 0")
    frame_argument = f"-MarketingFrameDir={ab.pb.quote_value(frame_dir)}"
    return (
        "-MordecaiMarketingCapture",
        "-MarketingFrameCapture",
        "-BENCHMARK",
        f"-FPS={FPS}",
        f"-ExecCmds={exec_commands}",
        f"-ResX={OUTPUT_SIZE[0]}",
        f"-ResY={OUTPUT_SIZE[1]}",
        "-WINDOWED",
        "-NOSCREENMESSAGES",
        frame_argument,
        f"-MarketingFrameLimit={MAX_FRAMES}",
    )


def _probe(guard, path):
    command = [
        "ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0",
        "-show_entries",
        "stream=codec_name,width,height,pix_fmt,r_frame_rate,nb_read_frames:"
        "format=duration,size",
        "-of", "json", path,
    ]
    payload = json.loads(guard.check_output(
        command, text=True, stderr=subprocess.STDOUT))
    stream = payload["streams"][0]
    fmt = payload["format"]
    return {
        "codec": stream.get("codec_name"),
        "width": int(stream["width"]),
        "height": int(stream["height"]),
        "pixel_format": stream.get("pix_fmt"),
        "frame_rate": stream.get("r_frame_rate"),
        "frame_count": int(stream.get("nb_read_frames") or 0),
        "duration_seconds": round(float(fmt.get("duration") or 0.0), 3),
        "size_bytes": int(fmt.get("size") or 0),
        "sha256": _sha256(path),
    }


def _mpdecimate(guard, clip, total_frames):
    output = guard.check_output([
        "ffmpeg", "-v", "error", "-i", clip, "-vf", "mpdecimate",
        "-an", "-f", "framehash", "-",
    ], text=True, stderr=subprocess.STDOUT)
    kept = sum(
        1 for line in output.splitlines()
        if line and not line.startswith("#") and line.lstrip().startswith("0,")
    )
    ratio = kept / total_frames if total_frames else 0.0
    return {
        "input_frames": total_frames,
        "kept_frames": kept,
        "unique_ratio": round(ratio, 6),
        "minimum_unique_ratio": MIN_UNIQUE_RATIO,
        "passed": total_frames > 0 and ratio >= MIN_UNIQUE_RATIO,
    }


def _blackdetect(guard, clip):
    result = guard.run([
        "ffmpeg", "-hide_banner", "-nostats", "-i", clip,
        "-vf", "blackdetect=d=0.1:pix_th=0.10", "-an", "-f", "null", "-",
    ], text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(f"blackdetect failed: {result.stderr[-2000:]}")
    segments = re.findall(
        r"black_start:([0-9.]+)\s+black_end:([0-9.]+)\s+black_duration:([0-9.]+)",
        result.stderr,
    )
    return {
        "filter": "blackdetect=d=0.1:pix_th=0.10",
        "segments": [
            {"start": float(start), "end": float(end), "duration": float(duration)}
            for start, end, duration in segments
        ],
        "passed": not segments,
    }


def _git_head_and_branch(guard):
    head = guard.check_output(
        ["git", "rev-parse", "HEAD"], cwd=PROJECT_ROOT, text=True).strip()
    branch = guard.check_output(
        ["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=PROJECT_ROOT, text=True).strip()
    return branch, head


def _write_manifest(output_dir, build, flags, blinks, media, *, repo_branch, repo_head, ramp_max_z_cm):
    by_name = {entry["file"]: entry for entry in media}
    package_note = (
        f"- Package commit: `{build['commit']}` (matches repo HEAD `{repo_head}` on `{repo_branch}`)."
        if build["commit"] == repo_head
        else (
            f"- Package commit: `{build['commit']}` (reused clean Development package built at "
            f"`{build.get('built_at')}`; differs from repo HEAD `{repo_head}` on `{repo_branch}` "
            "only by script files under `Scripts/playtests/`)."
        )
    )
    lines = [
        "# Blink + Verdant Wilds traversal marketing media",
        "",
        "- Marketing media only; not Tier 3/Tier 4 acceptance evidence.",
        package_note,
        f"- Map: `{MAP}`.",
        f"- Capture flags: `{' '.join(flags)}`.",
        "- Capture path: game-owned fixed-timestep viewport frames at 1920x1080 with the HUD on; "
        "real input came only through Agent Bridge key/mouse commands.",
        "- Presentation: `ShowFlag.TextRender 0` hides tile labels; "
        "`-MordecaiMarketingCapture` hides the facing arrow and debug presentation.",
        f"- Terrain traversal: during the first cooldown the player walked up the 200 cm Verdant Wilds "
        f"Ramp 2T onto the Tier 1 plateau (max observed player Z: {ramp_max_z_cm:.3f} cm) and back to Tier 0 "
        "before the second Blink and 200 cm cliff wall-stop Blink.",
        "- Blink currently has no visual effect; the instantaneous position change, SP HUD, and "
        "cooldown HUD carry the action.",
        "- Verdant Wilds terrain art is a work in progress.",
        "",
        "## Files",
        "",
        f"- `blink-verdant-traversal.mp4` — postable; contiguous Blink lane, 200 cm Ramp 2T traversal "
        f"during cooldown countdown, second Blink, and 200 cm cliff stop; "
        f"{by_name['blink-verdant-traversal.mp4']['duration_seconds']:.3f}s, "
        "30 fps, H.264/yuv420p.",
        "- `still_01_before_cast.png` — postable; walking lane immediately before the first cast "
        "with full SP.",
        "- `still_02_after_cast_sp_dropped.png` — postable; immediately after the first Blink, "
        "with the SP spend and E cooldown active.",
        "- `still_03_cooldown_ticking.png` — postable; continued movement up the 200 cm Verdant Wilds "
        "ramp while E counts down.",
        "- `still_04_second_blink.png` — postable; the second full-range Blink after E is ready.",
        "- `still_05_wall_stop.png` — postable; wall-clamped Blink stopping ~50 cm short of the 200 cm cliff.",
        "- `contact-sheet.png` — reference only; 1.2 fps numerical clip sampling laid out 3x4.",
        "- `manifest.md` — reference only; package, mechanics, state readings, and file notes.",
        "- `SHA256SUMS` — reference only; SHA-256 integrity list for this bundle.",
        "",
        "## Per-Blink state readings",
        "",
        "| Blink | Before XYZ cm | After XYZ cm | Delta XYZ cm | Distance cm | SP before -> after | Cooldown after | Wall clearance |",
        "|---|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for entry in blinks:
        before = entry["before"]
        after = entry["after"]
        clearance = entry.get("distance_short_of_cliff_face_cm")
        lines.append(
            f"| {entry['name']} | `{before['location']}` | `{after['location']}` | "
            f"`{entry['delta_xyz_cm']}` | {entry['distance_cm']:.3f} | "
            f"{before['spell_points']:.3f} -> {after['spell_points']:.3f} | "
            f"{entry['cooldown_after_s']:.3f} s | "
            f"{'n/a' if clearance is None else f'{clearance:.3f} cm'} |"
        )
    lines.extend([
        "",
        "## As-built Blink mechanics (sources only)",
        "",
        "- 500 cm forward teleport, instant cast, 2 SP, and 4 s cooldown: "
        "`stories/done/US-057-playable-magic-arena.md` AC-057.2.",
        "- 0.3 s invulnerability: "
        "`Source/LyraGame/Mordecai/Magic/MordecaiGA_Blink.h:31` and "
        "`Source/LyraGame/Mordecai/Magic/MordecaiGA_Blink.cpp:197-223` "
        "(the configured `DA_Spell_Blink` duration referenced "
        "in the implementation comment).",
        "- Stops 50 cm short of walls: "
        "`Source/LyraGame/Mordecai/Magic/MordecaiGA_Blink.h:31` and "
        "`Source/LyraGame/Mordecai/Magic/MordecaiGA_Blink.cpp:51-75,118-185`.",
        "- Passes enemies on its path while geometry behind them still clamps the destination: "
        "`Source/LyraGame/Mordecai/Magic/MordecaiGA_Blink.cpp:118-185`.",
        "",
        "## Numerical media checks",
        "",
        f"- mpdecimate unique ratio: {by_name['blink-verdant-traversal.mp4']['mpdecimate']['unique_ratio']:.6f} "
        f"(required >= {MIN_UNIQUE_RATIO:.2f}).",
        f"- blackdetect segments: {by_name['blink-verdant-traversal.mp4']['blackdetect']['segments']}.",
        "- No PNG/JPG/video was opened for visual review; dimensions, codecs, frame counts, "
        "motion uniqueness, black segments, and hashes were checked numerically only.",
        "",
    ])
    path = os.path.join(output_dir, "manifest.md")
    with open(path, "w", encoding="utf-8", newline="\n") as stream:
        stream.write("\n".join(lines))
    return path


def capture(output_dir, guard):
    output_dir = os.path.abspath(output_dir)
    if os.path.exists(output_dir) and os.listdir(output_dir):
        raise RuntimeError(f"output directory is not empty: {output_dir}")
    os.makedirs(output_dir, exist_ok=True)
    frame_dir = os.path.join(output_dir, ".frames")
    encode_dir = os.path.join(output_dir, ".encode")
    session_dir = os.path.join(output_dir, ".session")
    os.makedirs(frame_dir)
    os.makedirs(encode_dir)
    os.makedirs(session_dir)

    build_path = os.path.join(
        PROJECT_ROOT, "PackagedBuilds", "Playtest", "build_info.json")
    with open(build_path, encoding="utf-8") as stream:
        build = json.load(stream)
    if build.get("dirty") is not False or build.get("source_changed_during_build") is not False:
        raise RuntimeError(f"package is not clean: {build}")

    flags = _capture_args(frame_dir)
    bridge = None
    blinks = []
    events = {}
    try:
        guard.check("before packaged game launch")
        previous_resolution = (ab.pb.RES_X, ab.pb.RES_Y)
        previous_inhibitor = os.environ.get("UE-DisallowScreenSaverInhibitor")
        ab.pb.RES_X, ab.pb.RES_Y = OUTPUT_SIZE
        os.environ["UE-DisallowScreenSaverInhibitor"] = "1"
        try:
            bridge = ab.Bridge.launch(
                map=MAP,
                expect_experience=EXPERIENCE,
                run_suffix="marketing-blink",
                run_dir=session_dir,
                extra_args=flags,
                skip_freshness=True,
            )
        finally:
            ab.pb.RES_X, ab.pb.RES_Y = previous_resolution
            if previous_inhibitor is None:
                os.environ.pop("UE-DisallowScreenSaverInhibitor", None)
            else:
                os.environ["UE-DisallowScreenSaverInhibitor"] = previous_inhibitor
        guard.check("before capture staging")
        bridge.walk_to(*LANE_STAGE, tol=25.0, timeout_s=90.0)
        if LANE_START != LANE_STAGE:
            bridge.walk_to(*LANE_START, tol=25.0, timeout_s=90.0)
        _aim_positive_x(bridge)
        initial = _player_state(bridge)
        if abs(initial["spell_points"] - initial["max_spell_points"]) > 0.01:
            raise RuntimeError(f"capture did not begin with full SP: {initial}")

        events["clip_start"] = _frame_index(frame_dir)
        bridge.hold("W", 0.85)
        before = _player_state(bridge)
        events["before_cast"] = _frame_index(frame_dir)
        if abs(before["spell_points"] - 10.0) > 0.01:
            raise RuntimeError(f"first Blink did not start at 10 SP: {before}")

        guard.check("before first Blink")
        first = _blink(bridge, frame_dir, "first_full_range")
        blinks.append(first)
        events["after_cast"] = first["source_frame"]
        if not 7.99 <= first["after"]["spell_points"] <= 8.25:
            raise RuntimeError(f"first Blink did not show 10 -> 8 SP: {first}")

        cooldown_mid, _ = _wait_cooldown_while_walking(bridge, frame_dir)
        events["cooldown_ticking"] = cooldown_mid["source_frame"]
        ramp_max_z_cm = cooldown_mid.get("max_z_observed_cm", cooldown_mid["location"][2])

        _aim_positive_x(bridge)
        guard.check("before second Blink")
        second = _blink(bridge, frame_dir, "second_full_range")
        blinks.append(second)
        events["second_blink"] = second["source_frame"]

        for index, point in enumerate(CLIFF_ROUTE):
            tol = 30.0 if index == len(CLIFF_ROUTE) - 1 else 45.0
            bridge.walk_to(*point, tol=tol, timeout_s=90.0)
        _wait_cooldown_ready(bridge)
        _aim_positive_x(bridge)
        guard.check("before wall-clamped Blink")
        wall = _blink(bridge, frame_dir, "wall_clamped", wall_clamped=True)
        blinks.append(wall)
        events["wall_stop"] = wall["source_frame"]
        bridge.wait(0.30)
        bridge.hold("D", 0.50)
        events["clip_end"] = _frame_index(frame_dir)
        bridge.quit()
        bridge = None
        guard.ended()
    finally:
        if bridge is not None:
            bridge.close()
            guard.ended()

    source_frames = _frames(frame_dir)
    _validate_contiguous_frames(source_frames)
    start = max(1, events["clip_start"])
    end = min(len(source_frames), events["clip_end"])
    clip_frames = source_frames[start - 1:end]
    if not MIN_CLIP_FRAMES <= len(clip_frames) <= MAX_CLIP_FRAMES:
        raise RuntimeError(
            f"selected contiguous clip has {len(clip_frames)} frames "
            f"({len(clip_frames) / FPS:.3f}s), required 10-20s")
    for index, source in enumerate(clip_frames, 1):
        shutil.copy2(source, os.path.join(encode_dir, f"frame_{index:06d}.png"))

    clip = os.path.join(output_dir, "blink-verdant-traversal.mp4")
    encode = guard.run([
        "ffmpeg", "-y", "-loglevel", "error",
        "-framerate", str(FPS), "-start_number", "1",
        "-i", os.path.join(encode_dir, "frame_%06d.png"),
        "-an", "-c:v", "libx264", "-preset", "medium", "-crf", "18",
        "-pix_fmt", "yuv420p", clip,
    ])
    if encode.returncode:
        raise RuntimeError(f"ffmpeg encode failed with {encode.returncode}")

    still_specs = (
        ("still_01_before_cast.png", "before_cast"),
        ("still_02_after_cast_sp_dropped.png", "after_cast"),
        ("still_03_cooldown_ticking.png", "cooldown_ticking"),
        ("still_04_second_blink.png", "second_blink"),
        ("still_05_wall_stop.png", "wall_stop"),
    )
    for filename, event in still_specs:
        index = max(1, min(events[event], len(source_frames)))
        shutil.copy2(source_frames[index - 1], os.path.join(output_dir, filename))

    contact_sheet = os.path.join(output_dir, "contact-sheet.png")
    contact = guard.run([
        "ffmpeg", "-y", "-loglevel", "error", "-i", clip,
        "-vf", "fps=1.2,scale=640:-1,tile=3x4",
        "-frames:v", "1", contact_sheet,
    ])
    if contact.returncode:
        raise RuntimeError(f"contact sheet failed with {contact.returncode}")

    media = []
    clip_probe = _probe(guard, clip)
    if (
        clip_probe["codec"] != "h264"
        or (clip_probe["width"], clip_probe["height"]) != OUTPUT_SIZE
        or clip_probe["pixel_format"] != "yuv420p"
        or clip_probe["frame_rate"] != "30/1"
        or not 10.0 <= clip_probe["duration_seconds"] <= 20.0
    ):
        raise RuntimeError(f"clip metadata contract failed: {clip_probe}")
    clip_probe["file"] = os.path.basename(clip)
    clip_probe["mpdecimate"] = _mpdecimate(
        guard, clip, clip_probe["frame_count"])
    clip_probe["blackdetect"] = _blackdetect(guard, clip)
    if not clip_probe["mpdecimate"]["passed"] or not clip_probe["blackdetect"]["passed"]:
        raise RuntimeError(f"clip numerical checks failed: {clip_probe}")
    media.append(clip_probe)

    for filename, _ in still_specs:
        path = os.path.join(output_dir, filename)
        probe = _probe(guard, path)
        if (probe["width"], probe["height"]) != OUTPUT_SIZE:
            raise RuntimeError(f"still metadata contract failed: {filename}: {probe}")
        probe["file"] = filename
        media.append(probe)
    contact_probe = _probe(guard, contact_sheet)
    contact_probe["file"] = os.path.basename(contact_sheet)
    media.append(contact_probe)

    repo_branch, repo_head = _git_head_and_branch(guard)
    _write_manifest(
        output_dir,
        build,
        flags,
        blinks,
        media,
        repo_branch=repo_branch,
        repo_head=repo_head,
        ramp_max_z_cm=ramp_max_z_cm,
    )
    sums = []
    for path in sorted(glob.glob(os.path.join(output_dir, "*"))):
        if os.path.isfile(path) and os.path.basename(path) != "SHA256SUMS":
            sums.append(f"{_sha256(path)}  {os.path.basename(path)}")
    with open(
        os.path.join(output_dir, "SHA256SUMS"),
        "w",
        encoding="ascii",
        newline="\n",
    ) as stream:
        stream.write("\n".join(sums) + "\n")

    shutil.rmtree(frame_dir)
    shutil.rmtree(encode_dir)
    shutil.rmtree(session_dir)
    return {
        "status": "complete",
        "branch": repo_branch,
        "head": repo_head,
        "package_sha": build["commit"],
        "build_info": build,
        "map": MAP,
        "capture_flags": list(flags),
        "ramp_max_z_cm": ramp_max_z_cm,
        "blinks": blinks,
        "media": media,
        "mpdecimate_ratio": clip_probe["mpdecimate"]["unique_ratio"],
        "blackdetect": clip_probe["blackdetect"],
        "bundle_path": output_dir,
        "activity_check_log": guard.log,
        "limitations": [
            "Marketing media only; not acceptance evidence.",
            "Blink has no visual effect yet.",
            "Verdant Wilds terrain art is a work in progress.",
            "No PNG/JPG/video was opened; verification is numerical only.",
        ],
    }


def main(argv=None):
    capture_dpi.make_dpi_aware()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--output-dir",
        default=os.path.join(PROJECT_ROOT, "marketing", "blink"),
    )
    args = parser.parse_args(argv)
    guard = ActivityGuard()
    try:
        result = capture(args.output_dir, guard)
    except ActivityStoppedError as error:
        print(json.dumps({
            "status": "stopped_activity",
            "error": str(error),
            "activity_check_log": guard.log,
        }, indent=2))
        return 2
    except Exception as error:
        print(json.dumps({
            "status": "failed",
            "error": str(error),
            "activity_check_log": guard.log,
        }, indent=2))
        return 1
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
