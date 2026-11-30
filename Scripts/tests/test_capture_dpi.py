"""Offline contract tests for DPI-aware playtest and marketing capture."""

import ast
import contextlib
import glob
import importlib
import io
import os
import sys
import unittest
from unittest import mock


SCRIPTS = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

try:
    import capture_dpi
except ImportError as error:  # RED on main: the shared helper does not exist yet.
    capture_dpi = None
    CAPTURE_DPI_IMPORT_ERROR = error
else:
    CAPTURE_DPI_IMPORT_ERROR = None


class FakeDpiBackend:
    def __init__(self):
        self.calls = 0

    def make_per_monitor_aware(self):
        self.calls += 1
        return "per-monitor"


class CaptureDpiContractCase(unittest.TestCase):
    def helper(self):
        if capture_dpi is None:
            self.fail(f"shared capture_dpi helper is missing: {CAPTURE_DPI_IMPORT_ERROR}")
        return capture_dpi

    def test_make_dpi_aware_is_idempotent_and_calls_windows_once(self):
        helper = self.helper()
        backend = FakeDpiBackend()
        with helper._isolated_awareness_for_test():
            first = helper.make_dpi_aware(platform_name="win32", backend=backend)
            second = helper.make_dpi_aware(platform_name="win32", backend=backend)
        self.assertEqual(first, "per-monitor")
        self.assertEqual(second, first)
        self.assertEqual(backend.calls, 1)

    def test_make_dpi_aware_is_a_noop_off_windows(self):
        helper = self.helper()
        backend = FakeDpiBackend()
        with helper._isolated_awareness_for_test():
            result = helper.make_dpi_aware(platform_name="linux", backend=backend)
        self.assertEqual(result, "not-windows")
        self.assertEqual(backend.calls, 0)

    def test_capture_preflight_fails_with_resolution_dpi_scale_and_monitor(self):
        helper = self.helper()
        with self.assertRaises(helper.CapturePreflightError) as raised:
            helper.capture_preflight(
                capture_size=(1280, 720),
                client_size=(1280, 720),
                dpi=144,
                monitor=r"\\.\DISPLAY1",
            )
        message = str(raised.exception)
        self.assertIn("1280x720", message)
        self.assertIn("144 DPI", message)
        self.assertIn("150%", message)
        self.assertIn(r"\\.\DISPLAY1", message)
        self.assertIn("1920x1080", message)

    def test_capture_preflight_passes_at_or_above_1080p(self):
        helper = self.helper()
        result = helper.capture_preflight(
            capture_size=(2560, 1440),
            client_size=(1920, 1080),
            dpi=144,
            monitor=r"\\.\DISPLAY1",
        )
        self.assertTrue(result["passed"])
        self.assertEqual(result["capture_size"], [2560, 1440])
        self.assertEqual(result["client_size"], [1920, 1080])

    def test_runtime_entry_points_import_the_shared_helper(self):
        entry_points = (
            "playtest_boot.py",
            "playtest_kit.py",
            "playtest_story.py",
            "agent_bridge.py",
            "mordecai_play_mcp.py",
            "explore_playtest.py",
            "capture_marketing_recap.py",
            "capture_us090_marketing.py",
            "capture_us096_marketing.py",
            "capture_us099_marketing.py",
            "tin_tally_gallery.py",
        )
        missing_import = []
        missing_first_call = []
        for relative in entry_points:
            with open(os.path.join(SCRIPTS, relative), encoding="utf-8") as stream:
                source = stream.read()
            if "capture_dpi" not in source:
                missing_import.append(relative)
                continue
            tree = ast.parse(source, filename=relative)
            main = next(
                (
                    node
                    for node in tree.body
                    if isinstance(node, ast.FunctionDef) and node.name == "main"
                ),
                None,
            )
            body = list(main.body if main else ())
            if body and isinstance(body[0], ast.Expr) and isinstance(
                body[0].value, ast.Constant
            ) and isinstance(body[0].value.value, str):
                body.pop(0)
            first = body[0] if body else None
            first_call = first.value if isinstance(first, (ast.Assign, ast.Expr)) else None
            if not (
                isinstance(first_call, ast.Call)
                and isinstance(first_call.func, ast.Attribute)
                and isinstance(first_call.func.value, ast.Name)
                and first_call.func.value.id == "capture_dpi"
                and first_call.func.attr == "make_dpi_aware"
            ):
                missing_first_call.append(relative)
        self.assertEqual(
            missing_import,
            [],
            "entry points missing the shared DPI helper: " + ", ".join(missing_import),
        )
        self.assertEqual(
            missing_first_call,
            [],
            "entry points do not initialize DPI first in main: "
            + ", ".join(missing_first_call),
        )

    def test_all_story_entry_points_use_the_dpi_aware_shared_runner(self):
        with open(os.path.join(SCRIPTS, "playtest_kit.py"), encoding="utf-8") as stream:
            runner = stream.read()
        self.assertTrue(
            "capture_dpi.make_dpi_aware(" in runner,
            "playtest_kit.main does not initialize the shared DPI helper",
        )
        story_scripts = sorted(glob.glob(os.path.join(SCRIPTS, "playtests", "*.py")))
        self.assertEqual(len(story_scripts), 23)
        missing = []
        for path in story_scripts:
            with open(path, encoding="utf-8") as stream:
                source = stream.read()
            if (
                "kit.main(" not in source
                and "capture_dpi.make_dpi_aware(" not in source
            ):
                missing.append(os.path.basename(path))
        self.assertEqual(missing, [], "story scripts bypass playtest_kit.main: " + ", ".join(missing))

    def test_marketing_launches_use_the_shared_1080p_preflight(self):
        with open(os.path.join(SCRIPTS, "agent_bridge.py"), encoding="utf-8") as stream:
            bridge = stream.read()
        self.assertTrue(
            "capture_dpi.capture_preflight_for_process(" in bridge,
            "Agent Bridge marketing launches do not run the shared capture preflight",
        )
        self.assertTrue(
            "mordecaimarketingcapture" in bridge.casefold(),
            "Agent Bridge does not detect marketing launches",
        )
        with open(os.path.join(SCRIPTS, "tin_tally_gallery.py"), encoding="utf-8") as stream:
            gallery = stream.read()
        self.assertTrue(
            "capture_dpi.capture_preflight_for_process(" in gallery,
            "Tin Tally gallery does not run the shared capture preflight",
        )

    def test_marketing_entry_points_map_preflight_failure_to_infra_exit(self):
        import agent_bridge

        message = (
            r"Capture preflight FAIL: capture 1280x720, client 1280x720, "
            r"144 DPI (150%), monitor \\.\DISPLAY1; requires at least 1920x1080"
        )
        cases = (
            ("capture_us090_marketing", "capture", ["--output-dir", "unused"]),
            ("capture_us096_marketing", "capture", ["--output-dir", "unused"]),
            ("capture_us099_marketing", "capture", ["--output-dir", "unused"]),
            (
                "capture_marketing_recap",
                "capture_feature",
                ["--output-root", "unused", "--feature", "us090"],
            ),
        )
        for module_name, callable_name, argv in cases:
            with self.subTest(module=module_name):
                module = importlib.import_module(module_name)
                stderr = io.StringIO()
                error = agent_bridge.BridgeError(
                    message,
                    kind="infra",
                    code="capture_preflight",
                )
                with mock.patch.object(module, callable_name, side_effect=error):
                    with contextlib.redirect_stderr(stderr):
                        exit_code = module.main(argv)
                self.assertEqual(exit_code, agent_bridge.EXIT_INFRA)
                self.assertIn(message, stderr.getvalue())


if __name__ == "__main__":
    unittest.main()
