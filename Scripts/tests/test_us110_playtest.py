"""Offline unit tests for US-110 Tier 4 playtest scripts (no game/editor launched)."""

import json
import os
import sys
import tempfile
import unittest

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
PLAYTESTS_DIR = os.path.join(SCRIPTS_DIR, "playtests")
for p in (SCRIPTS_DIR, PLAYTESTS_DIR, TESTS_DIR):
    if p not in sys.path:
        sys.path.insert(0, p)

import fake_bridge  # noqa: E402
import us110_world_labels_combat as us110_combat  # noqa: E402
import us110_world_labels_pickups as us110_pickups  # noqa: E402


class TestUs110Playtests(unittest.TestCase):
    def test_pickups_script_passes_on_fake_bridge(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            run_dir = os.path.join(tmp, "run")
            world = fake_bridge.FakeWorld(obstacles=fake_bridge.DEVTESTMAP_OBSTACLES)
            world.device_switching = True
            server = fake_bridge.FakeBridgeServer(
                world, token="us110-test-token", shot_dir=tmp).start()
            try:
                code = us110_pickups.main([
                    "--attach-port", str(server.port),
                    "--token", "us110-test-token",
                    "--run-dir", run_dir,
                ])
                with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
                    rep = json.load(f)
                self.assertEqual(code, 0, rep.get("checks"))
            finally:
                server.stop()

    def test_combat_script_plan_has_required_checks(self):
        names = [s.check for s in us110_combat.PLAN]
        self.assertIn("hud_ready", names)
        self.assertIn("kbm_hit_pop_and_tag", names)
        self.assertIn("gamepad_hit_pop", names)
        self.assertIn("heal_pop", names)


if __name__ == "__main__":
    unittest.main()
