"""Offline unit tests for Scripts/playtests/us108_pause_shell.py (US-242 / issue #242).

Subclasses fake_bridge.FakeWorld locally (without modifying fenced fake_bridge.py)
to exercise keyboard Left/Right + Enter navigation across pause tabs, mouse tab click,
and gamepad RB/LB/B/Start through every tab. Never launches the game or editor.
"""

import io
import json
import os
import sys
import tempfile
import unittest
from unittest import mock

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
PLAYTESTS_DIR = os.path.join(SCRIPTS_DIR, "playtests")
for _p in (TESTS_DIR, SCRIPTS_DIR, PLAYTESTS_DIR):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import agent_bridge as ab  # noqa: E402
import fake_bridge as fb  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_kit as kit  # noqa: E402
import us108_pause_shell as us108  # noqa: E402

TOKEN = "us108-token"
TAB_IDS = [tid for tid, _ in us108.EXPECTED_TABS]


class PauseShellFakeWorld(fb.FakeWorld):
    """FakeWorld extension supporting keyboard Left/Right+Enter and US-108 widget boxes."""

    def __init__(self, **kwargs):
        kwargs.setdefault("i_closes_menu", True)
        super().__init__(**kwargs)
        self.focused_tab_idx = 0

    def _active_idx(self):
        return TAB_IDS.index(self.active_tab) if self.active_tab in TAB_IDS else 0

    def key_down(self, conn_id, key):
        if self.menu_open:
            if key == "Right":
                self.focused_tab_idx = (self.focused_tab_idx + 1) % len(TAB_IDS)
                return
            if key == "Left":
                self.focused_tab_idx = (self.focused_tab_idx - 1) % len(TAB_IDS)
                return
            if key == "Enter":
                self.active_tab = TAB_IDS[self.focused_tab_idx]
                self.last_tab = self.active_tab
                return
            if key == "Gamepad_RightShoulder":
                self.active_tab = TAB_IDS[(self._active_idx() + 1) % len(TAB_IDS)]
                self.last_tab = self.active_tab
                self.focused_tab_idx = self._active_idx()
                return
            if key == "Gamepad_LeftShoulder":
                self.active_tab = TAB_IDS[(self._active_idx() - 1) % len(TAB_IDS)]
                self.last_tab = self.active_tab
                self.focused_tab_idx = self._active_idx()
                return
            if key == "Gamepad_FaceButton_Right":
                super().key_down(conn_id, "Escape")
                super().key_up(conn_id, "Escape")
                return
        if not self.menu_open and key == "Gamepad_Special_Right":
            super().key_down(conn_id, "Escape")
            super().key_up(conn_id, "Escape")
            self.focused_tab_idx = self._active_idx()
            return
        was_open = self.menu_open
        super().key_down(conn_id, key)
        if not was_open and self.menu_open:
            self.focused_tab_idx = self._active_idx()

    def mouse_up(self, conn_id, x, y, button):
        hit = super().mouse_up(conn_id, x, y, button)
        self.focused_tab_idx = self._active_idx()
        return hit

    def buttons(self):
        out = []
        if self.menu_painted:
            for idx, (tid, name) in enumerate(us108.EXPECTED_TABS):
                cx = 560.0 + idx * 180.0
                out.append({
                    "id": tid,
                    "label": name,
                    "center": [cx, 248.0],
                    "size": [150.0, 56.0],
                    "enabled": True,
                    "action": ("tab", tid),
                    "widget": "pause",
                })
        return out

    def _s_widgets(self):
        widgets = [
            {
                "class": "MordecaiCombatHUDWidget",
                "name": "CombatHUD",
                "visible": True,
                "box": [0.0, 0.0, 1920.0, 1080.0],
                "texts": ["100 / 100"],
                "buttons": [],
            }
        ]
        if self.menu_painted:
            tab_buttons = [
                {
                    "id": tid,
                    "label": name,
                    "center": [560.0 + idx * 180.0, 248.0],
                    "box": [485.0 + idx * 180.0, 220.0, 150.0, 56.0],
                    "enabled": True,
                }
                for idx, (tid, name) in enumerate(us108.EXPECTED_TABS)
            ]
            texts = ["Paused"]
            if self.active_tab == "settings":
                texts.append("Coming Soon")
            elif self.active_tab == "inventory":
                texts.extend(["Inventory is empty.", "No resources stored."])
            widgets.append({
                "class": "MordecaiPauseMenuWidget",
                "name": "PauseMenu",
                "visible": True,
                "box": [0.0, 0.0, 1920.0, 1080.0],
                "texts": texts,
                "buttons": tab_buttons,
            })
            if self.active_tab == "inventory":
                filters = [
                    {
                        "id": f.lower(),
                        "label": f,
                        "center": [520.0 + i * 70.0, 340.0],
                        "box": [490.0 + i * 70.0, 325.0, 60.0, 30.0],
                        "enabled": True,
                    }
                    for i, f in enumerate(us108.EXPECTED_FILTERS)
                ]
                widgets.append({
                    "class": "MordecaiInventoryWidget",
                    "name": "Inventory",
                    "visible": True,
                    "box": [486.0, 298.0, 948.0, 540.0],
                    "texts": ["Inventory is empty.", "No resources stored."],
                    "buttons": filters,
                })
        return widgets

    def state(self, sections, radius=1500, include_all=False):
        st = super().state(sections, radius, include_all)
        if not sections or "game" in sections:
            st.setdefault("game", {})["viewport_size"] = [1920, 1080]
        if not sections or "pickups" in sections:
            st.setdefault("pickups", {})["prompt"] = {"hint_visible": True}
        if not sections or "pause_menu" in sections:
            pm = st.setdefault("pause_menu", {})
            pm["tabs"] = [{"id": tid, "name": name} for tid, name in us108.EXPECTED_TABS]
            pm["inventory_tab"] = {"list_placeholder": "Inventory is empty."}
        return st


class TestUs108Playtest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.tmp = self._tmp.name
        self.addCleanup(self._tmp.cleanup)
        self.log = io.StringIO()
        for module in (kit, ab, pb):
            prev = module.set_log_stream(self.log)
            self.addCleanup(module.set_log_stream, prev)
        patcher = mock.patch.object(ab, "SESSION_FILE", os.path.join(self.tmp, "session.json"))
        patcher.start()
        self.addCleanup(patcher.stop)
        self.run_dir = os.path.join(self.tmp, "run")

    def test_plan_is_valid(self):
        self.assertEqual(kit.plan_problems(us108.PauseShellPlaytest), [])

    def test_full_keyboard_mouse_and_gamepad_tour_passes(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(**kwargs)
        server = fb.FakeBridgeServer(world, token=TOKEN, shot_dir=self.tmp).start()
        self.addCleanup(server.stop)

        code = us108.main([
            "--attach-port", str(server.port),
            "--token", TOKEN,
            "--run-dir", self.run_dir,
        ])
        with open(os.path.join(self.run_dir, "report.json"), encoding="utf-8") as f:
            report = json.load(f)
        self.assertEqual(code, 0, f"Checks: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        for step in us108.PauseShellPlaytest.PLAN:
            self.assertEqual(statuses.get(step.check), "PASS", f"Step {step.check} failed: {report['checks']}")


if __name__ == "__main__":
    unittest.main()
