#!/usr/bin/env python3
"""US-104 front-end device-aware keycaps playtest (Tier 4, real input, L_LyraFrontEnd).

Boots the real front end (--frontend -> B_LyraFrontEnd_Experience) and verifies CommonInput
device-family switching between MouseAndKeyboard and Gamepad (XSX) via real Slate input events,
inspecting focus.input_type, focus.gamepad_name, and visible CommonActionWidget icons.
"""

import os
import sys

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-104"
TITLE = "US-104 front-end CommonInput switching (Tier 4, real input)"
RUN_SUFFIX = "us104_frontend"
TIMEOUT_S = 5.0
TAP_S = 0.1

SCREENSHOTS = {
    "frontend_kbm": "Front-end experience on MouseAndKeyboard",
    "frontend_gamepad": "Front-end experience after real gamepad input (XSX stock glyphs)",
    "frontend_kbm_restored": "Front-end experience after returning to MouseAndKeyboard",
}

PLAN = (
    Step("frontend_kbm_ready",
         "front end boots on MouseAndKeyboard with CommonInputPlatformSettings active",
         proves=("AC-104.2",)),
    Step("frontend_gamepad_switch",
         "tap Gamepad_DPad_Down -> focus.input_type=='Gamepad' and visible focus.action_widgets "
         "resolve to stock gamepad brushes",
         proves=("AC-104.2", "AC-104.5")),
    Step("frontend_kbm_restore",
         "tap keyboard Tab -> focus.input_type returns to MouseAndKeyboard with no gamepad "
         "action_widget brushes remaining",
         proves=("AC-104.2", "AC-104.5")),
)

XBOX_STOCK_BRUSH_PREFIX = "/Game/UI/Foundation/Platform/Input/GamepadXboxOne/T_XB1_"
PS_STOCK_BRUSH_PREFIX = "/Game/UI/Foundation/Platform/Input/GamepadPS4/T_PS4_"


def _expected_gamepad_brush_prefix(gamepad_name):
    upper = str(gamepad_name or "").upper()
    if any(tok in upper for tok in ("PS5", "PS4", "PLAYSTATION", "DUALSENSE", "DUALSHOCK")):
        return PS_STOCK_BRUSH_PREFIX
    return XBOX_STOCK_BRUSH_PREFIX


class Us104FrontendKeycapsRun(kit.PlaytestRun):
    STORY = STORY
    FEATURES = ("front_end_menu",)
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    FRONTEND = True
    EXPERIENCE = kit.FRONTEND_EXPERIENCE
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    SCRIPT = os.path.abspath(__file__)

    def __init__(self, args):
        super().__init__(args)
        self.focus_snapshots = {}

    def steps(self):
        self.step_kbm_ready()
        self.step_gamepad_switch()
        self.step_kbm_restore()

    def step_kbm_ready(self):
        def check(b):
            b.wait_until('focus.input_type=="MouseAndKeyboard"', timeout_s=TIMEOUT_S)
            focus = kit.section(b.state(["focus"]), "focus")
            self.focus_snapshots["kbm_start"] = focus
            return ("PASS",
                    f"front end on MouseAndKeyboard (gamepad_name={focus.get('gamepad_name')!r}, "
                    f"action_widgets={len(focus.get('action_widgets') or [])})",
                    None)

        self.measure("frontend_kbm_ready", check)
        self.shot("frontend_kbm")

    def step_gamepad_switch(self):
        def check(b):
            b.tap("Gamepad_DPad_Down", hold_s=TAP_S)
            b.wait_until('focus.input_type=="Gamepad"', timeout_s=TIMEOUT_S)
            focus = kit.section(b.state(["focus"]), "focus")
            self.focus_snapshots["gamepad"] = focus
            pad_name = str(focus.get("gamepad_name") or "")
            if not pad_name:
                return "FAIL", f"focus.gamepad_name empty after gamepad input: {focus}", None
            widgets = [w for w in (focus.get("action_widgets") or []) if isinstance(w, dict)]
            if not widgets:
                return ("FAIL",
                        f"expected visible front-end action_widgets on Gamepad ({pad_name}), got none: {focus}",
                        None)
            expected_prefix = _expected_gamepad_brush_prefix(pad_name)
            bad = [
                w for w in widgets
                if not w.get("has_icon") or not str(w.get("icon_asset") or "").startswith(expected_prefix)
            ]
            if bad:
                return ("FAIL",
                        f"front-end action_widgets did not resolve to stock gamepad brushes "
                        f"({expected_prefix}*): {bad}",
                        None)
            icons = [w.get("icon_asset") for w in widgets]
            return ("PASS",
                    f"front end switched to Gamepad (gamepad_name={pad_name!r}, "
                    f"action_widgets={len(widgets)}, stock icons={icons})",
                    None)

        self.measure("frontend_gamepad_switch", check)
        self.shot("frontend_gamepad")

    def step_kbm_restore(self):
        def check(b):
            b.tap("Tab", hold_s=TAP_S)
            b.wait_until('focus.input_type=="MouseAndKeyboard"', timeout_s=TIMEOUT_S)
            focus = kit.section(b.state(["focus"]), "focus")
            self.focus_snapshots["kbm_restored"] = focus
            widgets = [w for w in (focus.get("action_widgets") or []) if isinstance(w, dict)]
            stale_pad = [
                w for w in widgets
                if str(w.get("icon_asset") or "").startswith((XBOX_STOCK_BRUSH_PREFIX, PS_STOCK_BRUSH_PREFIX))
            ]
            if stale_pad:
                return ("FAIL",
                        f"front-end action_widgets retained gamepad brushes after KBM restore: {stale_pad}",
                        None)
            return ("PASS",
                    f"front end restored MouseAndKeyboard "
                    f"(action_widgets={len(widgets)}, no gamepad brushes)",
                    None)

        self.measure("frontend_kbm_restore", check)
        self.shot("frontend_kbm_restored")

    def report_extra(self):
        return {"focus_snapshots": self.focus_snapshots}


Run = Us104FrontendKeycapsRun


def main(argv=None):
    return kit.main(Us104FrontendKeycapsRun, argv)


if __name__ == "__main__":
    raise SystemExit(main())
