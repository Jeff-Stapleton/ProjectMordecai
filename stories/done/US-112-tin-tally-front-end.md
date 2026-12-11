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
- [ ] AC-112.5: keyboard and gamepad directional focus/navigation (hand-written `NativeOnKeyDown` navigation; no CommonUI directional routing or left-stick navigation claimed) and bridge-visible front-end labels — **code done, Tier 1 covered, Tier 4 acceptance in US-118** (PM call D1, 2026-12-10).
- [x] AC-112.6: every required binding has a fallback; this code-only story boots without regression and records `NOT YET PLAYABLE — pending US-118`.

## Technical Notes
- Classes: `UMordecaiTitleScreenWidget`, `UMordecaiMenuTagButton`, `UMordecaiExpeditionSelectScreen`, `UMordecaiExpeditionCard`, `UMordecaiTransparentButtonStyle`, `UMordecaiDashedLineWidget`.
- Preserve loading `Background`, `TitleText`, `StatusText`, `TallyThrobber`, `TipBorder`, `TipKey`, `TipText`; expedition bindings are `HeaderText`, `CardRow`, `DevColumn`, `ActionBar`, `TileTitleText`, `TileSubTitleText`, `TileDescriptionText`, `TileIconImage`, `KickerText`, `StartHint`.
- US-118 owns real playlist/experience IDs and saved content wiring.
- Version stamp is Development-only; hide it until a version scheme is approved.
- Do not address front-end music (#65) or executable/company/icon naming (#66/#67/#69).
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.FrontEnd.NoLyraReachablePresentation`
- `Mordecai.UI.FrontEnd.TitleActionsAndSafeQuit`
- `Mordecai.UI.FrontEnd.TitleFallbackTreeAndCopy`
- `Mordecai.UI.FrontEnd.ExpeditionSelectFallbackAndFiltering`
- `Mordecai.UI.FrontEnd.ExpeditionCardStartAndBackNavigation`
- existing loading-screen tests plus Tin Tally asset/copy/throbber/random-tip checks (`Mordecai.UI.LoadingScreen.*`)
### Tier 2 — PIE smoke (editor integration)
- Native construction, focus and action smoke with test descriptors (`Scripts/verify_pie_front_end.py`).
### Tier 3 — Packaged playtest
- MovementTestMap + DevTestMap + front-end boot; the real Mordecai front-end route is accepted by US-118.
### Tier 4 — Real-input playtest
- Full existing sweep; no new front-end input AC is accepted before US-118.

## Playtest
- **Launch path:** `py Scripts/playtest_boot.py --map /MordecaiCore/Game/Maps/MovementTestMap`
- **Player steps:** existing movement path only; native screen actions are Tier 1/Tier 2 until US-118
- **Visible on screen:** existing packaged game still boots without widget/load errors
- **Proof:** Tier 3 boot and no-regression sweep; front-end proof belongs to US-118
- **Tier 4 script:** none added (`playtest_story.py US-112 --lint` exits 2 as expected until US-118)
- **Steps:** none
- **Playable alone:** NO — playable after US-118

## Definition of Done
- [ ] All ACs checked — AC-112.1, AC-112.2, AC-112.3, AC-112.4, AC-112.6 checked; AC-112.5 intentionally unchecked (`code done, Tier 1 covered, Tier 4 acceptance in US-118`, PM call D1)
- [x] Tier 1: project compiles (Dev Editor + Shipping); ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0)
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes back-to-back; direct-call checks are labeled `[LOGIC]`
- [x] Content guard: `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit (`dirty=false`)
- [x] `py Scripts/playtest_boot.py --map /MordecaiCore/Game/Maps/MovementTestMap` (and `DevTestMap`, `--frontend`) exits 0 — never `--allow-stale`
- [x] Full Tier 4 sweep on that package has no baseline PASS to FAIL; no front-end input AC is claimed before US-118
- [ ] Every gameplay screenshot is opened/described; code-only completion states `NOT YET PLAYABLE — pending US-118` _(builder verified numerically per 2026-11-26 media-viewing decision; coordinator visual review pending; `NOT YET PLAYABLE — pending US-118`)_
- [x] Evidence run dirs appear in Completion Notes and closing `[US-112]` commit body; closing commit touches only `stories/`
- [x] Pushed; story status and PR reflect Round 2 PM call D1/D2 (`Part of #111`)

## Completion Notes

**Playable Status:** `NOT YET PLAYABLE — pending US-118` (code-only HEADLESS story; paired EDITOR story US-118 wires the front-end experience, playlists, diorama backdrop, and cooked front-end content).

### PM Calls Logged (`stories/PLANNER_LOG.md` & `Specs/design_decisions_log.md`, 2026-12-10)
Only items actually logged as PM calls in `stories/PLANNER_LOG.md` are listed here:
1. **Title `"Options"` and `"Credits"` (2026-12-10):** Show `"Options"` and `"Credits"` disabled and non-focusable (`SetIsEnabled(false)`, `SetIsFocusable(false)`) with unavailable styling until US-113+ implements Mordecai Options/Credits; never route to Lyra options/credits.
2. **Play and Start flow (2026-12-10):** `"Play"` opens `UMordecaiExpeditionSelectScreen`; `"Start"` fires an overridable native hook/delegate carrying the card's descriptor (defaulting to an offline session request via `CreateOfflineSessionRequest`); US-118 wires real experience IDs.
3. **Expedition playlist filtering and empty state (2026-12-10):** List only `/MordecaiCore/` playlist definitions; show the card's `.tt-empty` empty state when none are found.
4. **Quit and Back on Title (2026-12-10):** Both `"Quit"` and Back open US-109's `UMordecaiConfirmationDialog` with the safe default (`No`) focused; confirm invokes the existing quit path.
5. **Back on ExpeditionSelect (2026-12-10):** Back returns to `UMordecaiTitleScreenWidget`.
6. **No Lyra sample routes (2026-12-10):** Zero host/join/quickplay/replay/add-player/Lyra routes anywhere (AC-112.3).
7. **Device-aware keycaps (2026-12-10):** Follow the 2026-12-07 US-104 policy (`UMordecaiKeycapWidget` with stock CommonInput art).
8. **Version stamp (2026-12-10):** Hidden by default in all builds (`IsVersionStampVisible() == false`); never shown in Shipping.
9. **Foundation assets only (2026-12-10):** Use only existing cooked `/MordecaiCore/UI/TinTally/...` assets; no new art.
10. **Round 2 D1 — AC-112.5 deferred to US-118 (2026-12-10):** Unchecked in US-112 (`code done, Tier 1 covered, Tier 4 acceptance in US-118`); mechanism described accurately as hand-written `NativeOnKeyDown` navigation (no CommonUI directional nav or left-stick support claimed).
11. **Round 2 D2 — PR #254 uses `Part of #111` (2026-12-10):** Not `Closes #111`; keep `Refs #57, #60, #61, #62` with no close/fix keywords elsewhere.
12. **Round 2 D3 — Empty-state copy `"Coming Soon"` (2026-12-10):** Replaced `"No expeditions available."` with `"Coming Soon"` (`.tt-empty`, `ExpeditionSelect/README.md:18`).
13. **Round 2 D4 — Locked Save slot & `bIsDevOnly` (2026-12-10; resolves `ExpeditionSelect/README.md:44-45` `TODO(DECISION)`):** Continue/New Game slot stays locked with `"Coming Soon"`; dev cards use `bIsDevOnly`, populated in `RefreshPlaylistsFromAssetManager()` from asset `ExtraArgs` (`"DevOnly"`/`"bIsDevOnly"`) or Asset Registry tags (`"bIsDevOnly"`/`"DevOnly"`), with `TODO(DECISION)` noting `ULyraUserFacingExperienceDefinition` has no native `bool bIsDevOnly` UPROPERTY until US-118.
14. **Round 2 D5 — Random loading tips & Inventory tip keycap (2026-12-10):** Random tip per load from `LoadingTipsTable`/`DT_LoadingTips` (with built-in fallback), never repeating the previous tip across consecutive loads; `"Open your Inventory. Press I again to close it."` binds keyboard `I` only (`GamepadKey = FKey()`) and is excluded when the active input mode is Gamepad.

### Builder Calls (Not PM Calls in `PLANNER_LOG.md`)
- **Unavailable button styling (TitleScreen Options/Credits):** Rendered via `SetUnavailable(true)` (`SetIsEnabled(false)`, `SetIsFocusable(false)`), dimmed `InkMuted` label, `OutlineSubtle` border, and `T_UI_Glyph_lock` glyph on the right; skipped by `NativeOnKeyDown` Up/Down navigation.
- **Locked Save slot styling (ExpeditionSelect):** Rendered enabled (`HitTestInvisible`, non-focusable via `IsLockedSlotFocusable() == false`) with a 4-sided dashed `UMordecaiDashedLineWidget` border (`BoxBorder`), grommet eyelet + dashed stub perforation, `T_UI_Glyph_lock` inside a dashed well, and an enamel `.tt-empty` `"Coming Soon"` tag (no disabled-slate grey wash).
- **DevColumn Shipping gate:** `DevColumn` visibility gated with `#if UE_BUILD_SHIPPING` (hidden in Shipping builds, visible in non-Shipping builds when `bIsDevOnly` playlists exist).
- **Shared primitives & motion tokens:** Added `UMordecaiTransparentButtonStyle` (clears Slate's grey default button brush), `UMordecaiDashedLineWidget` (`SMordecaiDashedLine` drawing horizontal, vertical, and 4-sided dashed rules), and `MordecaiTinTallyMotion` constants (`160/400/160 ms`, `1200 ms` loop) in `MordecaiUITheme.h`.
- **Built-in curated fallback tips (`GetDefaultLoadingTips()`):** Used when `LoadingTipsTable` / `DT_LoadingTips` is absent, populated with plain-voice Mordecai tips before D5 promoted random selection and Inventory keycap exclusion to a PM call.

### Implementation Summary (Round 1 + Round 2 Fixes)
- **AC-112.1 (`MordecaiFrontEndPrimitives.h/.cpp`, `MordecaiMenuTagButton.h/.cpp`, `MordecaiTitleScreenWidget.h/.cpp`, `MordecaiKeycapWidget.cpp`):**
  - `WordmarkPlateOverlay` sized `760x368` at `(160, 120)` (`48px` clear of rail at `y=536`) with inset padding (`36, 36, 44, 34`) so the tagline sits fully inside the plate border in both themes (V1).
  - `UMordecaiMenuTagButton` uses `UMordecaiTransparentButtonStyle` (V2), real dashed vertical perforation via `UMordecaiDashedLineWidget` (V4), `ConfirmKey` collapsed unless focused, and unavailable lock/dimmed styling on `Options`/`Credits`.
  - Hint-bar keycaps (`EKeys::Up`/`Down`) resolve cooked Tin Tally arrow glyph textures (`T_UI_Glyph_arrow_{up,down}`) with vertically centered glyphs and labels (V3).
- **AC-112.2 (`MordecaiExpeditionCard.h/.cpp`, `MordecaiExpeditionSelectScreen.h/.cpp`):**
  - `UMordecaiExpeditionCard` uses `UMordecaiTransparentButtonStyle` (V2), real dashed perforation (`HorizontalLine` on primary card, `VerticalLine` on compact dev card, V4), and theme-invariant stand-in art (`WorldBlockout`, V6).
  - `UMordecaiExpeditionSelectScreen` gives the primary playlist card default focus on open (focus ring + `Start` hint visible), adds front cords from rail `y=200` to card eyelets, adds grommet eyelet + dashed vertical perforation + front cord on `"Choose an Expedition"` header tag, draws a 4-sided dashed border and `.tt-empty` enamel `"Coming Soon"` tag on the locked Save slot (V5), keeps `VeilBackground` theme-invariant (V6), uses `"Coming Soon"` for `.tt-empty` empty state (D3), reads `bIsDevOnly` from real asset `ExtraArgs`/Asset Registry tags (D4), tests real focusable children in `IsLockedSlotFocusable()` (M3), and implements Left/Right column navigation + Up/Down within DevColumn (M1).
- **AC-112.3 (`MordecaiTitleScreenWidget.cpp`, `MordecaiExpeditionSelectScreen.cpp`, `MordecaiFrontEndTests.cpp`):**
  - Guards `OpenQuitConfirmationDialog()` against opening a second dialog while `ActiveQuitDialog.IsValid()`; no-layout fallback adds the dialog/screen to the viewport (`AddToViewport`, M4).
  - `NoLyraReachablePresentation` invokes real `OnClicked()` delegates on `Play`/`Options`/`Credits`/`Quit`, asserts the actual pushed widget class (`UMordecaiExpeditionSelectScreen`, `UMordecaiConfirmationDialog`) on `MenuStack`/`ModalStack`, verifies `Options`/`Credits` have zero handlers and push nothing, and verifies `CreateOfflineSessionRequest` targets `ECommonSessionOnlineMode::Offline` with `bUseLobbies=false` (M2).
- **AC-112.4 (`MordecaiLoadingScreenWidget.h/.cpp`, `MordecaiTallyWidget.h/.cpp`, `MordecaiUITheme.h`):**
  - Consumes shared `MordecaiTinTallyMotion` constants (M4); `ConfigureThrobberAtlas()` maps `LitFrames[0]` to `NoDrawType` and `GhostFrames[0..5]` to dotted atlas slice `0` and propagates explicit theme to `TallyThrobber` so unlit strokes remain dotted in high contrast (V7); `SetThrobberPausedForPreview(true)` freezes gallery frame capture deterministically at frame `3` (V9); random non-repeating tip selection from `LoadingTipsTable`/`DT_LoadingTips` with KBM-only `"Press I again"` exclusion on gamepad (D5).
- **AC-112.5 (`MordecaiAgentBridgeState.cpp`, `Specs/agent_bridge_v1.md` §11):**
  - Hand-written `NativeOnKeyDown` directional navigation (`Up`/`Down` on Title; `Left`/`Right` across columns and `Up`/`Down` inside DevColumn on ExpeditionSelect) + additive `title`/`expedition`/`loading` bridge state blocks. Tier 4 acceptance deferred to US-118 (D1).
- **AC-112.6 (`MordecaiTinTallyGallerySubsystem.cpp`, `Scripts/capture_us112_front_end.py`, `Scripts/verify_pie_front_end.py`):**
  - Gallery `CollectWidgetTextsRecursive` walks the full ancestor visibility chain so `Collapsed`/`Hidden` widgets never count as present (V8); gallery backdrops/stand-ins are strictly theme-invariant (`MakeDiorama()`, V6); `capture_us112_front_end.py` verifies V1, V3, V5, V6, V8, V9 numerically and exits `0` (79/79 PASS).

### Disclosures (Round 1 Audit & Test-History Transparency)
1. **Round 1 failed Tier 2 PIE run at `da308997`:** During Round 1, `run_pie_verify.py` on `da308997` failed `verify_pie_front_end.py` (`25/26` passed, `1` failed) with `AttributeError: type object 'WidgetLibrary' has no attribute 'create'`. Commit `f34b061c` fixed `verify_pie_front_end.py` to push widgets through `CommonUIExtensions.push_content_to_layer_for_player` on `UI.Layer.Menu`, after which back-to-back PIE runs passed `26/26`.
2. **Commit-role clarification (`77d8e3d8` vs `12d3f394`):** Commit `77d8e3d8` was a story-move commit (`stories/backlog` -> `stories/in-progress`) only; Round 1 RED test execution ran on commit `12d3f394`.
3. **Deleted fabricated `TitleScreen/README.md` quote & `50% opacity` claims:** Round 1 Completion Notes fabricated a quote attributed to `TitleScreen/README.md` (`"Disabled/unavailable: Options and Credits while not implemented. Rendered at 50% opacity..."`) and described unavailable buttons / locked Save slot as `50% opacity`. Both the quote and all `50% opacity` claims have been deleted; the actual unavailable/locked styling and PM call are documented accurately above.
4. **All tests modified after Round 1 RED (`67d24166`) and Round 2 restorations (`76254466`, `fc0b0200`, `cd7e8b5b`):**
   - *Throbber timing (`MordecaiLoadingScreenTests.cpp`):* Round 1 RED advanced by `0.165s + 0.65s = 0.815s` (inside the 400ms slash hold `[0.64s, 1.04s)`), then `+0.45s = 1.265s`, which wrapped past the `[1.04s, 1.20s)` 160ms blank frame 0 straight into frame 1 (`0.065s`). Changing `+0.45s` to `+0.30s` (`1.115s` -> frame 0) followed by `+0.16s` (`1.275s % 1.20s = 0.075s` -> frame 1) fixed the arithmetic error in the test so both frame 0 and loop wrap are asserted.
   - *Front-end test harness rewrite (`MordecaiFrontEndTests.cpp`):* Round 1 RED used a minimal world without a local player / `UMordecaiRecoveryTestLayout`; `67d24166` added PC/local-player spawning and `UMordecaiRecoveryTestLayout` so `CommonUIExtensions::PushContentToLayerForPlayer` could be exercised headlessly. In Round 2 (`cd7e8b5b`), `NoLyraReachablePresentation` was updated to read `MenuStack->GetWidgetList()` / `ModalStack->GetWidgetList()` because headless `UMordecaiRecoveryTestLayout` stacks lack a Slate switcher (so `GetActiveWidget()` is null while `GetWidgetList()` holds pushed widgets).
   - *Loosened checks restored in Round 2 (M2, M3, M5):* Round 1 GREEN loosened `NoLyraBranding` (dropped nested image checks), `BuildsItsTreeWithoutAPlayer` / `BuildsItsTreeOnce` (dropped exact `DrawnTexts` checks and left `DrawnTexts` unused), `NoLyraReachablePresentation` (checked `RouteTarget` strings instead of real delegates/pushed classes), and `IsLockedSlotFocusable` (checked `UBorder::GetIsEnabled()`). All five were restored/strengthened in Round 2 commits `76254466`, `fc0b0200`, and `cd7e8b5b`.
5. **Exact gallery commands:** Round 1 notes misnamed two gallery scripts; the exact commands run are:
   - `py Scripts/capture_us112_front_end.py --out-dir ... --commit ... --marketing-dir ...`
   - `py Scripts/tin_tally_gallery.py --run-dir ...`
   - `py Scripts/capture_us109_menu_auxiliaries.py --out-dir ... --commit ... --skip-live`

### Verification Evidence — Round 2 (Final Code & Package Commit `cd7e8b5bae9e2c66e04d0e6cfdfc2a20ac2a17f1`)
All logs carry `START`/`END`/`EXIT`/`COMMIT`/`DIRTY` headers in the Round 2 agent-store bundle (with `SHA256SUMS` over every file).

- **Round 2 RED Proofs (on committed HEAD `fc0b0200`, `dirty=false`):**
  - Dev Editor build (`red_build_dev_editor.log`): exit `0`.
  - `Mordecai.UI.FrontEnd` (`red_tier1_frontend.log`): exit `1`, `0 passed, 5 failed out of 5` (all 5 strengthened tests failed before Round 2 implementation).
  - `Mordecai.UI.LoadingScreen` (`red_tier1_loadingscreen.log`): exit `1`, `6 passed, 2 failed out of 8` (`CookedFoundationAssetsAndTheme` V7 dotted ghost + `RandomTipsAndGamepadExclusion` D5 failed before implementation).
- **Main Merge Check:** `origin/main` fetched at `779a4744` (already merged via `da308997`; `0` commits behind).
- **Builds (`@ cd7e8b5b`, `dirty=false`):**
  - Dev Editor (`01_build_dev_editor.log`): exit `0`.
  - Shipping (`02_build_shipping.log`, `LyraGame-Win64-Shipping.exe`): exit `0`.
- **Tier 1 Headless Tests (`03_tier1_full.log`, `@ cd7e8b5b`):** exit `0`, `1073 passed, 0 failed out of 1073` (`Mordecai.UI.FrontEnd` `5/5`, `Mordecai.UI.LoadingScreen` `8/8`).
- **Python Full Test Suite (`04_python_tests.log`, `@ cd7e8b5b`):** exit `0`, `947 run, 0 failed, 0 errors, 0 skipped`.
- **Playtest Lint (`05_playtest_lint.log`, `@ cd7e8b5b`):** exit `2`, exact output: `[Story-Playtest] ERROR: US-112 has no Tier 4 playtest script (no Scripts/playtests/us*.py or issue*.py has STORY = 'US-112' or COVERS it; issue scripts run only via --all/--list or standalone, since normalize_story accepts US ids only).  A story with no input-driven AC needs none: run py Scripts/playtest_boot.py alone.`
- **Content Guard (`06_content_guard.log`, `@ cd7e8b5b`):** exit `0` (`uncommitted_content` PASS, `scripts_without_assets` PASS).
- **Tier 2 PIE Smoke x2 (`07_tier2_pie_run1.log`, `08_tier2_pie_run2.log`, `@ cd7e8b5b`):**
  - Run 1: exit `0`, `26/26` PASS (`verify_pie_front_end.py` PASS, direct calls tagged `[LOGIC]`).
  - Run 2 (`--no-launch`): exit `0`, `26/26` PASS.
- **Clean Development Package (`09_package.log`, `@ cd7e8b5b`):** exit `0`, `commit=cd7e8b5bae9e2c66e04d0e6cfdfc2a20ac2a17f1`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261210-190445.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`, `@ cd7e8b5b`):**
  - `DevTestMap` (`10_tier3_boot_devtest.log`): exit `0`, PASS (`Saved\Playtests\20261210-191258-boot`, 10/10 PASS, 0 errors; `engine_loading.png` 1280x720 mean=47.6 stddev=25.6; `engine_01..03.png` non-blank).
  - `MovementTestMap` (`11_tier3_boot_movement.log`): exit `0`, PASS (`Saved\Playtests\20261210-191315-boot`, 10/10 PASS, 0 errors; `engine_loading.png` 1280x720 mean=47.6 stddev=25.6; `engine_01..03.png` non-blank).
  - `--frontend` (`11b_tier3_boot_frontend.log`): exit `0`, PASS (`Saved\Playtests\20261210-191351-boot`, 10/10 PASS, 0 errors; `engine_loading.png` 1280x720 mean=47.6 stddev=25.6; `engine_01..03.png` non-blank).
- **All Three Galleries (`@ cd7e8b5b`, numeric verification only; visual sign-off rests with coordinator):**
  - **US-112 Front-End Gallery** (`12_gallery_us112.log`, `py Scripts/capture_us112_front_end.py --out-dir ... --commit cd7e8b5b... --marketing-dir ...`): exit **`0`**, **`79/79` PASS** (`TitleScreen`, `ExpeditionSelect`, `LoadingScreen` x `diorama`/`high-contrast`; V1 tagline padding `L=200.0, T=276.6, R=44.0, B=47.1` inside `760x368` plate in both themes; V3 zero text `Up`/`Down`/`Left`/`Right`; V5 `default_card_focused=True`, `focused_start_hint_rect=[597.8, 810.9, 128.4, 37.3]`; V6 `0.0%` backdrop & stand-in pixel diff between themes; V8 collapsed `Dev` excluded from visible text; V9 `throbber_frame=3` in both themes; 0 debug green/yellow pixels). Refreshed 3 1080p diorama marketing stills + `manifest.md` written to store bundle.
  - **Foundation + HUD Gallery** (`13_gallery_foundation_hud.log`, `py Scripts/tin_tally_gallery.py --run-dir ...`): exit **`0`**, `passed: true` across all 13 components in both themes.
  - **US-109 Menu Auxiliaries Gallery** (`14_gallery_us109.log`, `py Scripts/capture_us109_menu_auxiliaries.py --out-dir ... --commit cd7e8b5b... --skip-live`): exit **`0`**, `passed: True` across all 5 components in both themes.
- **Full Tier 4 Sweep (`15_sweep_all.log`, `py Scripts/playtest_story.py --all`, `@ cd7e8b5b`):**
  - exit **`0`**, PASS (`Saved\Playtests\20261210-191850-sweep`): `7/7` Tier 3 boots PASS, `30/30` Tier 4 scripts PASS, `0` retries, `pass_to_fail: []` vs laptop baseline `Saved\Playtests\20261208-111008-sweep` (all 27 baseline scripts PASS including `us001_movement.py` `41/41` PASS, plus `us108`, `us109_dialogs`, `us109_inventory_cards`).

### Limitations & Follow-Ups
- **Not player-reachable yet:** Front-end experience, real playlist assets, diorama backdrop, cooked wiring, and Tier 4 acceptance of AC-112.5 belong to **US-118** (`NOT YET PLAYABLE — pending US-118`).
- **Marketing navigation video clip not captured (two blockers):** (1) Title -> ExpeditionSelect -> Back is not player-reachable in the packaged front end until US-118 wires `L_LyraFrontEnd` / `B_LyraFrontEnd_Experience`; (2) `FMordecaiAgentBridgeServer::HandleScreenshot` serves one synchronous `FScreenshotRequest` PNG per RPC and cannot record a real 30 fps video sequence.
- **Visual review pending coordinator:** Per the 2026-11-26 media-viewing decision, screenshots and marketing stills were verified numerically only; visual sign-off rests with the coordinator.
