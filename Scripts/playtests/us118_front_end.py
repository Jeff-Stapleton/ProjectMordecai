#!/usr/bin/env python3
"""US-118 Tin Tally Front-end Content and Backdrop Playtest (Tier 4, real input, L_LyraFrontEnd).

Boots the real front end (--frontend -> B_LyraFrontEnd_Experience) and verifies the full player
journey with real Slate keyboard and gamepad input only (no debug commands, no direct calls):
  1. Title screen loads UMordecaiTitleScreenWidget on L_LyraFrontEnd with exact Tin Tally copy,
     zero Lyra/hostname/ue5-cl/show replay leakage, Play focused by default, Options & Credits
     disabled/non-focusable, non-fallback UCommonBoundActionBar entries ("Move", "Select"),
     and P1 diorama backdrop bounds via game.backdrop (camera pitch -50/yaw 0/roll 0, relic
     counting machine present, island on screen at x >= 980 in 1920x1080 space).
  2. Title no-wrap check: Up on Play stays on Play; Down twice stays on Quit (no wrap).
  3. Keyboard (Down/Up) and Gamepad (Gamepad_DPad_Down/Gamepad_DPad_Up) move focus between Play
     and Quit (skipping disabled Options/Credits) and switch device family cleanly.
  4. Back (Escape) from Play opens UMordecaiConfirmationDialog with safe button ("No") focused;
     Cancel returns focus to Play.
  5. Back (Gamepad B) from Quit (non-default tag) opens UMordecaiConfirmationDialog with safe
     button focused; Cancel returns focus to Quit.
  6. Gamepad A (Gamepad_FaceButton_Bottom) on Play pushes UMordecaiExpeditionSelectScreen with
     exact copy ("Choose an Expedition", "Mordecai Arena", "Dev test arena",
     "Project Mordecai diorama arena (DevTestMap)", "EXPEDITION"), non-focusable locked slot,
     dev-only test cards in explicit order ("MovementTestMap" / "An enemy-free floor with steps.",
     "CombatTestMap" / "A passive TestDummy and a fixed-cadence TestAttacker."), non-duplicated
     non-fallback UCommonBoundActionBar entries ("Move", "Start", "Back"), and P1 ExpeditionSelect
     dolly-in backdrop bounds (pitch -50/yaw 0/roll 0, island on screen at x >= 980).
  7. Keyboard & Gamepad navigation move Left/Right between primary and dev columns and Up/Down
     inside the dev column, then return to Mordecai Arena.
  8. Gamepad B (Gamepad_FaceButton_Right) and Escape on ExpeditionSelect return cleanly to
     UMordecaiTitleScreenWidget with focus landing DIRECTLY on Play (no Up-tap workaround);
     Gamepad A and Enter on Play re-enter ExpeditionSelect on Mordecai Arena.
  9. Gamepad A on Mordecai Arena transitions through UMordecaiLoadingScreenWidget
     ("Project Mordecai", "Loading...", "Tip", exact 4 LoadingScreen card tips) into
     /MordecaiCore/Game/Maps/DevTestMap with B_MordecaiArenaExperience, live player pawn, and
     Combat HUD; game.log (required on launched runs) logs MordecaiLoadingScreen and relic actors.
 10. Path B relaunch: second --frontend launch confirms TitleScreen -> Quit cancel -> Play ->
     ExpeditionSelect -> Back lands directly on Play.

Usage:
  py Scripts/playtests/us118_front_end.py                    fresh package: launch, play, quit
  py Scripts/playtests/us118_front_end.py --allow-stale      STALE package: diagnostic only
  py Scripts/playtests/us118_front_end.py --plan             print the Steps table; no game
  py Scripts/playtests/us118_front_end.py --attach-port N    attach to running bridge (diagnostic)
"""

import os
import re
import socket
import sys
import time

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import agent_bridge as ab  # noqa: E402
import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-118"
COVERS = ("US-112",)
TITLE = "US-118 Tin Tally front-end content and flow playtest (Tier 4, real input)"
RUN_SUFFIX = "us118"
FRONTEND = True
EXPERIENCE = kit.FRONTEND_EXPERIENCE
TIMEOUT_S = 6.0
TRAVEL_TIMEOUT_S = 45.0
TAP_S = 0.1

FORBIDDEN_SUBSTRINGS = (
    "lyra",
    "elimination",
    "control",
    "quickplay",
    "host game",
    "join game",
    "browse games",
    "replays",
    "show replay",
    "ue5-cl",
    "add player",
    "start a game",
    "press start",
    "play lyra",
)

EXPECTED_TITLE_COPY = "Project Mordecai"
EXPECTED_TAGLINE_COPY = "Everything counts. Nothing lasts."
EXPECTED_TITLE_BUTTONS = ["Play", "Options", "Credits", "Quit"]
EXPECTED_QUIT_DIALOG_TITLE = "Quit to desktop?"
EXPECTED_QUIT_DIALOG_BUTTONS = ["Yes", "No"]
EXPECTED_EXPEDITION_HEADER = "Choose an Expedition"
EXPECTED_ARENA_TITLE = "Mordecai Arena"
EXPECTED_ARENA_SUBTITLE = "Dev test arena"
EXPECTED_ARENA_DESC = "Project Mordecai diorama arena (DevTestMap)"
EXPECTED_ARENA_KICKER = "EXPEDITION"

# Exact P4 dev-card copy and explicit order
EXPECTED_DEV_CARDS = (
    ("MovementTestMap", "An enemy-free floor with steps."),
    ("CombatTestMap", "A passive TestDummy and a fixed-cadence TestAttacker."),
)
EXPECTED_DEV_LABELS = tuple(title for title, _ in EXPECTED_DEV_CARDS)

# Exact P8 LoadingScreen card four tips
EXACT_LOADING_TIPS = (
    "Pick up dropped items with [F] / (X). Unidentified items reveal their full stats in your inventory.",
    "Open your inventory with [I] to identify gear and inspect your ledger.",
    "Hold Light Attack or press Heavy Attack to break an enemy's guard.",
    "Watch your Stamina — dodging and sprinting drain it quickly.",
)

EXPECTED_CAMERA_PITCH = -50.0
CAMERA_ANGLE_TOL = 0.75
MIN_ISLAND_X_1080 = 980.0

SCREENSHOTS = {
    "title_kbm": "TitleScreen on L_LyraFrontEnd with Tin Tally backdrop (x>=980, pitch -50) and Play focused (KBM)",
    "title_gamepad": "TitleScreen after real gamepad navigation showing Quit focused and gamepad keycaps",
    "quit_dialog_open": "Quit confirmation dialog on UI.Layer.Modal with safe button ('No') focused",
    "expedition_select": "ExpeditionSelect screen with Mordecai Arena primary card, locked slot, dev column, and backdrop dolly-in",
    "expedition_dev_focus": "ExpeditionSelect screen with focus navigated into the dev test column",
    "arena_loaded": "DevTestMap loaded via ExpeditionSelect with B_MordecaiArenaExperience and Combat HUD",
}

PLAN = (
    Step(
        "title_ready_kbm",
        "boot L_LyraFrontEnd -> UMordecaiTitleScreenWidget visible with exact copy, zero Lyra/hostname/ue5-cl/show replay "
        "text, Options/Credits disabled & non-focusable, Play focused, non-fallback UCommonBoundActionBar entries "
        "('Move', 'Select'), and P1 backdrop bounds (pitch -50/yaw 0/roll 0, relic present, island on screen at x>=980)",
        proves=("AC-118.1", "AC-118.2", "AC-118.7", "US-112:AC-112.5"),
    ),
    Step(
        "title_no_wrap",
        "TitleScreen Up on Play stays Play (no wrap); Down twice stays Quit (no wrap); Up returns to Play",
        proves=("AC-118.7", "US-112:AC-112.5"),
    ),
    Step(
        "title_nav_kbm_and_pad",
        "KBM Down/Up and Gamepad D-pad Down/Up move focus Play <-> Quit skipping disabled tags and "
        "switch CommonInput between MouseAndKeyboard and Gamepad",
        proves=("AC-118.7", "US-112:AC-112.5"),
    ),
    Step(
        "title_quit_cancel_from_play",
        "with Play focused, tap Escape -> UMordecaiConfirmationDialog opens with safe button ('No') "
        "focused; tap Escape -> dialog closes and focus returns to Play",
        proves=("AC-118.5",),
    ),
    Step(
        "title_quit_cancel_from_quit",
        "navigate to Quit (non-default tag), tap Gamepad B -> UMordecaiConfirmationDialog opens with "
        "safe button ('No') focused; tap Gamepad B -> dialog closes and focus returns to Quit",
        proves=("AC-118.5",),
    ),
    Step(
        "open_expedition_select",
        "navigate to Play and press Gamepad A -> UMordecaiExpeditionSelectScreen opens with exact header, "
        "'Mordecai Arena' playlist fields, non-focusable locked slot, exact P4 dev cards in order "
        "('MovementTestMap', 'CombatTestMap'), non-duplicated non-fallback UCommonBoundActionBar ('Move', 'Start', 'Back'), "
        "and ExpeditionSelect P1 backdrop bounds (pitch -50, island on screen at x>=980)",
        proves=("AC-118.1", "AC-118.2", "AC-118.4", "AC-118.7", "US-112:AC-112.5"),
    ),
    Step(
        "expedition_nav_columns_and_dev",
        "KBM & Gamepad Left/Right navigate between primary and dev columns and Up/Down navigate "
        "inside the dev column, returning to Mordecai Arena",
        proves=("AC-118.7", "US-112:AC-112.5"),
    ),
    Step(
        "expedition_back_to_title",
        "press Gamepad B on ExpeditionSelect -> returns cleanly to UMordecaiTitleScreenWidget with focus "
        "DIRECTLY on Play (no Up workaround); Gamepad A re-opens ExpeditionSelect; Escape returns DIRECTLY to Play; "
        "Enter re-opens ExpeditionSelect on Mordecai Arena",
        proves=("AC-118.4", "AC-118.7", "US-112:AC-112.5"),
    ),
    Step(
        "start_arena_and_loading",
        "press Gamepad A on Mordecai Arena -> transitions through UMordecaiLoadingScreenWidget "
        "('Project Mordecai', 'Loading...', 'Tip', exact 4 card tips) into DevTestMap with "
        "B_MordecaiArenaExperience, live player pawn, Combat HUD, and game.log relic + loading proof",
        proves=("AC-118.2", "AC-118.4", "US-112:AC-112.5"),
    ),
    Step(
        "path_b_relaunch",
        "relaunch L_LyraFrontEnd (Path B) -> TitleScreen opens, Back cancels Quit dialog, Gamepad A enters "
        "ExpeditionSelect, Gamepad B returns directly to Play",
        proves=("AC-118.4", "AC-118.5", "AC-118.7", "US-112:AC-112.5"),
    ),
)


def _find_widget(state, class_substring):
    needle = class_substring.lower()
    for w in state.get("widgets") or []:
        if isinstance(w, dict) and needle in str(w.get("class") or "").lower():
            return w
    return None


def _find_widgets(state, class_substring):
    needle = class_substring.lower()
    return [
        w for w in (state.get("widgets") or [])
        if isinstance(w, dict) and needle in str(w.get("class") or "").lower()
    ]


def _find_title(state):
    return _find_widget(state, "mordecaititlescreenwidget")


def _find_expedition(state):
    return _find_widget(state, "mordecaiexpeditionselectscreen")


def _find_dialog(state):
    return _find_widget(state, "mordecaiconfirmationdialog")


def _find_loading(state):
    return _find_widget(state, "mordecailoadingscreenwidget")


def _find_combat_hud(state):
    return _find_widget(state, "combathud")


def _focused_title_label(state):
    title_w = _find_title(state)
    if not title_w:
        return None
    for b in (title_w.get("title") or {}).get("buttons") or []:
        if isinstance(b, dict) and b.get("focused"):
            return b.get("label")
    return None


def _focused_expedition_label(state):
    exp_w = _find_expedition(state)
    if not exp_w:
        return None
    for c in (exp_w.get("expedition") or {}).get("cards") or []:
        if isinstance(c, dict) and c.get("focused"):
            return c.get("label")
    return None


def _action_bar_entries(state, owner_substring=None):
    """Return list of per-button text lists for visible UMordecaiBoundActionButton widgets."""
    entries = []
    owner_needle = owner_substring.lower() if owner_substring else None
    for w in _find_widgets(state, "mordecaiboundactionbutton"):
        owner = str(w.get("owner") or "").lower()
        if owner_needle and owner and owner_needle not in owner:
            continue
        texts = [str(t).strip() for t in (w.get("texts") or []) if str(t).strip()]
        entries.append(texts)
    return entries


def _check_action_bar_unique(state, required_labels, using_fallback, owner_substring=None):
    if using_fallback:
        return False, "action bar fell back to hard-coded entries (action_bar_using_fallback=True)"
    entries = _action_bar_entries(state, owner_substring=owner_substring)
    counts = {req: 0 for req in required_labels}
    for texts in entries:
        for req in required_labels:
            if any(t.lower() == req.lower() for t in texts):
                counts[req] += 1
    missing = [req for req, c in counts.items() if c == 0]
    dups = {req: c for req, c in counts.items() if c > 1}
    if missing:
        return False, f"action bar missing {missing!r}; entries={entries!r}"
    if dups:
        return False, f"action bar has duplicate entries {dups!r}; entries={entries!r}"
    return True, f"entries={entries!r}, counts={counts}"


def _verify_backdrop_state(state, expect_expedition_view):
    game = kit.section(state, "game")
    bd = game.get("backdrop")
    if not isinstance(bd, dict):
        return False, "game.backdrop missing from bridge state"
    if not bd.get("camera_present"):
        return False, f"backdrop camera missing: {bd}"
    if bool(bd.get("expedition_view")) != bool(expect_expedition_view):
        return False, f"expected expedition_view={expect_expedition_view}, got {bd.get('expedition_view')}"
    if not bd.get("view_target_applied"):
        return False, f"backdrop view target was not applied: {bd}"
    rot = bd.get("camera_rotation") or []
    if len(rot) != 3:
        return False, f"invalid camera_rotation: {rot!r}"
    pitch, yaw, roll = float(rot[0]), float(rot[1]), float(rot[2])
    if (
        abs(pitch - EXPECTED_CAMERA_PITCH) > CAMERA_ANGLE_TOL
        or abs(yaw) > CAMERA_ANGLE_TOL
        or abs(roll) > CAMERA_ANGLE_TOL
    ):
        return False, f"camera_rotation {rot!r} does not match diorama (-50, 0, 0)"
    relics = [str(r) for r in (bd.get("relic_actors") or [])]
    if not any("countingmachine" in r.lower() for r in relics):
        return False, f"relic counting machine actors missing from backdrop: {relics!r}"
    if not bd.get("island_on_screen"):
        return False, f"diorama island is NOT on screen: bounds_1080p={bd.get('island_bounds_1080p')!r}"
    bounds = bd.get("island_bounds_1080p") or []
    if len(bounds) != 4:
        return False, f"invalid island_bounds_1080p: {bounds!r}"
    min_x, min_y, max_x, max_y = [float(v) for v in bounds]
    if not bd.get("island_clear_of_left_980") or min_x < MIN_ISLAND_X_1080:
        return False, f"island intrudes left of x={MIN_ISLAND_X_1080:.0f}: bounds_1080p={[round(v, 1) for v in bounds]}"
    return True, (
        f"rot=({pitch:.1f},{yaw:.1f},{roll:.1f}), relics={len(relics)}, "
        f"bounds_1080p=[{min_x:.0f},{min_y:.0f},{max_x:.0f},{max_y:.0f}] (x>=980 OK)"
    )


def _scan_forbidden_texts(state):
    hostname = socket.gethostname().lower()
    hits = []
    for w in state.get("widgets") or []:
        if not isinstance(w, dict):
            continue
        texts = [str(t) for t in (w.get("texts") or [])]
        for b in w.get("buttons") or []:
            if isinstance(b, dict) and b.get("label"):
                texts.append(str(b.get("label")))
        joined = " | ".join(texts).lower()
        for bad in FORBIDDEN_SUBSTRINGS:
            if bad in joined:
                hits.append(f"{w.get('class')}:{bad}")
        if hostname and len(hostname) >= 4 and hostname in joined:
            hits.append(f"{w.get('class')}:hostname_leak")
    return hits


def _verify_loading_block(load_dict):
    title = str(load_dict.get("title") or "").strip()
    status = str(load_dict.get("status") or "").strip()
    tip_label = str(load_dict.get("tip_label") or "").strip()
    tip_text = str(load_dict.get("tip_text") or "").strip()
    if title.lower() != "project mordecai":
        return False, f"loading.title expected 'Project Mordecai', got {title!r}"
    if status.lower() != "loading...":
        return False, f"loading.status expected 'Loading...', got {status!r}"
    if tip_label.lower() != "tip":
        return False, f"loading.tip_label expected 'Tip', got {tip_label!r}"
    if tip_text not in EXACT_LOADING_TIPS:
        return False, f"loading.tip_text {tip_text!r} is not one of the exact 4 LoadingScreen card tips"
    return True, f"title={title!r}, status={status!r}, tip_label={tip_label!r}, tip={tip_text!r}"


class Us118FrontEndRun(kit.PlaytestRun):
    STORY = STORY
    COVERS = COVERS
    FEATURES = ("front_end_menu",)
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    FRONTEND = FRONTEND
    EXPERIENCE = EXPERIENCE
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    TAP_S = TAP_S
    SCRIPT = os.path.abspath(__file__)

    # Optional hook for offline fake-bridge unit tests to supply a fresh bridge for Path B relaunch.
    relaunch_factory = None
    # Optional hook for unit tests to force game.log requirement even when attached.
    require_game_log = None

    def __init__(self, args):
        super().__init__(args)
        self.title_ready = False
        self.expedition_open = False
        self.arena_loaded = False
        self.snapshots = {}

    def _must_have_game_log(self):
        if self.require_game_log is not None:
            return bool(self.require_game_log)
        return not bool(getattr(self.args, "attach_port", None))

    def steps(self):
        self.step_title_ready_kbm()
        self.step_title_no_wrap()
        self.step_title_nav_kbm_and_pad()
        self.step_title_quit_cancel_from_play()
        self.step_title_quit_cancel_from_quit()
        self.step_open_expedition_select()
        self.step_expedition_nav_columns_and_dev()
        self.step_expedition_back_to_title()
        self.step_start_arena_and_loading()
        self.step_path_b_relaunch()

    def step_title_ready_kbm(self):
        def check():
            b = self.bridge
            st = b.wait_for(
                lambda s: _find_title(s) is not None and len(((_find_title(s) or {}).get("title") or {}).get("buttons") or []) == 4,
                timeout_s=TIMEOUT_S,
                sections=["game", "focus", "widgets"],
            )
            title_w = _find_title(st)
            title = (title_w or {}).get("title") or {}
            self.snapshots["title_kbm"] = title
            self.snapshots["title_backdrop"] = kit.section(st, "game").get("backdrop")

            if title.get("title") != EXPECTED_TITLE_COPY:
                return "FAIL", f"expected title=={EXPECTED_TITLE_COPY!r}, got {title.get('title')!r}", None
            if title.get("tagline") != EXPECTED_TAGLINE_COPY:
                return "FAIL", f"expected tagline=={EXPECTED_TAGLINE_COPY!r}, got {title.get('tagline')!r}", None
            if title.get("version_visible"):
                return "FAIL", "version stamp must be hidden by default on TitleScreen", None

            buttons = title.get("buttons") or []
            labels = [btn.get("label") for btn in buttons]
            if labels != EXPECTED_TITLE_BUTTONS:
                return "FAIL", f"expected buttons {EXPECTED_TITLE_BUTTONS!r}, got {labels!r}", None

            by_label = {btn.get("label"): btn for btn in buttons}
            if not by_label["Play"].get("focused"):
                return "FAIL", f"expected Play focused by default, got buttons={buttons}", None
            for dis in ("Options", "Credits"):
                if by_label[dis].get("enabled") or by_label[dis].get("focusable") or not by_label[dis].get("unavailable"):
                    return "FAIL", f"expected {dis} disabled/non-focusable/unavailable, got {by_label[dis]}", None

            bar_ok, bar_detail = _check_action_bar_unique(
                st, ("Move", "Select"), bool(title.get("action_bar_using_fallback"))
            )
            if not bar_ok:
                return "FAIL", f"TitleScreen {bar_detail}", None

            bd_ok, bd_detail = _verify_backdrop_state(st, expect_expedition_view=False)
            if not bd_ok:
                return "FAIL", f"TitleScreen backdrop FAIL: {bd_detail}", None

            forbidden = _scan_forbidden_texts(st)
            if forbidden:
                return "FAIL", f"forbidden text on TitleScreen: {forbidden}", None

            self.title_ready = True
            return (
                "PASS",
                f"TitleScreen ready: copy exact, Play focused, Options/Credits disabled, "
                f"backdrop({bd_detail}), action_bar({bar_detail})",
                None,
            )

        self.attempt("title_ready_kbm", check)
        self.shot("title_kbm", needs=self.title_ready, needs_why="title screen not ready")

    def step_title_no_wrap(self):
        def check():
            b = self.bridge
            b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Up", hold_s=TAP_S)
            after_up = _focused_title_label(b.state(["widgets"]))
            if after_up != "Play":
                return "FAIL", f"TitleScreen wrapped on Up from Play -> {after_up!r}", None

            b.tap("Down", hold_s=TAP_S)
            b.wait_for(lambda s: _focused_title_label(s) == "Quit", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Down", hold_s=TAP_S)
            after_down2 = _focused_title_label(b.state(["widgets"]))
            if after_down2 != "Quit":
                return "FAIL", f"TitleScreen wrapped on Down from Quit -> {after_down2!r}", None

            b.tap("Up", hold_s=TAP_S)
            b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])
            return "PASS", "TitleScreen no-wrap verified (Up on Play->Play, Down on Quit->Quit)", None

        self.attempt("title_no_wrap", check, needs=self.title_ready, needs_why="title screen not ready")

    def step_title_nav_kbm_and_pad(self):
        def check():
            b = self.bridge
            b.tap("Down", hold_s=TAP_S)
            b.wait_for(lambda s: _focused_title_label(s) == "Quit", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Up", hold_s=TAP_S)
            b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])

            b.tap("Gamepad_DPad_Down", hold_s=TAP_S)
            st_pad = b.wait_for(
                lambda s: _focused_title_label(s) == "Quit" and kit.section(s, "focus").get("input_type") == "Gamepad",
                timeout_s=TIMEOUT_S,
                sections=["widgets", "focus"],
            )
            self.snapshots["title_gamepad_focus"] = kit.section(st_pad, "focus")
            return "PASS", "KBM Down/Up and Gamepad D-pad Down navigated Play <-> Quit cleanly (input_type=Gamepad)", None

        self.attempt("title_nav_kbm_and_pad", check, needs=self.title_ready, needs_why="title screen not ready")
        self.shot("title_gamepad", needs=self.title_ready, needs_why="title screen not ready")

        # Return to Play on KBM before next step
        if self.title_ready:
            try:
                self.bridge.tap("Up", hold_s=TAP_S)
                self.bridge.wait_for(
                    lambda s: _focused_title_label(s) == "Play"
                    and kit.section(s, "focus").get("input_type") == "MouseAndKeyboard",
                    timeout_s=TIMEOUT_S,
                    sections=["widgets", "focus"],
                )
            except Exception:
                pass

    def _assert_quit_dialog_open(self, state):
        dlg_w = _find_dialog(state)
        if not dlg_w:
            return False, "MordecaiConfirmationDialog did not open"
        dlg = dlg_w.get("dialog") or {}
        if dlg.get("title") != EXPECTED_QUIT_DIALOG_TITLE:
            return False, f"expected quit dialog title {EXPECTED_QUIT_DIALOG_TITLE!r}, got {dlg.get('title')!r}"
        labels = [btn.get("label") for btn in (dlg.get("buttons") or []) if isinstance(btn, dict)]
        if labels != EXPECTED_QUIT_DIALOG_BUTTONS:
            return False, f"expected quit dialog buttons {EXPECTED_QUIT_DIALOG_BUTTONS!r}, got {labels!r}"
        if dlg.get("focused_index") != dlg.get("safe_button_index"):
            return False, f"expected safe focus index {dlg.get('safe_button_index')}, got {dlg.get('focused_index')}"
        return True, f"title={dlg.get('title')!r}, buttons={labels}, safe_focus={dlg.get('focused_index')}"

    def step_title_quit_cancel_from_play(self):
        def check():
            b = self.bridge
            b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Escape", hold_s=TAP_S)
            st = b.wait_for(
                lambda s: _find_dialog(s) is not None and ((_find_dialog(s).get("dialog") or {}).get("focused_index") is not None),
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            ok, detail = self._assert_quit_dialog_open(st)
            if not ok:
                return "FAIL", detail, None
            self.shot("quit_dialog_open")
            b.tap("Escape", hold_s=TAP_S)
            b.wait_for(lambda s: _find_dialog(s) is None, timeout_s=TIMEOUT_S, sections=["widgets"])
            st_after = b.wait_for(
                lambda s: _focused_title_label(s) == "Play",
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            return "PASS", f"Esc from Play opened safe quit dialog ({detail}) and Cancel returned focus to {_focused_title_label(st_after)!r}", None

        self.attempt("title_quit_cancel_from_play", check, needs=self.title_ready, needs_why="title screen not ready")

    def step_title_quit_cancel_from_quit(self):
        def check():
            b = self.bridge
            b.tap("Gamepad_DPad_Down", hold_s=TAP_S)
            b.wait_for(lambda s: _focused_title_label(s) == "Quit", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
            st = b.wait_for(
                lambda s: _find_dialog(s) is not None and ((_find_dialog(s).get("dialog") or {}).get("focused_index") is not None),
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            ok, detail = self._assert_quit_dialog_open(st)
            if not ok:
                return "FAIL", detail, None
            b.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
            b.wait_for(lambda s: _find_dialog(s) is None, timeout_s=TIMEOUT_S, sections=["widgets"])
            try:
                st_after = b.wait_for(
                    lambda s: _focused_title_label(s) == "Quit",
                    timeout_s=TIMEOUT_S,
                    sections=["widgets"],
                )
            except ab.BridgeError as e:
                if e.code != "wait_for_timeout":
                    raise
                cur = _focused_title_label(b.state(["widgets"]))
                return "FAIL", f"Cancel from Quit did not return focus to 'Quit' (got {cur!r})", None
            return "PASS", f"Gamepad B from Quit opened safe quit dialog ({detail}) and Cancel returned focus to {_focused_title_label(st_after)!r}", None

        self.attempt("title_quit_cancel_from_quit", check, needs=self.title_ready, needs_why="title screen not ready")

    def step_open_expedition_select(self):
        def check():
            b = self.bridge
            if _focused_title_label(b.state(["widgets"])) != "Play":
                b.tap("Gamepad_DPad_Up", hold_s=TAP_S)
                b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])
            # Gamepad A confirms Play -> ExpeditionSelect
            b.tap("Gamepad_FaceButton_Bottom", hold_s=TAP_S)
            st = b.wait_for(
                lambda s: _find_expedition(s) is not None and len(((_find_expedition(s) or {}).get("expedition") or {}).get("cards") or []) >= 1,
                timeout_s=TIMEOUT_S,
                sections=["game", "widgets", "focus"],
            )
            exp = (_find_expedition(st) or {}).get("expedition") or {}
            self.snapshots["expedition"] = exp
            self.snapshots["expedition_backdrop"] = kit.section(st, "game").get("backdrop")

            if exp.get("header") != EXPECTED_EXPEDITION_HEADER:
                return "FAIL", f"expected header=={EXPECTED_EXPEDITION_HEADER!r}, got {exp.get('header')!r}", None
            if exp.get("locked_slot_focusable"):
                return "FAIL", "locked Continue/New Game slot must be non-focusable", None
            if exp.get("empty_state_visible"):
                return "FAIL", "empty state must be hidden when real Mordecai playlists are present", None

            cards = exp.get("cards") or []
            primary = [c for c in cards if not c.get("dev_only")]
            dev_cards = [c for c in cards if c.get("dev_only")]
            if not primary:
                return "FAIL", f"no primary expedition card found: {cards}", None
            arena = primary[0]
            if (
                arena.get("label") != EXPECTED_ARENA_TITLE
                or arena.get("subtitle") != EXPECTED_ARENA_SUBTITLE
                or arena.get("description") != EXPECTED_ARENA_DESC
                or arena.get("kicker") != EXPECTED_ARENA_KICKER
            ):
                return "FAIL", f"Mordecai Arena card fields mismatch: {arena}", None
            if not arena.get("focused"):
                return "FAIL", f"expected default card '{EXPECTED_ARENA_TITLE}' focused, got {arena}", None

            dev_pairs = [(c.get("label"), c.get("subtitle") or c.get("description")) for c in dev_cards]
            if tuple(dev_pairs) != EXPECTED_DEV_CARDS:
                return "FAIL", f"expected exact P4 dev cards in order {EXPECTED_DEV_CARDS!r}; got {dev_pairs!r}", None

            bar_ok, bar_detail = _check_action_bar_unique(
                st, ("Move", "Start", "Back"), bool(exp.get("action_bar_using_fallback"))
            )
            if not bar_ok:
                return "FAIL", f"ExpeditionSelect {bar_detail}", None

            bd_ok, bd_detail = _verify_backdrop_state(st, expect_expedition_view=True)
            if not bd_ok:
                return "FAIL", f"ExpeditionSelect backdrop FAIL: {bd_detail}", None

            forbidden = _scan_forbidden_texts(st)
            if forbidden:
                return "FAIL", f"forbidden text on ExpeditionSelect: {forbidden}", None

            self.expedition_open = True
            return (
                "PASS",
                f"ExpeditionSelect ready via Gamepad A: header={exp.get('header')!r}, primary={arena.get('label')!r}, "
                f"dev_cards={dev_pairs}, backdrop({bd_detail}), action_bar({bar_detail})",
                None,
            )

        self.attempt("open_expedition_select", check, needs=self.title_ready, needs_why="title screen not ready")
        self.shot("expedition_select", needs=self.expedition_open, needs_why="expedition select did not open")

    def step_expedition_nav_columns_and_dev(self):
        def check():
            b = self.bridge
            b.tap("Right", hold_s=TAP_S)
            st_d0 = b.wait_for(
                lambda s: _focused_expedition_label(s) == EXPECTED_DEV_LABELS[0],
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            first_dev = _focused_expedition_label(st_d0)

            b.tap("Down", hold_s=TAP_S)
            st_d1 = b.wait_for(
                lambda s: _focused_expedition_label(s) == EXPECTED_DEV_LABELS[1],
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            second_dev = _focused_expedition_label(st_d1)
            self.shot("expedition_dev_focus")

            b.tap("Gamepad_DPad_Up", hold_s=TAP_S)
            b.wait_for(
                lambda s: _focused_expedition_label(s) == first_dev and kit.section(s, "focus").get("input_type") == "Gamepad",
                timeout_s=TIMEOUT_S,
                sections=["widgets", "focus"],
            )
            b.tap("Gamepad_DPad_Left", hold_s=TAP_S)
            b.wait_for(
                lambda s: _focused_expedition_label(s) == EXPECTED_ARENA_TITLE,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            return (
                "PASS",
                f"column & dev nav verified: {EXPECTED_ARENA_TITLE!r} -> {first_dev!r} -> {second_dev!r} -> {first_dev!r} -> {EXPECTED_ARENA_TITLE!r}",
                None,
            )

        self.attempt(
            "expedition_nav_columns_and_dev",
            check,
            needs=self.expedition_open,
            needs_why="expedition select did not open",
        )

    def step_expedition_back_to_title(self):
        def check():
            b = self.bridge
            # Gamepad B for Back on ExpeditionSelect -> must land DIRECTLY on Play (no Up workaround!)
            b.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
            st_after_b = b.wait_for(
                lambda s: _find_expedition(s) is None and _find_title(s) is not None,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            focused_after_b = _focused_title_label(st_after_b)
            if focused_after_b != "Play":
                return "FAIL", f"Gamepad B Back from ExpeditionSelect landed on {focused_after_b!r}, expected 'Play' directly", None

            # Gamepad A confirms Play -> re-enters ExpeditionSelect on Mordecai Arena
            b.tap("Gamepad_FaceButton_Bottom", hold_s=TAP_S)
            b.wait_for(
                lambda s: _find_expedition(s) is not None and _focused_expedition_label(s) == EXPECTED_ARENA_TITLE,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )

            # KBM Escape Back -> must also land DIRECTLY on Play
            b.tap("Escape", hold_s=TAP_S)
            st_after_esc = b.wait_for(
                lambda s: _find_expedition(s) is None and _find_title(s) is not None,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            focused_after_esc = _focused_title_label(st_after_esc)
            if focused_after_esc != "Play":
                return "FAIL", f"Escape Back from ExpeditionSelect landed on {focused_after_esc!r}, expected 'Play' directly", None

            # KBM Enter re-enters ExpeditionSelect on Mordecai Arena
            b.tap("Enter", hold_s=TAP_S)
            b.wait_for(
                lambda s: _find_expedition(s) is not None and _focused_expedition_label(s) == EXPECTED_ARENA_TITLE,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            return "PASS", "Gamepad B and Escape Back both landed directly on Play; Gamepad A and Enter re-opened ExpeditionSelect", None

        self.attempt(
            "expedition_back_to_title",
            check,
            needs=self.expedition_open,
            needs_why="expedition select did not open",
        )

    def step_start_arena_and_loading(self):
        def check():
            b = self.bridge
            # Gamepad A starts Mordecai Arena
            b.tap("Gamepad_FaceButton_Bottom", hold_s=TAP_S)

            loading_block_seen = None
            deadline = time.monotonic() + TRAVEL_TIMEOUT_S
            final_state = None
            while time.monotonic() < deadline:
                try:
                    st = b.state(["game", "player", "widgets"])
                except ab.BridgeError:
                    time.sleep(0.1)
                    continue
                lw = _find_loading(st)
                if lw and isinstance(lw.get("loading"), dict):
                    loading_block_seen = lw.get("loading")
                game = kit.section(st, "game")
                player = kit.section(st, "player")
                if (
                    game.get("experience") == kit.DEFAULT_EXPERIENCE
                    and game.get("ready") is True
                    and player.get("valid") is True
                ):
                    final_state = st
                    break
                time.sleep(0.05)

            if final_state is None:
                return "FAIL", f"timed out after {TRAVEL_TIMEOUT_S:g}s waiting for DevTestMap + B_MordecaiArenaExperience", None

            game = kit.section(final_state, "game")
            self.snapshots["arena_game"] = game
            if loading_block_seen is not None:
                self.snapshots["loading_block"] = loading_block_seen

            map_name = str(game.get("map") or "")
            if "devtestmap" not in map_name.lower():
                return "FAIL", f"expected map DevTestMap, got {map_name!r}", None

            hud_w = _find_combat_hud(final_state)
            if not hud_w:
                return "FAIL", f"Combat HUD widget missing on {map_name!r}", None

            loading_detail = "bridge=none"
            if loading_block_seen is not None:
                l_ok, l_msg = _verify_loading_block(loading_block_seen)
                if not l_ok:
                    return "FAIL", f"LoadingScreen bridge check FAIL: {l_msg}", None
                loading_detail = f"bridge({l_msg})"

            # On launched runs, game.log is mandatory (must FAIL if missing!)
            log_path = getattr(self, "game_log", None)
            log_detail = "log=attached"
            if self._must_have_game_log():
                if not log_path or not os.path.isfile(log_path):
                    return "FAIL", f"game.log missing for launched run (expected at {log_path!r})", None
                with open(log_path, encoding="utf-8", errors="replace") as fh:
                    log_text = fh.read()
                if "MordecaiLoadingScreen: shown" not in log_text:
                    return "FAIL", "MordecaiLoadingScreen: shown missing from game.log", None
                if "CountingMachine" not in log_text:
                    return "FAIL", "diorama relic actor name ('CountingMachine') missing from game.log", None
                tip_matches = re.findall(r"MordecaiLoadingScreen: shown \([^)]+\) tip=(.+)", log_text)
                if tip_matches:
                    logged_tip = tip_matches[-1].strip()
                    if logged_tip not in EXACT_LOADING_TIPS:
                        return "FAIL", f"logged loading tip {logged_tip!r} is not one of the exact 4 card tips", None
                    log_detail = f"log(shown=True, relic=True, tip={logged_tip!r})"
                else:
                    log_detail = "log(shown=True, relic=True)"
            elif loading_block_seen is None:
                return "FAIL", "attached run observed neither bridge loading block nor game.log", None

            self.arena_loaded = True
            return (
                "PASS",
                f"Start on Mordecai Arena loaded {map_name!r} with {game.get('experience')!r}, "
                f"CombatHUD={hud_w.get('class')!r}, {loading_detail}, {log_detail}",
                None,
            )

        self.attempt(
            "start_arena_and_loading",
            check,
            needs=self.expedition_open,
            needs_why="expedition select did not open",
        )
        self.shot("arena_loaded", needs=self.arena_loaded, needs_why="arena did not load")

    def _run_path_b_on_bridge(self, rb):
        st0 = rb.wait_for(
            lambda s: _find_title(s) is not None and len(((_find_title(s) or {}).get("title") or {}).get("buttons") or []) == 4,
            timeout_s=TIMEOUT_S,
            sections=["game", "widgets"],
        )
        if _focused_title_label(st0) != "Play":
            return False, f"relaunch TitleScreen initial focus expected 'Play', got {_focused_title_label(st0)!r}"
        # Back opens Quit dialog -> Escape cancels back to Play
        rb.tap("Escape", hold_s=TAP_S)
        st_dlg = rb.wait_for(
            lambda s: _find_dialog(s) is not None and ((_find_dialog(s).get("dialog") or {}).get("focused_index") is not None),
            timeout_s=TIMEOUT_S,
            sections=["widgets"],
        )
        ok, detail = self._assert_quit_dialog_open(st_dlg)
        if not ok:
            return False, f"relaunch quit dialog failed: {detail}"
        rb.tap("Escape", hold_s=TAP_S)
        rb.wait_for(lambda s: _find_dialog(s) is None, timeout_s=TIMEOUT_S, sections=["widgets"])
        if _focused_title_label(rb.state(["widgets"])) != "Play":
            return False, "relaunch Quit cancel did not restore focus to Play"
        # Gamepad A -> ExpeditionSelect -> Gamepad B -> Play directly
        rb.tap("Gamepad_FaceButton_Bottom", hold_s=TAP_S)
        rb.wait_for(lambda s: _find_expedition(s) is not None, timeout_s=TIMEOUT_S, sections=["widgets"])
        rb.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
        st_back = rb.wait_for(
            lambda s: _find_expedition(s) is None and _find_title(s) is not None,
            timeout_s=TIMEOUT_S,
            sections=["widgets"],
        )
        if _focused_title_label(st_back) != "Play":
            return False, f"relaunch ExpeditionSelect Back landed on {_focused_title_label(st_back)!r}, expected 'Play'"
        return True, "relaunch Path B verified (Title -> Quit cancel -> ExpeditionSelect -> Back -> Play)"

    def step_path_b_relaunch(self):
        def check():
            if self.relaunch_factory is not None:
                with self.relaunch_factory() as rb:
                    ok, detail = self._run_path_b_on_bridge(rb)
                return ("PASS" if ok else "FAIL"), detail, None

            if getattr(self.args, "attach_port", None):
                return "SKIP", "relaunch skipped in --attach-port diagnostic mode", None

            # Real packaged Path B relaunch: quit the first instance cleanly, then launch a fresh --frontend instance
            if not self.exe or not os.path.isfile(self.exe):
                return "FAIL", f"cannot relaunch Path B: packaged exe not available ({self.exe!r})", None
            try:
                self.bridge.quit()
            except Exception:
                pass
            try:
                self.bridge.close()
            except Exception:
                pass

            relaunch_dir = os.path.join(self.run_dir, "relaunch")
            os.makedirs(relaunch_dir, exist_ok=True)
            rb = ab.Bridge.launch(
                map=None,
                expect_experience=self.expected_experience(),
                frontend=True,
                allow_stale=self.args.allow_stale,
                detach=self.args.keep_running,
                run_suffix=f"{self.run_suffix}_relaunch",
                timeout=self.args.timeout,
                extra_args=self.args.extra_arg,
                exe=self.exe,
                exe_argv=self.exe_argv,
                skip_freshness=True,
                run_dir=relaunch_dir,
                ready_timeout=self.args.ready_timeout,
            )
            self.bridge = rb
            ok, detail = self._run_path_b_on_bridge(rb)
            return ("PASS" if ok else "FAIL"), detail, None

        self.attempt(
            "path_b_relaunch",
            check,
            needs=self.arena_loaded,
            needs_why="arena launch did not complete",
        )

    def report_extra(self):
        return {"front_end_snapshots": self.snapshots}


Run = Us118FrontEndRun


def parse_args(argv=None):
    return kit.parse_args(Us118FrontEndRun, argv)


def main(argv=None):
    return kit.main(Us118FrontEndRun, argv)


if __name__ == "__main__":
    sys.exit(main())
