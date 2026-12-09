#!/usr/bin/env python3
"""US-110 World Labels Pickups Playtest -- Tier 4 (DevTestMap, REAL input).

Verifies Tin Tally PickupLabel (screen-space NameTag UWidgetComponent replacing legacy
UTextRenderComponent NameLabel) and bridge actors[].text_labels on DevTestMap using real
keyboard and gamepad inputs:
  1. All world pickups expose actors[].text_labels[] with component=='NameTag', visible==true,
     facing>=0.99, upright>=0.99, state in ('near','far'), and actors[].widgets==[] (AC-110.5,
     AC-110.6).
  2. Unidentified Purple Amulet reads its partial name ('Unidentified Purple Amulet'), never the
     hidden true name (AC-110.5).
  3. Walk (WASD) to TestPickup_HealthPotion -> NameTag transitions to state=='focused' and agrees
     with pickups.prompt.text (AC-110.5).
  4. Switch to Gamepad (Gamepad_DPad_Down) and press Gamepad_FaceButton_Left (X) -> pickup is
     collected and its NameTag disappears with the actor (AC-110.5, AC-110.6).
  5. Walk (WASD) to TestPickup_IronOre and tap keyboard F -> pickup is collected cleanly
     (AC-110.5, AC-110.6).

Usage:
  py Scripts/playtests/us110_world_labels_pickups.py
  py Scripts/playtests/us110_world_labels_pickups.py --plan
"""

import os
import sys

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-110"
TITLE = "US-110 Tin Tally PickupLabel & bridge text_labels playtest (Tier 4, real input)"
RUN_SUFFIX = "us110pickups"

HEALTH_POTION_LABEL = "TestPickup_HealthPotion"
HEALTH_POTION_TARGET = (400.0, 0.0)
IRON_ORE_LABEL = "TestPickup_IronOre"
IRON_ORE_TARGET = (300.0, 300.0)
AMULET_LABEL = "TestPickup_MysteriousAmulet"
AMULET_DISPLAY = "Unidentified Purple Amulet"
WALK_TOL = 55.0

PLAN = (
    Step("pickup_nametags", "state actors -> every pickup has actors[].text_labels[] with "
         "component=='NameTag', visible==true, space=='screen', facing==null, upright==null, "
         "state in ('far','near','focused'), and actors[].widgets==[]",
         proves=("AC-110.5", "AC-110.6")),
    Step("unidentified_label", f"{AMULET_LABEL} NameTag reads {AMULET_DISPLAY!r}",
         proves=("AC-110.5",)),
    Step("focus_health_potion", f"walk_to{HEALTH_POTION_TARGET} -> pickups.focused is "
         f"{HEALTH_POTION_LABEL}, NameTag state=='focused', and prompt agrees with NameTag text",
         proves=("AC-110.5",)),
    Step("gamepad_collect_potion", "tap Gamepad_DPad_Down -> tap Gamepad_FaceButton_Left (X) -> "
         f"{HEALTH_POTION_LABEL} leaves pickups.world and inventory.count>=1",
         proves=("AC-110.5", "AC-110.6")),
    Step("keyboard_collect_ore", f"walk_to{IRON_ORE_TARGET} -> tap F -> {IRON_ORE_LABEL} leaves "
         "pickups.world and inventory.ledger_count>=1",
         proves=("AC-110.5", "AC-110.6")),
)


class Run(kit.PlaytestRun):
    STORY = STORY
    TITLE = TITLE
    PLAN = PLAN
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.DEFAULT_MAP
    SECTIONS = ("game", "player", "pickups", "inventory", "actors", "widgets")

    def steps(self):
        b = self.bridge

        b.wait_until("pickups.prompt.hint_visible==true", timeout_s=12.0)
        st = b.state(("actors", "pickups", "widgets"), radius=2500)
        pickup_actors = [a for a in (st.get("actors") or []) if a.get("kind") == "pickup"]

        problems = []
        if len(pickup_actors) < 6:
            problems.append(f"expected >=6 pickup actors, got {len(pickup_actors)}")
        for a in pickup_actors:
            lbl = a.get("label") or a.get("name")
            if a.get("widgets"):
                problems.append(f"{lbl}: NameTag leaked into actors[].widgets ({a.get('widgets')})")
            tls = a.get("text_labels") or []
            if len(tls) != 1:
                problems.append(f"{lbl}: expected 1 text_label, got {len(tls)}")
                continue
            tl = tls[0]
            if tl.get("component") != "NameTag":
                problems.append(f"{lbl}: expected component 'NameTag', got {tl.get('component')!r}")
            if tl.get("visible") is not True:
                problems.append(f"{lbl}: NameTag not visible")
            if tl.get("space") != "screen":
                problems.append(f"{lbl}: expected space='screen', got {tl.get('space')!r}")
            if tl.get("facing") is not None or tl.get("upright") is not None:
                problems.append(
                    f"{lbl}: screen-space NameTag must omit facing/upright, got "
                    f"facing={tl.get('facing')!r}, upright={tl.get('upright')!r}")
            if tl.get("state") not in ("far", "near", "focused"):
                problems.append(f"{lbl}: unexpected state={tl.get('state')!r}")
            if not str(tl.get("text") or "").strip():
                problems.append(f"{lbl}: NameTag text is empty")

        self.shot("pickup_nametags_near")
        self.check(
            "pickup_nametags",
            "PASS" if not problems else "FAIL",
            f"{len(pickup_actors)} pickups verified with screen-space NameTag in text_labels only"
            if not problems else "; ".join(problems))

        # --- Unidentified partial display name ---
        amulet = next((a for a in pickup_actors if a.get("label") == AMULET_LABEL), None)
        amulet_text = ((amulet.get("text_labels") or [{}])[0]).get("text") if amulet else None
        ok_unid = (amulet_text == AMULET_DISPLAY)
        self.check(
            "unidentified_label",
            "PASS" if ok_unid else "FAIL",
            f"{AMULET_LABEL} text={amulet_text!r}")

        # --- Walk to Health Potion & verify Focused state + prompt agreement ---
        ok_focus = False
        try:
            b.walk_to(HEALTH_POTION_TARGET[0], HEALTH_POTION_TARGET[1], tol=WALK_TOL, timeout_s=15.0)
            b.wait_until(f'pickups.focused.label=="{HEALTH_POTION_LABEL}"', timeout_s=6.0)
            st_foc = b.state(("pickups", "actors", "widgets"), radius=2500)
            pot_actor = next((a for a in (st_foc.get("actors") or []) if a.get("label") == HEALTH_POTION_LABEL), None)
            pot_tl = ((pot_actor or {}).get("text_labels") or [{}])[0]
            prompt = ((st_foc.get("pickups") or {}).get("prompt") or {})
            prompt_text = str(prompt.get("text") or "")
            tag_text = str(pot_tl.get("text") or "")
            tag_state = pot_tl.get("state")
            self.shot("pickup_label_focused")
            errs = []
            if tag_state != "focused":
                errs.append(f"NameTag state={tag_state!r}, expected 'focused'")
            if not prompt.get("visible"):
                errs.append("pickups.prompt not visible")
            if not tag_text:
                errs.append("focused NameTag text is empty")
            elif tag_text not in prompt_text:
                errs.append(f"prompt {prompt_text!r} does not contain tag text {tag_text!r}")
            ok_focus = not errs
            self.check(
                "focus_health_potion",
                "PASS" if ok_focus else "FAIL",
                f"state={tag_state!r}, tag={tag_text!r}, prompt={prompt_text!r}"
                if ok_focus else "; ".join(errs))
        except Exception as exc:
            self.check("focus_health_potion", "FAIL", str(exc))

        # --- Collect Health Potion with real Gamepad input ---
        if ok_focus:
            try:
                b.tap("Gamepad_DPad_Down", hold_s=0.1)
                b.wait(0.2)
                b.tap("Gamepad_FaceButton_Left", hold_s=0.1)
                b.wait_until("inventory.count>=1", timeout_s=6.0)
                st_after = b.state(("pickups", "inventory"))
                world_labels = [p.get("label") for p in ((st_after.get("pickups") or {}).get("world") or [])]
                gone = HEALTH_POTION_LABEL not in world_labels
                self.shot("pickup_collected_gamepad")
                self.check(
                    "gamepad_collect_potion",
                    "PASS" if gone else "FAIL",
                    f"inventory.count={(st_after.get('inventory') or {}).get('count')}, potion_gone={gone}")
            except Exception as exc:
                self.check("gamepad_collect_potion", "FAIL", str(exc))
        else:
            self.skip("gamepad_collect_potion", "focus_health_potion failed")

        # --- Walk to Iron Ore & collect with keyboard F ---
        try:
            b.walk_to(IRON_ORE_TARGET[0], IRON_ORE_TARGET[1], tol=WALK_TOL, timeout_s=15.0)
            b.wait_until(f'pickups.focused.label=="{IRON_ORE_LABEL}"', timeout_s=6.0)
            b.tap("F", hold_s=0.1)
            b.wait_until("inventory.ledger_count>=1", timeout_s=6.0)
            st_after = b.state(("pickups", "inventory"))
            world_labels = [p.get("label") for p in ((st_after.get("pickups") or {}).get("world") or [])]
            gone = IRON_ORE_LABEL not in world_labels
            self.check(
                "keyboard_collect_ore",
                "PASS" if gone else "FAIL",
                f"ledger_count={(st_after.get('inventory') or {}).get('ledger_count')}, ore_gone={gone}")
        except Exception as exc:
            self.check("keyboard_collect_ore", "FAIL", str(exc))


def main(argv=None):
    return kit.main(Run, argv)


if __name__ == "__main__":
    sys.exit(main())
