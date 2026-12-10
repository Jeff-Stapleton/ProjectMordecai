#!/usr/bin/env python3
"""US-108 Tin Tally Pause Shell Playtest -- Tier 4: keyboard, mouse, hover, focus ring, and gamepad.

Drives the PACKAGED game through the in-game agent bridge (Scripts/agent_bridge.py) with real
keyboard, mouse and gamepad input only; nothing calls game functions, and bridge.jsonl in the
run dir is the audit trail of every request.

Covers US-108 (Tin Tally pause shell & tabs) and US-242 (pause shell polish):
  1. MovementTestMap boots with the combat HUD on screen.
  2. Escape opens the pause shell on Character with HUD still visible under the translucent veil,
     title "Paused", all 5 folder tabs in exact order inside the documented 1920x1080 band, and
     the .tt-focus--own focus ring visibly rendered on Character in bridge_02.png.
  3. Keyboard navigation (Right + Enter) steps cleanly through every tab:
     Character -> Skills -> Feats -> Inventory (8 filters + empty-state copy + focus ring on
     Inventory in bridge_03.png) -> Settings ("Coming Soon").
  4. Keyboard Left + Enter returns to Inventory.
  5. Moving the mouse onto inactive Feats via `mouse X Y` lifts the tab center Y from ~251 to ~249.5
     (AC-242.3 hover lift).
  6. Mouse click on Feats switches tab cleanly and hides the :focus-visible ring across all 5 tabs
     in bridge_05.png.
  7. Closing and reopening via Escape restores the :focus-visible ring on remembered Feats in
     bridge_06.png.
  8. Gamepad RB switches Feats -> Inventory with the focus ring on active Inventory (not previous
     Feats) in bridge_07.png, then cycles through every tab around the full ring and LB steps back,
     B closes, Start reopens on remembered Skills, and Escape closes cleanly.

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

import capture_us108_pause_shell as cap  # noqa: E402
import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-108"
COVERS = ("US-242",)
PENDING = {
    "US-242:AC-242.3b": (
        "bridge cannot drive: gap B2 (Specs/agent_playtest_plan_v1.md:560) — "
        "mouse button hold/release while capturing a frame is not exposed by the bridge"
    ),
}
TITLE = "US-108 / US-242 Tin Tally pause shell playtest (Tier 4, keyboard + mouse/hover + gamepad)"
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
    geom = cap.measure_geometry(state)
    return geom.get("tab_buttons") or {}


def _tab_boxes_px(state):
    return {
        tid: entry["box_px"]
        for tid, entry in _tab_buttons_geometry(state).items()
        if isinstance(entry.get("box_px"), list) and len(entry["box_px"]) >= 4
    }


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
    COVERS = COVERS
    PENDING = PENDING
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.MOVEMENT_TEST_MAP
    EXPERIENCE = kit.DEFAULT_EXPERIENCE
    PLAN = (
        Step("hud_ready", "boot MovementTestMap; combat HUD is on screen",
             proves=("AC-108.6",)),
        Step("escape_open_shell", "press Escape; pause shell opens on Character with Paused title, 5 tabs in 1920x1080 band, and HUD under veil",
             proves=("AC-108.1", "AC-108.2", "AC-108.6")),
        Step("ring_on_open", "bridge frame on Escape open shows .tt-focus--own ring on active Character tab",
             proves=("US-242:AC-242.1",)),
        Step("kb_tab_skills", "keyboard Right + Enter switches to Skills tab",
             proves=("AC-108.3", "AC-108.4")),
        Step("kb_tab_feats", "keyboard Right + Enter switches to Feats tab",
             proves=("AC-108.3", "AC-108.4")),
        Step("kb_tab_inventory", "keyboard Right + Enter switches to Inventory tab; verify 8 filters and exact empty copy",
             proves=("AC-108.3", "AC-108.4", "AC-108.5")),
        Step("ring_after_kb_nav", "bridge frame after keyboard navigation shows .tt-focus--own ring on active Inventory tab",
             proves=("US-242:AC-242.1",)),
        Step("kb_tab_settings", "keyboard Right + Enter switches to Settings tab; verify 'Coming Soon'",
             proves=("AC-108.3", "AC-108.5")),
        Step("kb_left_inventory", "keyboard Left + Enter returns to Inventory tab",
             proves=("AC-108.3",)),
        Step("hover_lift_feats", "move mouse over inactive Feats tab via `mouse X Y`; center Y lifts ~251 -> ~249.5",
             proves=("US-242:AC-242.3",)),
        Step("mouse_click_feats", "mouse click on Feats tab switches tab cleanly",
             proves=("AC-108.3",)),
        Step("ring_hidden_after_mouse", "bridge frame after mouse click hides :focus-visible ring across all 5 tabs",
             proves=("US-242:AC-242.1",)),
        Step("esc_reopen_ring", "Escape close + Escape reopen on Feats restores .tt-focus--own ring in bridge frame",
             proves=("AC-108.3", "US-242:AC-242.1")),
        Step("gp_rb_inventory", "gamepad RB switches Feats -> Inventory",
             proves=("AC-108.3",)),
        Step("ring_after_gp_rb", "bridge frame after gamepad RB shows focus ring on active Inventory tab, not previous Feats tab",
             proves=("US-242:AC-242.1",)),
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

    def _check_ring_on_last_shot(
        self,
        check_name,
        expected_tab,
        *,
        forbidden_tab=None,
        expect_all_hidden=False,
        needs=True,
        needs_why=None,
    ):
        def fn():
            if not self.screens:
                return "FAIL", "no bridge screenshot captured for focus-ring check", {}
            last_shot = self.screens[-1]
            shot_path = last_shot["path"]
            if last_shot.get("uniform"):
                return (
                    "FAIL",
                    f"shot={os.path.basename(shot_path)} is blank/uniform (cannot verify focus ring)",
                    {"uniform": True, "shot": os.path.basename(shot_path)},
                )
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            boxes = _tab_boxes_px(st)
            if len(boxes) != 5:
                return "FAIL", f"expected 5 tab boxes, got {sorted(boxes.keys())}", st
            rings = cap.measure_tab_bar_focus_rings(shot_path, boxes, theme="Diorama")
            if expect_all_hidden:
                ok = bool(rings.get("tab_bar_present")) and bool(rings.get("all_hidden"))
                detail = (
                    f"shot={os.path.basename(shot_path)} tab_bar_present={rings.get('tab_bar_present')} "
                    f"all_hidden={ok} detected={rings['detected_tabs']} max_cov={rings['max_coverage_pct']}%"
                )
                return ("PASS" if ok else "FAIL"), detail, rings
            per_tab = rings["per_tab"]
            target_info = per_tab.get(expected_tab) or {}
            ok = bool(target_info.get("focus_ring_detected"))
            extra = ""
            if forbidden_tab is not None:
                forb_info = per_tab.get(forbidden_tab) or {}
                forb_cov = float(forb_info.get("focus_ring_coverage_pct", 100.0))
                ok = ok and (not bool(forb_info.get("focus_ring_detected"))) and forb_cov <= cap.FOCUS_RING_MAX_HIDDEN_COVERAGE_PCT
                extra = f", forbidden[{forbidden_tab}]={forb_cov}%"
            detail = (
                f"shot={os.path.basename(shot_path)} tab={expected_tab} "
                f"cov={target_info.get('focus_ring_coverage_pct')}% "
                f"detected={rings['detected_tabs']}{extra}"
            )
            return ("PASS" if ok else "FAIL"), detail, rings

        return self.attempt(check_name, fn, needs=needs, needs_why=needs_why)

    def steps(self):
        # 1. Live HUD on screen
        hud_ok, _ = self.expect(
            "hud_ready",
            "pause_menu.open==false && pickups.prompt.hint_visible==true",
            timeout_s=HUD_TIMEOUT_S,
        )
        self.shot("MovementTestMap live combat HUD before opening pause shell", needs=hud_ok)

        # 2. Escape opens pause shell on Character + focus ring visible on open
        def open_and_verify():
            self.bridge.tap("Escape", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="character"',
                timeout_s=OPEN_TIMEOUT_S,
            )
            self.bridge.wait(0.2)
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

        shell_ok, _ = self.attempt("escape_open_shell", open_and_verify, needs=hud_ok, needs_why="HUD not ready")
        open_shot_ok, _ = self.shot(
            "Pause shell opened via Escape on Character tab with keyboard focus ring",
            needs=shell_ok,
        )
        self._check_ring_on_last_shot(
            "ring_on_open",
            "character",
            needs=open_shot_ok,
            needs_why="open screenshot missing",
        )

        # 3. Keyboard Right + Enter through Skills -> Feats -> Inventory -> Settings
        s_ok, _ = self._kb_step("kb_tab_skills", "Right", "skills", needs=shell_ok, needs_why="shell did not open")
        f_ok, _ = self._kb_step("kb_tab_feats", "Right", "feats", needs=s_ok, needs_why="skills step failed")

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

        i_ok, _ = self._kb_step(
            "kb_tab_inventory", "Right", "inventory",
            extra_validator=validate_inventory, needs=f_ok, needs_why="feats step failed",
        )
        inv_shot_ok, _ = self.shot("Inventory tab reached via keyboard navigation", needs=i_ok)
        self._check_ring_on_last_shot(
            "ring_after_kb_nav",
            "inventory",
            needs=inv_shot_ok,
            needs_why="inventory screenshot missing",
        )

        def validate_settings(st):
            texts = _all_widget_texts(st)
            ok = "Coming Soon" in texts
            return ok, f"has_ComingSoon={ok}"

        set_ok, _ = self._kb_step(
            "kb_tab_settings", "Right", "settings",
            extra_validator=validate_settings, needs=i_ok, needs_why="inventory step failed",
        )
        self.shot("Settings tab reached via keyboard navigation showing Coming Soon", needs=set_ok)

        # 4. Keyboard Left + Enter back to Inventory
        left_ok, _ = self._kb_step(
            "kb_left_inventory", "Left", "inventory",
            needs=set_ok, needs_why="settings step failed",
        )

        # 5. Hover lift check via `mouse X Y` on inactive Feats tab (center Y ~251 -> ~249.5)
        def check_hover_lift():
            # Park cursor away from the tab bar first so Feats starts cleanly idle.
            self.bridge.mouse(100, 100)
            self.bridge.wait(0.15)
            before_st = self.bridge.state(["game", "pause_menu", "widgets"])
            before_tabs = _tab_buttons_geometry(before_st)
            feats_before = before_tabs.get("feats")
            if not feats_before or not feats_before.get("center_px"):
                return "FAIL", "feats tab button missing before hover", before_st
            idle_y = float(feats_before["center_1080"][1])
            fx, fy = float(feats_before["center_px"][0]), float(feats_before["center_px"][1])
            self.bridge.mouse(fx, fy)
            self.bridge.wait(0.2)
            after_st = self.bridge.state(["game", "pause_menu", "widgets"])
            feats_after = _tab_buttons_geometry(after_st).get("feats")
            if not feats_after:
                return "FAIL", "feats tab button missing after hover", after_st
            hovered_y = float(feats_after["center_1080"][1])
            delta_y = round(hovered_y - idle_y, 2)
            ok = (250.3 <= idle_y <= 252.0) and (248.5 <= hovered_y <= 250.2) and (delta_y <= -1.0)
            detail = f"feats center_1080.y {idle_y} -> {hovered_y} (delta={delta_y} design px)"
            return ("PASS" if ok else "FAIL"), detail, after_st

        hover_ok, _ = self.attempt(
            "hover_lift_feats",
            check_hover_lift,
            needs=left_ok,
            needs_why="left-back step failed",
        )

        # 6. Mouse click on Feats tab (dismisses :focus-visible across ALL 5 tabs)
        click_ok, _ = self.click_button(
            "mouse_click_feats",
            button_id="feats",
            then='pause_menu.open==true && pause_menu.active_tab=="feats"',
            timeout_s=TAB_TIMEOUT_S,
            needs=hover_ok or left_ok,
            needs_why="left-back step failed",
        )
        if click_ok:
            self.bridge.wait(0.2)
        mouse_shot_ok, _ = self.shot("Feats tab after mouse click (:focus-visible ring hidden)", needs=click_ok)
        self._check_ring_on_last_shot(
            "ring_hidden_after_mouse",
            expected_tab=None,
            expect_all_hidden=True,
            needs=mouse_shot_ok,
            needs_why="mouse screenshot missing",
        )

        # 7. Escape close + Escape reopen restores focus ring on remembered Feats tab
        def reopen_and_check_ring():
            self.bridge.tap("Escape", hold_s=TAP_S)
            self.bridge.wait_until("pause_menu.open==false", timeout_s=CLOSE_TIMEOUT_S)
            self.bridge.wait(0.15)
            self.bridge.tap("Escape", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="feats"',
                timeout_s=OPEN_TIMEOUT_S,
            )
            self.bridge.wait(0.2)
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            return "PASS", "reopened on remembered feats tab via Escape", st

        reopen_ok, _ = self.attempt(
            "esc_reopen_ring",
            reopen_and_check_ring,
            needs=click_ok,
            needs_why="mouse click step failed",
        )
        reopen_shot_ok, _ = self.shot("Feats tab after Escape reopen (focus ring restored)", needs=reopen_ok)
        if reopen_ok:
            fail_reason = None
            if not reopen_shot_ok or not self.screens:
                fail_reason = "reopened on feats but reopen screenshot failed"
            elif self.screens[-1].get("uniform"):
                fail_reason = (
                    f"reopened on feats but {os.path.basename(self.screens[-1]['path'])} is blank/uniform"
                )
            else:
                shot_path = self.screens[-1]["path"]
                st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
                rings = cap.measure_tab_bar_focus_rings(shot_path, _tab_boxes_px(st), theme="Diorama")
                feats_info = rings["per_tab"].get("feats") or {}
                if not feats_info.get("focus_ring_detected"):
                    fail_reason = (
                        f"reopened on feats but focus ring missing in {os.path.basename(shot_path)} "
                        f"(cov={feats_info.get('focus_ring_coverage_pct')}%, detected={rings['detected_tabs']})"
                    )
            if fail_reason is not None:
                for chk in reversed(self.checks):
                    if chk["name"] == "esc_reopen_ring":
                        chk["status"] = "FAIL"
                        chk["detail"] = fail_reason
                        reopen_ok = False
                        break

        # 8. Gamepad RB through every tab around the full ring + verify ring moves to active Inventory
        gp_ok = reopen_ok
        gp_ring = (
            ("gp_rb_inventory", "Gamepad_RightShoulder", "inventory"),
            ("gp_rb_settings", "Gamepad_RightShoulder", "settings"),
            ("gp_rb_character", "Gamepad_RightShoulder", "character"),
            ("gp_rb_skills", "Gamepad_RightShoulder", "skills"),
            ("gp_rb_feats", "Gamepad_RightShoulder", "feats"),
            ("gp_lb_skills", "Gamepad_LeftShoulder", "skills"),
        )
        for check_name, key_name, target_tab in gp_ring:
            gp_ok, _ = self.press(
                check_name,
                key_name,
                then=f'pause_menu.open==true && pause_menu.active_tab=="{target_tab}"',
                timeout_s=TAB_TIMEOUT_S,
                hold_s=TAP_S,
                needs=gp_ok,
                needs_why="previous gamepad tab step failed",
            )
            if check_name == "gp_rb_inventory":
                if gp_ok:
                    self.bridge.wait(0.2)
                rb_shot_ok, _ = self.shot(
                    "Gamepad RB switch to Inventory (focus ring on active Inventory tab, not Feats)",
                    needs=gp_ok,
                )
                self._check_ring_on_last_shot(
                    "ring_after_gp_rb",
                    "inventory",
                    forbidden_tab="feats",
                    needs=rb_shot_ok,
                    needs_why="gamepad RB screenshot missing",
                )
            elif check_name == "gp_rb_character":
                self.shot("Gamepad mode on Character tab with LB/RB shoulder caps and focus ring", needs=gp_ok)

        b_ok, _ = self.press(
            "gp_b_close",
            "Gamepad_FaceButton_Right",
            then="pause_menu.open==false",
            timeout_s=CLOSE_TIMEOUT_S,
            hold_s=TAP_S,
            needs=gp_ok,
            needs_why="gamepad tab ring failed",
        )
        start_ok, _ = self.press(
            "gp_start_reopen",
            "Gamepad_Special_Right",
            then='pause_menu.open==true && pause_menu.active_tab=="skills"',
            timeout_s=OPEN_TIMEOUT_S,
            hold_s=TAP_S,
            needs=b_ok,
            needs_why="gamepad B did not close menu",
        )
        esc_ok, _ = self.press(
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
