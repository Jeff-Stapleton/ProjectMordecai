"""Offline unit tests for US-118 Tier 4 front-end playtest script (Scripts/playtests/us118_front_end.py)."""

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
import us118_front_end as us118  # noqa: E402


class TestUs118FrontEndPlaytest(unittest.TestCase):
    def _run_script(self, world):
        with fb.FakeBridgeServer(world) as srv, tempfile.TemporaryDirectory() as tmp:
            code = kit.main(
                us118.Us118FrontEndRun,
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

    def _make_world(self):
        world = fb.FakeWorld(
            map="/Game/System/FrontEnd/Maps/L_LyraFrontEnd",
            experience="B_LyraFrontEnd_Experience",
            enemies=(),
            pickups=(),
        )
        world.device_switching = True
        world.simulate_mordecai_frontend = True
        return world

    def test_full_front_end_flow_passes_on_fake_bridge(self):
        world = self._make_world()
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_PASS)
        for step in us118.PLAN:
            status, detail = self._check_status(report, step.check)
            self.assertEqual(status, "PASS", f"{step.check} failed: {detail}")

    def test_fails_when_bound_action_bar_entries_missing(self):
        world = self._make_world()
        world.mordecai_frontend_emit_action_bar = False
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "title_ready_kbm")
        self.assertEqual(status, "FAIL")
        self.assertIn("UCommonBoundActionBar", detail)

    def test_fails_when_quit_cancel_returns_focus_to_play_instead_of_quit(self):
        world = self._make_world()
        world.mordecai_frontend_quit_cancel_always_focuses_play = True
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "title_quit_cancel_from_quit")
        self.assertEqual(status, "FAIL")
        self.assertIn("Quit", detail)

    def test_fails_when_dev_playlists_missing(self):
        world = self._make_world()
        world.mordecai_frontend_include_dev_cards = False
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "open_expedition_select")
        self.assertEqual(status, "FAIL")
        self.assertIn("Movement Test", detail)


if __name__ == "__main__":
    unittest.main()
