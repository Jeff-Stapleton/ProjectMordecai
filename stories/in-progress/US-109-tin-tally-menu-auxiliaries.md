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
- [ ] AC-109.1: DeathScreen keeps exact `"You Died"`, countdown and kills, uses World voice/family frame, remains on `UI.Layer.Game`, and preserves automatic arena respawn/layering.
- [ ] AC-109.2: Mordecai Dialog uses `UI.Layer.Modal`, risky action left/safe action right, safe default focus, exact button text, and real keyboard/gamepad focus/back behavior.
- [ ] AC-109.3: ItemCard renders decided inventory fields, rarity word+badge+color, comparison redundancy and empty/unidentified states without enabling nonexistent actions.
- [ ] AC-109.4: SpellCard renders available spell fields and visibly omits undecided description/icon/role/live-state fields rather than fabricating copy.
- [ ] AC-109.5: StatusTooltip uses the same display-name/icon source as StatusChip and exposes tagline/counterplay only when approved data exists.
- [ ] AC-109.6: all five components pass packaged preview comparison in both themes.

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
| 2 | `dialog_open_safe_default` | navigate W_LyraFrontEnd to Quit Game (Gamepad_DPad_Down x4 + Gamepad_FaceButton_Bottom) -> MordecaiConfirmationDialog ('Exit Game') appears on UI.Layer.Modal with risky LEFT, safe RIGHT (primary), and safe default focus | AC-109.2 |
| 3 | `dialog_focus_nav_kbm` | tap keyboard Left -> input_type switches to MouseAndKeyboard and focus moves to risky button (index 0); tap keyboard Right -> focus returns to safe button | AC-109.2 |
| 4 | `dialog_back_cancels_kbm` | tap Escape -> MordecaiConfirmationDialog closes safely and front end remains running | AC-109.2 |
| 5 | `dialog_open_gamepad` | reopen Quit Game via Gamepad_DPad_Down x4 + Gamepad_FaceButton_Bottom -> MordecaiConfirmationDialog opens in Gamepad mode with safe default focus | AC-109.2 |
| 6 | `dialog_focus_and_back_gamepad` | tap Gamepad_DPad_Left -> Gamepad_DPad_Right -> Gamepad_FaceButton_Right (B) -> dialog closes safely | AC-109.2 |

<!-- Scripts/playtests/us109_inventory_cards.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `empty_inventory_polish` | tap I -> Inventory empty state shows 'Inventory is empty.' centered (not bottom-pinned), 8 filter buttons with 8/8 padding, and no visible MordecaiItemCardWidget; tap Escape -> closes | AC-109.3 |
| 2 | `walk_amulet` | walk_to(-400, 0) -> within 60 cm of TestPickup_MysteriousAmulet | - |
| 3 | `pickup_amulet` | focus TestPickup_MysteriousAmulet and tap F -> inventory.count >= 1 | - |
| 4 | `walk_sword_waypoint` | walk_to(-250, -150) -> waypoint clear of Box_02 | - |
| 5 | `walk_sword` | walk_to(-300, -300) -> within 60 cm of TestPickup_RustySword | - |
| 6 | `pickup_sword` | focus TestPickup_RustySword and tap F -> inventory.count >= 2 | - |
| 7 | `item_card_unidentified` | tap I -> click unidentified amulet row -> MordecaiItemCardWidget renders rarity word, 'Unidentified Purple Amulet', 'Properties ???', Mage Tower note, and no Equip/Use button | AC-109.3 |
| 8 | `item_card_identified` | click amulet Identify button -> MordecaiItemCardWidget updates to 'Mysterious Amulet' without 'Properties ???' and with no Equip/Use button | AC-109.3 |
| 9 | `item_card_filter_empty` | click Armor filter -> 'No items match this filter.' shown and ItemCard hidden; click All filter -> ItemCard reappears; tap Escape -> pause menu closes | AC-109.3 |

## Definition of Done
- [ ] Decisions for any claimed blocked action are logged; all claimed ACs checked; red tests fail first
- [ ] Tier 1: project compiles; ALL `Mordecai.*` automation and affected Python tests pass
- [ ] Tier 2: `py Scripts/run_pie_verify.py` passes; direct-call checks are labeled LOGIC
- [ ] Content guard: `py Scripts/check_content_committed.py` exits 0
- [ ] Work committed FIRST, then `py Scripts/package_playtest.py` exits 0 for that exact clean commit
- [ ] CombatTestMap/DevTestMap/front-end Tier 3 routes used by claimed ACs exit 0 — never `--allow-stale`
- [ ] Affected death/inventory/dialog Tier 4 stories and `--lint` pass; full sweep has no baseline PASS to FAIL
- [ ] #27 is not claimed unless decided/implemented/tested; both-theme previews/diffs and every gameplay screenshot are opened/described
- [ ] Evidence run dirs appear in Completion Notes and closing `[US-109]` commit body; closing commit touches only `stories/`
- [ ] Pushed; story moves to `stories/done/` only after all claimed ACs pass

## Completion Notes
<Filled in by the implementing agent; list every still-blocked behavior.>
