#!/usr/bin/env python3
"""GitHub issue #206 Tier 4: Restoration broadcasts server-authoritative healing pops.

Drives the packaged CombatTestMap with real input through the agent bridge:
  1. Walk to TestAttacker at (2000, 0) and take a BasicSlash hit (player health drops below max,
     and player.damage_pops records a non-healing damage pop).
  2. Step back to a safe spot at (1650, 0) outside TestAttacker's 150 cm melee reach so the
     player can observe Restoration ticks without taking further hits.
  3. Tap One (Restoration): confirm Mordecai.Status.Restoration, health rising, and
     player.damage_pops receiving green healing pop entries (is_healing=True, amount==8 per tick).
  4. Wait for Restoration to expire and confirm no additional healing pops fire afterwards.

Note: Stone Skin DamageReduction (Item 1 of #206) is intentionally NOT tested here because it is
blocked on conflicting design docs and DA_Spell_StoneSkin BasePower=50 vs enemy BasePower=15.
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
TITLE = "Issue #206 Restoration healing-pop playtest (Tier 4, real input)"
RUN_SUFFIX = "issue206"

ATTACKER_SPOT = (2000.0, 0.0)
SAFE_SPOT = (1650.0, 0.0)
SPOT_TOL = 45.0
RESTORATION_KEY = "One"
TAP_S = 0.1
POLL_S = 0.08
DAMAGE_TIMEOUT_S = 15.0
HEAL_POP_TIMEOUT_S = 5.0
EXPIRE_TIMEOUT_S = 9.0
POST_EXPIRY_HOLD_S = 1.5
TAG_RESTORATION = "Mordecai.Status.Restoration"
EXPECTED_HEAL_PER_TICK = 8

SCREENSHOTS = {
    "damaged": "player beside TestAttacker on CombatTestMap after taking a melee hit: "
               "HUD health bar below full",
    "restoration_tick": "player at safe standoff on CombatTestMap while Restoration is active "
                        "and healing pops have been broadcast: Restoration status chip visible "
                        "and health recovering",
    "after_expiry": "player at safe standoff after Restoration expired: Restoration status chip "
                    "gone and health stabilized",
}

PLAN = (
    Step("walk_to_attacker", f"walk_to{ATTACKER_SPOT} -> within {SPOT_TOL:g} cm of TestAttacker"),
    Step("attacker_damages_player", f"stand in melee reach -> player health drops below max and "
         f"player.damage_pops records a damage pop within {DAMAGE_TIMEOUT_S:g}s",
         proves=("ISSUE-206.2",)),
    Step("step_back_safe", f"walk_to{SAFE_SPOT} -> retreat outside TestAttacker melee reach"),
    Step("restoration_healing_pop", f"tap {RESTORATION_KEY} -> '{TAG_RESTORATION}' active, "
         f"health rises, and player.damage_pops receives a healing pop (is_healing=true, "
         f"amount={EXPECTED_HEAL_PER_TICK}) within {HEAL_POP_TIMEOUT_S:g}s",
         proves=("ISSUE-206.2",)),
    Step("restoration_stops_after_expiry", f"wait for '{TAG_RESTORATION}' to expire -> no new "
         f"healing pops arrive during {POST_EXPIRY_HOLD_S:g}s after expiry",
         proves=("ISSUE-206.2",)),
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


def _pops(player):
    raw = (player or {}).get("damage_pops")
    return [p for p in raw if isinstance(p, dict)] if isinstance(raw, list) else []


def _healing_pops(player):
    return [p for p in _pops(player) if p.get("is_healing") is True]


def _damage_pops(player):
    return [p for p in _pops(player) if p.get("is_healing") is False]


class Issue206Run(kit.PlaytestRun):
    STORY = STORY
    FEATURES = ("spells", "status_effects")
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.COMBAT_TEST_MAP
    SCREENSHOTS = SCREENSHOTS
    PLAN = PLAN
    SCRIPT = os.path.abspath(__file__)

    def steps(self):
        walked, _ = self.walk("walk_to_attacker", *ATTACKER_SPOT, tol=SPOT_TOL)

        def take_hit(bridge):
            st0 = bridge.state(["player"])
            p0 = _player(st0)
            hmax = _attr(p0, "max_health")
            h0 = _attr(p0, "health")
            if h0 is None or hmax is None:
                return "FAIL", "missing player health attributes", None
            # The attacker may already have landed a swing during the walk.
            deadline = time.monotonic() + DAMAGE_TIMEOUT_S
            cur_h = h0
            cur_dmg_pops = _damage_pops(p0)
            while time.monotonic() < deadline:
                if cur_h is not None and cur_h < hmax and len(cur_dmg_pops) >= 1:
                    return ("PASS",
                            f"health {h0} -> {cur_h}/{hmax}; damage_pops={len(cur_dmg_pops)} "
                            f"(last amount={cur_dmg_pops[-1].get('amount')})",
                            {"health": cur_h, "max_health": hmax, "damage_pops": cur_dmg_pops})
                time.sleep(POLL_S)
                p = _player(bridge.state(["player"]))
                cur_h = _attr(p, "health")
                cur_dmg_pops = _damage_pops(p)
            return ("FAIL",
                    f"health={cur_h}/{hmax}, damage_pops={len(cur_dmg_pops)} after "
                    f"{DAMAGE_TIMEOUT_S:g}s", None)

        hit_ok, _ = self.measure("attacker_damages_player", take_hit, needs=walked,
                                 needs_why="not run: walk_to_attacker failed")
        self.shot("damaged", needs=hit_ok, needs_why="not taken: player was never hit")

        safe_ok, _ = self.walk("step_back_safe", *SAFE_SPOT, tol=SPOT_TOL, needs=hit_ok,
                               needs_why="not run: player was never hit")

        def cast_restoration(bridge):
            st0 = bridge.state(["game", "player"])
            p0 = _player(st0)
            if p0 is None or p0.get("is_dead") is True:
                return "FAIL", "player dead or missing before casting Restoration", None
            h0 = _attr(p0, "health")
            hmax = _attr(p0, "max_health")
            cast_world_t = _num((st0.get("game") or {}).get("world_time_s"))
            prev_heal_times = [_num(e.get("spawn_world_time")) for e in _healing_pops(p0)]
            prev_max_heal_t = max((t for t in prev_heal_times if t is not None), default=-1.0)
            since_t = max((cast_world_t - 1e-6) if cast_world_t is not None else -1.0,
                          prev_max_heal_t)
            bridge.tap(RESTORATION_KEY, hold_s=TAP_S)
            seen_tag = False
            rose = False
            new_heal_pops = []
            cur_h = h0
            deadline = time.monotonic() + HEAL_POP_TIMEOUT_S
            while time.monotonic() < deadline:
                p = _player(bridge.state(["player"]))
                if p is None or p.get("is_dead") is True:
                    return "FAIL", "player died during Restoration observation", None
                cur_h = _attr(p, "health")
                if cur_h is not None and h0 is not None and cur_h > h0 + 1e-3:
                    rose = True
                if TAG_RESTORATION in _tags(p):
                    seen_tag = True
                new_heal_pops = [
                    e for e in _healing_pops(p)
                    if (_num(e.get("spawn_world_time")) or -1.0) > since_t + 1e-6
                ]
                if seen_tag and rose and new_heal_pops:
                    first = new_heal_pops[0]
                    amt = _num(first.get("amount"))
                    expected_max = min(EXPECTED_HEAL_PER_TICK,
                                       round((hmax or 100.0) - (h0 or 0.0)))
                    amt_ok = (amt is not None and amt > 0
                              and (amt == EXPECTED_HEAL_PER_TICK or amt == expected_max))
                    detail = (f"health {h0} -> {cur_h}/{hmax}; tag={seen_tag}; "
                              f"new_healing_pops={len(new_heal_pops)} since t={since_t:.3f}s "
                              f"(first={first})")
                    return ("PASS" if amt_ok else "FAIL"), detail, first
                time.sleep(POLL_S)
            return ("FAIL",
                    f"health {h0} -> {cur_h}/{hmax}; tag={seen_tag}; rose={rose}; "
                    f"new_healing_pops={len(new_heal_pops)} since t={since_t:.3f}s "
                    f"within {HEAL_POP_TIMEOUT_S:g}s",
                    None)

        heal_ok, _ = self.measure("restoration_healing_pop", cast_restoration, needs=safe_ok,
                                  needs_why="not run: step_back_safe failed")
        self.shot("restoration_tick", needs=heal_ok,
                  needs_why="not taken: restoration healing pop not observed")

        def wait_expiry(bridge):
            deadline = time.monotonic() + EXPIRE_TIMEOUT_S
            expired = False
            st_exp = None
            while time.monotonic() < deadline:
                st = bridge.state(["game", "player"])
                p = _player(st)
                if p is not None and TAG_RESTORATION not in _tags(p):
                    expired = True
                    st_exp = st
                    break
                time.sleep(POLL_S)
            if not expired or st_exp is None:
                return "FAIL", f"'{TAG_RESTORATION}' still active after {EXPIRE_TIMEOUT_S:g}s", None
            p_exp = _player(st_exp)
            expiry_world_t = _num((st_exp.get("game") or {}).get("world_time_s"))
            exp_heal_times = [_num(e.get("spawn_world_time")) for e in _healing_pops(p_exp)]
            max_heal_t_at_expiry = max((t for t in exp_heal_times if t is not None), default=-1.0)
            cutoff_t = max(expiry_world_t if expiry_world_t is not None else -1.0,
                           max_heal_t_at_expiry)
            h_at_expiry = _attr(p_exp, "health")
            time.sleep(POST_EXPIRY_HOLD_S)
            p_after = _player(bridge.state(["game", "player"]))
            late_heal_pops = [
                e for e in _healing_pops(p_after)
                if (_num(e.get("spawn_world_time")) or -1.0) > cutoff_t + 1e-6
            ]
            h_after = _attr(p_after, "health")
            ok = (len(late_heal_pops) == 0
                  and (h_after is None or h_at_expiry is None or abs(h_after - h_at_expiry) < 0.01))
            detail = (f"expired cleanly at t={cutoff_t:.3f}s; late_healing_pops={len(late_heal_pops)}"
                      + (f" ({[e.get('spawn_world_time') for e in late_heal_pops]})"
                         if late_heal_pops else "")
                      + f"; health {h_at_expiry} -> {h_after} over {POST_EXPIRY_HOLD_S:g}s post-expiry")
            return ("PASS" if ok else "FAIL"), detail, None

        exp_ok, _ = self.measure("restoration_stops_after_expiry", wait_expiry, needs=heal_ok,
                                 needs_why="not run: restoration_healing_pop failed")
        self.shot("after_expiry", needs=exp_ok,
                  needs_why="not taken: restoration expiry check failed")


Run = Issue206Run


def main(argv=None):
    capture_dpi.make_dpi_aware()
    args = kit.parse_args(Issue206Run, argv)
    if args.plan:
        try:
            sys.stdout.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
        print(kit.plan_table(Issue206Run), flush=True)
        return kit.EXIT_PASS
    return Issue206Run(args).execute()


if __name__ == "__main__":
    sys.exit(main())
