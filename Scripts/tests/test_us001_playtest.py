"""Tests for Scripts/playtests/us001_movement.py against tests/fake_bridge.py.

The fake world models MovementTestMap (fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP]: open floor, boundary
walls at +-2000, the jump step, no pickups, no enemies), the map the script launches.
These prove the playtest's logic and reporting only; they say nothing about the real game.
Nothing here launches the real game.  Run: py Scripts/run_python_tests.py -k Us001
"""

import importlib.util
import io
import json
import math
import os
import re
import sys
import tempfile
import time
import unittest
from unittest import mock

from PIL import Image

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import agent_bridge as ab  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_kit as kit  # noqa: E402
from tests import fake_bridge as fb  # noqa: E402

PLAYTEST = os.path.join(SCRIPTS, "playtests", "us001_movement.py")
STORY_FILE = os.path.join(os.path.dirname(SCRIPTS), "stories", "done",
                          "US-001-project-foundation.md")
TOKEN = "us001-token"
INPUT_AND_READ_CMDS = {"ping", "state", "key", "axis", "mouse", "click", "screenshot",
                       "wait_until", "wait", "quit"}
KNOWN_FAILS = []
FIXED_BY_US083 = ["sprint_shift", "jump_space"]


def load_playtest():
    spec = importlib.util.spec_from_file_location("us001_movement", PLAYTEST)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


us001 = load_playtest()


# ---------------------------------------------------------------------------
# Fake worlds
# ---------------------------------------------------------------------------
class UnboundWorld(fb.FakeWorld):
    """The shared fake plus the combat HUD's bar widgets the real game shows (the shared fake
    lists only WBP_CombatHUD_C and the pickup prompt).  Everything else is the game after the
    US-097 stick-key fix but before US-083: sprint/jump unbound and facing pinned to +X."""

    def __init__(self, **kw):
        kw.setdefault("stick_moves", True)
        super().__init__(**kw)

    def _s_widgets(self):
        out = super()._s_widgets()
        for cls in ("MordecaiHealthBarWidget", "MordecaiStaminaBarWidget",
                    "MordecaiPostureBarWidget", "MordecaiSpellPointsBarWidget"):
            out.append({"class": cls, "name": cls + "_0", "rect": [20, 20, 300, 24],
                        "texts": [], "buttons": []})
        return out

    def _s_player(self):
        out = super()._s_player()
        if out.get("valid"):
            out["facing_arrow"] = {
                "hidden_in_game": False, "visible": True, "registered": True,
                "owner_hidden": False, "scene_proxy_present": True,
                "was_recently_rendered": True, "arrow_length": 80.0, "arrow_size": 1.5,
                "only_owner_see": False, "owner_no_see": False,
                "forward": [1.0, 0.0, 0.0], "pawn_forward": [1.0, 0.0, 0.0],
                "forward_alignment": 1.0,
            }
        return out


class HudWorld(UnboundWorld):
    """Today's game (US-083): LeftShift toggles sprint (x1.5) and SpaceBar jumps
    (movement_mode Falling for 0.6 s).  L3 toggles sprint and the left stick moves after
    US-097; mouse and right-stick aim turn the pawn after US-098."""

    SPRINT_MULT = 1.5
    SPRINT_MOVEMENT_THRESHOLD_RATIO = 0.1
    SPRINT_STATIONARY_AUTO_CLEAR_S = 0.25
    SPRINT_TOGGLE_GRACE_S = 1.0
    JUMP_S = 0.6
    SPRINT_KEYS = ("LeftShift", "Gamepad_LeftThumbstick")
    STICKY_SPRINT = False   # True: a second tap does not end the sprint
    DROP_FIRST_SPRINT_TAP = False  # True: the first sprint tap is lost

    def __init__(self, **kw):
        super().__init__(**kw)
        self.base_speed = self.speed
        self.sprinting = False
        self.sprint_toggled_at = None
        self.sprint_moved = False
        self.sprint_stationary_since = None
        self.jump_until = -1.0
        self.sprint_taps = 0
        self.yaw = 0.0
        self.last_input_type = "MouseAndKeyboard"

    def _on_key_pressed(self, key):
        super()._on_key_pressed(key)
        if not self.ready or self.menu_open or self.is_dead:
            return
        if key in self.SPRINT_KEYS:
            self.sprint_taps += 1
            if self.DROP_FIRST_SPRINT_TAP and self.sprint_taps == 1:
                return
            self._set_sprinting(True if self.STICKY_SPRINT else not self.sprinting)
        elif key == "SpaceBar":
            self.jump_until = self.real_time() + self.JUMP_S

    def _set_sprinting(self, enabled):
        self.sprinting = bool(enabled)
        self.speed = self.base_speed * (self.SPRINT_MULT if self.sprinting else 1.0)
        if self.sprinting:
            self.sprint_toggled_at = self.real_time()
            self.sprint_moved = False
            self.sprint_stationary_since = None
        else:
            self.sprint_toggled_at = None
            self.sprint_moved = False
            self.sprint_stationary_since = None

    def _s_player(self):
        out = super()._s_player()
        if out.get("valid") and self.real_time() < self.jump_until:
            out["movement_mode"] = "Falling"
        if out.get("valid"):
            if self.sprinting:
                out["tags"].append("Mordecai.State.Sprinting")
            out["rotation"] = [0.0, round(self.yaw, 2), 0.0]
            radians = math.radians(self.yaw)
            forward = [round(math.cos(radians), 4), round(math.sin(radians), 4), 0.0]
            out["facing_arrow"].update({
                "hidden_in_game": False, "visible": True,
                "forward": forward, "pawn_forward": forward, "forward_alignment": 1.0,
            })
        return out

    def move_cursor(self, x, y):
        with self.lock:
            super().move_cursor(x, y)
            self.last_input_type = "MouseAndKeyboard"
            wx, wy = (fb.VIEWPORT_H / 2.0) - y, x - (fb.VIEWPORT_W / 2.0)
            if math.hypot(wx, wy) > 1:
                self.yaw = math.degrees(math.atan2(wy, wx))

    def set_axis(self, conn_id, key, value):
        super().set_axis(conn_id, key, value)
        if value and key.startswith("Gamepad_"):
            self.last_input_type = "Gamepad"

    def _s_focus(self):
        out = super()._s_focus()
        out["input_type"] = self.last_input_type
        out["mouse_cursor_shown"] = self.last_input_type == "MouseAndKeyboard"
        return out

    def tick(self, dt):
        with self.lock:
            held = self._held_union()
            rx, ry = held.get("Gamepad_RightX", 0.0), held.get("Gamepad_RightY", 0.0)
            if math.hypot(rx, ry) > 0.25:
                self.yaw = math.degrees(math.atan2(rx, ry))
        super().tick(dt)
        if not self.sprinting:
            return
        now = self.real_time()
        moving = math.hypot(*self.vel) > self.base_speed * self.SPRINT_MOVEMENT_THRESHOLD_RATIO
        if moving:
            self.sprint_moved = True
            self.sprint_stationary_since = None
            return
        grace_expired = (
            self.sprint_toggled_at is not None
            and now - self.sprint_toggled_at >= self.SPRINT_TOGGLE_GRACE_S
        )
        if not self.sprint_moved and not grace_expired:
            return
        if self.sprint_stationary_since is None:
            self.sprint_stationary_since = now
        elif now - self.sprint_stationary_since >= self.SPRINT_STATIONARY_AUTO_CLEAR_S:
            self._set_sprinting(False)


class StickySprintWorld(HudWorld):
    """LeftShift starts the sprint, but tapping it again does not end it."""

    STICKY_SPRINT = True


class DroppedSprintTapWorld(HudWorld):
    """The first LeftShift tap is lost, so the second one starts the sprint."""

    DROP_FIRST_SPRINT_TAP = True


class AutoClearBeforeToggleOffWorld(HudWorld):
    """Reproduces sweep load ordering: sprint clears after W, before the scripted off tap."""

    def __init__(self, **kw):
        super().__init__(**kw)
        self.forced_auto_clear = False

    def _s_player(self):
        if (self.sprinting and self.sprint_moved and math.hypot(*self.vel) < 1
                and not self.forced_auto_clear):
            self.forced_auto_clear = True
            self._set_sprinting(False)
        return super()._s_player()


class DelayedAutoClearObservationWorld(HudWorld):
    """Records that the stop threshold and sprint tag were observed together."""

    def __init__(self, **kw):
        super().__init__(**kw)
        self.stop_threshold_observed = False

    def state(self, sections=None, radius=1500.0, include_all_actors=False):
        names = list(sections or fb.SECTIONS)
        result = super().state(names, radius, include_all_actors)
        player = result.get("player") or {}
        if ("player" in names and "game" in names
                and player.get("speed", float("inf")) <= us001.SPRINT_STOP_SPEED
                and us001.SPRINT_TAG in (player.get("tags") or [])):
            self.stop_threshold_observed = True
        return result


class SplitReadAutoClearRaceWorld(HudWorld):
    """The sprint clears between a player-only stop read and a later player+game snapshot."""

    def __init__(self, **kw):
        super().__init__(**kw)
        self.player_only_stop_read = False

    def _set_sprinting(self, enabled):
        super()._set_sprinting(enabled)
        if enabled:
            self.player_only_stop_read = False

    def state(self, sections=None, radius=1500.0, include_all_actors=False):
        names = list(sections or fb.SECTIONS)
        stopped_moved_sprint = self.sprinting and self.sprint_moved and math.hypot(*self.vel) < 1
        if stopped_moved_sprint and names == ["player"]:
            self.player_only_stop_read = True
        elif stopped_moved_sprint and "game" in names and self.player_only_stop_read:
            self._set_sprinting(False)
        return super().state(names, radius, include_all_actors)


class CoalescedAutoClearWorld(HudWorld):
    """A loaded bridge returns its first stopped snapshot only after the tag has cleared."""

    def __init__(self, **kw):
        super().__init__(**kw)
        self.coalesced_once = False

    def state(self, sections=None, radius=1500.0, include_all_actors=False):
        names = list(sections or fb.SECTIONS)
        coalesced_now = False
        if (not self.coalesced_once and self.sprint_taps == 3 and self.sprint_moved
                and "W" not in self._held_union()
                and "player" in names and "game" in names):
            self.coalesced_once = True
            coalesced_now = True
            self._set_sprinting(False)
        result = super().state(names, radius, include_all_actors)
        if coalesced_now:
            # FakeBridge serializes state and ticking on one lock, so blocking this response cannot
            # advance its game clock. Model a loaded response that contains the valid 0.25 s clear.
            result["game"]["world_time_s"] += self.SPRINT_STATIONARY_AUTO_CLEAR_S
        return result


class InstantCoalescedAutoClearWorld(CoalescedAutoClearWorld):
    """A broken game clears sprint at the stop threshold instead of after 0.25 s."""

    def state(self, sections=None, radius=1500.0, include_all_actors=False):
        names = list(sections or fb.SECTIONS)
        if (not self.coalesced_once and self.sprint_taps == 3 and self.sprint_moved
                and "W" not in self._held_union()
                and "player" in names and "game" in names):
            self.coalesced_once = True
            self._set_sprinting(False)
        return HudWorld.state(self, names, radius, include_all_actors)


class DelayedL3ToggleWorld(HudWorld):
    """The game applies each L3 toggle after the bridge key response under sweep load."""

    def _on_key_pressed(self, key):
        if key != "Gamepad_LeftThumbstick":
            return super()._on_key_pressed(key)
        fb.FakeWorld._on_key_pressed(self, key)
        if not self.ready or self.menu_open or self.is_dead:
            return
        self.sprint_taps += 1
        desired = not self.sprinting
        self.after(0.70, lambda world: world._set_sprinting(desired))


class FixedWorld(HudWorld):
    """Explicit fixed-game alias retained for the focused all-green test."""


class MouseTurnsCameraWorld(HudWorld):
    """A broken camera: the mouse writes the control rotation's yaw."""

    def move_cursor(self, x, y):
        with self.lock:
            super().move_cursor(x, y)
            self.control_yaw = (x - fb.VIEWPORT_W / 2.0) / 10.0


class OffTargetCursorWorld(HudWorld):
    """Slate reports a valid cursor, but it never reaches the requested viewport point."""

    def _s_focus(self):
        out = super()._s_focus()
        out["cursor"] = [700.0, 400.0]
        return out


class NullCursorWorld(HudWorld):
    """A bridge/runtime that cannot report focus.cursor; yaw remains the fallback oracle."""

    def _s_focus(self):
        out = super()._s_focus()
        out["cursor"] = None
        return out


class MissingArrowStateWorld(HudWorld):
    """An old package whose bridge predates player.facing_arrow state."""

    def _s_player(self):
        out = super()._s_player()
        out.pop("facing_arrow", None)
        return out


class HiddenArrowWorld(HudWorld):
    """The N12 regression: the component exists but does not draw in game."""

    def _s_player(self):
        out = super()._s_player()
        out["facing_arrow"].update({
            "hidden_in_game": True, "visible": False, "was_recently_rendered": False,
        })
        return out


class NotRenderedArrowWorld(HudWorld):
    """The flags look right but the component did not draw a frame."""

    def _s_player(self):
        out = super()._s_player()
        out["facing_arrow"]["was_recently_rendered"] = False
        return out


class NoBrakeWorld(HudWorld):
    """Movement with poor braking: after the keys are let go the pawn keeps creeping at 5 % of
    its walk speed for 1.5 s (player.speed stays above 1)."""

    SLIDE_S = 1.5
    SLIDE_FACTOR = 0.05

    def __init__(self, **kw):
        super().__init__(**kw)
        self.slide_until = -1.0
        self.slide_vel = (0.0, 0.0)

    def _move(self, dt):
        was = list(self.vel)
        super()._move(dt)
        now = self.real_time()
        walking = math.hypot(*was) > 0.5 * self.speed  # a key was held last tick (not a slide)
        if self.vel == [0.0, 0.0] and walking:
            self.slide_until = now + self.SLIDE_S
            self.slide_vel = (was[0] * self.SLIDE_FACTOR, was[1] * self.SLIDE_FACTOR)
        if self.vel == [0.0, 0.0] and now < self.slide_until:
            x, y = self.pos[0] + self.slide_vel[0] * dt, self.pos[1] + self.slide_vel[1] * dt
            if not self._blocked(x, y):
                self.pos = [x, y]
                self.vel = list(self.slide_vel)


def read_jsonl(path):
    with open(path, encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


class PlaytestCase(unittest.TestCase):
    """Temp dir, captured logs, and a fake bridge per run."""

    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.tmp = self._tmp.name
        self.addCleanup(self._tmp.cleanup)
        self.log = io.StringIO()
        for module in (us001, ab, pb):
            previous = module.set_log_stream(self.log)
            self.addCleanup(module.set_log_stream, previous)
        patcher = mock.patch.object(ab, "SESSION_FILE", os.path.join(self.tmp, "session.json"))
        patcher.start()
        self.addCleanup(patcher.stop)
        self.run_dir = os.path.join(self.tmp, "run")

    def serve(self, world_class=HudWorld, faults=None, **world_kwargs):
        # MovementTestMap: open floor, boundary walls at +-2000, the jump step, no pickups or
        # enemies (the map us001 launches, so the kit's map check passes)
        for key, value in fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP].items():
            world_kwargs.setdefault(key, value)
        world = world_class(**world_kwargs)
        server = fb.FakeBridgeServer(world, token=TOKEN, shot_dir=self.tmp, faults=faults).start()
        self.addCleanup(server.stop)
        return world, server

    def play(self, server, *extra):
        class FakePhysicalMouse:
            def __init__(self, bridge):
                self.bridge = bridge

            def move_client(self, x, y):
                response = self.bridge.mouse(x, y)
                response["physical"] = True
                return response

        # The fake bridge has no HWND. Keep offline route tests deterministic while the separate
        # plan test pins launched acceptance to Win32PhysicalMouse with no bridge fallback.
        with mock.patch.object(
                us001.Us001Run, "_physical_mouse",
                lambda run: FakePhysicalMouse(run.bridge)):
            code = us001.main(["--attach-port", str(server.port), "--token", TOKEN,
                               "--run-dir", self.run_dir, *extra])
        return code, self.report()

    def report(self):
        with open(os.path.join(self.run_dir, "report.json"), encoding="utf-8") as f:
            return json.load(f)

    @staticmethod
    def by_name(report):
        return {c["name"]: c for c in report["checks"]}

    @staticmethod
    def statuses(report, status):
        return [c["name"] for c in report["checks"] if c["status"] == status]

    @staticmethod
    def acs(report):
        return {a["id"]: a for a in report["acs"]}


# ---------------------------------------------------------------------------
# Runs against the fake
# ---------------------------------------------------------------------------
class TestUs001TodaysGame(PlaytestCase):
    """HudWorld behaves like today's game after US-098: every movement/aim check passes."""

    def test_movement_camera_and_aim_pass(self):
        world, server = self.serve()
        code, rep = self.play(server)
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        checks = self.by_name(rep)
        for name in ("attach", "experience", "map", "hud_visible", "spawn_state", "imc_active",
                     "player_hygiene_debug_text",
                     "move_a", "move_w", "move_d", "move_s", "camera_fixed",
                     "no_camera_rotation_input", "walk_lane_wp1", "walk_lane_wp2",
                     "walk_lane_start", "walk_speed_baseline", "walk_lane_reset",
                     "sprint_shift", "sprint_auto_clear_restart", "walk_lane_reset2",
                     "sprint_l3", "jump_space",
                     "facing_mouse_physical", "single_cursor_mouse", "attack_click_physical",
                     "combo_hit2", "movement_keeps_aim", "facing_stick", "cursor_hidden_gamepad",
                     "facing_arrow", "gamepad_move", "no_crash"):
            self.assertEqual(checks[name]["status"], "PASS", f"{name}: {checks[name]['detail']}")
        self.assertEqual(self.statuses(rep, "FAIL"), KNOWN_FAILS)
        self.assertEqual(self.statuses(rep, "SKIP"), [])
        self.assertEqual(rep["known_failures"], KNOWN_FAILS)
        self.assertEqual(rep["new_failures"], [])
        self.assertEqual(rep["fixed_candidates"], [])
        self.assertEqual(rep["undeclared_checks"], [])
        # The sprint and its toggle-back were both measured.
        self.assertIn("need > 700", checks["sprint_shift"]["detail"])
        self.assertIn("then held S 1s: peak speed 600 cm/s", checks["sprint_shift"]["detail"])
        self.assertNotIn(" -- ", checks["sprint_shift"]["detail"])
        self.assertRegex(checks["sprint_auto_clear_restart"]["detail"],
                         r"auto-cleared in 0\.[0-5]\d{2}s")
        self.assertIn("the next LeftShift tap restored the tag",
                      checks["sprint_auto_clear_restart"]["detail"])
        self.assertFalse(world.sprinting, "the sprint was toggled back")
        self.assertIn("need > 700", checks["sprint_l3"]["detail"])
        self.assertNotIn(" -- ", checks["sprint_l3"]["detail"])
        self.assertIn("yaw 90", checks["facing_mouse_physical"]["detail"])
        self.assertIn("focus.cursor landed at (1100, 360)",
                      checks["facing_mouse_physical"]["detail"])
        self.assertIn("yaw 90.0", checks["movement_keeps_aim"]["detail"])
        self.assertIn("release preserved yaw -90", checks["facing_stick"]["detail"])
        self.assertIn("need > 100", checks["gamepad_move"]["detail"])
        # MovementTestMap has no pickups or enemies: nothing was picked up, nothing was in the way.
        self.assertIn(fb.MOVEMENT_TEST_MAP, checks["map"]["detail"])
        self.assertEqual(world.world_pickups, [])
        self.assertEqual(world.picked, [])
        self.assertEqual(world.enemies, [])
        # Nothing is left held: the axis holds were released.
        self.assertEqual(world._held_union(), {})

    def test_acceptance_criteria(self):
        _, server = self.serve()
        code, rep = self.play(server)
        self.assertEqual(code, 0)
        acs = self.acs(rep)
        self.assertEqual(
            {a["story"] for a in rep["acs"]}, {"US-001", "US-004", "US-085"})
        self.assertEqual(acs["AC-085.4"]["status"], "PASS")
        self.assertEqual(acs["AC-085.4"]["checks"], ["move_a", "walk_lane_wp1"])
        for ac in ("AC-2.2.5", "AC-2.3.3", "AC-1.2.2", "AC-1.2.4", "AC-2.1.6"):
            self.assertEqual(acs[ac]["status"], "PASS", ac)
        for ac in ("AC-2.1.1", "AC-1.3.2"):
            self.assertEqual(acs[ac]["status"], "PASS", ac)
            self.assertIn("gamepad_move", acs[ac]["checks"])
            self.assertIn("move_w", acs[ac]["checks"])
        self.assertEqual(acs["AC-1.3.2"]["checks"][0], "imc_active")
        for ac in ("AC-1.3.3", "AC-2.1.3"):
            self.assertEqual(acs[ac]["status"], "PASS", ac)
        self.assertEqual(acs["AC-2.1.2"]["status"], "PASS")
        self.assertFalse(acs["AC-2.1.2"]["known_issue"])
        self.assertEqual(acs["AC-1.3.3"]["checks"],
                         ["sprint_shift", "sprint_auto_clear_restart", "sprint_l3"])
        self.assertEqual(acs["AC-2.1.4"]["status"], "PASS")
        self.assertEqual(acs["AC-1.2.1"]["status"], "PENDING")
        self.assertIn("no camera transform", acs["AC-1.2.1"]["pending"])
        self.assertEqual(acs["AC-2.1.5"]["status"], "PASS")
        self.assertFalse([a for a in rep["acs"] if a["accepted"]],
                         "an attached run never accepts an AC")
        md = open(os.path.join(self.run_dir, "report.md"), encoding="utf-8").read()
        self.assertIn("| AC-2.1.4 | jump_space | PASS", md)
        self.assertNotIn("FAIL (known:", md)
        self.assertNotIn("FAIL (NEW)", md)
        self.assertIn("## Movement measurements", md)
        self.assertLess(md.index("## Acceptance criteria"), md.index("## Movement measurements"))

    def test_run_dir_screenshots_and_the_audit_trail(self):
        _, server = self.serve()
        code, rep = self.play(server)
        self.assertEqual(code, 0)
        self.assertEqual([s["label"] for s in rep["screenshots"]],
                         ["boot_earliest", "start", "after_moves",
                          "physical_mouse_off_axis", "facing_arrow"])
        for s in rep["screenshots"]:
            self.assertTrue(ab.file_complete(s["path"]), s["path"])
            self.assertEqual(s["expect"], us001.SCREENSHOTS[s["label"]])
        sent = [e["msg"] for e in read_jsonl(os.path.join(self.run_dir, "bridge.jsonl"))
                if e["dir"] == "send"]
        cmds = {m["cmd"] for m in sent}
        self.assertLessEqual(cmds, INPUT_AND_READ_CMDS)
        self.assertFalse([c for c in cmds if c.startswith("debug_")])
        self.assertFalse([m for m in sent if m.get("route") == "viewport"])
        self.assertFalse([m for m in sent if m.get("unsafe")])
        keys = [m.get("key") or tuple(m.get("keys") or ()) for m in sent if m["cmd"] == "key"]
        for k in ("A", "W", "D", "S", "LeftShift", "Gamepad_LeftThumbstick", "SpaceBar"):
            self.assertIn(k, keys)
        self.assertEqual(keys.count("LeftShift"), 5,
                         "toggle-off plus auto-clear start, restart, and cleanup are input taps")
        axes = [m["values"] for m in sent if m["cmd"] == "axis"]
        self.assertIn({"Gamepad_LeftY": 1.0}, axes)
        self.assertIn({"Gamepad_RightX": -1.0}, axes)
        self.assertIn({"Gamepad_RightX": 0.0}, axes)
        mice = [(m["x"], m["y"]) for m in sent if m["cmd"] == "mouse"]
        self.assertIn(us001.FACING_MOUSE, mice)
        movement = {m["check"]: m for m in rep["movement"]}
        self.assertLess(movement["move_a"]["dy"], -100)
        self.assertGreater(movement["move_w"]["dx"], 100)
        self.assertGreater(movement["walk_speed_baseline"]["dx"], 400)
        self.assertGreater(movement["sprint_shift"]["dx"], 700)
        self.assertLess(movement["sprint_shift_toggle_back"]["dx"], -400)
        self.assertGreater(movement["movement_keeps_aim"]["dx"], 100)
        self.assertAlmostEqual(movement["movement_keeps_aim"]["yaw"], 90.0)


class TestUs001BeforeUs083(PlaytestCase):
    def test_unbound_sprint_and_jump_fail_new(self):
        _, server = self.serve(UnboundWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        for name in FIXED_BY_US083:
            self.assertEqual(checks[name]["status"], "FAIL", name)
        self.assertEqual(
            rep["new_failures"],
            ["sprint_shift", "sprint_auto_clear_restart", "sprint_l3", "jump_space",
             "facing_mouse_physical",
             "facing_stick", "cursor_hidden_gamepad"])
        self.assertIn("need > 700", checks["sprint_shift"]["detail"])
        self.assertIn("player.movement_mode", checks["jump_space"]["detail"])
        self.assertIn('"Walking"', checks["jump_space"]["detail"])

    def test_a_sprint_the_second_tap_does_not_end_fails(self):
        world, server = self.serve(StickySprintWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["sprint_shift"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("the second tap did not end the sprint", check["detail"])
        self.assertIn("sprint_shift", rep["new_failures"])
        self.assertEqual(self.acs(rep)["AC-1.3.3"]["status"], "FAIL")
        self.assertFalse(world.sprinting, "the modeled stationary auto-clear eventually ran")
        # The sprint left on cannot make the dead L3 key look fixed
        l3 = self.by_name(rep)["sprint_l3"]
        self.assertEqual(l3["status"], "SKIP", l3["detail"])
        self.assertIn("LeftShift sprint is still on", l3["detail"])
        self.assertEqual(rep["fixed_candidates"], [])

    def test_a_lost_first_sprint_tap_does_not_trigger_an_out_of_phase_second_tap(self):
        world, server = self.serve(DroppedSprintTapWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["sprint_shift"]["status"], "FAIL")
        self.assertIn("the first tap did not start sprint", checks["sprint_shift"]["detail"])
        self.assertIn("no second LeftShift tap was sent", checks["sprint_shift"]["detail"])
        self.assertEqual(checks["sprint_auto_clear_restart"]["status"], "PASS")
        self.assertEqual(checks["sprint_l3"]["status"], "PASS")
        self.assertEqual(rep["fixed_candidates"], [])
        self.assertFalse(world.sprinting)

    def test_auto_clear_before_toggle_off_fails_without_restarting_sprint(self):
        world, server = self.serve(AutoClearBeforeToggleOffWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["sprint_shift"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("auto-cleared before the toggle-off tap", check["detail"])
        sprint = next(m for m in rep["movement"] if m["check"] == "sprint_shift")
        self.assertIs(sprint["toggle_off_sent"], False)
        self.assertTrue(world.forced_auto_clear)
        self.assertEqual(self.by_name(rep)["sprint_auto_clear_restart"]["status"], "PASS")

    def test_combined_stop_snapshot_precedes_auto_clear_measurement(self):
        world, server = self.serve(DelayedAutoClearObservationWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        check = self.by_name(rep)["sprint_auto_clear_restart"]
        self.assertEqual(check["status"], "PASS", check["detail"])
        self.assertTrue(world.stop_threshold_observed)

    def test_stop_speed_and_sprint_tag_are_read_from_one_snapshot(self):
        world, server = self.serve(SplitReadAutoClearRaceWorld)
        code, rep = self.play(server)
        check = self.by_name(rep)["sprint_auto_clear_restart"]
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        self.assertEqual(check["status"], "PASS", check["detail"])

    def test_stop_threshold_and_clear_can_coalesce_under_bridge_load(self):
        world, server = self.serve(CoalescedAutoClearWorld)
        code, rep = self.play(server)
        check = self.by_name(rep)["sprint_auto_clear_restart"]
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        self.assertEqual(check["status"], "PASS", check["detail"])
        self.assertIn("coalesced into one bridge snapshot", check["detail"])
        self.assertTrue(world.coalesced_once)

    def test_coalesced_instant_auto_clear_still_fails_the_lower_timing_bound(self):
        world, server = self.serve(InstantCoalescedAutoClearWorld)
        code, rep = self.play(server)
        check = self.by_name(rep)["sprint_auto_clear_restart"]
        self.assertEqual(code, 1)
        self.assertEqual(check["status"], "FAIL", check["detail"])
        self.assertIn("accepted", check["detail"])
        self.assertTrue(world.coalesced_once)

    def test_l3_measurement_waits_for_a_delayed_toggle(self):
        world, server = self.serve(DelayedL3ToggleWorld)
        code, rep = self.play(server)
        check = self.by_name(rep)["sprint_l3"]
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        self.assertEqual(check["status"], "PASS", check["detail"])
        self.assertFalse(world.sprinting)


class TestUs001FixedGame(PlaytestCase):
    def test_a_fixed_game_passes_everything_and_flags_fixed_candidates(self):
        world, server = self.serve(FixedWorld)
        code, rep = self.play(server)
        fails = [c for c in rep["checks"] if c["status"] in ("FAIL", "SKIP")]
        self.assertEqual(code, 0, json.dumps(fails))
        self.assertEqual(rep["fixed_candidates"], [])
        self.assertEqual(rep["known_failures"], [])
        md = open(os.path.join(self.run_dir, "report.md"), encoding="utf-8").read()
        self.assertNotIn("PASS (FIXED?)", md)
        acs = self.acs(rep)
        for ac in ("AC-2.1.1", "AC-1.3.2", "AC-1.3.3", "AC-2.1.3", "AC-2.1.4", "AC-2.1.2"):
            self.assertEqual(acs[ac]["status"], "PASS", ac)
        self.assertFalse(world.sprinting, "both sprint toggles were tapped back")
        self.assertEqual(world._held_union(), {})


class TestUs001Failures(PlaytestCase):
    def test_cursor_that_never_lands_fails_and_names_the_landed_coordinates(self):
        _, server = self.serve(OffTargetCursorWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["facing_mouse_physical"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("focus.cursor landed at (700, 400)", check["detail"])
        self.assertIn("viewport pixels away", check["detail"])

    def test_null_cursor_falls_through_to_the_yaw_check(self):
        _, server = self.serve(NullCursorWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        check = self.by_name(rep)["facing_mouse_physical"]
        self.assertEqual(check["status"], "PASS")
        self.assertIn("focus.cursor unavailable", check["detail"])
        self.assertIn("yaw 90", check["detail"])

    def test_missing_runtime_arrow_state_fails_n12_check(self):
        _, server = self.serve(MissingArrowStateWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["facing_arrow"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("runtime arrow state is missing", check["detail"])
        self.assertIn("facing_arrow", rep["new_failures"])

    def test_hidden_runtime_arrow_fails_n12_check(self):
        _, server = self.serve(HiddenArrowWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["facing_arrow"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("hidden_in_game=True", check["detail"])
        self.assertIn("facing_arrow", rep["new_failures"])

    def test_an_arrow_that_never_rendered_fails_n12_check(self):
        _, server = self.serve(NotRenderedArrowWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["facing_arrow"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("was_recently_rendered=False", check["detail"])
        self.assertIn("facing_arrow", rep["new_failures"])

    def test_the_shared_fake_has_no_bars_so_the_hud_check_fails_new(self):
        _, server = self.serve(fb.FakeWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["hud_visible"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("missing class parts ['healthbar', 'staminabar']", check["detail"])
        self.assertIn('"10 / 10" present', check["detail"])
        self.assertIn("hud_visible", rep["new_failures"])

    def test_wrong_key_mapping_fails_the_moves(self):
        swapped = {"W": (-1.0, 0.0), "S": (1.0, 0.0), "D": (0.0, 1.0), "A": (0.0, -1.0)}
        _, server = self.serve(mapping=swapped)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["move_w"]["status"], "FAIL")
        self.assertIn("along +X", checks["move_w"]["detail"])
        self.assertEqual(checks["move_s"]["status"], "FAIL")
        self.assertEqual(checks["move_a"]["status"], "PASS")
        self.assertEqual(checks["move_d"]["status"], "PASS")
        self.assertIn("move_w", rep["new_failures"])
        self.assertEqual(self.acs(rep)["AC-2.1.1"]["status"], "FAIL")

    def test_a_slow_walk_fails_the_moves_and_the_baseline(self):
        _, server = self.serve(speed=200.0)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        for name in ("move_a", "move_w", "move_d", "move_s", "walk_speed_baseline"):
            self.assertEqual(checks[name]["status"], "FAIL", name)
        self.assertIn("outside [400, 700]", checks["walk_speed_baseline"]["detail"])
        self.assertEqual(self.acs(rep)["AC-2.1.6"]["status"], "FAIL")

    def test_no_braking_fails_the_baseline(self):
        _, server = self.serve(NoBrakeWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["walk_speed_baseline"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("slow deceleration", check["detail"])

    def test_a_rotated_camera_fails_camera_fixed(self):
        _, server = self.serve(control_yaw=30.0)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["camera_fixed"]["status"], "FAIL")
        self.assertIn("player.control_rotation[1]", checks["camera_fixed"]["detail"])
        self.assertEqual(checks["no_camera_rotation_input"]["status"], "FAIL")
        self.assertEqual(self.acs(rep)["AC-1.2.2"]["status"], "FAIL")

    def test_mouse_driven_camera_rotation_fails_the_probe(self):
        _, server = self.serve(MouseTurnsCameraWorld)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["camera_fixed"]["status"], "PASS")
        self.assertEqual(checks["no_camera_rotation_input"]["status"], "FAIL")
        self.assertIn("the camera rotated", checks["no_camera_rotation_input"]["detail"])
        self.assertEqual(self.acs(rep)["AC-1.2.4"]["status"], "FAIL")

    def test_a_spawn_away_from_the_centre_fails_spawn_state(self):
        _, server = self.serve(start=(200.0, -200.0))
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["spawn_state"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("location=[200.0, -200.0, 92.0]", check["detail"])

    def test_a_wrong_experience_blocks_the_rest(self):
        _, server = self.serve(experience="B_LyraDefaultExperience")
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        self.assertEqual(self.statuses(rep, "FAIL"), ["experience"])
        checks = self.by_name(rep)
        for name in ("hud_visible", "move_w", "sprint_shift", "gamepad_move"):
            self.assertEqual(checks[name]["status"], "SKIP", name)

    def test_the_wrong_map_blocks_the_rest(self):
        # The same experience on DevTestMap: the kit's map check FAILs and nothing is played
        # there (its enemies would shove and kill the player)
        _, server = self.serve(**fb.MAP_PRESETS[fb.DEFAULT_MAP])
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        self.assertEqual(self.statuses(rep, "FAIL"), ["map"])
        checks = self.by_name(rep)
        self.assertEqual(checks["experience"]["status"], "PASS")
        self.assertIn(fb.MOVEMENT_TEST_MAP, checks["map"]["detail"])
        for name in ("hud_visible", "move_w", "sprint_shift", "gamepad_move"):
            self.assertEqual(checks[name]["status"], "SKIP", name)

    def test_a_lost_connection_is_infra_and_skips_the_rest(self):
        _, server = self.serve(faults=fb.Faults(drop_on_cmd="mouse"))
        code, rep = self.play(server)
        self.assertEqual(code, 2, self.log.getvalue()[-5000:])
        checks = self.by_name(rep)
        self.assertEqual(checks["no_camera_rotation_input"]["status"], "FAIL")
        self.assertEqual(checks["no_camera_rotation_input"]["kind"], "infra")
        self.assertEqual(checks["no_crash"]["kind"], "infra")
        for name in ("walk_lane_start", "walk_speed_baseline", "jump_space", "gamepad_move"):
            self.assertEqual(checks[name]["status"], "SKIP", name)
            self.assertIn("connection was lost", checks[name]["detail"])
        self.assertEqual(checks["camera_fixed"]["status"], "PASS")


# ---------------------------------------------------------------------------
# Issue #29: packaged player-facing debug text
# ---------------------------------------------------------------------------
class TestPlayerHygieneRegression(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(self._tmp.cleanup)
        self.image = os.path.join(self._tmp.name, "frame.png")
        self.log = os.path.join(self._tmp.name, "game.log")

    def write_frame(self, pixels=()):
        image = Image.new("RGB", (1280, 720), (32, 32, 32))
        for x, y, color in pixels:
            image.putpixel((x, y), color)
        image.save(self.image)

    def write_log(self, text="LogInit: Display: clean packaged run\n"):
        with open(self.log, "w", encoding="utf-8") as stream:
            stream.write(text)

    def test_pixel_reader_supports_pillow_before_12_1(self):
        legacy = mock.Mock(spec=["getdata"])
        legacy.getdata.return_value = ((1, 2, 3),)

        self.assertEqual(tuple(us001.flattened_image_data(legacy)), ((1, 2, 3),))
        legacy.getdata.assert_called_once_with()

    def test_pixel_reader_uses_pillow_12_1_api_without_deprecation(self):
        modern = mock.Mock(spec=["get_flattened_data", "getdata"])
        modern.get_flattened_data.return_value = ((4, 5, 6),)

        self.assertEqual(tuple(us001.flattened_image_data(modern)), ((4, 5, 6),))
        modern.get_flattened_data.assert_called_once_with()
        modern.getdata.assert_not_called()

    def test_clean_frame_and_log_pass(self):
        self.write_frame()
        self.write_log()
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertTrue(result["passed"])
        self.assertEqual(result["yellow_pixels"], 0)
        self.assertEqual(result["cyan_pixels"], 0)
        self.assertEqual(result["log_violations"], [])

    def test_default_yellow_screen_message_pixels_fail(self):
        self.write_frame(
            (100 + index, 180, (255, 255, 0))
            for index in range(us001.MIN_DEBUG_COLORED_PIXELS)
        )
        self.write_log()
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"])
        self.assertEqual(result["yellow_pixels"], us001.MIN_DEBUG_COLORED_PIXELS)

    def test_cyan_message_and_runtime_warning_sources_fail(self):
        self.write_frame(
            (200 + index, 210, (0, 255, 255))
            for index in range(us001.MIN_DEBUG_COLORED_PIXELS)
        )
        self.write_log(
            "LogBlueprintUserMessages: [None] PrintString debug text\n"
            "LogSockets: Warning: SocketSubsystemSteamIP setting is deprecated\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"])
        self.assertEqual(result["cyan_pixels"], us001.MIN_DEBUG_COLORED_PIXELS)
        self.assertEqual(len(result["log_violations"]), 2)

    def test_real_steam_socket_config_warning_text_fails(self):
        self.write_frame()
        self.write_log(
            "LogSockets: Warning: bAllowP2PPacketRelay has moved from OnlineSubsystemSteam "
            "to SocketSubsystemSteamIP, previous location is depreceated\n"
            "LogSockets: Warning: P2PConnectionTimeout has moved from OnlineSubsystemSteam "
            "to SocketSubsystemSteamIP, previous location is depreceated\n"
            "LogSockets: Warning: Missing P2PCleanupTimeout key in SocketSubsystemSteamIP "
            "of DefaultEngine.ini\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"])
        self.assertEqual(len(result["log_violations"]), 3)

    def test_every_sampled_frame_is_checked_for_expiring_boot_messages(self):
        self.write_frame()
        early = os.path.join(self._tmp.name, "boot_earliest.png")
        image = Image.new("RGB", (1280, 720), (32, 32, 32))
        for index in range(us001.MIN_DEBUG_COLORED_PIXELS):
            image.putpixel((300 + index, 120), (255, 255, 0))
        image.save(early)
        self.write_log()

        result = us001.analyze_player_hygiene([early, self.image], self.log)

        self.assertFalse(result["passed"])
        self.assertEqual(len(result["frames"]), 2)
        self.assertEqual(result["frames"][0]["yellow_pixels"],
                         us001.MIN_DEBUG_COLORED_PIXELS)
        self.assertEqual(result["frames"][1]["yellow_pixels"], 0)

    def test_on_screen_overlay_warning_and_error_categories_in_game_log_fail(self):
        self.write_frame()
        self.write_log(
            "[2026.12.09-22.05.30:567][  0]LogMoviePlayer: Warning: PassLoadingScreenWindowBackToGame failed.  No Window\n"
            "[2026.12.09-22.05.30:567][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.09-22.05.30:971][  0]LogTemp: Warning: MORDECAI: Weapon loadout initialized — 5 weapons available\n"
            "[2026.12.09-22.05.31:022][  0]LogRenderer: Warning: Unexpected non-PSO renderer warning\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"])
        self.assertEqual(result.get("status"), "FAIL")
        # Pre-Init LogMoviePlayer warning is before FErrorsAndWarningsCollector attaches; post-Init Warning & Error must fail.
        self.assertEqual(len(result["log_violations"]), 2, result["log_violations"])
        self.assertTrue(any("Weapon loadout initialized" in v for v in result["log_violations"]))
        self.assertTrue(any("Unexpected non-PSO renderer warning" in v for v in result["log_violations"]))

    def test_compute_pso_80070057_block_gives_warn_with_counts_refs_246(self):
        self.write_frame()
        self.write_log(
            "[2026.12.10-16.13.45:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.10-16.13.45:608][  0]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.10-16.13.45:609][  0]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x1D0F58012261755D:\n"
            "\n"
            "[2026.12.10-16.13.45:610][  0]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            "[2026.12.10-16.13.45:610][  0]LogRHI: Error: Shader: <unknown>\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertTrue(result["passed"], result)
        self.assertEqual(result.get("status"), "WARN", result)
        self.assertEqual(result["log_violations"], [])
        self.assertEqual(result.get("pso_warning_count"), 4)
        self.assertEqual(len(result.get("pso_warnings") or []), 4)

        # Us001Run._player_hygiene_check must report WARN (not PASS), include counts and #246
        run = object.__new__(us001.Us001Run)
        run.mode = "launch"
        run.game_log = self.log
        run.screens = [
            {"label": "boot_earliest", "path": self.image},
            {"label": "start", "path": self.image},
        ]
        status, detail, _ = run._player_hygiene_check()
        self.assertEqual(status, "WARN", detail)
        self.assertIn("4", detail)
        self.assertIn("#246", detail)
        self.assertNotIn("Fixes #246", detail)
        self.assertNotIn("Closes #246", detail)

    def test_non_pso_engine_category_warning_and_orphan_shader_unknown_fail(self):
        self.write_frame()
        self.write_log(
            "[2026.12.10-16.13.45:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.10-16.13.45:700][  0]LogD3D12RHI: Warning: Non-PSO D3D12 warning must fail\n"
            "[2026.12.10-16.13.45:701][  0]LogRHI: Error: Shader: <unknown>\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"])
        self.assertEqual(result.get("status"), "FAIL")
        self.assertEqual(len(result["log_violations"]), 2, result["log_violations"])

    def test_pso_block_with_interleaved_plain_log_line_gives_warn(self):
        self.write_frame()
        self.write_log(
            "[2026.12.10-16.13.45:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.10-16.13.45:608][  0]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.10-16.13.45:608][  0]LogLoadingScreen: Loading screen showing: 0.\n"
            "[2026.12.10-16.13.45:609][  0]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x1D0F58012261755D:\n"
            "[2026.12.10-16.13.45:609][  0]LogMordecai: Display: Benign plain log interleaved mid-PSO block\n"
            "[2026.12.10-16.13.45:610][  0]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            "[2026.12.10-16.13.45:610][  0]LogRHI: Error: Shader: <unknown>\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertTrue(result["passed"], result)
        self.assertEqual(result.get("status"), "WARN", result)
        self.assertEqual(result["log_violations"], [], result)
        self.assertEqual(result.get("pso_warning_count"), 4, result)

    def test_pso_block_with_interleaved_real_warning_fails_on_that_line_only(self):
        self.write_frame()
        self.write_log(
            "[2026.12.10-16.13.45:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.10-16.13.45:608][  0]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.10-16.13.45:609][  0]LogRenderer: Warning: Genuine renderer warning interleaved mid-PSO\n"
            "[2026.12.10-16.13.45:609][  0]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x1D0F58012261755D:\n"
            "[2026.12.10-16.13.45:610][  0]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            "[2026.12.10-16.13.45:610][  0]LogRHI: Error: Shader: <unknown>\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"], result)
        self.assertEqual(result.get("status"), "FAIL", result)
        self.assertEqual(len(result["log_violations"]), 1, result["log_violations"])
        self.assertIn("Genuine renderer warning interleaved mid-PSO", result["log_violations"][0])
        self.assertEqual(result.get("pso_warning_count"), 4, result)

    def test_interleaved_concurrent_pso_blocks_drain_without_false_violations(self):
        self.write_frame()
        self.write_log(
            "[2026.12.11-22.05.48:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.11-22.05.48:681][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 32CF28BC815B9962, error 80070057.\n"
            "[2026.12.11-22.05.48:684][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 3141C350BE2B1356, error 80070057.\n"
            "[2026.12.11-22.05.48:688][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 6061A9105A03352A, error 80070057.\n"
            "[2026.12.11-22.05.48:689][  3]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x32CF28BC815B9962:\n"
            "[2026.12.11-22.05.48:689][  3]LogRHI: Error: Failed to create compute pipeline with hash D8CE900E172E4017DBE1E8D348AECB575DB06935.\n"
            "[2026.12.11-22.05.48:691][  3]LogRHI: Error: Shader: <unknown>\n"
            "[2026.12.11-22.05.48:691][  3]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x3141C350BE2B1356:\n"
            "[2026.12.11-22.05.48:691][  3]LogRHI: Error: Failed to create compute pipeline with hash 71EB4FE016B1EC095C2B8CC3BD2EA93C7DB40254.\n"
            "[2026.12.11-22.05.48:691][  3]LogRHI: Error: Shader: <unknown>\n"
            "[2026.12.11-22.05.48:691][  3]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x6061A9105A03352A:\n"
            "[2026.12.11-22.05.48:691][  3]LogRHI: Error: Failed to create compute pipeline with hash 64F6116157B732869B4D821ED67ED1D81330E6F4.\n"
            "[2026.12.11-22.05.48:691][  3]LogRHI: Error: Shader: <unknown>\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertTrue(result["passed"], result)
        self.assertEqual(result.get("status"), "WARN", result)
        self.assertEqual(result["log_violations"], [], result)
        self.assertEqual(result.get("pso_warning_count"), 12, result)

    def test_spoofed_category_prefix_cannot_bypass_pso_allowlist(self):
        self.write_frame()
        # A project warning embedding PSO allowlist text in its message must NEVER be allowlisted.
        self.write_log(
            "[2026.12.11-22.05.48:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.11-22.05.48:681][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.11-22.05.48:682][  3]LogTemp: Warning: LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x1D0F58012261755D:\n"
            "[2026.12.11-22.05.48:683][  3]LogMordecai: Error: LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            "[2026.12.11-22.05.48:684][  3]LogTemp: Warning: LogRHI: Error: Shader: <unknown>\n"
            "[2026.12.11-22.05.48:685][  3]LogBlueprintUserMessages: Warning: LogD3D12RHI: Error: Failed to create pipeline state with combined hash AABBCCDDEEFF0011, error 80070057.\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"], result)
        self.assertEqual(result.get("status"), "FAIL", result)
        self.assertEqual(len(result["log_violations"]), 4, result["log_violations"])
        self.assertEqual(result.get("pso_warning_count"), 1, result)

    def test_pso_block_expires_after_line_window_rejecting_late_orphan_shader_and_pipeline(self):
        self.write_frame()
        # Case A: START + 9 benign lines -> late orphan pipeline and shader must FAIL
        benign = "".join(
            f"[2026.12.11-22.05.48:70{i}][  3]LogMordecai: Display: Benign line {i}\n"
            for i in range(9)
        )
        self.write_log(
            "[2026.12.11-22.05.48:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.11-22.05.48:681][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            + benign
            + "[2026.12.11-22.05.48:800][  4]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            + "[2026.12.11-22.05.48:801][  4]LogRHI: Error: Shader: <unknown>\n"
        )
        result_a = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result_a["passed"], result_a)
        self.assertEqual(result_a.get("status"), "FAIL", result_a)
        self.assertEqual(len(result_a["log_violations"]), 2, result_a["log_violations"])

        # Case B: START + compute_pso + pipeline + 9 benign lines -> late orphan Shader: <unknown> must FAIL
        self.write_log(
            "[2026.12.11-22.05.48:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.11-22.05.48:681][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.11-22.05.48:682][  3]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x1D0F58012261755D:\n"
            "[2026.12.11-22.05.48:683][  3]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            + benign
            + "[2026.12.11-22.05.48:801][  4]LogRHI: Error: Shader: <unknown>\n"
        )
        result_b = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result_b["passed"], result_b)
        self.assertEqual(result_b.get("status"), "FAIL", result_b)
        self.assertEqual(len(result_b["log_violations"]), 1, result_b["log_violations"])
        self.assertIn("Shader: <unknown>", result_b["log_violations"][0])

    def test_pso_block_continuations_must_arrive_in_strict_order(self):
        self.write_frame()
        # Out-of-order Shader: <unknown> immediately after START (before compute_pso and pipeline) must FAIL.
        self.write_log(
            "[2026.12.11-22.05.48:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.11-22.05.48:681][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.11-22.05.48:682][  3]LogRHI: Error: Shader: <unknown>\n"
            "[2026.12.11-22.05.48:683][  3]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"], result)
        self.assertEqual(result.get("status"), "FAIL", result)
        self.assertEqual(len(result["log_violations"]), 2, result["log_violations"])

    def test_project_category_warnings_inside_pso_block_fail(self):
        self.write_frame()
        self.write_log(
            "[2026.12.11-22.05.48:437][  0]LogEngine: Initializing Engine...\n"
            "[2026.12.11-22.05.48:681][  3]LogD3D12RHI: Error: Failed to create pipeline state with combined hash 1D0F58012261755D, error 80070057.\n"
            "[2026.12.11-22.05.48:681][  3]LogTemp: Warning: Unexpected project warning\n"
            "[2026.12.11-22.05.48:682][  3]LogD3D12RHI: Warning: Failed to create compute PSO with combined hash 0x1D0F58012261755D:\n"
            "[2026.12.11-22.05.48:682][  3]LogMordecaiCombat: Warning: Unexpected Mordecai warning\n"
            "[2026.12.11-22.05.48:683][  3]LogRHI: Error: Failed to create compute pipeline with hash 1AB21EC73926DD1376BA78BE86165F6713ACBBB3.\n"
            "[2026.12.11-22.05.48:683][  3]LogBlueprintUserMessages: Warning: Unexpected BP warning\n"
            "[2026.12.11-22.05.48:684][  3]LogRHI: Error: Shader: <unknown>\n"
        )
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"], result)
        self.assertEqual(result.get("status"), "FAIL", result)
        self.assertEqual(len(result["log_violations"]), 3, result["log_violations"])
        self.assertEqual(result.get("pso_warning_count"), 4, result)

    def test_red_text_in_collector_region_fails(self):
        self.write_frame(
            (40 + index, 100, (255, 0, 0))
            for index in range(us001.MIN_DEBUG_COLORED_PIXELS)
        )
        self.write_log()
        result = us001.analyze_player_hygiene(self.image, self.log)
        self.assertFalse(result["passed"])
        self.assertEqual(result.get("status"), "FAIL")
        self.assertEqual(result.get("red_pixels"), us001.MIN_DEBUG_COLORED_PIXELS)


# ---------------------------------------------------------------------------
# Offline: the PLAN, the AC ids, the route
# ---------------------------------------------------------------------------
class TestUs001Plan(unittest.TestCase):
    def test_physical_cursor_waits_for_slate_to_consume_the_win32_move(self):
        run = object.__new__(us001.Us001Run)
        run.bridge = mock.Mock()
        run.bridge.state.side_effect = [
            {"focus": {"valid": True, "cursor": [629, 391]}},
            {"focus": {"valid": True, "cursor": [1100, 360]}},
        ]
        with mock.patch.object(us001.time, "sleep") as sleep:
            cursor, error = run._wait_focus_cursor(1100, 360)
        self.assertEqual(cursor, [1100, 360])
        self.assertEqual(error, 0)
        sleep.assert_called_once_with(us001.FACING_CURSOR_POLL_S)

    def test_harness_delegates_to_the_shared_dpi_aware_playtest_runner(self):
        with mock.patch.object(us001.kit, "main", return_value=0) as shared_main:
            self.assertEqual(us001.main(["--plan"]), 0)
        shared_main.assert_called_once_with(us001.Us001Run, ["--plan"])

    def test_physical_cursor_scales_viewport_coordinates_for_dpi_virtualized_client(self):
        self.assertEqual(
            us001.Win32PhysicalMouse.scale_viewport_point(
                1100.0, 360.0,
                client_size=(853, 480),
                viewport_size=(1280, 720),
            ),
            (733, 240),
        )

    def test_physical_mouse_factory_wires_viewport_scaling_into_the_win32_driver(self):
        run = object.__new__(us001.Us001Run)
        run.bridge = mock.Mock(pid=123)
        run.bridge.state.return_value = {
            "game": {"valid": True, "viewport_size": [1280, 720]},
        }
        run.warnings = []
        with mock.patch.object(us001, "Win32PhysicalMouse", return_value=object()) as driver:
            run._physical_mouse()
        driver.assert_called_once_with(123, viewport_size=(1280, 720))
        self.assertEqual(run.warnings, [])

    def test_physical_mouse_factory_warns_when_viewport_size_is_missing(self):
        run = object.__new__(us001.Us001Run)
        run.bridge = mock.Mock(pid=123)
        run.bridge.state.return_value = {"game": {"valid": True}}
        run.warnings = []
        run.log = mock.Mock()
        with mock.patch.object(us001, "Win32PhysicalMouse", return_value=object()) as driver:
            run._physical_mouse()
        driver.assert_called_once_with(123, viewport_size=None)
        self.assertEqual(len(run.warnings), 1)
        self.assertIn("viewport_size is missing", run.warnings[0])
        run.log.assert_called_once()

    def test_physical_cursor_retries_a_transient_winerror_zero_failure(self):
        class Call:
            def __init__(self, values):
                self.values = list(values)
                self.calls = 0

            def __call__(self, *args):
                self.calls += 1
                return self.values.pop(0) if len(self.values) > 1 else self.values[0]

        class User32:
            ClientToScreen = Call([1])
            ShowWindow = Call([1])
            SetWindowPos = Call([1])
            SetCursorPos = Call([0, 0, 1])
            GetForegroundWindow = Call([1])

        fake_windll = type("Windll", (), {"user32": User32()})()
        mouse = us001.Win32PhysicalMouse(123)
        with mock.patch.object(mouse, "_game_window", return_value=1), \
                mock.patch.object(us001.ctypes, "windll", fake_windll):
            result = mouse.move_client(640, 360)
        self.assertTrue(result["physical"])
        self.assertEqual(fake_windll.user32.SetCursorPos.calls, 3)

    def test_physical_cursor_fails_when_locked_desktop_rejects_every_move(self):
        class Call:
            def __init__(self, value):
                self.value = value
                self.calls = 0

            def __call__(self, *args):
                self.calls += 1
                return self.value

        class User32:
            ClientToScreen = Call(1)
            ShowWindow = Call(1)
            SetWindowPos = Call(1)
            SetCursorPos = Call(0)
            GetForegroundWindow = Call(1)

        fake_windll = type("Windll", (), {"user32": User32()})()
        mouse = us001.Win32PhysicalMouse(123)
        with mock.patch.object(mouse, "_game_window", return_value=1), \
                mock.patch.object(us001.ctypes, "windll", fake_windll):
            with self.assertRaisesRegex(RuntimeError, r"SetCursorPos.*failed after 5 attempts"):
                mouse.move_client(640, 360)

    def story_ac_ids(self, story_file=STORY_FILE):
        if not os.path.isfile(story_file):
            self.skipTest(f"{story_file} moved")
        with open(story_file, encoding="utf-8") as f:
            return set(re.findall(r"^- \[[ xX]\] \**(AC[-\w.]*\w)", f.read(), re.M))

    def test_the_plan_is_valid_and_proves_real_acs(self):
        self.assertEqual(kit.plan_problems(us001.Us001Run), [])
        self.assertIs(us001.Run, us001.Us001Run)
        self.assertEqual(us001.Us001Run.STORY, "US-001")
        self.assertEqual(us001.Us001Run.COVERS, ("US-004", "US-085"))
        self.assertEqual(us001.Us001Run.FEATURES, ("movement", "camera", "sprint"))
        plan = {step.check: step for step in us001.PLAN}
        self.assertIn("US-085:AC-085.4", plan["move_a"].proves)
        self.assertIn("US-085:AC-085.4", plan["walk_lane_wp1"].proves)
        ids = self.story_ac_ids()
        covered_ids = {
            f"US-004:{ac}"
            for ac in self.story_ac_ids(
                os.path.join(
                    os.path.dirname(SCRIPTS),
                    "stories", "done", "US-004-melee-attack-ability.md")
            )
        }
        covered_ids |= {
            f"US-085:{ac}"
            for ac in self.story_ac_ids(
                os.path.join(
                    os.path.dirname(SCRIPTS),
                    "stories", "done", "US-085-recovery-frontliner-content.md")
            )
        }
        for step in us001.PLAN:
            for ac in step.proves:
                self.assertIn(ac, ids | covered_ids, step.check)
        for ac in us001.PENDING:
            self.assertIn(ac, ids)
        known = [s.check for s in us001.PLAN if s.known_issue]
        self.assertEqual(known, KNOWN_FAILS)
        for s in us001.PLAN:
            if s.known_issue:
                self.assertIn("Specs/agent_playtest_plan_v1.md", s.known_issue)

    def test_plan_prints_the_steps_table(self):
        out = io.StringIO()
        previous = us001.set_log_stream(out)
        self.addCleanup(us001.set_log_stream, previous)
        self.assertEqual(us001.main(["--plan"]), 0)
        rows = [line for line in out.getvalue().splitlines() if line.startswith("| ")]
        self.assertEqual(len(rows), 1 + len(us001.PLAN))
        self.assertTrue(any(r.startswith("| 21 | `jump_space` |") for r in rows))

    def test_the_script_launches_the_movement_test_map(self):
        self.assertEqual(us001.Us001Run.launch_map(), kit.MOVEMENT_TEST_MAP)
        self.assertEqual(kit.MOVEMENT_TEST_MAP, fb.MOVEMENT_TEST_MAP)
        self.assertEqual(us001.Us001Run.expected_experience(), kit.DEFAULT_EXPERIENCE)
        self.assertNotIn("DevTestMap", us001.__doc__)

    def test_aim_acceptance_uses_physical_win32_mouse_not_bridge_mouse(self):
        checks = [step.check for step in us001.PLAN]
        for check in ("facing_mouse_physical", "attack_click_physical", "combo_hit2",
                      "single_cursor_mouse", "cursor_hidden_gamepad"):
            self.assertIn(check, checks)
        self.assertIn("physical_mouse_off_axis", us001.SCREENSHOTS)
        self.assertTrue(hasattr(us001, "Win32PhysicalMouse"))
        source = open(PLAYTEST, encoding="utf-8").read()
        facing_body = source[source.index("def step_facing"):source.index("def step_gamepad_move")]
        self.assertIn("SetCursorPos", source)
        self.assertIn("SendInput", source)
        self.assertNotIn("self.bridge.mouse(", facing_body)
        physical_factory = source[
            source.index("def _physical_mouse"):source.index("def step_facing")
        ]
        self.assertNotIn("fallback_move", physical_factory)
        self.assertNotIn("fallback_click", physical_factory)

    def test_the_route_and_the_lane_stay_clear_on_the_movement_map(self):
        boxes = ([b for _, b in fb.MOVEMENT_TEST_MAP_WALLS]
                 + list(fb.MOVEMENT_TEST_MAP_OBSTACLES))

        def clearance(px, py):
            out = []
            for x0, x1, y0, y1 in boxes:
                cx, cy = min(max(px, x0), x1), min(max(py, y0), y1)
                out.append(math.hypot(px - cx, py - cy))
            return min(out)

        step = us001.MOVE_HOLD_S * fb.WALK_SPEED * 1.1   # a little long, as a real hold can be
        pos, corners = (0.0, 0.0), []
        dirs = {"A": (0, -1), "W": (1, 0), "D": (0, 1), "S": (-1, 0)}
        for _, key, _, _, _ in us001.MOVES:
            dx, dy = dirs[key]
            pos = (pos[0] + dx * step, pos[1] + dy * step)
            corners.append(pos)
        points = corners + [(x, y) for _, x, y in us001.LANE_WAYPOINTS] + [us001.LANE_START]
        for px, py in points:
            self.assertGreater(clearance(px, py), 4 * fb.CAPSULE_RADIUS, f"({px:.0f}, {py:.0f})")
        # Lane L1: the lane start is on it, and from there a long sprint (900 cm/s for 1.1 s plus
        # its stop), then the gamepad move, never reach a wall or the steps
        self.assertEqual(us001.LANE_START[1], fb.MOVEMENT_TEST_MAP_LANE_Y)
        reach = us001.LANE_START[0] + 900.0 * 1.1 + 300.0 + us001.GAMEPAD_HOLD_S * 900.0
        x = us001.LANE_START[0]
        while x <= reach:
            self.assertGreater(clearance(x, fb.MOVEMENT_TEST_MAP_LANE_Y), 4 * fb.CAPSULE_RADIUS,
                               f"lane L1 at x={x:.0f}")
            x += 50.0
        self.assertLess(reach, 1600.0, "past the end of lane L1")


if __name__ == "__main__":
    unittest.main()
