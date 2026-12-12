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
- [x] AC-112.5: keyboard and gamepad directional focus/navigation (hand-written `NativeOnPreviewKeyDown`/`NativeOnKeyDown` navigation; no CommonUI directional routing or left-stick navigation claimed) and bridge-visible front-end labels — **accepted at Tier 4 in paired story US-118** (`Scripts/playtests/us118_front_end.py`, `Saved/Playtests/20261212-013002-us118` and sweep `Saved/Playtests/20261212-015659-us118` @ `9d846e514b`, `6/6 PASS, 6 accepted`).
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
- **Tier 4 script:** `Scripts/playtests/us118_front_end.py` (shared with paired EDITOR story US-118; proves carried `AC-112.5`)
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

- **Playable alone:** YES with US-118

## Definition of Done
- [x] All ACs checked — AC-112.1–AC-112.4 and AC-112.6 checked in US-112; carried AC-112.5 accepted at Tier 4 in paired EDITOR story US-118 (`9d846e514b`, `Saved/Playtests/20261212-013002-us118`)
- [x] Tier 1: project compiles (Dev Editor + Shipping); ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0)
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes back-to-back; direct-call checks are labeled `[LOGIC]`
- [x] Content guard: `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit (`dirty=false`)
- [x] `py Scripts/playtest_boot.py --map /MordecaiCore/Game/Maps/MovementTestMap` (and `DevTestMap`, `--frontend`) exits 0 — never `--allow-stale`
- [x] Full Tier 4 sweep on that package has no baseline PASS to FAIL; no front-end input AC is claimed before US-118
- [ ] Every gameplay screenshot is opened/described; code-only completion states `NOT YET PLAYABLE — pending US-118` _(builder verified numerically per 2026-11-26 media-viewing decision; coordinator visual review pending; `NOT YET PLAYABLE — pending US-118`)_
- [x] Evidence run dirs appear in Completion Notes and closing `[US-112]` commit body; closing commit touches only `stories/`
- [x] Pushed; story status and PR reflect Rounds 1–5 PM calls D1–D12, Round 4 polish K1/K2/S1–S7, and Round 5 R1/R2/S8–S12 (`Part of #111`)

## Completion Notes

**Playable Status:** `PLAYABLE (input)` via paired EDITOR story US-118 (`Saved/Playtests/20261212-013002-us118/report.md`, `Saved/Playtests/20261212-015659-us118/report.md` + Tier 3 `Saved/Playtests/20261212-012945-boot/report.md` @ `9d846e514b`; previously `NOT YET PLAYABLE — pending US-118` before US-118 landed).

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
11. **Round 2 D2 — PR #254 uses `Part of #111` (2026-12-10):** Not closing `#111`; keep `Refs #57, #60, #61, #62` with no close/fix keywords elsewhere.
12. **Round 2 D3 — Empty-state copy `"Coming Soon"` (2026-12-10):** Replaced `"No expeditions available."` with `"Coming Soon"` (`.tt-empty`, `ExpeditionSelect/README.md:18`).
13. **Round 2 D4 — Locked Save slot & `bIsDevOnly` (2026-12-10; resolves `ExpeditionSelect/README.md:44-45` `TODO(DECISION)`):** Continue/New Game slot stays locked with `"Coming Soon"`; dev cards use `bIsDevOnly`, populated in `RefreshPlaylistsFromAssetManager()` from asset `ExtraArgs` (`"DevOnly"`/`"bIsDevOnly"`) or Asset Registry tags (`"bIsDevOnly"`/`"DevOnly"`), with `TODO(DECISION)` noting `ULyraUserFacingExperienceDefinition` has no native `bool bIsDevOnly` UPROPERTY until US-118.
14. **Round 2 D5 — Random loading tips & Inventory tip keycap (2026-12-10):** Random tip per load from `LoadingTipsTable`/`DT_LoadingTips` (with built-in fallback), never repeating the previous tip across consecutive loads; `"Open your Inventory. Press I again to close it."` binds keyboard `I` only (`GamepadKey = FKey()`) and is excluded when the active input mode is Gamepad.
15. **Round 3 D6 — Keycap art override (2026-12-10, card override per Jeff's keycap decision):** Jeff's 2026-12-07 stock-CommonInput-only decision overrides the TitleScreen card's arrow-glyph request. Reverted `UMordecaiKeycapWidget`'s `T_UI_Glyph_arrow_*` fallback; stock CommonInput KBM assets have no arrow-key glyphs, so text keycaps (`Up`/`Down`/`Left`/`Right`) are used.
16. **Round 3 D7 — Scoped keycap label padding (2026-12-10, wording corrected in Round 4 S2):** Reverted default `UMordecaiKeycapWidget` label/glyph padding to exact `origin/main` margins (`FMargin(4,1,4,5)` normal label / `FMargin(4,3,4,6)` normal glyph) and added opt-in `SetUseCenteredFrontEndPadding(bool)` (default `false`) enabled on US-112 front-end keycaps (`MordecaiTitleScreenWidget` hint bar, `MordecaiExpeditionSelectScreen` hint bar, `MordecaiMenuTagButton` confirm key, `MordecaiExpeditionCard` primary/dev Start hint keys, and `UMordecaiLoadingScreenWidget`'s `TipKey`), leaving Pause Shell, CombatHUD, PickupPrompt, and US-109 dialogs pixel-unchanged.
17. **Round 3 D8 — High Contrast veil from tokens (2026-12-10):** Restored `VeilBackground->SetBrushColor(Colors.Veil)` (`black 0.85` in High Contrast per `tokens.json`). Theme invariance applies only to backdrops, thumbnails, and level-art stand-ins; gallery enforces both (`0.0%` diff on stand-ins/thumbnails, darkened HC veil).
18. **Round 3 D9 — Wordmark plate `760x368` with `44px` right padding (2026-12-10):** Accepted as a PM call (card says `~740x310` / `48px`) so the tagline fits cleanly inside the riveted enamel plate.
19. **Round 3 D10 — `UBorder` hint bars accepted for US-112 (2026-12-10):** `UCommonBoundActionBar` replacement deferred to US-118; `TODO(DECISION) / TODO(US-118)` logged at both hint-bar construction sites (`MordecaiTitleScreenWidget.cpp`, `MordecaiExpeditionSelectScreen.cpp`).
20. **Round 3 D11 — Explicit US-118 deferred ACs (2026-12-10):** Added `AC-118.7` to `stories/backlog/US-118-tin-tally-front-end-content.md` explicitly naming AC-112.5 keyboard/gamepad navigation (including dev-column `Up`/`Down` and `Left`/`Right` columns), bridge-visible labels, `UCommonBoundActionBar` hint bars, and the real-input Tier 4 front-end script (`Scripts/playtests/us118_front_end.py`).
21. **Round 5 D12 — Front-end keycap size (2026-12-11):** Follows the Keycap card (`Design/TinTally/ds/project/components/Keycap/README.md:33`): front-end caps are `32 px` tall in hint bars, hint pills, and button leads; width is sized to the label with at least `6` design px horizontal padding per side and a `32 px` minimum so single-letter caps are `32x32` squares, keeping Round 4's `8 px` inter-cap gap. Replaces Round 4's `34 px` minimum and `48.4 px` tall caps.

### Builder Calls (Not PM Calls in `PLANNER_LOG.md`)
- **Unavailable button styling (TitleScreen Options/Credits):** Rendered via `SetUnavailable(true)` (`SetIsEnabled(false)`, `SetIsFocusable(false)`), dimmed `InkMuted` label, `OutlineSubtle` border, and `T_UI_Glyph_lock` glyph on the right; skipped by `NativeOnKeyDown` Up/Down navigation.
- **Locked Save slot styling (ExpeditionSelect):** Rendered enabled (`HitTestInvisible`, non-focusable via `IsLockedSlotFocusable() == false`) with a 4-sided dashed `UMordecaiDashedLineWidget` border (`BoxBorder`), grommet eyelet + dashed stub perforation, `T_UI_Glyph_lock` inside a dashed well, and an enamel `.tt-empty` `"Coming Soon"` tag (no disabled-slate grey wash).
- **DevColumn Shipping gate:** `DevColumn` visibility gated with `#if UE_BUILD_SHIPPING` (hidden in Shipping builds, visible in non-Shipping builds when `bIsDevOnly` playlists exist).
- **Shared primitives & motion tokens:** Added `UMordecaiTransparentButtonStyle` (clears Slate's grey default button brush), `UMordecaiDashedLineWidget` (`SMordecaiDashedLine` drawing horizontal, vertical, and 4-sided dashed rules), and `MordecaiTinTallyMotion` constants (`160/400/160 ms`, `1200 ms` loop) in `MordecaiUITheme.h`.
- **Built-in curated fallback tips (`GetDefaultLoadingTips()`):** Used when `LoadingTipsTable` / `DT_LoadingTips` is absent, populated with plain-voice Mordecai tips before D5 promoted random selection and Inventory keycap exclusion to a PM call.

### Implementation Summary (Rounds 1–3)
- **AC-112.1 (`MordecaiFrontEndPrimitives.h/.cpp`, `MordecaiMenuTagButton.h/.cpp`, `MordecaiTitleScreenWidget.h/.cpp`, `MordecaiKeycapWidget.h/.cpp`):**
  - `WordmarkPlateOverlay` sized `760x368` at `(160, 120)` (`48px` clear of rail at `y=536`) with inset padding (`36, 36, 44, 34`, accepted per D9) so the tagline sits fully inside the plate border in both themes (V1).
  - `UMordecaiMenuTagButton` uses `UMordecaiTransparentButtonStyle` (V2), real dashed vertical perforation via `UMordecaiDashedLineWidget` (V4), `ConfirmKey` collapsed unless focused, unavailable lock/dimmed styling on `Options`/`Credits`, and a real unclipped `UCanvasPanel` outer focus ring (`FocusOuterInkBorder` `ZOrder=4` + `FocusRingBorder` `ZOrder=5`, `bUseBrushTransparency=false`) rendered visibly around `Play` in both themes (F1).
  - Cord between rail and menu tags is drawn as gap-only segments (`CordImage` + `CordGapSegments`) so it is occluded behind the translucent `Options`/`Credits` tags.
  - Hint-bar keycaps use text fallback (`Up`/`Down`, D6) with front-end-scoped centered padding (D7) and `TODO(DECISION) / TODO(US-118)` at the `UBorder` hint-bar site (D10).
- **AC-112.2 (`MordecaiExpeditionCard.h/.cpp`, `MordecaiExpeditionSelectScreen.h/.cpp`):**
  - `UMordecaiExpeditionCard` uses `UMordecaiTransparentButtonStyle` (V2), real dashed perforation (`HorizontalLine` on primary card, `VerticalLine` on compact dev card, V4), `CardFrame->SetPadding(FMargin(OutlineWidth))` + rounded top stub / bottom footer corners so the rotated card's stub never overhangs the frame edge, theme-invariant stand-in art (`WorldBlockout`, D8/V6), and a real unclipped `UCanvasPanel` outer focus ring (`FocusOuterInkBorder` + `FocusRingBorder`, `bUseBrushTransparency=false`, F1).
  - `UMordecaiExpeditionSelectScreen` gives the primary playlist card default focus on open (focus ring + `Start` hint visible), adds front cords from rail `y=200` to card eyelets, adds grommet eyelet + dashed vertical perforation + front cord on `"Choose an Expedition"` header tag, draws a 4-sided dashed border and `.tt-empty` enamel `"Coming Soon"` tag on the locked Save slot (V5), restores `VeilBackground` from `Colors.Veil` (black `0.85` in High Contrast, D8), uses `"Coming Soon"` for `.tt-empty` empty state (D3), reads `bIsDevOnly` from real asset `ExtraArgs`/Asset Registry tags (D4), tests real focusable children in `IsLockedSlotFocusable()` (M3), implements Left/Right column navigation + Up/Down within DevColumn (M1), and adds `TODO(DECISION) / TODO(US-118)` at the `UBorder` hint-bar site (D10).
- **AC-112.3 (`MordecaiTitleScreenWidget.cpp`, `MordecaiExpeditionSelectScreen.cpp`, `MordecaiExpeditionCard.cpp`, `MordecaiFrontEndTests.cpp`):**
  - Guards `OpenQuitConfirmationDialog()` against opening a second dialog while `ActiveQuitDialog.IsValid()`; no-layout fallback adds the dialog/screen to the viewport (`AddToViewport`, M4).
  - `UMordecaiExpeditionCard` binds `OnClicked()` -> `ActivateCard()` once (removing duplicate `NativeOnClicked()` firing); `HandleExpeditionStartRequested` builds and captures `LastHostSessionRequest` before `bSuppressDefaultSessionStart`.
  - `NoLyraReachablePresentation` drives Start through the real path (`Cards[0]->OnClicked().Broadcast()` -> `HandleExpeditionStartRequested` -> `GetLastHostSessionRequest()`), verifying `ECommonSessionOnlineMode::Offline` with `bUseLobbies=false`, and asserts `Play` pushes `0` widgets onto `ModalStack` (F3).
- **AC-112.4 (`MordecaiLoadingScreenWidget.h/.cpp`, `MordecaiTallyWidget.h/.cpp`, `MordecaiUITheme.h`, `MordecaiLoadingScreenTests.cpp`):**
  - Consumes shared `MordecaiTinTallyMotion` constants (M4); `ConfigureThrobberAtlas()` maps `LitFrames[0]` to `NoDrawType` and `GhostFrames[0..5]` to dotted atlas slice `0` and propagates explicit theme to `TallyThrobber` so unlit strokes remain dotted in high contrast (V7); `SetThrobberPausedForPreview(true)` freezes gallery frame capture deterministically at frame `3` (V9).
  - `SelectNextRandomTip()` falls back to `GetGameInstance()->GetFirstGamePlayer()` when `GetOwningLocalPlayer()` is null (`ULoadingScreenManager` creation path), tested via `Mordecai.UI.LoadingScreen.ManagerCreatedGamepadExcludesInventoryTip` (F2).
  - `TipKey` is sized in `TipKeySizeBox` (`MinDesiredWidth=32, HeightOverride=32` per D12/R1, forming a `32x32` square with `F` centred both ways; collapsed alongside `TipKey`) with opt-in `SetUseCenteredFrontEndPadding(true)` (D7-scoped).
  - `Mordecai.UI.LoadingScreen.UnpausedNativeTickAdvancesThrobber` verifies real unpaused `NativeTick` via `TakeWidget()->Tick(...)` advances the throbber frame (F4).
- **AC-112.5 (`MordecaiAgentBridgeState.cpp`, `Specs/agent_bridge_v1.md` §11):**
  - Hand-written `NativeOnKeyDown` directional navigation (`Up`/`Down` on Title; `Left`/`Right` across columns and `Up`/`Down` inside DevColumn on ExpeditionSelect) + additive `title`/`expedition`/`loading` bridge state blocks. Tier 4 acceptance deferred to US-118 (D1, D11).
- **AC-112.6 (`MordecaiTinTallyGallerySubsystem.cpp`, `Scripts/capture_us112_front_end.py`, `Scripts/verify_pie_front_end.py`):**
  - Gallery `CollectWidgetTextsRecursive` walks the full ancestor visibility chain so `Collapsed`/`Hidden` widgets never count as present (V8); gallery stand-ins/thumbnails remain strictly theme-invariant while High Contrast veil follows `Colors.Veil` (D8); `capture_us112_front_end.py` verifies V1, V5, V8, V9, D6, D8, F1/S4 focus rings + unfocused negative controls, K1 pixel/geometry keycap clearance + inter-cap gaps, and K2 `debug_colors` pass with 0 stray pixels, exiting `0` (**119/119 PASS** in Round 4).

### Round 4 Polish Summary (K1, K2, S1–S7)
- **K1 (Front-end text keycap sizing, clearance & inter-cap gap):** Removed hardcoded `WidthOverride` / `HeightOverride` clamps on all front-end hint/card/loading keycap `USizeBox`es (replaced with `SetMinDesiredWidth(34.f)` / `SetMinDesiredHeight(34.f)`), increased opt-in `bUseCenteredFrontEndPadding` `LabelSlot` margins to `FMargin(10, 7, 10, 9)` (Square) / `FMargin(14, 7, 14, 9)` (Pill) normal (`9/7` pressed), and widened `Up->Down` and `Left->Right` adjacent hint-bar gaps from `4px` to `8px`. Exported `hint_keycaps` geometry in `MordecaiTinTallyGallerySubsystem.cpp` and added both Tier 1 (`Mordecai.UI.FrontEnd.HintKeycapsSizedToLabelWithClearance`) and gallery pixel+geometry assertions (`capture_us112_front_end.py`: `geom_clear >= 4px`, `keycap_w >= desired_label_w + 12px`, BFS face-moat `pix_outer >= 4px` & `pix_face >= 4px`, adjacent `gap >= 6px`).
- **K2 (`debug_colors` in `us112_gallery_report.json`):** Masked only the intentional High Contrast focus-ring box (`excluded_focus_box`) when computing `st["debug_colors"]` for `TitleScreen/high-contrast` (`2631` intentional yellow px) and `ExpeditionSelect/high-contrast` (`7404` intentional yellow px) so `st["debug_colors"]["passed"]` is `true` with `0` stray debug green/yellow pixels on all 6 sheets, and made `debug_colors` a mandatory gallery assertion.
- **S1 (Keycap frame geometry vs `origin/main`):** Audited `git diff origin/main -- Source/LyraGame/Mordecai/UI/TinTally/MordecaiUIPrimitives.cpp` (empty) and `MordecaiKeycapWidget.cpp` (only `GlyphSlot`/`LabelSlot` padding when opted in). The bottom shaded lip (`FacePadding.Bottom = Outline + 4`) and top-left-only corner rounding (`OuterRadius = FVector4(8.f)` -> `(8,0,0,0)`) are `origin/main`'s existing keycap primitive style. Verified numerically in `Mordecai.UI.FrontEnd.HintKeycapsSizedToLabelWithClearance` that default and opt-in keycap `KeycapSolidFrame` brush geometry are identical; left frame unchanged.
- **S2 (D7 wording):** Updated D7 text in `Specs/design_decisions_log.md`, `stories/PLANNER_LOG.md`, this story, and PR #254 to list all 5 opt-in call sites (`MordecaiTitleScreenWidget`, `MordecaiExpeditionSelectScreen`, `MordecaiMenuTagButton`, `MordecaiExpeditionCard` primary/dev, and `MordecaiLoadingScreenWidget`).
- **S3 (Round 3 post-RED test edit):** Disclosed in Disclosures below (`c63e47f7` added `GetLastHostSessionRequest()` assertions at `MordecaiFrontEndTests.cpp:573-578`).
- **S4 (Focus-ring thresholds & unfocused negative controls):** Raised positive focus-ring thresholds to ~half measured (`TitleScreen`: `>= 350` diorama / `>= 600` HC; `ExpeditionSelect`: `>= 2000` diorama / `>= 3200` HC) and added unfocused negative controls (`QuitButton <= 10`, measured `0`/`0`; `dev_card_0 <= 10`, measured `0`/`0`).
- **S5 (Dead `NativeOnClicked`):** Removed the trivial `NativeOnClicked()` override from `MordecaiExpeditionCard.h/.cpp`.
- **S6 (Marketing motion-clip note):** Updated `Scripts/capture_us112_front_end.py` `video_note` and `NOT ON CAMERA` in `manifest.md` to state that a live transition clip requires both the playable front end (US-118) and real-time video capture (no internal tool names or AI references).
- **S7 (Round 3 `20:44–21:05` ladder gap):** Disclosed in Disclosures below.

### Disclosures (Rounds 1–4 Audit & Test-History Transparency)
1. **Round 1 failed Tier 2 PIE run at `da308997`:** During Round 1, `run_pie_verify.py` on `da308997` failed `verify_pie_front_end.py` (`25/26` passed, `1` failed) with `AttributeError: type object 'WidgetLibrary' has no attribute 'create'`. Commit `f34b061c` fixed `verify_pie_front_end.py` to push widgets through `CommonUIExtensions.push_content_to_layer_for_player` on `UI.Layer.Menu`, after which back-to-back PIE runs passed `26/26`.
2. **Commit-role clarification (`77d8e3d8` vs `12d3f394`):** Commit `77d8e3d8` was a story-move commit (`stories/backlog` -> `stories/in-progress`) only; Round 1 RED test execution ran on commit `12d3f394`.
3. **Deleted fabricated `TitleScreen/README.md` quote & `50% opacity` claims:** Round 1 Completion Notes fabricated a quote attributed to `TitleScreen/README.md` (`"Disabled/unavailable: Options and Credits while not implemented. Rendered at 50% opacity..."`) and described unavailable buttons / locked Save slot as `50% opacity`. Both the quote and all `50% opacity` claims have been deleted; the actual unavailable/locked styling and PM call are documented accurately above.
4. **Tests modified after Round 1 RED (`67d24166`) and Round 2 RED disclosures (`76254466`, `fc0b0200`, `cd7e8b5b`):**
   - *Throbber timing (`MordecaiLoadingScreenTests.cpp`):* Round 1 RED stepped `0.165s + 0.65s = 0.815s` (in slash hold `[0.64s, 1.04s)`) then `+0.45s = 1.265s`, wrapping past blank frame 0 (`[1.04s, 1.20s)`) into frame 1 (`0.065s`). Changing `+0.45s` to `+0.30s` (`1.115s` -> frame 0) + `+0.16s` (`1.275s % 1.20s = 0.075s` -> frame 1) corrected the test arithmetic to exercise both frame 0 and loop wrap.
   - *Round 2 `76254466` RED compile failure (`fc0b0200`) & post-RED edit (`cd7e8b5b`):* Commit `76254466` failed to compile because `UButton::IsFocusable` is protected/deprecated for direct access; commit `fc0b0200` fixed compilation before the Round 2 RED test run, and commit `cd7e8b5b` removed `ProbeBtn->IsFocusable = true;` after RED (leaving `UButton`'s default focusable state to test `IsLockedSlotFocusable()`).
   - *Round 2 `NoLyraReachablePresentation` RED harness failures:* Some Round 2 RED failures in `NoLyraReachablePresentation` came from the headless test harness (`UMordecaiRecoveryTestLayout` stacks lack a Slate switcher so `GetActiveWidget()` returned null while `GetWidgetList()` held the pushed widgets), rather than missing production behavior. Round 3 F3 drives Start through the real `OnClicked()` -> `HandleExpeditionStartRequested` -> `LastHostSessionRequest` path and checks `ModalStack` directly.
   - *Restored checks:* `NoLyraBranding`, `BuildsItsTreeWithoutAPlayer`, `BuildsItsTreeOnce`, `NoLyraReachablePresentation`, and `IsLockedSlotFocusable` were strengthened/restored in Round 2 (`76254466`, `fc0b0200`, `cd7e8b5b`).
5. **Round 2 US-112 gallery assertion miscount:** The Round 2 `us112_gallery_report.json` contained **81** assertions (`81/81` PASS), whereas the Round 2 PR body, story file, and closing commit message misreported `79/79`. Round 3 reports the exact JSON assertion count everywhere (**85/85** PASS).
6. **Round 2 17:48–18:01 MST (4:48–5:01 PM PST) gap between Tier 1 END and Python START:** In Round 2, `03_tier1_full.log` ended at `17:48:19` local (`4:48 PM PST`) and `04_python_tests.log` started at `18:01:16` (`5:01 PM PST`). The first Python run started immediately after Tier 1 but stalled inside `run_logged.py`'s line-buffered `for line in p.stdout:` pipe when `unittest` emitted newline-less dots; after ~12 minutes it was terminated, `run_logged.py` was changed to direct file redirection (`stdout=f`), and the clean logged run started at `18:01:16`.
7. **Round 3 F4 RED transparency:** In Round 3 RED (`364f132b`), `Mordecai.UI.LoadingScreen.UnpausedNativeTickAdvancesThrobber` passed immediately because `UMordecaiLoadingScreenWidget::NativeTick` was already wired to advance the throbber in Round 2; F4 closed a missing Tier 1 test-coverage gap rather than a missing implementation.
8. **Round 3 `debug_colors` shipped `passed=false` on HC sheets (K2):** In Round 3 (`c63e47f7`), `us112_gallery_report.json` recorded `debug_colors.passed=false` for `TitleScreen/high-contrast` (`2631` yellow px) and `ExpeditionSelect/high-contrast` (`7404` yellow px) because the new yellow HC focus rings matched the unmasked detector and `debug_colors.passed` was not asserted. Round 4 masks only the intentional focus-ring box and asserts `debug_colors.passed == true` with `0` stray pixels on every sheet.
9. **Round 3 post-RED test edit in `c63e47f7` (S3):** After Round 3 RED (`364f132b`), commit `c63e47f7` added `GetLastHostSessionRequest()` (`OnlineMode == Offline`, `bUseLobbies == false`) assertions to `NoLyraReachablePresentation` at `Source/LyraGame/Tests/UI/MordecaiFrontEndTests.cpp:573-578`.
10. **Round 3 `20:44–21:05` ladder gap (S7, clarified in Round 5 S12):** Tier 1 ended at `20:44:13`, `04_python_tests.log` started at `20:44:33` and ran 58 minutes until `21:42:55`, and Tier 2 PIE started at `21:05:24`; no failed or restarted steps occurred in `Saved/Logs`, `Saved/Playtests`, or `Saved/TestLogs` during that window, and **the cause of the 21-minute wait before Tier 2 PIE started is unknown**.
11. **Round 4 RED provenance correction (Round 5 R2) & compile/classifier history:**
    - *K1+K2 gallery RED provenance (R2):* Round 4's K1+K2 gallery RED (`01_red_k1_k2_at_c41e33dc.log`) did **not** run a committed script at `c41e33dc`; it ran a temporary uncommitted script (`check_red_c41e33dc.py` from a Temp folder) over Round 3's `c41e33dc`/`c63e47f7` gallery captures, and the K1/K2 gallery assertions were only committed later in `d0783b9e`. From Round 5 onward, all RED check scripts are committed to the branch before running.
    - *Round 4 compile error (`34827de8` -> `944fdab9`) & pixel-classifier refinement (`d0783b9e` -> `057e1cb0`):* Commit `34827de8` failed to compile (`SetTipData` typo instead of `SetTip` and deprecated `USizeBox::bOverride_*` access); commit `944fdab9` corrected compilation before running Tier 1 RED (`03_red_tier1_k1.log`). At `d0783b9e`, `capture_us112_front_end.py`'s initial keycap pixel classifier assumed black HC faces and rectangular borders (missing white HC faces and Pill rounded corners); commit `057e1cb0` switched to BFS face-moat clearance and refined opt-in vertical padding to `7/9px`, after which the entire ladder re-ran from scratch at `057e1cb0`.
12. **Round 5 errored run & solo reruns (`01:06–02:04` -> `04:18–04:49` MT):**
    - Both laptop/cloud workers went offline at ~`01:50 AM MT` (and a `01:53 AM` resume failed while offline). Prior to the disconnect, steps `01`–`08` (`01_dev_build`, `02_shipping_build`, `03_tier1_full`, `04_python_tests`, `05_playtest_lint`, `06_content_guard`, `07_tier2_pie_run1`, `08_tier2_pie_run2`) finished cleanly at `401d52d1` (`dirty=false`).
    - Two steps in the `01:06–01:43` window were tainted and archived under `ladder/earlier_attempts/`: (a) `09_package_attempt1_double_spawn.log` suffered an accidental double-spawn of `package_playtest.py` (`011752` collided on `.body` with `011501` before `011501` succeeded); (b) `17_full_sweep_attempt1_overlapped_fail.log` ran concurrently with `04_python_tests.log` and failed `us079_inventory.py` (`walk_to aborted: the player is dead at (-85, 351)` on DevTestMap).
    - Upon worker recovery at `04:15 AM MT`, stale processes were terminated and steps `09` through `17` (clean package, Tier 3 boots x3, all four galleries + refreshed marketing stills, and full sweep) were rerun completely solo and sequentially at `401d52d1` (`dirty=false`), all exiting `0` with `0` retries.
13. **Exact gallery commands (Round 5 `@ 401d52d1`):**
   - `py Scripts/capture_us112_front_end.py --out-dir ... --commit 401d52d1ed0657bd5a8919b7cffd19b12c406f50 --marketing-dir ...`
   - `py Scripts/tin_tally_gallery.py --run-dir ...`
   - `py Scripts/capture_us109_menu_auxiliaries.py --skip-live --out-dir ... --commit 401d52d1ed0657bd5a8919b7cffd19b12c406f50`
   - `py Scripts/capture_us108_pause_shell.py --out-dir ...`

### Round 5 Summary (D12, R1, R2, S8–S12)
- **R1 / D12 (32 px keycap height, vertical centring & 32x32 Loading `F`):** Set `MinDesiredWidth(32.f)` and `HeightOverride(32.f)` on all 10 front-end keycaps (`TitleHintUp/Down/Select`, `TitlePlayConfirm` wrapped in `ConfirmKeySizeBox`, `ExpeditionHintLeft/Right/Start/Back`, `ExpeditionCardStart` primary & compact dev, `LoadingTipKey`), keeping Round 4's `8 px` inter-cap gap. In `UMordecaiKeycapWidget`'s opt-in `bUseCenteredFrontEndPadding` branch (default non-front-end branch unchanged), set `KeycapLabel->SetLineHeightPercentage(1.0f)`, `PadH = 12.f` (Pill) / `9.f` (Square), and optical descender-aware vertical padding (`NormalTop = bHasDescender ? 1.f : 2.f`, `NormalBot = bHasDescender ? 3.f : 2.f` for `g`/`j`/`p`/`q`/`y`). Exported unrotated `"local_size"` in `MordecaiTinTallyGallerySubsystem.cpp` so tilted caps (`-2.5 deg` `TitlePlayConfirm`, `-1.5 deg` `ExpeditionCardStart`) report exact unrotated `W x 32.0`. Added `--verify-existing <dir>` and interior-face connected-component BFS + R1 height (`32 +/- 1 px` at 1080p scaled by `vh/1080`) + vertical centring (`|top - bottom| <= 2 px`) + `LoadingTipKey` `32x32` square assertions to `Scripts/capture_us112_front_end.py` while keeping all Round 4 horizontal clearance and gap assertions.
- **R2 (RED provenance):** Corrected the Round 4 K1+K2 gallery RED provenance in Disclosure 11, Round 4 Evidence below, and PR #254; committed the Round 5 RED gallery script (`813c7589`) before running it against Round 4's `057e1cb0` captures.
- **S8 (Narrow K2 `debug_colors` ring mask):** Replaced `debug_color_stats_excluding_box` with `debug_color_stats_excluding_ring(png_path, outer_box, inner_box)` masking only the hollow focus-ring band (`outer_box` minus `inner_box`; `band_in=18` for `-2.5 deg` `PlayButton`, `band_in=14` for `-1.5 deg` `primary_card_0`), so debug colours inside the focused card or tag still fail.
- **S9 (K1 pixel-check docstring):** Reworded `measure_keycap_pixel_clearance`'s docstring in `Scripts/capture_us112_front_end.py` to describe the interior-face BFS clearance and centring checks accurately without claiming `label_border_overlap > 0` is asserted.
- **S10 (Dev-card negative control):** Added explicit failure assertions (`else:` branch) in `Scripts/capture_us112_front_end.py` when fewer than 2 dev rects are reported so `dev_card_0` negative control fails instead of silently skipping.
- **S11 (PR body length):** Trimmed PR #254 body under 800 words with detailed history kept in this story.
- **S12 (Story text):** Updated `TipKeySizeBox` above to `MinDesiredWidth=32, HeightOverride=32` (D12) and stated plainly in Disclosure 10 that the cause of the Round 3 21-minute wait before Tier 2 PIE is unknown.
- **Merge guidance vs US-110 (#245):** Whichever of US-110 (#245) and US-112 merges second must resolve `MordecaiKeycapWidget.cpp` by keeping US-110's `KeycapGlyphScaleBox` block (including `SetVisibility` and the cast on `KeycapGlyphScaleBox->Slot`) and placing US-112's opt-in padding branch inside it (keeping a cast on `KeycapGlyph->Slot` compiles but silently drops opt-in glyph padding); `MordecaiAgentBridgeState.cpp` and decisions-log guidance remain unchanged.

### Verification Evidence — Round 5 (Final Code & Package Commit `401d52d1ed0657bd5a8919b7cffd19b12c406f50`)
All logs carry `START`/`END`/`EXIT`/`COMMIT`/`DIRTY` headers in the Round 5 agent-store bundle (`us112-<head8>` named in PR #254, with `SHA256SUMS` over every file).

- **Main Merge Check:** `origin/main` fetched at `779a4744` (`0` commits ahead of `HEAD`; no new merge needed).
- **Round 5 RED Proofs (`@ 813c7589`, `dirty=false`, committed scripts):**
  - R1 gallery RED (`01_red_gallery_r1_vs_r4.log`): ran committed `Scripts/capture_us112_front_end.py --verify-existing` against Round 4's `057e1cb0` gallery captures (`us112-6eb4f2e3/ladder/gallery_us112`) -> exit `1`, `119 PASS, 42 FAIL out of 161` (every new R1 assertion failed: 20 height checks `48.4..53.3px`, 20 vertical centring checks `v_diff=6..10px`, 2 Loading `F` square checks `34.0x48.4`; all 119 prior assertions + S8 ring-band `debug_colors` passed).
  - Dev Editor build (`02_red_dev_build.log`): exit `0` (`73.17s`).
  - Tier 1 R1 RED (`03_red_tier1_r1.log`, `Mordecai.UI.FrontEnd`): exit `1`, `5 passed, 1 failed out of 6` (`HintKeycapsSizedToLabelWithClearance` failed every D12/R1 check: `HeightOverride==32 (got 0.0)`, `MinDesiredWidth==32 (got 34.0)`, `LineHeightPercentage<=1.05 (got 1.20)`, vertical padding `7.0/9.0`, `Title.PlayConfirm` missing parent `USizeBox`).
- **Builds (`@ 401d52d1`, `dirty=false`):**
  - Dev Editor (`01_dev_build.log`): exit `0` (real 4-action rebuild, `58.64s`).
  - Shipping (`02_shipping_build.log`, `LyraGame-Win64-Shipping.exe`): exit `0` (real 3-action rebuild, `71.06s`).
- **Tier 1 Headless Tests (`03_tier1_full.log`, `@ 401d52d1`):** exit `0`, **`1076 passed, 0 failed out of 1076`** (`Saved\TestLogs\tests-20261211-010849.log`).
- **Python Full Test Suite (`04_python_tests.log`, `@ 401d52d1`):** exit `0`, **`947 run, 0 failed, 0 errors, 0 skipped`** (`3484.1s`).
- **Playtest Lint (`05_playtest_lint.log`, `@ 401d52d1`):** exit `2` (expected per D1 — no Tier 4 script until US-118).
- **Content Guard (`06_content_guard.log`, `@ 401d52d1`):** exit `0` (`uncommitted_content` PASS, `scripts_without_assets` PASS).
- **Tier 2 PIE Smoke x2 (`07_tier2_pie_run1.log`, `08_tier2_pie_run2.log`, `@ 401d52d1`):** exit `0` x2, **`26/26` PASS** each (`UnrealEditor` closed).
- **Clean Solo Development Package (`09_package.log`, `@ 401d52d1`):** exit `0`, `commit=401d52d1ed0657bd5a8919b7cffd19b12c406f50`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261211-041840.log` (`5.6 min`, solo rerun after earlier double-spawn archived in `earlier_attempts/`).
- **Solo Tier 3 Packaged Boots (never `--allow-stale`, `@ 401d52d1`):**
  - `DevTestMap` (`10_boot_devtestmap.log`): exit `0`, PASS (`Saved\Playtests\20261211-042447-boot`).
  - `MovementTestMap` (`11_boot_movementtestmap.log`): exit `0`, PASS (`Saved\Playtests\20261211-042522-boot`).
  - `--frontend` (`12_boot_frontend.log`): exit `0`, PASS (`Saved\Playtests\20261211-042542-boot`).
- **All Four Galleries (solo, `@ 401d52d1`, numeric verification only; visual sign-off rests with coordinator):**
  - **US-112 Front-End Gallery** (`13_gallery_us112.log`): exit **`0`**, **`161/161` PASS** (`us112_gallery_report.json`: all 6 `debug_colors.passed == true` with S8 ring-band-only masking and `0` stray debug pixels; S10 `dev_card_0` negative control `0`/`0`; gaps `Up->Down = 8.0px`, `Left->Right = 8.0px`; every keycap `H == 32.0px`, `|T - B| <= 1 px`; `LoadingTipKey` `32.0x32.0` square). Refreshed 3 1080p diorama marketing stills + updated `manifest.md` archived under `marketing/us112/`.
  - **Foundation + HUD Gallery** (`14_gallery_foundation_hud.log`): exit **`0`**, **`26/26` PASS** (`passed: true`).
  - **US-109 Menu Auxiliaries Gallery** (`15_gallery_us109.log`): exit **`0`**, **`23/23` PASS** (`passed: true`).
  - **US-108 Pause Shell Gallery** (`16_gallery_us108.log`): exit **`0`**, **`104/104` PASS** (`passed: true`).
- **Solo Full Tier 4 Sweep (`17_full_sweep.log`, `py Scripts/playtest_story.py --all`, `@ 401d52d1`):**
  - exit **`0`**, PASS (`Saved\Playtests\20261211-043435-sweep`): **`7/7` Tier 3 boots PASS**, **`30/30` Tier 4 scripts PASS**, **`0` retries**, **`script_pass_to_fail: []`**, **`check_pass_to_fail: []`** vs laptop baseline `Saved\Playtests\20261208-111008-sweep` (solo rerun after overlapped Attempt 1 failure archived in `earlier_attempts/`).

#### Round 5 Keycap Measurements (`us112_gallery_report.json`, 1080p, `pix_face_ltrb [L, T, R, B]`)
| Keycap (Label) | W x H (px) | Diorama `[L, T, R, B]` (`\|T-B\|`) | High Contrast `[L, T, R, B]` (`\|T-B\|`) |
|---|---|---|---|
| `TitleHintUp` (`Up`) | `45.0 x 32.0` | `[8, 6, 9, 6]` (`0`) | `[7, 5, 8, 5]` (`0`) |
| `TitleHintDown` (`Down`) | `71.0 x 32.0` | `[8, 8, 10, 7]` (`1`) | `[7, 7, 9, 6]` (`1`) |
| `TitleHintSelect` (`Enter`) | `90.0 x 32.0` | `[12, 8, 12, 7]` (`1`) | `[11, 7, 11, 6]` (`1`) |
| `TitlePlayConfirm` (`Enter`, `-2.5 deg`) | `90.0 x 32.0` | `[12, 6, 12, 6]` (`0`) | `[11, 5, 11, 6]` (`1`) |
| `ExpeditionHintLeft` (`Left`) | `71.0 x 32.0` | `[9, 7, 10, 7]` (`0`) | `[8, 6, 9, 6]` (`0`) |
| `ExpeditionHintRight` (`Right`) | `84.0 x 32.0` | `[8, 4, 10, 5]` (`1`) | `[7, 3, 9, 4]` (`1`) |
| `ExpeditionHintStart` (`Enter`) | `90.0 x 32.0` | `[12, 8, 12, 7]` (`1`) | `[11, 7, 11, 6]` (`1`) |
| `ExpeditionHintBack` (`Esc`) | `64.0 x 32.0` | `[12, 8, 13, 7]` (`1`) | `[11, 7, 12, 6]` (`1`) |
| `ExpeditionCardStart` (`Enter`, `-1.5 deg`) | `90.0 x 32.0` | `[11, 7, 11, 7]` (`0`) | `[10, 6, 10, 6]` (`0`) |
| `LoadingTipKey` (`F`) | `32.0 x 32.0` | `[9, 7, 10, 8]` (`1`) | `[8, 6, 9, 7]` (`1`) |

### Prior Verification Evidence — Round 4 (`057e1cb090a42bf1c0e7a90a5ce87f2db1fdb7f6`)
All logs carry `START`/`END`/`EXIT`/`COMMIT`/`DIRTY` headers in the Round 4 agent-store bundle (folder `us112-6eb4f2e3`, with `SHA256SUMS` over every file).

- **Main Merge Check:** `origin/main` fetched at `779a4744` (`0` commits behind `HEAD`; no new merge needed).
- **Round 4 RED Proofs (`dirty=false`):**
  - K1 + K2 gallery RED (`01_red_k1_k2_at_c41e33dc.log`, provenance corrected per Round 5 R2): ran a temporary uncommitted script (`check_red_c41e33dc.py` from a Temp folder) over Round 3's `c41e33dc`/`c63e47f7` gallery captures (the K1/K2 gallery assertions were only committed in `d0783b9e`) -> exit `1`, `18` failures — K2 `TitleScreen/high-contrast` (`2631` yellow px, `passed=false`) and `ExpeditionSelect/high-contrast` (`7404` yellow px, `passed=false`); K1 `ExpeditionSelect` `Left`/`Right` clipped (`clear=(L=0,R=0)`) and `4px` inter-cap gap (`< 6px`).
  - Tier 1 K1 RED (`03_red_tier1_k1.log` `@ 944fdab9`, after `34827de8` compile correction): exit `1`, `5 passed, 1 failed out of 6` (`HintKeycapsSizedToLabelWithClearance` failed every K1 SizeBox/padding/gap check while S1 frame-parity checks passed).
- **Builds (`@ 057e1cb0`, `dirty=false`):**
  - Dev Editor (`01_dev_build.log`): exit `0` (real 4-action rebuild of `Module.LyraGame.9.cpp` + link, 60.50s; prior `d0783b9e` rebuild was 8 actions).
  - Shipping (`02_shipping_build.log`, `LyraGame-Win64-Shipping.exe`): exit `0`.
- **Tier 1 Headless Tests (`03_tier1_full.log`, `@ 057e1cb0`):** exit `0`, **`1076 passed, 0 failed out of 1076`** (`Mordecai.UI.FrontEnd` `6/6`, `Mordecai.UI.LoadingScreen` `10/10`).
- **Python Full Test Suite (`04_python_tests.log`, `@ 057e1cb0`):** exit `0`, **`947 run, 0 failed, 0 errors, 0 skipped`**.
- **Playtest Lint (`05_playtest_lint.log`, `@ 057e1cb0`):** exit `2` (expected per D1 — no Tier 4 script until US-118).
- **Content Guard (`06_content_guard.log`, `@ 057e1cb0`):** exit `0` (`uncommitted_content` PASS, `scripts_without_assets` PASS).
- **Tier 2 PIE Smoke x2 (`07_tier2_pie_run1.log`, `08_tier2_pie_run2.log`, `@ 057e1cb0`):**
  - Run 1: exit `0`, **`26/26` PASS** (`verify_pie_front_end.py` PASS, direct calls tagged `[LOGIC]`).
  - Run 2 (`--no-launch`): exit `0`, **`26/26` PASS**.
- **Clean Development Package (`09_package.log`, `@ 057e1cb0`):** exit `0`, `commit=057e1cb090a42bf1c0e7a90a5ce87f2db1fdb7f6`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261210-230006.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`, `@ 057e1cb0`):**
  - `DevTestMap` (`10_boot_devtestmap.log`): exit `0`, PASS (`Saved\Playtests\20261210-230921-boot`, `10/10` PASS + `0` log errors).
  - `MovementTestMap` (`11_boot_movementtestmap.log`): exit `0`, PASS (`Saved\Playtests\20261210-230938-boot`, `10/10` PASS + `0` log errors).
  - `--frontend` (`12_boot_frontend.log`): exit `0`, PASS (`Saved\Playtests\20261210-230956-boot`, `10/10` PASS + `0` log errors).
- **All Four Galleries (`@ 057e1cb0`, numeric verification only; visual sign-off rests with coordinator):**
  - **US-112 Front-End Gallery** (`13_gallery_us112.log`): exit **`0`**, **`119/119` PASS** (`us112_gallery_report.json`: all 6 `debug_colors.passed == true` with `0` stray debug pixels; S4 focus rings `783`/`1247` Title + `0`/`0` Quit negative control, `4236`/`6734` Expedition + `0`/`0` dev_card_0 negative control; K1 gaps `Up->Down = 8.0px`, `Left->Right = 8.0px`; K1 clearances across all 20 keycaps: Square `geom_clear=[10,6,10,10]`, Pill `geom_clear=[14,6,14,10]` / tilted `[13.7..13.9, 6.2..6.7, 13.4..13.8, 10.3..10.8]`, `pix_outer >= [11,11,12,18]`, `pix_face >= [8,8,9,15]`). Refreshed 3 1080p diorama marketing stills + updated `manifest.md` archived under `marketing/us112/`.
  - **Foundation + HUD Gallery** (`14_gallery_foundation_hud.log`): exit **`0`**, **`26/26` PASS** (`passed: true`).
  - **US-109 Menu Auxiliaries Gallery** (`15_gallery_us109.log`): exit **`0`**, **`23/23` PASS** (`passed: true`).
  - **US-108 Pause Shell Gallery** (`16_gallery_us108.log`): exit **`0`**, **`104/104` PASS** (`passed: true`).
- **Full Tier 4 Sweep (`17_full_sweep.log`, `py Scripts/playtest_story.py --all`, `@ 057e1cb0`):**
  - exit **`0`**, PASS (`Saved\Playtests\20261210-231654-sweep`): **`7/7` Tier 3 boots PASS**, **`30/30` Tier 4 scripts PASS**, **`0` retries**, **`pass_to_fail: []`** vs laptop baseline `Saved\Playtests\20261208-111008-sweep` (`34/34` baseline PASS + `3` new PASS: `us108_pause_shell.py`, `us109_dialogs.py`, `us109_inventory_cards.py`).

### Prior Verification Evidence — Round 3 (`c63e47f70dde567593637d2df32b366582ff514a`)
All logs carry `START`/`END`/`EXIT`/`COMMIT`/`DIRTY` headers in the Round 3 agent-store bundle (folder `us112-<head8>` named in PR #254, with `SHA256SUMS` over every file).

- **Main Merge Check:** `origin/main` fetched at `779a4744` (`0` commits behind `HEAD`; already merged via `da308997`).
- **Round 3 RED Proofs (`@ 364f132b`, `dirty=false`):**
  - Dev Editor build (`00_red_build.log`): exit `0` (clean compile, zero errors).
  - `Mordecai.UI.FrontEnd` (`01_red_tier1_frontend.log`): exit `1`, `3 passed, 2 failed out of 5` (`NoLyraReachablePresentation` F3 real click path failed; `TitleFallbackTreeAndCopy` D6 arrow art + D7 label padding failed).
  - `Mordecai.UI.LoadingScreen` (`02_red_tier1_loading.log`): exit `1`, `9 passed, 1 failed out of 10` (`ManagerCreatedGamepadExcludesInventoryTip` F2 failed 5/20 loads leaking `"Press I again"` on Gamepad; `UnpausedNativeTickAdvancesThrobber` F4 passed immediately — see Disclosure 7).
  - US-112 Gallery RED (`03_red_gallery_f1.log` against Round 2 package): exit `1`, `9` FAILs (all 4 F1 focus-ring pixel checks `count=0`, all 4 D6 arrow-text checks, D8 HC veil `changed=0.0%`).
- **Builds (`@ c63e47f7`, `dirty=false`):**
  - Dev Editor (`01_dev_build.log`): exit `0`.
  - Shipping (`02_shipping_build.log`, `LyraGame-Win64-Shipping.exe`): exit `0`.
- **Tier 1 Headless Tests (`03_tier1_full.log`, `@ c63e47f7`):** exit `0`, **`1075 passed, 0 failed out of 1075`** (`Mordecai.UI.FrontEnd` `5/5`, `Mordecai.UI.LoadingScreen` `10/10`).
- **Python Full Test Suite (`04_python_tests.log`, `@ c63e47f7`):** exit `0`, **`947 run, 0 failed, 0 errors, 0 skipped`**.
- **Playtest Lint (`05_playtest_lint.log`, `@ c63e47f7`):** exit `2`, exact output: `[Story-Playtest] ERROR: US-112 has no Tier 4 playtest script (no Scripts/playtests/us*.py or issue*.py has STORY = 'US-112' or COVERS it; issue scripts run only via --all/--list or standalone, since normalize_story accepts US ids only).  A story with no input-driven AC needs none: run py Scripts/playtest_boot.py alone.`
- **Content Guard (`06_content_guard.log`, `@ c63e47f7`):** exit `0` (`uncommitted_content` PASS, `scripts_without_assets` PASS).
- **Tier 2 PIE Smoke x2 (`07_tier2_pie_run1.log`, `08_tier2_pie_run2.log`, `@ c63e47f7`):**
  - Run 1: exit `0`, **`26/26` PASS** (`verify_pie_front_end.py` PASS, direct calls tagged `[LOGIC]`).
  - Run 2 (`--no-launch`): exit `0`, **`26/26` PASS**.
- **Clean Development Package (`09_package.log`, `@ c63e47f7`):** exit `0`, `commit=c63e47f70dde567593637d2df32b366582ff514a`, `dirty=false`, `source_changed_during_build=false`, UAT log `Saved\Playtests\package-20261210-210803.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`, `@ c63e47f7`):**
  - `DevTestMap` (`10_tier3_devtest.log`): exit `0`, PASS (`Saved\Playtests\20261210-211820-boot`, `10/10` PASS checks + `INFO log_errors: 0`, `engine_loading.png` + `engine_01..03.png` non-blank).
  - `MovementTestMap` (`11_tier3_movement.log`): exit `0`, PASS (`Saved\Playtests\20261210-211838-boot`, `10/10` PASS checks + `INFO log_errors: 0`, `engine_loading.png` + `engine_01..03.png` non-blank).
  - `--frontend` (`12_tier3_frontend.log`): exit `0`, PASS (`Saved\Playtests\20261210-211855-boot`, `10/10` PASS checks + `INFO log_errors: 0`, `engine_loading.png` + `engine_01..03.png` non-blank).
- **All Four Galleries (`@ c63e47f7`, numeric verification only; visual sign-off rests with coordinator):**
  - **US-112 Front-End Gallery** (`13_gallery_us112.log`): exit **`0`**, **`85/85` PASS** (`us112_gallery_report.json`: F1 focus-ring pixels — Title diorama `783`, Title high-contrast `1247`, ExpeditionSelect diorama `4236`, ExpeditionSelect high-contrast `6734`, `0` debug/stray yellow pixels outside focus box; D6 text `Up`/`Down`/`Left`/`Right`; D8 `0.0%` diff on Title backdrop/stand-in and ExpeditionSelect thumbnail, High Contrast veil `100.0%` darkened `[46.0,65.0,42.0]->[18.0,27.0,13.0]`; D9 `760x368` plate with `44.0px` right tagline pad; V8 collapsed `Dev` excluded; V9 `throbber_frame=3`). Refreshed 3 1080p diorama marketing stills + rewritten CAPTURE-GUIDE `manifest.md` archived in store bundle under `marketing/us112/`.
  - **Foundation + HUD Gallery** (`14_gallery_foundation_hud.log`): exit **`0`**, **`26/26` PASS** (`summary.json`: `passed: true`, 13 components x 2 themes — D7 invariance proof).
  - **US-109 Menu Auxiliaries Gallery** (`15_gallery_us109.log`): exit **`0`**, **`23/23` PASS** (`us109_captures_report.json`: `passed: true` — D7 invariance proof).
  - **US-108 Pause Shell Gallery** (`16_gallery_us108.log`): exit **`0`**, **`104/104` PASS** (`pause_captures_report.json`: `passed: true` — D7 invariance proof).
- **Full Tier 4 Sweep (`17_full_sweep.log`, `py Scripts/playtest_story.py --all`, `@ c63e47f7`):**
  - exit **`0`**, PASS (`Saved\Playtests\20261210-212446-sweep`): **`7/7` Tier 3 boots PASS**, **`30/30` Tier 4 scripts PASS**, **`0` retries**, **`pass_to_fail: []`** vs laptop baseline `Saved\Playtests\20261208-111008-sweep` (`27/27` baseline PASS + `3` new PASS: `us108_pause_shell.py`, `us109_dialogs.py`, `us109_inventory_cards.py`).

### Limitations & Follow-Ups
- **Not player-reachable yet:** Front-end experience, real playlist assets, diorama backdrop, cooked wiring, `UCommonBoundActionBar` hint bars, and Tier 4 acceptance of AC-112.5 belong to **US-118** (`NOT YET PLAYABLE — pending US-118`, explicitly tracked under `AC-118.7`).
- **Marketing motion clip not captured:** A live front-end navigation transition clip requires both the playable front end (US-118) and real-time video capture.
- **Visual review pending coordinator:** Per the 2026-11-26 media-viewing decision, screenshots and marketing stills were verified numerically only; visual sign-off rests with the coordinator.
