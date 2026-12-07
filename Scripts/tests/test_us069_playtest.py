"""Tests for Scripts/playtests/us069_pause_menu.py against tests/fake_bridge.py.

The fake world models MovementTestMap (fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP]), the map the script
launches.  These prove the playtest's logic and reporting only; they say nothing about the real
game.  Nothing here launches the real game.  Run: py Scripts/run_python_tests.py -k us069
"""

import importlib.util
import io
import json
import os
import re
import sys
import tempfile
import unittest
from unittest import mock

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import agent_bridge as ab  # noqa: E402
import playtest_boot as pb  # noqa: E402
import playtest_kit as kit  # noqa: E402
from tests import fake_bridge as fb  # noqa: E402

PLAYTEST = os.path.join(SCRIPTS, "playtests", "us069_pause_menu.py")
TOKEN = "us069-token"
INPUT_AND_READ_CMDS = {"ping", "state", "key", "click", "screenshot", "wait_until", "wait", "quit"}
TAB_IDS = [t for t, _ in fb.PAUSE_TABS]


def load_playtest():
    spec = importlib.util.spec_from_file_location("us069_pause_menu", PLAYTEST)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


us069 = load_playtest()
# Exercise one representative case in each full fake-world run; the static test below locks the
# shipped 30-trial matrix, and the actual Tier 4 script process retains all 30 real timing cases.
REAL_I_REPRESS_HOLDS_S = us069.I_REPRESS_HOLDS_S
REAL_I_REPRESS_GAPS_S = us069.I_REPRESS_GAPS_S
REAL_I_REPRESS_TRIALS = us069.I_REPRESS_TRIALS
us069.I_REPRESS_TRIALS = ({
    "open_hold_s": 0.001,
    "hold_s": 0.001,
    "gap_s": 0.0,
    "focus": "none",
    "hold_w": False,
},)
us069.I_REPRESS_TAP_S = 0.001
us069.I_REPRESS_TIMEOUT_S = 0.02
us069.I_REPRESS_LATE_TIMEOUT_S = 0.04


def read_jsonl(path):
    with open(path, encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


SHOULDERS = {"Gamepad_LeftShoulder": -1, "Gamepad_RightShoulder": 1}   # the game since US-095
NO_SHOULDERS = {}                                                     # the game before US-095


class PauseMenuWorld(fb.FakeWorld):
    """FakeWorld plus the pause menu's tab contents and its gamepad bindings.

    Defaults model the US-093 game: Character, Skills and Feats have their real content,
    Settings shows the placeholder, B (Gamepad_FaceButton_Right), Escape and Start
    (Gamepad_Special_Right) close the menu on release, and since US-095 LB/RB select the
    previous/next tab (wrapping) and I closes the menu (CommonUI UI action bindings) on the
    key-up of an I press made in the open menu. shoulder_steps maps a shoulder key to the tab step
    it makes
    (NO_SHOULDERS = the game before US-095); i_closes_menu=False is the game before US-095;
    i_close_on="press" closes on the I press instead (the first US-095 build, whose held-I
    repeats would reopen the menu; the fake models no repeats, so a held I simply leaves the
    menu closed during the hold). lose_next_i_press_after_close_number models issue #185.
    """

    def __init__(self, *, character_sheet=True, skills_tab=True, feats_tab=True,
                 shoulder_steps=SHOULDERS, gamepad_back_closes=True, start_toggles=True,
                 menu_blocks_input=True, i_close_on="release",
                 lose_next_i_press_after_close_number=None,
                 held_close_reopens=(), held_close_dodges=(), held_close_early=(),
                 lowercase_attribute_codes=False, resource_line_count=4,
                 attribute_missing_value=False, attribute_missing_modifier=False,
                 attribute_clipped=False, **kwargs):
        kwargs.setdefault("i_closes_menu", True)
        super().__init__(**kwargs)
        self.character_sheet = character_sheet
        self.skills_tab = skills_tab
        self.feats_tab = feats_tab
        self.shoulder_steps = dict(shoulder_steps)
        self.i_close_on = i_close_on
        self.i_close_armed = False
        self.i_close_count = 0
        self.lose_next_i_press_after_close_number = lose_next_i_press_after_close_number
        self.drop_next_i_press = False
        self.pause_close_armed = False
        self.back_close_armed = False
        self.held_close_reopens = set(held_close_reopens)
        self.held_close_dodges = set(held_close_dodges)
        self.held_close_early = set(held_close_early)
        self.held_close_pressed_at = {}
        self.stamina = 100.0
        self.dodge_until = 0.0
        self.gamepad_back_closes = gamepad_back_closes
        self.start_toggles = start_toggles
        self.menu_blocks_input = menu_blocks_input
        self.lowercase_attribute_codes = lowercase_attribute_codes
        self.resource_line_count = resource_line_count
        self.attribute_missing_value = attribute_missing_value
        self.attribute_missing_modifier = attribute_missing_modifier
        self.attribute_clipped = attribute_clipped
        self.skill_category = "Weapon"

    @property
    def game_input_allowed(self):
        return self.ready and (not self.menu_open or not self.menu_blocks_input)

    def open_menu(self, tab="character"):
        self.i_close_armed = False
        self.pause_close_armed = False
        self.back_close_armed = False
        super().open_menu(tab)

    def close_menu(self):
        self.i_close_armed = False
        self.pause_close_armed = False
        self.back_close_armed = False
        super().close_menu()

    def _log_ups(self, before):
        released = [k for k in before if k not in self._held_union()]
        super()._log_ups(before)
        if "I" in released and self.i_close_armed and self.menu_open:
            self.close_menu()
            self.i_close_count += 1
            if self.i_close_count == self.lose_next_i_press_after_close_number:
                self.drop_next_i_press = True
        if (set(released) & {"Escape", "Gamepad_Special_Right"}
                and self.pause_close_armed and self.menu_open):
            self.close_menu()
        if ("Gamepad_FaceButton_Right" in released and self.back_close_armed
                and self.menu_open):
            self.close_menu()
        for key in released:
            if key in self.held_close_reopens and not self.menu_open:
                self.open_menu(self.last_tab or "character")
            pressed_at = self.held_close_pressed_at.pop(key, None)
            if (key in self.held_close_dodges and not self.menu_open
                    and pressed_at is not None and self.real_time() - pressed_at >= 0.2):
                self.dodge_until = self.real_time() + 0.3
                self.stamina -= 20.0
                self.pos[0] -= 400.0

    def _on_key_pressed(self, key):
        if not self.ready:
            return
        if not self.menu_open and key == "I" and self.drop_next_i_press:
            self.drop_next_i_press = False
            return
        if self.menu_open and key in self.held_close_dodges:
            self.held_close_pressed_at[key] = self.real_time()
        if self.menu_open:
            if key in self.held_close_early:
                self.close_menu()
                return
            if key == "I" and self.i_closes_menu and self.i_close_on == "release":
                self.i_close_armed = True
                return
            if key == "Gamepad_FaceButton_Right" and self.gamepad_back_closes:
                self.back_close_armed = True
                return
            if key == "Gamepad_Special_Right" and self.start_toggles:
                self.pause_close_armed = True
                return
            if key == "Escape" and self.escape_closes_menu:
                self.pause_close_armed = True
                return
            if key in self.shoulder_steps:
                i = TAB_IDS.index(self.active_tab)
                self.active_tab = TAB_IDS[(i + self.shoulder_steps[key]) % len(TAB_IDS)]
                return
            if not self.menu_blocks_input and key in ("Q", "E", "R", "One"):
                if self.spell_points >= fb.SPELL_COST:  # the input leaks to gameplay (a bug)
                    self.spell_points -= fb.SPELL_COST
                    self.casts.append(key)
                return
        elif key == "Gamepad_Special_Right" and self.start_toggles:
            self.open_menu(self.last_tab or "character")
            return
        super()._on_key_pressed(key)

    def _s_player(self):
        out = super()._s_player()
        if out.get("valid") is True:
            out["attributes"]["stamina"] = self.stamina
            if self.real_time() < self.dodge_until:
                out["tags"].append("Mordecai.State.Dodging")
        return out

    def _content(self):
        tab = self.active_tab
        placeholder = {"class": "MordecaiPauseMenuPlaceholderWidget", "name": "Placeholder_0",
                       "rect": [160, 150, 960, 520], "texts": ["Coming Soon"], "buttons": []}
        if tab == "character":
            texts = []
            character_rows = []
            resource_rows = []
            if self.character_sheet:
                codes = ["STR", "DEX", "END", "CON", "RES", "DIS", "INT", "WIS", "CHA"]
                names = ["Strength", "Dexterity", "Endurance", "Constitution", "Resistance",
                         "Discipline", "Intelligence", "Wisdom", "Charisma"]
                lookup_keys = [name.lower() for name in names]
                if self.lowercase_attribute_codes:
                    codes = [code.lower() for code in codes]
                groups = (("Physical", range(0, 3)),
                          ("Resilience", range(3, 6)),
                          ("Magical", range(6, 9)))
                for group, indexes in groups:
                    texts.append(group)
                    for index in indexes:
                        value = "--" if self.attribute_missing_value and index == 0 else str(11 + index)
                        modifier = ("--" if self.attribute_missing_modifier and index == 0
                                    else "+8.5%")
                        visible = not (self.attribute_clipped and index == 0)
                        texts += [codes[index], names[index], value, modifier]
                        character_rows.append({
                            "id": lookup_keys[index],
                            "code": codes[index],
                            "name": names[index],
                            "value": value,
                            "modifier": modifier,
                            "visible": visible,
                        })
                # Preserve the old aggregate counts so a checker that does not pair fields to
                # rows false-passes these mutations.
                if self.attribute_missing_value:
                    texts.append("999")
                if self.attribute_missing_modifier:
                    texts.append("+1.0%")
                resources = [("Health", "100 / 100"), ("Stamina", "100 / 100"),
                             ("Spell Points",
                              f"{self.spell_points:.0f} / {self.max_spell_points:.0f}"),
                             ("Posture", "0 / 100")]
                for index, (label, value) in enumerate(resources[:self.resource_line_count]):
                    texts += [label, value]
                    resource_rows.append({
                        "id": ("health", "stamina", "spellpoints", "posture")[index],
                        "label": label,
                        "value": value,
                        "visible": True,
                    })
                texts.append("Physical Damage: +0.0%")
            return {"class": "MordecaiCharacterSheetWidget", "name": "CharacterSheet_0",
                    "rect": [160, 150, 960, 520], "texts": texts, "buttons": [],
                    "character_rows": character_rows, "resource_rows": resource_rows}
        if tab == "skills" and self.skills_tab:
            category_buttons = [
                {"id": category.lower().replace(" & ", "").replace(" ", ""),
                 "label": category, "center": [240, 210 + 58 * i], "enabled": True}
                for i, category in enumerate(("Weapon", "Defense & Armor",
                                              "Movement & Exploration",
                                              "Utility & Interaction", "Magic"))
            ]
            if self.skill_category == "Magic":
                texts = ["Skill Points: 0", "Magic · 11 skills", "Fireball", "0 / 20"]
            else:
                texts = ["Skill Points: 0", "Weapon · 13 skills", "Longswords", "0 / 20"]
            return {"class": "MordecaiSkillTreeWidget", "name": "SkillTree_0",
                    "rect": [160, 150, 960, 520],
                    "texts": texts, "buttons": category_buttons}
        if tab == "feats" and self.feats_tab:
            return {"class": "MordecaiFeatDisplayWidget", "name": "FeatDisplay_0",
                    "rect": [160, 150, 960, 520],
                    "texts": ["Feats: 0 unlocked - 0 Common, 0 Rare, 0 Legendary"],
                    "buttons": []}
        if tab in ("skills", "feats", "settings"):
            return placeholder
        return None

    def buttons(self):
        out = super().buttons()
        if self.menu_painted and self.active_tab == "skills" and self.skills_tab:
            labels = ("Weapon", "Defense & Armor", "Movement & Exploration",
                      "Utility & Interaction", "Magic")
            ids = ("weapon", "defensearmor", "movementexploration",
                   "utilityinteraction", "magic")
            for i, (button_id, label) in enumerate(zip(ids, labels)):
                out.append({"id": button_id, "label": label, "center": [240, 210 + 58 * i],
                            "size": [180, 48], "enabled": True,
                            "action": ("filter", label), "widget": "skills"})
        return out

    def mouse_up(self, conn_id, x, y, button):
        hit = super().mouse_up(conn_id, x, y, button)
        if self.active_tab == "skills" and self.inventory_filter in ("Weapon", "Magic"):
            self.skill_category = self.inventory_filter
        return hit

    def _s_widgets(self):
        out = super()._s_widgets()
        if self.menu_painted:
            content = self._content()
            if content is not None:
                out.append(content)
        return out


class PlaytestCase(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.tmp = self._tmp.name
        self.addCleanup(self._tmp.cleanup)
        self.log = io.StringIO()
        for module in (kit, ab, pb):
            previous = module.set_log_stream(self.log)
            self.addCleanup(module.set_log_stream, previous)
        patcher = mock.patch.object(ab, "SESSION_FILE", os.path.join(self.tmp, "session.json"))
        patcher.start()
        self.addCleanup(patcher.stop)
        self.run_dir = os.path.join(self.tmp, "run")

    def serve(self, faults=None, **world_kwargs):
        # MovementTestMap, the map us069 launches (so the kit's map check passes): no pickups,
        # no enemies
        for key, value in fb.MAP_PRESETS[fb.MOVEMENT_TEST_MAP].items():
            world_kwargs.setdefault(key, value)
        world = PauseMenuWorld(**world_kwargs)
        server = fb.FakeBridgeServer(world, token=TOKEN, shot_dir=self.tmp, faults=faults).start()
        self.addCleanup(server.stop)
        return world, server

    def play(self, server, *extra):
        code = us069.main(["--attach-port", str(server.port), "--token", TOKEN,
                           "--run-dir", self.run_dir, *extra])
        return code, self.report()

    def report(self):
        with open(os.path.join(self.run_dir, "report.json"), encoding="utf-8") as f:
            return json.load(f)

    @staticmethod
    def by_name(report):
        return {c["name"]: c for c in report["checks"]}

    @staticmethod
    def statuses(report, status):
        return [c["name"] for c in report["checks"] if c["status"] == status]


CONTENT_CHECKS = ["character_tab_content", "skills_tab_content", "click_magic_category",
                  "feats_tab_content"]
US095_CHECKS = ["shoulder_switches_tab", "shoulder_rb_switches_tab", "i_closes"]
ISSUE178_CHECKS = [
    "escape_held_close_stays_closed",
    "gamepad_b_held_close_stays_closed",
    "gamepad_start_held_close_stays_closed",
]


class TestUs069CurrentGame(PlaytestCase):
    def test_current_game_passes_all_content_checks(self):
        world, server = self.serve()
        code, rep = self.play(server)
        self.assertEqual(code, 0, self.log.getvalue()[-3000:])
        self.assertEqual(self.statuses(rep, "FAIL"), [])
        # I closed the menu, so final_close has nothing to do
        self.assertEqual(self.statuses(rep, "SKIP"), ["final_close"])
        self.assertEqual(rep["known_failures"], [])
        self.assertEqual(rep["new_failures"], [])
        self.assertEqual(rep["fixed_candidates"], [])
        self.assertEqual(rep["undeclared_checks"], [])
        checks = self.by_name(rep)
        for name in ("experience", "map", "hud_visible", "escape_opens", "menu_input_mode",
                     "tabs_listed",
                     "game_input_blocked", *CONTENT_CHECKS, "click_skills_tab", "click_feats_tab",
                     "settings_placeholder", "shoulder_switches_tab", "shoulder_rb_switches_tab",
                     "escape_closes", "reopen_restores_tab",
                     "gamepad_back_closes", "start_button_opens", "escape_closes_again",
                     "i_opens_inventory", "i_closes", "i_held_closes_on_key_up",
                     "i_release_next_press_trials",
                     *ISSUE178_CHECKS):
            self.assertEqual(checks[name]["status"], "PASS", f"{name}: {checks[name]['detail']}")
        self.assertIn("still closed", checks["i_held_closes_on_key_up"]["detail"])
        self.assertIn("0/1 failures", checks["i_release_next_press_trials"]["detail"])
        for name in ISSUE178_CHECKS:
            self.assertIn("stayed closed", checks[name]["detail"])
        self.assertIn(fb.MOVEMENT_TEST_MAP, checks["map"]["detail"])
        # The '[I] Inventory' hint is on screen with no pickup in the world
        self.assertEqual(world.world_pickups, [])
        self.assertEqual(world.enemies, [])
        self.assertIn("Gamepad_LeftShoulder", checks["shoulder_switches_tab"]["detail"])
        self.assertIn("Gamepad_RightShoulder", checks["shoulder_rb_switches_tab"]["detail"])
        self.assertIn("Weapon", checks["skills_tab_content"]["detail"])
        self.assertIn("0 / 20", checks["skills_tab_content"]["detail"])
        self.assertIn("Feats: 0 unlocked", checks["feats_tab_content"]["detail"])
        self.assertIn("missing exact-case attributes [], missing groups []",
                      checks["character_tab_content"]["detail"])
        self.assertIn("moved 0.0 cm", checks["game_input_blocked"]["detail"])
        # LB went settings -> inventory and RB back to settings, so Escape closed on settings
        # and reopened there.
        tabs = {e["check"]: e["active_tab"] for e in rep["tab_log"]}
        self.assertEqual(tabs["shoulder_switches_tab"], "inventory")
        self.assertEqual(tabs["shoulder_rb_switches_tab"], "settings")
        self.assertEqual(rep["tab_before_close"], "settings")
        self.assertIn('"settings"', checks["reopen_restores_tab"]["detail"])
        self.assertFalse(world.menu_open, "I must leave the menu closed")
        self.assertFalse(world.paused)
        self.assertEqual(world.casts, [], "LB/RB in the open menu must not cast spells")
        self.assertEqual([s["label"] for s in rep["screenshots"]],
                         ["menu_character", "menu_skills", "menu_skills_magic", "menu_feats",
                          "menu_lb", "menu_rb", "menu_closed", "menu_closed_by_i"])
        self.assertIn("DIAGNOSTIC ONLY", rep["evidence"])

    def test_the_acs_in_the_report(self):
        _, server = self.serve()
        code, rep = self.play(server)
        self.assertEqual(code, 0)
        acs = {(a["story"], a["id"]): a for a in rep["acs"]}
        self.assertEqual(acs[("US-069", "AC-069.4")]["status"], "PASS")
        self.assertEqual(acs[("US-069", "AC-069.4")]["checks"],
                         ["click_skills_tab", "click_feats_tab", "shoulder_switches_tab",
                          "shoulder_rb_switches_tab"])
        self.assertEqual(acs[("US-095", "AC-095.4")]["status"], "PASS")
        self.assertEqual(acs[("US-095", "AC-095.4")]["checks"],
                         ["shoulder_switches_tab", "shoulder_rb_switches_tab"])
        self.assertEqual(acs[("US-095", "AC-095.2")]["status"], "PASS")
        self.assertEqual(acs[("US-095", "AC-095.2")]["checks"], ["i_opens_inventory", "i_closes"])
        self.assertEqual(acs[("US-095", "AC-095.5")]["status"], "PASS")
        self.assertEqual(acs[("US-095", "AC-095.5")]["checks"], ["i_held_closes_on_key_up"])
        for key in (("US-069", "AC-069.1"), ("US-069", "AC-069.2"), ("US-069", "AC-069.3"),
                    ("US-069", "AC-069.6"), ("US-069", "AC-069.7"), ("US-069", "AC-069.10"),
                    ("US-069", "AC-069.11")):
            self.assertEqual(acs[key]["status"], "PASS", key)
        for key in (("US-066", "AC-066.3"), ("US-067", "AC-067.3"),
                    ("US-067", "AC-067.4"), ("US-068", "AC-068.8")):
            self.assertEqual(acs[key]["status"], "PASS", key)
            self.assertFalse(acs[key]["known_issue"], key)
        self.assertEqual(
            acs[("US-067", "AC-067.4")]["checks"],
            ["skills_tab_content"],
        )
        self.assertFalse([a for a in rep["acs"] if a["accepted"]],
                         "an attached run never accepts an AC")
        md = open(os.path.join(self.run_dir, "report.md"), encoding="utf-8").read()
        self.assertNotIn("| FAIL", md)
        self.assertIn("## Pause menu tabs", md)

    def test_only_real_input_and_reads_are_sent(self):
        _, server = self.serve()
        self.play(server)
        sent = [e["msg"]["cmd"] for e in read_jsonl(os.path.join(self.run_dir, "bridge.jsonl"))
                if e["dir"] == "send"]
        self.assertLessEqual(set(sent), INPUT_AND_READ_CMDS)
        keys = [r.get("key") for r in server.received if r.get("cmd") == "key"]
        for k in ("Escape", "W", "Q", "Gamepad_LeftShoulder", "Gamepad_RightShoulder",
                  "Gamepad_FaceButton_Right", "Gamepad_Special_Right", "I"):
            self.assertIn(k, keys)
        # Existing I checks use five commands; the representative issue-185 trial uses five more
        # (open tap, close press, close release, immediate short repress tap, cleanup tap).
        self.assertEqual(keys.count("I"), 10)
        actions = [r.get("action") for r in server.received
                   if r.get("cmd") == "key" and r.get("key") == "I"]
        self.assertEqual(actions[:5], ["tap", "tap", "tap", "press", "release"])
        self.assertEqual(actions[5:], ["tap", "press", "release", "tap", "tap"])
        # No wait_until between the closing I release and the immediate short repress tap.
        i_idxs = [idx for idx, r in enumerate(server.received)
                  if r.get("cmd") == "key" and r.get("key") == "I"]
        between = [r.get("cmd") for r in server.received[i_idxs[7] + 1:i_idxs[8]]]
        self.assertNotIn("wait_until", between)
        self.assertFalse([r for r in server.received if r.get("route") == "viewport"])
        self.assertFalse([r for r in server.received if r.get("unsafe")])
        self.assertEqual(len([r for r in server.received if r.get("cmd") == "click"]), 4)


class TestUs069MissingContentMutations(PlaytestCase):
    def test_lowercase_codes_and_only_one_resource_line_fail_character_content(self):
        _, server = self.serve(lowercase_attribute_codes=True, resource_line_count=1)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["character_tab_content"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("STR", check["detail"])
        self.assertIn("Stamina", check["detail"])

    def test_placeholder_value_with_unrelated_number_fails_character_content(self):
        _, server = self.serve(attribute_missing_value=True)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["character_tab_content"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("strength", check["detail"])
        self.assertIn("--", check["detail"])

    def test_placeholder_modifier_with_unrelated_modifier_fails_character_content(self):
        _, server = self.serve(attribute_missing_modifier=True)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["character_tab_content"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("strength", check["detail"])
        self.assertIn("--", check["detail"])

    def test_clipped_attribute_row_fails_character_content(self):
        _, server = self.serve(attribute_clipped=True)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["character_tab_content"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("strength", check["detail"])
        self.assertIn("visible", check["detail"])

    def test_missing_content_fails_exactly_the_content_checks(self):
        world, server = self.serve(character_sheet=False, skills_tab=False, feats_tab=False)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        self.assertEqual(sorted(self.statuses(rep, "FAIL")), sorted(CONTENT_CHECKS))
        self.assertEqual(
            self.statuses(rep, "SKIP"),
            ["screenshot_menu_skills_magic", "final_close"],
        )
        self.assertEqual(sorted(rep["new_failures"]), sorted(CONTENT_CHECKS))
        self.assertEqual(rep["known_failures"], [])
        self.assertEqual(rep["fixed_candidates"], [])
        checks = self.by_name(rep)
        self.assertIn("Coming Soon", checks["skills_tab_content"]["detail"])
        self.assertIn("Coming Soon", checks["feats_tab_content"]["detail"])
        self.assertIn("missing exact-case attributes", checks["character_tab_content"]["detail"])
        self.assertEqual(rep["tab_before_close"], "settings")
        self.assertEqual(self.by_name(rep)["reopen_restores_tab"]["status"], "PASS")
        self.assertFalse(world.menu_open)


class TestUs069BeforeUs095(PlaytestCase):
    """The game before US-095 (issues #23 and #32): the shoulders and I do nothing in the menu.
    The three US-095 checks FAIL as NEW findings (no known_issue any more), and final_close
    closes the menu I left open."""

    def test_dead_shoulders_and_i_fail_as_new(self):
        world, server = self.serve(shoulder_steps=NO_SHOULDERS, i_closes_menu=False)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        self.assertEqual(sorted(self.statuses(rep, "FAIL")), sorted(US095_CHECKS))
        self.assertEqual(sorted(rep["new_failures"]), sorted(US095_CHECKS))
        checks = self.by_name(rep)
        self.assertIn('active_tab=="inventory"', checks["shoulder_switches_tab"]["detail"])
        # RB reads the tab fresh: LB left it on settings, so RB must wrap to character
        self.assertIn('active_tab=="character"', checks["shoulder_rb_switches_tab"]["detail"])
        self.assertEqual(checks["screenshot_menu_lb"]["status"], "SKIP")
        self.assertEqual(checks["screenshot_menu_rb"]["status"], "SKIP")
        self.assertEqual(checks["screenshot_menu_closed_by_i"]["status"], "SKIP")
        self.assertEqual(checks["i_held_closes_on_key_up"]["status"], "SKIP")  # I left it open
        self.assertEqual(checks["final_close"]["status"], "PASS")
        self.assertEqual(rep["tab_before_close"], "settings")
        self.assertFalse(world.menu_open)
        acs = {(a["story"], a["id"]): a for a in rep["acs"]}
        for key in (("US-069", "AC-069.4"), ("US-095", "AC-095.2"), ("US-095", "AC-095.4")):
            self.assertEqual(acs[key]["status"], "FAIL", key)

    def test_reversed_shoulders_fail(self):
        _, server = self.serve(shoulder_steps={"Gamepad_LeftShoulder": 1,
                                               "Gamepad_RightShoulder": -1})
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        # LB went settings -> character (wrapping forward): the wrong way
        self.assertEqual(checks["shoulder_switches_tab"]["status"], "FAIL")
        self.assertIn('active_tab=="inventory"', checks["shoulder_switches_tab"]["detail"])
        # RB from character went back to settings, not on to skills
        self.assertEqual(checks["shoulder_rb_switches_tab"]["status"], "FAIL")
        self.assertIn('active_tab=="skills"', checks["shoulder_rb_switches_tab"]["detail"])

    def test_closing_on_the_i_press_fails_the_held_check(self):
        # The first US-095 build closed on the press: a tap passes, a held I does not stay open
        # (and in the game its repeats would reopen the menu half a second later)
        world, server = self.serve(i_close_on="press")
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["i_closes"]["status"], "PASS")
        held = checks["i_held_closes_on_key_up"]
        self.assertEqual(held["status"], "FAIL")
        self.assertIn("pause_menu.open=False while held", held["detail"])
        self.assertIn("i_held_closes_on_key_up", rep["new_failures"])
        self.assertFalse(world.menu_open)
        self.assertNotIn("I", world._held_union(), "the held I must be released")

    def test_lost_next_i_press_after_held_close_fails_issue185_guard(self):
        # i_closes and i_held_closes_on_key_up are closes 1 and 2. Lose the very next
        # press after the first issue-185 matrix close (close 3), inside the new check.
        world, server = self.serve(lose_next_i_press_after_close_number=3)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["i_release_next_press_trials"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("very next I press did not open Inventory", check["detail"])
        self.assertIn("i_release_next_press_trials", rep["new_failures"])
        self.assertNotIn("I", world._held_union(), "failure recovery must release I")

    def test_each_held_close_reopen_is_caught_and_cleanup_isolates_the_next_check(self):
        cases = {
            "Escape": "escape_held_close_stays_closed",
            "Gamepad_FaceButton_Right": "gamepad_b_held_close_stays_closed",
            "Gamepad_Special_Right": "gamepad_start_held_close_stays_closed",
        }
        for key, failed_check in cases.items():
            with self.subTest(key=key):
                world, server = self.serve(held_close_reopens=(key,))
                code, rep = self.play(server)
                self.assertEqual(code, 1)
                checks = self.by_name(rep)
                self.assertEqual(checks[failed_check]["status"], "FAIL")
                self.assertIn("menu did not close", checks[failed_check]["detail"])
                self.assertEqual(
                    [name for name in ISSUE178_CHECKS if checks[name]["status"] == "FAIL"],
                    [failed_check],
                )
                self.assertFalse(world.menu_open, "cleanup must leave the next check isolated")

    def test_gamepad_b_dodge_leak_is_caught_even_when_the_menu_stays_closed(self):
        world, server = self.serve(held_close_dodges=("Gamepad_FaceButton_Right",))
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        leaked = checks["gamepad_b_held_close_stays_closed"]
        self.assertEqual(leaked["status"], "FAIL")
        self.assertIn("leaked into gameplay", leaked["detail"])
        self.assertIn("stamina 100 -> minimum 80", leaked["detail"])
        self.assertIn("max movement 400.0 cm", leaked["detail"])
        self.assertEqual(
            [name for name in ISSUE178_CHECKS if checks[name]["status"] == "FAIL"],
            ["gamepad_b_held_close_stays_closed"],
        )
        self.assertFalse(world.menu_open)
        self.assertEqual(world.stamina, 80.0)

    def test_a_held_close_that_closes_before_key_up_is_caught(self):
        _, server = self.serve(held_close_early=("Gamepad_FaceButton_Right",))
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["gamepad_b_held_close_stays_closed"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("while held", check["detail"])
        self.assertIn("pause_menu.open=False", check["detail"])

    def test_missing_pause_menu_section_during_held_close_is_a_clean_fail(self):
        world, server = self.serve()
        original_state = world.state
        omitted = False

        def state_without_one_pause_menu(sections=None, radius=1500.0,
                                         include_all_actors=False):
            nonlocal omitted
            state = original_state(sections, radius, include_all_actors)
            if (not omitted and sections == ["player", "pause_menu", "game"]
                    and world.menu_open):
                omitted = True
                state.pop("pause_menu")
            return state

        world.state = state_without_one_pause_menu
        code, rep = self.play(server)
        self.assertTrue(omitted, "the fake must feed a state without pause_menu")
        self.assertEqual(code, 1, self.log.getvalue()[-3000:])
        check = self.by_name(rep)["escape_held_close_stays_closed"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("pause_menu.open=None while held", check["detail"])

    def test_rb_alone_wraps_from_the_last_tab_to_the_first(self):
        _, server = self.serve(shoulder_steps={"Gamepad_RightShoulder": 1})
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["shoulder_switches_tab"]["status"], "FAIL")
        self.assertEqual(checks["shoulder_rb_switches_tab"]["status"], "PASS",
                         checks["shoulder_rb_switches_tab"]["detail"])
        tabs = {e["check"]: e["active_tab"] for e in rep["tab_log"]}
        self.assertEqual(tabs["shoulder_rb_switches_tab"], "character")


class TestUs069Failures(PlaytestCase):
    def test_escape_regression_fails_close_and_skips_the_reopen(self):
        world, server = self.serve(escape_closes_menu=False)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["escape_closes"]["status"], "FAIL")
        self.assertEqual(checks["screenshot_menu_closed"]["status"], "SKIP")
        self.assertEqual(checks["reopen_restores_tab"]["status"], "SKIP")
        # B still closes the menu that Escape left open, and Start reopens it.
        self.assertEqual(checks["gamepad_back_closes"]["status"], "PASS")
        self.assertEqual(checks["start_button_opens"]["status"], "PASS")
        self.assertEqual(checks["escape_closes_again"]["status"], "FAIL")
        self.assertIn("escape_closes", rep["new_failures"])

    def test_game_input_leaking_through_the_menu_fails(self):
        world, server = self.serve(menu_blocks_input=False)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        check = self.by_name(rep)["game_input_blocked"]
        self.assertEqual(check["status"], "FAIL")
        self.assertIn("spell_points 10.0 -> 8.0", check["detail"])
        self.assertEqual(world.casts, ["Q"])

    def test_a_dead_start_button_fails_and_skips_what_needs_the_menu(self):
        world, server = self.serve(start_toggles=False)
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["start_button_opens"]["status"], "FAIL")
        self.assertEqual(checks["escape_closes_again"]["status"], "SKIP")
        self.assertEqual(checks["i_opens_inventory"]["status"], "PASS")

    def test_a_menu_that_does_not_open_skips_the_menu_steps(self):
        _, server = self.serve()
        with mock.patch.object(PauseMenuWorld, "open_menu", lambda self, tab="character": None):
            code, rep = self.play(server)
        self.assertEqual(code, 1)
        checks = self.by_name(rep)
        self.assertEqual(checks["escape_opens"]["status"], "FAIL")
        for name in ("menu_input_mode", "tabs_listed", "game_input_blocked",
                     "character_tab_content", "click_skills_tab", "skills_tab_content",
                     "click_magic_category", "settings_placeholder", "shoulder_switches_tab",
                     "shoulder_rb_switches_tab",
                     "screenshot_menu_lb", "escape_closes", "reopen_restores_tab",
                     "screenshot_menu_character"):
            self.assertEqual(checks[name]["status"], "SKIP", name)

    def test_a_wrong_experience_blocks_the_rest(self):
        _, server = self.serve(experience="B_LyraDefaultExperience")
        code, rep = self.play(server)
        self.assertEqual(code, 1)
        self.assertEqual(self.statuses(rep, "FAIL"), ["experience"])
        self.assertEqual(self.by_name(rep)["final_close"]["status"], "SKIP")

    def test_a_lost_connection_is_infra(self):
        _, server = self.serve(faults=fb.Faults(drop_on_cmd="click"))
        code, rep = self.play(server)
        self.assertEqual(code, 2)  # no gameplay failure precedes the lost bridge now
        checks = self.by_name(rep)
        self.assertEqual(checks["click_skills_tab"]["status"], "FAIL")
        self.assertEqual(checks["click_skills_tab"]["kind"], "infra")
        self.assertIn("connection was lost", checks["escape_closes"]["detail"])


class TestUs069Plan(unittest.TestCase):
    STORY_FOLDERS = ("in-progress", "backlog", "done")

    def story_ac_ids(self, story):
        stories = os.path.join(os.path.dirname(SCRIPTS), "stories")
        paths = [os.path.join(stories, folder, name) for folder in self.STORY_FOLDERS
                 if os.path.isdir(os.path.join(stories, folder))
                 for name in sorted(os.listdir(os.path.join(stories, folder)))
                 if name.startswith(story + "-") and name.endswith(".md")]
        if not paths:
            self.skipTest(f"no story file for {story}")
        with open(paths[0], encoding="utf-8") as f:
            return set(re.findall(r"^- \[[ xX]\] \**(AC[-\w.]*\w)", f.read(), re.M))

    def test_the_plan_is_valid_and_proves_real_acs(self):
        self.assertEqual(kit.plan_problems(us069.Us069Run), [])
        self.assertIs(us069.Run, us069.Us069Run)
        self.assertEqual(us069.Us069Run.STORY, "US-069")
        self.assertEqual(us069.Us069Run.COVERS, ("US-066", "US-067", "US-068", "US-095"))
        for step in us069.PLAN:
            for ac in step.proves:
                story, ac_id = kit.split_ac(ac, "US-069")
                self.assertIn(ac_id, self.story_ac_ids(story), f"{step.check}: {ac}")
        names = [s.check for s in us069.PLAN]
        self.assertEqual(len(names), 27)
        self.assertEqual(names.index("shoulder_rb_switches_tab"),
                         names.index("shoulder_switches_tab") + 1)
        self.assertEqual(
            names[-6:],
            ["i_held_closes_on_key_up", "i_release_next_press_trials",
             *ISSUE178_CHECKS, "final_close"],
        )
        known = {s.check for s in us069.PLAN if s.known_issue}
        self.assertEqual(known, set())
        run = us069.Us069Run(us069.parse_args([]))
        for check in US095_CHECKS + ["i_held_closes_on_key_up"]:
            self.assertIsNone(run.plan_step(check).known_issue, check)
        self.assertEqual(run.plan_step("i_held_closes_on_key_up").proves, ("US-095:AC-095.5",))
        for check in ("i_opens_inventory", "i_closes"):  # AC-095.2: I opens, then I closes
            self.assertEqual(run.plan_step(check).proves, ("US-095:AC-095.2",), check)
        for check in ("shoulder_switches_tab", "shoulder_rb_switches_tab"):
            self.assertEqual(run.plan_step(check).proves, ("AC-069.4", "US-095:AC-095.4"))

    def test_issue185_matrix_is_30_varied_trials(self):
        self.assertEqual(REAL_I_REPRESS_HOLDS_S, (0.03, 0.10, 0.49, 0.51, 0.75, 1.20))
        self.assertEqual(REAL_I_REPRESS_GAPS_S, (0.0, 0.005, 0.016, 0.05, 0.10))
        self.assertEqual(us069.I_REPRESS_FOCUS, ("none", "before", "during"))
        self.assertEqual(len(REAL_I_REPRESS_TRIALS), 30)
        # Every hold x focus combination appears independently at 0-gap (no modular aliasing).
        hold_focus_pairs = {
            (t["hold_s"], t["focus"])
            for t in REAL_I_REPRESS_TRIALS
            if t["gap_s"] == 0.0 and not t["hold_w"] and t["open_hold_s"] < 0.5
        }
        self.assertTrue(
            {(h, f) for h in REAL_I_REPRESS_HOLDS_S for f in us069.I_REPRESS_FOCUS}.issubset(
                hold_focus_pairs
            )
        )
        # All 5 release gaps, opening-I holds past 0.5 s, and W-held trials are included.
        self.assertTrue(set(REAL_I_REPRESS_GAPS_S).issubset({t["gap_s"] for t in REAL_I_REPRESS_TRIALS}))
        self.assertTrue(any(t["open_hold_s"] > 0.5 for t in REAL_I_REPRESS_TRIALS))
        self.assertTrue(any(t["hold_w"] for t in REAL_I_REPRESS_TRIALS))
        self.assertLess(us069.I_REPRESS_TAP_S, 0.5)
        self.assertIn("30 varied trials", us069.PLAN[-5].does)

    def test_plan_prints_the_steps_table(self):
        out = io.StringIO()
        previous = kit.set_log_stream(out)
        self.addCleanup(kit.set_log_stream, previous)
        self.assertEqual(us069.main(["--plan"]), 0)
        rows = [line for line in out.getvalue().splitlines() if line.startswith("| ")]
        self.assertEqual(len(rows), 1 + len(us069.PLAN))
        self.assertTrue(any(r.startswith("| 16 | `reopen_restores_tab` |")
                            and r.endswith("| AC-069.11 |") for r in rows))
        self.assertTrue(any(r.startswith("| 14 | `shoulder_rb_switches_tab` |")
                            and r.endswith("| AC-069.4, US-095:AC-095.4 |") for r in rows), rows)

    def test_expected_tabs_match_the_fake_and_the_story(self):
        self.assertEqual(tuple(us069.EXPECTED_TABS), tuple(fb.PAUSE_TABS))

    def test_the_script_launches_the_movement_test_map(self):
        self.assertEqual(us069.Us069Run.launch_map(), kit.MOVEMENT_TEST_MAP)
        self.assertEqual(kit.MOVEMENT_TEST_MAP, fb.MOVEMENT_TEST_MAP)
        self.assertEqual(us069.Us069Run.expected_experience(), kit.DEFAULT_EXPERIENCE)
        self.assertNotIn("arena", us069.SCREENSHOTS["menu_closed"])
        self.assertNotIn("arena", us069.SCREENSHOTS["menu_closed_by_i"])

    def test_neighbour_tab_wraps(self):
        self.assertEqual(us069.TAB_IDS, tuple(TAB_IDS))
        self.assertEqual(us069._neighbour_tab("settings", -1), "inventory")
        self.assertEqual(us069._neighbour_tab("inventory", 1), "settings")
        self.assertEqual(us069._neighbour_tab("settings", 1), "character")
        self.assertEqual(us069._neighbour_tab("character", -1), "settings")
        self.assertIsNone(us069._neighbour_tab("nonexistent", 1))
        self.assertIsNone(us069._neighbour_tab(None, -1))


if __name__ == "__main__":
    unittest.main()
