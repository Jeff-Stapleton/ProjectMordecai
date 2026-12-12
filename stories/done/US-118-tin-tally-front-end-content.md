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
- [x] Tier 1: project compiles (`LyraEditor Win64 Development` + `LyraGame Win64 Shipping`); ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0: 1079/1079)
- [x] Tier 2: PIE smoke tests pass (`py Scripts/run_pie_verify.py`: 26/26 PASS; `verify_pie_front_end.py` on `L_LyraFrontEnd`: 51/51 PASS); direct-call checks labeled `[LOGIC]`
- [x] Content: every `.uasset`/`.umap` this story creates or changes is saved and committed in this branch (16 LFS assets, 0 unsmudged pointers); `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST (`9d39a84808`), then a fresh package of that commit: `py Scripts/package_playtest.py` exits 0 (`dirty: false`)
- [x] `py Scripts/playtest_boot.py --frontend` exits 0 — never `--allow-stale`
- [x] Input-driven ACs: `py Scripts/playtest_story.py US-118` exits 0 on that same package; `py Scripts/playtest_story.py US-118 --lint` exits 0; every input-driven AC is accepted (5/5)
- [x] Media verified numerically per 2026-11-26 `"DECIDED (coordinator for Jeff): media viewing"` in `Specs/design_decisions_log.md` (builders verify numerically; coordinator views and describes all screenshots/video in the evidence bundle)
- [x] Evidence run dirs are in Completion Notes and the closing `[US-118]` commit body; closing commit touches only `stories/`
- [x] Pushed; story moved to `stories/done/` after all checks passed

## Completion Notes

### PM Calls Logged (2026-12-11 — PM call (coordinator for Jeff), corrected Round 2)
- **P1:** Author the toy-island-in-a-display-case backdrop under `/MordecaiCore/` (`L_MordecaiFrontEndBackdrop`, referenced by `L_LyraFrontEnd`), using `world-*`/`biome-*` token colors from `Design/TinTally/ds/tokens.json` (no ad-hoc `LinearColor`), featuring the counting machine relic with moss and a ticket (no invented stone Keep, pines, or lantern), post-process vignette/light pool (no point lights), diorama camera at `-50°` pitch, `0°` yaw, `0°` roll, zero sway, zero Title dolly (ExpeditionSelect forward dolly-in only, zero yaw), framed strictly in the right-hand area with nothing of the island at `x < 980` (1920 px reference) behind the menus.
- **P2:** Point `B_LyraFrontendStateComponent` `MainScreenClass` to `UMordecaiTitleScreenWidget`; drop `W_LyraStartup` (`PressStartScreenClass`), `B_LoadRandomLobbyBackground`, and `GameFeatureAction_SplitscreenConfig` (#61).
- **P3:** Disable `ShooterCore`, `ShooterMaps`, `TopDownArena`, `ShooterExplorer`, `ShooterTests`, and `LyraExampleContent` in `ProjectMordecai.uproject` (keep plugin folders on disk); stop cooking `/Game/System/Playlists` (`DA_Frontend`, `DA_ExamplePlaylist`) and prove via pak/utoc listing or asset-registry inspection on the packaged build that `DA_Frontend`, `DA_ExamplePlaylist`, and `LyraExampleContent` are not cooked.
- **P4:** Keep `DA_Mordecai_Arena` untouched; add `DA_Mordecai_MovementTest` (`"MovementTestMap"` / `"An enemy-free floor with steps."`) and `DA_Mordecai_CombatTest` (`"CombatTestMap"` / `"A passive TestDummy and a fixed-cadence TestAttacker."`) under `/MordecaiCore/System/Playlists/` with `B_MordecaiArenaExperience`, `ExtraArgs` `bIsDevOnly=true`, and an explicit `DevSortOrder` field (no substring sort on `"Movement"`).
- **P5:** Keep Options and Credits disabled and non-focusable on TitleScreen until US-113+; never route to Lyra; reuse existing card thumbnails/placeholder treatment with no new `TileIcon` art.
- **P6:** Replace both `UBorder` hint bars on `UMordecaiTitleScreenWidget` and `UMordecaiExpeditionSelectScreen` with a `UCommonBoundActionBar` subclass (`UMordecaiBoundActionBar`) whose entry widget (`UMordecaiBoundActionButton`) wraps `UMordecaiKeycapWidget` (falling back only when no router exists, reading secondary keycaps from bound rows).
- **P7:** Reuse US-109's `UMordecaiConfirmationDialog` on `UI.Layer.Modal` (`"Quit to desktop?"`, `"The Tally will keep count."`, `"Yes"` / `"No"` with safe right primary focused; verb labels deferred to #247), restoring focus on Cancel to whichever Title tag (`Play` or `Quit`) opened the dialog.
- **P8:** Author cooked `/MordecaiCore/UI/TinTally/DT_LoadingTips` (`FMordecaiLoadingTipRow`) with **exactly the four LoadingScreen card tips** (`Tip_Pickup`, `Tip_Inventory`, `Tip_HeavyAttack`, `Tip_Stamina`) matching `Specs/control_bindings_v1.1.md`, loaded by `UMordecaiLoadingScreenWidget`.

### Playable Status
- `front_end_menu` — **PLAYABLE (input)** (see Round 2 verification evidence below)

### Verification Evidence (Round 1 historical record @ `9d39a84808`, superseded by Round 2)
- Round 1 runs (`Saved/Playtests/20261211-182406-boot`, `Saved/Playtests/20261211-182439-boot`, `Saved/Playtests/20261211-182406-story-us118/summary.md`, `Saved/Playtests/20261211-182425-us118`, `Saved/Playtests/20261211-183048-us104_frontend`, `Saved/Playtests/20261211-183056-us109_dialogs`, store folder `us118-9d39a848`) were audited as CHANGES REQUESTED in Round 2; Round 2 clean-tree ladder evidence at the final commit replaces them below.
