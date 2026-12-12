"""Tests for Scripts/package_playtest.py's cook list (offline: nothing is packaged, UAT never runs).

The package must cook every map a playtest launches: the front end, DevTestMap and the playtest
test maps (MovementTestMap, CombatTestMap, PlayerPostureTestMap, PickupProjectileTestMap,
L_VW_TileTest). DEFAULT_MAPS is that list. It must match
the +MapsToCook lines in Config/DefaultGame.ini (the editor's Package Project and UAT's fallback),
reach UAT's -map= argument with and without --all-maps, and contain the map of every
Scripts/playtests/*.py script.  /MordecaiCore is also always-cooked, so an iterative local package
can hide a map missing from the list: these tests enforce it instead.
Run: py Scripts/run_python_tests.py --pattern test_package_playtest.py
"""

import contextlib
import io
import os
import re
import sys
import unittest
from unittest import mock

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)
sys.dont_write_bytecode = True  # importing package_playtest must not leave Scripts/__pycache__

import package_playtest as pp  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_story as ps  # noqa: E402

DEFAULT_GAME_INI = os.path.join(pp.PROJECT_ROOT, "Config", "DefaultGame.ini")
PACKAGE_BAT = os.path.join(SCRIPTS, "Package.bat")
FRONT_END = "/Game/System/FrontEnd/Maps/L_LyraFrontEnd"
RE_MAPS_TO_COOK = re.compile(r'^([+\-.!]?)MapsToCook=\(FilePath="([^"]+)"\)\s*$')


def maps_to_cook():
    """[(op, path)] of every MapsToCook line in Config/DefaultGame.ini, in file order."""
    with open(DEFAULT_GAME_INI, encoding="utf-8-sig") as f:
        return [(m.group(1), m.group(2)) for m in
                (RE_MAPS_TO_COOK.match(line.strip()) for line in f) if m]


def map_arg(cmd):
    """The maps of UAT's -map= argument."""
    args = [a for a in cmd if a.startswith("-map=")]
    assert len(args) == 1, cmd
    return args[0][len("-map="):].split("+")


class TestDefaultMaps(unittest.TestCase):
    def test_the_default_cook_list(self):
        self.assertEqual(pp.DEFAULT_MAPS, [FRONT_END, pb.DEFAULT_MAP, pb.MOVEMENT_TEST_MAP,
                                           pb.COMBAT_TEST_MAP, pb.PLAYER_POSTURE_TEST_MAP,
                                           pb.PICKUP_PROJECTILE_TEST_MAP,
                                           pb.VW_TILE_TEST_MAP])
        for m in pb.TEST_MAPS:
            self.assertIn(m, pp.DEFAULT_MAPS)
        self.assertEqual(len(pp.DEFAULT_MAPS), len(set(pp.DEFAULT_MAPS)))
        # Map primary assets are scanned (AlwaysCook) under /Game/Maps and /MordecaiCore/Game/Maps
        for m in pp.DEFAULT_MAPS[1:]:
            self.assertTrue(m.startswith("/MordecaiCore/Game/Maps/"), m)
            self.assertNotIn(".", m.rsplit("/", 1)[-1], f"{m}: a package path, no .Object suffix")

    def test_default_game_ini_cooks_the_same_maps(self):
        lines = maps_to_cook()
        self.assertTrue(lines, f"no MapsToCook lines in {DEFAULT_GAME_INI}")
        self.assertEqual({op for op, _ in lines}, {"+"}, lines)  # only additions
        paths = [p for _, p in lines]
        self.assertEqual(len(paths), len(set(paths)), paths)
        self.assertEqual(set(paths), set(pp.DEFAULT_MAPS))

    def test_the_uat_command_names_every_default_map(self):
        for clean in (False, True):
            with self.subTest(clean=clean):
                cmd = pp.build_uat_command("Development", list(pp.DEFAULT_MAPS), clean)
                self.assertEqual(map_arg(cmd), pp.DEFAULT_MAPS)
                self.assertNotIn("-CookAll", cmd)
                self.assertEqual("-iterate" in cmd, not clean)
                self.assertIn("-clientconfig=Development", cmd)

    def test_all_maps_still_names_every_default_map(self):
        cmd = pp.build_uat_command("Development", [pp.ALL_MAPS_MARKER], False)
        self.assertEqual(map_arg(cmd), pp.DEFAULT_MAPS)
        for a in pp.ALL_MAPS_UAT_ARGS:
            self.assertIn(a, cmd)
        for m in pb.TEST_MAPS:
            self.assertIn(m, map_arg(cmd))

    def test_package_bat_uses_real_all_map_switches(self):
        with open(PACKAGE_BAT, encoding="utf-8") as stream:
            text = stream.read().lower()
        self.assertIn("-cookall", text)
        self.assertIn("-cookmapsonly", text)
        self.assertNotIn("-allmaps", text)

    def test_package_bat_preserves_uat_failure_and_skips_the_legacy_zip(self):
        with open(PACKAGE_BAT, encoding="utf-8") as stream:
            text = stream.read().lower()
        self.assertIn("setlocal enableextensions enabledelayedexpansion", text)
        self.assertIn('cmd /d /c call "%runuat%" buildcookrun', text)
        self.assertNotRegex(text, r'(?m)^call "%runuat%" buildcookrun')
        self.assertIn('set "uat_exit=!errorlevel!"', text)
        self.assertIn('if not "!uat_exit!"=="0" (', text)
        self.assertIn("packaging failed ^(exit code !uat_exit!^)", text)
        self.assertIn("call :skiplegacyzip", text)
        self.assertIn("zip skipped:", text)
        self.assertIn("packaging succeeded", text)
        self.assertNotIn("zip_exit", text)
        self.assertNotIn("post-package step failed", text)
        self.assertNotRegex(text, r"if\s+%errorlevel%\s+neq")

    def test_package_bat_zip_skipped_path_explicitly_succeeds(self):
        with open(PACKAGE_BAT, encoding="utf-8") as stream:
            text = stream.read().lower()
        skip_body = text.split(":skiplegacyzip", 1)[1]
        self.assertIn("zip skipped:", skip_body)
        self.assertIn("use the staged build as the package output.", skip_body)
        self.assertRegex(skip_body, r"(?m)^exit /b 0$")

    def test_every_playtest_script_map_is_cooked(self):
        scripts, errors = ps.discover()
        self.assertEqual(errors, [], "a playtest script does not import, so its map is unknown")
        self.assertTrue(scripts)
        for s in scripts:
            with self.subTest(script=s.name):
                if s.frontend:
                    self.assertIsNone(s.map)  # the front end: GameDefaultMap, always cooked
                else:
                    self.assertIn(s.map, pp.DEFAULT_MAPS,
                                  f"{s.name} launches {s.map}, which the package does not cook "
                                  "(add it to package_playtest.DEFAULT_MAPS and +MapsToCook)")

    def test_the_text_names_the_test_maps(self):
        for name in ("MovementTestMap", "CombatTestMap", "PlayerPostureTestMap",
                     "PickupProjectileTestMap",
                     "L_VW_TileTest"):
            self.assertIn(name, pp.__doc__)
        out = io.StringIO()
        with mock.patch.object(sys, "argv", ["package_playtest.py", "--help"]), \
                contextlib.redirect_stdout(out), self.assertRaises(SystemExit) as cm:
            pp.main()
        self.assertEqual(cm.exception.code, 0)
        help_text = " ".join(out.getvalue().split())
        self.assertIn(
            "front end, DevTestMap, MovementTestMap, CombatTestMap, PlayerPostureTestMap, "
            "PickupProjectileTestMap, L_VW_TileTest",
            help_text,
        )

    def test_dry_run_prints_the_maps_and_the_command(self):
        for extra, all_maps in (([], False), (["--all-maps"], True)):
            with self.subTest(all_maps=all_maps):
                out = io.StringIO()
                with mock.patch.object(sys, "argv", ["package_playtest.py", "--dry-run", *extra]), \
                        mock.patch.object(pp, "capture_git_state", return_value=None), \
                        contextlib.redirect_stdout(out), self.assertRaises(SystemExit) as cm:
                    pp.main()
                self.assertEqual(cm.exception.code, 0)
                text = out.getvalue()
                self.assertIn("-map=" + "+".join(pp.DEFAULT_MAPS), text)
                self.assertIn("Maps: " + ("ALL (-CookAll -CookMapsOnly) + " if all_maps else "")
                              + "+".join(pp.DEFAULT_MAPS), text)
                self.assertEqual("-CookAll" in text, all_maps)

    @unittest.skipUnless(os.name == "nt", "Windows junction/drive path semantics")
    def test_resolve_engine_dir_uses_realpath_and_env_override(self):
        import ntpath
        self.assertTrue(hasattr(pp, "resolve_engine_dir"), "package_playtest must expose resolve_engine_dir()")
        with mock.patch.object(os.path, "realpath", side_effect=lambda p: p.replace("C:\\Junction", "D:\\Real")):
            self.assertEqual(
                pp.resolve_engine_dir(project_root="C:\\Junction\\ProjectMordecai", env={}),
                ntpath.join("D:\\Real", "UnrealEngine"),
            )
            self.assertEqual(
                pp.resolve_engine_dir(project_root="C:\\Junction\\ProjectMordecai", env={"MORDECAI_ENGINE_DIR": "C:\\Junction\\CustomUE"}),
                "D:\\Real\\CustomUE",
            )
        # On this host, ENGINE_DIR must be resolved via realpath (no junction split)
        self.assertEqual(pp.ENGINE_DIR, os.path.realpath(pp.ENGINE_DIR))

    def test_default_command_has_build_and_no_prebuild_steps(self):
        import tempfile

        cmd = pp.build_uat_command("Development", list(pp.DEFAULT_MAPS), clean=True)
        self.assertIn("-build", cmd)
        self.assertNotIn("-nobuild", cmd)
        self.assertNotIn("-nocompileuat", cmd)
        self.assertNotIn("-iterate", cmd)

        seen_cmds = []
        with tempfile.TemporaryDirectory() as tmp:
            fake_build_info = os.path.join(tmp, "build_info.json")
            with mock.patch.object(sys, "argv", ["package_playtest.py", "--clean"]), \
                    mock.patch.object(pp, "BUILD_INFO", fake_build_info), \
                    mock.patch.object(pp, "LOG_DIR", tmp), \
                    mock.patch.object(pp, "ARCHIVE_DIR", tmp), \
                    mock.patch.object(pp, "capture_git_state", return_value={
                        "commit": "abc123", "branch": "cursor/test", "dirty": False,
                        "dirty_files": [], "dirty_count": 0, "dirty_fingerprint": "fp",
                    }), \
                    mock.patch.object(pp, "clean_archive_platform_dir", return_value=False), \
                    mock.patch.object(pp, "run_uat", side_effect=lambda c, _lp, append=False: (seen_cmds.append((list(c), append)), (0, [], [], 0))[1]), \
                    mock.patch.object(pp.os.path, "isfile", return_value=True), \
                    mock.patch.object(pp.os, "remove"), \
                    contextlib.redirect_stdout(io.StringIO()), self.assertRaises(SystemExit) as cm:
                pp.main()
            self.assertEqual(cm.exception.code, 0)
        self.assertEqual(len(seen_cmds), 1, f"Default main() must not run prebuild steps: {seen_cmds}")
        uat_cmd, append_flag = seen_cmds[0]
        self.assertFalse(append_flag)
        self.assertIn("-build", uat_cmd)
        self.assertNotIn("-nobuild", uat_cmd)
        self.assertNotIn("-nocompileuat", uat_cmd)

    def test_no_engine_changes_uses_nobuild_and_nocompileuat(self):
        cmd = pp.build_uat_command("Development", list(pp.DEFAULT_MAPS), clean=True, no_build=True)
        self.assertIn("-nobuild", cmd)
        self.assertIn("-nocompileuat", cmd)
        self.assertNotIn("-build", cmd)
        self.assertNotIn("-iterate", cmd)
        target_cmd = pp.build_target_command("LyraGame", "Development", no_engine_changes=True)
        self.assertIn("LyraGame", target_cmd)
        self.assertIn("Win64", target_cmd)
        self.assertIn("Development", target_cmd)
        self.assertIn("-NoEngineChanges", target_cmd)
        self.assertFalse(any(a.startswith("-Module=") for a in target_cmd), target_cmd)

    def test_no_engine_changes_builds_full_lyraeditor_and_lyragame_without_module(self):
        out = io.StringIO()
        with mock.patch.object(sys, "argv", ["package_playtest.py", "--dry-run", "--clean", "--no-engine-changes"]), \
                mock.patch.object(pp, "capture_git_state", return_value=None), \
                contextlib.redirect_stdout(out), self.assertRaises(SystemExit) as cm:
            pp.main()
        self.assertEqual(cm.exception.code, 0)
        text = out.getvalue()
        self.assertIn("LyraEditor Win64 Development", text)
        self.assertIn("LyraGame Win64 Development", text)
        self.assertIn("-NoEngineChanges", text)
        self.assertNotIn("-Module=", text, f"--no-engine-changes must build full LyraEditor without -Module: {text}")
        self.assertIn("-nocompileuat", text)
        self.assertIn("-nobuild", text)

    def test_main_wires_prebuild_before_uat_and_aborts_on_prebuild_failure(self):
        import tempfile

        seen_cmds = []

        def fake_run(c, _lp, append=False):
            seen_cmds.append((list(c), append))
            return (0, [], [], 0)

        with tempfile.TemporaryDirectory() as tmp:
            fake_build_info = os.path.join(tmp, "build_info.json")
            with mock.patch.object(sys, "argv", ["package_playtest.py", "--clean", "--no-engine-changes"]), \
                    mock.patch.object(pp, "BUILD_INFO", fake_build_info), \
                    mock.patch.object(pp, "LOG_DIR", tmp), \
                    mock.patch.object(pp, "ARCHIVE_DIR", tmp), \
                    mock.patch.object(pp, "capture_git_state", return_value={
                        "commit": "abc123", "branch": "cursor/test", "dirty": False,
                        "dirty_files": [], "dirty_count": 0, "dirty_fingerprint": "fp",
                    }), \
                    mock.patch.object(pp, "clean_archive_platform_dir", return_value=False), \
                    mock.patch.object(pp, "run_uat", side_effect=fake_run), \
                    mock.patch.object(pp.os.path, "isfile", return_value=True), \
                    mock.patch.object(pp.os, "remove"), \
                    contextlib.redirect_stdout(io.StringIO()), self.assertRaises(SystemExit) as cm:
                pp.main()
            self.assertEqual(cm.exception.code, 0)

        self.assertEqual(len(seen_cmds), 3, f"Expected 2 prebuild steps + 1 UAT step, got {len(seen_cmds)}")
        ed_cmd, ed_append = seen_cmds[0]
        game_cmd, game_append = seen_cmds[1]
        uat_cmd, uat_append = seen_cmds[2]
        self.assertFalse(ed_append)
        self.assertTrue(game_append)
        self.assertTrue(uat_append)
        for label, bcmd, target in (("editor", ed_cmd, "LyraEditor"), ("game", game_cmd, "LyraGame")):
            self.assertIn(target, bcmd, label)
            self.assertIn("-NoEngineChanges", bcmd, label)
            self.assertFalse(any(a.startswith("-Module=") for a in bcmd), f"{label} must not pass -Module: {bcmd}")
        self.assertIn("-nocompileuat", uat_cmd)
        self.assertIn("-nobuild", uat_cmd)
        self.assertNotIn("-build", uat_cmd)

        # Prebuild failure must abort before UAT runs.
        aborted_cmds = []
        with tempfile.TemporaryDirectory() as tmp:
            fake_build_info = os.path.join(tmp, "build_info.json")
            with mock.patch.object(sys, "argv", ["package_playtest.py", "--clean", "--no-engine-changes"]), \
                    mock.patch.object(pp, "BUILD_INFO", fake_build_info), \
                    mock.patch.object(pp, "LOG_DIR", tmp), \
                    mock.patch.object(pp, "ARCHIVE_DIR", tmp), \
                    mock.patch.object(pp, "capture_git_state", return_value={
                        "commit": "abc123", "branch": "cursor/test", "dirty": False,
                        "dirty_files": [], "dirty_count": 0, "dirty_fingerprint": "fp",
                    }), \
                    mock.patch.object(pp, "clean_archive_platform_dir", return_value=False), \
                    mock.patch.object(pp, "run_uat", side_effect=lambda c, _lp, append=False: (aborted_cmds.append(list(c)), (7, [], ["err"], 1))[1]), \
                    mock.patch.object(pp.os.path, "isfile", return_value=True), \
                    mock.patch.object(pp.os, "remove"), \
                    contextlib.redirect_stdout(io.StringIO()), self.assertRaises(SystemExit) as cm:
                pp.main()
        self.assertEqual(cm.exception.code, 7)
        self.assertEqual(len(aborted_cmds), 1, f"UAT must not run after first prebuild fails: {aborted_cmds}")


if __name__ == "__main__":
    unittest.main()
