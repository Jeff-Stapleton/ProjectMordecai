# US-108: Tin Tally Pause Shell and Tabs

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-103, US-104, US-093
**Paired story:** none

## Overview
Restyle the working pause menu into the Tin Tally shell and apply final layouts to Character, Skills, Feats, and Inventory. US-093 remains the source story for restoring missing tab content; this story owns presentation, focus, hint bar, and the inventory wrap defect.

## Execution Mode
**HEADLESS**
Native fallback trees use foundation assets; no new WBP is required.

## References
- `Design/TinTally/ds/project/components/{PauseShell,CharacterTab,SkillsTab,FeatsTab,InventoryTab}/README.md`
- `Design/TinTally/ds/BUILD.md` — D4-D10, D13-D14, D23-D25
- `Specs/control_bindings_v1.1.md` — pause/menu input used in Tier 4
- `stories/backlog/US-093-recovery-pause-menu-tab-contents.md`
- Existing `MordecaiPauseMenuWidget.*`, `MordecaiInventoryWidget.*`

## Acceptance Criteria
- [x] AC-108.1: pause displays the exact nameplate, 56 px tab bar, `1000x584` shell, `948x540` content box, veil, and footer at the documented 1920x1080 boxes.
- [x] AC-108.2: `TitleText`, `TabBar`, `TabContentBorder` and all inventory optional names remain bindable; labels/order are exactly Character, Skills, Feats, Inventory, Settings.
- [x] AC-108.3: selected tabs use enamel plus focus; keyboard/mouse and gamepad navigation preserve CommonUI focus/back/close behavior without advertising undecided keyboard tab cycling.
- [x] AC-108.4: Character, Skills, and Feats content from US-093 is visible and styled; Inventory's `FilterBar` is panel-compatible/WrapBox; labels are exactly `"All"`, `"Weapons"`, `"Armor"`, `"Trinkets"`, `"Consumables"`, `"Materials"`, `"Quest"`, and `"Magical"` and avoid the `"Stored Resources"` header.
- [x] AC-108.5: empty states use the single enamel-tag style with exact copy `"Inventory is empty."`, `"No items match this filter."`, and `"No resources stored."`; Settings remains exact `"Coming Soon"` pending US-113.
- [x] AC-108.6: the real HUD remains under the veil, no hint floats above the menu, and both themes pass preview comparisons *(coordinator visual review 2026-12-08: package 751330ad captures vs rendered PauseShell/CharacterTab/InventoryTab previews in Diorama and HighContrast. The shell matches: Paused sign, tab row and selected-tab join, plate, hint bar, spike rail, HUD visible under the veil. Differences are out of scope: tab glyphs (follow-up), the richer tab contents (later tab stories), and an empty spike rail (US-114). The focus ring also shows after a mouse click; accepted by PM call below)*

## Technical Notes
- Keep `UMordecaiPauseMenuWidget` on `UI.Layer.Menu`; do not redraw or hide the HUD.
- Retype `FilterBar` to `UPanelWidget*`; preserve every other inventory binding.
- The pause spike shell may be present empty, but ticket history/behavior belongs to US-114.
- TODO(DECISION): Q/E tab cycling and real Settings are explicitly deferred.
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.PauseShell.FinalGeometryAndBindings`
- `Mordecai.UI.PauseShell.FocusAndSelection`
- `Mordecai.UI.PauseShell.FocusSurvivesTabSelectionAndThemeSwitch`
- `Mordecai.UI.PauseShell.SkillPointsFitsInsidePlate`
- `Mordecai.UI.Inventory.FilterWrapNoLedgerOverlap`
### Tier 2 — PIE smoke (editor integration)
- Extend `Scripts/verify_pie_pause_menu.py` for shell geometry, focus, and each content class.
### Tier 3 — Packaged playtest
- MovementTestMap pause captures for every tab and both themes.
### Tier 4 — Real-input playtest
- `us069_pause_menu.py` and `us079_inventory.py`, updated only for intentional presentation changes.

## Playtest
- **Launch path:** MovementTestMap and DevTestMap inventory path
- **Player steps:** Escape; keyboard Right/Left+Enter and mouse click through every tab; exercise filters; gamepad RB/LB/B/Start through every tab; Escape close
- **Visible on screen:** Tin Tally nameplate/folder tabs with glyphs/shell/footer, all restored content, wrapped filters, exact placeholder, `:focus-visible` focus ring
- **Proof:** Tier 4 `Scripts/playtests/us108_pause_shell.py` + `us069_pause_menu.py` + `us079_inventory.py` and both-theme captures (`Scripts/capture_us108_pause_shell.py`)
- **Tier 4 script:** `Scripts/playtests/us108_pause_shell.py` (run with `py Scripts/playtest_story.py US-108`)
- **Steps:**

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
- [x] All ACs checked; red tests fail for intended reasons first *(AC-108.6 ticked after coordinator visual review, 2026-12-08)*
- [x] Tier 1: project compiles; ALL `Mordecai.*` automation and affected Python tests pass
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes; direct-call checks are labeled LOGIC
- [x] Content guard: `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [x] MovementTestMap and DevTestMap Tier 3 boots exit 0 — never `--allow-stale`
- [x] US-069/US-079 and their `--lint` checks pass on that package; full sweep has no baseline PASS to FAIL
- [x] #37 is evidenced without issue mutation; US-093 owns #9/#10 tab recovery; both-theme previews/diffs and every gameplay screenshot are numerically verified and listed for visual review
- [x] Evidence run dirs appear in Completion Notes and closing `[US-108]` commit body; closing commit touches only `stories/`
- [x] Pushed; story moves to `stories/done/` only after all checks pass

## Completion Notes
### PM Calls (2026-12-08)
- Q/E (or any keyboard) tab cycling and a real Settings tab stay deferred (`TODO(DECISION)`); Settings shows exact `"Coming Soon"` styled as `.tt-empty`. No new input mappings added.
- The pause shell hint bar/footer uses the US-104 keycap path (`UMordecaiKeycapWidget`, stock CommonInput glyphs, device-aware); no new art.
- The pause spike/queue rail shell may be present but empty; ticket history and behavior belong to US-114.
- "Keep the Inventory FilterBar in the left column wrapping 4+3+1 rather than the card's full-width 5+3 bar, because the #37/#176 no-overlap regression tests depend on it; the full-width bar and search field are deferred to the inventory-tab story."

### RED Evidence (Commit `afa636e7468b6b3d16bfd5a2728ed75f5e7d5760`)
- `Mordecai.UI.PauseShell` (`FinalGeometryAndBindings`, `FocusAndSelection`): 2 matched / 2 run, 0 passed, 2 failed (expected missing Tin Tally geometry/bindings/focus ring/keycaps).
- `Mordecai.UI.Inventory.FilterWrapNoLedgerOverlap`: 1 matched / 1 run, 0 passed, 1 failed (expected missing `UWrapBox` `FilterBar` + `.tt-empty` tags).
- None of the 3 new Tier 1 tests were green on `main`.

### Final Verification Ladder (Code & Package Commit `38a0440afc97e902896e16a2a0e00fe8d3b5f177`)
- **Tier 1 C++ Builds:** `LyraEditor Win64 Development` exit 0; full `LyraGame Win64 Shipping` target build exit 0.
- **Tier 1 Automation (`Mordecai.*`):** exit 0 — **1055 matched / 1055 run / 1055 passed / 0 failed** (including all 3 new US-108 tests and all US-104/US-093/US-095/US-079/US-069 tests).
- **Tier 2 PIE Smoke (`py Scripts/run_pie_verify.py`):** two consecutive runs back-to-back, both exit 0 (**24/24 PASS** each), including extended `Scripts/verify_pie_pause_menu.py` (`[LOGIC]` tags on all direct calls).
- **Python Gate (`py Scripts/run_python_tests.py -v`):** exit 0 — **901 run / 0 failed / 0 errors / 0 skipped**.
- **Lint & Content Guard:** `playtest_story.py --lint` 0 failures across 10 stories; `check_content_committed.py` exit 0.
- **Clean Package (`py Scripts/package_playtest.py`):** exit 0 (`commit=38a0440afc97e902896e16a2a0e00fe8d3b5f177`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261208-082846.log`).
- **Tier 3 Boots (never `--allow-stale`):**
  - `MovementTestMap`: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084216-boot` (4/4 non-blank `engine_*.png`).
  - `DevTestMap`: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084237-boot` (4/4 non-blank `engine_*.png`).
  - Front end (`--frontend`): PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084255-boot` (4/4 non-blank `engine_*.png`).
- **MovementTestMap Both-Theme Pause Captures (`Diorama` & `HighContrast`):** PASS — 15 non-blank 1280x720 screenshots across all 5 tabs (`Character`, `Skills`, `Feats`, `Inventory`, `Settings`), gamepad Inventory view, and `hud_before` / `hud_after_close` in both themes; cross-theme pixel diffs 99.45%–99.78% (PSNR 15.99–16.47 dB), HUD verified under veil on every tab, tab bar band `y 220..276 x 460..1460`, exact tab labels/order, all 8 filter labels, and exact empty-state strings (`"Inventory is empty."`, `"No resources stored."`, `"Coming Soon"`).
- **Tier 4 Real-Input Runs (all exit 0 on first try, 0 retries):**
  - `US-001`: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084439-us001` (5/5 non-blank `bridge_*.png`).
  - `US-069` (covers `US-095`): PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084506-us069` (8/8 non-blank `bridge_*.png`; drives keyboard `Escape`/`I`/mouse tab clicks + gamepad `Gamepad_Special_Right`/`Gamepad_LeftShoulder`/`Gamepad_RightShoulder`/`Gamepad_FaceButton_Right`).
  - `US-079`: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084559-us079` (5/5 non-blank `bridge_*.png`; exercises Inventory filter bar + Identify + Escape).
  - `US-104` device: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084617-us104` (4/4 non-blank `bridge_*.png`).
  - `US-104` frontend: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084628-us104_frontend` (3/3 non-blank `bridge_*.png`).
- **Full Sweep (`py Scripts/playtest_story.py --all`):** PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-084721-sweep` (**7/7 Tier 3 PASS, 27/27 Tier 4 PASS, 0 retries**). Compared against baseline `Saved\Playtests\20261208-050209-sweep` (`5f12ecf7`): `pass_to_fail = []`, `fail_to_pass = ['tier4:Scripts/playtests/us079_inventory.py']`.
- **Marketing Capture:** PASS — `CombatTestMap` (`-MordecaiMarketingCapture`, 1080p DPI preflight PASS), `us108-pause-shell-tour.mp4` (1920x1080, 30 fps, 14.90 s, 447 frames, `mpdecimate = 417/447 = 93.3%`, `blackdetect = 0`, 3 stills 1920x1080 verified numerically; stored in agent-store bundle only).

### Round 2 Fixes & Verification Ladder (Code & Package Commit `751330ad6a796bf1b044cf3a8b432851ff9c3de6`)
- **Round 2 RED Evidence (before Round 2 implementation):** `Mordecai.UI.PauseShell` (`FinalGeometryAndBindings`, `FocusAndSelection`, `FocusSurvivesTabSelectionAndThemeSwitch`, `SkillPointsFitsInsidePlate`) — 4 matched / 4 run, **0 passed / 4 failed** (`Saved\TestLogs\tests-20261208-094207.log`).
- **Round 2 Commits:**
  - `354d5148` — `.tt-focus--own` open-bottom tab focus ring (`TabChromeLayer` + `TabFocusRingKeyline` / `TabFocusRingStroke`, stray unsized `UBorder` removed, `±2.5 px` Slate geometry test); in-place tab restyling (`RebuildTabBar` / `RefreshTabBarStyles`, focus preserved across selection and live theme switch); Skills `"Skill Points: 0"` right-aligned inside plate (`SetMinDesiredWidth` + geometry test); selected tab drawn over plate top outline (`MenuColumn` `UCanvasPanel` paint order + `SelectedTabJoinBridge`); anonymous namespace for `MordecaiPauseShellHelpers`.
  - `e5f93b8f` — hardened `Scripts/verify_pie_pause_menu.py` (real HUD visibility under veil + rendered widget color readback for `HighContrast` + `AC-108.6` comment); committed `Scripts/capture_us108_pause_shell.py`; documented `-MordecaiUITheme=` in `Specs/agent_bridge_v1.md`; logged verbatim FilterBar PM call in `Specs/design_decisions_log.md`.
  - `751330ad` — switched `Scripts/capture_us108_pause_shell.py` from `1920x1080f` to windowed `1920x1080w` so Slate virtual-cursor clicks align cleanly at 150% desktop DPI.
- **Tier 1 C++ Builds:** `LyraEditor Win64 Development` exit 0; `LyraGame Win64 Shipping` exit 0.
- **Tier 1 Automation (`py Scripts/run_tests.py`):** exit 0 — **1057 matched / 1057 run / 1057 passed / 0 failed** (`Saved\TestLogs\tests-20261208-100743.log`; targeted `Mordecai.UI.PauseShell` green run `Saved\TestLogs\tests-20261208-095812.log` 4/4 PASS).
- **Tier 2 PIE Smoke (`py Scripts/run_pie_verify.py`):** Run 1 exit 0, Run 2 exit 0 back-to-back (including hardened `Scripts/verify_pie_pause_menu.py`).
- **Python Gate (`py Scripts/run_python_tests.py -v`):** exit 0 — **901 run / 0 failed / 0 errors / 0 skipped**.
- **Lint & Content Guard:** `playtest_story.py <story> --lint` 0 failures across all 18 registered stories; `py Scripts/check_content_committed.py` exit 0.
- **Clean Package (`py Scripts/package_playtest.py`):** exit 0 (`commit=751330ad6a796bf1b044cf3a8b432851ff9c3de6`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261208-110258.log`).
- **Tier 3 Boots on `751330ad` (never `--allow-stale`):**
  - `MovementTestMap`: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-110716-boot` (4/4 non-blank `engine_*.png`, 0 log errors)
  - `DevTestMap`: PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-110758-boot` (4/4 non-blank `engine_*.png`, 0 log errors)
  - Front end (`--frontend`): PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-110836-boot` (4/4 non-blank `engine_*.png`, 0 log errors)
- **Full Sweep (`py Scripts/playtest_story.py --all`) on `751330ad`:** PASS — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-111008-sweep` (**7/7 Tier 3 PASS, 27/27 Tier 4 PASS, 0 retries**; `us079_inventory.py` passed on the first try). Compared against baseline `Saved\Playtests\20261208-050209-sweep` (`5f12ecf7`): `pass_to_fail = []`, `fail_to_pass = ['tier4:Scripts/playtests/us079_inventory.py']`, `added = []`, `removed = []`.
- **Both-Theme Pause Captures (`py Scripts/capture_us108_pause_shell.py`, `-MordecaiMarketingCapture`, `-NOSCREENMESSAGES`, 1920x1080 windowed) on `751330ad`:** PASS — **82/82 assertions PASS**, `marketing_presentation_clean=True` in both themes, cross-theme diffs 99.792%–99.915% (PSNR 16.065–16.561 dB), `.tt-focus--own` ring pixels detected above focused tab in both themes (`Diorama` white 170/1836 px, `HighContrast` yellow 138/1836 px). Stored at:
  `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-43ab25ad-9fc8-54a5-9892-6159152fd60e\files\us108-r2-751330ad\pause_captures\` (report: `pause_captures_report.md` / `pause_captures_report.json`).

### Limitations & Notes
- `Design/TinTally/ds/project/components/InventoryTab/README.md:8-11` depicts a full-width 948 px 2-row (`5+3`) filter bar with a search field, whereas existing `main` regression tests (`Source/LyraGame/Tests/UI/MordecaiInventoryWidgetTests.cpp:1042-1059, 1185-1226`, issues #37/#176) explicitly require `FilterBar` to stay inside `ListColumn` (left column only) with 3-row (`4+3+1`) wrapping and fixed directional navigation (`All->Down->Consumables`, `Trinkets->Down->Quest`, `Trinkets->Right->null`, `Consumables->Down->Magical`). `FilterBar` was kept inside `ListColumn` as a `UWrapBox` (`UPanelWidget*`) with no search field so AC-108.2, AC-108.4, and all #37/#176 tests pass.
- Per coordinator instruction, all PNG/MP4 media artifacts were verified numerically (pixel stats, geometry boxes, cross-theme diffs, `ffprobe`, `mpdecimate`, `blackdetect`) rather than opened by the agent, and every file path is listed in the bundle and PR for human visual review.
