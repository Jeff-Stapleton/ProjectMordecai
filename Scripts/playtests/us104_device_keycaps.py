#!/usr/bin/env python3
"""US-104 device-aware keycaps playtest (Tier 4, real input, DevTestMap).

Drives real keyboard and gamepad input through the agent bridge on DevTestMap:
1. Starts on MouseAndKeyboard: confirms HUD keycaps (Interact, Inventory hint, 4 spell slots,
   weapon swap) render KBM keys and the hint label reads "Inventory" with a separate "I" keycap.
2. Walks to HealthPotion with WASD: confirms the focused pickup prompt reads "Pick up Health
   Potion" (no inline "[F]") alongside a separate "F" keycap.
3. Presses a real gamepad input: confirms CommonInput switches to Gamepad (XSX), every visible
   HUD keycap updates to Xbox stock glyphs, the hint label swaps to "Menu" with the Start/Menu
   glyph, and Stone Skin (R slot) switches to the dashed Unbound state with no usable cap.
4. Presses Gamepad X (Gamepad_FaceButton_Left) to collect the pickup, then Gamepad Start to open
   the pause menu and Gamepad B to close it.
5. Presses keyboard I / Escape to switch back to MouseAndKeyboard and confirms every HUD keycap
   and the "Inventory" label return to KBM.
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

STORY = "US-104"
TITLE = "US-104 device-aware keycaps in arena HUD (Tier 4, real input)"
RUN_SUFFIX = "us104"
MAP = kit.DEFAULT_MAP
EXPERIENCE = kit.DEFAULT_EXPERIENCE

PICKUP_LABEL = "TestPickup_HealthPotion"
PICKUP_TARGET = (400.0, 0.0)
PICKUP_PROMPT = "Pick up Health Potion"
KBM_HINT = "Inventory"
PAD_HINT = "Menu"
STONE_SKIN_WIDGET_NAME = "SpellCooldownC.SlotKeycap"

WALK_TOL = 60.0
WALK_TIMEOUT_S = 10.0
TIMEOUT_S = 5.0
TAP_S = 0.1

SCREENSHOTS = {
    "kbm_prompt": "DevTestMap beside Health Potion on KBM: separate F keycap + 'Pick up Health "
                  "Potion', separate I keycap + 'Inventory', and Q/E/R/1 spell caps + Tab swap",
    "gamepad_prompt": "Same frame after real gamepad input: X stock glyph + 'Pick up Health "
                      "Potion', Menu stock glyph + 'Menu', LB/RB/Unbound-dashed/DPad-Up spell "
                      "caps and Y swap cap",
    "gamepad_menu": "Pause menu opened via gamepad Start/Menu button",
    "kbm_restored": "DevTestMap HUD after keyboard I/Escape: KBM keycaps and 'Inventory' restored",
}

PLAN = (
    Step("kbm_hud_keycaps",
         "wait_until KBM HUD hint 'Inventory' + separate 'I' keycap; assert every visible keycap "
         "matches kbm and Stone Skin (SpellCooldownC.SlotKeycap) is bound to R",
         proves=("AC-104.2", "AC-104.4")),
    Step("kbm_pickup_prompt",
         "walk_to HealthPotion (400, 0) via WASD -> 'Pick up Health Potion' label + separate 'F' "
         "keycap and all visible keycaps match kbm",
         proves=("AC-104.4",)),
    Step("switch_to_gamepad",
         "tap real gamepad input (Gamepad_DPad_Down) -> focus.input_type=='Gamepad', every visible "
         "keycap matches focused gamepad family, Interact cap swaps to Xbox X stock glyph, hint "
         "label swaps to 'Menu' with Start/Menu glyph, and Stone Skin (SpellCooldownC.SlotKeycap) "
         "is Unbound with no usable content",
         proves=("AC-104.2", "AC-104.3", "AC-104.4", "AC-104.5")),
    Step("gamepad_interact_pickup",
         "tap Gamepad_FaceButton_Left (X) -> focused pickup collected",
         proves=("AC-104.2", "AC-104.4")),
    Step("gamepad_pause_menu",
         "tap Gamepad_Special_Right (Start) -> pause menu opens; tap Gamepad_FaceButton_Right (B) "
         "-> pause menu closes",
         proves=("AC-104.2",)),
    Step("switch_back_kbm",
         "tap keyboard I -> inventory opens & input_type returns to MouseAndKeyboard; tap Escape "
         "-> pause menu closes, every visible keycap returns to kbm, Stone Skin "
         "(SpellCooldownC.SlotKeycap) restores R, and 'Inventory' label restores",
         proves=("AC-104.2", "AC-104.4", "AC-104.5")),
)


def _keycap_widgets(state):
    widgets = state.get("widgets")
    if not isinstance(widgets, list):
        return []
    out = []
    for w in widgets:
        if isinstance(w, dict) and isinstance(w.get("keycap"), dict):
            name = str(w.get("name") or "")
            owner = str(w.get("owner") or "")
            qual = f"{owner}.{name}" if owner else name
            out.append((qual, w["keycap"]))
    return out


def _expected_device_family(focus):
    if str(focus.get("input_type") or "") != "Gamepad":
        return "kbm"
    pad_name = str(focus.get("gamepad_name") or "").upper()
    if any(tok in pad_name for tok in ("PS5", "PS4", "PLAYSTATION", "DUALSENSE", "DUALSHOCK")):
        return "playstation"
    return "xbox"


def _visible_keycaps(state):
    out = []
    for name, kc in _keycap_widgets(state):
        if kc.get("visible", True):
            out.append((name, kc))
    prompt = kit.section(state, "pickups").get("prompt")
    if isinstance(prompt, dict):
        for field in ("interact_keycap", "hint_keycap"):
            kc = prompt.get(field)
            if isinstance(kc, dict) and kc.get("visible", False):
                out.append((f"pickups.prompt.{field}", kc))
    return out


def _check_all_visible_keycaps_family(state, expected_family):
    visible = _visible_keycaps(state)
    if not visible:
        return f"no visible keycaps found to verify device_family={expected_family!r}"
    mismatches = [
        f"{name}={kc.get('device_family')!r}"
        for name, kc in visible
        if kc.get("device_family") != expected_family
    ]
    if mismatches:
        return (f"mixed keycap device_family on screen (expected {expected_family!r}): "
                f"{', '.join(mismatches)}")
    return None


def _find_keycap_by_name(caps, widget_name):
    for name, kc in caps:
        if name == widget_name:
            return kc
    return None


class Us104DeviceKeycapsRun(kit.PlaytestRun):
    STORY = STORY
    FEATURES = ("combat_hud", "pickups", "pause_menu")
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = MAP
    EXPERIENCE = EXPERIENCE
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    SCRIPT = os.path.abspath(__file__)

    def __init__(self, args):
        super().__init__(args)
        self.keycap_snapshots = {}

    def steps(self):
        self.step_kbm_hud()
        self.step_kbm_prompt()
        self.step_switch_gamepad()
        self.step_gamepad_pickup()
        self.step_gamepad_menu()
        self.step_restore_kbm()

    def step_kbm_hud(self):
        def check(b):
            b.wait_until(
                f"pickups.prompt.hint_visible==true && "
                f"pickups.prompt.hint_text=={kit.lit(KBM_HINT)} && "
                f"pickups.prompt.hint_keycap.key==\"I\" && "
                f"pickups.prompt.hint_keycap.device_family==\"kbm\" && "
                f"pickups.prompt.hint_keycap.bound==true",
                timeout_s=TIMEOUT_S,
            )
            st = b.state(["focus", "pickups", "widgets"])
            focus = kit.section(st, "focus")
            caps = _keycap_widgets(st)
            keys = {kc.get("key") for _, kc in caps}
            self.keycap_snapshots["kbm_start"] = {
                "input_type": focus.get("input_type"),
                "prompt": kit.section(st, "pickups").get("prompt"),
                "keycaps": [{"name": n, **kc} for n, kc in caps],
            }
            if focus.get("input_type") != "MouseAndKeyboard":
                return "FAIL", f"expected MouseAndKeyboard, got {focus.get('input_type')!r}", None
            expected_family = _expected_device_family(focus)
            fam_err = _check_all_visible_keycaps_family(st, expected_family)
            if fam_err:
                return "FAIL", fam_err, None
            stone_cap = _find_keycap_by_name(caps, STONE_SKIN_WIDGET_NAME)
            if stone_cap is None:
                return "FAIL", f"Stone Skin widget {STONE_SKIN_WIDGET_NAME!r} not found on KBM: {[n for n, _ in caps]}", None
            if stone_cap.get("bound") is not True or stone_cap.get("key") != "R":
                return "FAIL", f"Stone Skin ({STONE_SKIN_WIDGET_NAME}) expected bound 'R' on KBM: {stone_cap}", None
            required_keys = {"Q", "E", "R", "One", "Tab"}
            missing = sorted(required_keys - keys)
            if missing:
                return "FAIL", f"missing KBM HUD keycaps {missing} (saw {sorted(keys)})", None
            return ("PASS",
                    f"KBM HUD verified: hint='{KBM_HINT}' + 'I' cap, all visible caps={expected_family}, "
                    f"HUD keys={sorted(keys)}",
                    None)

        self.measure("kbm_hud_keycaps", check)

    def step_kbm_prompt(self):
        def check(b):
            walk_res = b.walk_to(PICKUP_TARGET[0], PICKUP_TARGET[1],
                                 tol=WALK_TOL, timeout_s=WALK_TIMEOUT_S)
            if float(walk_res.get("dist", 9999.0)) > WALK_TOL:
                return "FAIL", f"could not reach {PICKUP_LABEL} at {PICKUP_TARGET}: {walk_res}", None
            b.wait_until(
                f"pickups.focused.label=={kit.lit(PICKUP_LABEL)} && "
                f"pickups.prompt.visible==true && "
                f"pickups.prompt.text=={kit.lit(PICKUP_PROMPT)} && "
                f"pickups.prompt.interact_keycap.key==\"F\" && "
                f"pickups.prompt.interact_keycap.device_family==\"kbm\" && "
                f"pickups.prompt.interact_keycap.bound==true",
                timeout_s=TIMEOUT_S,
            )
            st = b.state(["focus", "pickups", "widgets"])
            focus = kit.section(st, "focus")
            prompt = kit.section(st, "pickups").get("prompt") or {}
            text = str(prompt.get("text") or "")
            if "[F]" in text:
                return "FAIL", f"prompt text still embeds inline keycap: {text!r}", None
            fam_err = _check_all_visible_keycaps_family(st, _expected_device_family(focus))
            if fam_err:
                return "FAIL", fam_err, None
            self.keycap_snapshots["kbm_prompt"] = prompt
            return "PASS", f"label={text!r} with separate 'F' keycap (all visible caps device_family=kbm)", None

        self.measure("kbm_pickup_prompt", check)
        self.shot("kbm_prompt")

    def step_switch_gamepad(self):
        def check(b):
            b.tap("Gamepad_DPad_Down", hold_s=TAP_S)
            b.wait_until('focus.input_type=="Gamepad"', timeout_s=TIMEOUT_S)
            st = b.state(["focus", "pickups", "widgets"])
            focus = kit.section(st, "focus")
            prompt = kit.section(st, "pickups").get("prompt") or {}
            caps = _keycap_widgets(st)
            self.keycap_snapshots["gamepad_prompt"] = {
                "input_type": focus.get("input_type"),
                "gamepad_name": focus.get("gamepad_name"),
                "prompt": prompt,
                "keycaps": [{"name": n, **kc} for n, kc in caps],
            }
            expected_family = _expected_device_family(focus)
            if expected_family == "kbm":
                return "FAIL", f"expected gamepad device family, got {expected_family!r} from {focus}", None
            if str(prompt.get("hint_text")) != PAD_HINT:
                return "FAIL", f"expected gamepad hint {PAD_HINT!r}, got {prompt.get('hint_text')!r}", None
            fam_err = _check_all_visible_keycaps_family(st, expected_family)
            if fam_err:
                return "FAIL", fam_err, None

            interact_cap = prompt.get("interact_keycap") or {}
            hint_cap = prompt.get("hint_keycap") or {}
            if interact_cap.get("key") != "Gamepad_FaceButton_Left" or interact_cap.get("bound") is not True:
                return "FAIL", f"Interact keycap not bound to Gamepad_FaceButton_Left: {interact_cap}", None
            if hint_cap.get("key") != "Gamepad_Special_Right" or hint_cap.get("bound") is not True:
                return "FAIL", f"Hint keycap not bound to Gamepad_Special_Right: {hint_cap}", None
            expected_interact_glyph = "T_PS4_Square" if expected_family == "playstation" else "T_XB1_X"
            expected_hint_glyph = "T_PS4_Options" if expected_family == "playstation" else "T_XB1_Menu"
            if expected_interact_glyph not in str(interact_cap.get("glyph_asset") or ""):
                return "FAIL", f"Interact keycap missing {expected_interact_glyph} stock glyph: {interact_cap}", None
            if expected_hint_glyph not in str(hint_cap.get("glyph_asset") or ""):
                return "FAIL", f"Hint keycap missing {expected_hint_glyph} stock glyph: {hint_cap}", None

            stone_cap = _find_keycap_by_name(caps, STONE_SKIN_WIDGET_NAME)
            if stone_cap is None:
                return ("FAIL",
                        f"Stone Skin keycap widget {STONE_SKIN_WIDGET_NAME!r} not found on gamepad: "
                        f"{[n for n, _ in caps]}",
                        None)
            if (stone_cap.get("state") != "unbound"
                    or stone_cap.get("bound") is not False
                    or stone_cap.get("label")
                    or stone_cap.get("glyph_asset")):
                return ("FAIL",
                        f"Stone Skin ({STONE_SKIN_WIDGET_NAME}) must be Unbound with no usable content on "
                        f"gamepad: {stone_cap}",
                        None)

            pad_keys = {kc.get("key") for _, kc in caps if kc.get("bound")}
            expected_pad_keys = {"Gamepad_LeftShoulder", "Gamepad_RightShoulder", "Gamepad_DPad_Up",
                                 "Gamepad_FaceButton_Top"}
            missing_pad = sorted(expected_pad_keys - pad_keys)
            if missing_pad:
                return "FAIL", f"missing {expected_family} HUD keycaps {missing_pad} (saw {sorted(pad_keys)})", None
            return ("PASS",
                    f"Gamepad ({focus.get('gamepad_name')}, all visible caps={expected_family}): "
                    f"Interact={interact_cap.get('glyph_asset')}, Hint={PAD_HINT!r} ({hint_cap.get('glyph_asset')}), "
                    f"{STONE_SKIN_WIDGET_NAME}=unbound, bound_pad_keys={sorted(pad_keys)}",
                    None)

        self.measure("switch_to_gamepad", check)
        self.shot("gamepad_prompt")

    def step_gamepad_pickup(self):
        def check(b):
            inv_before = kit.section(b.state(["inventory"]), "inventory")
            n0 = int(inv_before.get("count") or 0) + int(inv_before.get("ledger_count") or 0)
            b.tap("Gamepad_FaceButton_Left", hold_s=TAP_S)
            b.wait_until(
                f"pickups.focused.label!={kit.lit(PICKUP_LABEL)}",
                timeout_s=TIMEOUT_S,
            )
            inv_after = kit.section(b.state(["inventory"]), "inventory")
            n1 = int(inv_after.get("count") or 0) + int(inv_after.get("ledger_count") or 0)
            if n1 <= n0:
                return "FAIL", f"inventory total did not increase after Gamepad X ({n0} -> {n1})", None
            return "PASS", f"Gamepad X collected {PICKUP_LABEL} (stored {n0} -> {n1})", None

        self.measure("gamepad_interact_pickup", check)

    def step_gamepad_menu(self):
        def check(b):
            b.tap("Gamepad_Special_Right", hold_s=TAP_S)
            b.wait_until("pause_menu.open==true", timeout_s=TIMEOUT_S)
            self.shot("gamepad_menu")
            b.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
            b.wait_until("pause_menu.open==false", timeout_s=TIMEOUT_S)
            return "PASS", "Gamepad Start opened pause menu and Gamepad B closed it", None

        self.measure("gamepad_pause_menu", check)

    def step_restore_kbm(self):
        def check(b):
            b.tap("I", hold_s=TAP_S)
            b.wait_until(
                "pause_menu.open==true && focus.input_type==\"MouseAndKeyboard\"",
                timeout_s=TIMEOUT_S,
            )
            b.tap("Escape", hold_s=TAP_S)
            b.wait_until(
                f"pause_menu.open==false && "
                f"pickups.prompt.hint_text=={kit.lit(KBM_HINT)} && "
                f"pickups.prompt.hint_keycap.key==\"I\" && "
                f"pickups.prompt.hint_keycap.device_family==\"kbm\"",
                timeout_s=TIMEOUT_S,
            )
            st = b.state(["focus", "pickups", "widgets"])
            focus = kit.section(st, "focus")
            caps = _keycap_widgets(st)
            self.keycap_snapshots["kbm_restored"] = {
                "input_type": focus.get("input_type"),
                "prompt": kit.section(st, "pickups").get("prompt"),
                "keycaps": [{"name": n, **kc} for n, kc in caps],
            }
            fam_err = _check_all_visible_keycaps_family(st, _expected_device_family(focus))
            if fam_err:
                return "FAIL", fam_err, None
            stone_cap = _find_keycap_by_name(caps, STONE_SKIN_WIDGET_NAME)
            if stone_cap is None or stone_cap.get("bound") is not True or stone_cap.get("key") != "R":
                return "FAIL", f"Stone Skin ({STONE_SKIN_WIDGET_NAME}) did not restore 'R' on KBM: {stone_cap}", None
            return ("PASS",
                    f"KBM restored: all visible caps=kbm, hint={KBM_HINT!r} + 'I' cap, "
                    f"{STONE_SKIN_WIDGET_NAME}='R' bound again",
                    None)

        self.measure("switch_back_kbm", check)
        self.shot("kbm_restored")

    def report_extra(self):
        return {"keycap_snapshots": self.keycap_snapshots}


Run = Us104DeviceKeycapsRun


def main(argv=None):
    return kit.main(Us104DeviceKeycapsRun, argv)


if __name__ == "__main__":
    raise SystemExit(main())
