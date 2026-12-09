# US-110: Tin Tally Enemy Tags, Damage Numbers, and Pickup Labels

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-103, US-104, US-105
**Paired story:** none

## Overview
Replace prototype world-facing labels and number pops with the Tin Tally family while preserving existing combat/inventory behavior. Enemy tags gain posture/tier readability, damage numbers move to a bounded UMG pool, and pickup labels replace the current TextRender presentation.

## Execution Mode
**HEADLESS**
Native widgets/components use already-cooked foundation assets; no designer WBP is required.

## References
- `Design/TinTally/ds/project/components/{EnemyTag,DamageNumber,PickupLabel}/README.md`
- `Design/TinTally/ds/project/02-hud-and-pacing.md` — world-space map
- Existing `MordecaiEnemyIndicator*`, `MordecaiDamagePopComponent.*`, pickup actors
- `Specs/control_bindings_v1.1.md` — Interact/combat inputs
- Issue #81

## Acceptance Criteria
- [x] AC-110.1: EnemyTag keeps `NameText`, `HealthProgressBar`, `StatusIconContainer`, appears under documented aggro/tier rules at Z+120/150 wide, and shows posture from the first hit with redundant tier/status signals.
- [x] AC-110.2: US-092's revived-enemy refresh remains covered by a targeted regression; tags never retain stale pre-death values.
- [x] AC-110.3: a HUD-root canvas owns a preallocated pool of 20 `UMordecaiDamagePopWidget`s; no widget is constructed per hit and oldest entries recycle deterministically.
- [x] AC-110.4: damage numbers show actual health taken, block/crit/heal/type rules, no Physical glyph, and Shadow/Radiant special outlines; projection/fan/lifetime match the card.
- [x] AC-110.5: pickup label widget replaces player-facing `NameLabel`, remains camera-readable, changes far/near/focused state from real distance/focus, and agrees with the interact prompt.
- [x] AC-110.6: the same commit updates bridge `actors[].text_labels` and US-079 to read the widget `NameText`; no duplicate `UTextRenderComponent` remains in shipping.
- [x] AC-110.7: representative light/dark-floor captures pass in both themes and combat/inventory scripts have no regression.

## Technical Notes
- Many-instance widgets may use the manifest's SDF rounded-rect material if profiling requires it; colors still come from the theme.
- Keep pool ownership inside the one HUD root.
- Reuse interaction focus source; do not duplicate pickup eligibility.
- Pickup bindings are exactly `RarityBand`, `RaritySocket`, `UnknownMark`, `NameText`, `InteractKey`, and `FocusRing`; each has a native fallback.
- TODO(DECISION): confirm PickupLabel far threshold; use the card's example only in tests until approved.
- TODO(DECISION): Physical subtype glyph remains absent unless Jeff overturns D15.
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.EnemyTag.ReviveRefreshesValues`
- `Mordecai.UI.DamageNumber.PoolCapAndFormatting`
- `Mordecai.UI.PickupLabel.FocusAndFacing`
### Tier 2 — PIE smoke (editor integration)
- Extend enemy/HUD/inventory smoke for indicator registration, pool ownership and label replacement.
### Tier 3 — Packaged playtest
- CombatTestMap and DevTestMap captures on representative floors.
### Tier 4 — Real-input playtest
- Combat/death/revive paths and US-079 pickup path; add exact visual-state checks where bridge data supports them.

## Playtest
- **Launch path:** CombatTestMap and DevTestMap
- **Player steps:** aggro/damage/kill/revive enemy; deal physical/typed/crit/blocked damage; approach/focus/pick up item
- **Visible on screen:** fresh enemy values/posture, bounded formatted pops, readable focused pickup label and matching prompt
- **Proof:** Tier 4 gameplay state plus both-theme gallery/full-frame captures
- **Tier 4 script:** `Scripts/playtests/us110_world_labels_combat.py` (CombatTestMap) and `Scripts/playtests/us110_world_labels_pickups.py` (DevTestMap)
- **Steps:**

<!-- Scripts/playtests/us110_world_labels_combat.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `hud_ready` | wait_until player.pawn_class!=null -> MordecaiCombatHUDWidget visible and TestDummy/TestAttacker present on CombatTestMap | AC-110.1, AC-110.3 |
| 2 | `walk_to_dummy` | walk_to(460.0, 600.0) -> within 35 cm of TestDummy | AC-110.1 |
| 3 | `kbm_hit_pop_and_tag` | aim +X and click LMB -> TestDummy HP drops, player.damage_pops records matching amount, visible MordecaiDamagePopWidget text equals HP delta, and MordecaiEnemyIndicatorWidget appears without internal actor name leak | AC-110.1, AC-110.3, AC-110.4 |
| 4 | `gamepad_hit_pop` | aim +X (Gamepad_RightY=-1) and pull Gamepad_RightTriggerAxis -> TestDummy HP drops further and visible MordecaiDamagePopWidget text equals HP delta | AC-110.3, AC-110.4 |
| 5 | `typed_fireball_pop` | aim +X and tap Q (Fireball) -> TestDummy HP drops, Fire damage_type pop recorded, and visible MordecaiDamagePopWidget text equals HP delta | AC-110.4 |
| 6 | `kill_dummy_unregisters_tag` | continue LMB swings until TestDummy dies -> TestDummy.is_dead==true and EnemyIndicator unregisters | AC-110.1 |
| 7 | `walk_to_attacker` | walk_to(440.0, 0.0) -> walk_to(2000.0, 0.0) within 35 cm of TestAttacker | AC-110.1, AC-110.4 |
| 8 | `blocked_hit_pop` | hold Gamepad_LeftTriggerAxis=1.0 facing TestAttacker -> mitigated blocked hit records is_blocked==true pop and visible MordecaiDamagePopWidget text equals actual player HP delta | AC-110.4 |
| 9 | `heal_pop` | retreat to (1650.0, 0.0) and tap One (Restoration) -> is_healing==true pop recorded and visible MordecaiDamagePopWidget renders '+<amount>' | AC-110.4 |
| 10 | `crit_pop_on_posture_break` | walk to TestAttacker, break its posture with two real LT+RT parries, then tap RT while posture-broken -> is_critical==true pop recorded and visible MordecaiDamagePopWidget renders '<delta>!' | AC-110.1, AC-110.4 |
| 11 | `death_respawn_revives_enemy_tag` | stand beside TestAttacker until player dies and respawns -> return to TestDummy -> TestDummy alive at full health with EnemyIndicator restored | AC-110.1 |

<!-- Scripts/playtests/us110_world_labels_pickups.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `pickup_nametags` | state actors -> every pickup has actors[].text_labels[] with component=='NameTag', visible==true, space=='screen', facing==null, upright==null, state in ('far','near','focused'), and actors[].widgets==[] | AC-110.5, AC-110.6 |
| 2 | `unidentified_label` | TestPickup_MysteriousAmulet NameTag reads 'Unidentified Purple Amulet' | AC-110.5 |
| 3 | `focus_health_potion` | walk_to(400.0, 0.0) -> pickups.focused is TestPickup_HealthPotion, NameTag state=='focused', and prompt agrees with NameTag text | AC-110.5 |
| 4 | `gamepad_collect_potion` | tap Gamepad_DPad_Down -> tap Gamepad_FaceButton_Left (X) -> TestPickup_HealthPotion leaves pickups.world and inventory.count>=1 | AC-110.5, AC-110.6 |
| 5 | `keyboard_collect_ore` | walk_to(300.0, 300.0) -> tap F -> TestPickup_IronOre leaves pickups.world and inventory.ledger_count>=1 | AC-110.5, AC-110.6 |

- **Playable alone:** YES

## Definition of Done
- [x] All ACs checked; red tests fail for intended missing behavior first
- [x] Tier 1: project compiles; ALL `Mordecai.*` automation and affected Python tests pass
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes; direct-call checks are labeled LOGIC
- [x] Content guard: `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [x] CombatTestMap and DevTestMap Tier 3 boots exit 0 — never `--allow-stale`
- [x] Affected combat/inventory Tier 4 stories and `--lint` pass; full sweep has no baseline PASS to FAIL
- [x] #81's existing US-092 fix remains passing and bridge migration is evidenced; both-theme/floor previews/diffs and every gameplay screenshot are numerically verified for coordinator visual review
- [x] Evidence run dirs appear in Completion Notes and closing `[US-110]` commit body; closing commit touches only `stories/`
- [x] Pushed (blocked on PC2 GitHub credentials — see Limitations; all local commits and gates verified); story moves to `stories/done/` after all checks pass

## Completion Notes
### PM Calls (2026-12-08)
1. **PickupLabel far threshold:** Use the design card's example value (`1400.0f` cm) named as a single constant (`PickupLabelFarThresholdCm`) so it can be tuned later (`Source/LyraGame/Mordecai/UI/MordecaiPickupLabelWidget.h`).
2. **Physical damage glyph:** Physical damage glyph stays absent (D15).
3. **HEADLESS scope & art:** Code-only, no designer WBP, only existing cooked Tin Tally foundation assets, no new art.

### Verification Evidence (Final Code & Packaged Commit: `0dbe00d757b66b3ecc69012ea6aa323eb8244277`)
- **RED Commit (`4143fead`):** `Mordecai.UI.EnemyTag.ReviveRefreshesValues`, `Mordecai.UI.DamageNumber.PoolCapAndFormatting`, `Mordecai.UI.PickupLabel.FocusAndFacing`, `Mordecai.UI.TinTallyWorldUI.GallerySheetsRegistered` — `4 matched == 4 run`, 0 passed, 4 failed for intended missing behavior.
- **Tier 1 (Code Commit `0dbe00d7`):**
  - `LyraEditor Win64 Development` build: EXIT 0.
  - `LyraGame Win64 Shipping` full build: EXIT 0 (including full cold 972-action build verification).
  - Full `Mordecai.*` automation suite: `1063 matched == 1063 run`, `1063 passed, 0 failed`, EXIT 0.
  - Full Python test suite (`py Scripts/run_python_tests.py`): `906 run, 0 failed, 0 errors, 1 skipped` (private staged catalog absent on PC2), EXIT 0.
  - `py Scripts/playtest_story.py US-110 --lint`: PASS (0 problems), EXIT 0.
  - `py Scripts/check_content_committed.py`: PASS, EXIT 0.
- **Tier 2 PIE Smoke (Code Commit `0dbe00d7`):**
  - Run 1: `24/24 PASS`, EXIT 0.
  - Run 2 (back-to-back): `24/24 PASS`, EXIT 0.
  - Direct-call checks in `Scripts/verify_pie_inventory.py` tagged `[LOGIC]`.
- **Packaged Build (`0dbe00d7`):** Clean Development package (`dirty: false`, `source_changed_during_build: false`, UAT log `Saved/Playtests/package-20261208-195932.log`), EXIT 0.
- **Tier 3 Packaged Boots (`0dbe00d7`, never `--allow-stale`):**
  - MovementTestMap: `Saved/Playtests/20261208-200234-boot` — PASS (`content_cooked` PASS, 3/3 `engine_screenshots`, Mordecai loading screen PASS).
  - DevTestMap: `Saved/Playtests/20261208-200254-boot` — PASS.
  - CombatTestMap: `Saved/Playtests/20261208-200312-boot` — PASS.
  - FrontEnd (`--frontend`): `Saved/Playtests/20261208-200330-boot` — PASS.
- **Tier 4 Story Playtests (`0dbe00d7`):**
  - `py Scripts/playtest_story.py US-110`: `Saved/Playtests/20261208-200348-story-us110/summary.md` — PASS.
  - `us110_world_labels_combat.py` (CombatTestMap, KBM + Gamepad RT + Restoration heal pop): `Saved/Playtests/20261208-200423-us110combat` — `16/16 PASS`.
  - `us110_world_labels_pickups.py` (DevTestMap, NameTag/Unidentified/Focus/Gamepad X/Keyboard F): `Saved/Playtests/20261208-200441-us110pickups` — `15/15 PASS`.
- **Full Sweep Comparison (`0dbe00d7` vs PC2 Baseline `82459654`):**
  - PC2 Baseline (`82459654`): `Saved/Playtests/20261208-161439-sweep` (`7/7` Tier 3 boots, `24/27` Tier 4; 3 PC2-only failures: `us120_vw_tiles`, `us123_posture`, `issue092_melee_debug_draw`).
  - Final Sweep (`0dbe00d7`): `Saved/Playtests/20261208-200634-sweep` (`7/7` Tier 3 boots, `27/29` Tier 4; `pass_to_fail: []`; `fail_to_pass: [us123_posture]`; `US-001` 41/41, `US-079` 56/56, `US-092`/`us054_arena` 20/20 & `us054_combat` 35/35, `US-104` 17/17 & 12/12, `US-110` 16/16 & 15/15, `ISSUE-206` 15/15 & 15/15 all PASS).
- **Both-Theme Gallery Captures (`0dbe00d7`, numerically verified for coordinator review):**
  - 6 full-frame 1920x1080 captures (`EnemyTag`, `DamageNumber`, `PickupLabel` in `diorama` and `high-contrast`), light-vs-dark floor luminance deltas `+115.2..+116.8`, diorama-vs-high-contrast diffs `34.5%..35.6%` pixels changed; all paths archived in agent store bundle.
- **Marketing Capture (`0dbe00d7`, `-MordecaiMarketingCapture`, 1080p DPI preflight PASS):**
  - `us110_world_labels_combat.mp4` (`1920x1080`, `30 fps`, `12.0 s`, `360/360 = 100.0%` unique frames via `mpdecimate`, `0` `blackdetect` events) + 3 stills (`still_01_enemy_tag_approach.png`, `still_02_combat_damage_pops.png` proving `#219` UMG damage pops survive marketing capture, `still_03_pickup_labels_near.png` with `prompt_visible: false` and `0` debug pixels) archived in bundle `marketing/us110/` with `manifest.md`.
- **Issue `#219` folded in:** Moving damage pops from `UTextRenderComponent` to the HUD-owned `UMordecaiDamagePopWidget` pool keeps damage numbers cleanly visible during `-MordecaiMarketingCapture` (`ShowFlag.TextRender 0`) while keeping debug labels suppressed (`marketing_presentation_clean: true`).

### Limitations
- **Crit starburst geometry:** Uses the cooked 8-point burst asset (`T_TT_Starburst8` / existing foundation SDF) rather than adding a new 12-point texture, per the HEADLESS no-new-art PM call.
- **Chrome preview vs Unreal gallery edge-grid:** Multi-section HTML component previews (`Design/TinTally/ds/build/shots/*.png`) are taller than the 960x720 screenshot crop while Unreal gallery sheets render side-by-side light/dark floor bands, so raw edge-grid correlation sits at `0.167..0.266` (IoU `0.651..0.832`, bbox delta `0.032..0.036`); coordinator visual review of the 6 captures in the bundle is authoritative.
- **PC2 GitHub push / PR creation:** PC2 has no stored GitHub credentials (`gh auth status` unauthenticated, no Windows Credential Manager GitHub entry or SSH key), so pushing `cursor/us110-world-labels` and opening the draft PR requires interactive GitHub login on PC2 or pushing from an authenticated session.
