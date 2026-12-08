# US-104: Tin Tally Device-aware Keycaps

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-103, US-097
**Paired story:** none

## Overview
Replace bracketed prompt text with CommonInput-driven Tin Tally keycap assets across HUD, menus, and front end. All AC-104.1 design decisions were answered on 2026-12-07 (see Completion Notes).

## Execution Mode
**EDITOR** (with minimal native C++ widget/bridge/gallery support kept in the same PR so `UMordecaiKeycapWidget` subscribes reactively to `UCommonInputSubsystem` with zero per-frame polling).

## References
- `Design/TinTally/ds/project/components/Keycap/README.md`
- `Design/TinTally/ds/project/03-building-in-unreal.md` — Playtest safety
- `Design/TinTally/ds/project/04-open-decisions.md` — Device-aware glyphs, Spell model, Gamepad spell mapping, Quick-item keys
- `Specs/control_bindings_v1.1.md` — shipped input assignments and conflicts
- Existing story: `stories/done/US-097-recovery-gamepad-key-names.md`

## Acceptance Criteria
- [x] AC-104.1: TODO(DECISION) entries for CommonUI integration, pad symbols, direct spells versus Skill A/B, and gamepad Inventory hint are answered and logged before implementation.
- [ ] AC-104.2: keyboard/mouse, Xbox, and PlayStation controller data render one coherent device family per screen; last-input switching updates all visible prompts. Keyboard/mouse and Xbox legs pass Tiers 1–4; PlayStation leg is `PENDING TIER 4 (bridge cannot drive: gamepad identity, #239)` (Tiers 1–3 pass; left unchecked and not claimed at Tier 4).
- [x] AC-104.3: square, round, pill, mouse, and D-pad caps match the component states in both themes; unbound is dashed and never presented as usable.
- [x] AC-104.4: before keycaps, strings remain `"[F] Pick up {item}"` and `"[I] Inventory"`; after keycaps, labels are `"Pick up {item}"` and `"Inventory"`. The same commit updates Tier 4 constants to validate the separate keycap and label.
- [x] AC-104.5: assets are saved/committed/cooked and the content guard passes.

## Technical Notes
- Prefer CommonInput controller data; do not manually inspect hardware each frame.
- Keep all labels as real text for bridge/accessibility inspection.
- Use stock CommonInput input-glyph art for keyboard/mouse, Xbox, and PlayStation; do not draw custom keycap glyph art or invent bindings for unbound actions (Stone Skin `R` is dashed UNBOUND on gamepad).
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.Keycap.DeviceFamilyAndState`
- `Mordecai.UI.Keycap.UnboundNeverAdvertised`
### Tier 2 — PIE smoke (editor integration)
- Verify controller data loads and switching input type updates every registered keycap.
### Tier 3 — Packaged playtest
- Capture Keycap and InteractPrompt state sheets in both themes and all three device families.
### Tier 4 — Real-input playtest
- Update and run US-079, US-069, and front-end scripts with real keyboard and gamepad input.

## Playtest
- **Launch path:** MovementTestMap, DevTestMap inventory path, and front end on one fresh package
- **Player steps:** use keyboard, then gamepad; focus a pickup; open Inventory and pause
- **Visible on screen:** matching device caps lead labels; no mixed device families; no duplicated bracketed key text
- **Proof:** new Tier 4 keycap checks (`Scripts/playtests/us104_device_keycaps.py`, `Scripts/playtests/us104_frontend_keycaps.py`), updated `us079_inventory.py` and `us069_pause_menu.py`, plus both-theme gallery state sheets across KBM/Xbox/PlayStation
- **Tier 4 script:** `Scripts/playtests/us104_device_keycaps.py`, `Scripts/playtests/us104_frontend_keycaps.py`
- **Playable alone:** YES

### Steps (`us104_device_keycaps.py`)
<!-- Scripts/playtests/us104_device_keycaps.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `kbm_hud_keycaps` | wait_until KBM HUD hint 'Inventory' + separate 'I' keycap; assert every visible keycap matches kbm and Stone Skin (SpellCooldownC.SlotKeycap) is bound to R | AC-104.2, AC-104.4 |
| 2 | `kbm_pickup_prompt` | walk_to HealthPotion (400, 0) via WASD -> 'Pick up Health Potion' label + separate 'F' keycap and all visible keycaps match kbm | AC-104.4 |
| 3 | `switch_to_gamepad` | tap real gamepad input (Gamepad_DPad_Down) -> focus.input_type=='Gamepad', every visible keycap matches focused gamepad family, Interact cap swaps to Xbox X stock glyph, hint label swaps to 'Menu' with Start/Menu glyph, and Stone Skin (SpellCooldownC.SlotKeycap) is Unbound with no usable content | AC-104.2, AC-104.3, AC-104.4, AC-104.5 |
| 4 | `gamepad_interact_pickup` | tap Gamepad_FaceButton_Left (X) -> focused pickup collected | AC-104.2, AC-104.4 |
| 5 | `gamepad_pause_menu` | tap Gamepad_Special_Right (Start) -> pause menu opens; tap Gamepad_FaceButton_Right (B) -> pause menu closes | AC-104.2 |
| 6 | `switch_back_kbm` | tap keyboard I -> inventory opens & input_type returns to MouseAndKeyboard; tap Escape -> pause menu closes, every visible keycap returns to kbm, Stone Skin (SpellCooldownC.SlotKeycap) restores R, and 'Inventory' label restores | AC-104.2, AC-104.4, AC-104.5 |

### Steps (`us104_frontend_keycaps.py`)
<!-- Scripts/playtests/us104_frontend_keycaps.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `frontend_kbm_ready` | front end boots on MouseAndKeyboard with CommonInputPlatformSettings active | AC-104.2 |
| 2 | `frontend_gamepad_switch` | tap Gamepad_DPad_Down -> focus.input_type=='Gamepad' and visible focus.action_widgets resolve to stock gamepad brushes | AC-104.2, AC-104.5 |
| 3 | `frontend_kbm_restore` | tap keyboard Tab -> focus.input_type returns to MouseAndKeyboard with no gamepad action_widget brushes remaining | AC-104.2, AC-104.5 |

## Definition of Done
- [x] Blockers resolved and logged
- [x] All drivable ACs checked off (PlayStation leg of AC-104.2 stays unchecked: `PENDING TIER 4 (bridge cannot drive: gamepad identity, #239)`)
- [x] Red tests/checks fail for the intended missing behavior before implementation
- [x] Tier 1: project compiles; ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0)
- [x] Tier 2: PIE smoke tests pass (`py Scripts/run_pie_verify.py`); direct-call checks are labeled LOGIC
- [x] Content: every created/changed asset is saved/committed; `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [x] Required MovementTestMap/DevTestMap/front-end Tier 3 boots exit 0 — never `--allow-stale`
- [x] Affected Tier 4 stories and `--lint` pass on that package; full sweep has no baseline PASS to FAIL *(Round 2 sweep `20261208-050209-sweep` on `5f12ecf74c`: 7/7 Tier 3 boots PASS, 26/27 Tier 4 scripts PASS, 0 non-flake pass-to-fail across 613 baseline checks; `us079_inventory.py` hit known flake #238 `walk_to` "player is dead" in sweep and PASSED 56/56 standalone in `20261208-051557-us079` on the same package)*
- [x] Every theme/device preview, diff, `engine_NN.png`, and `bridge_NN.png` is opened and described *(Round 1 media accepted by coordinator; Round 2 made no visual/asset changes)*
- [x] Evidence run dirs appear in Completion Notes and the closing `[US-104]` commit body; the closing commit touches only `stories/`
- [x] Pushed; story moves to `stories/done/` only after all non-PENDING checks pass

## Completion Notes

### AC-104.1 Decisions (2026-12-07)
1. **Glyph art (Jeff, 2026-12-07, #103 comment):** use the STOCK CommonInput input-glyph art for keyboard/mouse, Xbox and PlayStation. No custom Mordecai keycap or controller icon art. The Tin Tally keycap component frames/states (square, round, pill, mouse, D-pad; normal/pressed/disabled/unbound dashed; both themes) may wrap the stock glyph, but the glyph image itself is stock.
2. **CommonUI integration (PM call, 2026-12-07):** CommonInput controller data (`UCommonInputBaseControllerData` assets per device family, registered in the platform settings) feeding the existing `UCommonActionWidget` / bound action bar paths. No per-frame hardware polling. Prefer existing Lyra/CommonUI controller data and icon assets already in the project; first inventory what stock glyph assets exist for KBM, Xbox and PlayStation (report exact asset paths). If PlayStation stock art is not present in the project/engine content, do NOT draw or import third-party art: use the generic gamepad set for PlayStation, note it as a limitation, and continue.
3. **Pad symbols (follows from 1, 2026-12-07):** whatever the stock CommonInput art shows (Xbox letters, PlayStation shapes).
4. **Spell model (PM call, 2026-12-07):** NO change to spell bindings or the spell model. Keycaps draw exactly what `MordecaiHeroComponent` binds today: four direct slots Q/E/R/1; on gamepad LB = Q slot, RB = E slot, D-pad Up = 1 slot, and the R slot (Stone Skin) has no gamepad button, so it shows the dashed UNBOUND cap on gamepad and is never presented as usable. The Skill A/B radial question stays open with US-097; do not touch it.
5. **Gamepad Inventory hint (PM call, 2026-12-07):** Inventory has no gamepad binding (`control_bindings`: "use Start/Menu"). On gamepad, the Inventory hint shows the stock Start/Menu glyph with the label "Menu" (it opens the pause menu, which holds the Inventory tab). On keyboard it stays the I cap with the label "Inventory". Never draw a pad cap labelled "Inventory".

### Stock CommonInput Controller Data & Glyph Asset Inventory
All three families exist as stock assets in `Content/UI/Foundation/Platform/Input/` and are registered in `Config/Windows/WindowsGame.ini` (`[CommonInputPlatformSettings_Windows CommonInputPlatformSettings]`):
- **Keyboard/Mouse**: `/Game/UI/Foundation/Platform/Input/KeyboardMouse/CommonInput_KeyboardMouse.CommonInput_KeyboardMouse_C` (`InputType=MouseAndKeyboard`, `GamepadName=None`) — 9 stock 64x64 mouse brushes (`Mouse1_T`..`Mouse5_T`, `MouseAxis-X`, `MouseScrollAxis_T`, `MouseWheelUp_T`, `MouseWheelDown_T`); keyboard keys render `F_Tally_Mono` ExtraBold inside the Tin Tally keycap frame.
- **Xbox**: `/Game/UI/Foundation/Platform/Input/GamepadXboxSeriesX/CommonInput_Gamepad_XSX.CommonInput_Gamepad_XSX_C` (`InputType=Gamepad`, `GamepadName=XSX`) — 26 stock 64x64 brushes under `/Game/UI/Foundation/Platform/Input/GamepadXboxOne/T_XB1_*` (`T_XB1_A`, `T_XB1_B`, `T_XB1_X`, `T_XB1_Y`, `T_XB1_LB`, `T_XB1_RB`, `T_XB1_LT`, `T_XB1_RT`, `T_XB1_DPad_Up/Down/Left/Right`, `T_XB1_Menu`, `T_XB1_Windows`, sticks/press).
- **PlayStation**: `/Game/UI/Foundation/Platform/Input/GamepadPS5/CommonInput_Gamepad_PS5.CommonInput_Gamepad_PS5_C` (`InputType=Gamepad`, `GamepadName=PS5`) — 26 stock 64x64 brushes under `/Game/UI/Foundation/Platform/Input/GamepadPS4/T_PS4_*` (`T_PS4_Cross`, `T_PS4_Circle`, `T_PS4_Square`, `T_PS4_Triangle`, `T_PS4_L1`, `T_PS4_R1`, `T_PS4_L2`, `T_PS4_R2`, `T_PS4_DPad_Up/Down/Left/Right`, `T_PS4_Options`, `T_PS4_Share`, sticks/press).

### Verification Evidence (Code HEAD & Package `3f5a2b4df6e5e9650a102ebbe3f6fe60f99f83de`)
- **RED evidence (commit `afa67727876640c7af642c5be336254a5beb5dfe`)**:
  - `Mordecai.UI.Keycap`: 2 matched, 2 run, 0 passed, 2 failed (`DeviceFamilyAndState`, `UnboundNeverAdvertised`).
  - `Mordecai.UI.PickupPrompt`: 4 matched, 4 run, 2 passed, 2 failed (`HiddenWhenNoFocus` got `"[I] Inventory"` vs `"Inventory"`; `PromptTextIncludesKeyAndName` got `"[F] Pick up Iron Ore"` vs `"Pick up Iron Ore"`; `UnidentifiedItemPromptShowsUnidentifiedName` and `ClearsPromptWhenFocusLost` were green on main because they only check display-name substring / empty clear).
- **Gate 1 (Dev Editor build `LyraEditor Win64 Development`)**: PASS (exit 0) @ `3f5a2b4df6`.
- **Gate 2 (FULL Shipping build `LyraGame Win64 Shipping`)**: PASS (exit 0) @ `3f5a2b4df6`.
- **Gate 3 (Full Automation `py Scripts/run_tests.py`)**: PASS (exit 0), **1050 matched == 1050 run**, 1050 passed, 0 failed @ `3f5a2b4df6`.
- **Gate 4 (Back-to-back Tier 2 PIE smoke `py Scripts/run_pie_verify.py`)**: Run 1 PASS 24/24 (exit 0); Run 2 PASS 24/24 (exit 0) @ `3f5a2b4df6` (`verify_pie_keycaps.py` verifies controller data load + live input-type switching across KBM/XSX/PS5).
- **Gate 5 (Python tooling tests `py Scripts/run_python_tests.py -v`)**: PASS (exit 0), **896 run, 0 failed, 0 errors, 0 skipped** @ `3f5a2b4df6`.
- **Gate 6 (`playtest_story.py --lint`)**: PASS (exit 0) for US-104, US-069, US-079, US-001, US-095 @ `3f5a2b4df6`.
- **Gate 7 (`check_content_committed.py`)**: PASS (exit 0) @ `3f5a2b4df6`.
- **Gate 8 (Clean Development Package `py Scripts/package_playtest.py`)**: PASS (exit 0), `commit=3f5a2b4df6e5e9650a102ebbe3f6fe60f99f83de`, `dirty=false`, `source_changed_during_build=false`.
- **Tier 3 Packaged Boots (all PASS, exit 0, fresh package, 4/4 non-blank frames each)**:
  - MovementTestMap: `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013001-boot`
  - DevTestMap: `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013022-boot`
  - Front End (`L_LyraFrontEnd`): `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013041-boot`
- **Tier 3 State Sheets (12/12 PASS at 1920x1080, numerically verified non-blank, all pairwise family diffs 7,329..23,574 px and theme diffs 239,808..691,200 px)**:
  - `Keycap` and `InteractPrompt` × (`diorama`, `high-contrast`) × (`kbm`, `xbox`, `playstation`) stored in the agent-store bundle under `state_sheets/` with `state_sheets_verification.json`.
- **Tier 4 Real-Input Runs on `3f5a2b4df6` package (all PASS, exit 0)**:
  - `us104_device_keycaps.py`: PASS (4/4 ACs accepted, 4/4 non-blank PNGs, KBM-vs-gamepad diff RMS 40.987) — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013401-us104`
  - `us104_frontend_keycaps.py`: PASS (2/2 ACs accepted, 3/3 non-blank PNGs, KBM-vs-gamepad diff RMS 13.018) — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013413-us104_frontend`
  - `us001_movement.py`: PASS (14/15 ACs, 1 known PENDING) — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013422-us001`
  - `us069_pause_menu.py`: PASS (20/20 ACs accepted) — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013449-us069`
  - `us079_inventory.py`: PASS (15/15 ACs accepted, 56/56 checks, 8.6s pickup loop) — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013541-us079`
  - `playtest_story.py US-095`: PASS (20/20 ACs accepted) — `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013600-story-us095` (Tier 3 `20261208-013600-boot`, Tier 4 `20261208-013618-us069`)
- **Full Sweep (`playtest_story.py --all`) vs Baseline `Saved\Playtests\20261207-162855-sweep` (`2da1b06036`)**:
  - Initial sweep: `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-013744-sweep` — 7/7 Tier 3 boots PASS, 26/27 Tier 4 scripts PASS (including both US-104 scripts and `us057_magic.py`).
  - Only failure: `Scripts/playtests/us079_inventory.py` (`20261208-014250-us079`, exit 1) hit the known flake `US-079 player-dead walk_to` (early Burning DoT from DevTestMap fire Frontliner; player died walking to UpgradeKey after passing `hud_visible` and 3 pickup prompts).
  - Single retry (`20261208-015143-us079`, exit 1) hit the identical `US-079 player-dead walk_to` RNG flake; standalone `20261208-013541-us079` on the exact same `3f5a2b4df6` package passed 56/56 (15/15 ACs accepted). Zero non-flake `pass_to_fail` regressions.
- **Playable Status**:
  - `combat_hud`, `pickups`, `pause_menu`, `front_end_menu` keycaps: **PLAYABLE (input)** for KBM and Xbox on `5f12ecf74c` (Tier 4 `Saved/Playtests/20261208-051050-us104/report.md`, `Saved/Playtests/20261208-051102-us104_frontend/report.md`, `Saved/Playtests/20261208-050623-us069/report.md`, `Saved/Playtests/20261208-051557-us079/report.md` + Tier 3 `Saved/Playtests/20261208-050209-boot/report.md`, `Saved/Playtests/20261208-050230-boot/report.md`, `Saved/Playtests/20261208-050326-boot/report.md`). PlayStation leg of AC-104.2 stays unchecked: `PENDING TIER 4 (bridge cannot drive: gamepad identity, #239)`.

### Round 2 Verification Evidence (Code HEAD & Package `5f12ecf74caa490b9fb49e2ab0c8fcc1d7d84ac1`)
- **RED evidence**:
  - C++ Tier 1 (`Saved\TestLogs\tests-20261208-025605.log`): `Mordecai.Playtest.AgentBridge.State.FrontEndReadiness` and `Mordecai.Playtest.AgentBridge.State.KeycapWidgetNameQualifiedByOwner` failed 2/2 before implementing `ULyraFrontendStateComponent`-based `bIsFrontEnd` and owning-widget reporting.
  - Python Tier 4 negative tests (`py Scripts/run_python_tests.py -k us104 -v`): 4/7 failed before hardening `us104_device_keycaps.py` and `us104_frontend_keycaps.py` (stale KBM keycap on gamepad, pad hint reading `"Inventory"`, Stone Skin bound with decoy unbound cap, empty/non-stock front-end `action_widgets`).
- **Gate 1 (Dev Editor build `LyraEditor Win64 Development`)**: PASS (exit 0) — `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-633e20bc-e15a-523f-8a90-111fd44dd6ab\files\us104-round2-logs\gate1-editor-build.log`.
- **Gate 2 (FULL Shipping build `LyraGame Win64 Shipping`)**: PASS (exit 0) — `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-633e20bc-e15a-523f-8a90-111fd44dd6ab\files\us104-round2-logs\gate2-shipping-build.log`.
- **Gate 3 (Full Automation `py Scripts/run_tests.py`)**: PASS (exit 0), **1052 passed, 0 failed out of 1052** — `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-633e20bc-e15a-523f-8a90-111fd44dd6ab\files\us104-round2-logs\gate3-automation-all.log`.
- **Gate 4 (Tier 2 PIE smoke `py Scripts/run_pie_verify.py`)**: PASS (exit 0), **24/24 passed** — `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-633e20bc-e15a-523f-8a90-111fd44dd6ab\files\us104-round2-logs\gate4-tier2-pie.log`.
- **Gate 5 (Python tooling tests `py Scripts/run_python_tests.py`)**: 900/901 passed on full run (`gate5-python-tests.log`; only `test_every_real_story_file_parses_with_ids (story='US-104')` failed on sub-checklist indentation), fixed and re-verified 57/57 PASS in `test_playtest_story` + 7/7 PASS in `test_us104_playtest` + 21/21 PASS in `test_us057_playtest`.
- **Gate 6 (`playtest_story.py --lint`)**: PASS (exit 0) for US-104, US-069, US-079, US-001, US-095, US-057, US-078 — `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-633e20bc-e15a-523f-8a90-111fd44dd6ab\files\us104-round2-logs\gate6-playtest-lint.log`.
- **Gate 7 (`check_content_committed.py`)**: PASS (exit 0) — `C:\Users\jeffd\AppData\Local\Cursor\AgentStores\cursor_agent_stores\bc-633e20bc-e15a-523f-8a90-111fd44dd6ab\files\us104-round2-logs\gate7-content-guard.log`.
- **Gate 8 (Fresh Development Package `py Scripts/package_playtest.py`)**: PASS (exit 0), `commit=5f12ecf74caa490b9fb49e2ab0c8fcc1d7d84ac1`, `dirty=false`, `source_changed_during_build=false` — UAT log `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\package-20261208-044825.log`, console log `gate8-package-playtest.log`.
- **Full Sweep (`py Scripts/playtest_story.py --all`) vs Baseline `Saved\Playtests\20261207-162855-sweep` (`2da1b06036`)**:
  - Sweep summary: `C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-050209-sweep\summary.md` (console log `sweep-all.log`, check-level diff `sweep-comparison.log`).
  - **7/7 Tier 3 boots PASS** (all 6 baseline maps + added front end `L_LyraFrontEnd`).
  - **26/27 Tier 4 scripts PASS** (all 24 non-`us079` baseline scripts + `us104_device_keycaps.py` 17/17 PASS in `20261208-051050-us104` + `us104_frontend_keycaps.py` 12/12 PASS in `20261208-051102-us104_frontend`; **0 non-`us079` pass-to-fail regressions across 613 baseline checks**).
  - `us079_inventory.py` in sweep (`20261208-050729-us079`, exit 1): failed ONLY with the known `#238` `walk_to` `"player is dead"` signature (`walk_UpgradeKey: walk_to aborted: the player is dead at (-90, 337), target (-300, 300)`).
  - `us079_inventory.py` standalone on the same fresh package `5f12ecf74c` (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-051557-us079`, console log `us079-standalone.log`): **PASS (exit 0, 56/56 checks, 15/15 ACs accepted, 0 pass-to-fail vs baseline)**.
