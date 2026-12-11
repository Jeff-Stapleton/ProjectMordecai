"""Offline unit tests for US-104 Tier 4 playtest scripts (arena + front end)."""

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

import fake_bridge as fb  # noqa: E402
import playtest_kit as kit  # noqa: E402
import us104_device_keycaps as us104  # noqa: E402
import us104_frontend_keycaps as us104_fe  # noqa: E402


class TestUs104Playtests(unittest.TestCase):
    def _run_script(self, run_cls, world):
        with fb.FakeBridgeServer(world) as srv, tempfile.TemporaryDirectory() as tmp:
            code = kit.main(
                run_cls,
                [
                    "--attach-port", str(srv.port),
                    "--token", srv.token,
                    "--run-dir", tmp,
                ],
            )
            report_path = os.path.join(tmp, "report.json")
            report = None
            if os.path.isfile(report_path):
                with open(report_path, encoding="utf-8") as fh:
                    report = json.load(fh)
            return code, report

    def _check_status(self, report, check_name):
        for c in (report or {}).get("checks") or []:
            if c.get("name") == check_name:
                return c.get("status"), c.get("detail") or ""
        return None, ""

    def test_arena_device_keycaps_passes_on_fake_bridge(self):
        world = fb.FakeWorld(map=kit.DEFAULT_MAP, experience=kit.DEFAULT_EXPERIENCE)
        world.device_switching = True
        code, report = self._run_script(us104.Us104DeviceKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)
        self.assertEqual(self._check_status(report, "switch_to_gamepad")[0], "PASS")

    def test_arena_fails_on_stale_kbm_keycap_in_gamepad_mode(self):
        world = fb.FakeWorld(map=kit.DEFAULT_MAP, experience=kit.DEFAULT_EXPERIENCE)
        world.device_switching = True
        world.stale_kbm_keycap_on_gamepad = True
        code, report = self._run_script(us104.Us104DeviceKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "switch_to_gamepad")
        self.assertEqual(status, "FAIL")
        self.assertIn("device_family", detail)

    def test_arena_fails_when_pad_hint_reads_inventory(self):
        world = fb.FakeWorld(map=kit.DEFAULT_MAP, experience=kit.DEFAULT_EXPERIENCE)
        world.device_switching = True
        world.pad_hint_stays_inventory = True
        code, report = self._run_script(us104.Us104DeviceKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "switch_to_gamepad")
        self.assertEqual(status, "FAIL")
        self.assertIn("Inventory", detail)

    def test_arena_fails_when_stone_skin_bound_on_gamepad(self):
        world = fb.FakeWorld(map=kit.DEFAULT_MAP, experience=kit.DEFAULT_EXPERIENCE)
        world.device_switching = True
        world.stone_skin_bound_on_gamepad = True
        # Even if another widget is unbound, Stone Skin must be identified by widget name.
        world.extra_unbound_decoy_on_gamepad = True
        code, report = self._run_script(us104.Us104DeviceKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "switch_to_gamepad")
        self.assertEqual(status, "FAIL")
        self.assertIn("SpellCooldownC.SlotKeycap", detail)

    def test_frontend_device_keycaps_passes_on_fake_bridge(self):
        world = fb.FakeWorld(map="/Game/System/FrontEnd/Maps/L_LyraFrontEnd",
                             experience=kit.FRONTEND_EXPERIENCE)
        world.device_switching = True
        code, report = self._run_script(us104_fe.Us104FrontendKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)
        self.assertEqual(self._check_status(report, "frontend_gamepad_switch")[0], "PASS")

    def test_frontend_fails_when_gamepad_action_widgets_empty(self):
        world = fb.FakeWorld(map="/Game/System/FrontEnd/Maps/L_LyraFrontEnd",
                             experience=kit.FRONTEND_EXPERIENCE)
        world.device_switching = True
        world.frontend_action_widgets_override = []
        code, report = self._run_script(us104_fe.Us104FrontendKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, _ = self._check_status(report, "frontend_gamepad_switch")
        self.assertEqual(status, "FAIL")

    def test_frontend_fails_when_gamepad_action_widget_has_non_stock_icon(self):
        world = fb.FakeWorld(map="/Game/System/FrontEnd/Maps/L_LyraFrontEnd",
                             experience=kit.FRONTEND_EXPERIENCE)
        world.device_switching = True
        world.frontend_action_widgets_override = [
            {
                "name": "InputActionWidget",
                "class": "InputActionWidget_C",
                "display_text": "",
                "icon_asset": "/Game/UI/Custom/NotStock.NotStock",
                "has_icon": True,
            }
        ]
        code, report = self._run_script(us104_fe.Us104FrontendKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, _ = self._check_status(report, "frontend_gamepad_switch")
        self.assertEqual(status, "FAIL")


    def test_frontend_device_keycaps_passes_on_mordecai_title_screen(self):
        world = fb.FakeWorld(map="/Game/System/FrontEnd/Maps/L_LyraFrontEnd",
                             experience=kit.FRONTEND_EXPERIENCE)
        world.device_switching = True
        world.simulate_mordecai_frontend = True
        world.frontend_action_widgets_override = []
        code, report = self._run_script(us104_fe.Us104FrontendKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)
        self.assertEqual(self._check_status(report, "frontend_gamepad_switch")[0], "PASS")
        self.assertEqual(self._check_status(report, "frontend_kbm_restore")[0], "PASS")


if __name__ == "__main__":
    unittest.main()
