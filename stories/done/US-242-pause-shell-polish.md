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
