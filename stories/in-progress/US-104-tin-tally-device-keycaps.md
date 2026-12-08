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
- [ ] AC-104.2: keyboard/mouse, Xbox, and PlayStation controller data render one coherent device family per screen; last-input switching updates all visible prompts.
- [ ] AC-104.3: square, round, pill, mouse, and D-pad caps match the component states in both themes; unbound is dashed and never presented as usable.
- [ ] AC-104.4: before keycaps, strings remain `"[F] Pick up {item}"` and `"[I] Inventory"`; after keycaps, labels are `"Pick up {item}"` and `"Inventory"`. The same commit updates Tier 4 constants to validate the separate keycap and label.
- [ ] AC-104.5: assets are saved/committed/cooked and the content guard passes.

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
| 1 | `kbm_hud_keycaps` | wait_until KBM HUD hint 'Inventory' + separate 'I' keycap and KBM spell/swap keycaps | AC-104.2, AC-104.4 |
| 2 | `kbm_pickup_prompt` | walk_to HealthPotion (400, 0) via WASD -> 'Pick up Health Potion' label + separate 'F' keycap | AC-104.4 |
| 3 | `switch_to_gamepad` | tap real gamepad input (Gamepad_DPad_Down) -> focus.input_type=='Gamepad', Interact cap swaps to Xbox X stock glyph, hint label swaps to 'Menu' with Start/Menu glyph, and Stone Skin (R) slot shows Unbound dashed state | AC-104.2, AC-104.3, AC-104.4, AC-104.5 |
| 4 | `gamepad_interact_pickup` | tap Gamepad_FaceButton_Left (X) -> focused pickup collected | AC-104.2, AC-104.4 |
| 5 | `gamepad_pause_menu` | tap Gamepad_Special_Right (Start) -> pause menu opens; tap Gamepad_FaceButton_Right (B) -> pause menu closes | AC-104.2 |
| 6 | `switch_back_kbm` | tap keyboard I -> inventory opens & input_type returns to MouseAndKeyboard; tap Escape -> pause menu closes, HUD keycaps and 'Inventory' label restore to KBM | AC-104.2, AC-104.4, AC-104.5 |

### Steps (`us104_frontend_keycaps.py`)
<!-- Scripts/playtests/us104_frontend_keycaps.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `frontend_kbm_ready` | front end boots on MouseAndKeyboard with CommonInputPlatformSettings active | AC-104.2 |
| 2 | `frontend_gamepad_switch` | tap Gamepad_DPad_Down -> focus.input_type=='Gamepad' with XSX controller data | AC-104.2, AC-104.5 |
| 3 | `frontend_kbm_restore` | tap keyboard Tab -> focus.input_type returns to MouseAndKeyboard | AC-104.2, AC-104.5 |

## Definition of Done
- [x] Blockers resolved and logged
- [ ] All ACs checked off
- [ ] Red tests/checks fail for the intended missing behavior before implementation
- [ ] Tier 1: project compiles; ALL `Mordecai.*` automation tests pass (`py Scripts/run_tests.py` exits 0)
- [ ] Tier 2: PIE smoke tests pass (`py Scripts/run_pie_verify.py`); direct-call checks are labeled LOGIC
- [ ] Content: every created/changed asset is saved/committed; `py Scripts/check_content_committed.py` exits 0
- [ ] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [ ] Required MovementTestMap/DevTestMap/front-end Tier 3 boots exit 0 — never `--allow-stale`
- [ ] Affected Tier 4 stories and `--lint` pass on that package; full sweep has no baseline PASS to FAIL
- [ ] Every theme/device preview, diff, `engine_NN.png`, and `bridge_NN.png` is opened and described
- [ ] Evidence run dirs appear in Completion Notes and the closing `[US-104]` commit body; the closing commit touches only `stories/`
- [ ] Pushed; story moves to `stories/done/` only after all checks pass

## Completion Notes

### AC-104.1 Decisions (2026-12-07)
1. **Glyph art (Jeff, 2026-12-07, #103 comment):** use the STOCK CommonInput input-glyph art for keyboard/mouse, Xbox and PlayStation. No custom Mordecai keycap or controller icon art. The Tin Tally keycap component frames/states (square, round, pill, mouse, D-pad; normal/pressed/disabled/unbound dashed; both themes) may wrap the stock glyph, but the glyph image itself is stock.
2. **CommonUI integration (PM call, 2026-12-07):** CommonInput controller data (`UCommonInputBaseControllerData` assets per device family, registered in the platform settings) feeding the existing `UCommonActionWidget` / bound action bar paths. No per-frame hardware polling. Prefer existing Lyra/CommonUI controller data and icon assets already in the project; first inventory what stock glyph assets exist for KBM, Xbox and PlayStation (report exact asset paths). If PlayStation stock art is not present in the project/engine content, do NOT draw or import third-party art: use the generic gamepad set for PlayStation, note it as a limitation, and continue.
3. **Pad symbols (follows from 1, 2026-12-07):** whatever the stock CommonInput art shows (Xbox letters, PlayStation shapes).
4. **Spell model (PM call, 2026-12-07):** NO change to spell bindings or the spell model. Keycaps draw exactly what `MordecaiHeroComponent` binds today: four direct slots Q/E/R/1; on gamepad LB = Q slot, RB = E slot, D-pad Up = 1 slot, and the R slot (Stone Skin) has no gamepad button, so it shows the dashed UNBOUND cap on gamepad and is never presented as usable. The Skill A/B radial question stays open with US-097; do not touch it.
5. **Gamepad Inventory hint (PM call, 2026-12-07):** Inventory has no gamepad binding (`control_bindings`: "use Start/Menu"). On gamepad, the Inventory hint shows the stock Start/Menu glyph with the label "Menu" (it opens the pause menu, which holds the Inventory tab). On keyboard it stays the I cap with the label "Inventory". Never draw a pad cap labelled "Inventory".
