"""Offline tests for issue092_melee_debug_draw.py; no game or editor is launched."""

import importlib.util
import json
import math
import os
import sys
import tempfile
import unittest
from unittest import mock

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import playtest_kit as kit  # noqa: E402
import playtest_boot as pb  # noqa: E402
from tests import fake_bridge as fb  # noqa: E402
from tests.test_us054_combat_playtest import CombatWorld  # noqa: E402

SCRIPT = os.path.join(SCRIPTS, "playtests", "issue092_melee_debug_draw.py")
FAKE_GAME = os.path.join(SCRIPTS, "tests", "fake_game.py")
spec = importlib.util.spec_from_file_location("issue092_melee_debug_draw", SCRIPT)
issue092 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(issue092)


class MissingEnemyArrowWorld(CombatWorld):
    """Pre-issue-17 enemies: actors state has no facing-arrow component."""

    def _actors(self, radius, include_all):
        actors = super()._actors(radius, include_all)
        for actor in actors:
            if actor.get("kind") == "enemy":
                actor.pop("facing_arrow", None)
        return actors


class OffAxisFacingCombatWorld(CombatWorld):
    """Post-US-098 player facing: movement leaves yaw off-axis until mouse aim turns to +X."""

    def __init__(self, *args, initial_yaw_deg=-75.2, **kwargs):
        super().__init__(*args, **kwargs)
        self.player_yaw_deg = float(initial_yaw_deg)

    def move_cursor(self, x, y):
        super().move_cursor(x, y)
        # Viewport-up (y < 200) maps to world +X (yaw 0) under the fixed diorama camera.
        if y < 200:
            self.player_yaw_deg = 0.0

    def _s_player(self):
        d = super()._s_player()
        if d.get("valid"):
            d["rotation"] = [0.0, self.player_yaw_deg, 0.0]
            rad = math.radians(self.player_yaw_deg)
            fwd = [round(math.cos(rad), 3), round(math.sin(rad), 3), 0.0]
            d["facing_arrow"] = {
                "forward": fwd,
                "pawn_forward": fwd,
                "forward_alignment": 1.0,
            }
        return d

    def mouse_down(self, conn_id, x, y, button):
        hit = fb.FakeWorld.mouse_down(self, conn_id, x, y, button)
        with self.lock:
            if (button == "Left" and self.attacks and self.game_input_allowed
                    and not self.is_dead):
                now = self.real_time()
                self.combo_hit = (
                    self.combo_hit + 1
                    if "Mordecai.State.ComboWindow" in self.timed_tags else 1
                )
                if self.attack_tag:
                    self.timed_tags["Mordecai.State.Attacking"] = now + 0.5
                    self.timed_tags["Mordecai.State.ComboWindow"] = now + 0.5
                if self.click_damage:
                    px, py = self.pos
                    yaw_rad = math.radians(self.player_yaw_deg)
                    half = math.radians(self.melee_arc_deg / 2.0)
                    struck = []
                    for e in self.enemies:
                        if e.get("is_dead"):
                            continue
                        dx, dy = e["location"][0] - px, e["location"][1] - py
                        angle = abs((math.atan2(dy, dx) - yaw_rad + math.pi)
                                    % (2.0 * math.pi) - math.pi)
                        if math.hypot(dx, dy) <= self.melee_reach and angle <= half:
                            struck.append(e)
                    if struck:
                        self.after(self.click_damage_delay_s, lambda w: w._strike(struck))
        return hit


class TestIssue092Declarations(unittest.TestCase):
    def test_uses_issue_identifier_and_both_launch_modes(self):
        self.assertEqual(issue092.Issue092Run.STORY, "ISSUE-92")
        self.assertNotEqual(issue092.Issue092Run.STORY, "US-092")
        self.assertEqual(issue092.Issue092Run.launch_map(), kit.COMBAT_TEST_MAP)
        self.assertEqual(
            issue092.build_exec_arg(False),
            "-ExecCmds=Mordecai.Debug.DrawMeleeHitShapes")
        off_commands = ("Mordecai.Debug.DrawMeleeHitShapes 0,"
                        "Mordecai.Debug.DrawMeleeHitShapes")
        self.assertEqual(
            issue092.build_exec_arg(True),
            f"-ExecCmds={pb.quote_value(off_commands)}")

        default_plan = issue092.plan_for_mode(False)
        off_plan = issue092.plan_for_mode(True)
        self.assertEqual(next(s for s in default_plan if s.check == "draw_configuration").kind,
                         "infra")
        self.assertEqual(next(s for s in off_plan if s.check == "draw_configuration").proves,
                         ("AC-2",))
        default_acs = {ac for step in default_plan for ac in step.proves}
        off_acs = {ac for step in off_plan for ac in step.proves}
        self.assertEqual(default_acs, {"AC-1", "AC-4", "AC-5", "AC-8"})
        self.assertEqual(off_acs, {"AC-2", "AC-8"})
        self.assertTrue(any(step.check == "enemy_facing_arrows" for step in default_plan))
        self.assertIn("green player and TestDummy facing arrows",
                      issue092.SCREENSHOTS["hit"])
        self.assertIn("no melee debug overlay", issue092.SCREENSHOTS["enemy"])

    def test_plan_prints_without_claiming_us092(self):
        with mock.patch("sys.stdout") as out:
            self.assertEqual(issue092.main(["--plan"]), 0)
        text = "".join(call.args[0] for call in out.write.call_args_list if call.args)
        self.assertIn("`empty_space_swing`", text)
        self.assertIn("`enemy_hits_player`", text)
        self.assertNotIn("US-092", text)


class TestIssue092AgainstFake(unittest.TestCase):
    def play_attached(self, *, draw_off=False, world_class=CombatWorld, **world_kwargs):
        temp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(temp.cleanup)
        world = world_class(windup_s=0.05, attack_s=0.15, cooldown_s=0.15,
                            **world_kwargs)
        server = fb.FakeBridgeServer(world, token="issue092-token", shot_dir=temp.name).start()
        self.addCleanup(server.stop)
        run_dir = os.path.join(temp.name, "run")
        argv = ["--attach-port", str(server.port), "--token", "issue092-token",
                "--run-dir", run_dir]
        if draw_off:
            argv.append("--draw-off")
        with mock.patch.object(issue092, "HIT_TIMEOUT_S", 1.0), \
                mock.patch.object(issue092, "ENEMY_TIMEOUT_S", 4.0):
            code = issue092.main(argv)
        with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as stream:
            return code, json.load(stream), server

    def play_configuration(self, *, draw_off=False, applied=1):
        temp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(temp.cleanup)
        run_dir = os.path.join(temp.name, "run")
        argv = [
            "--test-exe-argv", json.dumps([sys.executable, FAKE_GAME]),
            "--test-skip-freshness",
            "--run-dir", run_dir,
        ]
        if draw_off:
            argv.append("--draw-off")

        def configuration_only(run):
            run.step_configuration()

        with mock.patch.object(issue092.Issue092Run, "steps", configuration_only), \
                mock.patch.object(issue092, "read_applied_cvar", return_value=applied):
            code = issue092.main(argv)
        with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as stream:
            return code, json.load(stream)

    @staticmethod
    def checks(report):
        return {check["name"]: check for check in report["checks"]}

    def test_default_launch_verifies_applied_value(self):
        code, report = self.play_configuration()
        self.assertEqual(code, 0)
        checks = self.checks(report)
        self.assertEqual(checks["draw_configuration"]["status"], "PASS")
        self.assertIn("-ExecCmds=Mordecai.Debug.DrawMeleeHitShapes",
                      report["command_line"])
        acs = {entry["id"]: entry for entry in report["acs"]}
        self.assertEqual(set(acs), {"AC-1", "AC-4", "AC-5", "AC-8"})
        self.assertTrue(all(entry["status"] == "NOT RUN" for entry in acs.values()), acs)
        self.assertTrue(all(entry["accepted"] is False for entry in acs.values()), acs)

    def test_off_launch_declares_only_off_mode_acs_and_accepts_none(self):
        code, report = self.play_configuration(draw_off=True, applied=0)
        self.assertEqual(code, 0)
        acs = {entry["id"]: entry for entry in report["acs"]}
        self.assertEqual(set(acs), {"AC-2", "AC-8"})
        self.assertEqual(acs["AC-2"]["status"], "PASS")
        self.assertEqual(acs["AC-8"]["status"], "NOT RUN")
        self.assertTrue(all(entry["accepted"] is False for entry in acs.values()), acs)
        self.assertIn('Mordecai.Debug.DrawMeleeHitShapes 0,'
                      'Mordecai.Debug.DrawMeleeHitShapes',
                      report["command_line"])

    def test_off_launch_fails_when_applied_cvar_is_not_zero(self):
        code, report = self.play_configuration(draw_off=True, applied=1)
        self.assertEqual(code, kit.EXIT_INFRA)
        check = self.checks(report)["draw_configuration"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("expected 0", check["detail"])
        ac = {entry["id"]: entry for entry in report["acs"]}["AC-2"]
        self.assertEqual(ac["status"], "FAIL")
        self.assertFalse(ac["accepted"])

    def test_attach_mode_skips_configuration_and_draw_off_note_but_gameplay_passes(self):
        with mock.patch.object(kit, "log") as log:
            code, report, server = self.play_attached(draw_off=True)
        self.assertEqual(code, 0)
        checks = self.checks(report)
        self.assertEqual(checks["draw_configuration"]["status"], "SKIP")
        self.assertIn("this harness did not launch the game",
                      checks["draw_configuration"]["detail"])
        for name in ("empty_space_swing", "player_hits_dummy", "enemy_facing_arrows",
                     "enemy_hits_player"):
            self.assertEqual(checks[name]["status"], "PASS", checks[name]["detail"])
        self.assertTrue(any("--draw-off has no effect" in str(call.args[0])
                            for call in log.call_args_list))
        commands = {request.get("cmd") for request in server.received}
        self.assertLessEqual(
            commands, {"ping", "state", "key", "mouse", "click", "screenshot", "quit"}
        )
        self.assertIn("mouse", commands)
        self.assertIn("click", commands)
        self.assertIn("key", commands)

    def test_empty_space_check_fails_when_no_attack_activates(self):
        code, report, _ = self.play_attached(attack_tag=False)
        self.assertEqual(code, 1)
        self.assertEqual(self.checks(report)["draw_configuration"]["status"], "SKIP")
        check = self.checks(report)["empty_space_swing"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("Mordecai.State.Attacking", check["detail"])

    def test_pre_issue17_enemies_fail_the_packaged_arrow_check(self):
        code, report, _ = self.play_attached(world_class=MissingEnemyArrowWorld)
        self.assertEqual(code, 1)
        check = self.checks(report)["enemy_facing_arrows"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("TestDummy: facing_arrow=None", check["detail"])
        self.assertIn("TestAttacker: facing_arrow=None", check["detail"])

    def test_step_hit_aims_toward_dummy_when_facing_away(self):
        code, report, server = self.play_attached(world_class=OffAxisFacingCombatWorld)
        self.assertEqual(code, 0, report["checks"])
        check = self.checks(report)["player_hits_dummy"]
        self.assertEqual(check["status"], "PASS", check["detail"])
        self.assertIn("yaw -75.2 -> 0.0 deg", check["detail"])
        commands = {request.get("cmd") for request in server.received}
        self.assertIn("mouse", commands)


if __name__ == "__main__":
    unittest.main()
