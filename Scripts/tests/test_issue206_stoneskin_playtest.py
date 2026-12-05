"""Offline tests for issue206_stoneskin_reduction.py; no game or editor is launched."""

import importlib.util
import json
import os
import sys
import tempfile
import unittest
from unittest import mock

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import playtest_kit as kit  # noqa: E402
from tests import fake_bridge as fb  # noqa: E402
from tests.test_us054_combat_playtest import CombatWorld  # noqa: E402

SCRIPT = os.path.join(SCRIPTS, "playtests", "issue206_stoneskin_reduction.py")
spec = importlib.util.spec_from_file_location("issue206_stoneskin_reduction", SCRIPT)
ss = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ss)


class StoneSkinWorld(CombatWorld):
    """CombatWorld extended with Stone Skin (R) flat damage reduction and damage_pops."""

    def __init__(
        self,
        *,
        stoneskin_reduction=5.0,
        stoneskin_duration_s=10.0,
        emit_control_pop=True,
        control_pop_override=None,
        emit_stoneskin_pop=True,
        stoneskin_pop_override=None,
        **kwargs,
    ):
        super().__init__(**kwargs)
        self.stoneskin_reduction = stoneskin_reduction
        self.stoneskin_duration_s = stoneskin_duration_s
        self.emit_control_pop = emit_control_pop
        self.control_pop_override = control_pop_override
        self.emit_stoneskin_pop = emit_stoneskin_pop
        self.stoneskin_pop_override = stoneskin_pop_override
        self._pops = []

    def _on_key_pressed(self, key):
        if self.ready and not self.menu_open and not self.is_dead and key == "R":
            if self.spell_points >= 4.0:
                now = self.real_time()
                self.spell_points -= 4.0
                self.timed_tags[ss.TAG_CASTING] = now + 0.05
                self.timed_tags[ss.TAG_STONE_SKIN] = now + self.stoneskin_duration_s
            return
        super()._on_key_pressed(key)

    def _hit_player(self, now):
        if self.is_dead:
            return
        raw_damage = self.hit_damage
        has_ss = ss.TAG_STONE_SKIN in self.timed_tags
        reduction = self.stoneskin_reduction if has_ss else 0.0
        actual = max(0.0, raw_damage - reduction)
        self.health = max(0.0, self.health - actual)
        should_emit = self.emit_stoneskin_pop if has_ss else self.emit_control_pop
        if should_emit:
            override = self.stoneskin_pop_override if has_ss else self.control_pop_override
            pop_amount = round(actual) if override is None else override
            self._pops.append({
                "amount": pop_amount,
                "is_healing": False,
                "is_critical": False,
                "damage_type": "Mordecai.Damage.Physical.Slash",
                "world_location": [self.pos[0], self.pos[1], 92.0],
                "spawn_world_time": self.world_time,
            })
        if self.health <= 0.0:
            self.is_dead = True

    def _s_player(self):
        player = super()._s_player()
        player["damage_pops"] = list(self._pops)
        return player


class TestIssue206StoneSkinDeclarations(unittest.TestCase):
    def test_declarations_and_map(self):
        self.assertEqual(ss.Issue206StoneSkinRun.STORY, "ISSUE-206")
        self.assertEqual(ss.Issue206StoneSkinRun.MAP, kit.COMBAT_TEST_MAP)
        self.assertEqual(ss.Issue206StoneSkinRun.RUN_SUFFIX, "issue206_stoneskin")
        checks = [s.check for s in ss.PLAN]
        self.assertIn("control_hit_without_stoneskin", checks)
        self.assertIn("cast_stoneskin", checks)
        self.assertIn("stoneskin_hit_reduced", checks)


class TestIssue206StoneSkinAgainstFake(unittest.TestCase):
    def _run(
        self,
        *,
        stoneskin_reduction,
        stoneskin_duration_s=10.0,
        emit_control_pop=True,
        control_pop_override=None,
        emit_stoneskin_pop=True,
        stoneskin_pop_override=None,
    ):
        temp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(temp.cleanup)
        world = StoneSkinWorld(
            stoneskin_reduction=stoneskin_reduction,
            stoneskin_duration_s=stoneskin_duration_s,
            emit_control_pop=emit_control_pop,
            control_pop_override=control_pop_override,
            emit_stoneskin_pop=emit_stoneskin_pop,
            stoneskin_pop_override=stoneskin_pop_override,
            windup_s=0.05,
            attack_s=0.15,
            cooldown_s=0.2,
        )
        server = fb.FakeBridgeServer(world, token="ss-token", shot_dir=temp.name).start()
        self.addCleanup(server.stop)
        run_dir = os.path.join(temp.name, "run")
        argv = ["--attach-port", str(server.port), "--token", "ss-token",
                "--run-dir", run_dir]
        with mock.patch.object(ss, "DAMAGE_TIMEOUT_S", 4.0), \
                mock.patch.object(ss, "CAST_TIMEOUT_S", 2.0), \
                mock.patch.object(ss, "STABILIZE_S", 0.05):
            code = ss.main(argv)
        with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as fh:
            return code, json.load(fh)

    def test_passes_when_stoneskin_reduces_15_to_10(self):
        code, report = self._run(stoneskin_reduction=5.0)
        self.assertEqual(code, 0, report)
        by_name = {c["name"]: c for c in report["checks"]}
        self.assertEqual(by_name["control_hit_without_stoneskin"]["status"], "PASS")
        self.assertEqual(by_name["cast_stoneskin"]["status"], "PASS")
        self.assertEqual(by_name["stoneskin_hit_reduced"]["status"], "PASS")
        self.assertIn("stoneskin_damage=10", by_name["stoneskin_hit_reduced"]["detail"])
        self.assertIn("control_damage=15", by_name["stoneskin_hit_reduced"]["detail"])

    def test_fails_when_stoneskin_does_not_reduce_damage(self):
        code, report = self._run(stoneskin_reduction=0.0)
        self.assertEqual(code, 1, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["control_hit_without_stoneskin"], "PASS")
        self.assertEqual(by_name["cast_stoneskin"], "PASS")
        self.assertEqual(by_name["stoneskin_hit_reduced"], "FAIL")

    def test_fails_when_stoneskin_reduces_damage_to_zero_like_old_bp50(self):
        code, report = self._run(stoneskin_reduction=50.0, stoneskin_duration_s=1.0)
        self.assertEqual(code, 1, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["control_hit_without_stoneskin"], "PASS")
        self.assertEqual(by_name["stoneskin_hit_reduced"], "FAIL")

    def test_fails_when_control_hit_has_no_damage_pop(self):
        code, report = self._run(stoneskin_reduction=5.0, emit_control_pop=False)
        self.assertEqual(code, 1, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["control_hit_without_stoneskin"], "FAIL")

    def test_fails_when_control_hit_pop_amount_mismatches(self):
        code, report = self._run(stoneskin_reduction=5.0, control_pop_override=10)
        self.assertEqual(code, 1, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["control_hit_without_stoneskin"], "FAIL")

    def test_fails_when_stoneskin_hit_has_no_damage_pop(self):
        code, report = self._run(stoneskin_reduction=5.0, emit_stoneskin_pop=False)
        self.assertEqual(code, 1, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["control_hit_without_stoneskin"], "PASS")
        self.assertEqual(by_name["cast_stoneskin"], "PASS")
        self.assertEqual(by_name["stoneskin_hit_reduced"], "FAIL")


if __name__ == "__main__":
    unittest.main()
