"""Offline unit tests for US-118 Tier 4 front-end playtest script (Scripts/playtests/us118_front_end.py)."""

import contextlib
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

import agent_bridge as ab  # noqa: E402
import fake_bridge as fb  # noqa: E402
import playtest_kit as kit  # noqa: E402
import us118_front_end as us118  # noqa: E402


class TestUs118FrontEndPlaytest(unittest.TestCase):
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

    def _run_script(self, world, *, with_relaunch=True, require_game_log=False):
        with fb.FakeBridgeServer(world) as srv, tempfile.TemporaryDirectory() as tmp:
            class _RunCls(us118.Us118FrontEndRun):
                pass

            _RunCls.require_game_log = require_game_log
            if with_relaunch:
                @contextlib.contextmanager
                def _relaunch_ctx():
                    rw = self._make_world()
                    with fb.FakeBridgeServer(rw) as rsrv:
                        rb = ab.Bridge.attach(rsrv.port, token=rsrv.token, run_dir=tmp, wait_ready=True, timeout=5.0)
                        try:
                            yield rb
                        finally:
                            rb.close()

                _RunCls.relaunch_factory = staticmethod(_relaunch_ctx)
            else:
                _RunCls.relaunch_factory = None

            code = kit.main(
                _RunCls,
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
        self.assertIn("action bar", detail)

    def test_fails_when_bound_action_bar_uses_fallback(self):
        world = self._make_world()
        world.mordecai_frontend_action_bar_using_fallback = True
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "title_ready_kbm")
        self.assertEqual(status, "FAIL")
        self.assertIn("action_bar_using_fallback", detail)

    def test_fails_when_expedition_action_bar_is_duplicated(self):
        world = self._make_world()
        world.mordecai_frontend_duplicate_exp_action_bar = True
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "open_expedition_select")
        self.assertEqual(status, "FAIL")
        self.assertIn("duplicate", detail)

    def test_mutation_fails_when_title_wraps(self):
        world = self._make_world()
        world.mordecai_frontend_title_wraps = True
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "title_no_wrap")
        self.assertEqual(status, "FAIL")
        self.assertIn("wrapped", detail)

    def test_mutation_fails_when_back_from_expedition_lands_on_quit(self):
        world = self._make_world()
        world.mordecai_frontend_back_lands_on_quit = True
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "expedition_back_to_title")
        self.assertEqual(status, "FAIL")
        self.assertIn("Quit", detail)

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
        self.assertIn("MovementTestMap", detail)

    def test_fails_when_island_intrudes_left_of_980(self):
        world = self._make_world()
        world.mordecai_frontend_island_x_min_1080 = 900.0
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "title_ready_kbm")
        self.assertEqual(status, "FAIL")
        self.assertIn("980", detail)

    def test_fails_on_forbidden_ue5_cl_and_show_replay(self):
        for bad in ("UE5-CL-123456", "Show Replay"):
            world = self._make_world()
            world.mordecai_frontend_forbidden_text = bad
            code, report = self._run_script(world)
            self.assertEqual(code, kit.EXIT_FAIL, f"expected FAIL for forbidden {bad!r}")
            status, detail = self._check_status(report, "title_ready_kbm")
            self.assertEqual(status, "FAIL")
            self.assertIn("forbidden", detail)

    def test_fails_on_invented_loading_tip(self):
        world = self._make_world()
        world.mordecai_frontend_loading_tip = "Press SpaceBar to dodge."
        code, report = self._run_script(world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "start_arena_and_loading")
        self.assertEqual(status, "FAIL")
        self.assertIn("LoadingScreen", detail)

    def test_fails_when_required_game_log_is_missing(self):
        world = self._make_world()
        code, report = self._run_script(world, require_game_log=True)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "start_arena_and_loading")
        self.assertEqual(status, "FAIL")
        self.assertIn("game.log missing", detail)


if __name__ == "__main__":
    unittest.main()
