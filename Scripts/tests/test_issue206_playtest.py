"""Offline tests for issue206_restoration_heal_pop.py; no game or editor is launched."""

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

SCRIPT = os.path.join(SCRIPTS, "playtests", "issue206_restoration_heal_pop.py")
spec = importlib.util.spec_from_file_location("issue206_restoration_heal_pop", SCRIPT)
issue206 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(issue206)


class RestorationPopWorld(CombatWorld):
    """CombatWorld extended with player.damage_pops for offline testing of issue #206."""

    def __init__(self, *, emit_healing_pops=True, **kwargs):
        super().__init__(**kwargs)
        self.emit_healing_pops = emit_healing_pops
        self._pops = []
        self._heal_accum = 0.0

    def _hit_player(self, now):
        before = self.health
        super()._hit_player(now)
        taken = round(before - self.health)
        if taken > 0:
            self._pops.append({
                "amount": taken,
                "is_healing": False,
                "is_critical": False,
                "damage_type": "Mordecai.Damage.Physical.Slash",
                "world_location": [self.pos[0], self.pos[1], 92.0],
                "spawn_world_time": self.world_time,
            })

    def tick(self, dt):
        before = self.health
        super().tick(dt)
        healed = self.health - before
        if healed > 0.0 and self.emit_healing_pops:
            self._heal_accum += healed
            while self._heal_accum >= 8.0 - 1e-3:
                self._pops.append({
                    "amount": 8,
                    "is_healing": True,
                    "is_critical": False,
                    "damage_type": None,
                    "world_location": [self.pos[0], self.pos[1], 92.0],
                    "spawn_world_time": self.world_time,
                })
                self._heal_accum -= 8.0
            if self.health >= self.max_health - 1e-3 and self._heal_accum >= 0.5:
                amt = round(self._heal_accum)
                self._pops.append({
                    "amount": amt,
                    "is_healing": True,
                    "is_critical": False,
                    "damage_type": None,
                    "world_location": [self.pos[0], self.pos[1], 92.0],
                    "spawn_world_time": self.world_time,
                })
                self._heal_accum = 0.0

    def _s_player(self):
        player = super()._s_player()
        player["damage_pops"] = list(self._pops)
        return player


class TestIssue206Declarations(unittest.TestCase):
    def test_uses_issue_identifier_and_combat_map(self):
        self.assertEqual(issue206.Issue206Run.STORY, "ISSUE-206")
        self.assertEqual(issue206.Issue206Run.MAP, kit.COMBAT_TEST_MAP)
        checks = [s.check for s in issue206.PLAN]
        self.assertIn("attacker_damages_player", checks)
        self.assertIn("restoration_healing_pop", checks)
        self.assertIn("restoration_stops_after_expiry", checks)


class TestIssue206AgainstFake(unittest.TestCase):
    def _run(self, *, emit_healing_pops):
        temp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(temp.cleanup)
        world = RestorationPopWorld(
            emit_healing_pops=emit_healing_pops,
            windup_s=0.05,
            attack_s=0.15,
            cooldown_s=0.2,
            heal_per_s=24.0,
            restoration_s=0.8,
        )
        server = fb.FakeBridgeServer(world, token="issue206-token", shot_dir=temp.name).start()
        self.addCleanup(server.stop)
        run_dir = os.path.join(temp.name, "run")
        argv = ["--attach-port", str(server.port), "--token", "issue206-token",
                "--run-dir", run_dir]
        with mock.patch.object(issue206, "DAMAGE_TIMEOUT_S", 3.0), \
                mock.patch.object(issue206, "HEAL_POP_TIMEOUT_S", 2.0), \
                mock.patch.object(issue206, "EXPIRE_TIMEOUT_S", 3.0), \
                mock.patch.object(issue206, "POST_EXPIRY_HOLD_S", 0.3):
            code = issue206.main(argv)
        with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as fh:
            return code, json.load(fh)

    def test_passes_when_restoration_emits_healing_pops(self):
        code, report = self._run(emit_healing_pops=True)
        self.assertEqual(code, 0, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["attacker_damages_player"], "PASS")
        self.assertEqual(by_name["restoration_healing_pop"], "PASS")
        self.assertEqual(by_name["restoration_stops_after_expiry"], "PASS")

    def test_fails_when_restoration_emits_no_healing_pops(self):
        code, report = self._run(emit_healing_pops=False)
        self.assertEqual(code, 1, report)
        by_name = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(by_name["attacker_damages_player"], "PASS")
        self.assertEqual(by_name["restoration_healing_pop"], "FAIL")


if __name__ == "__main__":
    unittest.main()
