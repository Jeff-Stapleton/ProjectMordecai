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

### Verification Evidence — Round 2 (Final Code & Packaged Commit: `6993dc579f27499903de5cfab991a66f72bf341b`)
- **Round 2 RED Commits:** `c6d3b188` (C++ & Python RED tests), `e0cc854b`, `83960e76`, `2f23d2fd` (FakeWorld posture schema fix):
  - C++ RED failures verified prior to fixes: `Mordecai.UI.EnemyTag` (2 passed, 2 failed), `Mordecai.UI.DamageNumber` (1 passed, 2 failed), `Mordecai.UI.PickupLabel` (1 passed, 1 failed), `Mordecai.Items.ItemPickup.FocusIsLocalPlayerOnly` (0 passed, 1 failed), `Mordecai.Playtest.AgentBridge.State` (18 passed, 2 failed: `PickupEntries`, `ActorsMeasureLabelsAgainstTheLocalCamera`).
  - Python RED failure verified prior to fixes: `test_combat_script_fails_when_pop_widget_absent` failed because round-1 `us110_world_labels_combat.py` returned PASS with `pop_widget_seen=False`.
- **Implementation Commits:** `7a48c5ff` (revert `ue_engine_path.py` split-out), `7fb12021` (all MUST-FIX #1-#8 & cheap SHOULD-FIX), `6993dc57` (2-parry `TestAttacker` posture-break crit step in `us110_world_labels_combat.py`).
- **Tier 1 (Code Commit `6993dc57`):**
  - `LyraEditor Win64 Development` build: EXIT 0.
  - `LyraGame Win64 Shipping` build (16 actions compiled & linked `LyraGame-Win64-Shipping.exe`): EXIT 0.
  - Full `Mordecai.*` automation suite: `1068 passed, 0 failed out of 1068 test(s)`, EXIT 0 (`Saved/TestLogs/tests-20261209-041325.log`).
  - Full Python test suite (`py Scripts/run_python_tests.py`): `906 run, 0 failed, 0 errors, 4 skipped`, EXIT 0.
  - `py Scripts/playtest_story.py US-110 --lint`: PASS (`0 problems`), EXIT 0.
  - `py Scripts/check_content_committed.py`: PASS, EXIT 0. Git LFS pointer check: 0 pointers.
- **Tier 2 PIE Smoke (Code Commit `6993dc57`):**
  - Run 1: `24/24 PASS`, EXIT 0 (includes restored `verify_pie_inventory.py` `label_widget.get_display_name_text() == item_name` check).
  - Run 2 (back-to-back `--no-launch`): `24/24 PASS`, EXIT 0.
- **Packaged Build (`6993dc57`):** Clean Development package (`dirty: false`, `source_changed_during_build: false`, `commit: 6993dc579f27499903de5cfab991a66f72bf341b`, UAT log `Saved/Playtests/package-20261209-040953.log`), EXIT 0.
- **Both-Theme Gallery Reference Checks (`6993dc57`, harness defaults, ZERO lowered thresholds):**
  - **6/6 PASS** (`EnemyTag`, `DamageNumber`, `PickupLabel` × `diorama`, `high-contrast`):
    - `EnemyTag / diorama`: IoU `0.951`, edge_grid `0.499` (min 0.28), text_row `0.403` (min 0.15) — PASS.
    - `EnemyTag / high-contrast`: IoU `0.951`, edge_grid `0.503`, text_row `0.379` — PASS.
    - `DamageNumber / diorama`: IoU `0.943`, edge_grid `0.494`, text_row `0.359` — PASS.
    - `DamageNumber / high-contrast`: IoU `0.914`, edge_grid `0.476`, text_row `0.337` — PASS.
    - `PickupLabel / diorama`: IoU `0.969`, edge_grid `0.417`, text_row `0.322` — PASS.
    - `PickupLabel / high-contrast`: IoU `0.976`, edge_grid `0.416`, text_row `0.319` — PASS.
- **Marketing Capture Label Suppression Proof (`6993dc57`, `-MordecaiMarketingCapture` on `CombatTestMap`, 1920x1080 preflight PASS):**
  - `capture_us090_marketing._label_proof` PASS before combat (`actor_count: 3`, `enemy_indicator_widgets: []`, `marketing_presentation_clean: true`, 0 violations) and PASS after LMB hit on `TestDummy` (`enemy_indicator_widgets: []`, `MordecaiDamagePopWidget` visible with text `'20'` matching HP delta `200 -> 180`).
  - `Refs #219` (unclaimed; no close keyword next to `#219`).
- **Tier 3 Packaged Boots (`6993dc57`, never `--allow-stale`):**
  - CombatTestMap: `Saved/Playtests/20261209-041112-boot` — PASS (also `20261209-042353-boot` in sweep).
  - DevTestMap: `Saved/Playtests/20261209-041131-boot` — PASS (also `20261209-042317-boot` in sweep).
  - MovementTestMap: `Saved/Playtests/20261209-042335-boot` — PASS (standalone + sweep).
  - FrontEnd (`--frontend`): `Saved/Playtests/20261209-042429-boot` — PASS (standalone + sweep).
- **Tier 4 Story Playtests (`6993dc57`):**
  - `py Scripts/playtest_story.py US-110`: `Saved/Playtests/20261209-041112-story-us110/summary.md` — **PASS (exit 0)**.
  - `us110_world_labels_combat.py` (CombatTestMap: KBM hit + pop text == HP delta, Gamepad RT, Fireball Fire-typed pop, kill/unregister tag, blocked hit `is_blocked==true`, Restoration `+8` heal pop, 2-parry posture-break crit `'30!'`, death/respawn EnemyTag revive): `Saved/Playtests/20261209-041148-us110combat` — **25/25 PASS (3/3 ACs accepted)** (and re-passed in sweep `20261209-043159-us110combat`).
  - `us110_world_labels_pickups.py` (DevTestMap: screen-space NameTag `facing:null`/`upright:null`, Unidentified Purple Amulet, Focus state + prompt match, Gamepad X + Keyboard F collect): `Saved/Playtests/20261209-041243-us110pickups` — **15/15 PASS (2/2 ACs accepted)** (and re-passed in sweep `20261209-043254-us110pickups`).
- **Full Sweep Comparison (`6993dc57` vs PC2 Baseline `82459654`):**
  - PC2 Baseline (`82459654`): `Saved/Playtests/20261208-161439-sweep` (`7/7` Tier 3 boots, `24/27` Tier 4; 3 pre-existing PC2 failures: `us120_vw_tiles`, `us123_posture`, `issue092_melee_debug_draw`).
  - Final Sweep (`6993dc57`): `Saved/Playtests/20261209-042317-sweep` (`7/7` Tier 3 boots, `26/29` Tier 4; **`script_pass_to_fail: []`**, **`check_pass_to_fail: []`**; same 3 pre-existing PC2 failures; `US-001` 41/41, `US-054` 20/20 & 35/35, `US-069` 41/41, `US-079` 56/56, `US-104` 17/17 & 12/12, `US-110` 25/25 & 15/15, `ISSUE-206` 15/15 & 15/15 all PASS).
  - **`us123_posture.py` 3x flake verification (`6993dc57`):** Run 1 `Saved/Playtests/20261209-042136-us123` (FAIL), Run 2 `Saved/Playtests/20261209-042201-us123` (PASS), Run 3 `Saved/Playtests/20261209-042243-us123` (FAIL) — confirms intermittent PC2 timing flake (`1/3` PASS on identical binary).

### Limitations & Deferred Follow-Ups
- **Reduce Motion (`DamageNumber`):** Deferred — no global accessibility `Reduce Motion` toggle exists in settings yet.
- **Crit starburst asset (`T_TT_Starburst8`):** Deferred — uses existing cooked 8-point burst asset (`T_TT_Starburst8`) rather than adding new 12-point art per HEADLESS no-new-art scope.
- **Issue `#219` (`Refs #219`):** Unclaimed in this PR (no close keyword); live `-MordecaiMarketingCapture` `CombatTestMap` verification confirmed `_label_proof` PASS and visible `MordecaiDamagePopWidget` text `'20'` on hit.
- **PC2 GitHub push:** PC2 has no stored GitHub credentials (`gh auth status` unauthenticated); commits `43ac6697..HEAD` are delivered via git bundle in the agent store.
