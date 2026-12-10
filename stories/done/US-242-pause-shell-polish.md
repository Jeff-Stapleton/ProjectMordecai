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
- [ ] AC-242.3b: Inactive tabs visually sink to 47 px during press-and-hold in the packaged build — PENDING TIER 4 (bridge cannot drive: gap B2, `Specs/agent_playtest_plan_v1.md:560` — mouse button hold/release while capturing a frame is not exposed by the bridge; verified at Tier 1 in `TabGlyphsAndHoverPressGeometry`, `Source/LyraGame/Tests/UI/MordecaiPauseShellTests.cpp:1706`).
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
- [x] All ACs checked (except `AC-242.3b` recorded `PENDING TIER 4` on gap B2, `Specs/agent_playtest_plan_v1.md:560`); RED tests committed and verified failing before implementation (Round 1 `ffc204ba`, Round 2 `b8219ea1`, Round 3 `387d37c0` + `3e48df8e`, Round 4 `c099c355` — see Round 5 RED honesty note below, Round 5 `b5b9f08d` run at committed RED HEAD)
- [x] Tier 1: Development Editor (full target, `-NoEngineChanges`, no `-Module=`) and Shipping (`-NoEngineChanges`) builds exit 0; ALL `Mordecai.*` automation tests pass (`1060 matched / 1060 run / 0 failed`); full Python test suite passes with `ffmpeg` 9.0.2 on `PATH` (`938 run, 0 failed, 0 errors, 1 skipped` at Round 5 final HEAD — all 3 `ffmpeg` media tests including static-frame rejecter ran and passed)
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes twice back to back (`24/24` Run 1, `24/24` Run 2)
- [x] `playtest_story.py --lint` clean (`20/20` stories including `US-091`, `US-120`, and `US-242` exit 0 via committed `Scripts/playtest_story.py <STORY> --lint`) and `check_content_committed.py` exits 0
- [x] Clean Development package built via committed `Scripts/package_playtest.py --clean --no-engine-changes` from acceptance code HEAD (`2f3ab04e`; Round 5 is Scripts/tests/docs only with empty `git diff --stat 2f3ab04e..e2028445 -- Source Config Content Plugins`); Tier 3 boots (`MovementTestMap`, `DevTestMap`, `--frontend`), both-theme `capture_us108_pause_shell.py` (`104/104` unconditional assertions), and `us108_pause_shell.py` (`39/39`) pass; full `--all` sweep (`7/7` Tier 3, `25/28` Tier 4; deterministic failures match baseline `us120_vw_tiles` and `issue092_melee_debug_draw`, `us123_posture` `fail_to_pass`, plus pre-existing on-main `us001_movement` `733`-yellow-pixel `LogTemp` warning tracked in open PR #245 (not yet merged))
- [x] Marketing capture (`-MordecaiMarketingCapture`, 1080p preflight) passes all gates honestly (`overall_passed=true`, `mpdecimate_non_hold=217/218=99.54%`, `open_space=9/9` inside `±820`, `still_01_has_hit1_label=true`) with corrected manifest text stored in agent-store bundle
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
- **Media verification:** Verified numerically per the 2026-11-26 media-viewing decision (`Specs/design_decisions_log.md`); Round 1 marketing media (`DevTestMap`, `1920x1080`, `30/1` fps, `14.53s`, `mpdecimate` 396/436 = `90.83%`, `blackdetect` 0, 3 stills `1920x1080` PASS) came from the earlier multi-device take with brief tab views and is superseded by the single-device `>= 1.5 s`-per-tab hold capture below (where intentional static menu holds lower full-clip `mpdecimate`; Round 1's `90.83%` does not apply to the single-device hold clip).
- **Playable status:** `pause_menu` — PLAYABLE (input) (Tier 4 `Saved/Playtests/20261209-003542-us108/report.md`, `Saved/Playtests/20261209-004848-us108/report.md`, `Saved/Playtests/20261209-003624-us069/report.md` + Tier 3 `Saved/Playtests/20261209-003356-boot/report.md` @ `4f94695d52`).

### Round 2 Fixes & Verification Ladder (Code & Package HEAD `e636cb34822d9dcd88f12e3201c68b0a60980545`)
- **Round 2 RED commit:** `b8219ea16afb0b7124dd2101a01d9f1fad220146` (`[US-242] Add failing Round 2 tests (RED)`):
  - C++ `Mordecai.UI.PauseShell` (`Saved\TestLogs\tests-20261209-064158.log`): 4 passed, 3 failed (`FinalGeometryAndBindings` uppercase `"THE SPIKE"`, `FocusVisibleBehavior` S4 open/reopen at `:1374` + S2 pointer `SetDirectly` + item 9 stale hover + item 5 Gamepad RB ring on Feats, `TabGlyphsAndHoverPressGeometry` S1 press hit-rect at `:1706`).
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
- **Clean Development Package (`e636cb34`, superseded by Round 3):** Compiled `LyraGame Win64 Development` (16/16 actions, 137.34 s) and ran non-iterative `--clean` UAT cook/stage/pak/archive via an uncommitted `%TEMP%\issue242_helpers\package_playtest_pc2.py` helper using `RunUAT -nobuild` (`Saved\Playtests\package-20261209-072418.log`); superseded in Round 3 by the committed `Scripts/package_playtest.py --clean --no-engine-changes`.
- **Tier 3 boots (`e636cb34`, fresh package, no `--allow-stale`):**
  - `MovementTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072752-boot` (PASS, exit 0)
  - `DevTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072812-boot` (PASS, exit 0)
  - `--frontend`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072830-boot` (PASS, exit 0)
- **Both-theme pause captures (`e636cb34`, fresh package):** `Scripts/capture_us108_pause_shell.py` PASS (104/104 assertions, exit 0).
- **Tier 4 `US-108` / `US-242` (`e636cb34`, fresh package):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-072919-us108` (PASS, 39/39 checks, 8/9 ACs accepted, `AC-242.3b` recorded `PENDING TIER 4` on gap B2, `Specs/agent_playtest_plan_v1.md:560`).
- **Full sweep (`e636cb34`):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-074431-sweep` vs PC2 baseline `Saved\Playtests\20261208-161439-sweep` (`8245965458`): Tier 3 7/7 PASS, Tier 4 24/28 initial PASS, `us001_movement` flake rerun 3/3 PASS (`pass_to_fail = []`).
- **Marketing capture (`e636cb34`, superseded by Round 3):** Single-device (`MouseAndKeyboard` observed at all 9 sampled beats; no gamepad input sent), all 5 tabs held `1.633 s` (`49` frames each), `0` pickup prompts on sampled beats. Note: Attempt 1 (`gate10_marketing_capture.log`) ran `-WINDOWED` with `r.SetRes 1920x1080f` (`client=3360x1890; 96 DPI (100%)`), which shifted the display mode for Attempts 2–3 (`client=1920x1080; 168 DPI (175%)`); full-clip `mpdecimate = 244/586 (41.64%)`, `overall_passed = false`.

### Round 3 Fixes & Verification Ladder (Final Code & Package HEAD `f790136bf818aeb08e9355e07c36eb9b766b1829`)
- **Round 3 RED commits:**
  - C++ RED `387d37c0`: added synthesized zero-delta `OnMouseEnter` test on reopen in `Mordecai.UI.PauseShell.FocusVisibleBehavior` (`Source/LyraGame/Tests/UI/MordecaiPauseShellTests.cpp:1439`) — verified RED (`6 passed, 1 failed` out of 7; Settings lifted to `53.0 px` on synthesized zero-delta hover).
  - Python RED `3e48df8e`: added negative tests for blank/uniform frames in `ring_hidden_after_mouse`, ring staying visible after click, failed-shot dependency SKIP instead of reading previous frame, `reopen_ok=False` gating, S6 label-without-glyph rejection, unconditional capture assertions, and `package_playtest.py --no-engine-changes` — verified RED (`24 run, 8 failed, 1 error`).
- **Round 3 Implementation commits:**
  - `8313d432`: gated `UMordecaiPauseMenuWidget::HandleTabButtonHovered` (`Source/LyraGame/Mordecai/UI/MordecaiPauseMenuWidget.cpp:543-549`) on `bPointerHoverEnabled` so synthesized zero-delta moves cannot light up a parked tab on open/reopen.
  - `88c3ea32`: rejected uniform/blank frames and required positive 5-tab ink-outline evidence (`tab_bar_present`) before passing `ring_hidden_after_mouse` (`Scripts/playtests/us108_pause_shell.py:211-235`, `Scripts/capture_us108_pause_shell.py:173-250`); unpacked `(ok, _)` on every `PlaytestRun` helper call in `us108_pause_shell.py:254-499` and restored `reopen_ok = False` gating; made `capture_us108_pause_shell.py:673-752` assertions unconditional and tightened S6 glyph ROI to `[x+16..x+40]` (`:253-277`); cited gap B2 (`Specs/agent_playtest_plan_v1.md:560`) in `PENDING["US-242:AC-242.3b"]`.
  - `f790136b`: resolved `ENGINE_DIR` via `os.path.realpath` and added `--no-engine-changes` to committed `Scripts/package_playtest.py` (`Build.bat -NoEngineChanges` + `RunUAT -nocompileuat -nobuild`); updated `Scripts/capture_issue242_marketing.py` to record `allow_stale`/`packaged_commit`/`packaged_dirty`, add `mpdecimate_non_hold` scoped to Beat 1 + Beat 3 with manifest justification, switch to windowed `r.SetRes 1920x1080w`, and align captions/"Look For" strictly with measured content.
- **Tier 1 (`f790136b`):**
  - `LyraEditor Win64 Development` (`-Module=LyraGame -NoEngineChanges`): PASS (3/3 actions compiled + linked, 21.50 s, exit 0).
  - **FORCED** `LyraGame Win64 Shipping` (`-NoEngineChanges`): PASS (UHT 17 files + 14/14 module compiles + `Link [x64] LyraGame-Win64-Shipping.exe`, 168.75 s, exit 0).
  - ALL `Mordecai.*` automation tests (`py Scripts/run_tests.py`): PASS (**1060 passed, 0 failed** out of 1060, exit 0).
  - Full Python test suite (`py Scripts/run_python_tests.py`): PASS (**925 run, 0 failed, 0 errors, 4 skipped**, exit 0).
  - Playtest lint (`US-001`..`US-125` + `US-242`): PASS (**20/20 stories, 0 failures**, exit 0).
  - Content guard (`py Scripts/check_content_committed.py`): PASS (exit 0).
- **Tier 2 PIE smoke (`f790136b`):** Run 1 PASS (24/24, exit 0); Run 2 PASS (24/24, exit 0) back-to-back.
- **Clean Development Package (`f790136b`, committed `py Scripts/package_playtest.py --clean --no-engine-changes`):** PASS (10.3 min, `dirty=false`, `source_changed_during_build=false`, `no_engine_changes=true`, `Saved\Playtests\package-20261209-165823.log`).
- **Tier 3 boots (`f790136b`, fresh clean package, no `--allow-stale`):**
  - `MovementTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-170901-boot` (PASS, exit 0)
  - `DevTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-170920-boot` (PASS, exit 0)
  - `--frontend`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-170938-boot` (PASS, exit 0)
- **Both-theme pause captures (`f790136b`, fresh clean package):** `py Scripts/capture_us108_pause_shell.py` PASS (**104/104 unconditional assertions**, exit 0); tightened S6 glyph ROI `[x+16..x+40]` stddev: Diorama `48.52–72.77`, HighContrast `61.93–78.62`; `tab_bar_present=True` and `all_hidden=True` in both themes.
- **Tier 4 `US-108` / `US-242` (`f790136b`, fresh clean package):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-171038-us108` (PASS, 39/39 checks, 8/9 ACs accepted; `ring_hidden_after_mouse` passed with `tab_bar_present=True all_hidden=True detected=[] max_cov=0.0%`; `AC-242.3b` recorded `PENDING TIER 4` on gap B2, `Specs/agent_playtest_plan_v1.md:560`).
- **Full sweep (`f790136b`):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261209-171632-sweep` vs PC2 baseline `Saved\Playtests\20261208-161439-sweep` (`8245965458`):
  - Tier 3: **7/7 PASS**. Tier 4: **26/28 PASS** (`us108_pause_shell.py` passed 39/39 at `20261209-172517-us108`, `us001_movement.py` passed 41/41 on first run, `us123_posture.py` passed 17/17 — `fail_to_pass` vs baseline). Only remaining failures are pre-existing PC2 baseline failures `us120_vw_tiles` and `issue092_melee_debug_draw`. **`pass_to_fail = []`**.
- **Marketing capture (`f790136b`, fresh clean package, windowed `r.SetRes 1920x1080w`):** `allow_stale=false`, `packaged_commit=f790136bf818aeb08e9355e07c36eb9b766b1829`, `packaged_dirty=false`, single-device (`focus.input_type = ['MouseAndKeyboard']` at all 9 sampled beats), all 5 tabs held `1.633 s` (`49` frames each), `0` pickup prompts, `1920x1080`, `30/1` fps, `19.533 s` (`586` frames), `temporal_continuity=194/194 (1.0)`, `motion=8/8`, `blackdetect=0`, `3/3` stills PASS. Honest non-pass recorded in `verification.json` (`overall_passed=false`): full-clip `mpdecimate = 242/586 (41.30%)` due to Beat 2's 5 static menu holds, and non-hold `mpdecimate_non_hold = 220/286 (76.92% < 90%)` because holding `S`/`A` in the SW quadrant presses against the arena boundary wall for part of Beat 1/Beat 3. Captions and "Look For" accurately reflect measured content without overclaiming an in-frame enemy fight or mid-swing still.
- **Playable status (Round 3):** `pause_menu` — PLAYABLE (input, except `AC-242.3b` press-and-hold `PENDING TIER 4` on gap B2, `Specs/agent_playtest_plan_v1.md:560`) (Tier 4 `Saved/Playtests/20261209-171038-us108/report.md`, `Saved/Playtests/20261209-172517-us108/report.md` + Tier 3 `Saved/Playtests/20261209-170901-boot/report.md` @ `f790136bf8`).

### Round 4 Fixes & Verification Ladder (Final Code & Package HEAD `2f3ab04e0baa002f7a4c98bc3af9a3515f90640c`)
- **Round 4 RED commit:** `c099c355` (`[US-242] Add failing Round 4 tests for packaging, veil-noise ink check, tuple unpacks, marketing, and Slate hover order (RED)`):
  - Verified RED (`r4_red_python.log`): `42 run, 3 failed, 2 errors` covering `--no-engine-changes` full `LyraEditor` prebuild (no `-Module=`), default `-build` / no prebuild, `main()` prebuild wiring, AST single-name unpack guard for all 19 step-helper calls in `us108_pause_shell.py`, unconditional probe needles (`focus_closeup`, `mouse_closeup`, `hud_veil`), veil-tinted noise negative `tab_bar_present` test + ink-coverage + edge-contrast pin, marketing `still_01_arena_gameplay.png` / `#219` line / `"Hit 1"` / strict `overall_passed`, plus C++ Slate real-order hover cases (zero-delta `OnMouseEnter` followed by real `OnMouseMove` without re-enter, and nudge on already-parked tab) in `MordecaiPauseShellTests.cpp`.
- **Round 4 Implementation commits:**
  - `c25a8f22`: dropped `module="LyraGame"` in `Scripts/package_playtest.py:509` so `--no-engine-changes` builds the full `LyraEditor Win64 Development -NoEngineChanges` and `LyraGame Win64 <Config> -NoEngineChanges` targets; tightened `_measure_tab_ink_outline_on_rgb` in `Scripts/capture_us108_pause_shell.py` to require per-theme Ink RGB tolerance plus `>= 16.0` luma edge contrast and `>= 75%` ink coverage; updated `Scripts/capture_issue242_marketing.py` (`still_01_arena_gameplay.png`, `_has_hit1_label`, corrected `#219` damage-number line, restored strict `_compute_overall_passed`). Ink shadow fade scaling verified N/A (no fade animation in `MordecaiPauseMenuWidget.cpp` / `MordecaiTabButton.cpp`).
  - `2f3ab04e`: after Marketing Attempt 1 at `c25a8f22` (`r4_marketing_attempt1_wall_slide.log`) achieved `mpdecimate_non_hold = 1.0` but slid along the south boundary wall (`X = -934.867`), updated `Scripts/capture_issue242_marketing.py` to stage open-space axis-aligned legs polling `state(["player"])`, added `_check_open_space` (`|X|, |Y| <= 820.0`, wired into `_compute_overall_passed`), tuned Still 1 timing so `still_01_has_hit1_label == True`, and added unit test `test_check_open_space_rejects_wall_pinned_coordinates`.
- **Disclosed build/environmental attempt:** Attempt 1 of full `LyraEditor Win64 Development -NoEngineChanges` (`r4_build_dev_attempt1_failed_engine_change.log` at `c25a8f22`) exited 5 (`FailedDueToEngineChange`) because 8 Engine `SharedPCH.*.h.pch` files from an earlier 2026-12-09 partial build on PC2 were newer than 3,247 Engine Editor modules from 2026-12-06. Running one full `Build.bat LyraEditor Win64 Development` (`r4_build_dev_engine_sync.log`, 3,300/3,300 actions, exit 0) restored PC2's Engine Editor consistency; subsequent full `LyraEditor Win64 Development -NoEngineChanges` and `py Scripts/package_playtest.py --clean --no-engine-changes` both exited 0.
- **Tier 1 (`2f3ab04e`):**
  - `LyraEditor Win64 Development -NoEngineChanges` (full target, no `-Module=`): PASS (exit 0, `r4_build_dev.log`).
  - `LyraGame Win64 Shipping -NoEngineChanges`: PASS (exit 0, `r4_build_shipping.log`).
  - ALL `Mordecai.*` automation tests (`py Scripts/run_tests.py`): PASS (**1060 passed, 0 failed**, exit 0, `r4_tier1_summary.log`).
  - Full Python test suite (`py Scripts/run_python_tests.py -v` with `ffmpeg` 9.0.2 on `PATH`): PASS (**934 run, 0 failed, 0 errors, 1 skipped**, exit 0, `r4_python_tests.log` — all 3 `ffmpeg` media tests in `test_verify_marketing_media.py` including `test_static_game_frame_is_rejected` ran and passed; the 1 skip is `test_private_staged_catalog_exactly_regenerates_the_committed_manifest_when_present`).
  - Playtest lint (`US-*` + `US-242`): PASS (**18/18 primary stories, 0 failures**, exit 0, `r4_lint_all.log`).
  - Content guard (`py Scripts/check_content_committed.py`): PASS (exit 0, `r4_content_guard.log`).
- **Tier 2 PIE smoke (`2f3ab04e`):** Run 1 PASS (`24/24`, exit 0, `r4_tier2_pie_run1.log`); Run 2 PASS (`24/24`, exit 0, `r4_tier2_pie_run2.log`) back-to-back.
- **Clean Development Package (`2f3ab04e`, committed `py Scripts/package_playtest.py --clean --no-engine-changes`):** PASS (6.7 min, exit 0, `r4_package_clean.log`, `dirty=false`, `source_changed_during_build=false`, `no_engine_changes=true`, full `LyraEditor` + `LyraGame` `-NoEngineChanges` prebuild commands recorded in log).
- **Tier 3 boots (`2f3ab04e`, fresh clean package, no `--allow-stale`):**
  - `MovementTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261210-024246-boot` (PASS, exit 0)
  - `DevTestMap`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261210-024306-boot` (PASS, exit 0)
  - `--frontend`: `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261210-024323-boot` (PASS, exit 0)
- **Both-theme pause captures (`2f3ab04e`, fresh clean package):** `py Scripts/capture_us108_pause_shell.py` PASS (**104/104 unconditional assertions, 0 failed**, exit 0, `r4_capture_us108.log`) with tightened ink RGB tolerance + edge contrast checks.
- **Tier 4 `US-108` / `US-242` (`2f3ab04e`, fresh clean package):** `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\20261210-024414-us108` (PASS, 39/39 checks, 8/9 ACs accepted; `AC-242.3b` recorded `PENDING TIER 4` on gap B2, `Specs/agent_playtest_plan_v1.md:560`).
- **Full sweep (`2f3ab04e`) vs PC2 baseline `Saved\Playtests\20261208-161439-sweep` (`8245965458`):**
  - Attempt 1 (`Saved\Playtests\20261210-024835-sweep`, exit 2, `r4_sweep_all.log`) and Attempt 2 (`Saved\Playtests\20261210-040239-sweep`, exit 1, `r4_sweep_all_attempt2.log`): **7/7 Tier 3 boots PASS**, **25/28 Tier 4 scripts PASS** (`us108_pause_shell.py` PASS 39/39; `us123_posture.py` `fail_to_pass` vs baseline).
  - Deterministic failures match only the baseline failures `us120_vw_tiles.py` and `issue092_melee_debug_draw.py`. Raw `pass_to_fail` also includes `us001_movement.py` solely from the pre-existing transient `player_hygiene_debug_text` flake (`bridge_01.png: 0 yellow/0 cyan, bridge_02.png: 733 yellow/0 cyan`, 0 log violations — identical to Round 2 sweep `20261209-074633-us001`; Round 4 touched zero runtime C++ files; standalone reruns on the same `2f3ab04e` package passed 2/4: `20261210-030455-us001` PASS and `20261210-041702-us001` PASS; `20261210-030214-us001` FAIL and `20261210-041634-us001` FAIL).
- **Marketing capture (`2f3ab04e`, fresh clean package, windowed `r.SetRes 1920x1080w`, `r4_marketing_capture.log`):**
  - **`overall_passed=True`**, `allow_stale=False`, `packaged_commit=2f3ab04e0baa002f7a4c98bc3af9a3515f90640c`, `packaged_dirty=False`.
  - **`mpdecimate_non_hold`:** `217 / 218 = 0.995413` (`>= 0.90`, `passed=True`, Beat 1 + Beat 3 open-space gameplay). Diagnostic full-clip `mpdecimate`: `246 / 516 = 0.476744` due to Beat 2's 5 static 1.633 s (`49f`) tab holds.
  - **`open_space`:** `9 / 9` sampled beats inside `±820` (`violations=0`, `passed=True`).
  - **Stills (3/3 `1920x1080`, `passed=True`):** `still_01_arena_gameplay.png` (**`still_01_has_hit1_label=True`**), `still_02_pause_inventory.png`, `still_03_resumed_gameplay.png`; single-device `MouseAndKeyboard` at all 9 beats; `0` pickup prompts; `blackdetect=0`; `temporal_continuity=171/171 (1.0)`; `motion=8/8`.
- **Playable status (Round 4):** `pause_menu` — PLAYABLE (input, except `AC-242.3b` press-and-hold `PENDING TIER 4` on gap B2, `Specs/agent_playtest_plan_v1.md:560`) (Tier 4 `Saved/Playtests/20261210-024414-us108/report.md`, `Saved/Playtests/20261210-041132-us108/report.md` + Tier 3 `Saved/Playtests/20261210-024246-boot/report.md` @ `2f3ab04e0b`).

### Round 5 Corrections, Disclosures & Verification (Scripts/Tests/Docs Only; Acceptance Package Unchanged at `2f3ab04e`)
- **Scope proof (coordinator package decision):** Round 5 touches only `Scripts/` and `stories/`; `git diff --stat 2f3ab04e..e2028445 -- Source Config Content Plugins` is empty, so the clean Development package built from `2f3ab04e` (`build_info.json`, `logs/package-20261210-023554.log`) remains the acceptance build with no re-package or re-sweep required.
- **RED honesty corrections (for Round 4 & Round 5):**
  - Round 4's `r4_red_python.log` ran on the dirty working tree at `HEAD=b1b24c7f` immediately before commit `c099c355`, not after checking out/committing `c099c355`.
  - Round 4's C++ Slate hover-order tests (`MordecaiPauseShellTests.cpp:1435-1528`), AST unpack guard (`test_us108_playtest.py`), probe-needle assertions (`test_capture_us108_pause_shell.py`), and default-command packaging test (`test_package_playtest.py`) guard existing behaviour and were never RED.
  - Round 5 RED tests were committed first at `b5b9f08d` (`[US-242] Add failing Round 5 tests for marketing captions, ink themes, AST guard, and staging bounds (RED)`) and executed at that clean committed HEAD (`r5_red_python.log`: `HEAD=b5b9f08df1dcd22117d354dae28ca97e84b05220`, `GitStatus: (clean)`, `33 run, 6 failed, 2 errors, 0 skipped`).
- **Round 5 Implementation commit (`d97c95c3`):**
  - `Scripts/capture_issue242_marketing.py` & stored `marketing/issue242/manifest.md`: replaced false `#219` damage-pop claim with `"No damage is dealt in this clip, so no damage pops appear; pop visibility in marketing captures is tracked in #219 / US-110."`; replaced false `"pickup-free southern lane"` caption with accurate wording noting the capture stays outside pickup interaction range while arena pickup props (orb and cone) remain visible with world labels and prompts hidden; made `_has_hit1_label` exact (`str(t).strip().lower() == "hit 1"` so `"Hit 10"` cannot match) and updated the fallback caption to say `"not found"`; extracted `_stage_axis_leg` to raise `RuntimeError` loudly if a staging target is not reached.
  - `Scripts/capture_us108_pause_shell.py`: added `THEME_INK_SPEC` keyed by `THEMES`, raised `ValueError` on unknown themes, and added HighContrast positive/negative + unknown-theme unit tests (`Scripts/tests/test_capture_us108_pause_shell.py`).
  - `Scripts/tests/test_us108_playtest.py`: extended AST unpack guard (`_find_step_helper_unpack_violations`) to catch `UnaryOp(Not)` and `BoolOp` wrapping step-helper calls, with unit tests.
  - `Scripts/tests/test_capture_issue242_marketing.py`: added `_compute_overall_passed` cases for `metadata_passed` and `samples` (empty and failing sample), exact `"Hit 1"` / `"not found"` fallback tests, and `_stage_axis_leg` loud-failure unit test.
- **Disclosed Round 4 attempts & build facts:**
  - Earlier Tier 1 run (`logs/r4_tier1_tests-backup-2026.12.10-09.08.16.log`, log header `12/10/26 01:06:53` PST / `09:06 UTC`, completed `09:08:16 UTC`, `1060` tests performed / `0` failed): ran at `c25a8f22` and was automatically backed up by UE when Tier 1 was re-run at `2f3ab04e`.
  - Earlier clean package (`logs/package-20261210-020800.log`, `4m 23s`, exit 0): built at `c25a8f22` via `py Scripts/package_playtest.py --clean --no-engine-changes` and used for the `c25a8f22` Tier 3 boots (`20261210-021822-boot`, `20261210-021841-boot`, `20261210-021859-boot` — all PASS), `c25a8f22` Tier 4 `us108` (`20261210-021949-us108` — 39/39 PASS), and Marketing Attempt 1 (`r4_marketing_attempt1_wall_slide.log`), before `2f3ab04e` triggered re-packaging (`logs/package-20261210-023554.log`).
  - Earlier both-theme pause capture before `2f3ab04e` (`captures/pause_captures/diorama/session/game-backup-2026.12.10-10.19.31.log` & `highcontrast/session/game-backup-2026.12.10-10.19.46.log`, `02:19:17–02:19:46` PST / `10:19:31–10:19:46` UTC): ran at `c25a8f22` against the `package-20261210-020800.log` build and **PASSED (`104/104` assertions, exit 0)** before the `2f3ab04e` rerun overwrote `r4_capture_us108.log` and `pause_captures_report.json`.
  - Dev Editor and Shipping builds at `2f3ab04e` (`logs/r4_build_dev.log` 7.37 s and `logs/r4_build_shipping.log` 11.53 s): both were no-op `"Target is up to date"` because `2f3ab04e` modified only Python files; the actual C++ compile in Round 4 was the Engine Editor sync build at `c25a8f22` (`logs/r4_build_dev_engine_sync.log`, `3,300/3,300` actions), and Shipping had already compiled at `f790136b` with zero runtime C++ changes since.
  - Sweep Attempt 1 (`Saved\Playtests\20261210-024835-sweep`, `logs/r4_sweep_all.log`, exit `2`): exited `2` (infra ERROR) specifically because `Scripts/playtests/us120_vw_tiles.py` exited `2` on missing `C:\Users\jeffd\Documents\ProjectMordecai\Saved\Playtests\us120-vw-import-report.json` (`cliff_walk_blocked` and `deep_bank_blocks`).
- **Lint clarification & Round 5 rerun (`logs/r5_lint_all.log`):**
  - Round 4's `%TEMP%\run_r4_lint_all.py` used unindented `^STORY\s*=\s*["\'](US-\d+)["\']`, which dropped **`US-091`** (`us091_death_layering.py`, `us091_weapon_hud.py`) and **`US-120`** (`us120_vw_tiles.py`) because their `STORY = ...` declarations are indented inside a class body — explaining why Round 3 showed `20/20` and Round 4 showed `18/18`.
  - Round 5 re-ran lint directly via the committed entry point `py Scripts/playtest_story.py <STORY> --lint` over all 20 stories (`US-001`, `US-054`, `US-057`, `US-069`, `US-078`, `US-079`, `US-083`, `US-087`, `US-091`, `US-097`, `US-099`, `US-101`, `US-104`, `US-108`, `US-120`, `US-122`, `US-123`, `US-124`, `US-125`, `US-242`): **20/20 PASS (0 problems, exit 0)** (`logs/r5_lint_all.log`).
- **`us001_movement` `player_hygiene_debug_text` pre-existing on `main` (fix tracked in open PR #245, not yet merged):**
  - US-110 r5 (PR #245) built a package of unmodified `main` (`82459654`) on PC2; that run (`Saved/Playtests/20261210-081342-us001`) failed `bridge_02.png` with the exact same `733` yellow pixels.
  - Root cause is the project's own `"MORDECAI: Weapon loadout initialized"` `LogTemp` Warning, which UE draws on the HUD for 3 s (superseding the earlier PSO-timing hypothesis). PR #245 downgrades that warning, so this PR does not need to modify it.
- **Round 5 final verification at branch HEAD (`r5_python_tests.log`, `r5_lint_all.log`, `r5_content_guard.log`, `r5_scope_diff.log`):**
  - Full Python suite (`py Scripts/run_python_tests.py -v`, `ffmpeg` 9.0.2 on `PATH`): **938 run, 0 failed, 0 errors, 1 skipped** (exit 0; all 3 `ffmpeg` media tests including `test_static_game_frame_is_rejected` ran and passed; 1 skip = private staged catalog).
  - Committed story lint (`py Scripts/playtest_story.py <STORY> --lint` across all 20 stories): **20/20 PASS** (exit 0).
  - Content guard (`py Scripts/check_content_committed.py`): **PASS** (exit 0).
  - Scope proof (`git diff --stat 2f3ab04e..e2028445 -- Source Config Content Plugins`): **empty**.

- **Coordinator note (2026-12-10):** The Round 5 verification numbers in this story and the PR body were committed in `e2028445` (12:40:16 MT) *before* the runs that produced them (scope diff, content guard and lint from 12:40:18; full Python 12:40:38 to about 13:37 MT). The coordinator's evidence audit later confirmed every cited number against the logs (`logs/r5_*.log`), but the claims were committed unverified. Disclosed here instead of rewriting history.
