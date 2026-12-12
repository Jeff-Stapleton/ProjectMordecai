#!/usr/bin/env python3
"""US-250 Pause Veil Pickup Prompt Suppression & Zero-Lag Focus Ring Playtest (Tier 4).

Drives the PACKAGED game on DevTestMap through the in-game agent bridge
(Scripts/agent_bridge.py) with real keyboard and gamepad input only; nothing
calls game functions, and bridge.jsonl in the run dir is the audit trail.

Covers issues #250 and #251 (AC-250.1..AC-250.5):
  1. DevTestMap boots with the combat HUD and D20 Inventory hint pill on screen.
  2. Walk (WASD) to TestPickup_HealthPotion -> pickup interaction prompt and
     screen-space NameTag (state=='focused') appear on screen; pixel check
     confirms the bright cream enamel PromptTag in the prompt region.
  3. Press Escape -> pause shell opens on Character:
       - Bridge state: pickups.prompt.visible==false, interact_keycap.visible==false,
         NameTag visible==false, D20 hint_visible==true.
       - Pixel check: bright enamel PromptTag is gone under the pause veil and
         matches the adjacent veiled arena floor.
       - Focus ring check: .tt-focus--own ring wraps Character on open.
  4. Keyboard Right + Enter -> active_tab=='skills' and focus ring snaps onto
     Skills (not Character).
  5. Gamepad RB -> active_tab=='feats' and focus ring snaps onto Feats (not Skills);
     Gamepad LB -> active_tab=='skills' and focus ring snaps onto Skills (not Feats).
  6. Gamepad B closes pause -> pickup prompt and focused NameTag restore in both
     bridge state and pixels.
  7. Gamepad Start reopens pause on remembered Skills -> prompt and NameTag hide
     again and focus ring wraps Skills; Escape closes cleanly and restores both.

Usage:
  py Scripts/playtests/us250_pause_veil_ring.py
  py Scripts/playtests/us250_pause_veil_ring.py --plan
  py Scripts/playtests/us250_pause_veil_ring.py --allow-stale
  py Scripts/playtests/us250_pause_veil_ring.py --keep-running
"""

import os
import sys

from PIL import Image

PLAYTEST_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(PLAYTEST_DIR)
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import capture_us108_pause_shell as cap  # noqa: E402
import playtest_kit as kit  # noqa: E402
from playtest_kit import Step  # noqa: E402

STORY = "US-250"
TITLE = "US-250 Pause veil pickup prompt suppression & zero-lag focus ring (Tier 4, real input)"
RUN_SUFFIX = "us250"
TAP_S = 0.08

HEALTH_POTION_LABEL = "TestPickup_HealthPotion"
HEALTH_POTION_DISPLAY = "Health Potion"

HUD_TIMEOUT_S = 10.0
PROMPT_TIMEOUT_S = 5.0
OPEN_TIMEOUT_S = 3.0
TAB_TIMEOUT_S = 3.0
CLOSE_TIMEOUT_S = 3.0

# PromptTag sits inside the 720 px wide PickupPrompt box left of HintPill (x=552..703 -> 0.767..0.976).
PROMPT_TAG_X0_FRAC = 0.30
PROMPT_TAG_X1_FRAC = 0.73
# Control strip sits immediately left of PromptTag inside the same HUD row (never contains PromptTag or HintPill).
FLOOR_CTRL_X0_FRAC = 0.00
FLOOR_CTRL_X1_FRAC = 0.22

# Diorama enamel is #F4ECD8 (244, 236, 216). Bright enamel pixels cleanly separate from dark veiled floor.
ENAMEL_R_MIN = 195
ENAMEL_G_MIN = 185
ENAMEL_B_MIN = 160
VISIBLE_ENAMEL_MIN_PCT = 6.0
VISIBLE_P95_MIN_LUMA = 190.0
HIDDEN_ENAMEL_MAX_PCT = 1.0
HIDDEN_P95_MAX_LUMA = 145.0
HIDDEN_MEAN_DELTA_MAX = 20.0
HIDDEN_P95_DELTA_MAX = 26.0


def _find_actor(state, label):
    for actor in (state.get("actors") or []):
        if isinstance(actor, dict) and actor.get("label") == label:
            return actor
    return None


def _pickup_nametag(actor):
    if not isinstance(actor, dict):
        return None
    for tl in (actor.get("text_labels") or []):
        if isinstance(tl, dict) and tl.get("component") == "NameTag":
            return tl
    return None


def _find_pickup_prompt_box(state):
    for w in (state.get("widgets") or []):
        if not isinstance(w, dict):
            continue
        cls = str(w.get("class") or "")
        name = str(w.get("name") or "")
        if "pickupprompt" in cls.lower() or name == "PickupPrompt":
            box = w.get("box") or w.get("rect")
            if isinstance(box, list) and len(box) >= 4 and float(box[2]) > 50.0 and float(box[3]) > 10.0:
                return [float(box[0]), float(box[1]), float(box[2]), float(box[3])]
    return None


def _tab_boxes_px(state):
    geom = cap.measure_geometry(state)
    tab_buttons = geom.get("tab_buttons") or {}
    return {
        tid: entry["box_px"]
        for tid, entry in tab_buttons.items()
        if isinstance(entry.get("box_px"), list) and len(entry["box_px"]) >= 4
    }


def _region_stats(img, x0, y0, x1, y1):
    w, h = img.size
    ix0 = max(0, min(w - 1, int(round(x0))))
    iy0 = max(0, min(h - 1, int(round(y0))))
    ix1 = max(ix0 + 1, min(w, int(round(x1))))
    iy1 = max(iy0 + 1, min(h, int(round(y1))))
    crop = img.crop((ix0, iy0, ix1, iy1)).convert("RGB")
    pixels = list(crop.get_flattened_data()) if hasattr(crop, "get_flattened_data") else list(crop.getdata())
    n = len(pixels)
    if n == 0:
        return {"count": 0, "enamel_pct": 0.0, "mean_luma": 0.0, "p95_luma": 0.0, "box": [ix0, iy0, ix1, iy1]}
    enamel = 0
    lumas = []
    for r, g, b in pixels:
        if r >= ENAMEL_R_MIN and g >= ENAMEL_G_MIN and b >= ENAMEL_B_MIN:
            enamel += 1
        lumas.append(0.299 * r + 0.587 * g + 0.114 * b)
    lumas.sort()
    p95 = lumas[min(n - 1, int(0.95 * (n - 1)))]
    return {
        "count": n,
        "enamel_pct": round(100.0 * enamel / n, 2),
        "mean_luma": round(sum(lumas) / n, 2),
        "p95_luma": round(p95, 2),
        "box": [ix0, iy0, ix1, iy1],
    }


def measure_prompt_tag_pixels(image_path, prompt_box):
    """Measure enamel pixel presence in the PromptTag sub-region vs adjacent floor control strip."""
    px, py, pw, ph = [float(v) for v in prompt_box[:4]]
    with Image.open(image_path) as img:
        prompt_stats = _region_stats(
            img,
            px + pw * PROMPT_TAG_X0_FRAC,
            py,
            px + pw * PROMPT_TAG_X1_FRAC,
            py + ph,
        )
        ctrl_stats = _region_stats(
            img,
            px + pw * FLOOR_CTRL_X0_FRAC,
            py,
            px + pw * FLOOR_CTRL_X1_FRAC,
            py + ph,
        )
    mean_delta = round(abs(prompt_stats["mean_luma"] - ctrl_stats["mean_luma"]), 2)
    p95_delta = round(prompt_stats["p95_luma"] - ctrl_stats["p95_luma"], 2)
    prompt_visible = (
        prompt_stats["enamel_pct"] >= VISIBLE_ENAMEL_MIN_PCT
        and prompt_stats["p95_luma"] >= VISIBLE_P95_MIN_LUMA
    )
    prompt_hidden = (
        prompt_stats["enamel_pct"] <= HIDDEN_ENAMEL_MAX_PCT
        and prompt_stats["p95_luma"] <= HIDDEN_P95_MAX_LUMA
        and mean_delta <= HIDDEN_MEAN_DELTA_MAX
        and p95_delta <= HIDDEN_P95_DELTA_MAX
    )
    return {
        "prompt": prompt_stats,
        "control": ctrl_stats,
        "mean_delta": mean_delta,
        "p95_delta": p95_delta,
        "prompt_visible": prompt_visible,
        "prompt_hidden": prompt_hidden,
    }


class PauseVeilAndRingPlaytest(kit.PlaytestRun):
    STORY = STORY
    TITLE = TITLE
    RUN_SUFFIX = RUN_SUFFIX
    MAP = kit.DEFAULT_MAP
    EXPERIENCE = kit.DEFAULT_EXPERIENCE
    PLAN = (
        Step("hud_ready", "boot DevTestMap; combat HUD and D20 Inventory hint pill are on screen",
             proves=("AC-250.1",)),
        Step("walk_to_pickup", "walk (WASD) to TestPickup_HealthPotion -> pickup prompt and focused NameTag appear on screen",
             proves=("AC-250.1", "AC-250.3")),
        Step("pre_pause_prompt_pixels", "bridge screenshot next to pickup shows bright enamel pickup prompt in PromptTag region",
             proves=("AC-250.3",)),
        Step("pause_hides_prompt_state", "press Escape -> pause shell opens on Character, pickups.prompt.visible==false, NameTag visible==false, hint_visible==true",
             proves=("AC-250.1", "AC-250.3")),
        Step("pause_hides_prompt_pixels", "paused bridge screenshot confirms PromptTag region no longer draws bright enamel under the veil",
             proves=("AC-250.3",)),
        Step("ring_on_open", "paused bridge screenshot on Escape open shows focus ring on Character tab",
             proves=("AC-250.4", "AC-250.5")),
        Step("kb_nav_skills_ring", "keyboard Right + Enter -> active_tab=='skills' and focus ring snaps onto Skills (not Character)",
             proves=("AC-250.4", "AC-250.5")),
        Step("gp_rb_feats_ring", "gamepad RB -> active_tab=='feats' and focus ring snaps onto Feats (not Skills)",
             proves=("AC-250.4", "AC-250.5")),
        Step("gp_lb_skills_ring", "gamepad LB -> active_tab=='skills' and focus ring snaps onto Skills (not Feats)",
             proves=("AC-250.4", "AC-250.5")),
        Step("gp_b_close_restores_prompt", "gamepad B closes pause -> pickups.prompt.visible==true, NameTag visible==true, enamel prompt returns in pixels",
             proves=("AC-250.2", "AC-250.3", "AC-250.5")),
        Step("gp_start_reopen_hides_prompt", "gamepad Start reopens pause on Skills -> prompt and NameTag hidden again, focus ring on Skills",
             proves=("AC-250.1", "AC-250.4", "AC-250.5")),
        Step("escape_close_restores_prompt", "press Escape to close -> pickups.prompt.visible==true and NameTag visible==true",
             proves=("AC-250.2", "AC-250.5")),
    )

    def _verify_ring_on_shot(self, shot_entry, state, expected_tab, forbidden_tab=None):
        if not shot_entry:
            return False, "no screenshot captured", {}
        if shot_entry.get("uniform"):
            return False, f"shot={os.path.basename(shot_entry['path'])} is blank/uniform", {"uniform": True}
        boxes = _tab_boxes_px(state)
        if len(boxes) != 5:
            return False, f"expected 5 tab boxes, got {sorted(boxes.keys())}", state
        rings = cap.measure_tab_bar_focus_rings(shot_entry["path"], boxes, theme="Diorama")
        per_tab = rings["per_tab"]
        target = per_tab.get(expected_tab) or {}
        ok = bool(target.get("focus_ring_detected"))
        extra = ""
        if forbidden_tab is not None:
            forb = per_tab.get(forbidden_tab) or {}
            forb_cov = float(forb.get("focus_ring_coverage_pct", 100.0))
            ok = ok and (not bool(forb.get("focus_ring_detected"))) and forb_cov <= cap.FOCUS_RING_MAX_HIDDEN_COVERAGE_PCT
            extra = f", forbidden[{forbidden_tab}]={forb_cov}%"
        detail = (
            f"shot={os.path.basename(shot_entry['path'])} tab={expected_tab} "
            f"cov={target.get('focus_ring_coverage_pct')}% detected={rings['detected_tabs']}{extra}"
        )
        return ok, detail, rings

    def _check_prompt_and_nametag_state(self, state, *, expect_visible, expect_hint_visible=True):
        prompt = (state.get("pickups") or {}).get("prompt") or {}
        pot = _find_actor(state, HEALTH_POTION_LABEL)
        nametag = _pickup_nametag(pot)
        interact_kc = prompt.get("interact_keycap") or {}
        errs = []
        if bool(prompt.get("visible")) != expect_visible:
            errs.append(f"pickups.prompt.visible={prompt.get('visible')!r} (expected {expect_visible})")
        if bool(interact_kc.get("visible")) != expect_visible:
            errs.append(f"interact_keycap.visible={interact_kc.get('visible')!r} (expected {expect_visible})")
        if bool(prompt.get("hint_visible")) != expect_hint_visible:
            errs.append(f"hint_visible={prompt.get('hint_visible')!r} (expected {expect_hint_visible})")
        if nametag is None:
            errs.append(f"{HEALTH_POTION_LABEL} missing NameTag entry")
        elif bool(nametag.get("visible")) != expect_visible:
            errs.append(f"{HEALTH_POTION_LABEL} NameTag.visible={nametag.get('visible')!r} (expected {expect_visible})")
        if expect_visible:
            text = str(prompt.get("text") or "")
            if HEALTH_POTION_DISPLAY not in text:
                errs.append(f"prompt.text={text!r} does not contain {HEALTH_POTION_DISPLAY!r}")
            if nametag and nametag.get("state") != "focused":
                errs.append(f"NameTag.state={nametag.get('state')!r} (expected 'focused')")
        return errs

    def steps(self):
        prompt_box_holder = {"box": None}

        # 1. Boot DevTestMap -> HUD and D20 Inventory hint pill visible
        hud_ok, _ = self.expect(
            "hud_ready",
            "pause_menu.open==false && pickups.prompt.hint_visible==true",
            timeout_s=HUD_TIMEOUT_S,
        )

        # 2. Walk to TestPickup_HealthPotion -> prompt + focused NameTag appear
        def walk_and_focus():
            st0 = self.bridge.state(["actors", "player"])
            pot = _find_actor(st0, HEALTH_POTION_LABEL)
            loc = (pot.get("location") or pot.get("pos")) if pot else None
            if not pot or not loc or len(loc) < 2:
                return "FAIL", f"{HEALTH_POTION_LABEL} not found on DevTestMap", st0
            tx, ty = float(loc[0]), float(loc[1])
            self.bridge.walk_to(tx, ty, tol=55.0, timeout_s=15.0)
            self.bridge.wait_until(
                "pickups.prompt.visible==true",
                timeout_s=PROMPT_TIMEOUT_S,
            )
            self.bridge.wait(0.15)
            st = self.bridge.state(["player", "pickups", "actors", "widgets"])
            errs = self._check_prompt_and_nametag_state(st, expect_visible=True)
            box = _find_pickup_prompt_box(st)
            if box is None:
                errs.append("MordecaiPickupPromptWidget box missing from widgets[]")
            else:
                prompt_box_holder["box"] = box
            if errs:
                return "FAIL", "; ".join(errs), st
            return "PASS", f"focused {HEALTH_POTION_LABEL}, prompt box={box}", st

        walk_ok, _ = self.attempt("walk_to_pickup", walk_and_focus, needs=hud_ok, needs_why="HUD not ready")
        _, pre_pause_shot = self.shot("DevTestMap next to Health Potion before pausing (prompt + NameTag visible)", needs=walk_ok)

        # 3. Pre-pause pixel check: bright enamel PromptTag present
        def check_pre_pause_pixels():
            if not isinstance(pre_pause_shot, dict) or pre_pause_shot.get("uniform"):
                return "FAIL", "pre-pause screenshot missing or blank/uniform", {}
            metrics = measure_prompt_tag_pixels(pre_pause_shot["path"], prompt_box_holder["box"])
            detail = (
                f"shot={os.path.basename(pre_pause_shot['path'])} "
                f"enamel={metrics['prompt']['enamel_pct']}% p95={metrics['prompt']['p95_luma']} "
                f"mean={metrics['prompt']['mean_luma']} ctrl_mean={metrics['control']['mean_luma']}"
            )
            return ("PASS" if metrics["prompt_visible"] else "FAIL"), detail, metrics

        self.attempt(
            "pre_pause_prompt_pixels",
            check_pre_pause_pixels,
            needs=walk_ok and prompt_box_holder["box"] is not None,
            needs_why="pickup not focused or prompt box unknown",
        )

        # 4. Press Escape -> pause opens on Character, prompt & NameTag hidden in state, D20 hint visible
        paused_state_holder = {"state": None}

        def open_pause_check_state():
            self.bridge.tap("Escape", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="character"',
                timeout_s=OPEN_TIMEOUT_S,
            )
            self.bridge.wait(0.15)
            st = self.bridge.state(["game", "pause_menu", "pickups", "actors", "focus", "widgets"])
            paused_state_holder["state"] = st
            errs = self._check_prompt_and_nametag_state(st, expect_visible=False, expect_hint_visible=True)
            if errs:
                return "FAIL", "; ".join(errs), st
            return "PASS", "pause open on Character; pickup prompt + NameTag hidden; D20 hint visible", st

        pause_ok, _ = self.attempt("pause_hides_prompt_state", open_pause_check_state, needs=walk_ok, needs_why="pickup not focused")
        _, paused_open_shot = self.shot("Pause shell open next to pickup (prompt hidden under veil, focus ring on Character)", needs=pause_ok)

        # 5. Paused pixel check: PromptTag region no longer draws bright enamel under the veil
        def check_paused_pixels():
            if not isinstance(paused_open_shot, dict) or paused_open_shot.get("uniform"):
                return "FAIL", "paused screenshot missing or blank/uniform", {}
            metrics = measure_prompt_tag_pixels(paused_open_shot["path"], prompt_box_holder["box"])
            detail = (
                f"shot={os.path.basename(paused_open_shot['path'])} "
                f"enamel={metrics['prompt']['enamel_pct']}% p95={metrics['prompt']['p95_luma']} "
                f"mean_delta={metrics['mean_delta']} p95_delta={metrics['p95_delta']}"
            )
            return ("PASS" if metrics["prompt_hidden"] else "FAIL"), detail, metrics

        self.attempt(
            "pause_hides_prompt_pixels",
            check_paused_pixels,
            needs=pause_ok and prompt_box_holder["box"] is not None,
            needs_why="pause did not open",
        )

        # 6. Focus ring on Escape open wraps Character
        def check_ring_open():
            ok, detail, rings = self._verify_ring_on_shot(paused_open_shot, paused_state_holder["state"], "character")
            return ("PASS" if ok else "FAIL"), detail, rings

        self.attempt("ring_on_open", check_ring_open, needs=pause_ok, needs_why="pause did not open")

        # 7. Keyboard Right + Enter -> Skills, focus ring snaps onto Skills (not Character)
        def kb_skills():
            self.bridge.tap("Right", hold_s=TAP_S)
            self.bridge.wait(0.12)
            self.bridge.tap("Enter", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="skills"',
                timeout_s=TAB_TIMEOUT_S,
            )
            self.bridge.wait(0.1)
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            _, shot = self.shot("Keyboard Right+Enter -> Skills (focus ring on Skills)", needs=True)
            ok, detail, rings = self._verify_ring_on_shot(shot, st, "skills", forbidden_tab="character")
            return ("PASS" if ok else "FAIL"), detail, rings

        kb_ok, _ = self.attempt("kb_nav_skills_ring", kb_skills, needs=pause_ok, needs_why="pause did not open")

        # 8. Gamepad RB -> Feats, focus ring snaps onto Feats (not Skills)
        def gp_rb_feats():
            self.bridge.tap("Gamepad_RightShoulder", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="feats"',
                timeout_s=TAB_TIMEOUT_S,
            )
            self.bridge.wait(0.1)
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            _, shot = self.shot("Gamepad RB -> Feats (focus ring on Feats)", needs=True)
            ok, detail, rings = self._verify_ring_on_shot(shot, st, "feats", forbidden_tab="skills")
            return ("PASS" if ok else "FAIL"), detail, rings

        rb_ok, _ = self.attempt("gp_rb_feats_ring", gp_rb_feats, needs=kb_ok, needs_why="keyboard nav failed")

        # 9. Gamepad LB -> Skills, focus ring snaps onto Skills (not Feats)
        def gp_lb_skills():
            self.bridge.tap("Gamepad_LeftShoulder", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="skills"',
                timeout_s=TAB_TIMEOUT_S,
            )
            self.bridge.wait(0.1)
            st = self.bridge.state(["game", "pause_menu", "focus", "widgets"])
            _, shot = self.shot("Gamepad LB -> Skills (focus ring on Skills)", needs=True)
            ok, detail, rings = self._verify_ring_on_shot(shot, st, "skills", forbidden_tab="feats")
            return ("PASS" if ok else "FAIL"), detail, rings

        lb_ok, _ = self.attempt("gp_lb_skills_ring", gp_lb_skills, needs=rb_ok, needs_why="gamepad RB failed")

        # 10. Gamepad B closes pause -> prompt & NameTag restored in bridge state AND pixels
        def gp_b_close_restore():
            self.bridge.tap("Gamepad_FaceButton_Right", hold_s=TAP_S)
            self.bridge.wait_until(
                "pause_menu.open==false && pickups.prompt.visible==true",
                timeout_s=CLOSE_TIMEOUT_S,
            )
            self.bridge.wait(0.15)
            st = self.bridge.state(["pause_menu", "pickups", "actors", "widgets"])
            errs = self._check_prompt_and_nametag_state(st, expect_visible=True, expect_hint_visible=True)
            _, shot = self.shot("After Gamepad B close next to pickup (prompt + NameTag restored)", needs=True)
            metrics = None
            if isinstance(shot, dict) and not shot.get("uniform") and prompt_box_holder["box"] is not None:
                metrics = measure_prompt_tag_pixels(shot["path"], prompt_box_holder["box"])
                if not metrics["prompt_visible"]:
                    errs.append(
                        f"restored prompt pixels not detected (enamel={metrics['prompt']['enamel_pct']}%, "
                        f"p95={metrics['prompt']['p95_luma']})"
                    )
            else:
                errs.append("restored screenshot missing or uniform")
            if errs:
                return "FAIL", "; ".join(errs), {"state": st, "pixels": metrics}
            return (
                "PASS",
                f"Gamepad B closed pause; prompt + NameTag restored (enamel={metrics['prompt']['enamel_pct']}%)",
                {"state": st, "pixels": metrics},
            )

        b_ok, _ = self.attempt("gp_b_close_restores_prompt", gp_b_close_restore, needs=lb_ok, needs_why="gamepad LB failed")

        # 11. Gamepad Start reopens on remembered Skills -> prompt + NameTag hidden, ring on Skills
        def gp_start_reopen():
            self.bridge.tap("Gamepad_Special_Right", hold_s=TAP_S)
            self.bridge.wait_until(
                'pause_menu.open==true && pause_menu.active_tab=="skills"',
                timeout_s=OPEN_TIMEOUT_S,
            )
            self.bridge.wait(0.15)
            st = self.bridge.state(["game", "pause_menu", "pickups", "actors", "focus", "widgets"])
            errs = self._check_prompt_and_nametag_state(st, expect_visible=False, expect_hint_visible=True)
            _, shot = self.shot("Gamepad Start reopen on Skills (prompt hidden, focus ring on Skills)", needs=True)
            ring_ok, ring_detail, rings = self._verify_ring_on_shot(shot, st, "skills")
            if not ring_ok:
                errs.append(f"focus ring check failed: {ring_detail}")
            if errs:
                return "FAIL", "; ".join(errs), {"state": st, "rings": rings}
            return "PASS", f"Gamepad Start reopened on Skills; prompt hidden; {ring_detail}", {"state": st, "rings": rings}

        start_ok, _ = self.attempt("gp_start_reopen_hides_prompt", gp_start_reopen, needs=b_ok, needs_why="gamepad B close failed")

        # 12. Escape closes pause -> prompt & NameTag restored
        def esc_close_restore():
            self.bridge.tap("Escape", hold_s=TAP_S)
            self.bridge.wait_until(
                "pause_menu.open==false && pickups.prompt.visible==true",
                timeout_s=CLOSE_TIMEOUT_S,
            )
            self.bridge.wait(0.15)
            st = self.bridge.state(["pause_menu", "pickups", "actors", "widgets"])
            errs = self._check_prompt_and_nametag_state(st, expect_visible=True, expect_hint_visible=True)
            if errs:
                return "FAIL", "; ".join(errs), st
            return "PASS", "Escape closed pause; pickup prompt and NameTag restored", st

        self.attempt("escape_close_restores_prompt", esc_close_restore, needs=start_ok, needs_why="gamepad Start reopen failed")


Run = PauseVeilAndRingPlaytest


def parse_args(argv=None):
    return kit.parse_args(PauseVeilAndRingPlaytest, argv)


def main(argv=None):
    return kit.main(PauseVeilAndRingPlaytest, argv)


if __name__ == "__main__":
    sys.exit(main())
