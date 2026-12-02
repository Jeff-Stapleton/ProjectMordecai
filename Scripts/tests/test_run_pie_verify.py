"""Offline contracts for Tier-2 smoke-test selection."""

import contextlib
import io
import os
import sys
import types
import unittest
from unittest import mock


SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import playtest_boot as pb  # noqa: E402
import run_pie_verify as rpv  # noqa: E402


class TestMapSpecificDefaults(unittest.TestCase):
    def defaults(self, map_path):
        self.assertTrue(
            hasattr(rpv, "default_smoke_tests"),
            "run_pie_verify.default_smoke_tests is not implemented",
        )
        return rpv.default_smoke_tests(map_path)

    def test_vw_tile_map_runs_its_content_smoke_by_default(self):
        self.assertEqual(
            self.defaults(pb.VW_TILE_TEST_MAP),
            ["spawn", "hud", "test_maps", "vw_tiles"],
        )

    def test_other_test_maps_keep_the_any_map_defaults(self):
        self.assertEqual(
            self.defaults(pb.MOVEMENT_TEST_MAP),
            ["spawn", "hud", "test_maps"],
        )


class TestSmokeWorldSetup(unittest.TestCase):
    def test_setup_freezes_dev_test_maps_ambient_enemy_controllers(self):
        class FakeController:
            def __init__(self):
                self.stop_calls = 0
                self.tick_values = []

            def stop_movement(self):
                self.stop_calls += 1

            def set_actor_tick_enabled(self, enabled):
                self.tick_values.append(enabled)

        controllers = [FakeController(), FakeController()]
        world = types.SimpleNamespace(
            get_path_name=lambda: "/Game/Maps/DevTestMap.DevTestMap"
        )
        editor = types.SimpleNamespace(get_game_world=lambda: world)
        unreal = types.SimpleNamespace(
            UnrealEditorSubsystem=object(),
            MordecaiEnemyAIController=object(),
            get_editor_subsystem=lambda _kind: editor,
            GameplayStatics=types.SimpleNamespace(
                get_player_pawn=lambda actual_world, index: (
                    object() if actual_world is world and index == 0 else None
                ),
                get_all_actors_of_class=lambda actual_world, _kind: (
                    controllers if actual_world is world else []
                ),
            ),
        )
        output = io.StringIO()

        with (
            mock.patch.dict(sys.modules, {"unreal": unreal}),
            contextlib.redirect_stdout(output),
        ):
            exec(rpv.STABILIZE_SMOKE_WORLD_CODE, {})

        self.assertIn(
            "PIE_SMOKE_WORLD_STABILIZED: froze 2 ambient enemy controllers",
            output.getvalue(),
        )
        for controller in controllers:
            self.assertEqual(controller.stop_calls, 1)
            self.assertEqual(controller.tick_values, [False])


if __name__ == "__main__":
    unittest.main()
