"""Offline unit tests for US-104 Tier 4 playtest scripts (arena + front end)."""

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
            return code

    def test_arena_device_keycaps_passes_on_fake_bridge(self):
        world = fb.FakeWorld(map=kit.DEFAULT_MAP, experience=kit.DEFAULT_EXPERIENCE)
        world.device_switching = True
        code = self._run_script(us104.Us104DeviceKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)

    def test_frontend_device_keycaps_passes_on_fake_bridge(self):
        world = fb.FakeWorld(map="/Game/System/FrontEnd/Maps/L_LyraFrontEnd",
                             experience=kit.FRONTEND_EXPERIENCE)
        world.device_switching = True
        code = self._run_script(us104_fe.Us104FrontendKeycapsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)


if __name__ == "__main__":
    unittest.main()
