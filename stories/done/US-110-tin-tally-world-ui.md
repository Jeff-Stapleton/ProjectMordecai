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
- [ ] Pushed to remote — blocked on PC2 GitHub credentials (`gh auth status` unauthenticated); Round 4 commits `8fcdcc78..HEAD` delivered via verified git bundle `bundles/us110r4.bundle` in agent store; story moved to `stories/done/` after all local checks and gates passed

## Completion Notes
### PM Calls (2026-12-08 & 2026-12-09)
1. **PickupLabel far threshold:** Use the design card's example value (`1400.0f` cm) named as a single constant (`PickupLabelFarThresholdCm`) so it can be tuned later (`Source/LyraGame/Mordecai/UI/MordecaiPickupLabelWidget.h`).
2. **Physical damage glyph:** Physical damage glyph stays absent (D15).
3. **HEADLESS scope & art:** Code-only, no designer WBP, only existing cooked Tin Tally foundation assets, no new art.
4. **Marketing suppression & critical brackets (`Specs/design_decisions_log.md`, 2026-12-09 + Round 4 correction):** Under `-MordecaiMarketingCapture`, enemy tags (`UMordecaiEnemyIndicatorWidget`) and pickup/world text labels (`UMordecaiPickupLabelWidget` / `NameTag`) are suppressed, while Tin Tally damage pops (`UMordecaiDamagePopWidget`) are NOT suppressed so HUD-on marketing footage retains live combat feedback; `UMordecaiEnemyIndicatorWidget::CriticalBrackets` appears only during the `State_PostureBroken` / `State_KnockedDown` vulnerable riposte window.

### Verification Evidence — Round 4 (Final Code & Packaged Commit: `40d6c6f8ccf7712b385a824a038148d726537b23`)
- **Round 4 RED Commit:** `7901385a` (`[US-110] Add round 4 RED tests for sequence_id, HUD warning hygiene, visual conformance, gallery hardening, and us123 yellow stamina`) — RED logs archived under `us110r4-40d6c6f8/red/` (`red_cpp.log` 0/11 passed, 11 RED failures; `red_python.log` 64 tests, 6 RED failures).
- **Round 4 Implementation Commits:**
  - `005c624d` — additive per-pop `sequence_id` in `UMordecaiDamagePopWidget` / `MordecaiAgentBridgeState.cpp` / `Specs/agent_bridge_v1.md` / `us110_world_labels_combat.py`; append-only PM decision correction in `Specs/design_decisions_log.md` (line 767); `DurationOfErrorsAndWarningsOnHUD=0` in `Config/DefaultEngine.ini:21` eliminating `us001` yellow HUD warning text; finer per-scene/per-column localized gallery regions + short-capture fail + negative fixtures in `Scripts/tin_tally_gallery.py`; continuous fade shadow alpha scaling in `MordecaiDamagePopWidget::SetFadeAlpha`; Yellow stamina re-pin in `us123_posture.py`.
  - `c386576f` — visual conformance: swallowtail notched miniboss ribbon tails, diagonal posture hatching, pill `StateChip` without yellow gauge rim, cream pill `RiposteTag` with ink outline (`MordecaiEnemyIndicatorWidget.cpp`); cream far-badge frame with no bracket slivers, compact rarity chip with centered tally strokes, concentric ring pin head, removed dark bottom band on focused card (`MordecaiPickupLabelWidget.cpp`); procedural 12-point crit starburst behind `"N!"` pops (`MordecaiDamagePopWidget.cpp`); rounded DamageNumber gallery tiles and cream pill Riposte (`MordecaiTinTallyGallerySubsystem.cpp`).
  - `414ec273` — in-engine marketing media capture pipeline (`Scripts/capture_us110_marketing.py` + `Scripts/tests/test_capture_us110_marketing.py`).
  - `b4ccbc33` — fix `Mordecai.UI.DamageNumber.CritStarburstAndRoundedGalleryTiles` to inspect `UImage` pattern widgets after fixture selection.
  - `40d6c6f8` — raise `us123_posture.py` pre-parry Yellow stamina re-pin threshold (`< 60.0` + post-parry Yellow recovery wait) and keep smooth camera/character motion in `clip_02_combat_damage_pops.mp4`.
- **Fast Gates & Builds (`40d6c6f8`):**
  - Git LFS: 0 pointers. `py Scripts/check_content_committed.py`: PASS (exit 0). `py Scripts/sync_cursor_config.py --check`: in sync (exit 0). `py Scripts/playtest_story.py US-110 --lint`: PASS (`0 problems`, exit 0).
  - `LyraEditor Win64 Development`: PASS (exit 0). `LyraGame Win64 Shipping`: PASS (exit 0).
- **Tier 1 C++ Automation & Python Tooling (`40d6c6f8`):**
  - Full `Mordecai.*` Tier 1 C++ suite: `1085 passed, 0 failed out of 1085`, EXIT 0.
  - Full Python tooling suite (`py Scripts/run_python_tests.py`): `928 run, 0 failed, 0 errors, 4 skipped`, EXIT 0.
- **Tier 2 PIE Smoke (`40d6c6f8`):**
  - Run 1: `24/24 PASS`, EXIT 0. Run 2 (`--no-launch`): `24/24 PASS`, EXIT 0. Editor closed afterwards.
- **Fresh Clean Package (`40d6c6f8`):**
  - `PackagedBuilds/Playtest/build_info.json`: `commit: 40d6c6f8ccf7712b385a824a038148d726537b23`, `dirty: false`, `source_changed_during_build: false`, `built_at: 2026-12-09T21:02:32-08:00`, EXIT 0.
- **Hardened Full-Card Both-Theme Gallery (`40d6c6f8`, finer per-scene/per-column regions at 0.28, `specband` at 0.20, short-capture fail, zero lowered thresholds):**
  - **6/6 PASS:**
    - `EnemyTag / diorama`: `edge=0.499`, `text=0.381`, 10 localized regions (`min_non_sb=0.458`, `min_edge=0.226`, `specband=0.458`).
    - `EnemyTag / high-contrast`: `edge=0.503`, `text=0.355`, 10 localized regions (`min_non_sb=0.459`, `min_edge=0.228`, `specband=0.434`).
    - `DamageNumber / diorama`: `edge=0.542`, `text=0.327`, 11 localized regions (`min_non_sb=0.438`, `min_edge=0.283`, `specband=0.250`; 2,890 gold starburst pixels verified numerically across the 3 crit bursts).
    - `DamageNumber / high-contrast`: `edge=0.538`, `text=0.312`, 11 localized regions (`min_non_sb=0.431`, `min_edge=0.296`, `specband=0.226`).
    - `PickupLabel / diorama`: `edge=0.485`, `text=0.337`, 11 localized regions (`min_non_sb=0.492`, `min_edge=0.275`, `specband=0.464`).
    - `PickupLabel / high-contrast`: `edge=0.478`, `text=0.356`, 11 localized regions (`min_non_sb=0.499`, `min_edge=0.285`, `specband=0.439`).
- **Marketing Label Proof & In-Engine Marketing Media (`40d6c6f8`, `-MordecaiMarketingCapture` 1920x1080):**
  - `40d6c6f8-label-proof.json`: `passed: true`, 1920x1080 preflight PASS, enemy tags & pickup text labels suppressed while damage pops remain visible (`Refs #219`, no close keyword).
  - `us110r4-40d6c6f8/marketing/manifest.md` & `content-check.json`: **4 verified 1920x1080 stills** (`still_01_arena_overview.png` stddev `52.08`, `still_02_arena_skirmish.png` stddev `57.73`, `still_03_combat_damage_pop.png` stddev `40.00`, `still_04_combat_combo_finisher.png` stddev `40.42`; all `debug_green=0`, `debug_yellow=0`, `PASS=True`) and **2 verified 1920x1080 30 fps H.264 `yuv420p` clips** (`clip_01_arena_skirmish.mp4` `8.133s`, `244` frames, `unique_fps=29.877`, `moving_ratio=1.0`; `clip_02_combat_damage_pops.mp4` `8.133s`, `244` frames, `unique_fps=29.754`, `moving_ratio=1.0`; both `lock_screen_static_rejected=True`, `PASS=True`).
- **Tier 3 & Tier 4 US-110 (`40d6c6f8`, never `--allow-stale`; PNGs verified numerically per 2026-11-26 media-viewing decision):**
  - `py Scripts/playtest_story.py US-110`: `Saved/Playtests/20261209-211349-story-us110/summary.md` — **PASS (exit 0)**.
  - Tier 3 boots: CombatTestMap (`Saved/Playtests/20261209-211349-boot`: `engine_loading.png` 1280x720 mean 28.1/std 18.2; `engine_01..03.png` mean 155.9/std 32.9..33.0), DevTestMap (`Saved/Playtests/20261209-211407-boot`: `engine_01..03.png` mean 76.3..150.2/std 29.8..63.5), FrontEnd (`Saved/Playtests/20261209-211534-boot`: `engine_01..03.png` mean 103.2..104.1/std 60.6..60.9) — ALL PASS.
  - Tier 4 `us110_world_labels_combat.py` (gated on unseen positive `sequence_id`): `Saved/Playtests/20261209-211424-us110combat` — **25/25 PASS (3/3 ACs accepted)** (`bridge_01..07.png` 1280x720 mean 153.2..155.3, std 33.7..36.4).
  - Tier 4 `us110_world_labels_pickups.py`: `Saved/Playtests/20261209-211519-us110pickups` — **15/15 PASS (2/2 ACs accepted)** (`bridge_01..03.png` 1280x720 mean 146.3..150.3, std 61.1..63.0).
- **Full Sweep (`40d6c6f8`) vs Baseline `20261208-161439`:**
  - `Saved/Playtests/20261209-211559-sweep/summary.md`: **7/7 Tier 3 boots PASS**, **28/29 Tier 4 scripts PASS** (including `us001_movement.py` 41/41 PASS with `0 yellow / 0 cyan` on `player_hygiene_debug_text`, `us110_world_labels_combat.py` 25/25 PASS, `us110_world_labels_pickups.py` 15/15 PASS, `us123_posture.py` 17/17 PASS). Only non-zero script is `us120_vw_tiles.py` (exit 2 INFRA: missing untracked `Saved/Playtests/us120-vw-import-report.json`, same 2 pre-existing failing checks `cliff_walk_blocked` and `deep_bank_blocks` as baseline `20261208-161439`).
  - Comparison result: `script_pass_to_fail: []`, `check_pass_to_fail: []`.

### Historical Verification Evidence — Round 3 (`2a7511aa9d22688e73e7ea1ff4c11f3f3f661e93`)
- **Round 3 RED Commit:** `5998a883` (`[US-110] Round 3 RED tests for Tier 4 integrity, bridge actor attribution, visual conformance, and full-card gallery`):
  - Python RED verified prior to fixes: stale pop rejection, `TestDummy` actor-attributed kill/revive without fake `"texts": ["TestDummy"]`, strict crit (`crit_delta > 0`, `<delta>!`) and post-input parry/posture-break checks, Fireball exact HP delta, heal HP rise, `test_pickups_script_fails_when_nametag_absent` genuinely failing before implementation, and full-card gallery region/probe assertions.
  - C++ RED verified prior to fixes: `Mordecai.Playtest.AgentBridge.State.EnemyIndicatorReportsBoundActor`, `Mordecai.UI.PickupLabel.VisualConformanceChipOrderAndFont`, `Mordecai.UI.EnemyTag.VisualConformancePillRibbonTrailAndBrackets`, `Mordecai.UI.DamageNumber.FadeNoGreyShadowAndCapsuleHeight`, `Mordecai.UI.DamageNumber.ClampAllEnemiesLoopNotOwnTargetOnly`, `Mordecai.UI.DamageNumber.TargetAlternatingSidePrunesDestroyedTargets`.
- **Round 3 Implementation Commits:** `40be45ba` (Tier 4 integrity, bridge `actor` attribution, committed `Scripts/verify_marketing_labels.py`), `a7277229` (visual conformance for `PickupLabel`/`EnemyTag`/`DamageNumber`, full-card gallery regions & Plate probe fix, `Specs/design_decisions_log.md` append, SHOULD-FIX items), `e1326916` (`DamageNumber` SpecBand alignment + expired pop pool slot eviction during Tier 4 polling), `2a7511aa` (`build_info` lookup & `TestDummy` coordinates in `Scripts/verify_marketing_labels.py`).
- **Fast Gates & Tier 1 (Final Code Commit `2a7511aa`):**
  - Git LFS pointer check: 0 pointers. `py Scripts/check_content_committed.py`: PASS (exit 0). `py Scripts/playtest_story.py US-110 --lint`: PASS (`0 problems`, exit 0). `git status --short`: clean.
  - Forced `LyraEditor Win64 Development` build (`[1/3] Compile Module.LyraGame.8.cpp`, `[2/3] Link UnrealEditor-LyraGame.lib`, `[3/3] Link UnrealEditor-LyraGame.dll`): Result: Succeeded (exit 0).
  - Forced `LyraGame Win64 Shipping` build (`[1/3] Compile Module.LyraGame.8.cpp`, `[2/3] Link LyraGame-Win64-Shipping.exe`): Result: Succeeded (exit 0).
  - Full `Mordecai.*` Tier 1 C++ automation suite: `1074 passed, 0 failed out of 1074 test(s)`, EXIT 0.
  - Full Python tooling suite (`py Scripts/run_python_tests.py`): `914 run, 0 failed, 0 errors, 4 skipped`, EXIT 0.
- **Tier 2 PIE Smoke (`2a7511aa`):**
  - Run 1: `24/24 PASS`, EXIT 0. Run 2 (`--no-launch`): `24/24 PASS`, EXIT 0. Editor closed afterwards.
- **Packaged Build (`2a7511aa`):** Clean Development package (`commit: 2a7511aa9d22688e73e7ea1ff4c11f3f3f661e93`, `dirty: false`, `source_changed_during_build: false`, `built_at: 2026-12-09T13:48:30-08:00`, UAT log `Saved/Playtests/package-20261209-134444.log`), EXIT 0.
- **Full-Card Both-Theme Gallery Reference Checks (`2a7511aa`, default thresholds, ZERO lowered thresholds, NO fake Plate cutouts):**
  - **6/6 PASS** across full card heights (`EnemyTag` `960x1266` 2-slice, Plate probe `(12, 315)`; `DamageNumber` `960x1586` 2-slice, Plate probe `(12, 12)`; `PickupLabel` `960x1124` 2-slice, Plate probe `(12, 325)`):
    - `EnemyTag / diorama`: IoU `0.998`, edge_grid `0.503` (min 0.28), text_row `0.376` (min 0.15); localized regions `tiers_top` `0.653`, `tiers_mid` `0.576`, `states_and_far` `0.541`, `specband` `0.458` — ALL PASS.
    - `EnemyTag / high-contrast`: IoU `0.998`, edge_grid `0.507`, text_row `0.350`; localized regions `tiers_top` `0.657`, `tiers_mid` `0.581`, `states_and_far` `0.543`, `specband` `0.434` — ALL PASS.
    - `DamageNumber / diorama`: IoU `0.827`, edge_grid `0.543`, text_row `0.329`; localized regions `in_context` `0.573`, `every_type` `0.484`, `modifiers` `0.546`, `specband` `0.250` — ALL PASS.
    - `DamageNumber / high-contrast`: IoU `0.772`, edge_grid `0.537`, text_row `0.313`; localized regions `in_context` `0.571`, `every_type` `0.462`, `modifiers` `0.536`, `specband` `0.226` — ALL PASS.
    - `PickupLabel / diorama`: IoU `0.996`, edge_grid `0.477`, text_row `0.343`; localized regions `light_floor` `0.638`, `night_floor` `0.489`, `far_rarity_ramp` `0.575`, `specband` `0.464` — ALL PASS.
    - `PickupLabel / high-contrast`: IoU `0.998`, edge_grid `0.472`, text_row `0.338`; localized regions `light_floor` `0.641`, `night_floor` `0.518`, `far_rarity_ramp` `0.579`, `specband` `0.439` — ALL PASS.
- **Committed Marketing Capture Label Suppression Proof (`2a7511aa`, `Scripts/verify_marketing_labels.py` calling `capture_us090_marketing._label_proof`):**
  - Artifact `2a7511aa-label-proof.json` (`allow_stale: false`, 1920x1080 DPI preflight PASS, `CombatTestMap` with `-MordecaiMarketingCapture`): `before_hit.passed: true`, `after_hit.passed: true`, `dummy_hp_before: 200.0`, `dummy_hp_after: 180.0`, `dummy_hp_delta: 20`, `enemy_indicator_widgets: []`, `text_label_violations: []`, `actor_widget_violations: []`, `marketing_presentation_clean: true`, visible hit pop text `"20"`.
  - `Refs #219` (unclaimed; no close keyword next to `#219`).
- **Tier 3 Packaged Boots (`2a7511aa`, never `--allow-stale`; PNGs verified numerically per 2026-11-26 media-viewing decision):**
  - CombatTestMap: `Saved/Playtests/20261209-135606-boot` — PASS (`engine_loading.png` 1280x720 mean 28.1/std 18.2; `engine_01..03.png` 1280x720 mean 155.7..155.9/std 33.1..33.4).
  - DevTestMap: `Saved/Playtests/20261209-135624-boot` — PASS (`engine_loading.png` 1280x720 mean 28.1/std 18.2; `engine_01..03.png` 1280x720 mean 76.0..149.5/std 30.3..63.1).
  - MovementTestMap: `Saved/Playtests/20261209-135530-boot` — PASS (`engine_loading.png` 1280x720 mean 28.1/std 18.2; `engine_01..03.png` 1280x720 mean 155.6..155.8/std 32.3..32.7).
  - FrontEnd (`--frontend`): `Saved/Playtests/20261209-135548-boot` — PASS (`engine_loading.png` 1280x720 mean 28.1/std 18.2; `engine_01..03.png` 1280x720 mean 103.5..104.2/std 61.3..61.8).
- **Tier 4 Story Playtests (`2a7511aa`):**
  - `py Scripts/playtest_story.py US-110`: `Saved/Playtests/20261209-135606-story-us110/summary.md` — **PASS (exit 0)**.
  - `us110_world_labels_combat.py` (CombatTestMap: damage/gamepad/fireball/blocked steps gate on HP delta + newly appearing `MordecaiDamagePopWidget` text; heal step gates on HP rise + `+<gain>` pop; crit step gates on post-parry `Parried`/`PostureBroken` transition + `crit_delta > 0` + `<delta>!` pop; kill/revive steps gate on actor-attributed `EnemyIndicator` widgets): `Saved/Playtests/20261209-135641-us110combat` — **25/25 PASS (3/3 ACs accepted)** (`bridge_01..07.png` all 1280x720 non-uniform, mean 153.2..155.1, stddev 34.1..36.8).
  - `us110_world_labels_pickups.py` (DevTestMap: screen-space `NameTag` `facing:null`/`upright:null`, `Unidentified Purple Amulet`, `focused` state + prompt match, Gamepad X + Keyboard F collect): `Saved/Playtests/20261209-135736-us110pickups` — **15/15 PASS (2/2 ACs accepted)** (`bridge_01..03.png` all 1280x720 non-uniform, mean 146.3..149.9, stddev 60.6..63.0).
- **Item #9 (`us123_posture` 18 vs 24 investigation) & Full Sweep Comparison (`2a7511aa` vs PC2 Baseline `20261208-161439-sweep` at `main` `82459654`):**
  - **Pre-existing `us123_posture` root cause proven on `main` `82459654`:** `Saved/Playtests/20261208-162528-us123/report.json` on `main` failed with the identical `damage 18, expected 24; ratio 1.125, expected 1.5` because `us123_posture.py` pins Yellow stamina in `_setup()`, drains through L1 + two LT+RT parries into Red stamina (`<33`, `Mordecai.Stamina.Tier.Red`, stamina `22.407`), and swings in `_staggered_hit()` without re-pinning Yellow (`16 * 0.75 * 1.5 = 18.0`). Not caused by US-110; `us123_posture.py` PASSED 2/2 times in both `2a7511aa` sweeps.
  - **Full sweeps at `2a7511aa`:** Run 1 `Saved/Playtests/20261209-140325-sweep` and Run 2 `Saved/Playtests/20261209-151623-sweep` both achieved `7/7` Tier 3 boots PASS and `26/29` Tier 4 PASS (both US-110 scripts PASS, `us123_posture` PASS 2/2, all combat/inventory/HUD/pause scripts PASS; same 2 pre-existing baseline failures `issue092_melee_debug_draw` and `us120_vw_tiles`).
  - **Pre-existing `us001_movement.py` `player_hygiene_debug_text` timing finding:** In both sweeps (`20261209-140526-us001`, `20261209-151825-us001`) and standalone re-run `20261209-153539-us001`, `bridge_02.png` caught 727–733 yellow pixels at bbox `(41,102,383,114)` (`bridge_01.png` and `bridge_03..05.png`: 0 yellow) whenever I/O delay after `bridge_01.png` pushed `bridge_02.png` past `frame 237` (`LoadingScreenHide + ~0.88s`, `Encountered a new graphics PSO: 863310323`), whereas standalone run `20261209-141748-us001` captured `bridge_02.png` before `frame 237` and passed `41/41` (`0 yellow/0 cyan`). Baseline `main` `82459654` (`Saved/Playtests/20261208-161659-us001/game.log`) logs the exact same `PSO 863310323` at `frame 237` (`+0.947s`), proving it is pre-existing on `main` and unrelated to US-110.

### Historical Verification Evidence — Round 2 (`6993dc579f27499903de5cfab991a66f72bf341b`)
- Superseded by Round 3 (`2a7511aa`). Round 2 RED commits: `c6d3b188`, `e0cc854b`, `83960e76`, `2f23d2fd`; Round 2 implementation commits: `7a48c5ff`, `7fb12021`, `6993dc57`.

### Limitations & Deferred Follow-Ups
- **Reduce Motion (`DamageNumber`):** Deferred — no global accessibility `Reduce Motion` toggle exists in settings yet.
- **Issue `#219` (`Refs #219`):** Unclaimed in this PR (no close keyword); live `-MordecaiMarketingCapture` verification via `Scripts/verify_marketing_labels.py` and `Scripts/capture_us110_marketing.py` confirmed enemy tags and pickup text labels are suppressed while Tin Tally damage pops remain visible per the PM decision (`Specs/design_decisions_log.md:767`).
- **PC2 GitHub push:** PC2 has no stored GitHub credentials (`gh auth status` unauthenticated); Round 4 commits `8fcdcc78..HEAD` are delivered via verified git bundle `bundles/us110r4.bundle` in the agent store.
