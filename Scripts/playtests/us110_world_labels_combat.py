#!/usr/bin/env python3
"""US-110 World Labels Combat Playtest -- Tier 4 (CombatTestMap, REAL input).

Verifies Tin Tally EnemyTag and bounded UMG DamageNumber pops on CombatTestMap using real
keyboard/mouse and gamepad inputs through the in-game agent bridge:
  1. Combat HUD active and both CombatTestMap targets present.
  2. Walk (WASD) to TestDummy melee spot (460, 600), aim +X, swing LMB (KBM): TestDummy health
     drops, player.damage_pops records actual health taken, a visible UMordecaiDamagePopWidget
     renders the exact HP delta text, and UMordecaiEnemyIndicatorWidget appears without leaking
     internal actor names (AC-110.1, AC-110.3, AC-110.4).
  3. Swing with real gamepad input (Gamepad_RightTriggerAxis): second damage pop and visible
     UMordecaiDamagePopWidget with matching HP delta text (AC-110.3, AC-110.4).
  4. Cast Fireball ('Q'): typed Fire damage pop and visible UMordecaiDamagePopWidget with
     matching HP delta text (AC-110.4).
  5. Break TestDummy posture and land a critical hit while posture-broken: is_critical==true and
     visible UMordecaiDamagePopWidget rendering '<delta>!' (AC-110.1, AC-110.4).
  6. Kill TestDummy: EnemyTag unregisters on death (AC-110.1).
  7. Walk to TestAttacker (2000, 0) and hold Block (Gamepad_LeftTriggerAxis=1.0): mitigated
     blocked hit produces is_blocked==true pop and visible UMordecaiDamagePopWidget matching
     actual HP delta (AC-110.4).
  8. Retreat to safe spot (1650, 0) and cast Restoration ('One'): '+N' healing pop recorded and
     visible UMordecaiDamagePopWidget renders '+<amount>' (AC-110.4).
  9. Let TestAttacker kill the player, wait for respawn, and return to TestDummy: TestDummy
     revives at full health with its EnemyTag restored (AC-110.1).

Usage:
  py Scripts/playtests/us110_world_labels_combat.py
  py Scripts/playtests/us110_world_labels_combat.py --plan
"""

import os
import sys
import time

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
ATTACKER_SAFE_SPOT = (1650.0, 0.0)
ATTACKER_FIGHT_SPOT = (2000.0, 0.0)
SPOT_TOL = 35.0
ENEMY_RADIUS = 3000
LT = "Gamepad_LeftTriggerAxis"
RT = "Gamepad_RightTriggerAxis"
AIM_Y = "Gamepad_RightY"
FIREBALL_KEY = "Q"
RESTORATION_KEY = "One"
TAG_POSTURE_BROKEN = "Mordecai.State.PostureBroken"
TAG_PARRIED = "Mordecai.State.Parried"
TAG_PARRY_WHIFF = "Mordecai.State.ParryWhiff"
TAG_BLOCKING = "Mordecai.State.Blocking"
PARRY_DELAY_S = 0.35

PLAN = (
    Step("hud_ready", "wait_until player.pawn_class!=null -> MordecaiCombatHUDWidget visible and "
         "TestDummy/TestAttacker present on CombatTestMap",
         proves=("AC-110.1", "AC-110.3")),
    Step("walk_to_dummy", f"walk_to{DUMMY_MELEE_SPOT} -> within {SPOT_TOL:g} cm of TestDummy",
         proves=("AC-110.1",)),
    Step("kbm_hit_pop_and_tag", "aim +X and click LMB -> TestDummy HP drops, player.damage_pops "
         "records matching amount, visible MordecaiDamagePopWidget text equals HP delta, and "
         "MordecaiEnemyIndicatorWidget appears without internal actor name leak",
         proves=("AC-110.1", "AC-110.3", "AC-110.4")),
    Step("gamepad_hit_pop", "aim +X (Gamepad_RightY=-1) and pull Gamepad_RightTriggerAxis -> "
         "TestDummy HP drops further and visible MordecaiDamagePopWidget text equals HP delta",
         proves=("AC-110.3", "AC-110.4")),
    Step("typed_fireball_pop", f"aim +X and tap {FIREBALL_KEY} (Fireball) -> TestDummy HP drops, "
         "Fire damage_type pop recorded, and visible MordecaiDamagePopWidget text equals HP delta",
         proves=("AC-110.4",)),
    Step("kill_dummy_unregisters_tag", "continue LMB swings until TestDummy dies -> "
         "TestDummy.is_dead==true and EnemyIndicator unregisters",
         proves=("AC-110.1",)),
    Step("walk_to_attacker", f"walk_to{ATTACKER_VIA} -> walk_to{ATTACKER_FIGHT_SPOT} within "
         f"{SPOT_TOL:g} cm of TestAttacker",
         proves=("AC-110.1", "AC-110.4")),
    Step("blocked_hit_pop", "hold Gamepad_LeftTriggerAxis=1.0 facing TestAttacker -> mitigated "
         "blocked hit records is_blocked==true pop and visible MordecaiDamagePopWidget text "
         "equals actual player HP delta",
         proves=("AC-110.4",)),
    Step("heal_pop", f"retreat to {ATTACKER_SAFE_SPOT} and tap {RESTORATION_KEY} (Restoration) -> "
         "is_healing==true pop recorded and visible MordecaiDamagePopWidget renders '+<amount>'",
         proves=("AC-110.4",)),
    Step("crit_pop_on_posture_break", "walk to TestAttacker, break its posture with two real "
         "LT+RT parries, then tap RT while posture-broken -> is_critical==true pop recorded and "
         "visible MordecaiDamagePopWidget renders '<delta>!'",
         proves=("AC-110.1", "AC-110.4")),
    Step("death_respawn_revives_enemy_tag", "stand beside TestAttacker until player dies and "
         "respawns -> return to TestDummy -> TestDummy alive at full health with EnemyIndicator "
         "restored",
         proves=("AC-110.1",)),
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


def _pop_widget_texts(widgets):
    out = []
    for w in _damage_pop_widgets(widgets):
        for t in (w.get("texts") or ()):
            s = str(t or "").strip()
            if s:
                out.append(s)
    return out


def _player_hp(st):
    attrs = ((st.get("player") or {}).get("attributes") or {})
    cur = attrs.get("health")
    mx = attrs.get("max_health")
    return (float(cur) if cur is not None else 100.0,
            float(mx) if mx is not None else 100.0)


def _poll_hit_with_pop(bridge, before_hp, before_max_t, target_fn, expect_fn=None,
                       timeout_s=2.0, poll_s=0.06):
    """Poll state until target HP drops, a matching new pop arrives, and a visible
    MordecaiDamagePopWidget renders the expected delta text (or timeout)."""
    deadline = time.monotonic() + timeout_s
    last_state = None
    new_pops = []
    seen_pop_texts = set()
    after_hp = before_hp
    while time.monotonic() < deadline:
        st = bridge.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
        last_state = st
        for txt in _pop_widget_texts(st.get("widgets")):
            seen_pop_texts.add(txt)
        pops = list((st.get("player") or {}).get("damage_pops") or [])
        new_pops = [p for p in pops if float(p.get("spawn_world_time", 0.0)) > before_max_t]
        cur_hp = target_fn(st)
        if cur_hp is not None:
            after_hp = cur_hp
        hp_delta = int(round(before_hp - after_hp))
        if hp_delta > 0 and new_pops:
            want_txt = expect_fn(hp_delta, new_pops) if expect_fn else str(hp_delta)
            if want_txt and want_txt in seen_pop_texts:
                break
        bridge.wait(poll_s)
    return last_state, after_hp, new_pops, sorted(seen_pop_texts)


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

        def dummy_hp_of(st):
            d = _find_enemy((st or {}).get("actors"), DUMMY)
            cur = (d or {}).get("health", {}).get("current")
            return float(cur) if cur is not None else None

        # --- 1. KBM melee hit: EnemyTag + visible DamagePopWidget gated on HP delta ---
        ok_kbm = False
        if ok_walk:
            before_state = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
            before_hp = dummy_hp_of(before_state) or 200.0
            before_pops = list((before_state.get("player") or {}).get("damage_pops") or [])
            before_max_t = max((float(p.get("spawn_world_time", 0.0)) for p in before_pops), default=-1.0)

            kit.aim_world_positive_x(b)
            b.click(640, 120, button="Left")
            after_state, after_hp, new_pops, seen_texts = _poll_hit_with_pop(
                b, before_hp, before_max_t, dummy_hp_of, timeout_s=2.2)
            self.shot("kbm_hit_enemy_tag_and_pop")

            hp_delta = int(round(before_hp - after_hp))
            expected_txt = str(hp_delta)
            after_dummy = _find_enemy((after_state or {}).get("actors"), DUMMY)
            indicators = _enemy_indicator_widgets((after_state or {}).get("widgets"))
            leaked_names = [
                t for w in indicators for t in (w.get("texts") or [])
                if "MordecaiEnemyCharacter" in str(t) or "BP_MordecaiEnemy" in str(t)
            ]
            problems = []
            if hp_delta <= 0:
                problems.append(f"TestDummy HP did not drop ({before_hp:.0f} -> {after_hp:.0f})")
            if not new_pops:
                problems.append("no new player.damage_pops entry after KBM hit")
            elif not any(int(round(float(p.get("amount", 0)))) == hp_delta for p in new_pops):
                problems.append(f"damage_pops amounts {[p.get('amount') for p in new_pops]} != HP delta {hp_delta}")
            if not seen_texts:
                problems.append("no visible MordecaiDamagePopWidget rendered after KBM hit")
            elif expected_txt not in seen_texts:
                problems.append(f"visible MordecaiDamagePopWidget texts {seen_texts} missing HP delta {expected_txt!r}")
            if not indicators:
                problems.append("no MordecaiEnemyIndicatorWidget visible in state.widgets after hit")
            if leaked_names:
                problems.append(f"EnemyTag leaked internal actor name(s): {leaked_names}")
            if after_dummy and after_dummy.get("max_posture") is None:
                problems.append("TestDummy posture telemetry missing")

            ok_kbm = not problems
            self.check(
                "kbm_hit_pop_and_tag",
                "PASS" if ok_kbm else "FAIL",
                f"HP {before_hp:.0f}->{after_hp:.0f} (delta={hp_delta}), pop_texts={seen_texts}, "
                f"indicators={len(indicators)}, posture={(after_dummy or {}).get('posture')}"
                if ok_kbm else "; ".join(problems))
        else:
            self.skip("kbm_hit_pop_and_tag", "walk_to_dummy failed")

        # --- 2. Gamepad RT melee hit ---
        ok_pad = False
        if ok_kbm:
            b.wait(0.75)
            pre = b.state(("player", "actors"), radius=ENEMY_RADIUS)
            pre_hp = dummy_hp_of(pre) or 200.0
            pre_pops = list((pre.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)

            b.axis({AIM_Y: -1.0}, hold_s=0.12)
            b.axis({RT: 1.0}, hold_s=0.15)
            _, post_hp, pad_pops, pad_texts = _poll_hit_with_pop(
                b, pre_hp, pre_t, dummy_hp_of, timeout_s=2.2)
            hp_delta = int(round(pre_hp - post_hp))
            expected_txt = str(hp_delta)
            problems = []
            if hp_delta <= 0:
                problems.append(f"HP did not drop ({pre_hp:.0f}->{post_hp:.0f})")
            if not pad_pops:
                problems.append("no new damage_pops after Gamepad RT")
            if expected_txt not in pad_texts:
                problems.append(f"visible pop texts {pad_texts} missing HP delta {expected_txt!r}")
            ok_pad = not problems
            self.check(
                "gamepad_hit_pop",
                "PASS" if ok_pad else "FAIL",
                f"Gamepad RT: HP {pre_hp:.0f}->{post_hp:.0f} (delta={hp_delta}), pop_texts={pad_texts}"
                if ok_pad else "; ".join(problems))
        else:
            self.skip("gamepad_hit_pop", "kbm_hit_pop_and_tag failed")

        # --- 3. Typed Fireball ('Q') hit ---
        ok_fire = False
        if ok_kbm:
            b.wait(0.6)
            pre = b.state(("player", "actors"), radius=ENEMY_RADIUS)
            pre_hp = dummy_hp_of(pre) or 200.0
            pre_pops = list((pre.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)

            kit.aim_world_positive_x(b)
            b.tap(FIREBALL_KEY, hold_s=0.1)
            _, post_hp, fire_pops, fire_texts = _poll_hit_with_pop(
                b, pre_hp, pre_t, dummy_hp_of, timeout_s=3.0)
            self.shot("typed_fireball_pop")

            hp_delta = int(round(pre_hp - post_hp))
            fire_typed = [p for p in fire_pops if "fire" in str(p.get("damage_type") or "").lower()]
            fire_amt = int(round(float(fire_typed[0].get("amount", 0)))) if fire_typed else hp_delta
            problems = []
            if hp_delta <= 0:
                problems.append(f"Fireball did not damage TestDummy ({pre_hp:.0f}->{post_hp:.0f})")
            if not fire_typed:
                problems.append(f"no Fire-typed pop in {fire_pops}")
            if str(fire_amt) not in fire_texts and str(hp_delta) not in fire_texts:
                problems.append(f"visible pop texts {fire_texts} missing Fire delta {fire_amt!r}/{hp_delta!r}")
            ok_fire = not problems
            self.check(
                "typed_fireball_pop",
                "PASS" if ok_fire else "FAIL",
                f"Fireball: HP {pre_hp:.0f}->{post_hp:.0f}, fire_pops={len(fire_typed)}, pop_texts={fire_texts}"
                if ok_fire else "; ".join(problems))
        else:
            self.skip("typed_fireball_pop", "kbm_hit_pop_and_tag failed")

        # --- 4. Kill TestDummy -> EnemyIndicator unregisters ---
        ok_kill = False
        if ok_kbm:
            kit.aim_world_positive_x(b)
            deadline = time.monotonic() + 20.0
            dummy_dead = False
            while time.monotonic() < deadline:
                st = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
                d = _find_enemy(st.get("actors"), DUMMY)
                if d and d.get("is_dead") is True:
                    dummy_dead = True
                    break
                b.click(640, 120, button="Left")
                b.wait(0.45)

            b.wait(0.3)
            st_dead = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
            ind_after = _enemy_indicator_widgets(st_dead.get("widgets"))
            # Only TestDummy is within 1400 cm / in view; verify no TestDummy tag remains
            dummy_tags = [
                w for w in ind_after
                if any("dummy" in str(t).lower() for t in (w.get("texts") or ()))
            ]
            self.shot("dummy_killed_tag_unregistered")
            problems = []
            if not dummy_dead:
                problems.append("TestDummy did not die within 20s")
            if dummy_tags:
                problems.append(f"TestDummy EnemyIndicator still visible after death: {dummy_tags}")
            ok_kill = not problems
            self.check(
                "kill_dummy_unregisters_tag",
                "PASS" if ok_kill else "FAIL",
                f"TestDummy dead=True, remaining_indicators={len(ind_after)}"
                if ok_kill else "; ".join(problems))
        else:
            self.skip("kill_dummy_unregisters_tag", "kbm_hit_pop_and_tag failed")

        # --- 6. Walk to TestAttacker ---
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

        # --- 7. Blocked hit pop against TestAttacker ---
        ok_block = False
        if ok_att:
            b.axis({AIM_Y: -1.0}, hold_s=0.1)
            pre = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
            pre_hp, _ = _player_hp(pre)
            pre_pops = list((pre.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)

            b.axis({LT: 1.0})
            try:
                _, post_hp, blk_pops, blk_texts = _poll_hit_with_pop(
                    b, pre_hp, pre_t, lambda s: _player_hp(s)[0], timeout_s=10.0)
                self.shot("blocked_hit_pop")
            finally:
                b.axis({LT: 0.0})

            hp_delta = int(round(pre_hp - post_hp))
            blocked_entries = [p for p in blk_pops if p.get("is_blocked") is True]
            problems = []
            if hp_delta <= 0:
                problems.append(f"player HP did not drop while blocking ({pre_hp:.0f}->{post_hp:.0f})")
            if not blocked_entries:
                problems.append(f"no is_blocked==true pop in {blk_pops}")
            if str(hp_delta) not in blk_texts:
                problems.append(f"visible pop texts {blk_texts} missing blocked HP delta {str(hp_delta)!r}")
            ok_block = not problems
            self.check(
                "blocked_hit_pop",
                "PASS" if ok_block else "FAIL",
                f"Blocked hit: player HP {pre_hp:.0f}->{post_hp:.0f} (delta={hp_delta}), pop_texts={blk_texts}"
                if ok_block else "; ".join(problems))
        else:
            self.skip("blocked_hit_pop", "walk_to_attacker failed")

        # --- 8. Retreat & Restoration ('One') healing pop ---
        if ok_att:
            try:
                b.walk_to(ATTACKER_SAFE_SPOT[0], ATTACKER_SAFE_SPOT[1], tol=45.0, timeout_s=12.0)
            except Exception:
                pass
            pre_st = b.state(("player", "widgets"))
            pre_pops = list((pre_st.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
            b.tap(RESTORATION_KEY, hold_s=0.1)

            heal_pops = []
            heal_texts = set()
            deadline = time.monotonic() + 6.0
            while time.monotonic() < deadline:
                st = b.state(("player", "widgets"))
                for txt in _pop_widget_texts(st.get("widgets")):
                    heal_texts.add(txt)
                pops = list((st.get("player") or {}).get("damage_pops") or [])
                heal_pops = [
                    p for p in pops
                    if p.get("is_healing") is True and float(p.get("spawn_world_time", 0.0)) > pre_t
                ]
                if heal_pops:
                    want = f"+{int(round(float(heal_pops[0].get('amount', 0))))}"
                    if want in heal_texts:
                        break
                b.wait(0.08)

            self.shot("restoration_heal_pop")
            sorted_heal_texts = sorted(heal_texts)
            problems = []
            if not heal_pops:
                problems.append("no is_healing==true pop recorded after tapping One (Restoration)")
            else:
                want = f"+{int(round(float(heal_pops[0].get('amount', 0))))}"
                if want not in heal_texts:
                    problems.append(f"visible pop texts {sorted_heal_texts} missing heal {want!r}")
            self.check(
                "heal_pop",
                "PASS" if not problems else "FAIL",
                f"Restoration heal_pops={len(heal_pops)} (amount={heal_pops[0].get('amount')}), "
                f"pop_texts={sorted_heal_texts}"
                if not problems else "; ".join(problems))
        else:
            self.skip("heal_pop", "walk_to_attacker failed")

        # --- 8. Posture-break critical hit ('<delta>!') via two real LT+RT parries on TestAttacker ---
        if ok_att and ok_kbm:
            try:
                b.walk_to(ATTACKER_FIGHT_SPOT[0], ATTACKER_FIGHT_SPOT[1], tol=SPOT_TOL, timeout_s=15.0)
                b.axis({AIM_Y: -1.0}, hold_s=0.1)

                def _attacker_of(state):
                    return _find_enemy(state.get("actors"), ATTACKER)

                def _attacker_hp_of(state):
                    a = _attacker_of(state)
                    return float((a.get("health") or {}).get("current", 0.0)) if a else 0.0

                st0 = b.state(("actors",), radius=ENEMY_RADIUS)
                att0 = _attacker_of(st0)
                att_name = (att0 or {}).get("name") or ATTACKER

                def _wait_att_ai(attacking, timeout_s):
                    op = "==" if attacking else "!="
                    expr = " || ".join(
                        f"(actors[{i}].name=={kit.lit(att_name)} && actors[{i}].ai_state{op}\"Attack\" "
                        f"&& actors[{i}].ai_state!=null)"
                        for i in range(12)
                    )
                    return b.wait_until(expr, timeout_s=timeout_s, poll_s=0.0)

                def _is_broken(state):
                    a = _attacker_of(state)
                    return TAG_POSTURE_BROKEN in ((a or {}).get("tags") or ())

                broken_state = None
                for _attempt in range(5):
                    st_cur = b.state(("player", "actors"), radius=ENEMY_RADIUS)
                    if _is_broken(st_cur):
                        broken_state = st_cur
                        break
                    # Wait for any parry whiff to clear
                    w_end = time.monotonic() + 2.0
                    while time.monotonic() < w_end:
                        if TAG_PARRY_WHIFF not in ((b.state(("player",)).get("player") or {}).get("tags") or ()):
                            break
                        b.wait(0.05)
                    _wait_att_ai(False, 4.0)
                    b.axis({LT: 1.0})
                    try:
                        blk_end = time.monotonic() + 1.2
                        while time.monotonic() < blk_end:
                            if TAG_BLOCKING in ((b.state(("player",)).get("player") or {}).get("tags") or ()):
                                break
                            b.wait(0.03)
                        _wait_att_ai(True, 6.0)
                        b.wait(PARRY_DELAY_S)
                        b.axis({RT: 1.0}, hold_s=0.1)
                        p_end = time.monotonic() + 1.2
                        while time.monotonic() < p_end:
                            st_p = b.state(("player", "actors"), radius=ENEMY_RADIUS)
                            a_p = _attacker_of(st_p)
                            tags_p = (a_p or {}).get("tags") or ()
                            if TAG_POSTURE_BROKEN in tags_p:
                                broken_state = st_p
                                break
                            if TAG_PARRIED in tags_p:
                                break
                            b.wait(0.03)
                    finally:
                        b.axis({LT: 0.0})
                    if broken_state is not None:
                        break

                crit_pop = None
                crit_texts = []
                crit_delta = 0
                if broken_state is not None:
                    before_hp = _attacker_hp_of(broken_state)
                    pre_pops = list((broken_state.get("player") or {}).get("damage_pops") or [])
                    pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
                    b.axis({RT: 1.0}, hold_s=0.1)
                    _, after_hp, new_pops, seen_texts = _poll_hit_with_pop(
                        b, before_hp, pre_t, _attacker_hp_of,
                        expect_fn=lambda dlt, ps: (f"{dlt}!" if any(p.get("is_critical") for p in ps) else str(dlt)),
                        timeout_s=1.8)
                    crits = [p for p in new_pops if p.get("is_critical") is True]
                    if crits:
                        crit_pop = crits[0]
                    crit_delta = int(round(before_hp - after_hp))
                    crit_texts = seen_texts
                    self.shot("crit_pop_on_posture_break")

                problems = []
                if broken_state is None:
                    problems.append("TestAttacker did not enter PostureBroken after real LT+RT parries")
                elif crit_pop is None:
                    problems.append(f"no is_critical==true pop observed on posture-broken TestAttacker (delta={crit_delta}, texts={crit_texts})")
                else:
                    want_crit = f"{int(round(float(crit_pop.get('amount', crit_delta))))}!"
                    want_delta = f"{crit_delta}!"
                    if want_crit not in crit_texts and want_delta not in crit_texts:
                        problems.append(f"visible pop texts {crit_texts} missing crit {want_crit!r}")
                ok_crit = not problems
                self.check(
                    "crit_pop_on_posture_break",
                    "PASS" if ok_crit else "FAIL",
                    f"Crit hit on posture-broken TestAttacker: delta={crit_delta}, pop={crit_pop}, pop_texts={crit_texts}"
                    if ok_crit else "; ".join(problems))
            except Exception as exc:
                self.check("crit_pop_on_posture_break", "FAIL", str(exc))
        else:
            self.skip("crit_pop_on_posture_break", "walk_to_attacker or kbm_hit_pop_and_tag failed")

        # --- 9. Death + Respawn revives TestDummy and restores its EnemyTag ---
        if ok_att and ok_kill:
            try:
                b.walk_to(ATTACKER_FIGHT_SPOT[0], ATTACKER_FIGHT_SPOT[1], tol=SPOT_TOL, timeout_s=15.0)
                died = False
                deadline = time.monotonic() + 45.0
                while time.monotonic() < deadline:
                    st = b.state(("player",))
                    if (st.get("player") or {}).get("is_dead") is True:
                        died = True
                        break
                    b.wait(0.25)

                respawned = False
                if died:
                    r_deadline = time.monotonic() + 10.0
                    while time.monotonic() < r_deadline:
                        st = b.state(("player",))
                        p = st.get("player") or {}
                        cur, mx = _player_hp(st)
                        if p.get("is_dead") is False and cur >= mx - 0.1:
                            respawned = True
                            break
                        b.wait(0.2)

                revived_ok = False
                revived_detail = ""
                if respawned:
                    b.walk_to(DUMMY_MELEE_SPOT[0], DUMMY_MELEE_SPOT[1], tol=60.0, timeout_s=18.0)
                    b.wait(0.5)
                    st_rev = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
                    d_rev = _find_enemy(st_rev.get("actors"), DUMMY)
                    ind_rev = _enemy_indicator_widgets(st_rev.get("widgets"))
                    cur = (d_rev or {}).get("health", {}).get("current")
                    mx = (d_rev or {}).get("health", {}).get("max")
                    self.shot("dummy_revived_tag_restored")
                    problems = []
                    if not d_rev or d_rev.get("is_dead") is not False:
                        problems.append(f"TestDummy not alive after respawn ({d_rev})")
                    if cur is None or mx is None or float(cur) < float(mx) - 0.1:
                        problems.append(f"TestDummy HP not full after respawn ({cur}/{mx})")
                    if not ind_rev:
                        problems.append("no MordecaiEnemyIndicatorWidget visible for revived TestDummy")
                    revived_ok = not problems
                    revived_detail = (
                        f"Respawned: TestDummy HP={cur}/{mx}, indicators={len(ind_rev)}"
                        if revived_ok else "; ".join(problems)
                    )
                else:
                    revived_detail = f"died={died}, respawned={respawned}"

                self.check(
                    "death_respawn_revives_enemy_tag",
                    "PASS" if revived_ok else "FAIL",
                    revived_detail)
            except Exception as exc:
                self.check("death_respawn_revives_enemy_tag", "FAIL", str(exc))
        else:
            self.skip("death_respawn_revives_enemy_tag",
                      "walk_to_attacker or kill_dummy_unregisters_tag failed")


def main(argv=None):
    return kit.main(Run, argv)


if __name__ == "__main__":
    sys.exit(main())
