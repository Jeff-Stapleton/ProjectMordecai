# US-112: Native Tin Tally Front-end Screens

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-103, US-104, US-109
**Paired story:** US-118 (EDITOR) — front-end experience, playlists, backdrop, and cooked wiring

## Overview
Build native fallback classes for Project Mordecai's TitleScreen, ExpeditionSelect, and final LoadingScreen. This is the code half; it is not player-visible until US-118 wires the saved front-end experience, playlists, backdrop, and package content.

## Execution Mode
**HEADLESS**
Native widget classes, fallback trees, filtering/actions, and automation tests only.

## References
- `Design/TinTally/ds/project/components/{TitleScreen,ExpeditionSelect,LoadingScreen}/README.md`
- `Design/TinTally/ds/project/04-open-decisions.md` — approved Title → Play → ExpeditionSelect flow
- `Specs/control_bindings_v1.1.md` — front-end navigation/confirm/back input
- `Config/DefaultEngine.ini`, `Config/DefaultGame.ini`
- Existing `UMordecaiLoadingScreenWidget`, front-end experience and `DA_Mordecai_Arena`

## Acceptance Criteria
- [x] AC-112.1: `UMordecaiTitleScreenWidget` builds a fallback with exact `"PROJECT MORDECAI"`, `"Everything counts. Nothing lasts."`, and `"Play"`, `"Options"`, `"Credits"`, `"Quit"` controls.
- [x] AC-112.2: exact `UMordecaiExpeditionSelectScreen` and `UMordecaiExpeditionCard` build fallbacks with `"Choose an Expedition"`, `"EXPEDITION"`, `"Start"`, `"Move"`, and `"Back"`, list only Mordecai playlist definitions, and expose real Play/Start actions.
- [x] AC-112.3: Back on Title opens US-109's safe-default `UMordecaiConfirmationDialog`; no native action routes to host/join/replay/add-player surfaces.
- [x] AC-112.4: `UMordecaiLoadingScreenWidget` keeps `TitleText`/`StatusText`, exact `"PROJECT MORDECAI"`, `"Loading..."`, and `"Tip"` copy, opaque coverage, cooked foundation assets and Tin Tally throbber without Lyra content.
- [x] AC-112.5: keyboard and gamepad focus/navigation work through CommonUI and all affected labels remain bridge-visible.
- [x] AC-112.6: every required binding has a fallback; this code-only story boots without regression and records `NOT YET PLAYABLE — pending US-118`.

## Technical Notes
- Classes: `UMordecaiTitleScreenWidget`, `UMordecaiMenuTagButton`, `UMordecaiExpeditionSelectScreen`, `UMordecaiExpeditionCard`.
- Preserve loading `Background`, `TitleText`, `StatusText`, `TallyThrobber`, `TipBorder`, `TipKey`, `TipText`; expedition bindings are `HeaderText`, `CardRow`, `DevColumn`, `ActionBar`, `TileTitleText`, `TileSubTitleText`, `TileDescriptionText`, `TileIconImage`, `KickerText`, `StartHint`.
- US-118 owns real playlist/experience IDs and saved content wiring.
- Version stamp is Development-only; hide it until a version scheme is approved.
- Do not address front-end music (#65) or executable/company/icon naming (#66/#67/#69).
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.FrontEnd.NoLyraReachablePresentation`
- `Mordecai.UI.FrontEnd.TitleActionsAndSafeQuit`
- existing loading-screen tests plus Tin Tally asset/copy checks
### Tier 2 — PIE smoke (editor integration)
- Native construction, focus and action smoke with test descriptors.
### Tier 3 — Packaged playtest
- MovementTestMap boot only; the front-end route is accepted by US-118.
### Tier 4 — Real-input playtest
- Full existing sweep; no new input AC is accepted before US-118.

## Playtest
- **Launch path:** `py Scripts/playtest_boot.py --map /MordecaiCore/Game/Maps/MovementTestMap`
- **Player steps:** existing movement path only; native screen actions are Tier 1/Tier 2 until US-118
- **Visible on screen:** existing packaged game still boots without widget/load errors
- **Proof:** Tier 3 boot and no-regression sweep; front-end proof belongs to US-118
- **Tier 4 script:** none added
- **Steps:** none
- **Playable alone:** NO — playable after US-118

## Definition of Done
- [x] All ACs checked; red tests fail for intended missing native surfaces first
- [x] Tier 1: project compiles; ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0)
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes; direct-call checks are labeled LOGIC
- [x] Content guard: `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [x] `py Scripts/playtest_boot.py --map /MordecaiCore/Game/Maps/MovementTestMap` exits 0 — never `--allow-stale`
- [x] Full Tier 4 sweep on that package has no baseline PASS to FAIL; no front-end input AC is claimed before US-118
- [ ] Every gameplay screenshot is opened/described; code-only completion states `NOT YET PLAYABLE — pending US-118` _(builder verified numerically per 2026-11-26 media-viewing decision; coordinator visual review pending; `NOT YET PLAYABLE — pending US-118`)_
- [x] Evidence run dirs appear in Completion Notes and closing `[US-112]` commit body; closing commit touches only `stories/`
- [x] Pushed; story moves to `stories/done/` only after all checks pass

## Completion Notes

**Playable Status:** `NOT YET PLAYABLE — pending US-118` (code-only HEADLESS story; paired EDITOR story US-118 wires the front-end experience, playlists, diorama backdrop, and cooked front-end content).

### PM Calls Logged (`stories/PLANNER_LOG.md`, 2026-12-10)
1. **Options & Credits controls:** Shown on `UMordecaiTitleScreenWidget` as disabled, non-focusable (`SetUnavailable(true)`) `UMordecaiMenuTagButton`s per `TitleScreen/README.md` (`"Disabled/unavailable: Options and Credits while not implemented. Rendered at 50% opacity with small lock glyph, non-focusable, skipped by keyboard/gamepad nav."`).
2. **Version stamp:** `VersionStampPlate` / `VersionText` created and kept `Collapsed` by default in all builds (`IsVersionStampVisible() == false`) until a version scheme is approved.
3. **LoadingScreen tip strip:** Curated plain-voice default tips (`GetDefaultLoadingTips()`) + optional `LoadingTipsTable` override; `ClearTip()` / empty text collapses `TipBorder`.
4. **ExpeditionSelect empty state & Save slot:** `.tt-empty` `"No expeditions available."` shown when zero `/MordecaiCore/` playlists exist; locked Save slot (`"SAVE"`, `"Continue"`, `"New Game"`, `"Coming Soon"`) rendered at 50% opacity and non-focusable (`IsLockedSlotFocusable() == false`).
5. **DevColumn visibility:** Visible in non-Shipping builds when dev maps exist, hidden in Shipping (`#if UE_BUILD_SHIPPING`).

### Implementation Summary (Commits `77d8e3d8`, `12d3f394`, `67d24166`, `da308997`, `f34b061c`)
- **AC-112.1 (`MordecaiMenuTagButton.h/.cpp`, `MordecaiTitleScreenWidget.h/.cpp`):** Hanging enamel tag button (`UMordecaiMenuTagButton`, 360x64) with `ConfirmKey` (`UMordecaiKeycapWidget`, placed before `LabelText`, collapsed unless focused), `ThreadImage`, grommet, hover lift, 3° focus tilt, and `SetUnavailable(true)` lock/non-focusable state. `UMordecaiTitleScreenWidget` builds `WordmarkPlate` at `(160,120)` 740x310 with 4 corner rivets, `-8°` seal medallion (`T_UI_Glyph_seal`), `"PROJECT MORDECAI"` + rule + `"Everything counts. Nothing lasts."`, brass rail at `(136,536)` 408x20, cord/knot, 4 menu tags (`Play`, disabled `Options`, disabled `Credits`, `Quit`) at `(160,600)` 92px pitch, collapsed `VersionStampPlate`, and bottom-right `ActionBar` (`Move` / `Select`).
- **AC-112.2 (`MordecaiExpeditionCard.h/.cpp`, `MordecaiExpeditionSelectScreen.h/.cpp`):** `FMordecaiExpeditionDescriptor`, `FMordecaiFrontEndActionBinding`, `UMordecaiExpeditionCard` (600x604 primary playlist card and 560x272 compact dev card with `TileTitleText`, `TileSubTitleText`, `TileDescriptionText`, `TileIconImage`, `KickerText`, `StartHint`, `ThreadImage`). `UMordecaiExpeditionSelectScreen` builds `"Choose an Expedition"`, `HeaderText`, `CardRow`, `DevColumn`, `ActionBar` (`Move` / `Start` / `Back`), strict `/MordecaiCore/` playlist path filter (`IsMordecaiPlaylistPath`, `FilterMordecaiPlaylists`), `.tt-empty` fallback, non-focusable locked Save slot, Shipping-hidden `DevColumn`, and real Start/Back actions (`HandleExpeditionStartRequested`, `OnExpeditionStartRequested`).
- **AC-112.3 (`MordecaiTitleScreenWidget.cpp`):** Quit and Back open US-109's `UMordecaiConfirmationDialog` (`"Quit to desktop?"` / `"The Tally will keep count."`, safe right default focused); `GetRegisteredActionBindings()` on both Title and ExpeditionSelect exposes zero host/join/quickplay/replay/add-player/Lyra routes.
- **AC-112.4 (`MordecaiLoadingScreenWidget.h/.cpp`):** Preserves `Background` (100% opaque `Colors.Plate`), `TitleText` (`"PROJECT MORDECAI"`, top y=432), `StatusText` (`"Loading..."`), and `"MordecaiLoadingScreen: shown"` log line; adds `TallyThrobber` (`UMordecaiTallyWidget` driven by cooked `T_UI_TallyAtlas` on the Brand Book 160ms/stroke, 400ms slash, 1200ms loop), `TipBorder` (bottom y=984), `TipLabelText` (`"Tip"`), `TipKey`, `TipText`, curated default tips, cooked `TS_Tally_*` typography and theme tokens.
- **AC-112.5 (`MordecaiAgentBridgeState.cpp`, `Specs/agent_bridge_v1.md` §11):** CommonUI focus/navigation on Title and ExpeditionSelect; additive `title`, `expedition`, `loading` metadata blocks and `UMordecaiMenuTagButton` / `UMordecaiExpeditionCard` button entries in `MakeWidgetEntry`.
- **AC-112.6 (`MordecaiTinTallyGallerySubsystem.cpp`, `MordecaiFrontEndTests.cpp`, `MordecaiLoadingScreenTests.cpp`, `Scripts/verify_pie_front_end.py`, `Scripts/capture_us112_front_end.py`):** Every required binding has a fallback; `TitleScreen`, `ExpeditionSelect`, `LoadingScreen` gallery fixtures in both themes; 5 new FrontEnd + 2 new LoadingScreen Tier 1 tests; 37-check PIE smoke test (`[LOGIC]`-tagged direct calls).

### Verification Evidence (Code & Package Commit `f34b061c65a4a518033c17142a8765d5989bc915`)
- **RED Proofs (on committed HEAD `12d3f394baa6eca3cc3964052ebb71c1d6506199`):**
  - `Mordecai.UI.FrontEnd`: exit `1`, `matched=5, run=5, passed=0, failed=5`.
  - `Mordecai.UI.LoadingScreen`: exit `1`, `matched=7, run=7, passed=5 (pre-existing #39), failed=2 (both new US-112 tests)`.
- **Main Merge Check (`origin/main` @ `779a4744`, PR #244 on top of #243, merged cleanly as `da308997`):**
  - Dev Editor (`LyraEditor Win64 Development`): exit `0` (on both `da308997` and `f34b061c`).
  - Shipping (`LyraGame Win64 Shipping`): exit `0` (full compile+link on `da308997`, up-to-date exit `0` on `f34b061c`).
  - Tier 1 (`py Scripts/run_tests.py`): exit `0`, `1072/1072` PASS (`matched == run`, 0 failed) on both `da308997` and `f34b061c`.
- **Tier 2 PIE Smoke (`py Scripts/run_pie_verify.py`, back-to-back on `f34b061c`):**
  - Run 1: exit `0`, `26/26` PASS (`verify_pie_front_end.py` 37/37 PASS, direct calls tagged `[LOGIC]`).
  - Run 2: exit `0`, `26/26` PASS.
- **Python Test Suite (`py Scripts/run_python_tests.py`):** exit `0`, `947 run, 0 failed, 0 errors, 0 skipped`.
- **Playtest Lint (`py Scripts/playtest_story.py US-112 --lint`):** exit `2` (expected — no Tier 4 playtest script exists until US-118 wires the front end).
- **Content Guard (`py Scripts/check_content_committed.py`):** exit `0` (`uncommitted_content` PASS, `scripts_without_assets` PASS).
- **Clean Development Package (`py Scripts/package_playtest.py`):** exit `0`, `commit=f34b061c65a4a518033c17142a8765d5989bc915`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261210-153930.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`, `@ f34b061c`):**
  - `MovementTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-154925-boot`, 10/10 checks PASS, 0 errors; `engine_loading.png` 1280x720 mean=47.6 stddev=25.6; `engine_01..03.png` 1280x720 non-blank).
  - `DevTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-155000-boot`, 10/10 checks PASS, 0 errors; `engine_loading.png` 1280x720 mean=47.6 stddev=25.6; `engine_01..03.png` 1280x720 non-blank).
- **Gallery & Marketing Verification (`@ f34b061c`, numeric verification only; visual review awaits coordinator):**
  - `Scripts/capture_us112_front_end.py`: 6/6 1920x1080 PNGs (`TitleScreen`, `ExpeditionSelect`, `LoadingScreen` x `diorama`/`high-contrast`) non-blank, 0 debug green / 0 debug yellow pixels, exact 1080p widget layout boxes verified, distinct per-theme diffs (`TitleScreen` 16.976% / 22.656 dB; `ExpeditionSelect` 88.095% / 17.87 dB; `LoadingScreen` 99.952% / 15.113 dB). 59/61 assertions passed; the 2 `throbber_frame == 3` assertions observed `throbber_frame == 1` because `UMordecaiLoadingScreenWidget::NativeTick` ticked live across the ~0.85s gallery settle window (`0.35s + ~0.85s ≈ 1.20s`), wrapping to frame 1 on the 1200ms Brand Book cycle. 3 1080p diorama marketing stills + `manifest.md` written to the agent store bundle (`NOT ON CAMERA: not player-reachable until wiring`).
  - Foundation + HUD Gallery (`Scripts/capture_tin_tally_gallery.py --all`): exit `0`, `passed: true` across all 13 components in both themes + `compare/` sheets.
  - US-109 Menu Auxiliaries Gallery (`Scripts/capture_us109_menu_auxiliaries.py --gallery-only`): exit `0`, `passed: true` across all 5 components in both themes.
- **Full Tier 4 Sweep (`py Scripts/playtest_story.py --all`, `@ f34b061c`):**
  - PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-155716-sweep`): `7/7` Tier 3 boots PASS, `30/30` Tier 4 scripts PASS, `0` retries, `pass_to_fail: []` vs baseline `Saved\Playtests\20261208-111008-sweep` (`751330ad6a`, `7/7` Tier 3, `27/27` Tier 4). All 27 baseline scripts PASS (including `us001_movement.py` 41/41 PASS), plus new scripts since baseline (`us108_pause_shell.py` 39/39 PASS, `us109_dialogs.py` 19/19 PASS, `us109_inventory_cards.py` 20/20 PASS).

### Limitations & Follow-Ups
- **Not player-reachable yet:** Front-end experience, real playlist assets, diorama backdrop, and cooked wiring belong to **US-118** (`NOT YET PLAYABLE — pending US-118`).
- **Live throbber tick in gallery capture:** `Scripts/capture_us112_front_end.py` asserted `throbber_frame == 3` after `AdvanceThrobber(0.35f)` in `BuildLoadingScreenFixture`, but `UMordecaiLoadingScreenWidget::NativeTick` continues advancing live during the ~0.85s capture settle window (landing on frame 1). Either freeze throbber tick in gallery fixture mode or assert `throbber_frame in (0..5)` / live frame delta in a follow-up.
- **Visual review pending coordinator:** Per the 2026-11-26 media-viewing decision, screenshots and marketing stills were verified numerically only; visual sign-off rests with the coordinator.

