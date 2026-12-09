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

    def test_pickups_script_fails_when_nametag_absent(self):
        class MissingTagWorld(fake_bridge.FakeWorld):
            def _actors(self, radius, include_all):
                actors = super()._actors(radius, include_all)
                for a in actors:
                    if a.get("kind") == "pickup":
                        a["text_labels"] = []
                return actors

        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            run_dir = os.path.join(tmp, "run")
            world = MissingTagWorld(obstacles=fake_bridge.DEVTESTMAP_OBSTACLES)
            world.device_switching = True
            server = fake_bridge.FakeBridgeServer(
                world, token="us110-missing-tag", shot_dir=tmp).start()
            try:
                code = us110_pickups.main([
                    "--attach-port", str(server.port),
                    "--token", "us110-missing-tag",
                    "--run-dir", run_dir,
                ])
                with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
                    rep = json.load(f)
                self.assertEqual(code, 1, rep.get("checks"))
                by_name = {c["name"]: c for c in rep.get("checks") or []}
                self.assertEqual(by_name["pickup_nametags"]["status"], "FAIL")
            finally:
                server.stop()

    def test_combat_script_fails_when_pop_widget_absent(self):
        class NoPopWidgetCombatWorld(fake_bridge.FakeWorld):
            def __init__(self):
                super().__init__(
                    map="/MordecaiCore/Game/Maps/CombatTestMap",
                    arena_walls=False,
                    enemies=[
                        {"label": "BP_MordecaiEnemy_TestDummy_C_0",
                         "class": "BP_MordecaiEnemy_TestDummy_C",
                         "location": [600.0, 600.0, 92.0],
                         "health": 200.0, "max_health": 200.0,
                         "posture": 100.0, "max_posture": 100.0},
                        {"label": "BP_MordecaiEnemy_TestAttacker_C_0",
                         "class": "BP_MordecaiEnemy_TestAttacker_C",
                         "location": [2100.0, 0.0, 92.0],
                         "health": 200.0, "max_health": 200.0,
                         "posture": 100.0, "max_posture": 100.0},
                    ],
                )
                self.damage_pops = []
                self.tick_t = 1.0

            def mouse_down(self, conn_id, x, y, button):
                res = super().mouse_down(conn_id, x, y, button)
                if button == "Left":
                    dummy = self.enemies[0]
                    dummy["health"] = max(0.0, dummy["health"] - 16.0)
                    dummy["posture"] = max(0.0, dummy["posture"] - 12.0)
                    self.tick_t += 1.0
                    self.damage_pops.append({
                        "amount": 16,
                        "damage_type": "Mordecai.Damage.Physical.Slash",
                        "is_healing": False,
                        "is_critical": False,
                        "spawn_world_time": self.tick_t,
                    })
                return res

            def _actors(self, radius, include_all):
                actors = super()._actors(radius, include_all)
                for a in actors:
                    if a.get("kind") == "enemy":
                        for e in self.enemies:
                            if e["label"] == a.get("label"):
                                a["posture"] = float(e["posture"])
                                a["max_posture"] = float(e["max_posture"])
                return actors

            def state(self, sections=None, radius=1500.0, include_all_actors=False):
                st = super().state(
                    sections=sections, radius=radius,
                    include_all_actors=include_all_actors)
                if "player" in st and isinstance(st["player"], dict):
                    st["player"]["damage_pops"] = list(self.damage_pops)
                if "widgets" in st and isinstance(st["widgets"], list):
                    # EnemyIndicator present, but NO UMordecaiDamagePopWidget rendered!
                    st["widgets"].append({
                        "class": "UMordecaiEnemyIndicatorWidget",
                        "name": "EnemyTag_0",
                        "visible": True,
                        "texts": ["TestDummy"],
                        "rect": {"x": 500, "y": 200, "w": 150, "h": 40},
                    })
                return st

        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            run_dir = os.path.join(tmp, "run")
            world = NoPopWidgetCombatWorld()
            server = fake_bridge.FakeBridgeServer(
                world, token="us110-no-pop-widget", shot_dir=tmp).start()
            try:
                code = us110_combat.main([
                    "--attach-port", str(server.port),
                    "--token", "us110-no-pop-widget",
                    "--run-dir", run_dir,
                ])
                with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
                    rep = json.load(f)
                self.assertEqual(code, 1, rep.get("checks"))
                by_name = {c["name"]: c for c in rep.get("checks") or []}
                self.assertEqual(by_name["kbm_hit_pop_and_tag"]["status"], "FAIL",
                                 by_name.get("kbm_hit_pop_and_tag"))
                self.assertIn("pop", (by_name["kbm_hit_pop_and_tag"].get("detail") or "").lower())
            finally:
                server.stop()

    def test_combat_script_plan_has_required_checks(self):
        names = [s.check for s in us110_combat.PLAN]
        for req in (
            "hud_ready",
            "kbm_hit_pop_and_tag",
            "gamepad_hit_pop",
            "typed_fireball_pop",
            "crit_pop_on_posture_break",
            "kill_dummy_unregisters_tag",
            "blocked_hit_pop",
            "heal_pop",
            "death_respawn_revives_enemy_tag",
        ):
            self.assertIn(req, names)


if __name__ == "__main__":
    unittest.main()
