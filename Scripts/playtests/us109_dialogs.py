#!/usr/bin/env python3
"""US-109 Front-End Confirmation Dialog Playtest (Tier 4, real input, L_LyraFrontEnd).

Boots the real front end (--frontend -> B_LyraFrontEnd_Experience) and verifies UMordecaiConfirmationDialog
via real Slate keyboard and gamepad input:
  1. Boot L_LyraFrontEnd on MouseAndKeyboard.
  2. Navigate W_LyraFrontEnd to Quit Game: verify MordecaiConfirmationDialog appears on UI.Layer.Modal
     with exact title 'Exit Game', exact buttons ['Yes', 'No'] (risky LEFT / safe RIGHT primary),
     and safe default focus (focused_index == safe_button_index).
  3. Navigate focus Left -> Right via keyboard arrow keys (MouseAndKeyboard).
  4. Press Escape (Back) -> dialog closes safely and front end stays alive (game did NOT quit).
  5. Reopen Quit Game via Gamepad -> assert input_type == 'Gamepad', layer == 'UI.Layer.Modal',
     exact title/button labels, and safe default focus.
  6. Navigate Gamepad_DPad_Left -> Gamepad_DPad_Right, then press Gamepad_FaceButton_Right (B)
     -> dialog closes safely without quitting.
  7. Reopen Quit Game via Gamepad -> press Gamepad_FaceButton_Bottom (A) on the focused safe button ('No')
     -> dialog closes safely and front end keeps running.
"""

import os
import sys

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import agent_bridge as ab  # noqa: E402
import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-109"
TITLE = "US-109 front-end confirmation dialog playtest (Tier 4, real input)"
RUN_SUFFIX = "us109_dialogs"
FRONTEND = True
EXPERIENCE = kit.FRONTEND_EXPERIENCE
TIMEOUT_S = 5.0
TAP_S = 0.1

EXPECTED_TITLE = "Quit to desktop?"
EXPECTED_BUTTON_LABELS = ["Yes", "No"]
EXPECTED_LAYER = "UI.Layer.Modal"

SCREENSHOTS = {
    "frontend_start": "L_LyraFrontEnd before opening any dialog",
    "dialog_open_kbm": "Tin Tally MordecaiConfirmationDialog on UI.Layer.Modal (risky 'Yes' left, safe 'No' right focused)",
    "dialog_closed_kbm": "L_LyraFrontEnd after Escape safe-cancels the dialog without quitting",
    "dialog_open_gamepad": "Tin Tally MordecaiConfirmationDialog opened in Gamepad mode with safe default focus",
    "dialog_closed_gamepad": "L_LyraFrontEnd after gamepad B safe-cancels the dialog without quitting",
    "dialog_confirmed_safe_gamepad": "L_LyraFrontEnd after gamepad A activates the focused safe button ('No') without quitting",
}

PLAN = (
    Step(
        "frontend_ready",
        "boot L_LyraFrontEnd -> experience==B_LyraFrontEnd_Experience, MouseAndKeyboard active",
        proves=("AC-109.2",),
    ),
    Step(
        "title_no_wrap",
        "TitleScreen Up on Play stays Play (no wrap); Down x2 stays Quit (no wrap)",
        proves=("AC-109.2",),
    ),
    Step(
        "dialog_open_safe_default",
        "navigate Tin Tally TitleScreen to Quit (Gamepad_DPad_Down x2 + Gamepad_FaceButton_Bottom) -> "
        "MordecaiConfirmationDialog on UI.Layer.Modal with exact title 'Quit to desktop?', buttons ['Yes', 'No'] "
        "(risky LEFT plain, safe RIGHT primary), and safe default focus",
        proves=("AC-109.2",),
    ),
    Step(
        "dialog_focus_nav_kbm",
        "tap keyboard Left -> input_type switches to MouseAndKeyboard and focus moves to risky button (index 0); "
        "tap keyboard Right -> focus returns to safe button",
        proves=("AC-109.2",),
    ),
    Step(
        "dialog_back_cancels_kbm",
        "tap Escape -> MordecaiConfirmationDialog closes safely and front end remains running",
        proves=("AC-109.2",),
    ),
    Step(
        "dialog_open_gamepad",
        "reopen Quit dialog via Gamepad_DPad_Down x2 + Gamepad_FaceButton_Bottom -> "
        "input_type == Gamepad, layer == UI.Layer.Modal, exact title/buttons, safe default focus",
        proves=("AC-109.2",),
    ),
    Step(
        "dialog_focus_and_back_gamepad",
        "tap Gamepad_DPad_Left -> Gamepad_DPad_Right -> Gamepad_FaceButton_Right (B) -> dialog closes safely",
        proves=("AC-109.2",),
    ),
    Step(
        "dialog_confirm_safe_gamepad",
        "reopen Quit Game via Gamepad -> press Gamepad_FaceButton_Bottom (A) on focused safe button ('No') -> "
        "dialog cancels safely and front end keeps running",
        proves=("AC-109.2",),
    ),
)


def _find_title_screen(state):
    for w in state.get("widgets") or []:
        if isinstance(w, dict) and "mordecaititlescreenwidget" in str(w.get("class") or "").lower():
            return w
    return None


def _focused_title_label(title_widget):
    if not title_widget:
        return None
    title = title_widget.get("title") or {}
    for b in title.get("buttons") or title_widget.get("buttons") or []:
        if isinstance(b, dict) and b.get("focused"):
            return b.get("label")
    return None


def _find_dialog(state):
    for w in state.get("widgets") or []:
        if isinstance(w, dict) and "mordecaiconfirmationdialog" in str(w.get("class") or "").lower():
            return w
    return None


def _dialog_ready(state):
    dlg_w = _find_dialog(state)
    if not dlg_w:
        return False
    dlg = dlg_w.get("dialog") or {}
    return len(dlg.get("buttons") or []) >= 2 and dlg.get("focused_index") is not None


def verify_dialog_hint_bar_geometry(dlg):
    """Assert that the multi-button dialog hint bar rect lies strictly inside the dialog plate rect."""
    plate = dlg.get("plate_rect")
    hint = dlg.get("hint_bar_rect")
    if not (isinstance(plate, list) and len(plate) == 4 and plate[2] > 0 and plate[3] > 0):
        return False, f"dialog.plate_rect missing or invalid: {plate!r}"
    if not (isinstance(hint, list) and len(hint) == 4 and hint[2] > 0 and hint[3] > 0):
        return False, f"dialog.hint_bar_rect missing or invalid: {hint!r}"
    px, py, pw, ph = [float(v) for v in plate]
    hx, hy, hw, hh = [float(v) for v in hint]
    tol = 1.0
    if hx < px - tol or hy < py - tol or (hx + hw) > (px + pw + tol) or (hy + hh) > (py + ph + tol):
        return False, (
            f"dialog hint_bar_rect {hint} lies outside plate_rect {plate} "
            f"(hint_bottom={hy + hh:.1f} vs plate_bottom={py + ph:.1f})"
        )
    return True, f"hint_bar_rect={[round(v, 1) for v in hint]} inside plate_rect={[round(v, 1) for v in plate]}"


def _verify_dialog_layout(dlg_widget):
    dlg = dlg_widget.get("dialog") or {}
    title = dlg.get("title")
    if title != EXPECTED_TITLE:
        return False, f"expected dialog.title=={EXPECTED_TITLE!r}, got {title!r}"
    layer = dlg.get("layer")
    if layer != EXPECTED_LAYER:
        return False, f"expected dialog.layer=={EXPECTED_LAYER!r}, got {layer!r}"
    buttons = [b for b in (dlg.get("buttons") or []) if isinstance(b, dict)]
    labels = [b.get("label") for b in buttons]
    if labels != EXPECTED_BUTTON_LABELS:
        return False, f"expected exact button labels {EXPECTED_BUTTON_LABELS!r}, got {labels!r}"
    left_btn, right_btn = buttons[0], buttons[-1]
    left_cx = (left_btn.get("center") or [0])[0]
    right_cx = (right_btn.get("center") or [0])[0]
    if left_cx >= right_cx:
        return False, f"risky button ({left_btn.get('label')}, x={left_cx}) is not left of safe button ({right_btn.get('label')}, x={right_cx})"
    if left_btn.get("primary") is True or right_btn.get("primary") is not True:
        return False, f"expected risky=plain, safe=primary; got left={left_btn}, right={right_btn}"
    safe_idx = dlg.get("safe_button_index")
    focused_idx = dlg.get("focused_index")
    if safe_idx != len(buttons) - 1:
        return False, f"expected safe_button_index={len(buttons) - 1}, got {safe_idx}"
    if focused_idx != safe_idx:
        return False, f"expected safe default focus index={safe_idx}, got focused_index={focused_idx}"
    geom_ok, geom_detail = verify_dialog_hint_bar_geometry(dlg)
    if not geom_ok:
        return False, geom_detail
    return True, (
        f"title={title!r}, layer={layer!r}, buttons=[{left_btn.get('label')!r} (x={left_cx:.0f}) | "
        f"{right_btn.get('label')!r} (x={right_cx:.0f}, primary)], focused_index={focused_idx}, {geom_detail}"
    )


class Us109DialogsRun(kit.PlaytestRun):
    STORY = STORY
    COVERS = ()
    FEATURES = ("front_end_menu",)
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    FRONTEND = FRONTEND
    EXPERIENCE = EXPERIENCE
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    TAP_S = TAP_S
    SCRIPT = os.path.abspath(__file__)

    def __init__(self, args):
        super().__init__(args)
        self.dialog_open_kbm = False
        self.dialog_closed_kbm = False
        self.dialog_open_pad = False
        self.dialog_closed_pad = False
        self.dialog_confirmed_safe_pad = False
        self.dialog_snapshots = {}

    def steps(self):
        self.step_frontend_ready()
        self.step_title_no_wrap()
        self.step_open_kbm()
        self.step_focus_kbm()
        self.step_back_kbm()
        self.step_open_gamepad()
        self.step_focus_back_gamepad()
        self.step_confirm_safe_gamepad()

    def step_frontend_ready(self):
        def check():
            b = self.bridge
            b.wait_until('focus.input_type=="MouseAndKeyboard"', timeout_s=TIMEOUT_S)
            st = b.state(["game", "focus"])
            exp = kit.section(st, "game").get("experience")
            return "PASS", f"front end ready (experience={exp!r}, input_type=MouseAndKeyboard)", None

        self.attempt("frontend_ready", check)
        self.shot("frontend_start")

    def step_title_no_wrap(self):
        def check():
            b = self.bridge
            st = b.state(["widgets"])
            tw = _find_title_screen(st)
            if not tw:
                return "FAIL", "MordecaiTitleScreenWidget not found on front end", None
            initial = _focused_title_label(tw)
            if initial != "Play":
                return "FAIL", f"expected initial TitleScreen focus on 'Play', got {initial!r}", None
            b.tap("Up", hold_s=TAP_S)
            after_up = _focused_title_label(_find_title_screen(b.state(["widgets"])))
            if after_up != "Play":
                return "FAIL", f"TitleScreen wrapped on Up from Play -> {after_up!r}", None
            b.tap("Down", hold_s=TAP_S)
            after_down1 = _focused_title_label(_find_title_screen(b.state(["widgets"])))
            if after_down1 != "Quit":
                return "FAIL", f"Down from Play did not reach Quit (got {after_down1!r})", None
            b.tap("Down", hold_s=TAP_S)
            after_down2 = _focused_title_label(_find_title_screen(b.state(["widgets"])))
            if after_down2 != "Quit":
                return "FAIL", f"TitleScreen wrapped on Down from Quit -> {after_down2!r}", None
            b.tap("Up", hold_s=TAP_S)
            restored = _focused_title_label(_find_title_screen(b.state(["widgets"])))
            if restored != "Play":
                return "FAIL", f"Up from Quit did not return to Play (got {restored!r})", None
            return "PASS", "TitleScreen no-wrap verified (Up on Play->Play, Down x2->Quit, Up->Play)", None

        self.attempt("title_no_wrap", check)

    def _trigger_quit_dialog(self):
        b = self.bridge
        # Tin Tally TitleScreen has Play (0) and Quit (1), clamped (no wrap): 2x Down lands on Quit from any start focus.
        for _ in range(2):
            b.tap("Gamepad_DPad_Down", hold_s=TAP_S)
        b.tap("Gamepad_FaceButton_Bottom", hold_s=TAP_S)

    def step_open_kbm(self):
        def check():
            b = self.bridge
            self._trigger_quit_dialog()
            try:
                st = b.wait_for(_dialog_ready, timeout_s=TIMEOUT_S, sections=["widgets", "focus"])
            except ab.BridgeError as e:
                if e.code != "wait_for_timeout":
                    raise
                return "FAIL", f"MordecaiConfirmationDialog did not appear with focus within {TIMEOUT_S:g}s after activating Quit Game on front end", None
            dlg = _find_dialog(st)
            self.dialog_snapshots["first_open"] = dlg
            ok, detail = _verify_dialog_layout(dlg)
            if not ok:
                return "FAIL", detail, None
            self.dialog_open_kbm = True
            return "PASS", detail, None

        self.attempt("dialog_open_safe_default", check)
        self.shot("dialog_open_kbm", needs=self.dialog_open_kbm, needs_why="dialog did not open")

    def step_focus_kbm(self):
        def check():
            b = self.bridge
            b.tap("Left", hold_s=TAP_S)
            st_left = b.wait_for(
                lambda s: ((_find_dialog(s) or {}).get("dialog") or {}).get("focused_index") == 0
                and kit.section(s, "focus").get("input_type") == "MouseAndKeyboard",
                timeout_s=3.0,
                sections=["widgets", "focus"],
            )
            b.tap("Right", hold_s=TAP_S)
            st_right = b.wait_for(
                lambda s: ((_find_dialog(s) or {}).get("dialog") or {}).get("focused_index")
                == ((_find_dialog(s) or {}).get("dialog") or {}).get("safe_button_index"),
                timeout_s=3.0,
                sections=["widgets"],
            )
            idx_l = ((_find_dialog(st_left) or {}).get("dialog") or {}).get("focused_index")
            idx_r = ((_find_dialog(st_right) or {}).get("dialog") or {}).get("focused_index")
            return "PASS", f"keyboard Left->Right (MouseAndKeyboard) moved focus index {idx_l} -> {idx_r}", None

        self.attempt("dialog_focus_nav_kbm", check, needs=self.dialog_open_kbm, needs_why="dialog did not open")

    def step_back_kbm(self):
        def check():
            b = self.bridge
            b.tap("Escape", hold_s=TAP_S)
            try:
                b.wait_for(lambda s: _find_dialog(s) is None, timeout_s=TIMEOUT_S, sections=["widgets"])
            except ab.BridgeError as e:
                if e.code != "wait_for_timeout":
                    raise
                return "FAIL", "Escape did not dismiss MordecaiConfirmationDialog", None
            ping = b.ping()
            self.dialog_closed_kbm = True
            return "PASS", f"Escape dismissed dialog safely; front end still alive (experience={ping.get('experience')!r})", None

        self.attempt("dialog_back_cancels_kbm", check, needs=self.dialog_open_kbm, needs_why="dialog did not open")
        self.shot("dialog_closed_kbm", needs=self.dialog_closed_kbm, needs_why="dialog did not close")

    def step_open_gamepad(self):
        def check():
            b = self.bridge
            self._trigger_quit_dialog()
            st = b.wait_for(_dialog_ready, timeout_s=TIMEOUT_S, sections=["widgets", "focus"])
            dlg = _find_dialog(st)
            self.dialog_snapshots["gamepad_open"] = dlg
            input_type = kit.section(st, "focus").get("input_type")
            if input_type != "Gamepad":
                return "FAIL", f"expected focus.input_type=='Gamepad' on gamepad step, got {input_type!r}", None
            ok, detail = _verify_dialog_layout(dlg)
            if not ok:
                return "FAIL", f"(input_type={input_type}) {detail}", None
            self.dialog_open_pad = True
            return "PASS", f"input_type={input_type}; {detail}", None

        self.attempt("dialog_open_gamepad", check, needs=self.dialog_closed_kbm, needs_why="KBM dialog did not close")
        self.shot("dialog_open_gamepad", needs=self.dialog_open_pad, needs_why="gamepad dialog did not open")

    def step_focus_back_gamepad(self):
        def check():
            b = self.bridge
            b.tap("Gamepad_DPad_Left", hold_s=TAP_S)
            b.wait_for(
                lambda s: ((_find_dialog(s) or {}).get("dialog") or {}).get("focused_index") == 0,
                timeout_s=3.0,
                sections=["widgets"],
            )
            b.tap("Gamepad_DPad_Right", hold_s=TAP_S)
            b.wait_for(
                lambda s: ((_find_dialog(s) or {}).get("dialog") or {}).get("focused_index")
                == ((_find_dialog(s) or {}).get("dialog") or {}).get("safe_button_index"),
                timeout_s=3.0,
                sections=["widgets"],
            )
            b.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
            try:
                b.wait_for(lambda s: _find_dialog(s) is None, timeout_s=TIMEOUT_S, sections=["widgets"])
            except ab.BridgeError as e:
                if e.code != "wait_for_timeout":
                    raise
                return "FAIL", "Gamepad B (Back) did not dismiss MordecaiConfirmationDialog", None
            ping = b.ping()
            self.dialog_closed_pad = True
            return "PASS", f"gamepad D-pad Left/Right + B safe-cancelled dialog (experience={ping.get('experience')!r})", None

        self.attempt("dialog_focus_and_back_gamepad", check, needs=self.dialog_open_pad, needs_why="gamepad dialog did not open")
        self.shot("dialog_closed_gamepad", needs=self.dialog_closed_pad, needs_why="gamepad dialog did not close")

    def step_confirm_safe_gamepad(self):
        def check():
            b = self.bridge
            self._trigger_quit_dialog()
            st = b.wait_for(_dialog_ready, timeout_s=TIMEOUT_S, sections=["widgets", "focus"])
            dlg = _find_dialog(st)
            input_type = kit.section(st, "focus").get("input_type")
            if input_type != "Gamepad":
                return "FAIL", f"expected Gamepad input_type before A confirm, got {input_type!r}", None
            ok, detail = _verify_dialog_layout(dlg)
            if not ok:
                return "FAIL", detail, None
            # Safe button ('No') has default focus: pressing Gamepad A activates it and cancels safely
            b.tap("Gamepad_FaceButton_Bottom", hold_s=TAP_S)
            try:
                b.wait_for(lambda s: _find_dialog(s) is None, timeout_s=TIMEOUT_S, sections=["widgets"])
            except ab.BridgeError as e:
                if e.code != "wait_for_timeout":
                    raise
                return "FAIL", "Gamepad A on focused safe button ('No') did not dismiss dialog", None
            ping = b.ping()
            exp = ping.get("experience")
            if exp != EXPERIENCE:
                return "FAIL", f"expected game to stay on {EXPERIENCE!r} after safe A confirm, got {exp!r}", None
            self.dialog_confirmed_safe_pad = True
            return "PASS", f"Gamepad A activated focused safe button ('No'), closed dialog, and kept front end running ({exp!r})", None

        self.attempt(
            "dialog_confirm_safe_gamepad",
            check,
            needs=self.dialog_closed_pad,
            needs_why="gamepad Back cancel step did not pass",
        )
        self.shot(
            "dialog_confirmed_safe_gamepad",
            needs=self.dialog_confirmed_safe_pad,
            needs_why="gamepad safe A confirm step did not pass",
        )

    def report_extra(self):
        return {"dialog_snapshots": self.dialog_snapshots}


Run = Us109DialogsRun


def parse_args(argv=None):
    return kit.parse_args(Us109DialogsRun, argv)


def main(argv=None):
    return kit.main(Us109DialogsRun, argv)


if __name__ == "__main__":
    sys.exit(main())
