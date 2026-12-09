# US-109: Tin Tally Death, Dialog, Cards, and Status Details

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-104, US-108
**Paired story:** none

## Overview
Finish the supporting in-game menu surfaces: World-voice death, Mordecai dialogs, item/spell cards, and status tooltip. Visual/read-only behavior is ready; Equip/Use/Identify, campaign death, missing spell fields, and codex placement remain explicit blocked portions.

## Execution Mode
**HEADLESS**
Native fallback widgets consume the foundation and existing gameplay data.

## References
- `Design/TinTally/ds/project/components/{DeathScreen,Dialog,ItemCard,SpellCard,StatusTooltip}/README.md`
- `Design/TinTally/ds/BUILD.md` — D4, D8, D11, D14
- `Specs/control_bindings_v1.1.md` — menu/back/confirm input
- `Source/LyraGame/Mordecai/UI/MordecaiDeathScreenWidget.*`, inventory/status code
- Issues #27 and #62

## Acceptance Criteria
- [x] AC-109.1: DeathScreen keeps exact `"You Died"`, countdown and kills, uses World voice/family frame, remains on `UI.Layer.Game`, and preserves automatic arena respawn/layering.
- [x] AC-109.2: Mordecai Dialog uses `UI.Layer.Modal`, risky action left/safe action right, safe default focus, exact button text, and real keyboard/gamepad focus/back behavior. (Controller disconnect: PENDING TIER 4 (bridge cannot drive: device connect/disconnect))
- [x] AC-109.3: ItemCard renders decided inventory fields, rarity word+badge+color, comparison redundancy and empty/unidentified states without enabling nonexistent actions.
- [x] AC-109.4: SpellCard renders available spell fields and visibly omits undecided description/icon/role/live-state fields rather than fabricating copy.
- [x] AC-109.5: StatusTooltip uses the same display-name/icon source as StatusChip and exposes tagline/counterplay only when approved data exists.
- [ ] AC-109.6: all five components pass packaged preview comparison in both themes (pending coordinator visual review).

## Technical Notes
- Preserve `DeathText`, `CountdownText`, `KillCountText`.
- Add exact `UMordecaiConfirmationDialog`, `UMordecaiControllerDisconnectedScreen`, `UMordecaiItemCardWidget`, `UMordecaiSpellCardWidget`, and `UMordecaiStatusTooltipWidget`. Preserve dialog bindings `Text_Title`, `RichText_Description`, `EntryBox_Buttons`, `Border_TapToCloseZone`, `CancelAction`; preserve controller bindings `HBox_SwitchUser`, `Button_ChangeUser`; labels remain inspectable TextBlocks.
- TODO(DECISION): #27 Equip/Use; field versus Mage Tower Identify; campaign death; spell Description/Icon/AbilityType/scaled power; tooltip codex location/static status data.
- Blocked actions are hidden or unavailable per D24; they are not accepted by this story.
- No PIE-only paths: nothing depends on `IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or editor-only state.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.DeathScreen.CopyAndTheme`
- `Mordecai.UI.Dialog.SafeDefaultFocus`
- `Mordecai.UI.ItemCard.RarityAndUnavailableActions`
- `Mordecai.UI.SpellCard.AvailableDataOnly`
- `Mordecai.UI.StatusTooltip.SharesDisplayData`
### Tier 2 — PIE smoke (editor integration)
- Death/modal layer smoke and inventory/status focus smoke.
### Tier 3 — Packaged playtest
- Combat death, inventory cards, and dialog route captures.
### Tier 4 — Real-input playtest
- US-091 death layering, US-079 inventory, plus a new dialog focus/choice script.

## Playtest
- **Launch path:** CombatTestMap death path (`us091_death_layering.py`), DevTestMap inventory (`us109_inventory_cards.py` — separate from fenced `us079_inventory.py`), and front-end quit dialog (`us109_dialogs.py` on `L_LyraFrontEnd`)
- **Player steps:** die/respawn; open inventory empty and populated, focus unidentified/identified items, filter empty; open front-end quit dialog, navigate keyboard and gamepad focus, cancel with Back
- **Visible on screen:** exact death copy, safe-focused dialog, truthful cards/tooltips with no fake action
- **Proof:** Tier 4 checks and both-theme component comparisons (`Scripts/capture_us109_menu_auxiliaries.py`)
- **Tier 4 script:** `Scripts/playtests/us109_dialogs.py`, `Scripts/playtests/us109_inventory_cards.py` (plus existing `Scripts/playtests/us091_death_layering.py` and `Scripts/playtests/us079_inventory.py`)
- **Playable alone:** YES for unblocked surfaces; blocked actions remain unclaimed

<!-- Scripts/playtests/us109_dialogs.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `frontend_ready` | boot L_LyraFrontEnd -> experience==B_LyraFrontEnd_Experience, MouseAndKeyboard active | AC-109.2 |
| 2 | `dialog_open_safe_default` | navigate W_LyraFrontEnd to Quit Game (Gamepad_DPad_Down x4 + Gamepad_FaceButton_Bottom) -> MordecaiConfirmationDialog on UI.Layer.Modal with exact title 'Exit Game', buttons ['Yes', 'No'] (risky LEFT plain, safe RIGHT primary), and safe default focus | AC-109.2 |
| 3 | `dialog_focus_nav_kbm` | tap keyboard Left -> input_type switches to MouseAndKeyboard and focus moves to risky button (index 0); tap keyboard Right -> focus returns to safe button | AC-109.2 |
| 4 | `dialog_back_cancels_kbm` | tap Escape -> MordecaiConfirmationDialog closes safely and front end remains running | AC-109.2 |
| 5 | `dialog_open_gamepad` | reopen Quit Game via Gamepad_DPad_Down x4 + Gamepad_FaceButton_Bottom -> input_type == Gamepad, layer == UI.Layer.Modal, exact title/buttons, safe default focus | AC-109.2 |
| 6 | `dialog_focus_and_back_gamepad` | tap Gamepad_DPad_Left -> Gamepad_DPad_Right -> Gamepad_FaceButton_Right (B) -> dialog closes safely | AC-109.2 |
| 7 | `dialog_confirm_safe_gamepad` | reopen Quit Game via Gamepad -> press Gamepad_FaceButton_Bottom (A) on focused safe button ('No') -> dialog cancels safely and front end keeps running | AC-109.2 |

<!-- Scripts/playtests/us109_inventory_cards.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `empty_inventory_polish` | tap I -> Inventory empty state shows 'Inventory is empty.' centered in ListAreaOverlay, 8 filter buttons with 8/8 padding verified from bridge geometry, and hides MordecaiItemCardWidget; tap Escape -> closes | AC-109.3 |
| 2 | `walk_amulet` | walk_to(-400, 0) -> within 60 cm of TestPickup_MysteriousAmulet | - |
| 3 | `pickup_amulet` | focus TestPickup_MysteriousAmulet and tap F -> inventory.count >= 1 | - |
| 4 | `walk_sword_waypoint` | walk_to(-250, -150) -> waypoint clear of Box_02 | - |
| 5 | `walk_sword` | walk_to(-300, -300) -> within 60 cm of TestPickup_RustySword | - |
| 6 | `pickup_sword` | focus TestPickup_RustySword and tap F -> inventory.count >= 2 | - |
| 7 | `item_card_unidentified` | tap I -> click unidentified amulet row -> compact MordecaiItemCardWidget renders colour rarity word ('PURPLE'), '?' stamp, 'Unidentified Purple Amulet', 'Properties ???', omits Mage Tower note in compact mode, and has no Equip/Use button | AC-109.3 |
| 8 | `item_card_identified` | click amulet Identify button -> MordecaiItemCardWidget updates to 'Mysterious Amulet' without 'Properties ???' and with no Equip/Use button | AC-109.3 |
| 9 | `item_card_filter_empty` | click Armor filter -> 'No items match this filter.' shown and ItemCard hidden; click All filter -> ItemCard reappears; tap Escape -> pause menu closes | AC-109.3 |

## Definition of Done
- [x] Decisions for any claimed blocked action are logged; all claimed ACs checked; red tests fail first
- [x] Tier 1: project compiles; ALL `Mordecai.*` automation and affected Python tests pass
- [x] Tier 2: `py Scripts/run_pie_verify.py` passes; direct-call checks are labeled LOGIC
- [x] Content guard: `py Scripts/check_content_committed.py` exits 0
- [x] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [x] CombatTestMap/DevTestMap/front-end Tier 3 routes used by claimed ACs exit 0 — never `--allow-stale`
- [x] Affected death/inventory/dialog Tier 4 stories and `--lint` pass; full sweep has no baseline PASS to FAIL
- [x] #27 is not claimed unless decided/implemented/tested; both-theme previews/diffs and every gameplay screenshot are opened/described (verified numerically per 2026-11-26 media-viewing decision; paths listed for coordinator visual review)
- [x] Evidence run dirs appear in Completion Notes and closing `[US-109]` commit body; closing commit touches only `stories/`
- [x] Pushed; story moves to `stories/done/` only after all claimed ACs pass

## Completion Notes
### PM Calls Logged (2026-12-08, `stories/PLANNER_LOG.md:3166-3173`)
1. **Blocked actions / TODO(DECISION) defaults:** All US-109 `TODO(DECISION)` items take the D24 default (hide, do not accept). `UMordecaiItemCardWidget` Equip/Use actions stay hidden until implemented (`#27` / N22); no field-vs-Mage-Tower Identify change.
2. **DeathScreen scope:** Arena death only, no respawn button, no campaign death. Remote clients getting no death screen stays deferred to `#222` (no `State_Dead` or replication changes).
3. **ControllerDisconnected & Dialog copy:** `UMordecaiControllerDisconnectedScreen` shows on PC as well when the active gamepad disconnects, has no `"Continue"` button, and auto-dismisses when that gamepad reconnects or the player uses keyboard/mouse. Confirmation/error dialogs use the failure text the code already reports, falling back to `"Something went wrong."` where none exists.
4. **SpellCard data & hosting:** Static `UMordecaiSpellDataAsset` fields only (no live cooldown state, no new fields added to `UMordecaiSpellDataAsset`); renders `BasePower`, omits `Description`/`Icon`/`AbilityType` (role falls back to `"Spell"`). Hosted in the Tin Tally design gallery and Tier 1 automation tests only (no live spell-inspect screen exists yet).
5. **StatusTooltip data:** `DisplayName` (shared with `UMordecaiStatusEffectIndicatorWidget` / `StatusChip`) and remaining duration only; no codex, no new `UMordecaiStatusDisplayDataAsset`, no counterplay text (Bleeding's `"X sec"` does not ship).
6. **Issue `#242` folds:** Inventory filter button padding updated to `8/8` per the Inventory card, and empty-state `"Inventory is empty."` tag centered rather than bottom-pinned.

### Implementation Summary (packaged commit `84707e49afffa8beb922aa246e8e26969b362625`)
- **AC-109.1 (DeathScreen):** Restyled `UMordecaiDeathScreenWidget` (`Source/LyraGame/Mordecai/UI/MordecaiDeathScreenWidget.h/.cpp`) with World-voice crimson inlay mat, circular countdown seal, dark veil (`VeilDeath`), preserved `DeathText` (`"You Died"`), `CountdownText`, and `KillCountText`, kept `UI.Layer.Game` via `UMordecaiDeathScreenComponent` (`Source/LyraGame/Mordecai/UI/MordecaiDeathScreenComponent.h/.cpp`) and automatic arena respawn.
- **AC-109.2 (Dialogs & Controller Disconnected):** Added `UMordecaiConfirmationDialog` (`Source/LyraGame/Mordecai/UI/MordecaiConfirmationDialog.h/.cpp`), `UMordecaiDialogButton` (`MordecaiDialogButton.h/.cpp`), and `UMordecaiControllerDisconnectedScreen` + `UMordecaiControllerDisconnectSubsystem` (`MordecaiControllerDisconnectedScreen.h/.cpp`), wired in `Config/DefaultGame.ini` (`[/Script/LyraGame.LyraUIMessaging]`). Preserved Lyra bindings (`Text_Title`, `RichText_Description`, `EntryBox_Buttons`, `Border_TapToCloseZone`, `CancelAction`, `HBox_SwitchUser`, `Button_ChangeUser`). Enforces risky-left / safe-right button order, primary safe styling, safe default focus, and keyboard/gamepad focus + Back cancellation.
- **AC-109.3 (ItemCard & `#242` folds):** Added `UMordecaiItemCardWidget` (`Source/LyraGame/Mordecai/UI/MordecaiItemCardWidget.h/.cpp`) hosted in `UMordecaiInventoryWidget` (`MordecaiInventoryWidget.h/.cpp`) alongside `8/8` filter button padding and centered `"Inventory is empty."` empty state. Renders rarity word + badge + band color, comparison deltas (`+`/`-` + arrow + color), unidentified (`?`, `"Properties ???"`, Mage Tower note) vs identified states, and hides Equip/Use buttons (D24).
- **AC-109.4 (SpellCard):** Added `UMordecaiSpellCardWidget` (`Source/LyraGame/Mordecai/UI/MordecaiSpellCardWidget.h/.cpp`) rendering static `UMordecaiSpellDataAsset` fields (`SpellName`, `BasePower`, `SpellPointCost`, `WindupTime`, `CastTime`, `RecoveryTime`, `CooldownDuration`, `Range`, `Radius`, `ArcAngle`, `SpellSchool`, role fallback `"Spell"`) while visibly omitting unavailable `Description`/`Icon`/`AbilityType`/live-cooldown fields. Hosted in the Tin Tally gallery and Tier 1 tests.
- **AC-109.5 (StatusTooltip):** Added `UMordecaiStatusTooltipWidget` (`Source/LyraGame/Mordecai/UI/MordecaiStatusTooltipWidget.h/.cpp`) sharing display name/icon lookup with `UMordecaiStatusEffectIndicatorWidget` (read-only; no API change) and exposing tagline/counterplay only when approved data exists.
- **AC-109.6 (Gallery & Both-Theme Comparisons):** Registered all 5 components (`DeathScreen`, `Dialog`, `ItemCard`, `SpellCard`, `StatusTooltip`) in `UMordecaiTinTallyGallerySubsystem` (`Source/LyraGame/Mordecai/UI/TinTally/MordecaiTinTallyGallerySubsystem.cpp`) and added `Scripts/capture_us109_menu_auxiliaries.py`.
- **Parallel-Work Fence:** Respected PC2's US-110 fence; placed US-109 inventory-card checks in `Scripts/playtests/us109_inventory_cards.py` instead of editing fenced `Scripts/playtests/us079_inventory.py`, added dialog/card bridge inspection in a separate section of `MordecaiAgentBridgeState.cpp` without touching `actors[]`/`text_labels`/`MakeActorEntry`, kept `Scripts/tests/fake_bridge.py` strictly additive, and appended Section 10 to `Specs/agent_bridge_v1.md`.

### Verification Evidence (Code/Package Commit `84707e49afffa8beb922aa246e8e26969b362625`)
- **RED Commit (`1df0dfbb91f1cc16a451275451cf02ff8071af69`):** All 5 Tier 1 tests in `Source/LyraGame/Tests/UI/MordecaiMenuAuxiliariesTests.cpp` matched `1/1`, ran `1/1` (`matched == run`), and failed for the expected stub reasons (0 tests green on main).
- **Dev Editor Build (`LyraEditor Win64 Development`):** Exit `0` (`@ 84707e49`).
- **Shipping Build (`LyraGame Win64 Shipping`):** Exit `0` (`@ 84707e49`).
- **Tier 1 Automation (`py Scripts/run_tests.py`):** Exit `0` — `Matched: 1062, Passed: 1062, Failed: 0 (matched == run)` (`@ 84707e49`).
- **Tier 2 PIE Smoke (`py Scripts/run_pie_verify.py`):** Back-to-back Run 1 `25/25 PASS` (exit `0`) and Run 2 `25/25 PASS` (exit `0`) including `verify_pie_menu_auxiliaries.py` (`24/24 PASS`, direct calls tagged `[LOGIC]`) (`@ 84707e49`).
- **Python Test Gate (`py Scripts/run_python_tests.py -v`):** Exit `0` — `905 run, 0 failed, 0 errors, 0 skipped` (`@ 84707e49`).
- **Playtest Lint (`py Scripts/playtest_story.py US-109 --lint`):** Exit `0`, 0 problems (`@ 84707e49`).
- **Content Guard (`py Scripts/check_content_committed.py`):** Exit `0`, PASS (`@ 84707e49`).
- **Clean Development Package (`py Scripts/package_playtest.py`):** Exit `0`, `commit=84707e49afffa8beb922aa246e8e26969b362625`, `dirty=false`, `uat_log=Saved\Playtests\package-20261208-155820.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`):**
  - `MovementTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-160704-boot`) — 4 non-blank 1280x720 engine PNGs (`engine_loading.png`, `engine_01..03.png`).
  - `DevTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-160725-boot`) — 4 non-blank 1280x720 engine PNGs (`engine_loading.png`, `engine_01..03.png`).
  - `L_LyraFrontEnd` (`--frontend`): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-160744-boot`) — 4 non-blank 1280x720 engine PNGs (`engine_loading.png`, `engine_01..03.png`).
- **Both-Theme Captures (`Scripts/capture_us109_menu_auxiliaries.py`, 29/29 PASS, numerically verified at 1920x1080):**
  - Gallery Diorama vs HighContrast diffs: `DeathScreen` (`99.919%`, PSNR `14.848 dB`), `Dialog` (`54.371%`, `16.994 dB`), `ItemCard` (`27.868%`, `22.721 dB`), `SpellCard` (`33.265%`, `20.378 dB`), `StatusTooltip` (`33.26%`, `20.319 dB`).
  - Live gameplay Diorama vs HighContrast diffs: `live_dialog` (`99.735%`, `17.836 dB`), `live_itemcard_unid` (`99.849%`, `16.279 dB`), `live_itemcard_id` (`99.873%`, `16.28 dB`), `live_death` (`99.919%`, `16.36 dB`).
- **Tier 4 Real-Input Playtests (`@ 84707e49`):**
  - `us001_movement.py`: PASS (`Saved\Playtests\20261208-161214-us001`)
  - `us069_pause_menu.py` (covers US-095): PASS (`Saved\Playtests\20261208-161242-us069`)
  - `us079_inventory.py` (unmodified): initial FAIL on known flake `#238` (`Saved\Playtests\20261208-161334-us079`, `walk_UpgradeKey: player is dead`); retry 1 PASS (`Saved\Playtests\20261208-161544-us079`, 5 non-blank 1280x720 `bridge_01..05.png`)
  - `us091_death_layering.py`: PASS (`Saved\Playtests\20261208-161400-us091death`, 7 non-blank 1280x720 `bridge_01..07.png`)
  - `us091_weapon_hud.py`: PASS (`Saved\Playtests\20261208-161452-us091weapons`)
  - `us104_device_keycaps.py`: PASS (`Saved\Playtests\20261208-161602-us104`)
  - `us104_frontend_keycaps.py`: PASS (`Saved\Playtests\20261208-161615-us104_frontend`)
  - `us109_inventory_cards.py`: PASS (`Saved\Playtests\20261208-161624-us109_inventory`, 4 non-blank 1280x720 `bridge_01..04.png`)
  - `us109_dialogs.py`: PASS (`Saved\Playtests\20261208-161636-us109_dialogs`, 5 non-blank 1280x720 `bridge_01..05.png`)
- **Full Sweep (`py Scripts/playtest_story.py --all`):** PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-161724-sweep`) — `7/7` Tier 3 PASS, `29/29` Tier 4 PASS, `0` retries, `pass_to_fail: []` vs baseline `Saved\Playtests\20261208-111008-sweep` (`751330ad6a`, `7/7` Tier 3, `27/27` Tier 4).

### Still-Blocked / Explicitly Unclaimed Portions
- `#27` (N22): `ItemCard` Equip / Use actions remain hidden per D24 until equip/use gameplay actions exist.
- Field-vs-Mage-Tower Identify gating unchanged (Identify remains accessible per current US-079 behavior).
- Campaign death / respawn button omitted (arena death only; `#222` remote-client death screen remains deferred).
- `SpellCard` live cooldown state and undecided `Description`/`Icon`/`AbilityType` fields omitted; `SpellCard` hosted in Tin Tally design gallery and Tier 1 automation only (no live spell-book/loadout screen exists yet).
- `StatusTooltip` codex placement, static `UMordecaiStatusDisplayDataAsset`, and counterplay copy (including Bleeding `"X sec"`) omitted.
- Controller disconnect Tier 4 coverage: `PENDING TIER 4 (bridge cannot drive: device connect/disconnect)` (gap logged in `Specs/agent_playtest_plan_v1.md`).
- Media viewing: per the 2026-11-26 media-viewing decision, all screenshots and marketing captures were verified numerically only; visual sign-off rests with the coordinator.
