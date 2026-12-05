#!/usr/bin/env python3
"""GitHub issue #206 Tier 4: Stone Skin flat 5 incoming damage reduction.

Drives the packaged CombatTestMap with real input through the agent bridge:
  1. Walk to a safe standoff at (1650, 0) outside TestAttacker's 150 cm melee reach.
  2. Step into TestAttacker melee reach at (2000, 0) WITHOUT Stone Skin and take a control
     BasicSlash hit (expected 15 health damage).
  3. Retreat to the safe standoff at (1650, 0) and wait for health to stabilize.
  4. Tap R (Stone Skin): confirm Mordecai.Status.StoneSkin is active and cast finishes.
  5. Step back into TestAttacker melee reach at (2000, 0) WHILE Stone Skin is active and take
     a second BasicSlash hit (expected 10 health damage = 15 - 5 flat reduction).
"""

import os
import sys
import time

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import capture_dpi  # noqa: E402
import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "ISSUE-206"
TITLE = "Issue #206 Stone Skin flat 5 damage-reduction playtest (Tier 4, real input)"
RUN_SUFFIX = "issue206_stoneskin"

SAFE_SPOT = (1650.0, 0.0)
ATTACKER_SPOT = (2000.0, 0.0)
SPOT_TOL = 45.0
STONE_SKIN_KEY = "R"
TAP_S = 0.1
POLL_S = 0.05
DAMAGE_TIMEOUT_S = 15.0
CAST_TIMEOUT_S = 4.0
STABILIZE_S = 0.35
TAG_STONE_SKIN = "Mordecai.Status.StoneSkin"
TAG_CASTING = "Mordecai.State.Casting"
EXPECTED_CONTROL_DAMAGE = 15.0
EXPECTED_REDUCTION = 5.0
EXPECTED_REDUCED_DAMAGE = EXPECTED_CONTROL_DAMAGE - EXPECTED_REDUCTION
DAMAGE_TOL = 0.05

SCREENSHOTS = {
    "control_hit": "player beside TestAttacker on CombatTestMap after taking a control melee hit "
                   "without Stone Skin: HUD health bar dropped by 15",
    "stoneskin_active": "player at safe standoff on CombatTestMap with Stone Skin active: "
                        "Stone Skin status chip visible before taking the reduced hit",
    "stoneskin_hit": "player beside TestAttacker on CombatTestMap after taking a melee hit while "
                     "Stone Skin is active: HUD health bar dropped by 10 instead of 15",
}

PLAN = (
    Step("walk_to_safe", f"walk_to{SAFE_SPOT} -> reach safe standoff outside TestAttacker reach"),
    Step("control_hit_without_stoneskin", f"walk_to{ATTACKER_SPOT} without '{TAG_STONE_SKIN}' -> "
         f"take one control BasicSlash hit dealing {EXPECTED_CONTROL_DAMAGE:g} damage within "
         f"{DAMAGE_TIMEOUT_S:g}s",
         proves=("ISSUE-206.1",)),
    Step("retreat_to_safe", f"walk_to{SAFE_SPOT} -> retreat outside TestAttacker reach"),
    Step("cast_stoneskin", f"tap {STONE_SKIN_KEY} -> '{TAG_STONE_SKIN}' active and cast finishes "
         f"within {CAST_TIMEOUT_S:g}s",
         proves=("ISSUE-206.1",)),
    Step("stoneskin_hit_reduced", f"walk_to{ATTACKER_SPOT} with '{TAG_STONE_SKIN}' active -> "
         f"take one BasicSlash hit dealing {EXPECTED_REDUCED_DAMAGE:g} damage "
         f"({EXPECTED_REDUCTION:g} less than control) within {DAMAGE_TIMEOUT_S:g}s",
         proves=("ISSUE-206.1",)),
)


def _num(value):
    return float(value) if isinstance(value, (int, float)) and not isinstance(value, bool) else None


def _player(state):
    value = (state or {}).get("player")
    return value if isinstance(value, dict) and value.get("valid") is True else None


def _attr(player, key):
    attrs = (player or {}).get("attributes")
    return _num(attrs.get(key)) if isinstance(attrs, dict) else None


def _tags(player):
    raw = (player or {}).get("tags")
    return [str(t) for t in raw] if isinstance(raw, list) else []


def _damage_pops(player):
    raw = (player or {}).get("damage_pops")
    if not isinstance(raw, list):
        return []
    return [p for p in raw if isinstance(p, dict) and p.get("is_healing") is False]


def _latest_damage_pop_after(player, cutoff_world_time):
    pops = _damage_pops(player)
    fresh = [
        p for p in pops
        if (_num(p.get("spawn_world_time")) or -1.0) > cutoff_world_time + 1e-4
    ]
    return fresh[-1] if fresh else None


class Issue206StoneSkinRun(kit.PlaytestRun):
    STORY = STORY
    FEATURES = ("spells", "combat")
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.COMBAT_TEST_MAP
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    SCRIPT = os.path.abspath(__file__)

    def steps(self):
        safe0_ok, _ = self.walk("walk_to_safe", *SAFE_SPOT, tol=SPOT_TOL)

        def take_control_hit(bridge):
            st0 = bridge.state(["game", "player"])
            p0 = _player(st0)
            if p0 is None or p0.get("is_dead") is True:
                return "FAIL", "player dead or missing before control hit", None
            if TAG_STONE_SKIN in _tags(p0):
                return "FAIL", f"'{TAG_STONE_SKIN}' unexpectedly active before control hit", None
            h_before = _attr(p0, "health")
            if h_before is None:
                return "FAIL", "missing player health before control hit", None
            t_before = _num((st0.get("game") or {}).get("world_time_s")) or 0.0

            bridge.walk_to(*ATTACKER_SPOT, tol=SPOT_TOL, timeout_s=15.0)

            deadline = time.monotonic() + DAMAGE_TIMEOUT_S
            cur_h = h_before
            while time.monotonic() < deadline:
                st = bridge.state(["game", "player"])
                p = _player(st)
                if p is None or p.get("is_dead") is True:
                    return "FAIL", "player died during control hit", None
                cur_h = _attr(p, "health")
                if cur_h is not None and cur_h < h_before - 0.1:
                    if TAG_STONE_SKIN in _tags(p):
                        return "FAIL", f"'{TAG_STONE_SKIN}' became active during control hit", None
                    dmg = round(h_before - cur_h, 2)
                    pop = _latest_damage_pop_after(p, t_before)
                    pop_amt = _num(pop.get("amount")) if pop else None
                    pop_ok = (pop_amt is not None
                              and abs(pop_amt - EXPECTED_CONTROL_DAMAGE) <= DAMAGE_TOL)
                    ok = abs(dmg - EXPECTED_CONTROL_DAMAGE) <= DAMAGE_TOL and pop_ok
                    detail = (f"without Stone Skin: health {h_before:g} -> {cur_h:g} "
                              f"(control_damage={dmg:g}, expected={EXPECTED_CONTROL_DAMAGE:g}, "
                              f"damage_pop={pop_amt})")
                    return ("PASS" if ok else "FAIL"), detail, {
                        "control_damage": dmg,
                        "health_before": h_before,
                        "health_after": cur_h,
                        "damage_pop": pop_amt,
                    }
                time.sleep(POLL_S)
            return ("FAIL",
                    f"no control hit observed within {DAMAGE_TIMEOUT_S:g}s "
                    f"(health={cur_h}/{h_before})", None)

        ctrl_ok, ctrl_data = self.measure(
            "control_hit_without_stoneskin", take_control_hit,
            needs=safe0_ok, needs_why="not run: walk_to_safe failed")
        self.shot("control_hit", needs=ctrl_ok,
                  needs_why="not taken: control hit failed")

        retreat_ok, _ = self.walk(
            "retreat_to_safe", *SAFE_SPOT, tol=SPOT_TOL,
            needs=ctrl_ok, needs_why="not run: control hit failed")

        def cast_stoneskin(bridge):
            time.sleep(STABILIZE_S)
            st0 = bridge.state(["game", "player"])
            p0 = _player(st0)
            if p0 is None or p0.get("is_dead") is True:
                return "FAIL", "player dead or missing before casting Stone Skin", None
            sp0 = _attr(p0, "spell_points")
            bridge.tap(STONE_SKIN_KEY, hold_s=TAP_S)
            deadline = time.monotonic() + CAST_TIMEOUT_S
            seen_tag = False
            while time.monotonic() < deadline:
                st = bridge.state(["game", "player"])
                p = _player(st)
                if p is None or p.get("is_dead") is True:
                    return "FAIL", "player died while casting Stone Skin", None
                tags = _tags(p)
                if TAG_STONE_SKIN in tags:
                    seen_tag = True
                if seen_tag and TAG_CASTING not in tags:
                    h_ready = _attr(p, "health")
                    sp_now = _attr(p, "spell_points")
                    t_ready = _num((st.get("game") or {}).get("world_time_s")) or 0.0
                    detail = (f"'{TAG_STONE_SKIN}' active; SP {sp0} -> {sp_now}; "
                              f"health={h_ready:g}")
                    return "PASS", detail, {
                        "health_before": h_ready,
                        "world_time": t_ready,
                    }
                time.sleep(POLL_S)
            return ("FAIL",
                    f"'{TAG_STONE_SKIN}' not ready within {CAST_TIMEOUT_S:g}s "
                    f"(seen_tag={seen_tag})", None)

        cast_ok, cast_data = self.measure(
            "cast_stoneskin", cast_stoneskin,
            needs=retreat_ok, needs_why="not run: retreat_to_safe failed")
        self.shot("stoneskin_active", needs=cast_ok,
                  needs_why="not taken: cast_stoneskin failed")

        def take_stoneskin_hit(bridge):
            st0 = bridge.state(["game", "player"])
            p0 = _player(st0)
            if p0 is None or p0.get("is_dead") is True:
                return "FAIL", "player dead or missing before Stone Skin hit", None
            if TAG_STONE_SKIN not in _tags(p0):
                return "FAIL", f"'{TAG_STONE_SKIN}' expired before walking in", None
            h_before = _attr(p0, "health")
            if h_before is None:
                return "FAIL", "missing player health before Stone Skin hit", None
            t_before = _num((st0.get("game") or {}).get("world_time_s")) or 0.0
            control_damage = (ctrl_data or {}).get("control_damage", EXPECTED_CONTROL_DAMAGE)

            bridge.walk_to(*ATTACKER_SPOT, tol=SPOT_TOL, timeout_s=15.0)

            deadline = time.monotonic() + DAMAGE_TIMEOUT_S
            cur_h = h_before
            while time.monotonic() < deadline:
                st = bridge.state(["game", "player"])
                p = _player(st)
                if p is None or p.get("is_dead") is True:
                    return "FAIL", "player died during Stone Skin hit", None
                tags = _tags(p)
                cur_h = _attr(p, "health")
                if cur_h is not None and cur_h < h_before - 0.1:
                    ss_active = TAG_STONE_SKIN in tags
                    dmg = round(h_before - cur_h, 2)
                    diff = round(control_damage - dmg, 2)
                    pop = _latest_damage_pop_after(p, t_before)
                    pop_amt = _num(pop.get("amount")) if pop else None
                    pop_ok = (pop_amt is not None
                              and abs(pop_amt - EXPECTED_REDUCED_DAMAGE) <= DAMAGE_TOL)
                    ok = (ss_active
                          and abs(dmg - EXPECTED_REDUCED_DAMAGE) <= DAMAGE_TOL
                          and abs(diff - EXPECTED_REDUCTION) <= DAMAGE_TOL
                          and pop_ok)
                    detail = (f"with Stone Skin: health {h_before:g} -> {cur_h:g} "
                              f"(stoneskin_damage={dmg:g}, control_damage={control_damage:g}, "
                              f"reduction={diff:g}, expected={EXPECTED_REDUCED_DAMAGE:g}, "
                              f"tag_active={ss_active}, damage_pop={pop_amt})")
                    return ("PASS" if ok else "FAIL"), detail, {
                        "control_damage": control_damage,
                        "stoneskin_damage": dmg,
                        "reduction": diff,
                        "tag_active": ss_active,
                        "damage_pop": pop_amt,
                    }
                if TAG_STONE_SKIN not in tags:
                    return ("FAIL",
                            f"'{TAG_STONE_SKIN}' expired before an enemy hit landed "
                            f"(health stayed {cur_h:g})", None)
                time.sleep(POLL_S)
            return ("FAIL",
                    f"no Stone Skin hit observed within {DAMAGE_TIMEOUT_S:g}s "
                    f"(health={cur_h}/{h_before})", None)

        ss_ok, _ = self.measure(
            "stoneskin_hit_reduced", take_stoneskin_hit,
            needs=cast_ok, needs_why="not run: cast_stoneskin failed")
        self.shot("stoneskin_hit", needs=ss_ok,
                  needs_why="not taken: stoneskin_hit_reduced failed")


Run = Issue206StoneSkinRun


def main(argv=None):
    capture_dpi.make_dpi_aware()
    args = kit.parse_args(Issue206StoneSkinRun, argv)
    if args.plan:
        try:
            sys.stdout.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
        print(kit.plan_table(Issue206StoneSkinRun), flush=True)
        return kit.EXIT_PASS
    return Issue206StoneSkinRun(args).execute()


if __name__ == "__main__":
    sys.exit(main())
