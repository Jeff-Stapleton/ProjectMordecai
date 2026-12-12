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
TAG_KNOCKED_DOWN = "Mordecai.State.KnockedDown"
TAG_PARRIED = "Mordecai.State.Parried"
CRITICAL_WINDOW_TAGS = (TAG_POSTURE_BROKEN, TAG_KNOCKED_DOWN, TAG_PARRIED)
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


def _pop_widget_snapshot(widgets):
    """Snapshot positive per-pop sequence_ids present on visible MordecaiDamagePopWidget entries."""
    seq_ids = set()
    for w in _damage_pop_widgets(widgets):
        seq = w.get("sequence_id")
        if isinstance(seq, (int, float)) and not isinstance(seq, bool) and int(seq) > 0:
            seq_ids.add(int(seq))
    return frozenset(seq_ids)


def _new_pop_widget_texts(widgets, before_seq_ids):
    """Return texts from MordecaiDamagePopWidget entries whose sequence_id was not in before_seq_ids."""
    seen_before = before_seq_ids or frozenset()
    out = []
    for w in _damage_pop_widgets(widgets):
        seq = w.get("sequence_id")
        if not (isinstance(seq, (int, float)) and not isinstance(seq, bool) and int(seq) > 0):
            continue
        if int(seq) in seen_before:
            continue
        for t in (w.get("texts") or ()):
            s = str(t or "").strip()
            if s:
                out.append(s)
    return out


def _indicator_actor_name(widget):
    return str((widget or {}).get("actor") or "")


def _indicator_matches_dummy(widget, dummy_name=None):
    actor = _indicator_actor_name(widget)
    if not actor:
        return False
    if ATTACKER.lower() in actor.lower():
        return False
    if dummy_name and actor == dummy_name:
        return True
    return DUMMY.lower() in actor.lower()


def _player_hp(st):
    attrs = ((st.get("player") or {}).get("attributes") or {})
    cur = attrs.get("health")
    mx = attrs.get("max_health")
    return (float(cur) if cur is not None else 100.0,
            float(mx) if mx is not None else 100.0)


def _poll_hit_with_pop(bridge, before_hp, before_max_t, target_fn, before_pop_snap=None,
                       expect_fn=None, timeout_s=2.0, poll_s=0.06):
    """Poll state until target HP drops, a matching new pop arrives, and a NEWLY appearing
    MordecaiDamagePopWidget (relative to before_pop_snap) renders the expected delta text."""
    deadline = time.monotonic() + timeout_s
    last_state = None
    new_pops = []
    seen_new_pop_texts = set()
    before_seq_ids = frozenset(before_pop_snap or ())
    after_hp = before_hp
    while time.monotonic() < deadline:
        st = bridge.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
        last_state = st
        for txt in _new_pop_widget_texts(st.get("widgets"), before_seq_ids):
            seen_new_pop_texts.add(txt)
        pops = list((st.get("player") or {}).get("damage_pops") or [])
        new_pops = [p for p in pops if float(p.get("spawn_world_time", 0.0)) > before_max_t]
        cur_hp = target_fn(st)
        if cur_hp is not None:
            after_hp = cur_hp
        hp_delta = int(round(before_hp - after_hp))
        if hp_delta > 0 and new_pops:
            want_txt = expect_fn(hp_delta, new_pops) if expect_fn else str(hp_delta)
            if want_txt and want_txt in seen_new_pop_texts:
                break
        bridge.wait(poll_s)
    return last_state, after_hp, new_pops, sorted(seen_new_pop_texts)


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

        # --- 1. KBM melee hit: EnemyTag + NEW visible DamagePopWidget gated on HP delta ---
        ok_kbm = False
        dummy_actor_name = None
        if ok_walk:
            before_state = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
            before_dummy = _find_enemy(before_state.get("actors"), DUMMY)
            dummy_actor_name = (before_dummy or {}).get("name")
            before_hp = dummy_hp_of(before_state) or 200.0
            before_pops = list((before_state.get("player") or {}).get("damage_pops") or [])
            before_max_t = max((float(p.get("spawn_world_time", 0.0)) for p in before_pops), default=-1.0)
            before_pop_snap = _pop_widget_snapshot(before_state.get("widgets"))

            kit.aim_world_positive_x(b)
            b.click(640, 120, button="Left")
            after_state, after_hp, new_pops, seen_texts = _poll_hit_with_pop(
                b, before_hp, before_max_t, dummy_hp_of,
                before_pop_snap=before_pop_snap, timeout_s=2.2)
            self.shot("kbm_hit_enemy_tag_and_pop")

            hp_delta = int(round(before_hp - after_hp))
            expected_txt = str(hp_delta)
            after_dummy = _find_enemy((after_state or {}).get("actors"), DUMMY)
            if not dummy_actor_name and after_dummy:
                dummy_actor_name = after_dummy.get("name")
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
                problems.append("no newly appearing MordecaiDamagePopWidget rendered after KBM hit")
            elif expected_txt not in seen_texts:
                problems.append(f"new MordecaiDamagePopWidget texts {seen_texts} missing HP delta {expected_txt!r}")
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
                f"HP {before_hp:.0f}->{after_hp:.0f} (delta={hp_delta}), new_pop_texts={seen_texts}, "
                f"indicators={len(indicators)}, posture={(after_dummy or {}).get('posture')}"
                if ok_kbm else "; ".join(problems))
        else:
            self.skip("kbm_hit_pop_and_tag", "walk_to_dummy failed")

        # --- 2. Gamepad RT melee hit ---
        ok_pad = False
        if ok_kbm:
            b.wait(0.75)
            pre = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
            pre_hp = dummy_hp_of(pre) or 200.0
            pre_pops = list((pre.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
            pre_pop_snap = _pop_widget_snapshot(pre.get("widgets"))

            b.axis({AIM_Y: -1.0}, hold_s=0.12)
            b.axis({RT: 1.0}, hold_s=0.15)
            _, post_hp, pad_pops, pad_texts = _poll_hit_with_pop(
                b, pre_hp, pre_t, dummy_hp_of,
                before_pop_snap=pre_pop_snap, timeout_s=2.2)
            hp_delta = int(round(pre_hp - post_hp))
            expected_txt = str(hp_delta)
            problems = []
            if hp_delta <= 0:
                problems.append(f"HP did not drop ({pre_hp:.0f}->{post_hp:.0f})")
            if not pad_pops:
                problems.append("no new damage_pops after Gamepad RT")
            if expected_txt not in pad_texts:
                problems.append(f"new pop texts {pad_texts} missing HP delta {expected_txt!r}")
            ok_pad = not problems
            self.check(
                "gamepad_hit_pop",
                "PASS" if ok_pad else "FAIL",
                f"Gamepad RT: HP {pre_hp:.0f}->{post_hp:.0f} (delta={hp_delta}), new_pop_texts={pad_texts}"
                if ok_pad else "; ".join(problems))
        else:
            self.skip("gamepad_hit_pop", "kbm_hit_pop_and_tag failed")

        # --- 3. Typed Fireball ('Q') hit ---
        ok_fire = False
        if ok_kbm:
            b.wait(0.6)
            pre = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
            pre_hp = dummy_hp_of(pre) or 200.0
            pre_pops = list((pre.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
            pre_pop_snap = _pop_widget_snapshot(pre.get("widgets"))

            kit.aim_world_positive_x(b)
            b.tap(FIREBALL_KEY, hold_s=0.1)
            _, post_hp, fire_pops, fire_texts = _poll_hit_with_pop(
                b, pre_hp, pre_t, dummy_hp_of,
                before_pop_snap=pre_pop_snap, timeout_s=3.0)
            self.shot("typed_fireball_pop")

            hp_delta = int(round(pre_hp - post_hp))
            fire_typed = [p for p in fire_pops if "fire" in str(p.get("damage_type") or "").lower()]
            fire_amt = int(round(float(fire_typed[0].get("amount", 0)))) if fire_typed else -1
            problems = []
            if hp_delta <= 0:
                problems.append(f"Fireball did not damage TestDummy ({pre_hp:.0f}->{post_hp:.0f})")
            if not fire_typed:
                problems.append(f"no Fire-typed pop in {fire_pops}")
            elif fire_amt != hp_delta:
                problems.append(f"Fire pop amount {fire_amt} != actual HP delta {hp_delta}")
            if str(hp_delta) not in fire_texts:
                problems.append(f"new pop texts {fire_texts} missing exact Fire HP delta {str(hp_delta)!r}")
            ok_fire = not problems
            self.check(
                "typed_fireball_pop",
                "PASS" if ok_fire else "FAIL",
                f"Fireball: HP {pre_hp:.0f}->{post_hp:.0f}, fire_pops={len(fire_typed)}, new_pop_texts={fire_texts}"
                if ok_fire else "; ".join(problems))
        else:
            self.skip("typed_fireball_pop", "kbm_hit_pop_and_tag failed")

        # --- 4. Kill TestDummy -> EnemyIndicator unregisters (attributed via actor field) ---
        ok_kill = False
        if ok_kbm:
            kit.aim_world_positive_x(b)
            deadline = time.monotonic() + 20.0
            dummy_dead = False
            while time.monotonic() < deadline:
                st = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
                d = _find_enemy(st.get("actors"), DUMMY)
                if d and d.get("name"):
                    dummy_actor_name = d.get("name")
                if d and d.get("is_dead") is True:
                    dummy_dead = True
                    break
                b.click(640, 120, button="Left")
                b.wait(0.45)

            b.wait(0.3)
            st_dead = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
            ind_after = _enemy_indicator_widgets(st_dead.get("widgets"))
            dummy_tags = [
                w for w in ind_after
                if _indicator_matches_dummy(w, dummy_actor_name)
            ]
            unattributed_tags = [
                w for w in ind_after
                if not _indicator_actor_name(w)
            ]
            self.shot("dummy_killed_tag_unregistered")
            problems = []
            if not dummy_dead:
                problems.append("TestDummy did not die within 20s")
            if dummy_tags:
                problems.append(f"TestDummy EnemyIndicator still visible after death (actor={dummy_actor_name}): {dummy_tags}")
            if unattributed_tags:
                problems.append(f"EnemyIndicator missing actor attribution field: {unattributed_tags}")
            ok_kill = not problems
            self.check(
                "kill_dummy_unregisters_tag",
                "PASS" if ok_kill else "FAIL",
                f"TestDummy ({dummy_actor_name}) dead=True, dummy_tags=0, remaining_indicators={len(ind_after)}"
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
            pre_pop_snap = _pop_widget_snapshot(pre.get("widgets"))

            b.axis({LT: 1.0})
            try:
                _, post_hp, blk_pops, blk_texts = _poll_hit_with_pop(
                    b, pre_hp, pre_t, lambda s: _player_hp(s)[0],
                    before_pop_snap=pre_pop_snap, timeout_s=10.0)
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
                problems.append(f"new pop texts {blk_texts} missing blocked HP delta {str(hp_delta)!r}")
            ok_block = not problems
            self.check(
                "blocked_hit_pop",
                "PASS" if ok_block else "FAIL",
                f"Blocked hit: player HP {pre_hp:.0f}->{post_hp:.0f} (delta={hp_delta}), new_pop_texts={blk_texts}"
                if ok_block else "; ".join(problems))
        else:
            self.skip("blocked_hit_pop", "walk_to_attacker failed")

        # --- 8. Retreat & Restoration ('One') healing pop (require actual HP gain == pop amount) ---
        if ok_att:
            try:
                b.walk_to(ATTACKER_SAFE_SPOT[0], ATTACKER_SAFE_SPOT[1], tol=45.0, timeout_s=12.0)
            except Exception:
                pass
            pre_st = b.state(("player", "widgets"))
            pre_hp, _ = _player_hp(pre_st)
            pre_pops = list((pre_st.get("player") or {}).get("damage_pops") or [])
            pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
            pre_pop_snap = _pop_widget_snapshot(pre_st.get("widgets"))
            b.tap(RESTORATION_KEY, hold_s=0.1)

            heal_pops = []
            heal_texts = set()
            before_heal_seq_ids = frozenset(pre_pop_snap or ())
            post_hp = pre_hp
            deadline = time.monotonic() + 6.0
            while time.monotonic() < deadline:
                st = b.state(("player", "widgets"))
                cur_hp, _ = _player_hp(st)
                post_hp = cur_hp
                for txt in _new_pop_widget_texts(st.get("widgets"), before_heal_seq_ids):
                    heal_texts.add(txt)
                pops = list((st.get("player") or {}).get("damage_pops") or [])
                heal_pops = [
                    p for p in pops
                    if p.get("is_healing") is True and float(p.get("spawn_world_time", 0.0)) > pre_t
                ]
                hp_gain = int(round(post_hp - pre_hp))
                if heal_pops and hp_gain > 0:
                    heal_amt = int(round(float(heal_pops[0].get("amount", 0))))
                    want = f"+{heal_amt}"
                    if hp_gain == heal_amt and want in heal_texts:
                        break
                b.wait(0.06)

            self.shot("restoration_heal_pop")
            sorted_heal_texts = sorted(heal_texts)
            hp_gain = int(round(post_hp - pre_hp))
            problems = []
            if not heal_pops:
                problems.append("no is_healing==true pop recorded after tapping One (Restoration)")
            else:
                heal_amt = int(round(float(heal_pops[0].get("amount", 0))))
                want = f"+{heal_amt}"
                if hp_gain <= 0:
                    problems.append(f"player HP did not increase after Restoration ({pre_hp:.0f}->{post_hp:.0f})")
                elif hp_gain != heal_amt:
                    problems.append(f"player HP gain {hp_gain} ({pre_hp:.0f}->{post_hp:.0f}) != heal pop amount {heal_amt}")
                if want not in heal_texts:
                    problems.append(f"new pop texts {sorted_heal_texts} missing heal {want!r}")
            self.check(
                "heal_pop",
                "PASS" if not problems else "FAIL",
                f"Restoration HP {pre_hp:.0f}->{post_hp:.0f} (+{hp_gain}), heal_pops={len(heal_pops)}, "
                f"new_pop_texts={sorted_heal_texts}"
                if not problems else "; ".join(problems))
        else:
            self.skip("heal_pop", "walk_to_attacker failed")

        # --- 9. Posture-break critical hit ('<delta>!') via real LT+RT parries on TestAttacker ---
        if ok_att and ok_kbm:
            try:
                b.walk_to(ATTACKER_FIGHT_SPOT[0], ATTACKER_FIGHT_SPOT[1], tol=SPOT_TOL, timeout_s=15.0)
                b.axis({AIM_Y: -1.0}, hold_s=0.1)

                def _attacker_of(state):
                    return _find_enemy(state.get("actors"), ATTACKER)

                def _attacker_hp_of(state):
                    a = _attacker_of(state)
                    return float((a.get("health") or {}).get("current", 0.0)) if a else 0.0

                st0 = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
                att0 = _attacker_of(st0)
                att_name = (att0 or {}).get("name") or ATTACKER

                def _valid_rect(r):
                    return (isinstance(r, list) and len(r) == 4
                            and all(isinstance(v, (int, float)) for v in r)
                            and r[2] > 0 and r[3] > 0)

                def _has_crit_tag(state):
                    a = _attacker_of(state)
                    tags = set((a or {}).get("tags") or ())
                    return any(t in tags for t in CRITICAL_WINDOW_TAGS)

                # Wait briefly so TestAttacker's EnemyTag is visible before parrying (avoid vacuous pass).
                pre_att_tags = []
                pre_end = time.monotonic() + 0.6
                while True:
                    pre_att_tags = [
                        w for w in _enemy_indicator_widgets(st0.get("widgets"))
                        if w.get("actor") == att_name
                    ]
                    if pre_att_tags or time.monotonic() >= pre_end:
                        break
                    b.wait(0.05)
                    st0 = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
                pre_att_tag_seen = bool(pre_att_tags)
                pre_brackets_hidden = (
                    pre_att_tag_seen
                    and all(not w.get("critical_brackets_visible") and not w.get("riposte_visible")
                            for w in pre_att_tags)
                )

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

                def _is_parried(state):
                    a = _attacker_of(state)
                    return TAG_PARRIED in ((a or {}).get("tags") or ())

                broken_state = None
                observed_post_input_transition = False
                for _attempt in range(5):
                    # An attacker that is ALREADY broken before LT+RT does not count; wait for recovery first.
                    st_pre = b.state(("player", "actors"), radius=ENEMY_RADIUS)
                    if _is_broken(st_pre):
                        rec_end = time.monotonic() + 3.0
                        while time.monotonic() < rec_end:
                            st_pre = b.state(("player", "actors"), radius=ENEMY_RADIUS)
                            if not _is_broken(st_pre):
                                break
                            b.wait(0.05)
                    if _is_broken(st_pre):
                        continue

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
                        st_before_rt = b.state(("player", "actors"), radius=ENEMY_RADIUS)
                        was_broken_before_rt = _is_broken(st_before_rt)
                        was_parried_before_rt = _is_parried(st_before_rt)
                        b.axis({RT: 1.0}, hold_s=0.1)
                        p_end = time.monotonic() + 1.2
                        while time.monotonic() < p_end:
                            st_p = b.state(("player", "actors", "widgets"), radius=ENEMY_RADIUS)
                            now_broken = _is_broken(st_p)
                            now_parried = _is_parried(st_p)
                            if (not was_broken_before_rt and now_broken):
                                observed_post_input_transition = True
                                broken_state = st_p
                                break
                            if (not was_parried_before_rt and now_parried):
                                observed_post_input_transition = True
                                if now_broken:
                                    broken_state = st_p
                                break
                            b.wait(0.03)
                    finally:
                        b.axis({LT: 0.0})
                    if broken_state is not None:
                        break

                crit_pop = None
                crit_texts = []
                crit_delta = 0
                window_brackets_visible = False
                window_riposte_visible = False
                window_riposte_text = False
                window_brackets_rect = None
                window_riposte_rect = None
                window_enemy_bounds = None
                post_window_ended = False
                post_att_tag_visible = False
                post_brackets_hidden = False
                if broken_state is not None and observed_post_input_transition:
                    # Poll briefly so the indicator widget ticks and paints inside the break window.
                    win_end = time.monotonic() + 0.60
                    win_state = broken_state
                    window_viewport_h = None
                    if not isinstance((win_state.get("game") or {}).get("viewport_size"), list):
                        win_state = b.state(("game", "player", "actors", "widgets"), radius=ENEMY_RADIUS)
                    while True:
                        vp = (win_state.get("game") or {}).get("viewport_size")
                        if isinstance(vp, list) and len(vp) == 2 and vp[1]:
                            window_viewport_h = float(vp[1])
                        att_tags = [
                            w for w in _enemy_indicator_widgets(win_state.get("widgets"))
                            if w.get("actor") == att_name
                        ]
                        window_brackets_visible = any(w.get("critical_brackets_visible") is True for w in att_tags)
                        window_riposte_visible = any(w.get("riposte_visible") is True for w in att_tags)
                        window_riposte_text = any(
                            any("riposte" in str(t).lower() for t in (w.get("texts") or ()))
                            for w in att_tags
                        )
                        for w in att_tags:
                            if _valid_rect(w.get("critical_brackets_rect")):
                                window_brackets_rect = w.get("critical_brackets_rect")
                            if _valid_rect(w.get("riposte_rect")):
                                window_riposte_rect = w.get("riposte_rect")
                            if _valid_rect(w.get("enemy_projected_bounds")):
                                window_enemy_bounds = w.get("enemy_projected_bounds")
                        if (window_brackets_visible and window_riposte_visible and window_riposte_text
                                and _valid_rect(window_brackets_rect) and _valid_rect(window_riposte_rect)
                                and _valid_rect(window_enemy_bounds)):
                            break
                        if time.monotonic() >= win_end:
                            break
                        b.wait(0.03)
                        win_state = b.state(("game", "player", "actors", "widgets"), radius=ENEMY_RADIUS)

                    before_hp = _attacker_hp_of(win_state)
                    pre_pops = list((win_state.get("player") or {}).get("damage_pops") or [])
                    pre_t = max((float(p.get("spawn_world_time", 0.0)) for p in pre_pops), default=-1.0)
                    pre_pop_snap = _pop_widget_snapshot(win_state.get("widgets"))
                    b.axis({RT: 1.0}, hold_s=0.1)
                    _, after_hp, new_pops, seen_texts = _poll_hit_with_pop(
                        b, before_hp, pre_t, _attacker_hp_of,
                        before_pop_snap=pre_pop_snap,
                        expect_fn=lambda dlt, ps: f"{dlt}!",
                        timeout_s=1.8)
                    crits = [p for p in new_pops if p.get("is_critical") is True]
                    if crits:
                        crit_pop = crits[0]
                    crit_delta = int(round(before_hp - after_hp))
                    crit_texts = seen_texts
                    self.shot("crit_pop_on_posture_break")

                    # Wait for the critical window (PostureBroken / KnockedDown / Parried) to end,
                    # then verify both brackets and Riposte HIDE while TestAttacker's EnemyTag stays visible.
                    end_wait = time.monotonic() + 4.5
                    st_after = None
                    while time.monotonic() < end_wait:
                        st_after = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)
                        if not _has_crit_tag(st_after):
                            post_window_ended = True
                            break
                        b.wait(0.05)
                    if post_window_ended:
                        hide_end = time.monotonic() + 0.50
                        while True:
                            post_tags = [
                                w for w in _enemy_indicator_widgets((st_after or {}).get("widgets"))
                                if w.get("actor") == att_name
                            ]
                            post_att_tag_visible = bool(post_tags)
                            post_brackets_hidden = (
                                post_att_tag_visible
                                and all(not w.get("critical_brackets_visible")
                                        and not w.get("riposte_visible")
                                        for w in post_tags)
                            )
                            if post_brackets_hidden or time.monotonic() >= hide_end:
                                break
                            b.wait(0.03)
                            st_after = b.state(("actors", "widgets"), radius=ENEMY_RADIUS)

                problems = []
                if not pre_att_tag_seen:
                    problems.append("TestAttacker EnemyTag was not visible before posture break (would make pre-check vacuous)")
                elif not pre_brackets_hidden:
                    problems.append("critical brackets or Riposte pill were visible before posture break")
                if broken_state is None or not observed_post_input_transition:
                    problems.append("no post-LT+RT Parried/PostureBroken transition observed on TestAttacker")
                else:
                    if not window_brackets_visible:
                        problems.append("EnemyTag critical_brackets_visible was not true during posture-break window")
                    if not window_riposte_visible:
                        problems.append("EnemyTag riposte_visible was not true during posture-break window")
                    if not window_riposte_text:
                        problems.append("EnemyTag texts missing 'Riposte' during posture-break window")
                    if not (_valid_rect(window_brackets_rect) and _valid_rect(window_enemy_bounds)):
                        problems.append(
                            f"missing critical geometry rects: brackets={window_brackets_rect}, "
                            f"enemy_bounds={window_enemy_bounds}"
                        )
                    else:
                        bx, by, bw, bh = window_brackets_rect
                        ex, ey, ew, eh = window_enemy_bounds
                        vh = window_viewport_h if (window_viewport_h and window_viewport_h > 0.0) else 720.0
                        expected_pad = 12.0 * (vh / 1080.0)
                        pad_tol = 2.0
                        pads = {
                            "left": ex - bx,
                            "top": ey - by,
                            "right": (bx + bw) - (ex + ew),
                            "bottom": (by + bh) - (ey + eh),
                        }
                        bad_sides = {
                            side: round(val, 2)
                            for side, val in pads.items()
                            if abs(val - expected_pad) > pad_tol
                        }
                        if bad_sides:
                            problems.append(
                                f"critical_brackets_rect {window_brackets_rect} padding around "
                                f"enemy_projected_bounds {window_enemy_bounds} does not match "
                                f"12*(vh/1080)={expected_pad:.2f}+/-{pad_tol:.1f} px (vh={vh:.0f}): "
                                f"bad_sides={bad_sides}"
                            )
                    if not (_valid_rect(window_brackets_rect) and _valid_rect(window_riposte_rect)):
                        problems.append(
                            f"missing riposte geometry rects: brackets={window_brackets_rect}, "
                            f"riposte={window_riposte_rect}"
                        )
                    else:
                        bx, by, bw, bh = window_brackets_rect
                        rx, ry, rw, rh = window_riposte_rect
                        b_right = bx + bw
                        b_cy = by + bh * 0.5
                        r_cy = ry + rh * 0.5
                        if rx < b_right - 4.0:
                            problems.append(
                                f"riposte_rect {window_riposte_rect} is not to the right of "
                                f"critical_brackets_rect {window_brackets_rect}"
                            )
                        if abs(r_cy - b_cy) > max(28.0, bh * 0.40):
                            problems.append(
                                f"riposte_rect {window_riposte_rect} is not vertically centred on "
                                f"critical_brackets_rect {window_brackets_rect}"
                            )
                    if crit_delta <= 0:
                        problems.append(f"crit hit did not reduce TestAttacker HP (delta={crit_delta})")
                    elif crit_pop is None:
                        problems.append(f"no is_critical==true pop observed on posture-broken TestAttacker (delta={crit_delta}, texts={crit_texts})")
                    else:
                        want_delta = f"{crit_delta}!"
                        if want_delta not in crit_texts:
                            problems.append(f"new pop texts {crit_texts} missing exact crit HP delta {want_delta!r}")
                    if not post_window_ended:
                        problems.append("critical window tags did not clear on TestAttacker after crit strike")
                    elif not post_att_tag_visible:
                        problems.append("TestAttacker EnemyTag was not visible after critical window ended")
                    elif not post_brackets_hidden:
                        problems.append("critical brackets or Riposte tag remained visible after critical window ended")
                ok_crit = not problems
                self.check(
                    "crit_pop_on_posture_break",
                    "PASS" if ok_crit else "FAIL",
                    f"Crit hit on posture-broken TestAttacker: delta={crit_delta}, brackets={window_brackets_visible}, "
                    f"riposte={window_riposte_visible}, brackets_rect={window_brackets_rect}, "
                    f"enemy_bounds={window_enemy_bounds}, riposte_rect={window_riposte_rect}, "
                    f"post_hidden={post_brackets_hidden}, pop={crit_pop}, new_pop_texts={crit_texts}"
                    if ok_crit else "; ".join(problems))
            except Exception as exc:
                self.check("crit_pop_on_posture_break", "FAIL", str(exc))
        else:
            self.skip("crit_pop_on_posture_break", "walk_to_attacker or kbm_hit_pop_and_tag failed")

        # --- 10. Death + Respawn revives TestDummy and restores its EnemyTag (attributed, excluding TestAttacker) ---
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
                    rev_dummy_name = (d_rev or {}).get("name") or dummy_actor_name
                    ind_rev = _enemy_indicator_widgets(st_rev.get("widgets"))
                    rev_dummy_tags = [
                        w for w in ind_rev
                        if _indicator_matches_dummy(w, rev_dummy_name)
                    ]
                    cur = (d_rev or {}).get("health", {}).get("current")
                    mx = (d_rev or {}).get("health", {}).get("max")
                    self.shot("dummy_revived_tag_restored")
                    problems = []
                    if not d_rev or d_rev.get("is_dead") is not False:
                        problems.append(f"TestDummy not alive after respawn ({d_rev})")
                    if cur is None or mx is None or float(cur) < float(mx) - 0.1:
                        problems.append(f"TestDummy HP not full after respawn ({cur}/{mx})")
                    if not rev_dummy_tags:
                        actors_seen = [_indicator_actor_name(w) for w in ind_rev]
                        problems.append(
                            f"no MordecaiEnemyIndicatorWidget attributed to revived TestDummy "
                            f"({rev_dummy_name}); visible indicator actors={actors_seen}"
                        )
                    revived_ok = not problems
                    revived_detail = (
                        f"Respawned: TestDummy ({rev_dummy_name}) HP={cur}/{mx}, "
                        f"dummy_tags={len(rev_dummy_tags)}/{len(ind_rev)}"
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
