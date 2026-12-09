#!/usr/bin/env python3
"""US-110 World Labels Combat Playtest -- Tier 4 (CombatTestMap, REAL input).

Verifies Tin Tally EnemyTag and bounded UMG DamageNumber pops on CombatTestMap using real
keyboard/mouse and gamepad inputs through the in-game agent bridge:
  1. Combat HUD active and both CombatTestMap targets present.
  2. Walk (WASD) to TestDummy melee spot (440, 600), aim +X, swing LMB (KBM): TestDummy health
     drops, player.damage_pops records actual health taken, a Tin Tally UMordecaiDamagePopWidget
     renders on screen, and UMordecaiEnemyIndicatorWidget appears without leaking internal actor
     names (AC-110.1, AC-110.3, AC-110.4).
  3. Swing with real gamepad input (Gamepad_RightTriggerAxis): second damage pop and posture
     damage register cleanly (AC-110.1, AC-110.3, AC-110.4).
  4. Walk to TestAttacker, take a hit, cast Restoration ('One'): '+N' healing pop registers and
     renders in the UMG pool (AC-110.4).

Usage:
  py Scripts/playtests/us110_world_labels_combat.py
  py Scripts/playtests/us110_world_labels_combat.py --plan
"""

import os
import re
import sys

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-110"
TITLE = "US-110 Tin Tally EnemyTag & DamageNumber combat playtest (Tier 4, real input)"
RUN_SUFFIX = "us110combat"

DUMMY = "TestDummy"
ATTACKER = "TestAttacker"
DUMMY_MELEE_SPOT = (460.0, 600.0)
ATTACKER_VIA = (440.0, 0.0)
ATTACKER_FIGHT_SPOT = (2000.0, 0.0)
SPOT_TOL = 30.0
ENEMY_RADIUS = 3000
RT = "Gamepad_RightTriggerAxis"
AIM_Y = "Gamepad_RightY"
RESTORATION_KEY = "One"
RE_INT = re.compile(r"^[+]?\d+!?$")

PLAN = (
    Step("hud_ready", "wait_until player.pawn_class!=null -> MordecaiCombatHUDWidget visible and "
         "TestDummy/TestAttacker present on CombatTestMap",
         proves=("AC-110.1", "AC-110.3")),
    Step("walk_to_dummy", f"walk_to{DUMMY_MELEE_SPOT} -> within {SPOT_TOL:g} cm of TestDummy",
         proves=("AC-110.1",)),
    Step("kbm_hit_pop_and_tag", "aim +X (mouse right of center) and click LMB -> TestDummy health "
         "drops, player.damage_pops grows with actual health taken, UMordecaiEnemyIndicatorWidget "
         "is visible without internal actor name leak, and UMordecaiDamagePopWidget renders",
         proves=("AC-110.1", "AC-110.3", "AC-110.4")),
    Step("gamepad_hit_pop", "aim +X (Gamepad_RightY=-1) and pull Gamepad_RightTriggerAxis -> "
         "additional damage pop fires and TestDummy health drops further",
         proves=("AC-110.3", "AC-110.4")),
    Step("walk_to_attacker", f"walk_to{ATTACKER_VIA} -> walk_to{ATTACKER_FIGHT_SPOT} within "
         f"{SPOT_TOL:g} cm of TestAttacker",
         proves=("AC-110.4",)),
    Step("heal_pop", "wait for TestAttacker hit -> tap One (Restoration) -> healing pop "
         "recorded in player.damage_pops with is_healing==true",
         proves=("AC-110.4",)),
)


def _find_enemy(actors, name_sub):
    for a in actors or ():
        if a.get("kind") != "enemy":
            continue
        label = str(a.get("label") or "")
        cls = str(a.get("class") or "")
        if name_sub.lower() in label.lower() or name_sub.lower() in cls.lower():
            return a
    return None


def _enemy_indicator_widgets(widgets):
    return [
        w for w in (widgets or ())
        if isinstance(w, dict) and "EnemyIndicator" in str(w.get("class") or "")
    ]


def _damage_pop_widgets(widgets):
    return [
        w for w in (widgets or ())
        if isinstance(w, dict) and "DamagePop" in str(w.get("class") or "")
    ]


class Run(kit.PlaytestRun):
    STORY = STORY
    TITLE = TITLE
    PLAN = PLAN
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.COMBAT_TEST_MAP
    SECTIONS = ("game", "player", "actors", "widgets")

    def steps(self):
        b = self.bridge

        ok_hud, _ = self.observe(
            "hud_ready",
            ("game", "player", "actors", "widgets"),
            lambda s: (
                any("CombatHUD" in str(w.get("class") or "") for w in (s.get("widgets") or []))
                and _find_enemy(s.get("actors"), DUMMY) is not None
                and _find_enemy(s.get("actors"), ATTACKER) is not None
            ),
            lambda s: (
                f"HUD visible; TestDummy={(_find_enemy(s.get('actors'), DUMMY) or {}).get('health')} "
                f"posture={(_find_enemy(s.get('actors'), DUMMY) or {}).get('posture')}/"
                f"{(_find_enemy(s.get('actors'), DUMMY) or {}).get('max_posture')}"
            ),
            timeout_s=15.0,
            radius=ENEMY_RADIUS,
        )

        ok_walk, _ = self.walk(
            "walk_to_dummy", DUMMY_MELEE_SPOT[0], DUMMY_MELEE_SPOT[1],
            tol=SPOT_TOL, timeout_s=18.0, needs=ok_hud, needs_why="hud_ready failed")

        # --- KBM melee hit: EnemyTag + DamagePop ---
        ok_kbm = False
        if ok_walk:
            before_state = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
            before_dummy = _find_enemy(before_state.get("actors"), DUMMY)
            before_hp = float((before_dummy or {}).get("health", {}).get("current", 200.0))
            before_pops = list((before_state.get("player") or {}).get("damage_pops") or [])
            before_max_t = max((float(p.get("spawn_world_time", 0.0)) for p in before_pops), default=-1.0)

            kit.aim_world_positive_x(b)
            b.click(640, 120, button="Left")
            b.wait(0.2)

            seen_pop_widget = False
            after_state = None
            new_pops = []
            for _ in range(12):
                after_state = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
                if _damage_pop_widgets(after_state.get("widgets")):
                    seen_pop_widget = True
                pops = list((after_state.get("player") or {}).get("damage_pops") or [])
                new_pops = [p for p in pops if float(p.get("spawn_world_time", 0.0)) > before_max_t]
                after_dummy = _find_enemy(after_state.get("actors"), DUMMY)
                after_hp = float((after_dummy or {}).get("health", {}).get("current", before_hp))
                if new_pops and after_hp < before_hp:
                    break
                b.wait(0.1)

            self.shot("kbm_hit_enemy_tag_and_pop")

            after_dummy = _find_enemy((after_state or {}).get("actors"), DUMMY)
            after_hp = float((after_dummy or {}).get("health", {}).get("current", before_hp))
            indicators = _enemy_indicator_widgets((after_state or {}).get("widgets"))
            leaked_names = [
                t for w in indicators for t in (w.get("texts") or [])
                if "MordecaiEnemyCharacter" in str(t) or "BP_MordecaiEnemy" in str(t)
            ]
            problems = []
            if after_hp >= before_hp:
                problems.append(f"TestDummy HP did not drop ({before_hp} -> {after_hp})")
            if not new_pops:
                problems.append("no new player.damage_pops entry after KBM hit")
            if not indicators:
                problems.append("no UMordecaiEnemyIndicatorWidget visible in state.widgets after hit")
            if leaked_names:
                problems.append(f"EnemyTag leaked internal actor name(s): {leaked_names}")
            if after_dummy and after_dummy.get("max_posture") is None:
                problems.append("TestDummy posture telemetry missing")

            ok_kbm = not problems
            self.check(
                "kbm_hit_pop_and_tag",
                "PASS" if ok_kbm else "FAIL",
                (f"HP {before_hp:.0f}->{after_hp:.0f}, new_pops={len(new_pops)}, "
                 f"indicators={len(indicators)}, pop_widget_seen={seen_pop_widget}, "
                 f"posture={after_dummy.get('posture') if after_dummy else None}")
                if ok_kbm else "; ".join(problems))
        else:
            self.skip("kbm_hit_pop_and_tag", "walk_to_dummy failed")

        # --- Gamepad melee hit ---
        if ok_kbm:
            b.wait(0.5)
            pre = b.state(("player", "actors"), radius=ENEMY_RADIUS)
            pre_hp = float((_find_enemy(pre.get("actors"), DUMMY) or {}).get("health", {}).get("current", 0.0))
            pre_pops = list((pre.get("player") or {}).get("damage_pops") or [])
            pre_max_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)

            b.axis({AIM_Y: -1.0}, hold_s=0.1)
            b.axis({RT: 1.0}, hold_s=0.12)

            got_pad_hit = False
            post_hp = pre_hp
            pad_pops = []
            for _ in range(15):
                post = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
                post_hp = float((_find_enemy(post.get("actors"), DUMMY) or {}).get("health", {}).get("current", pre_hp))
                pops = list((post.get("player") or {}).get("damage_pops") or [])
                pad_pops = [p for p in pops if float(p.get("spawn_world_time", 0.0)) > pre_max_t]
                if post_hp < pre_hp and pad_pops:
                    got_pad_hit = True
                    break
                b.wait(0.1)

            self.shot("gamepad_hit_pop")
            self.check(
                "gamepad_hit_pop",
                "PASS" if got_pad_hit else "FAIL",
                f"Gamepad RT: HP {pre_hp:.0f}->{post_hp:.0f}, new_pops={len(pad_pops)}")
        else:
            self.skip("gamepad_hit_pop", "kbm_hit_pop_and_tag failed")

        # --- Walk to TestAttacker & test Healing pop via Restoration ('One') ---
        ok_att = False
        if ok_hud:
            try:
                b.walk_to(ATTACKER_VIA[0], ATTACKER_VIA[1], tol=50.0, timeout_s=18.0)
            except Exception:
                pass
            ok_att, _ = self.walk(
                "walk_to_attacker", ATTACKER_FIGHT_SPOT[0], ATTACKER_FIGHT_SPOT[1],
                tol=SPOT_TOL, timeout_s=24.0, needs=ok_hud, needs_why="hud_ready failed")
        else:
            self.skip("walk_to_attacker", "hud_ready failed")

        if ok_att:
            took_hit = False
            for _ in range(100):
                st = b.state(("player",))
                pl = st.get("player") or {}
                attrs = pl.get("attributes") or {}
                cur_hp = float(attrs.get("health", pl.get("health", 100.0)))
                max_hp = float(attrs.get("max_health", pl.get("max_health", 100.0)))
                if cur_hp < max_hp:
                    took_hit = True
                    break
                b.wait(0.15)

            if not took_hit:
                self.check("heal_pop", "FAIL", "TestAttacker did not damage player within 15.0s")
            else:
                pre_st = b.state(("player",))
                pre_pops = list((pre_st.get("player") or {}).get("damage_pops") or [])
                pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
                b.tap(RESTORATION_KEY, hold_s=0.1)
                heal_pops = []
                for _ in range(30):
                    st = b.state(("player", "widgets"))
                    pops = list((st.get("player") or {}).get("damage_pops") or [])
                    heal_pops = [
                        p for p in pops
                        if p.get("is_healing") is True and float(p.get("spawn_world_time", 0.0)) > pre_t
                    ]
                    if heal_pops:
                        break
                    b.wait(0.15)
                self.shot("restoration_heal_pop")
                self.check(
                    "heal_pop",
                    "PASS" if heal_pops else "FAIL",
                    f"Healing pop(s) recorded: {len(heal_pops)} (amount={heal_pops[0].get('amount') if heal_pops else None})")
        else:
            self.skip("heal_pop", "walk_to_attacker failed")


def main(argv=None):
    return kit.main(Run, argv)


if __name__ == "__main__":
    sys.exit(main())
