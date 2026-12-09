"""Offline unit tests for Scripts/verify_marketing_labels.py."""

import os
import sys
import tempfile
import unittest

SCRIPTS_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
for p in (SCRIPTS_DIR, TESTS_DIR):
    if p not in sys.path:
        sys.path.insert(0, p)

import agent_bridge  # noqa: E402
import fake_bridge  # noqa: E402
import verify_marketing_labels  # noqa: E402


class _MarketingWorld(fake_bridge.FakeWorld):
    def __init__(self, leak_indicator_after_hit=False):
        super().__init__(
            experience="B_MordecaiArenaExperience",
            map="/MordecaiCore/Game/Maps/CombatTestMap",
            pickups=[],
            enemies=fake_bridge.COMBAT_TEST_MAP_ENEMY_SPECS,
        )
        self.dummy_hp = 200.0
        self.hit_count = 0
        self.leak_indicator_after_hit = leak_indicator_after_hit

    def mouse_down(self, conn_id, x, y, button):
        self.hit_count += 1
        self.dummy_hp = max(0.0, self.dummy_hp - 16.0)
        return super().mouse_down(conn_id, x, y, button)

    def state(self, sections=None, radius=1500.0, include_all_actors=False):
        st = super().state(
            sections=sections, radius=radius, include_all_actors=include_all_actors,
        )
        if "game" in st:
            st["game"].update({
                "marketing_capture": True,
                "debug_draw_helpers_enabled": False,
                "melee_hit_shapes_enabled": False,
                "screen_messages_enabled": False,
                "marketing_presentation_clean": True,
            })
        if "actors" in st:
            st["actors"] = [{
                "name": "BP_MordecaiEnemy_TestDummy_C_0",
                "label": "TestDummy",
                "class": "BP_MordecaiEnemy_TestDummy_C",
                "kind": "enemy",
                "location": [400.0, 0.0, 100.0],
                "distance": 40.0,
                "health": {"current": self.dummy_hp, "max": 200.0},
                "is_dead": False,
                "widgets": [],
                "text_labels": [],
            }]
        if "widgets" in st:
            widgets = [{
                "class": "MordecaiCombatHUDWidget",
                "name": "HUD",
                "texts": [],
                "visible": True,
            }]
            if self.leak_indicator_after_hit and self.hit_count > 0:
                widgets.append({
                    "class": "MordecaiEnemyIndicatorWidget",
                    "name": "MordecaiEnemyIndicatorWidget_0",
                    "actor": "BP_MordecaiEnemy_TestDummy_C_0",
                    "texts": [],
                    "visible": True,
                })
            st["widgets"] = widgets
        return st


class TestVerifyMarketingLabels(unittest.TestCase):
    def _run(self, leak_indicator_after_hit=False):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            world = _MarketingWorld(leak_indicator_after_hit=leak_indicator_after_hit)
            server = fake_bridge.FakeBridgeServer(
                world, token="mkt-test-token", shot_dir=tmp,
            ).start()
            try:
                client = agent_bridge.Bridge.attach(
                    port=server.port, token="mkt-test-token",
                )
                try:
                    return verify_marketing_labels.run_proof(
                        client, commit_short="deadbeef",
                    )
                finally:
                    client.close()
            finally:
                server.stop()

    def test_passes_when_labels_stay_suppressed_before_and_after_hit(self):
        report = self._run(leak_indicator_after_hit=False)
        self.assertTrue(report["passed"], report)
        self.assertEqual(report["dummy_hp_delta"], 16)
        self.assertEqual(report["before_hit"]["enemy_indicator_widgets"], [])
        self.assertEqual(report["after_hit"]["enemy_indicator_widgets"], [])
        self.assertEqual(report["after_hit"]["text_label_violations"], [])

    def test_fails_when_enemy_indicator_leaks_after_hit(self):
        report = self._run(leak_indicator_after_hit=True)
        self.assertFalse(report["passed"])
        self.assertTrue(report["after_hit"]["enemy_indicator_widgets"])


if __name__ == "__main__":
    unittest.main()
