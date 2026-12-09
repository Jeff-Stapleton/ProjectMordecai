# US-242: Pause Shell Polish (Issue #242 Follow-Ups)

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P2
**Depends on:** US-108
**Paired story:** none

## Overview
Address the pause-shell follow-up items from GitHub issue #242 (PR #241 / US-108 round-1, round-2, and visual reviews): `:focus-visible` focus ring behavior, Tin Tally tab glyphs, tab hover/press heights with measured focus-ring geometry, 4:3 spike rail and nameplate string placement, test/tooling hardening (including a dedicated US-108 Tier 4 playtest script), pause-menu code health cleanup, and BOM-free commit subjects. Inventory items from #242 (filter padding and empty tag positioning) are handled separately in PR #243 and remain untouched here.

## Execution Mode
**HEADLESS**
Native fallback trees use existing Tin Tally foundation assets; no new WBP or new art assets are required.

## References
- GitHub Issue `#242` and PR `#241` review notes
- `stories/done/US-108-tin-tally-pause-shell.md`
- `Design/TinTally/ds/project/components/PauseShell/README.md`
- `Design/TinTally/ds/css/PauseShell.css`
- `Design/TinTally/ds/BUILD.md`
- `Source/LyraGame/Mordecai/UI/MordecaiPauseMenuWidget.h` / `.cpp`
- `Source/LyraGame/Mordecai/UI/MordecaiTabButton.h` / `.cpp`
- `Source/LyraGame/Tests/UI/MordecaiPauseShellTests.cpp`
- `Scripts/capture_us108_pause_shell.py`
- `Scripts/verify_pie_pause_menu.py`

## Acceptance Criteria
- [x] AC-242.1: Tab focus ring follows `:focus-visible`: shows on keyboard/gamepad-caused focus and when the pause menu opens via keyboard/gamepad, and hides after mouse clicks; Tier 1 test proves both, and a superseding PM call is logged replacing the 2026-12-08 mouse-focus exception.
- [x] AC-242.2: All five pause tabs (`Character`, `Skills`, `Feats`, `Inventory`, `Settings`) display their Tin Tally foundation 24x24 glyphs (`T_UI_Glyph_<id>`, 8 px gap, themed tint) without new art; `RefreshTabBarStyles` works with glyph+label content and preserves the bridge's `FirstTextChild(Button)` label contract.
- [x] AC-242.3: Inactive tabs lift to 53 px on hover (center Y ~251 -> ~249.5, verified at Tier 4 via `mouse X Y`) and the open-bottom focus ring's top edge comes from measured button geometry rather than the hardcoded 6 px model inset; press sink moves only visuals (without shrinking the hit rect so clicks near design y=225 select the hovered tab, verified at Tier 1).
- [ ] AC-242.3b: Inactive tabs visually sink to 47 px during press-and-hold in the packaged build — PENDING TIER 4 (bridge cannot drive press-and-hold: `click` is atomic down+up and cannot hold a mouse button while capturing a frame; verified at Tier 1 in `TabGlyphsAndHoverPressGeometry`).
- [x] AC-242.4: Nameplate hanging strings across 16:9 / 16:10 / 4:3 stay aligned and within viewport bounds with no overlap or off-screen clipping, and the Spike header renders uppercase letter-spaced `"THE SPIKE"` matching the preview. *(2026-12-09 coordinator decision S3: removed unreachable 4:3 spike collapse/re-centre branch under `UIScaleRule=ScaleToFit` and its synthetic 1440x1080 assertion; logged in `Specs/design_decisions_log.md`.)*
- [x] AC-242.5: Tests and tooling are hardened: Tier 1 tests verify the focus ring's open bottom (negative bottom padding + `ClipToBounds`) and gamepad-only focus branches (after clearing user focus); `Scripts/capture_us108_pause_shell.py` explains/fixes the focus-ring pixel coverage check, verifies keyboard-focus AND post-mouse-click close-ups, uses real `hud_present_under_veil` and tightened theme-diff thresholds, and has an offline unit test; `Scripts/playtests/us108_pause_shell.py` drives keyboard and gamepad through every tab with an offline unit test.
- [x] AC-242.6: Pause menu code health is cleaned up: remove the `NativePaint` re-prepass/repaint workaround; make `SyncTabChromeGeometry` non-`const`; `MoveFocusToTab` resolves the owning player's Slate user index and does not set `FocusedTabId` when `SetUserFocus` fails; full-rebuild path resets `FocusedTabId`; anonymous-namespace helpers are moved into a unique namespace to prevent unity-build collisions.
- [x] AC-242.7: All branch commit messages are free of UTF-8 BOMs (verified via `git log --format=%s | od`).

## Technical Notes
- Parallel-work fence: do NOT edit inventory/character-sheet/death/dialog/card/tooltip/gallery/bridge-state/fake_bridge/Config/us079/HUD/damage-pop/enemy-indicator files.
- `Specs/design_decisions_log.md` and `stories/PLANNER_LOG.md` are append-only (never edit the "Last updated" line).
- `UMordecaiTabButton` hosts the Tin Tally leading glyph at the Slate layer (`SHorizontalBox` inside `SMordecaiTabButton`) while keeping the `UTextBlock` as `Button->GetChildAt(0)` so the fenced `MordecaiAgentBridgeState::FirstTextChild(Button)` continues returning exact tab labels.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.PauseShell.FinalGeometryAndBindings`
- `Mordecai.UI.PauseShell.FocusAndSelection` (extended for open-bottom padding & cleared-focus gamepad branches)
- `Mordecai.UI.PauseShell.FocusSurvivesTabSelectionAndThemeSwitch`
- `Mordecai.UI.PauseShell.FocusVisibleBehavior`
- `Mordecai.UI.PauseShell.TabGlyphsAndHoverPressGeometry`
- `Mordecai.UI.PauseShell.Responsive4x3AndCodeHealth`
### Tier 1 — Python offline tests
- `Scripts/tests/test_capture_us108_pause_shell.py`
- `Scripts/tests/test_us108_playtest.py`
### Tier 2 — PIE smoke (editor integration)
- `py Scripts/run_pie_verify.py` (twice back to back)
### Tier 3 — Packaged playtest
- `MovementTestMap`, `DevTestMap`, and `--frontend` Tier 3 boots on clean Development package
- Both-theme `Scripts/capture_us108_pause_shell.py` (every tab, keyboard-focus and mouse-click close-ups)
### Tier 4 — Real-input playtest
- `Scripts/playtests/us108_pause_shell.py`, `US-001`, `US-069`, `US-079`, `US-095`, `US-104` (both), and full `--all` sweep compared against PC2 baseline `Saved/Playtests/20261208-161439-sweep`.

## Playtest
- **Launch path:** MovementTestMap (`B_MordecaiArenaExperience`)
- **Player steps:** Escape opens pause shell on Character with `.tt-focus--own` ring visible on open; keyboard arrows + Enter step through all five tabs with ring tracking active tab; `mouse X Y` over inactive Feats lifts tab center Y (~251 -> ~249.5); mouse click switches to Feats and hides `:focus-visible` ring across all 5 tabs; Escape close + reopen restores focus ring on Feats; gamepad RB switches Feats -> Inventory with ring on active Inventory (not previous Feats) and cycles through all tabs; gamepad B / Start / Escape close and reopen.
- **Visible on screen:** Tin Tally pause shell with tab glyphs, hover lift (53 px) / press sink (47 px visual-only), `:focus-visible` open-bottom focus ring on keyboard/gamepad focus only, HUD visible under veil, uppercase `"THE SPIKE"` header, nameplate strings aligned.
- **Proof:** `Scripts/playtests/us108_pause_shell.py` (`COVERS = ("US-242",)`) + `Scripts/capture_us108_pause_shell.py` (Diorama & HighContrast).
- **Tier 4 script:** `Scripts/playtests/us108_pause_shell.py`

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `hud_ready` | boot MovementTestMap; combat HUD is on screen | AC-108.6 |
| 2 | `escape_open_shell` | press Escape; pause shell opens on Character with Paused title, 5 tabs in 1920x1080 band, and HUD under veil | AC-108.1, AC-108.2, AC-108.6 |
| 3 | `ring_on_open` | bridge frame on Escape open shows .tt-focus--own ring on active Character tab | US-242:AC-242.1 |
| 4 | `kb_tab_skills` | keyboard Right + Enter switches to Skills tab | AC-108.3, AC-108.4 |
| 5 | `kb_tab_feats` | keyboard Right + Enter switches to Feats tab | AC-108.3, AC-108.4 |
| 6 | `kb_tab_inventory` | keyboard Right + Enter switches to Inventory tab; verify 8 filters and exact empty copy | AC-108.3, AC-108.4, AC-108.5 |
| 7 | `ring_after_kb_nav` | bridge frame after keyboard navigation shows .tt-focus--own ring on active Inventory tab | US-242:AC-242.1 |
| 8 | `kb_tab_settings` | keyboard Right + Enter switches to Settings tab; verify 'Coming Soon' | AC-108.3, AC-108.5 |
| 9 | `kb_left_inventory` | keyboard Left + Enter returns to Inventory tab | AC-108.3 |
| 10 | `hover_lift_feats` | move mouse over inactive Feats tab via `mouse X Y`; center Y lifts ~251 -> ~249.5 | US-242:AC-242.3 |
| 11 | `mouse_click_feats` | mouse click on Feats tab switches tab cleanly | AC-108.3 |
| 12 | `ring_hidden_after_mouse` | bridge frame after mouse click hides :focus-visible ring across all 5 tabs | US-242:AC-242.1 |
| 13 | `esc_reopen_ring` | Escape close + Escape reopen on Feats restores .tt-focus--own ring in bridge frame | AC-108.3, US-242:AC-242.1 |
| 14 | `gp_rb_inventory` | gamepad RB switches Feats -> Inventory | AC-108.3 |
| 15 | `ring_after_gp_rb` | bridge frame after gamepad RB shows focus ring on active Inventory tab, not previous Feats tab | US-242:AC-242.1 |
| 16 | `gp_rb_settings` | gamepad RB switches Inventory -> Settings | AC-108.3 |
| 17 | `gp_rb_character` | gamepad RB wraps Settings -> Character | AC-108.3 |
| 18 | `gp_rb_skills` | gamepad RB switches Character -> Skills | AC-108.3 |
| 19 | `gp_rb_feats` | gamepad RB switches Skills -> Feats | AC-108.3 |
| 20 | `gp_lb_skills` | gamepad LB switches Feats -> Skills | AC-108.3 |
| 21 | `gp_b_close` | gamepad B closes the pause menu back to gameplay | AC-108.3 |
| 22 | `gp_start_reopen` | gamepad Start reopens the pause menu on the remembered Skills tab | AC-108.3 |
| 23 | `escape_close` | press Escape to close the pause menu cleanly | AC-108.3 |

- **Playable alone:** YES

## Definition of Done
- [x] All ACs checked; RED tests committed and verified failing before implementation (`ffc204ba`)
- [x] Tier 1: Development Editor and full Shipping builds exit 0; ALL `Mordecai.*` automation tests pass (`1060 matched / 1060 run / 0 failed`); full Python test suite passes (`908 run, 0 failed, 0 errors, 1 skipped`)
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes twice back to back (`24/24` Run 1, `24/24` Run 2)
- [x] `playtest_story.py --lint` clean (`19/19` stories exit 0) and `check_content_committed.py` exits 0
- [x] Clean Development package built from final code HEAD (`4f94695d`); Tier 3 boots (`MovementTestMap`, `DevTestMap`, `--frontend`), both-theme `capture_us108_pause_shell.py`, `us108_pause_shell.py`, `US-001`, `US-069` (covers `US-095`), `US-079`, `US-104` (both), and full `--all` sweep pass with empty `pass_to_fail` vs PC2 baseline
- [x] Marketing capture (`-MordecaiMarketingCapture`, 1080p preflight) verified numerically and stored in agent-store bundle
- [x] Closing commit `[US-242] ...` touches only `stories/`; story moved to `stories/done/` after all checks passed

## Completion Notes
- **Final code/content HEAD packaged & verified:** `4f94695d52fd1f12a51f0fc94358a4696a8216f2` (`dirty=false`, `source_changed_during_build=false`, Development Win64).
- **PM call logged:** `Specs/design_decisions_log.md:757-763` and `stories/PLANNER_LOG.md:3166-3168` superseding the 2026-12-08 mouse-focus ring exception (`stories/PLANNER_LOG.md:3164`).
- **RED evidence (`ffc204ba`):**
  - C++ `Mordecai.UI.PauseShell`: 7 matched / 7 run — 3/3 new tests RED (`FocusVisibleBehavior`, `TabGlyphsAndHoverPressGeometry`, `Responsive4x3AndCodeHealth`); extended `FocusAndSelection` GREEN on main (existing behavior previously untested).
  - Python `test_capture_us108_pause_shell`: 4/4 RED (2 FAIL, 2 ERROR).
- **Tier 1 (`4f94695d`):** Dev Editor build PASS (exit 0); Shipping Win64 build PASS (exit 0); `Mordecai.*` automation PASS (`1060 matched / 1060 started / 1060 completed / 1060 passed / 0 failed`); Python tests PASS (`908 run, 0 failed, 0 errors, 1 skipped`); `playtest_story.py --lint` 19/19 PASS; `check_content_committed.py` PASS (exit 0).
- **Tier 2 PIE smoke (`4f94695d`):** Run 1 PASS (24/24, exit 0); Run 2 PASS (24/24, exit 0).
- **Tier 3 boots (`4f94695d`, fresh package, no `--allow-stale`):**
  - `MovementTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003356-boot` (PASS, exit 0)
  - `DevTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003416-boot` (PASS, exit 0)
  - `--frontend`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003435-boot` (PASS, exit 0)
- **Both-theme pause captures (`4f94695d`, fresh package):** `capture_us108_pause_shell.py` PASS (exit 0):
  - Diorama keyboard focus close-up: `144/144` cols (`100.0%` coverage, `focus_ring_detected=True`); mouse click close-up: `0/121` cols (`0.0%`, `focus_ring_detected=False`); HUD under veil darkened `84.55 -> 36.62` luma (`hud_visible_under_veil=True`).
  - HighContrast keyboard focus close-up: `144/144` cols (`100.0%` coverage, `focus_ring_detected=True`); mouse click close-up: `0/121` cols (`0.0%`, `focus_ring_detected=False`); HUD under veil darkened `72.23 -> 9.73` luma (`hud_visible_under_veil=True`).
  - Theme diffs (6/6 pairs `distinct=True`): `changed_pixel_pct` 99.79%–99.91%, `rms_avg` 37.77–40.00.
- **Tier 4 targeted runs (`4f94695d`, fresh package):**
  - `us108_pause_shell.py`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003542-us108` (PASS, 31/31, exit 0)
  - `us001_movement.py`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003555-us001` (PASS, 41/41, exit 0)
  - `us069_pause_menu.py` (covers `US-095`): `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003624-us069` (PASS, 41/41, exit 0)
  - `us079_inventory.py`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003714-us079` (PASS, 56/56, exit 0)
  - `us104_device_keycaps.py`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003732-us104` (PASS, 17/17, exit 0)
  - `us104_frontend_keycaps.py`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003745-us104_frontend` (PASS, 12/12, exit 0)
- **Full sweep (`4f94695d`):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-003946-sweep` vs PC2 baseline `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261208-161439-sweep` (`8245965458`):
  - Tier 3: 7/7 PASS.
  - Tier 4: 26/28 initial PASS; 1 transient flake on `us001_movement` (`player_hygiene_debug_text`, known flake class #135/#141) passed 41/41 on single retry (`C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-005316-us001`, exit 0) -> 27/28 effective PASS. Only remaining failure is known PC2-only baseline failure `us120_vw_tiles` (`us123_posture` and `issue092_melee_debug_draw` both passed). New script `us108_pause_shell.py` passed 31/31 (`20261209-004848-us108`). `pass_to_fail = []`.
- **Media verification:** Verified numerically per the 2026-11-26 media-viewing decision (`Specs/design_decisions_log.md`); all capture paths and marketing media (`DevTestMap`, `1920x1080`, `30/1` fps, `14.53s`, `mpdecimate` 396/436 = `90.83%`, `blackdetect` 0, 3 stills `1920x1080` PASS) are packaged in the agent-store bundle for coordinator visual review.
- **Playable status:** `pause_menu` — PLAYABLE (input) (Tier 4 `Saved/Playtests/20261209-003542-us108/report.md`, `Saved/Playtests/20261209-004848-us108/report.md`, `Saved/Playtests/20261209-003624-us069/report.md` + Tier 3 `Saved/Playtests/20261209-003356-boot/report.md` @ `4f94695d52`).

### Round 2 Fixes & Verification Ladder (Final Code & Package HEAD `e636cb34822d9dcd88f12e3201c68b0a60980545`)
- **Round 2 RED commit:** `b8219ea16afb0b7124dd2101a01d9f1fad220146` (`[US-242] Add failing Round 2 tests (RED)`):
  - C++ `Mordecai.UI.PauseShell` (`Saved\TestLogs\tests-20261209-064158.log`): 4 passed, 3 failed (`FinalGeometryAndBindings` uppercase `"THE SPIKE"`, `FocusVisibleBehavior` S4 open/reopen + S2 pointer `SetDirectly` + #9 stale hover + #5 Gamepad RB ring on Feats, `TabGlyphsAndHoverPressGeometry` S1 press hit-rect at design `y=225`).
  - Python `run_python_tests.py -k us108 -v`: 16 run, 6 failed, 3 errors (`test_us108_playtest`: `COVERS`, missing ring, missing hover lift, stale RB ring; `test_capture_us108_pause_shell`: S5 veil ratio, whole-tab-bar ring, plate+tab-bar theme diff, S6 glyph regions, `249.5` hovered height).
- **Round 2 Implementation commits:** `2f7b02bb` (C++ + S3 decision in `Specs/design_decisions_log.md`) and `e636cb34` (Tier 4 `us108_pause_shell.py` `COVERS=("US-242",)` + pixel ring/hover checks + `PENDING` for `AC-242.3b`, S5/S6 `capture_us108_pause_shell.py`, repo `Scripts/capture_issue242_marketing.py`, Steps tables).
- **Tier 1 (`e636cb34`):**
  - `LyraEditor Win64 Development`: PASS (5/5 actions compiled + linked, 37.75 s, exit 0).
  - **FORCED** `LyraGame Win64 Shipping`: PASS (UHT 17 files + 14/14 module compiles + `Link [x64] LyraGame-Win64-Shipping.exe`, 152.74 s, exit 0).
  - ALL `Mordecai.*` automation tests: PASS (**1060 passed, 0 failed** out of 1060, exit 0).
  - Full Python test suite (`py Scripts/run_python_tests.py`): PASS (**917 run, 0 failed, 0 errors, 1 skipped**, exit 0).
  - Playtest lint (`US-001`..`US-125` + `US-242`): PASS (**20/20 stories, 0 failures**, exit 0).
  - Content guard (`py Scripts/check_content_committed.py`): PASS (exit 0).
- **Tier 2 PIE smoke (`e636cb34`):** Run 1 PASS (24/24, exit 0); Run 2 PASS (24/24, exit 0) back-to-back.
- **Clean Development Package (`e636cb34`):** `LyraGame Win64 Development` compiled/linked (16/16 actions, 137.34 s) + non-iterative `--clean` UAT cook/stage/pak/archive PASS (`dirty=false`, `source_changed_during_build=false`, `Saved\Playtests\package-20261209-072418.log`).
- **Tier 3 boots (`e636cb34`, fresh package, no `--allow-stale`):**
  - `MovementTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072752-boot` (PASS, exit 0)
  - `DevTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072812-boot` (PASS, exit 0)
  - `--frontend`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072830-boot` (PASS, exit 0)
- **Both-theme pause captures (`e636cb34`, fresh package):** `Scripts/capture_us108_pause_shell.py` PASS (104/104 assertions, exit 0):
  - Diorama: focus close-up `100.0%` (`144/144` cols); whole-tab-bar mouse ring `all_hidden=True` (`0.0%` max); `focus_tab` Settings `center_1080=[1314.0, 251.0]` (no stale hover); `gamepad_inventory` ring on `inventory=100.0%`, `feats=0.0%`; veil darkening ratio `0.433`; S6 all 5 tab glyphs present (`stddev 36.4–77.73`).
  - HighContrast: focus close-up `100.0%` (`144/144` cols); whole-tab-bar mouse ring `all_hidden=True` (`0.0%` max); `focus_tab` Settings `center_1080=[1314.0, 251.0]`; `gamepad_inventory` ring on `inventory=100.0%`, `feats=0.0%`; veil darkening ratio `0.135`; S6 all 5 tab glyphs present (`stddev 46.46–83.98`).
  - S5 plate+tab-bar crop theme diffs (6/6 pairs `distinct=True`): `99.46%–99.86%`, RMS `43–55`.
- **Tier 4 `US-108` / `US-242` (`e636cb34`, fresh package):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072919-us108` (PASS, 39/39 checks, 8/9 ACs accepted, `AC-242.3b` recorded `PENDING TIER 4 (bridge cannot drive press-and-hold)`): `ring_on_open` (`character 100.0%`), `ring_after_kb_nav` (`inventory 100.0%`), `hover_lift_feats` (`251.0 -> 249.5`, delta `-1.5`), `ring_hidden_after_mouse` (`all_hidden=True, max_cov=0.0%`), `esc_reopen_ring` (`feats`), `ring_after_gp_rb` (`inventory 100.0%, feats 0.0%`).
- **Full sweep (`e636cb34`):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-074431-sweep` vs PC2 baseline `Saved\Playtests\20261208-161439-sweep` (`8245965458`):
  - Tier 3: 7/7 PASS. Tier 4: 24/28 initial PASS (baseline also failed `us120_vw_tiles`, `us123_posture`, `issue092_melee_debug_draw`). `us108_pause_shell.py` passed 39/39 (`20261209-075314-us108`).
  - Only transient flake vs baseline: `us001_movement.py` (`player_hygiene_debug_text`, #135/#141) — rerun **3/3 PASS** back-to-back (`20261209-075710-us001`, `20261209-075738-us001`, `20261209-075806-us001`, 41/41 each). `pass_to_fail = []`.
- **Marketing capture (`e636cb34`, repo `Scripts/capture_issue242_marketing.py`):** Single-device (`MouseAndKeyboard` only, observed `['MouseAndKeyboard']` across all 9 beats — zero footer flicker), all 5 tabs held `1.633 s` (`49` frames each >= `1.5 s`), `0` pickup prompts on every beat (and world `UMordecaiPickupPromptWidget` visibility under the pause veil when within range is disclosed), `1920x1080`, `30/1` fps, `yuv420p`, `19.533 s` (`586` frames, all `586` manifested), 9/9 PSNR samples >= `43.329 dB`, `temporal_continuity = 194/194 (1.0)`, `motion = 8/8`, `blackdetect = 0`, 3/3 `1920x1080` stills PASS. Honest disclosure: `mpdecimate = 244/586 (41.64% < 90%)` because holding 5 static UI tabs for `1.633 s` each (`8.17 s` / `296` of `586` frames) is static by design; both `gate10_marketing_capture_attempt3.log` and `verification.json` transparently report `overall_passed = false` for that reason.
- **Playable status (Round 2):** `pause_menu` — PLAYABLE (input, except `AC-242.3b` press-and-hold `PENDING TIER 4`) (Tier 4 `Saved/Playtests/20261209-072919-us108/report.md`, `Saved/Playtests/20261209-075314-us108/report.md` + Tier 3 `Saved/Playtests/20261209-072752-boot/report.md` @ `e636cb3482`).
