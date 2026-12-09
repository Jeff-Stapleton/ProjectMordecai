#!/usr/bin/env python3
"""US-108 Tin Tally Pause Shell Playtest -- Tier 4: keyboard and gamepad through every tab.

Drives the PACKAGED game through the in-game agent bridge (Scripts/agent_bridge.py) with real
keyboard, mouse and gamepad input only; nothing calls game functions, and bridge.jsonl in the
run dir is the audit trail of every request.

Covers US-108 (Tin Tally pause shell & tabs) and US-242 (pause shell polish):
  1. MovementTestMap boots with the combat HUD on screen.
  2. Escape opens the pause shell on Character with HUD still visible under the translucent veil,
     title "Paused", and all 5 folder tabs in exact order inside the documented 1920x1080 band.
  3. Keyboard navigation (Right + Enter) steps cleanly through every tab:
     Character -> Skills -> Feats -> Inventory (8 filters + empty-state copy) -> Settings ("Coming Soon").
  4. Keyboard Left + Enter returns to Inventory.
  5. Mouse click on Feats switches tab cleanly (and dismisses :focus-visible).
  6. Gamepad RB (Gamepad_RightShoulder) steps through every tab around the full ring
     (Feats -> Inventory -> Settings -> Character -> Skills -> Feats) and LB steps backward
     (Feats -> Skills), then B (Gamepad_FaceButton_Right) closes the menu back to gameplay.
  7. Gamepad Start (Gamepad_Special_Right) reopens on the remembered Skills tab and Escape closes cleanly.

Usage:
  py Scripts/playtests/us108_pause_shell.py
  py Scripts/playtests/us108_pause_shell.py --plan
  py Scripts/playtests/us108_pause_shell.py --allow-stale
  py Scripts/playtests/us108_pause_shell.py --keep-running
"""

import os
import sys

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-108"
TITLE = "US-108 Tin Tally pause shell playtest (Tier 4, keyboard + gamepad every tab)"
RUN_SUFFIX = "us108"
TAP_S = 0.08

EXPECTED_TABS = (
    ("character", "Character"),
    ("skills", "Skills"),
    ("feats", "Feats"),
    ("inventory", "Inventory"),
    ("settings", "Settings"),
)
EXPECTED_TAB_LABELS = [name for _, name in EXPECTED_TABS]
EXPECTED_FILTERS = [
    "All", "Weapons", "Armor", "Trinkets",
    "Consumables", "Materials", "Quest", "Magical",
]

HUD_TIMEOUT_S = 5.0
OPEN_TIMEOUT_S = 3.0
TAB_TIMEOUT_S = 3.0
CLOSE_TIMEOUT_S = 3.0


def _hud_visible_under_veil(state):
    widgets = state.get("widgets") or []
    for w in widgets:
        if not isinstance(w, dict):
            continue
        if "combathud" not in str(w.get("class") or "").lower():
            continue
        if w.get("visible", True) is not True:
            continue
        rect = w.get("rect") or w.get("box")
        if isinstance(rect, list) and len(rect) >= 4 and float(rect[2]) > 100.0 and float(rect[3]) > 100.0:
            return True
    return False


def _tab_buttons_geometry(state):
    game = state.get("game") or {}
    vp = game.get("viewport_size") or [1920, 1080]
    vh = float(vp[1]) if len(vp) >= 2 and float(vp[1]) > 0 else 1080.0
    scale = vh / 1080.0
    tabs = {}
    for w in (state.get("widgets") or []):
        if not isinstance(w, dict):
            continue
        if "pausemenu" not in str(w.get("class") or "").lower():
            continue
        for b in (w.get("buttons") or []):
            if not isinstance(b, dict):
                continue
            bid = str(b.get("id") or "").lower()
            if bid in {tid for tid, _ in EXPECTED_TABS}:
                center = b.get("center") or [0.0, 0.0]
                tabs[bid] = {
                    "label": b.get("label"),
                    "center_1080": [round(float(center[0]) / scale, 1), round(float(center[1]) / scale, 1)],
                }
    return tabs


def _filter_labels(state):
    found = {}
    for w in (state.get("widgets") or []):
        if not isinstance(w, dict):
            continue
        if "inventory" not in str(w.get("class") or "").lower():
            continue
        for b in (w.get("buttons") or []):
            if not isinstance(b, dict):
                continue
            bid = str(b.get("id") or "").lower()
            found[bid] = b.get("label")
    return [found[f.lower()] for f in EXPECTED_FILTERS if f.lower() in found]


def _all_widget_texts(state):
    return [t for w in (state.get("widgets") or []) if isinstance(w, dict) for t in (w.get("texts") or [])]


class PauseShellPlaytest(kit.PlaytestRun):
    STORY = STORY
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.MOVEMENT_TEST_MAP
    EXPERIENCE = kit.DEFAULT_EXPERIENCE
    PLAN = (
        Step("hud_ready", "boot MovementTestMap; combat HUD is on screen",
             proves=("AC-108.6",)),
        Step("escape_open_shell", "press Escape; pause shell opens on Character with Paused title, 5 tabs in 1920x1080 band, and HUD under veil",
             proves=("AC-108.1", "AC-108.2", "AC-108.6")),
        Step("kb_tab_skills", "keyboard Right + Enter switches to Skills tab",
             proves=("AC-108.3", "AC-108.4")),
        Step("kb_tab_feats", "keyboard Right + Enter switches to Feats tab",
             proves=("AC-108.3", "AC-108.4")),
        Step("kb_tab_inventory", "keyboard Right + Enter switches to Inventory tab; verify 8 filters and exact empty copy",
             proves=("AC-108.3", "AC-108.4", "AC-108.5")),
        Step("kb_tab_settings", "keyboard Right + Enter switches to Settings tab; verify 'Coming Soon'",
             proves=("AC-108.3", "AC-108.5")),
        Step("kb_left_inventory", "keyboard Left + Enter returns to Inventory tab",
             proves=("AC-108.3",)),
        Step("mouse_click_feats", "mouse click on Feats tab switches tab cleanly",
             proves=("AC-108.3",)),
        Step("gp_rb_inventory", "gamepad RB switches Feats -> Inventory",
             proves=("AC-108.3",)),
        Step("gp_rb_settings", "gamepad RB switches Inventory -> Settings",
             proves=("AC-108.3",)),
        Step("gp_rb_character", "gamepad RB wraps Settings -> Character",
             proves=("AC-108.3",)),
        Step("gp_rb_skills", "gamepad RB switches Character -> Skills",
             proves=("AC-108.3",)),
        Step("gp_rb_feats", "gamepad RB switches Skills -> Feats",
             proves=("AC-108.3",)),
        Step("gp_lb_skills", "gamepad LB switches Feats -> Skills",
             proves=("AC-108.3",)),
        Step("gp_b_close", "gamepad B closes the pause menu back to gameplay",
             proves=("AC-108.3",)),
        Step("gp_start_reopen", "gamepad Start reopens the pause menu on the remembered Skills tab",
             proves=("AC-108.3",)),
        Step("escape_close", "press Escape to close the pause menu cleanly",
             proves=("AC-108.3",)),
    )

    def _kb_step(self, check_name, nav_key, target_tab, extra_validator=None, needs=True, needs_why=None):
        def fn():
            self.bridge.tap(nav_key, hold_s=TAP_S)
            self.bridge.wait(0.15)
            self.bridge.tap("Enter", hold_s=TAP_S)
            self.bridge.wait_until(
                f'pause_menu.open==true && pause_menu.active_tab=="{target_tab}"',
                timeout_s=TAB_TIMEOUT_S,
            )
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            if extra_validator is not None:
                ok, detail = extra_validator(st)
                return ("PASS" if ok else "FAIL"), detail, st
            return "PASS", f"keyboard {nav_key}+Enter -> {target_tab}", st

        return self.attempt(check_name, fn, needs=needs, needs_why=needs_why)

    def steps(self):
        # 1. Live HUD on screen
        hud_ok = self.expect(
            "hud_ready",
            "pause_menu.open==false && pickups.prompt.hint_visible==true",
            timeout_s=HUD_TIMEOUT_S,
        )
        self.shot("MovementTestMap live combat HUD before opening pause shell", needs=hud_ok)

        # 2. Escape opens pause shell on Character
        def open_and_verify():
            self.bridge.tap("Escape", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="character"',
                timeout_s=OPEN_TIMEOUT_S,
            )
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            pm = st.get("pause_menu") or {}
            labels = [t.get("name") for t in (pm.get("tabs") or []) if isinstance(t, dict)]
            texts = _all_widget_texts(st)
            tab_geom = _tab_buttons_geometry(st)
            xs = [tab_geom[tid]["center_1080"][0] for tid, _ in EXPECTED_TABS if tid in tab_geom]
            ys = [tab_geom[tid]["center_1080"][1] for tid, _ in EXPECTED_TABS if tid in tab_geom]
            hud_under = _hud_visible_under_veil(st)
            geom_ok = (
                len(tab_geom) == 5
                and xs == sorted(xs)
                and all(460.0 <= x <= 1460.0 for x in xs)
                and all(215.0 <= y <= 281.0 for y in ys)
            )
            ok = (labels == EXPECTED_TAB_LABELS) and ("Paused" in texts) and geom_ok and hud_under
            detail = (
                f"labels={labels}, has_Paused={'Paused' in texts}, "
                f"geom_ok={geom_ok}, hud_under_veil={hud_under}"
            )
            return ("PASS" if ok else "FAIL"), detail, st

        shell_ok = self.attempt("escape_open_shell", open_and_verify, needs=hud_ok, needs_why="HUD not ready")
        self.shot("Pause shell opened via Escape on Character tab with keyboard focus ring", needs=shell_ok)

        # 3. Keyboard Right + Enter through Skills -> Feats -> Inventory -> Settings
        s_ok = self._kb_step("kb_tab_skills", "Right", "skills", needs=shell_ok, needs_why="shell did not open")
        f_ok = self._kb_step("kb_tab_feats", "Right", "feats", needs=s_ok, needs_why="skills step failed")

        def validate_inventory(st):
            filters = _filter_labels(st)
            texts = _all_widget_texts(st)
            inv_tab = (st.get("pause_menu") or {}).get("inventory_tab") or {}
            ok = (
                filters == EXPECTED_FILTERS
                and inv_tab.get("list_placeholder") == "Inventory is empty."
                and "No resources stored." in texts
            )
            return ok, f"filters={filters}, list_placeholder={inv_tab.get('list_placeholder')!r}"

        i_ok = self._kb_step(
            "kb_tab_inventory", "Right", "inventory",
            extra_validator=validate_inventory, needs=f_ok, needs_why="feats step failed",
        )
        self.shot("Inventory tab reached via keyboard navigation", needs=i_ok)

        def validate_settings(st):
            texts = _all_widget_texts(st)
            ok = "Coming Soon" in texts
            return ok, f"has_ComingSoon={ok}"

        set_ok = self._kb_step(
            "kb_tab_settings", "Right", "settings",
            extra_validator=validate_settings, needs=i_ok, needs_why="inventory step failed",
        )
        self.shot("Settings tab reached via keyboard navigation showing Coming Soon", needs=set_ok)

        # 4. Keyboard Left + Enter back to Inventory
        left_ok = self._kb_step(
            "kb_left_inventory", "Left", "inventory",
            needs=set_ok, needs_why="settings step failed",
        )

        # 5. Mouse click on Feats tab (dismisses :focus-visible)
        click_ok = self.click_button(
            "mouse_click_feats",
            button_id="feats",
            then='pause_menu.open==true && pause_menu.active_tab=="feats"',
            timeout_s=TAB_TIMEOUT_S,
            needs=left_ok,
            needs_why="left-back step failed",
        )
        self.shot("Feats tab after mouse click (:focus-visible ring hidden)", needs=click_ok)

        # 6. Gamepad RB through every tab around the full ring + LB back + B close + Start reopen
        gp_ok = click_ok
        gp_ring = (
            ("gp_rb_inventory", "Gamepad_RightShoulder", "inventory"),
            ("gp_rb_settings", "Gamepad_RightShoulder", "settings"),
            ("gp_rb_character", "Gamepad_RightShoulder", "character"),
            ("gp_rb_skills", "Gamepad_RightShoulder", "skills"),
            ("gp_rb_feats", "Gamepad_RightShoulder", "feats"),
            ("gp_lb_skills", "Gamepad_LeftShoulder", "skills"),
        )
        for check_name, key_name, target_tab in gp_ring:
            gp_ok = self.press(
                check_name,
                key_name,
                then=f'pause_menu.open==true && pause_menu.active_tab=="{target_tab}"',
                timeout_s=TAB_TIMEOUT_S,
                hold_s=TAP_S,
                needs=gp_ok,
                needs_why="previous gamepad tab step failed",
            )
            if check_name == "gp_rb_character":
                self.shot("Gamepad mode on Character tab with LB/RB shoulder caps and focus ring", needs=gp_ok)

        b_ok = self.press(
            "gp_b_close",
            "Gamepad_FaceButton_Right",
            then="pause_menu.open==false",
            timeout_s=CLOSE_TIMEOUT_S,
            hold_s=TAP_S,
            needs=gp_ok,
            needs_why="gamepad tab ring failed",
        )
        start_ok = self.press(
            "gp_start_reopen",
            "Gamepad_Special_Right",
            then='pause_menu.open==true && pause_menu.active_tab=="skills"',
            timeout_s=OPEN_TIMEOUT_S,
            hold_s=TAP_S,
            needs=b_ok,
            needs_why="gamepad B did not close menu",
        )
        esc_ok = self.press(
            "escape_close",
            "Escape",
            then="pause_menu.open==false",
            timeout_s=CLOSE_TIMEOUT_S,
            hold_s=TAP_S,
            needs=start_ok,
            needs_why="gamepad Start did not reopen menu",
        )
        self.shot("Back in MovementTestMap gameplay after closing pause shell", needs=esc_ok)


Run = PauseShellPlaytest


def parse_args(argv=None):
    return kit.parse_args(PauseShellPlaytest, argv)


def main(argv=None):
    return kit.main(PauseShellPlaytest, argv)


if __name__ == "__main__":
    sys.exit(main())
