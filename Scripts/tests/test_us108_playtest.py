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

from PIL import Image, ImageDraw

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
    """FakeWorld extension supporting keyboard Left/Right+Enter, hover lift, and focus-ring screenshots."""

    def __init__(
        self,
        *,
        draw_focus_ring=True,
        hover_lifts=True,
        rb_stale_ring=False,
        keep_ring_after_mouse=False,
        reopen_missing_ring=False,
        blank_rgb_on_shot=None,
        **kwargs,
    ):
        kwargs.setdefault("i_closes_menu", True)
        super().__init__(**kwargs)
        self.focused_tab_idx = 0
        self.focus_visible = False
        self.hovered_tab_id = None
        self.draw_focus_ring = draw_focus_ring
        self.hover_lifts = hover_lifts
        self.rb_stale_ring = rb_stale_ring
        self.keep_ring_after_mouse = keep_ring_after_mouse
        self.reopen_missing_ring = reopen_missing_ring
        self.blank_rgb_on_shot = blank_rgb_on_shot or {}
        self.open_count = 0
        self.shot_count = 0

    def _active_idx(self):
        return TAB_IDS.index(self.active_tab) if self.active_tab in TAB_IDS else 0

    def _tab_box_1080(self, idx, tid):
        bx = 485.0 + idx * 180.0
        if tid == self.active_tab:
            top, h = 220.0, 56.0
        elif self.hover_lifts and tid == self.hovered_tab_id:
            top, h = 223.0, 53.0
        else:
            top, h = 226.0, 50.0
        return [bx, top, 150.0, h]

    def _tab_center_1080(self, idx, tid):
        bx, top, bw, h = self._tab_box_1080(idx, tid)
        return [bx + bw * 0.5, top + h * 0.5]

    def key_down(self, conn_id, key):
        if self.menu_open:
            if key == "Right":
                self.focused_tab_idx = (self.focused_tab_idx + 1) % len(TAB_IDS)
                self.focus_visible = True
                self.hovered_tab_id = None
                return
            if key == "Left":
                self.focused_tab_idx = (self.focused_tab_idx - 1) % len(TAB_IDS)
                self.focus_visible = True
                self.hovered_tab_id = None
                return
            if key == "Enter":
                self.active_tab = TAB_IDS[self.focused_tab_idx]
                self.last_tab = self.active_tab
                self.focus_visible = True
                return
            if key == "Gamepad_RightShoulder":
                prev_idx = self._active_idx()
                self.active_tab = TAB_IDS[(prev_idx + 1) % len(TAB_IDS)]
                self.last_tab = self.active_tab
                self.focused_tab_idx = prev_idx if self.rb_stale_ring else self._active_idx()
                self.focus_visible = True
                self.hovered_tab_id = None
                return
            if key == "Gamepad_LeftShoulder":
                self.active_tab = TAB_IDS[(self._active_idx() - 1) % len(TAB_IDS)]
                self.last_tab = self.active_tab
                self.focused_tab_idx = self._active_idx()
                self.focus_visible = True
                self.hovered_tab_id = None
                return
            if key == "Gamepad_FaceButton_Right":
                super().key_down(conn_id, "Escape")
                super().key_up(conn_id, "Escape")
                self.focus_visible = False
                self.hovered_tab_id = None
                return
        if not self.menu_open and key == "Gamepad_Special_Right":
            super().key_down(conn_id, "Escape")
            super().key_up(conn_id, "Escape")
            self.focused_tab_idx = self._active_idx()
            self.focus_visible = True
            self.hovered_tab_id = None
            return
        was_open = self.menu_open
        super().key_down(conn_id, key)
        if not was_open and self.menu_open:
            self.open_count += 1
            self.focused_tab_idx = self._active_idx()
            self.focus_visible = not (self.reopen_missing_ring and self.open_count >= 2)
            self.hovered_tab_id = None
        elif was_open and not self.menu_open:
            self.focus_visible = False
            self.hovered_tab_id = None

    def move_cursor(self, x, y):
        super().move_cursor(x, y)
        self.hovered_tab_id = None
        if self.menu_painted:
            for idx, tid in enumerate(TAB_IDS):
                bx, top, bw, h = self._tab_box_1080(idx, tid)
                if bx <= x <= bx + bw and top <= y <= top + h:
                    self.hovered_tab_id = tid
                    break

    def mouse_up(self, conn_id, x, y, button):
        hit = super().mouse_up(conn_id, x, y, button)
        self.focused_tab_idx = self._active_idx()
        self.focus_visible = bool(self.keep_ring_after_mouse)
        return hit

    def render_screenshot(self, path):
        self.shot_count += 1
        if self.shot_count in self.blank_rgb_on_shot:
            img = Image.new("RGB", (1920, 1080), self.blank_rgb_on_shot[self.shot_count])
            os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
            img.save(path)
            return
        img = Image.new("RGB", (1920, 1080), (22, 54, 52) if self.menu_painted else (90, 110, 85))
        draw = ImageDraw.Draw(img)
        draw.rectangle([32, 32, 460, 184], fill=(35, 70, 68), outline=(239, 226, 194), width=3)
        if self.menu_painted:
            draw.rectangle([460, 276, 1460, 860], fill=(30, 62, 60), outline=(15, 20, 24), width=3)
            for idx, tid in enumerate(TAB_IDS):
                bx, top, bw, h = self._tab_box_1080(idx, tid)
                x0, y0, x1, y1 = int(bx), int(top), int(bx + bw), int(top + h)
                fill = (251, 243, 225) if tid == self.active_tab else (34, 72, 70)
                draw.rectangle([x0, y0, x1, y1], fill=fill, outline=(15, 20, 24), width=3)
                if self.draw_focus_ring and self.focus_visible and idx == self.focused_tab_idx:
                    draw.rectangle([x0 - 5, y0 - 5, x1 + 5, y0 - 3], fill=(15, 20, 24))
                    draw.rectangle([x0 - 3, y0 - 3, x1 + 3, y0], fill=(255, 255, 255))
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
        img.save(path)

    def buttons(self):
        out = []
        if self.menu_painted:
            for idx, (tid, name) in enumerate(us108.EXPECTED_TABS):
                bx, top, bw, h = self._tab_box_1080(idx, tid)
                out.append({
                    "id": tid,
                    "label": name,
                    "center": [bx + bw * 0.5, top + h * 0.5],
                    "size": [bw, h],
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
                    "center": self._tab_center_1080(idx, tid),
                    "box": self._tab_box_1080(idx, tid),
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

    def test_covers_us242(self):
        self.assertIn("US-242", tuple(us108.PauseShellPlaytest.COVERS or ()))

    def _run_against(self, world, subdir, fail_on_shot=None):
        run_dir = os.path.join(self.tmp, subdir)
        server = fb.FakeBridgeServer(world, token=TOKEN, shot_dir=self.tmp).start()
        self.addCleanup(server.stop)
        shot_calls = {"n": 0}

        def render_shot(path):
            yield
            shot_calls["n"] += 1
            if fail_on_shot is not None and shot_calls["n"] == fail_on_shot:
                return {"error": "screenshot_failed", "message": "injected screenshot failure"}
            world.render_screenshot(path)
            return {"path": path, "bytes": os.path.getsize(path)}

        server._screenshot = render_shot
        code = us108.main([
            "--attach-port", str(server.port),
            "--token", TOKEN,
            "--run-dir", run_dir,
        ])
        with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
            report = json.load(f)
        return code, report

    def test_full_keyboard_mouse_and_gamepad_tour_passes(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(**kwargs)
        code, report = self._run_against(world, "run_pass")
        self.assertEqual(code, 0, f"Checks: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        for step in us108.PauseShellPlaytest.PLAN:
            self.assertEqual(statuses.get(step.check), "PASS", f"Step {step.check} failed: {report['checks']}")

    def test_fails_when_focus_ring_is_missing(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(draw_focus_ring=False, **kwargs)
        code, report = self._run_against(world, "run_no_ring")
        self.assertEqual(code, 1, f"Missing focus ring must fail playtest: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(statuses.get("ring_on_open"), "FAIL", statuses)
        self.assertEqual(statuses.get("ring_after_kb_nav"), "FAIL", statuses)
        self.assertEqual(statuses.get("esc_reopen_ring"), "FAIL", statuses)

    def test_fails_when_hover_does_not_lift(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(hover_lifts=False, **kwargs)
        code, report = self._run_against(world, "run_no_hover")
        self.assertEqual(code, 1, f"Missing hover lift must fail playtest: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(statuses.get("hover_lift_feats"), "FAIL", statuses)

    def test_fails_when_gamepad_rb_leaves_ring_on_previous_tab(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(rb_stale_ring=True, **kwargs)
        code, report = self._run_against(world, "run_stale_rb_ring")
        self.assertEqual(code, 1, f"Stale RB focus ring on previous tab must fail playtest: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(statuses.get("ring_after_gp_rb"), "FAIL", statuses)

    def test_fails_when_ring_stays_visible_after_mouse_click(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(keep_ring_after_mouse=True, **kwargs)
        code, report = self._run_against(world, "run_ring_after_mouse")
        self.assertEqual(code, 1, f"Ring still visible after mouse click must fail: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(statuses.get("ring_hidden_after_mouse"), "FAIL", statuses)

    def test_fails_when_mouse_click_frame_is_blank_or_uniform(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        # Shot #5 is the Feats mouse-click screenshot checked by ring_hidden_after_mouse.
        for label, rgb in (("black", (0, 0, 0)), ("grey", (120, 120, 120))):
            with self.subTest(frame=label):
                world = PauseShellFakeWorld(blank_rgb_on_shot={5: rgb}, **kwargs)
                code, report = self._run_against(world, f"run_blank_{label}")
                self.assertEqual(code, 1, f"Blank {label} frame must fail ring_hidden_after_mouse: {report['checks']}")
                statuses = {c["name"]: c["status"] for c in report["checks"]}
                self.assertEqual(statuses.get("ring_hidden_after_mouse"), "FAIL", statuses)

    def test_failed_shot_skips_dependent_ring_check_instead_of_reading_previous_frame(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        # Shot #3 is the Inventory screenshot checked by ring_after_kb_nav.
        world = PauseShellFakeWorld(**kwargs)
        code, report = self._run_against(world, "run_failed_shot", fail_on_shot=3)
        self.assertNotEqual(code, 0, f"Failed screenshot must not exit 0: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(
            statuses.get("ring_after_kb_nav"),
            "SKIP",
            f"Dependent ring check must SKIP when its shot failed instead of reading previous frame: {statuses}",
        )

    def test_failed_esc_reopen_ring_skips_gamepad_tour(self):
        kwargs = dict(fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP])
        world = PauseShellFakeWorld(reopen_missing_ring=True, **kwargs)
        code, report = self._run_against(world, "run_reopen_no_ring")
        self.assertEqual(code, 1, f"Missing focus ring on reopen must fail: {report['checks']}")
        statuses = {c["name"]: c["status"] for c in report["checks"]}
        self.assertEqual(statuses.get("esc_reopen_ring"), "FAIL", statuses)
        self.assertEqual(statuses.get("gp_rb_inventory"), "SKIP", statuses)
        self.assertEqual(statuses.get("ring_after_gp_rb"), "SKIP", statuses)

    @staticmethod
    def _find_step_helper_unpack_violations(source, filename="<test>"):
        import ast

        helpers = {"expect", "attempt", "shot", "_kb_step", "click_button", "press"}
        tree = ast.parse(source, filename=filename)

        def helper_name(node):
            if (
                isinstance(node, ast.Call)
                and isinstance(node.func, ast.Attribute)
                and isinstance(node.func.value, ast.Name)
                and node.func.value.id == "self"
                and node.func.attr in helpers
            ):
                return node.func.attr
            return None

        unpacked_count = 0
        violations = []
        for node in ast.walk(tree):
            if isinstance(node, ast.Assign):
                h = helper_name(node.value)
                if h is not None:
                    for target in node.targets:
                        if isinstance(target, ast.Tuple) and len(target.elts) == 2:
                            unpacked_count += 1
                        else:
                            violations.append(
                                f"line {node.lineno}: self.{h}(...) assigned to {ast.dump(target)} instead of (ok, _)"
                            )
            elif isinstance(node, ast.AnnAssign) and node.value is not None:
                h = helper_name(node.value)
                if h is not None:
                    violations.append(
                        f"line {node.lineno}: self.{h}(...) assigned to annotated single target {ast.dump(node.target)}"
                    )
            elif isinstance(node, (ast.If, ast.While)):
                h = helper_name(node.test)
                if h is not None:
                    violations.append(
                        f"line {node.lineno}: self.{h}(...) used directly as boolean condition (always truthy tuple)"
                    )
            elif isinstance(node, ast.UnaryOp) and isinstance(node.op, ast.Not):
                h = helper_name(node.operand)
                if h is not None:
                    violations.append(
                        f"line {node.lineno}: `not self.{h}(...)` negates an always-truthy (ok, data) tuple"
                    )
            elif isinstance(node, ast.BoolOp):
                for val in node.values:
                    h = helper_name(val)
                    if h is not None:
                        violations.append(
                            f"line {node.lineno}: boolean expression uses `self.{h}(...)` tuple directly instead of unpacked ok"
                        )
        return unpacked_count, violations

    def test_source_all_step_helper_calls_unpack_tuple(self):
        """Parse us108_pause_shell.py and fail if any step-helper result is assigned to a single name."""
        src_path = os.path.abspath(us108.__file__)
        with open(src_path, encoding="utf-8") as f:
            source = f.read()

        unpacked_count, violations = self._find_step_helper_unpack_violations(source, filename=src_path)
        self.assertEqual(violations, [], "Step-helper tuple unpacking violations:\n" + "\n".join(violations))
        self.assertGreaterEqual(
            unpacked_count,
            19,
            f"Expected at least 19 unpacked step-helper calls in us108_pause_shell.py, found {unpacked_count}",
        )

    def test_ast_guard_catches_unary_not_and_boolop_wrapping_helper_calls(self):
        bad_snippets = [
            ("if_not", "def f(self):\n    if not self.expect('a'):\n        pass\n"),
            ("if_boolop_and", "def f(self):\n    if ok and self.shot('a'):\n        pass\n"),
            ("assign_not", "def f(self):\n    x = not self.attempt('a', fn)\n"),
            ("assign_boolop_or", "def f(self):\n    x = flag or self.press('Escape')\n"),
        ]
        for label, code in bad_snippets:
            with self.subTest(case=label):
                _, violations = self._find_step_helper_unpack_violations(code)
                self.assertTrue(violations, f"AST guard must catch {label!r} wrapping a step-helper tuple")


if __name__ == "__main__":
    unittest.main()
