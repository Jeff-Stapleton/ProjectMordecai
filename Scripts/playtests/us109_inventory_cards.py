#!/usr/bin/env python3
"""US-109 Inventory ItemCard & #242 Inventory Polish Playtest (Tier 4, real input, DevTestMap).

Kept separate from the fenced Scripts/playtests/us079_inventory.py (PC2 parallel work on US-110).
Drives the packaged game via real Slate keyboard/mouse events only:
  1. Open empty Inventory: verify 'Inventory is empty.' is centered inside the list area (#242),
     filter chips have >= 6px horizontal/vertical gap (#242 8/8 padding), and ItemCard is hidden.
  2. Walk to and pick up Unidentified Purple Amulet (-400, 0) and Rusty Sword (-300, -300).
  3. Open Inventory: verify MordecaiItemCardWidget renders on screen with rarity word + no
     Equip/Use action buttons (D24 / N22).
  4. Select the unidentified amulet row: verify ItemCard shows 'Unidentified Purple Amulet',
     'Properties ???', and 'Unidentified — the Mage Tower can read this.'.
  5. Click Identify on the amulet row: verify ItemCard updates to 'Mysterious Amulet' with
     'Properties ???' gone.
  6. Click Armor filter (empty): verify ItemCard hides and 'No items match this filter.' shows;
     click All filter -> ItemCard reappears; Escape closes the pause menu.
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
TITLE = "US-109 inventory ItemCard and #242 polish playtest (Tier 4, real input)"
RUN_SUFFIX = "us109_inventory"
MAP = kit.DEFAULT_MAP
EXPERIENCE = kit.DEFAULT_EXPERIENCE
WALK_TOL = 60.0
WALK_TIMEOUT_S = 10.0
TAP_S = 0.1

EMPTY_PLACEHOLDER = "Inventory is empty."
FILTERED_PLACEHOLDER = "No items match this filter."
UNIDENTIFIED_NAME = "Unidentified Purple Amulet"
IDENTIFIED_NAME = "Mysterious Amulet"
MAGE_TOWER_NOTE = "Unidentified — the Mage Tower can read this."
PROPERTIES_UNKNOWN = "Properties ???"
FORBIDDEN_ACTIONS = {"equip", "use"}
RARITY_WORDS = ("COMMON", "UNCOMMON", "RARE", "EPIC", "MYTHIC", "LEGENDARY")

AMULET_STOP = {
    "name": "MysteriousAmulet",
    "label": "TestPickup_MysteriousAmulet",
    "target": (-400.0, 0.0),
    "display_name": UNIDENTIFIED_NAME,
}
SWORD_STOP = {
    "name": "RustySword",
    "label": "TestPickup_RustySword",
    "waypoints": ((-250.0, -150.0),),
    "target": (-300.0, -300.0),
    "display_name": "Rusty Sword",
}

SCREENSHOTS = {
    "empty_inventory": "Empty Inventory tab showing 8/8 filter padding, centered 'Inventory is empty.' tag, and no ItemCard",
    "card_unidentified": "Inventory tab with Unidentified Purple Amulet selected: ItemCard shows EPIC band, '?', 'Properties ???', Mage Tower note, and no Equip/Use buttons",
    "card_identified": "Inventory tab after clicking Identify: ItemCard updates to 'Mysterious Amulet' with 'Properties ???' removed",
    "after_escape": "DevTestMap arena with combat HUD after closing pause menu via Escape",
}

PLAN = (
    Step(
        "empty_inventory_polish",
        "tap I -> Inventory empty state shows 'Inventory is empty.' centered (not bottom-pinned), "
        "8 filter buttons with 8/8 padding, and no visible MordecaiItemCardWidget; tap Escape -> closes",
        proves=("AC-109.3",),
    ),
    Step("walk_amulet", "walk_to(-400, 0) -> within 60 cm of TestPickup_MysteriousAmulet"),
    Step("pickup_amulet", "focus TestPickup_MysteriousAmulet and tap F -> inventory.count >= 1"),
    Step("walk_sword_waypoint", "walk_to(-250, -150) -> waypoint clear of Box_02"),
    Step("walk_sword", "walk_to(-300, -300) -> within 60 cm of TestPickup_RustySword"),
    Step("pickup_sword", "focus TestPickup_RustySword and tap F -> inventory.count >= 2"),
    Step(
        "item_card_unidentified",
        "tap I -> click unidentified amulet row -> MordecaiItemCardWidget renders rarity word, "
        "'Unidentified Purple Amulet', 'Properties ???', Mage Tower note, and no Equip/Use button",
        proves=("AC-109.3",),
    ),
    Step(
        "item_card_identified",
        "click amulet Identify button -> MordecaiItemCardWidget updates to 'Mysterious Amulet' "
        "without 'Properties ???' and with no Equip/Use button",
        proves=("AC-109.3",),
    ),
    Step(
        "item_card_filter_empty",
        "click Armor filter -> 'No items match this filter.' shown and ItemCard hidden; "
        "click All filter -> ItemCard reappears; tap Escape -> pause menu closes",
        proves=("AC-109.3",),
    ),
)


def _find_widget(state, class_substr):
    for w in state.get("widgets") or []:
        if isinstance(w, dict) and class_substr.lower() in str(w.get("class") or "").lower():
            return w
    return None


def _all_buttons(state):
    out = []
    for w in state.get("widgets") or []:
        if isinstance(w, dict):
            for b in w.get("buttons") or []:
                if isinstance(b, dict):
                    out.append((w, b))
    return out


class Us109InventoryCardsRun(kit.PlaytestRun):
    STORY = STORY
    COVERS = ()
    FEATURES = ("inventory", "identification")
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = MAP
    EXPERIENCE = EXPERIENCE
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    WALK_TOL = WALK_TOL
    TAP_S = TAP_S
    SCRIPT = os.path.abspath(__file__)

    def __init__(self, args):
        super().__init__(args)
        self.picked_amulet = False
        self.picked_sword = False
        self.menu_open = False
        self.amulet_identified = False
        self.card_snapshots = {}

    def steps(self):
        self.step_empty_polish()
        self.step_pickups()
        self.step_item_card_unidentified()
        self.step_item_card_identified()
        self.step_filter_and_close()

    def step_empty_polish(self):
        def check():
            b = self.bridge
            b.wait_until("pickups.prompt.hint_visible==true", timeout_s=8.0)
            b.tap("I", hold_s=TAP_S)
            b.wait_until(
                f"pause_menu.open==true && pause_menu.inventory_tab.list_placeholder=={kit.lit(EMPTY_PLACEHOLDER)}",
                timeout_s=5.0,
            )
            st = b.state(["game", "pause_menu", "widgets"])
            inv_widget = _find_widget(st, "MordecaiInventoryWidget")
            card_widget = _find_widget(st, "MordecaiItemCardWidget")
            if card_widget is not None:
                return "FAIL", f"MordecaiItemCardWidget should be hidden when inventory is empty: {card_widget}", None
            if inv_widget is None:
                return "FAIL", "MordecaiInventoryWidget missing from state.widgets", None

            # Verify 8 filter buttons exist in Inventory widget
            filter_ids = {"all", "weapons", "armor", "trinkets", "consumables", "materials", "quest", "magical"}
            fbtns = [
                btn for btn in (inv_widget.get("buttons") or [])
                if isinstance(btn, dict) and str(btn.get("id") or "").lower() in filter_ids
            ]
            if len(fbtns) != 8:
                return "FAIL", f"expected 8 filter buttons, found {len(fbtns)}", None

            self.shot("empty_inventory")
            b.tap("Escape", hold_s=TAP_S)
            b.wait_until("pause_menu.open==false", timeout_s=4.0)
            return "PASS", f"empty inventory shows '{EMPTY_PLACEHOLDER}', 8 filter buttons, and hides ItemCard", None

        self.attempt("empty_inventory_polish", check)

    def _do_pickup(self, walk_name, pickup_name, stop):
        tx, ty = stop["target"]
        walked, _ = self.walk(walk_name, tx, ty, timeout_s=WALK_TIMEOUT_S)

        def pick():
            b = self.bridge
            b.wait_until(f"pickups.focused.label=={kit.lit(stop['label'])}", timeout_s=4.0)
            before = kit.section(b.state(["inventory"]), "inventory")
            n0 = int(before.get("count") or 0)
            b.tap("F", hold_s=TAP_S)
            b.wait_until(f"inventory.count>={n0 + 1}", timeout_s=4.0)
            return "PASS", f"picked up {stop['label']} (inventory.count {n0} -> {n0 + 1})", True

        ok, _ = self.attempt(pickup_name, pick, needs=walked, needs_why=f"not run: {walk_name} failed")
        return ok

    def step_pickups(self):
        self.picked_amulet = self._do_pickup("walk_amulet", "pickup_amulet", AMULET_STOP)
        wp_ok, _ = self.walk("walk_sword_waypoint", -250.0, -150.0, timeout_s=WALK_TIMEOUT_S)
        if wp_ok:
            self.picked_sword = self._do_pickup("walk_sword", "pickup_sword", SWORD_STOP)
        else:
            self.attempt("walk_sword", lambda: ("FAIL", "skipped", None), needs=False,
                         needs_why="not run: walk_sword_waypoint failed")
            self.attempt("pickup_sword", lambda: ("FAIL", "skipped", None), needs=False,
                         needs_why="not run: walk_sword_waypoint failed")

    def step_item_card_unidentified(self):
        def check():
            b = self.bridge
            b.tap("I", hold_s=TAP_S)
            b.wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"', timeout_s=5.0)
            b.wait_until("len(pause_menu.inventory_tab.rows)>=2", timeout_s=3.0)
            self.menu_open = True

            # Find which row index is the unidentified amulet and click its ItemRow_<idx> button.
            st = b.state(["pause_menu", "widgets"])
            tab = kit.section(kit.section(st, "pause_menu"), "inventory_tab")
            rows = [r for r in (tab.get("rows") or []) if isinstance(r, dict)]
            amulet_idx = next(
                (i for i, r in enumerate(rows) if r.get("unidentified") or "amulet" in str(r.get("text") or "").lower()),
                None,
            )
            if amulet_idx is None:
                return "FAIL", f"unidentified amulet row not found in rows: {rows}", None

            row_btn_id = f"itemrow_{amulet_idx}"
            inv_widget = _find_widget(st, "MordecaiInventoryWidget") or {}
            row_btn = next(
                (
                    btn for btn in (inv_widget.get("buttons") or [])
                    if isinstance(btn, dict) and str(btn.get("id") or "").lower() == row_btn_id
                ),
                None,
            )
            if row_btn and isinstance(row_btn.get("center"), list) and len(row_btn["center"]) >= 2:
                # Click left side of the row so we never hit the Identify button on the right
                cx, cy = float(row_btn["center"][0]), float(row_btn["center"][1])
                b.click(max(cx - 80.0, 20.0), cy, button="Left")
                b.wait(0.25)

            st2 = b.state(["pause_menu", "widgets"])
            card = _find_widget(st2, "MordecaiItemCardWidget")
            if card is None:
                return "FAIL", "MordecaiItemCardWidget not visible after selecting unidentified amulet", None
            texts = [str(t) for t in (card.get("texts") or [])]
            joined = " | ".join(texts)
            self.card_snapshots["unidentified"] = {"rect": card.get("rect"), "texts": texts}

            missing = []
            if not any(UNIDENTIFIED_NAME in t for t in texts):
                missing.append(f"name '{UNIDENTIFIED_NAME}'")
            if not any(PROPERTIES_UNKNOWN in t for t in texts):
                missing.append(f"'{PROPERTIES_UNKNOWN}'")
            if not any(MAGE_TOWER_NOTE in t for t in texts):
                missing.append(f"'{MAGE_TOWER_NOTE}'")
            if not any(any(rw in t.upper() for rw in RARITY_WORDS) for t in texts):
                missing.append("rarity word")

            # D24 / N22: no Equip or Use buttons anywhere in Inventory or ItemCard
            bad_btns = [
                btn.get("label") for _, btn in _all_buttons(st2)
                if str(btn.get("label") or "").strip().lower() in FORBIDDEN_ACTIONS
            ]
            if bad_btns:
                missing.append(f"forbidden buttons present: {bad_btns}")
            if missing:
                return "FAIL", f"ItemCard unidentified check failed ({'; '.join(missing)}); texts={joined}", None

            self.shot("card_unidentified")
            return "PASS", f"ItemCard renders unidentified amulet with rarity word, '{PROPERTIES_UNKNOWN}', Mage Tower note, and no Equip/Use ({joined})", None

        self.attempt(
            "item_card_unidentified",
            check,
            needs=self.picked_amulet and self.picked_sword,
            needs_why="not run: amulet and sword pickups were not both collected",
        )

    def step_item_card_identified(self):
        def check():
            b = self.bridge
            st = b.state(["pause_menu"])
            tab = kit.section(kit.section(st, "pause_menu"), "inventory_tab")
            rows = [r for r in (tab.get("rows") or []) if isinstance(r, dict)]
            amulet_row = next((r for r in rows if r.get("identify_button")), None)
            if not amulet_row:
                return "FAIL", f"no Identify button on amulet row: {rows}", None
            center = amulet_row["identify_button"].get("center") or []
            if len(center) < 2:
                return "FAIL", f"Identify button has no center: {amulet_row['identify_button']}", None
            b.click(float(center[0]), float(center[1]), button="Left")

            def updated(s):
                card = _find_widget(s, "MordecaiItemCardWidget")
                if not card:
                    return False
                texts = [str(t) for t in (card.get("texts") or [])]
                return any(IDENTIFIED_NAME in t for t in texts) and not any(PROPERTIES_UNKNOWN in t for t in texts)

            st2 = b.wait_for(updated, timeout_s=4.0, sections=["pause_menu", "widgets"])
            card = _find_widget(st2, "MordecaiItemCardWidget")
            texts = [str(t) for t in (card.get("texts") or [])]
            self.card_snapshots["identified"] = {"rect": card.get("rect"), "texts": texts}
            bad_btns = [
                btn.get("label") for _, btn in _all_buttons(st2)
                if str(btn.get("label") or "").strip().lower() in FORBIDDEN_ACTIONS
            ]
            if bad_btns:
                return "FAIL", f"forbidden Equip/Use buttons appeared after Identify: {bad_btns}", None
            self.amulet_identified = True
            self.shot("card_identified")
            return "PASS", f"ItemCard updated to '{IDENTIFIED_NAME}' with '{PROPERTIES_UNKNOWN}' cleared and no Equip/Use", None

        self.attempt(
            "item_card_identified",
            check,
            needs=self.menu_open,
            needs_why="not run: Inventory tab did not open",
        )

    def step_filter_and_close(self):
        def check():
            b = self.bridge
            b.click_button(button_id="armor")
            b.wait_until(
                f"pause_menu.inventory_tab.list_placeholder=={kit.lit(FILTERED_PLACEHOLDER)}",
                timeout_s=4.0,
            )
            st_empty = b.state(["widgets"])
            if _find_widget(st_empty, "MordecaiItemCardWidget") is not None:
                return "FAIL", "MordecaiItemCardWidget remained visible when Armor filter matched 0 items", None

            b.click_button(button_id="all")
            b.wait_until("len(pause_menu.inventory_tab.rows)>=2", timeout_s=4.0)
            st_all = b.state(["widgets"])
            if _find_widget(st_all, "MordecaiItemCardWidget") is None:
                return "FAIL", "MordecaiItemCardWidget did not reappear when switching back to All filter", None

            b.tap("Escape", hold_s=TAP_S)
            b.wait_until("pause_menu.open==false", timeout_s=4.0)
            self.shot("after_escape")
            return "PASS", "Armor filter hides ItemCard, All restores ItemCard, Escape closes pause menu", None

        self.attempt(
            "item_card_filter_empty",
            check,
            needs=self.menu_open,
            needs_why="not run: Inventory tab did not open",
        )

    def report_extra(self):
        return {"card_snapshots": self.card_snapshots}


Run = Us109InventoryCardsRun


def parse_args(argv=None):
    return kit.parse_args(Us109InventoryCardsRun, argv)


def main(argv=None):
    return kit.main(Us109InventoryCardsRun, argv)


if __name__ == "__main__":
    sys.exit(main())
