"""Offline unit tests for US-110 Tier 4 playtest scripts (no game/editor launched)."""

import json
import os
import sys
import tempfile
import unittest

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
PLAYTESTS_DIR = os.path.join(SCRIPTS_DIR, "playtests")
for p in (SCRIPTS_DIR, PLAYTESTS_DIR, TESTS_DIR):
    if p not in sys.path:
        sys.path.insert(0, p)

import fake_bridge  # noqa: E402
import us110_world_labels_combat as us110_combat  # noqa: E402
import us110_world_labels_pickups as us110_pickups  # noqa: E402


class TestUs110Playtests(unittest.TestCase):
    def test_pickups_script_passes_on_fake_bridge(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            run_dir = os.path.join(tmp, "run")
            world = fake_bridge.FakeWorld(obstacles=fake_bridge.DEVTESTMAP_OBSTACLES)
            world.device_switching = True
            server = fake_bridge.FakeBridgeServer(
                world, token="us110-test-token", shot_dir=tmp).start()
            try:
                code = us110_pickups.main([
                    "--attach-port", str(server.port),
                    "--token", "us110-test-token",
                    "--run-dir", run_dir,
                ])
                with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
                    rep = json.load(f)
                self.assertEqual(code, 0, rep.get("checks"))
            finally:
                server.stop()

    def test_pickups_script_fails_when_nametag_absent(self):
        class MissingTagWorld(fake_bridge.FakeWorld):
            def _actors(self, radius, include_all):
                actors = super()._actors(radius, include_all)
                for a in actors:
                    if a.get("kind") == "pickup":
                        a["text_labels"] = []
                return actors

        class EmptyTagTextWorld(fake_bridge.FakeWorld):
            """Models NameTag component present/visible but NameText blank (missing widget text)."""
            def _actors(self, radius, include_all):
                actors = super()._actors(radius, include_all)
                for a in actors:
                    if a.get("kind") == "pickup" and a.get("label") == "TestPickup_HealthPotion":
                        for tl in (a.get("text_labels") or ()):
                            tl["text"] = ""
                return actors

        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            run_dir = os.path.join(tmp, "run_missing")
            world = MissingTagWorld(obstacles=fake_bridge.DEVTESTMAP_OBSTACLES)
            world.device_switching = True
            server = fake_bridge.FakeBridgeServer(
                world, token="us110-missing-tag", shot_dir=tmp).start()
            try:
                code = us110_pickups.main([
                    "--attach-port", str(server.port),
                    "--token", "us110-missing-tag",
                    "--run-dir", run_dir,
                ])
                with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
                    rep = json.load(f)
                self.assertEqual(code, 1, rep.get("checks"))
                by_name = {c["name"]: c for c in rep.get("checks") or []}
                self.assertEqual(by_name["pickup_nametags"]["status"], "FAIL")
            finally:
                server.stop()

            run_dir_empty = os.path.join(tmp, "run_empty")
            world_empty = EmptyTagTextWorld(obstacles=fake_bridge.DEVTESTMAP_OBSTACLES)
            world_empty.device_switching = True
            server_empty = fake_bridge.FakeBridgeServer(
                world_empty, token="us110-empty-tag", shot_dir=tmp).start()
            try:
                code_empty = us110_pickups.main([
                    "--attach-port", str(server_empty.port),
                    "--token", "us110-empty-tag",
                    "--run-dir", run_dir_empty,
                ])
                with open(os.path.join(run_dir_empty, "report.json"), encoding="utf-8") as f:
                    rep_empty = json.load(f)
                self.assertEqual(code_empty, 1, rep_empty.get("checks"))
                by_name_empty = {c["name"]: c for c in rep_empty.get("checks") or []}
                self.assertEqual(
                    by_name_empty["pickup_nametags"]["status"], "FAIL",
                    by_name_empty.get("pickup_nametags"))
                self.assertEqual(
                    by_name_empty["focus_health_potion"]["status"], "FAIL",
                    by_name_empty.get("focus_health_potion"))
            finally:
                server_empty.stop()

    def _make_combat_world(self, **overrides):
        class CombatFakeWorld(fake_bridge.FakeWorld):
            def __init__(self, cfg):
                super().__init__(
                    map="/MordecaiCore/Game/Maps/CombatTestMap",
                    arena_walls=False,
                    enemies=[
                        {"name": "BP_MordecaiEnemy_TestDummy_C_0",
                         "label": "BP_MordecaiEnemy_TestDummy_C_0",
                         "class": "BP_MordecaiEnemy_TestDummy_C",
                         "location": [600.0, 600.0, 92.0],
                         "health": 200.0, "max_health": 200.0,
                         "posture": 100.0, "max_posture": 100.0,
                         "ai_state": "Idle", "tags": []},
                        {"name": "BP_MordecaiEnemy_TestAttacker_C_0",
                         "label": "BP_MordecaiEnemy_TestAttacker_C_0",
                         "class": "BP_MordecaiEnemy_TestAttacker_C",
                         "location": [2100.0, 0.0, 92.0],
                         "health": 200.0, "max_health": 200.0,
                         "posture": 100.0, "max_posture": 100.0,
                         "ai_state": "Idle",
                         "tags": list(cfg.get("attacker_init_tags", []))},
                    ],
                )
                self.cfg = cfg
                self.damage_pops = []
                self.pop_widgets = []
                self.tick_t = 1.0
                self.hit_seq = 0
                self.player_hp = 100.0
                self.player_max_hp = 100.0
                self.player_dead = False
                self.player_tags = []
                self.block_hit_done = False
                self.parry_count = 0
                self.crit_hit_done = False
                self.death_polls = 0
                self.respawn_polls = 0
                self.dummy_tag_visible = False
                self.attacker_tag_visible = True
                self.attacker_attack_toggle = 0

            def _add_pop_widget(self, text, seq_id=None):
                self.hit_seq += 1
                seq = self.hit_seq if seq_id is None else int(seq_id)
                slot_idx = len(self.pop_widgets)
                self.pop_widgets.append({
                    "class": "UMordecaiDamagePopWidget",
                    "name": f"DamagePop_{slot_idx:02d}",
                    "sequence_id": seq,
                    "visible": True,
                    "texts": [str(text)],
                    "rect": [600, 300, 64, 36],
                })

            def mouse_down(self, conn_id, x, y, button):
                res = super().mouse_down(conn_id, x, y, button)
                if button == "Left":
                    dummy = self.enemies[0]
                    dmg = 20.0 if dummy["health"] > 140.0 else dummy["health"]
                    dummy["health"] = max(0.0, dummy["health"] - dmg)
                    dummy["posture"] = max(0.0, dummy["posture"] - 10.0)
                    self.dummy_tag_visible = (
                        True if dummy["health"] > 0.0
                        else bool(self.cfg.get("keep_dummy_tag_on_death", False))
                    )
                    self.tick_t += 1.0
                    self.damage_pops.append({
                        "amount": int(dmg),
                        "damage_type": "Mordecai.Damage.Physical.Slash",
                        "is_healing": False,
                        "is_critical": False,
                        "is_blocked": False,
                        "spawn_world_time": self.tick_t,
                    })
                    if not self.cfg.get("omit_kbm_pop_widget", False):
                        if self.cfg.get("shift_stale_gamepad_pop", False) and not self.pop_widgets:
                            # Pre-seed an older slot (DamagePop_00 = "10") before KBM's "20"
                            # (DamagePop_01) so when DamagePop_00 expires on gamepad RT, the stale
                            # "20" shifts into DamagePop_00 with its original sequence_id.
                            self._add_pop_widget(10)
                        self._add_pop_widget(int(dmg))
                return res

            def set_axis(self, conn_id, key, value):
                res = super().set_axis(conn_id, key, value)
                name = key
                px, py = self.pos[0], self.pos[1]
                if name == "Gamepad_LeftTriggerAxis":
                    if value >= 0.5:
                        if "Mordecai.State.Blocking" not in self.player_tags:
                            self.player_tags.append("Mordecai.State.Blocking")
                        if px > 1500.0 and not self.block_hit_done:
                            self.block_hit_done = True
                            self.player_hp = max(1.0, self.player_hp - 8.0)
                            self.tick_t += 1.0
                            self.damage_pops.append({
                                "amount": 8,
                                "damage_type": "Mordecai.Damage.Physical.Slash",
                                "is_healing": False,
                                "is_critical": False,
                                "is_blocked": True,
                                "spawn_world_time": self.tick_t,
                            })
                            self._add_pop_widget(8)
                    else:
                        self.player_tags = [t for t in self.player_tags if t != "Mordecai.State.Blocking"]
                elif name == "Gamepad_RightTriggerAxis" and value >= 0.5:
                    if px < 1000.0:
                        dummy = self.enemies[0]
                        dummy["health"] = max(0.0, dummy["health"] - 20.0)
                        self.tick_t += 1.0
                        self.damage_pops.append({
                            "amount": 20,
                            "damage_type": "Mordecai.Damage.Physical.Slash",
                            "is_healing": False,
                            "is_critical": False,
                            "is_blocked": False,
                            "spawn_world_time": self.tick_t,
                        })
                        if self.cfg.get("shift_stale_gamepad_pop", False):
                            # Model the real CombatHUD pool: oldest slot expires and remaining
                            # pops shift down into DamagePop_00 with their ORIGINAL sequence_id,
                            # while no new pop widget is rendered.
                            if len(self.pop_widgets) >= 2:
                                self.pop_widgets.pop(0)
                                for idx, pw in enumerate(self.pop_widgets):
                                    pw["name"] = f"DamagePop_{idx:02d}"
                        elif not self.cfg.get("stale_gamepad_pop", False):
                            self._add_pop_widget(20)
                    else:
                        att = self.enemies[1]
                        if "Mordecai.State.Blocking" in self.player_tags:
                            self.parry_count += 1
                            if "Mordecai.State.Parried" not in att["tags"]:
                                att["tags"].append("Mordecai.State.Parried")
                            if self.parry_count >= 2 and "Mordecai.State.PostureBroken" not in att["tags"]:
                                att["tags"].append("Mordecai.State.PostureBroken")
                        elif "Mordecai.State.PostureBroken" in att["tags"]:
                            crit_drop = float(self.cfg.get("crit_hp_drop", 30.0))
                            att["health"] = max(0.0, att["health"] - crit_drop)
                            self.crit_hit_done = True
                            self.tick_t += 1.0
                            self.damage_pops.append({
                                "amount": int(self.cfg.get("crit_pop_amount", 30)),
                                "damage_type": "Mordecai.Damage.Physical.Slash",
                                "is_healing": False,
                                "is_critical": True,
                                "is_blocked": False,
                                "spawn_world_time": self.tick_t,
                            })
                            crit_text = self.cfg.get("crit_pop_text", "30!")
                            self._add_pop_widget(crit_text)
                return res

            def key_down(self, conn_id, key):
                res = super().key_down(conn_id, key)
                if key == "Q":
                    dummy = self.enemies[0]
                    hp_drop = float(self.cfg.get("fireball_hp_drop", 25.0))
                    pop_amt = int(self.cfg.get("fireball_pop_amount", 25))
                    dummy["health"] = max(0.0, dummy["health"] - hp_drop)
                    self.tick_t += 1.0
                    self.damage_pops.append({
                        "amount": pop_amt,
                        "damage_type": "Mordecai.Damage.Fire",
                        "is_healing": False,
                        "is_critical": False,
                        "is_blocked": False,
                        "spawn_world_time": self.tick_t,
                    })
                    self._add_pop_widget(pop_amt)
                elif key == "One":
                    if not self.cfg.get("heal_no_hp_rise", False):
                        self.player_hp = min(self.player_max_hp, self.player_hp + 8.0)
                    self.tick_t += 1.0
                    self.damage_pops.append({
                        "amount": 8,
                        "damage_type": "",
                        "is_healing": True,
                        "is_critical": False,
                        "is_blocked": False,
                        "spawn_world_time": self.tick_t,
                    })
                    self._add_pop_widget("+8")
                return res

            def _actors(self, radius, include_all):
                actors = super()._actors(radius, include_all)
                self.attacker_attack_toggle += 1
                for a in actors:
                    if a.get("kind") == "enemy":
                        for e in self.enemies:
                            if e["label"] == a.get("label"):
                                a["name"] = e["name"]
                                a["posture"] = float(e["posture"])
                                a["max_posture"] = float(e["max_posture"])
                                a["is_dead"] = (e["health"] <= 0.0)
                                a["tags"] = list(e["tags"])
                                if "TestAttacker" in e["name"]:
                                    a["ai_state"] = (
                                        "Attack" if (self.attacker_attack_toggle % 2 == 0) else "Chase"
                                    )
                                else:
                                    a["ai_state"] = "Idle"
                return actors

            def state(self, sections=None, radius=1500.0, include_all_actors=False):
                # Simulate death/respawn only when waiting in death_respawn_revives_enemy_tag
                if (list(sections or ()) == ["player"] and self.pos[0] > 1800.0
                        and self.block_hit_done and "Mordecai.State.Blocking" not in self.player_tags
                        and not self.player_dead and self.enemies[0]["health"] <= 0.0):
                    self.death_polls += 1
                    if self.death_polls >= 4:
                        self.player_dead = True
                        self.player_hp = 0.0
                elif list(sections or ()) == ["player"] and self.player_dead:
                    self.respawn_polls += 1
                    if self.respawn_polls >= 2:
                        self.player_dead = False
                        self.player_hp = self.player_max_hp
                        self.pos = [0.0, 0.0]
                        self.enemies[0]["health"] = 200.0
                        self.dummy_tag_visible = not bool(self.cfg.get("omit_dummy_tag_on_revive", False))

                st = super().state(
                    sections=sections, radius=radius,
                    include_all_actors=include_all_actors)
                if "player" in st and isinstance(st["player"], dict):
                    st["player"]["damage_pops"] = list(self.damage_pops)
                    st["player"]["is_dead"] = self.player_dead
                    st["player"]["tags"] = list(self.player_tags)
                    attrs = st["player"].get("attributes") or {}
                    attrs["health"] = self.player_hp
                    attrs["max_health"] = self.player_max_hp
                    st["player"]["attributes"] = attrs
                if "widgets" in st and isinstance(st["widgets"], list):
                    # Real game enemies have empty EnemyDisplayName so texts=[] and attribution uses actor.
                    if self.dummy_tag_visible:
                        st["widgets"].append({
                            "class": "UMordecaiEnemyIndicatorWidget",
                            "name": "EnemyTag_Dummy",
                            "actor": "BP_MordecaiEnemy_TestDummy_C_0",
                            "visible": True,
                            "critical_brackets_visible": False,
                            "riposte_visible": False,
                            "texts": [],
                            "rect": [500, 200, 150, 40],
                        })
                    if self.attacker_tag_visible:
                        if self.crit_hit_done:
                            self.enemies[1]["tags"] = [
                                t for t in self.enemies[1]["tags"]
                                if t not in ("Mordecai.State.PostureBroken", "Mordecai.State.Parried", "Mordecai.State.KnockedDown")
                            ]
                        att_broken = (
                            any(t in self.enemies[1]["tags"]
                                for t in ("Mordecai.State.PostureBroken", "Mordecai.State.Parried", "Mordecai.State.KnockedDown"))
                            and not self.cfg.get("omit_crit_window_visuals", False)
                        )
                        if self.crit_hit_done and self.cfg.get("keep_brackets_after_window_ends", False):
                            att_broken = True
                        enemy_bounds = [940, 260, 70, 120]
                        if self.cfg.get("brackets_over_gauge_only", False):
                            brackets_rect = [900, 200, 150, 34]
                        elif self.cfg.get("brackets_padding_wrong", False):
                            # 12 px unscaled padding at vh=720 (expected 12*(720/1080)=8 px, off by 4 px > 2 px)
                            brackets_rect = [928, 248, 94, 144]
                        else:
                            # Exact 12*(720/1080)=8 px padding per side at 1280x720
                            brackets_rect = [932, 252, 86, 136]
                        if self.cfg.get("riposte_stacked_under_chip", False):
                            riposte_rect = [915, 244, 120, 40]
                        else:
                            riposte_rect = [1028, 300, 120, 40]
                        st["widgets"].append({
                            "class": "UMordecaiEnemyIndicatorWidget",
                            "name": "EnemyTag_Attacker",
                            "actor": "BP_MordecaiEnemy_TestAttacker_C_0",
                            "visible": True,
                            "critical_brackets_visible": att_broken,
                            "riposte_visible": att_broken,
                            "critical_brackets_rect": brackets_rect if att_broken else None,
                            "riposte_rect": riposte_rect if att_broken else None,
                            "enemy_projected_bounds": enemy_bounds,
                            "texts": ["Riposte"] if att_broken else [],
                            "rect": [900, 200, 150, 40],
                        })
                    st["widgets"].extend(self.pop_widgets)
                return st

        return CombatFakeWorld(overrides)

    def _run_combat(self, **overrides):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            run_dir = os.path.join(tmp, "run")
            world = self._make_combat_world(**overrides)
            server = fake_bridge.FakeBridgeServer(
                world, token="us110-combat-fake", shot_dir=tmp).start()
            try:
                code = us110_combat.main([
                    "--attach-port", str(server.port),
                    "--token", "us110-combat-fake",
                    "--run-dir", run_dir,
                ])
                with open(os.path.join(run_dir, "report.json"), encoding="utf-8") as f:
                    rep = json.load(f)
                by_name = {c["name"]: c for c in rep.get("checks") or []}
                return code, by_name, rep
            finally:
                server.stop()

    def test_combat_script_fails_when_pop_widget_absent(self):
        code, by_name, _ = self._run_combat(omit_kbm_pop_widget=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["kbm_hit_pop_and_tag"]["status"], "FAIL",
                         by_name.get("kbm_hit_pop_and_tag"))
        self.assertIn("pop", (by_name["kbm_hit_pop_and_tag"].get("detail") or "").lower())

    def test_combat_script_fails_when_stale_pop_stays_and_new_pop_never_renders(self):
        code, by_name, _ = self._run_combat(stale_gamepad_pop=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["kbm_hit_pop_and_tag"]["status"], "PASS",
                         by_name.get("kbm_hit_pop_and_tag"))
        self.assertEqual(by_name["gamepad_hit_pop"]["status"], "FAIL",
                         by_name.get("gamepad_hit_pop"))

    def test_combat_script_fails_when_killed_dummy_tag_persists_without_display_name(self):
        code, by_name, _ = self._run_combat(keep_dummy_tag_on_death=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["kill_dummy_unregisters_tag"]["status"], "FAIL",
                         by_name.get("kill_dummy_unregisters_tag"))

    def test_combat_script_fails_when_revive_only_shows_attacker_tag(self):
        code, by_name, _ = self._run_combat(omit_dummy_tag_on_revive=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["death_respawn_revives_enemy_tag"]["status"], "FAIL",
                         by_name.get("death_respawn_revives_enemy_tag"))

    def test_combat_script_rejects_already_broken_attacker_without_parry(self):
        code, by_name, _ = self._run_combat(
            attacker_init_tags=["Mordecai.State.PostureBroken"])
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_name.get("crit_pop_on_posture_break"))

    def test_combat_script_fails_when_crit_window_brackets_or_riposte_missing(self):
        code, by_name, _ = self._run_combat(omit_crit_window_visuals=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_name.get("crit_pop_on_posture_break"))
        self.assertIn("critical_brackets_visible",
                      by_name["crit_pop_on_posture_break"]["detail"])

    def test_combat_script_rejects_fireball_alternate_amount_and_flat_heal_hp(self):
        code, by_name, _ = self._run_combat(
            fireball_hp_drop=20.0, fireball_pop_amount=25, heal_no_hp_rise=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["typed_fireball_pop"]["status"], "FAIL",
                         by_name.get("typed_fireball_pop"))
        self.assertEqual(by_name["heal_pop"]["status"], "FAIL",
                         by_name.get("heal_pop"))

    def test_combat_script_passes_on_default_fake(self):
        """Positive control: the combat playtest passes cleanly on the default fake."""
        code, by_name, _ = self._run_combat()
        self.assertEqual(code, 0, by_name)
        for step in us110_combat.PLAN:
            self.assertEqual(by_name[step.check]["status"], "PASS",
                             by_name.get(step.check))

    def test_combat_script_fails_when_damage_pop_slot_shifts_stale_value(self):
        """Reusing DamagePop_00..19 with slot shifting must NOT pass a stale '20'."""
        code, by_name, _ = self._run_combat(shift_stale_gamepad_pop=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["kbm_hit_pop_and_tag"]["status"], "PASS",
                         by_name.get("kbm_hit_pop_and_tag"))
        self.assertEqual(by_name["gamepad_hit_pop"]["status"], "FAIL",
                         by_name.get("gamepad_hit_pop"))

    def test_combat_script_fails_when_crit_delta_is_zero(self):
        code, by_name, _ = self._run_combat(crit_hp_drop=0.0)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_name.get("crit_pop_on_posture_break"))

    def test_combat_script_fails_when_crit_text_lacks_bang_or_wrong_delta(self):
        for bad_text in ("30", "99!"):
            with self.subTest(crit_pop_text=bad_text):
                code, by_name, _ = self._run_combat(crit_pop_text=bad_text)
                self.assertEqual(code, 1, by_name)
                self.assertEqual(by_name["crit_pop_on_posture_break"]["status"], "FAIL",
                                 by_name.get("crit_pop_on_posture_break"))

    def test_combat_script_fails_when_brackets_over_gauge_or_riposte_not_to_right(self):
        code_b, by_b, _ = self._run_combat(brackets_over_gauge_only=True)
        self.assertEqual(code_b, 1, by_b)
        self.assertEqual(by_b["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_b.get("crit_pop_on_posture_break"))

        code_r, by_r, _ = self._run_combat(riposte_stacked_under_chip=True)
        self.assertEqual(code_r, 1, by_r)
        self.assertEqual(by_r["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_r.get("crit_pop_on_posture_break"))

    def test_combat_script_fails_when_brackets_stay_visible_after_window_ends(self):
        code, by_name, _ = self._run_combat(keep_brackets_after_window_ends=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_name.get("crit_pop_on_posture_break"))

    def test_combat_script_fails_when_brackets_padding_off_by_more_than_2px(self):
        code, by_name, _ = self._run_combat(brackets_padding_wrong=True)
        self.assertEqual(code, 1, by_name)
        self.assertEqual(by_name["crit_pop_on_posture_break"]["status"], "FAIL",
                         by_name.get("crit_pop_on_posture_break"))

    def test_combat_script_plan_has_required_checks(self):
        names = [s.check for s in us110_combat.PLAN]
        for req in (
            "hud_ready",
            "kbm_hit_pop_and_tag",
            "gamepad_hit_pop",
            "typed_fireball_pop",
            "crit_pop_on_posture_break",
            "kill_dummy_unregisters_tag",
            "blocked_hit_pop",
            "heal_pop",
            "death_respawn_revives_enemy_tag",
        ):
            self.assertIn(req, names)


if __name__ == "__main__":
    unittest.main()
