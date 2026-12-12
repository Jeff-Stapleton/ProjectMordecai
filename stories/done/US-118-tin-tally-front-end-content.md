# US-118: Tin Tally Front-end Content and Backdrop

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-112
**Paired story:** US-112 (HEADLESS) — native front-end screens

## Overview
Wire US-112's native screens into the saved front-end experience, replace the Lyra lobby with the Tin Tally toy-island backdrop, and remove sample shooter/party content from the shipped package. The player receives the complete Title → ExpeditionSelect → LoadingScreen → Mordecai arena path.

## Execution Mode
**EDITOR**
The story changes/saves the front-end experience, playlist/card/icon and backdrop/map content.

## References
- `Design/TinTally/ds/project/components/{TitleScreen,ExpeditionSelect,LoadingScreen}/README.md`
- `Design/TinTally/ds/project/04-open-decisions.md` — approved front-end flow
- `Specs/control_bindings_v1.1.md` — navigation/confirm/back input
- Existing `L_LyraFrontEnd`, `B_LyraFrontEnd_Experience`, `DA_Mordecai_Arena`

## Acceptance Criteria
- [x] AC-118.1: the saved front-end experience uses `UMordecaiTitleScreenWidget`; title copy is exactly `"PROJECT MORDECAI"`, `"Everything counts. Nothing lasts."`, `"Play"`, `"Options"`, `"Credits"`, and `"Quit"`; Play pushes `UMordecaiExpeditionSelectScreen`.
- [x] AC-118.2: the front-end map shows the reviewed toy-island/display-case backdrop with no Lyra sci-fi lobby, character, logo, UE roundel, machine/online identity, build stamp or ADD PLAYER.
- [x] AC-118.3: Lyra sample shooter/party modes are removed from the shipped package, not merely hidden from the card list; no host/join/replay route remains reachable.
- [x] AC-118.4: real keyboard/gamepad input selects `"Play"` and the real playlist fields `"Mordecai Arena"`, `"Dev test arena"`, and `"Project Mordecai diorama arena (DevTestMap)"`; the screen uses `"Choose an Expedition"`, `"EXPEDITION"`, `"Start"`, `"Move"`, and `"Back"`; loading shows exact `"PROJECT MORDECAI"`, `"Loading..."`, and `"Tip"` before `B_MordecaiArenaExperience`.
- [x] AC-118.5: Back on Title opens the safe-focused Mordecai quit dialog; cancelling returns focus to the correct tag.
- [x] AC-118.6: TitleScreen, ExpeditionSelect, LoadingScreen and backdrop pass packaged visual review in both themes; every asset is saved/committed and content guard passes.
- [x] AC-118.7 (deferred from US-112 per D1/D10/D11): AC-112.5 real-input keyboard and gamepad navigation across Title and ExpeditionSelect (including dev-column Up/Down and Left/Right columns), bridge-visible labels on all interactive front-end controls, replacing the `UBorder` hint bars on TitleScreen and ExpeditionSelect with `UCommonBoundActionBar`, and the real-input Tier 4 front-end playtest script (`Scripts/playtests/us118_front_end.py`) passing on the packaged build (`--lint` exit 0).

## Technical Notes
- Preserve authoritative playlist/map/experience IDs and cooker scan paths.
- Asset scripts must be idempotent and save every changed package.
- #68's global `B_LyraDefaultExperience` fallback is outside this story; do not claim it.
- Audio #65 and executable/company/icon #66/#67/#69 remain outside scope.
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.FrontEnd.SavedMainScreenAndPlaylist`
- `Mordecai.UI.FrontEnd.SampleModesNotShipped`
- existing loading-screen tests
### Tier 2 — PIE smoke (editor integration)
- Front-end map/backdrop, main class, playlist resolution, focus and loading widget.
### Tier 3 — Packaged playtest
- `py Scripts/playtest_boot.py --frontend` plus loading and arena captures.
### Tier 4 — Real-input playtest
- New `Scripts/playtests/us118_front_end.py` navigates Title → Play → Mordecai Arena → arena; a second path opens/cancels Quit.

## Playtest
- **Launch path:** `py Scripts/playtest_boot.py --frontend`; Tier 4 `py Scripts/playtest_story.py US-118`
- **Player steps:** navigate to Play; select arena; observe loading/arena; relaunch; Back; cancel Quit
- **Visible on screen:** Mordecai title/backdrop/expedition/loading only, then the Mordecai arena/HUD
- **Proof:** Tier 3 front-end boot, Tier 4 experience and focus checks, both-theme preview comparisons
- **Tier 4 script:** `Scripts/playtests/us118_front_end.py` with fake-bridge tests
- **Steps:**

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `title_ready_kbm` | boot L_LyraFrontEnd -> UMordecaiTitleScreenWidget visible with exact copy, zero Lyra/hostname/ue5-cl/show replay text, Options/Credits disabled & non-focusable, Play focused, non-fallback UCommonBoundActionBar entries ('Move', 'Select'), and P1 backdrop bounds (pitch -50/yaw 0/roll 0, relic present, island on screen at x>=980) | AC-118.1, AC-118.2, AC-118.7, US-112:AC-112.5 |
| 2 | `title_no_wrap` | TitleScreen Up on Play stays Play (no wrap); Down twice stays Quit (no wrap); Up returns to Play | AC-118.7, US-112:AC-112.5 |
| 3 | `title_nav_kbm_and_pad` | KBM Down/Up and Gamepad D-pad Down/Up move focus Play <-> Quit skipping disabled tags and switch CommonInput between MouseAndKeyboard and Gamepad | AC-118.7, US-112:AC-112.5 |
| 4 | `title_quit_cancel_from_play` | with Play focused, tap Escape -> UMordecaiConfirmationDialog opens with safe button ('No') focused; tap Escape -> dialog closes and focus returns to Play | AC-118.5 |
| 5 | `title_quit_cancel_from_quit` | navigate to Quit (non-default tag), tap Gamepad B -> UMordecaiConfirmationDialog opens with safe button ('No') focused; tap Gamepad B -> dialog closes and focus returns to Quit | AC-118.5 |
| 6 | `open_expedition_select` | navigate to Play and press Gamepad A -> UMordecaiExpeditionSelectScreen opens with exact header, 'Mordecai Arena' playlist fields, non-focusable locked slot, exact P4 dev cards in order ('MovementTestMap', 'CombatTestMap'), non-duplicated non-fallback UCommonBoundActionBar ('Move', 'Start', 'Back'), and ExpeditionSelect P1 backdrop bounds (pitch -50, island on screen at x>=980) | AC-118.1, AC-118.2, AC-118.4, AC-118.7, US-112:AC-112.5 |
| 7 | `expedition_nav_columns_and_dev` | KBM & Gamepad Left/Right navigate between primary and dev columns and Up/Down navigate inside the dev column, returning to Mordecai Arena | AC-118.7, US-112:AC-112.5 |
| 8 | `expedition_back_to_title` | press Gamepad B on ExpeditionSelect -> returns cleanly to UMordecaiTitleScreenWidget with focus DIRECTLY on Play (no Up workaround); Gamepad A re-opens ExpeditionSelect; Escape returns DIRECTLY to Play; Enter re-opens ExpeditionSelect on Mordecai Arena | AC-118.4, AC-118.7, US-112:AC-112.5 |
| 9 | `start_arena_and_loading` | press Gamepad A on Mordecai Arena -> transitions through UMordecaiLoadingScreenWidget ('Project Mordecai', 'Loading...', 'Tip', exact 4 card tips) into DevTestMap with B_MordecaiArenaExperience, live player pawn, Combat HUD, and game.log relic + loading proof | AC-118.2, AC-118.4, US-112:AC-112.5 |
| 10 | `path_b_relaunch` | relaunch L_LyraFrontEnd (Path B) -> TitleScreen opens, Back cancels Quit dialog, Gamepad A enters ExpeditionSelect, Gamepad B returns directly to Play | AC-118.4, AC-118.5, AC-118.7, US-112:AC-112.5 |

- **Playable alone:** YES with US-112

## Definition of Done
- [x] All ACs checked off
- [x] Tier 1: project compiles (`LyraEditor Win64 Development` + `LyraGame Win64 Shipping`); ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0: `1120 == 1120` matched == run, 0 failed); `py Scripts/run_python_tests.py` exits 0 (`1022 run, 0 failed, 0 errors, 0 skipped`)
- [x] Tier 2: PIE smoke tests pass twice back-to-back (`py Scripts/run_pie_verify.py`: `26/26 PASS` x2; `verify_pie_front_end.py` on `L_LyraFrontEnd`: `54/54 PASS` x2); direct-call checks labeled `[LOGIC]`
- [x] Content: every `.uasset`/`.umap` this story creates or changes is saved and committed in this branch (0 unsmudged LFS pointers); `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST (`9d846e514b`, post-merge with `origin/main` `a5320fbb` / US-110 PR #245), then a fresh `--clean` package of that commit: `py Scripts/package_playtest.py --clean` exits 0 (`dirty: false`, `source_changed_during_build: false`)
- [x] `py Scripts/playtest_boot.py --frontend` (plus `DevTestMap`, `MovementTestMap`) exits 0 — never `--allow-stale`
- [x] Input-driven ACs: `Scripts/playtests/us118_front_end.py` exits 0 on that same package (`6/6 PASS, 6 accepted`: `AC-118.1`, `AC-118.2`, `AC-118.4`, `AC-118.5`, `AC-118.7`, `US-112:AC-112.5`); `py Scripts/playtest_story.py US-118 --lint` (and `US-112`, `US-109`, `US-110`) exits 0
- [x] Media verified numerically per 2026-11-26 `"DECIDED (coordinator for Jeff): media viewing"` in `Specs/design_decisions_log.md` (builders verify numerically; coordinator views and describes all screenshots/video in the evidence bundle)
- [x] Evidence run dirs are in Completion Notes and the closing `[US-118]` commit body; closing commit touches only `stories/`
- [x] Pushed; story in `stories/done/` after all checks passed

## Completion Notes

### PM Calls Logged (2026-12-11 — PM call (coordinator for Jeff), corrected Round 2)
- **P1:** Author the toy-island-in-a-display-case backdrop under `/MordecaiCore/` (`L_MordecaiFrontEndBackdrop`, referenced by `L_LyraFrontEnd`), using `world-*`/`biome-*` token colors from `Design/TinTally/ds/tokens.json` (no ad-hoc `LinearColor`), featuring the counting machine relic with moss and a ticket (no invented stone Keep, pines, or lantern), post-process vignette/light pool (no point lights), diorama camera at `-50°` pitch, `0°` yaw, `0°` roll, zero sway, zero Title dolly (ExpeditionSelect forward dolly-in only, zero yaw), framed strictly in the right-hand area with nothing of the island at `x < 980` (1920 px reference) behind the menus.
- **P2:** Point `B_LyraFrontendStateComponent` `MainScreenClass` to `UMordecaiTitleScreenWidget`; drop `W_LyraStartup` (`PressStartScreenClass`), `B_LoadRandomLobbyBackground`, and `GameFeatureAction_SplitscreenConfig` (#61).
- **P3:** Disable `ShooterCore`, `ShooterMaps`, `TopDownArena`, `ShooterExplorer`, `ShooterTests`, and `LyraExampleContent` in `ProjectMordecai.uproject` (keep plugin folders on disk); stop cooking `/Game/System/Playlists` (`DA_Frontend`, `DA_ExamplePlaylist`) and prove via pak/utoc listing on the packaged build that `DA_Frontend`, `DA_ExamplePlaylist`, and `LyraExampleContent` are not cooked.
- **P4:** Keep `DA_Mordecai_Arena` untouched; add `DA_Mordecai_MovementTest` (`"MovementTestMap"` / `"An enemy-free floor with steps."`) and `DA_Mordecai_CombatTest` (`"CombatTestMap"` / `"A passive TestDummy and a fixed-cadence TestAttacker."`) under `/MordecaiCore/System/Playlists/` with `B_MordecaiArenaExperience`, `ExtraArgs` `bIsDevOnly=true`, and an explicit `DevSortOrder` field (no substring sort on `"Movement"`).
- **P5:** Keep Options and Credits disabled and non-focusable on TitleScreen until US-113+; never route to Lyra; reuse existing card thumbnails/placeholder treatment with no new `TileIcon` art.
- **P6:** Replace both `UBorder` hint bars on `UMordecaiTitleScreenWidget` and `UMordecaiExpeditionSelectScreen` with a `UCommonBoundActionBar` subclass (`UMordecaiBoundActionBar`) whose entry widget (`UMordecaiBoundActionButton`) wraps `UMordecaiKeycapWidget` (falling back only when no router exists, reading secondary keycaps from bound rows).
- **P7:** Reuse US-109's `UMordecaiConfirmationDialog` on `UI.Layer.Modal` (`"Quit to desktop?"`, `"The Tally will keep count."`, `"Yes"` / `"No"` with safe right primary focused; verb labels deferred to #247), restoring focus on Cancel to whichever Title tag (`Play` or `Quit`) opened the dialog.
- **P8:** Author cooked `/MordecaiCore/UI/TinTally/DT_LoadingTips` (`FMordecaiLoadingTipRow`) with **exactly the four LoadingScreen card tips** (`Tip_Pickup`, `Tip_Inventory`, `Tip_HeavyAttack`, `Tip_Stamina`) matching `Specs/control_bindings_v1.1.md`, loaded by `UMordecaiLoadingScreenWidget`.

### Playable Status
- `front_end_menu` — **PLAYABLE (input)** (Tier 4 `Saved/Playtests/20261212-013002-us118/report.md`, `Saved/Playtests/20261212-015659-us118/report.md`, `Saved/Playtests/20261212-013022-us104_frontend/report.md`, `Saved/Playtests/20261212-013030-us109_dialogs/report.md` + Tier 3 `Saved/Playtests/20261212-012945-boot/report.md` @ `9d846e514b`)

### Verification Evidence — Round 2 Post-Merge Final (`9d846e514bf433abb01b2ac9bc526fe41c84538b`, `dirty: false`)
Merged `origin/main` (`a5320fbbbc8747f689fa5f33e15fb94275d4fa56`, US-110 PR #245) cleanly as `9d846e514b` (no rebase, no amend, no force-push), preserving US-110's `(4,2,4,6)`/`(4,4,4,4)` front-end gamepad padding, `MakeWidgetEntry`, and both sides' decision log entries. Agent-store evidence bundle: `us118-round2-9d846e51/` (with `SHA256SUMS` over every file).

- **Builds & Tier 1 (`logs/build_editor.log`, `logs/build_shipping.log`, `logs/tier1_tests.log`, `logs/python_tests.log`, `logs/lint.log`):**
  - `LyraEditor Win64 Development`: PASS (exit 0).
  - `LyraGame Win64 Shipping`: PASS (exit 0).
  - Tier 1 C++ (`py Scripts/run_tests.py`): PASS (exit 0) — `Found 1120 automation tests based on 'Mordecai'`, `1120 started`, `1120 passed`, `0 failed` (`matched == run` per #218).
  - Python tooling (`py Scripts/run_python_tests.py`): PASS (exit 0) — `1022 run, 0 failed, 0 errors, 0 skipped`.
  - Lints & guards: `playtest_story.py --lint` for `US-118`, `US-112`, `US-109`, `US-110` all exit 0; `check_content_committed.py` exit 0; `git lfs ls-files` 0 unsmudged pointers.
- **Tier 2 PIE x2 Back-to-Back (`logs/tier2_pie_run{1,2}_{devtest,frontend}.log`):**
  - Run 1: DevTestMap `26/26 PASS` (exit 0); `L_LyraFrontEnd` (`front_end`) `54/54 PASS` (exit 0).
  - Run 2 (`--no-launch`): DevTestMap `26/26 PASS` (exit 0); `L_LyraFrontEnd` (`front_end`) `54/54 PASS` (exit 0). Editor closed before packaging.
- **Fresh `--clean` Package (`logs/package_clean.log`, `build_info.json`):**
  - `py Scripts/package_playtest.py --clean` exit 0; `commit=9d846e514bf433abb01b2ac9bc526fe41c84538b`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved/Playtests/package-20261212-012314.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`):**
  - DevTestMap (`Saved/Playtests/20261212-012908-boot`, `logs/tier3_boot_devtest.log`): PASS (exit 0, `B_MordecaiArenaExperience`).
  - MovementTestMap (`Saved/Playtests/20261212-012928-boot`, `logs/tier3_boot_movement.log`): PASS (exit 0, `B_MordecaiArenaExperience`).
  - Front End (`Saved/Playtests/20261212-012945-boot`, `logs/tier3_boot_frontend.log`): PASS (exit 0, `B_LyraFrontEnd_Experience`, `UMordecaiLoadingScreenWidget`).
- **Tier 4 Real-Input Playtests (`logs/tier4_us{118,104,109}.log`):**
  - `us118_front_end.py` (`Saved/Playtests/20261212-013002-us118`): **PASS (exit 0; 22/22 checks PASS, 6/6 ACs accepted: `AC-118.1`, `AC-118.2`, `AC-118.4`, `AC-118.5`, `AC-118.7`, `US-112:AC-112.5`; 0 log errors; 6 non-blank `bridge_01..06.png`)**. Title bounds `[1085,323,1687,810]` (`x>=980`), ExpeditionSelect bounds `[1089,314,1720,822]` (`x>=980`), pitch `(-50,0,0)`, 10 counting-machine relics, single non-fallback `UCommonBoundActionBar`, no-wrap, Gamepad A/B + KBM Enter/Esc direct focus on Play without Up-tap workaround, Path B relaunch, `DevTestMap` + `WBP_CombatHUD_C`, `UMordecaiLoadingScreenWidget` bridge + `game.log` tip proof.
  - `us104_frontend_keycaps.py` (`Saved/Playtests/20261212-013022-us104_frontend`): **PASS (exit 0; 2/2 ACs accepted, 0 log errors, 3 non-blank `bridge_01..03.png`)**.
  - `us109_dialogs.py` (`Saved/Playtests/20261212-013030-us109_dialogs`): **PASS (exit 0; 1/1 AC accepted, title no-wrap + KBM/Gamepad safe quit cancel, 0 log errors, 6 non-blank `bridge_01..06.png`)**.
- **Packaged Proofs (`packaged_proofs/packaged_proofs_report.json`, `logs/packaged_proofs.log`):**
  - AC-118.3 pak/utoc inspection (`packaged_proofs/pak_utoc_proof.log`): 1 `.pak`, 2 `.utoc` (`global.utoc`, `pakchunk0-Windows.utoc`), **0 hits** for `da_frontend`, `da_exampleplaylist`, `lyraexamplecontent`.
  - AC-118.2 real-level Diorama + HighContrast 1920x1080 backdrops (`packaged_proofs/backdrops/`): Title `[1084.7,322.6,1687.0,810.5]` (`x>=980`), ExpeditionSelect `[1096.9,298.5,1777.9,843.2]` (`x>=980`), camera `(-50,0,0)` FOV 60, 36 island actors, 10 `FE_Diorama_Relic_CountingMachine_*` actors, `chrome_diff_title=17.66`, `island_diff_title=0.26`, `chrome_diff_expedition=22.22`.
  - New US-118 gallery fixtures (`packaged_proofs/new_gallery_fixtures/`): 6/6 PASS (`FrontEndBackdrop`, `DevCards`, `BoundActionBar` x2 themes, 1920x1080 non-blank).
- **Marketing Capture (`marketing/manifest.md`, `marketing/manifest.json`, `logs/marketing_capture.log`):**
  - PASS (exit 0): 1920x1080 30 fps `yuv420p` clip `us118_frontend_flow.mp4` (`8.033s`, 241 frames, `mpdecimate = 227/241 = 0.941909 >= 0.90`, `blackdetect = []`, `arena_alive = true`, `hp = 61.0`, `arena_hud_present = true`) + 6 native 1920x1080 non-blank stills (`still_01_title_diorama.png` through `still_06_title_high_contrast.png`, `0` debug green, `0` top-band yellow).
- **Galleries (`galleries/`):**
  - `galleries/us112` (`capture_us112_front_end.py`): PASS (exit 0; all 6 sheets 1920x1080 non-blank, real packaged P4 dev copy).
  - `galleries/us109` (`capture_us109_menu_auxiliaries.py`): PASS (exit 0).
  - `galleries/us108` (`capture_us108_pause_shell.py`): PASS (exit 0).
  - `galleries/foundation_hud` (`tin_tally_gallery.py`): **26/26** Foundation + HUD captures PASS; US-110's 3 newly added components (`EnemyTag`, `DamageNumber`, `PickupLabel` x2) rendered cleanly (`reasons: []`) and failed only reference comparison because untracked `Design/TinTally/ds/build/shots/{EnemyTag,DamageNumber,PickupLabel}.{diorama,high-contrast}.png` are not present on this machine.
- **Full Sweep (`sweep/summary.md`, `sweep/baseline_comparison.json`, vs baseline `Saved/Playtests/20261208-111008-sweep`):**
  - Pre-merge clean sweep at `8d657421` (`Saved/Playtests/20261212-004245-sweep`, immediately before merging `origin/main` `a5320fbb`): **7/7 Tier 3 + 31/31 Tier 4 PASS, `pass_to_fail = []`** (including `us123_posture.py` PASS).
  - Post-merge sweep at `9d846e51` (`Saved/Playtests/20261212-014652-sweep`): **7/7 Tier 3 PASS + 32/33 Tier 4 PASS** (all front-end/UI/US-118/US-112/US-109/US-108/US-104/US-110 scripts PASS). Single regression vs baseline: `script_pass_to_fail = ["Scripts/playtests/us123_posture.py"]` (`knockdown` / `screenshot_knocked_down`), reproduced standalone (`Saved/Playtests/20261212-020350-us123`) — proven from `git diff a5320fbb^1 a5320fbb -- Scripts/playtests/us123_posture.py` + `bridge.jsonl` (`hp: 100->85->70->55->40->25->10->0`) to be caused by US-110 (`a5320fbb` on `main`) adding `_prepare_second_route()` inside `_break_by_parry()` (extra round-trip through `TestAttacker` drops HP `25->10->0` on this laptop); outside US-118 scope and left untouched.

### Verification Evidence (Round 1 historical record @ `9d39a84808`, superseded by Round 2)
- Round 1 runs (`Saved/Playtests/20261211-182406-boot`, `Saved/Playtests/20261211-182439-boot`, `Saved/Playtests/20261211-182406-story-us118/summary.md`, `Saved/Playtests/20261211-182425-us118`, `Saved/Playtests/20261211-183048-us104_frontend`, `Saved/Playtests/20261211-183056-us109_dialogs`, store folder `us118-9d39a848`) were audited as CHANGES REQUESTED in Round 2; replaced by the Round 2 post-merge clean-tree ladder above (`9d846e514b`).
