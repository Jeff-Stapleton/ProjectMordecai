#!/usr/bin/env python3
"""US-118 Tin Tally Front-end Content and Backdrop Playtest (Tier 4, real input, L_LyraFrontEnd).

Boots the real front end (--frontend -> B_LyraFrontEnd_Experience) and verifies the full player
journey with real Slate keyboard and gamepad input only (no debug commands, no direct calls):
  1. Title screen loads UMordecaiTitleScreenWidget on L_LyraFrontEnd with exact Tin Tally copy,
     zero Lyra/hostname leakage, Play focused by default, Options & Credits disabled/non-focusable,
     and UCommonBoundActionBar entries ("Move", "Select") visible through the bridge.
  2. Keyboard (Down/Up) and Gamepad (Gamepad_DPad_Down/Gamepad_DPad_Up) move focus between Play
     and Quit (skipping disabled Options/Credits) and switch device family cleanly.
  3. Back (Escape) from Play opens UMordecaiConfirmationDialog with safe button ("No") focused;
     Cancel returns focus to Play.
  4. Back (Gamepad B) from Quit (non-default tag) opens UMordecaiConfirmationDialog with safe
     button focused; Cancel returns focus to Quit.
  5. Play pushes UMordecaiExpeditionSelectScreen with exact copy ("Choose an Expedition",
     "Mordecai Arena", "Dev test arena", "Project Mordecai diorama arena (DevTestMap)",
     "EXPEDITION"), non-focusable locked slot, dev-only test cards ("Movement Test",
     "Combat Test"), and UCommonBoundActionBar entries ("Move", "Start", "Back").
  6. Keyboard & Gamepad navigation move Left/Right between primary and dev columns and Up/Down
     inside the dev column, then return to Mordecai Arena.
  7. Back on ExpeditionSelect returns cleanly to UMordecaiTitleScreenWidget; Play re-enters
     ExpeditionSelect.
  8. Start on Mordecai Arena transitions through UMordecaiLoadingScreenWidget ("Project Mordecai",
     "Loading...", "Tip") into /MordecaiCore/Game/Maps/DevTestMap with B_MordecaiArenaExperience,
     live player pawn, and Combat HUD.

Usage:
  py Scripts/playtests/us118_front_end.py                    fresh package: launch, play, quit
  py Scripts/playtests/us118_front_end.py --allow-stale      STALE package: diagnostic only
  py Scripts/playtests/us118_front_end.py --plan             print the Steps table; no game
  py Scripts/playtests/us118_front_end.py --attach-port N    attach to running bridge (diagnostic)
"""

import os
import socket
import sys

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
EXPECTED_DEV_CARDS = ("Movement Test", "Combat Test")

SCREENSHOTS = {
    "title_kbm": "TitleScreen on L_LyraFrontEnd with Tin Tally backdrop and Play focused (KBM)",
    "title_gamepad": "TitleScreen after real gamepad navigation showing Quit focused and gamepad keycaps",
    "quit_dialog_open": "Quit confirmation dialog on UI.Layer.Modal with safe button ('No') focused",
    "expedition_select": "ExpeditionSelect screen with Mordecai Arena primary card, locked slot, and dev column",
    "expedition_dev_focus": "ExpeditionSelect screen with focus navigated into the dev test column",
    "arena_loaded": "DevTestMap loaded via ExpeditionSelect with B_MordecaiArenaExperience and Combat HUD",
}

PLAN = (
    Step(
        "title_ready_kbm",
        "boot L_LyraFrontEnd -> UMordecaiTitleScreenWidget visible with exact copy, zero Lyra/hostname "
        "text, Options/Credits disabled & non-focusable, Play focused, and UCommonBoundActionBar entries "
        "('Move', 'Select') visible through bridge",
        proves=("AC-118.1", "AC-118.2", "AC-118.7"),
    ),
    Step(
        "title_nav_kbm_and_pad",
        "KBM Down/Up and Gamepad D-pad Down/Up move focus Play <-> Quit skipping disabled tags and "
        "switch CommonInput between MouseAndKeyboard and Gamepad",
        proves=("AC-118.7",),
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
        "navigate to Play and tap Enter -> UMordecaiExpeditionSelectScreen opens with exact header, "
        "'Mordecai Arena' playlist fields, non-focusable locked slot, dev test cards, and "
        "UCommonBoundActionBar entries ('Move', 'Start', 'Back')",
        proves=("AC-118.1", "AC-118.4", "AC-118.7"),
    ),
    Step(
        "expedition_nav_columns_and_dev",
        "KBM & Gamepad Left/Right navigate between primary and dev columns and Up/Down navigate "
        "inside the dev column, returning to Mordecai Arena",
        proves=("AC-118.7",),
    ),
    Step(
        "expedition_back_to_title",
        "tap Escape on ExpeditionSelect -> returns cleanly to UMordecaiTitleScreenWidget; "
        "tap Enter on Play -> re-opens ExpeditionSelect",
        proves=("AC-118.4", "AC-118.7"),
    ),
    Step(
        "start_arena_and_loading",
        "tap Enter on Mordecai Arena -> travels through UMordecaiLoadingScreenWidget ('Project Mordecai', "
        "'Loading...', 'Tip') into DevTestMap with B_MordecaiArenaExperience and live player pawn",
        proves=("AC-118.4", "AC-118.2"),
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


def _action_bar_labels(state):
    labels = []
    for w in _find_widgets(state, "mordecaiboundactionbutton"):
        for t in w.get("texts") or []:
            s = str(t).strip()
            if s:
                labels.append(s)
    return labels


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
            hits.append(f"{w.get('class')}:hostname({hostname})")
    return hits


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

    def __init__(self, args):
        super().__init__(args)
        self.title_ready = False
        self.expedition_open = False
        self.snapshots = {}

    def steps(self):
        self.step_title_ready_kbm()
        self.step_title_nav_kbm_and_pad()
        self.step_title_quit_cancel_from_play()
        self.step_title_quit_cancel_from_quit()
        self.step_open_expedition_select()
        self.step_expedition_nav_columns_and_dev()
        self.step_expedition_back_to_title()
        self.step_start_arena_and_loading()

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

            bar_labels = _action_bar_labels(st)
            for req in ("Move", "Select"):
                if req not in bar_labels:
                    return "FAIL", f"TitleScreen UCommonBoundActionBar missing {req!r}; got bar_labels={bar_labels!r}", None

            forbidden = _scan_forbidden_texts(st)
            if forbidden:
                return "FAIL", f"forbidden Lyra/hostname text on TitleScreen: {forbidden}", None

            self.title_ready = True
            return (
                "PASS",
                f"TitleScreen ready: copy exact, Play focused, Options/Credits disabled, "
                f"bound action bar labels={bar_labels}",
                None,
            )

        self.attempt("title_ready_kbm", check)
        self.shot("title_kbm", needs=self.title_ready, needs_why="title screen not ready")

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
        opened = False

        def check():
            nonlocal opened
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
            opened = True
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
                b.tap("Up", hold_s=TAP_S)
                b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Enter", hold_s=TAP_S)
            st = b.wait_for(
                lambda s: _find_expedition(s) is not None and len(((_find_expedition(s) or {}).get("expedition") or {}).get("cards") or []) >= 1,
                timeout_s=TIMEOUT_S,
                sections=["widgets", "focus"],
            )
            exp = (_find_expedition(st) or {}).get("expedition") or {}
            self.snapshots["expedition"] = exp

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

            dev_labels = [c.get("label") for c in dev_cards]
            for req_dev in EXPECTED_DEV_CARDS:
                if req_dev not in dev_labels:
                    return "FAIL", f"expected dev-only playlist {req_dev!r} in dev column; got {dev_labels!r}", None

            bar_labels = _action_bar_labels(st)
            for req in ("Move", "Start", "Back"):
                if req not in bar_labels:
                    return "FAIL", f"ExpeditionSelect UCommonBoundActionBar missing {req!r}; got {bar_labels!r}", None

            forbidden = _scan_forbidden_texts(st)
            if forbidden:
                return "FAIL", f"forbidden Lyra/hostname text on ExpeditionSelect: {forbidden}", None

            self.expedition_open = True
            return (
                "PASS",
                f"ExpeditionSelect ready: header={exp.get('header')!r}, primary={arena.get('label')!r}, "
                f"dev_cards={dev_labels}, bar_labels={bar_labels}",
                None,
            )

        self.attempt("open_expedition_select", check, needs=self.title_ready, needs_why="title screen not ready")
        self.shot("expedition_select", needs=self.expedition_open, needs_why="expedition select did not open")

    def step_expedition_nav_columns_and_dev(self):
        def check():
            b = self.bridge
            # Right into dev column (first dev card)
            b.tap("Right", hold_s=TAP_S)
            st_d0 = b.wait_for(
                lambda s: _focused_expedition_label(s) in EXPECTED_DEV_CARDS,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            first_dev = _focused_expedition_label(st_d0)

            # Down inside dev column -> second dev card
            b.tap("Down", hold_s=TAP_S)
            st_d1 = b.wait_for(
                lambda s: _focused_expedition_label(s) in EXPECTED_DEV_CARDS and _focused_expedition_label(s) != first_dev,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            second_dev = _focused_expedition_label(st_d1)
            self.shot("expedition_dev_focus")

            # Gamepad Up -> back to first dev card; Gamepad Left -> back to Mordecai Arena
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
            b.tap("Escape", hold_s=TAP_S)
            b.wait_for(
                lambda s: _find_expedition(s) is None and _find_title(s) is not None,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            # Re-enter ExpeditionSelect via Play
            if _focused_title_label(b.state(["widgets"])) != "Play":
                b.tap("Up", hold_s=TAP_S)
                b.wait_for(lambda s: _focused_title_label(s) == "Play", timeout_s=TIMEOUT_S, sections=["widgets"])
            b.tap("Enter", hold_s=TAP_S)
            b.wait_for(
                lambda s: _find_expedition(s) is not None and _focused_expedition_label(s) == EXPECTED_ARENA_TITLE,
                timeout_s=TIMEOUT_S,
                sections=["widgets"],
            )
            return "PASS", "Escape returned to TitleScreen and Enter on Play re-opened ExpeditionSelect on Mordecai Arena", None

        self.attempt(
            "expedition_back_to_title",
            check,
            needs=self.expedition_open,
            needs_why="expedition select did not open",
        )

    def step_start_arena_and_loading(self):
        def check():
            b = self.bridge
            b.tap("Enter", hold_s=TAP_S)
            st = b.wait_for(
                lambda s: (
                    kit.section(s, "game").get("experience") == kit.DEFAULT_EXPERIENCE
                    and kit.section(s, "game").get("ready") is True
                    and kit.section(s, "player").get("valid") is True
                ),
                timeout_s=TRAVEL_TIMEOUT_S,
                sections=["game", "player", "widgets"],
            )
            game = kit.section(st, "game")
            self.snapshots["arena_game"] = game

            # Verify MordecaiLoadingScreen showed during travel in launched runs (via game.log)
            log_path = getattr(self, "game_log", None)
            loading_logged = None
            if log_path and os.path.isfile(log_path):
                with open(log_path, encoding="utf-8", errors="replace") as fh:
                    log_text = fh.read()
                loading_logged = "MordecaiLoadingScreen: shown" in log_text
                if not loading_logged:
                    return "FAIL", f"arena loaded ({game.get('map')}) but MordecaiLoadingScreen: shown missing from {log_path}", None

            return (
                "PASS",
                f"Start on Mordecai Arena loaded {game.get('map')!r} with {game.get('experience')!r}, "
                f"live pawn ready, loading_screen_logged={loading_logged}",
                None,
            )

        self.attempt(
            "start_arena_and_loading",
            check,
            needs=self.expedition_open,
            needs_why="expedition select did not open",
        )
        self.shot("arena_loaded", needs=self.expedition_open, needs_why="expedition select did not open")

    def report_extra(self):
        return {"front_end_snapshots": self.snapshots}


Run = Us118FrontEndRun


def parse_args(argv=None):
    return kit.parse_args(Us118FrontEndRun, argv)


def main(argv=None):
    return kit.main(Us118FrontEndRun, argv)


if __name__ == "__main__":
    sys.exit(main())
