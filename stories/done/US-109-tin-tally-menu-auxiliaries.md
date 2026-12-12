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
- [x] AC-109.2: Mordecai Dialog (`UMordecaiConfirmationDialog` / `UMordecaiErrorDialog`) uses `UI.Layer.Modal`, risky action left/safe action right, safe default focus, exact button text, footer hint bar inside the plate, single-button Back keycap, and real keyboard/gamepad focus/back behavior.
- [ ] AC-109.2b: Controller disconnect (`UMordecaiControllerDisconnectedScreen` / `UMordecaiControllerDisconnectSubsystem`) shows on active gamepad disconnect and auto-dismisses on reconnect or KBM input — PENDING TIER 4 (bridge cannot drive: device connect/disconnect; bridge gap B6).
- [x] AC-109.3: ItemCard renders decided inventory fields, rarity word+badge+color, comparison redundancy (gallery-only; no live item-to-weapon mapping exists) and empty/unidentified states (including `bShowPartialInfoBeforeIdentify` off) without enabling nonexistent actions.
- [x] AC-109.4: SpellCard renders available spell fields and visibly omits undecided description/icon/role/live-state fields rather than fabricating copy.
- [x] AC-109.5: StatusTooltip uses the same display-name/icon source as StatusChip and exposes tagline/counterplay only when approved data exists.
- [x] AC-109.6: all five components pass packaged preview comparison in both themes (coordinator visual review 2026-12-10 of package 063f439e, diorama + high-contrast; `Yes`/`No` dialog labels accepted for this merge, verb labels tracked as a follow-up).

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
| 2 | `title_no_wrap` | TitleScreen Up on Play stays Play (no wrap); Down x2 stays Quit (no wrap) | AC-109.2 |
| 3 | `dialog_open_safe_default` | navigate Tin Tally TitleScreen to Quit (Gamepad_DPad_Down x2 + Gamepad_FaceButton_Bottom) -> MordecaiConfirmationDialog on UI.Layer.Modal with exact title 'Quit to desktop?', buttons ['Yes', 'No'] (risky LEFT plain, safe RIGHT primary), and safe default focus | AC-109.2 |
| 4 | `dialog_focus_nav_kbm` | tap keyboard Left -> input_type switches to MouseAndKeyboard and focus moves to risky button (index 0); tap keyboard Right -> focus returns to safe button | AC-109.2 |
| 5 | `dialog_back_cancels_kbm` | tap Escape -> MordecaiConfirmationDialog closes safely and front end remains running | AC-109.2 |
| 6 | `dialog_open_gamepad` | reopen Quit dialog via Gamepad_DPad_Down x2 + Gamepad_FaceButton_Bottom -> input_type == Gamepad, layer == UI.Layer.Modal, exact title/buttons, safe default focus | AC-109.2 |
| 7 | `dialog_focus_and_back_gamepad` | tap Gamepad_DPad_Left -> Gamepad_DPad_Right -> Gamepad_FaceButton_Right (B) -> dialog closes safely | AC-109.2 |
| 8 | `dialog_confirm_safe_gamepad` | reopen Quit Game via Gamepad -> press Gamepad_FaceButton_Bottom (A) on focused safe button ('No') -> dialog cancels safely and front end keeps running | AC-109.2 |

<!-- Scripts/playtests/us109_inventory_cards.py -->

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `empty_inventory_polish` | tap I -> Inventory empty state shows 'Inventory is empty.' centered in ListAreaOverlay, 8 filter buttons with 8/8 padding verified from bridge geometry, and hides MordecaiItemCardWidget; tap Escape -> closes | AC-109.3 |
| 2 | `walk_amulet` | walk_to(-400, 0) -> within 60 cm of TestPickup_MysteriousAmulet | - |
| 3 | `pickup_amulet` | focus TestPickup_MysteriousAmulet and tap F -> inventory.count >= 1 | - |
| 4 | `walk_sword_waypoint` | walk_to(-250, -150) -> waypoint clear of Box_02 | - |
| 5 | `walk_sword` | walk_to(-300, -300) -> within 60 cm of TestPickup_RustySword | - |
| 6 | `pickup_sword` | focus TestPickup_RustySword and tap F -> inventory.count >= 2 | - |
| 7 | `item_card_unidentified` | tap I -> click unidentified amulet row -> compact MordecaiItemCardWidget renders colour rarity word ('PURPLE'), '?' stamp, 'Unidentified Purple Amulet', 'Properties ???', omits Mage Tower note in compact mode, keeps last text block inside card rect, and has no Equip/Use button | AC-109.3 |
| 8 | `item_card_identified` | click amulet Identify button -> MordecaiItemCardWidget updates to 'Mysterious Amulet' without 'Properties ???', keeps last text block inside card rect, and has no Equip/Use button | AC-109.3 |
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
### PM Calls Logged (`stories/PLANNER_LOG.md` & `Specs/design_decisions_log.md`)
1. **Blocked actions / TODO(DECISION) defaults (Round 1):** All US-109 `TODO(DECISION)` items take the D24 default (hide, do not accept). `UMordecaiItemCardWidget` Equip/Use actions stay hidden until implemented (`#27` / N22); no field-vs-Mage-Tower Identify change.
2. **DeathScreen scope (Round 1):** Arena death only, no respawn button, no campaign death. Remote clients getting no death screen stays deferred to `#222` (no `State_Dead` or replication changes).
3. **ControllerDisconnected & Dialog copy (Round 1 + Round 2 refinement):** `UMordecaiControllerDisconnectedScreen` shows on PC as well when the active gamepad disconnects, has no `"Continue"` button, and auto-dismisses when that gamepad reconnects or the player uses keyboard/mouse. Non-error confirmation dialogs with an empty body collapse the body; `"Something went wrong."` fallback applies to error dialogs only.
4. **SpellCard data & hosting (Round 1):** Static `UMordecaiSpellDataAsset` fields only (no live cooldown state, no new fields added to `UMordecaiSpellDataAsset`); renders `BasePower`, omits `Description`/`Icon`/`AbilityType` (role falls back to `"Spell"`). Hosted in the Tin Tally design gallery and Tier 1 automation tests only (no live spell-inspect screen exists yet).
5. **StatusTooltip data (Round 1):** `DisplayName` (shared with `UMordecaiStatusEffectIndicatorWidget` / `StatusChip`) and remaining duration only; no codex, no new `UMordecaiStatusDisplayDataAsset`, no counterplay text (Bleeding's `"X sec"` does not ship).
6. **Issue `#242` folds (Round 1):** Inventory filter button padding updated to `8/8` per the Inventory card, and empty-state `"Inventory is empty."` tag centered rather than bottom-pinned (partially addresses `#242`; `#242` stays open).
7. **ItemCard rarity band text (Round 2 PM call):** Follow `ItemCard/README.md` exactly — the rarity band displays the colour word upper-cased (`COMMON`, `GREEN`, `BLUE`, `PURPLE`, `RED`, `GOLD`, e.g., `"PURPLE · Amulet"`), matching `"Unidentified Purple Amulet"`.
8. **Controller-reconnect dismissal clarification (Round 3 PM call, 2026-12-09):** `UMordecaiControllerDisconnectSubsystem` dismisses `UMordecaiControllerDisconnectedScreen` on any `Connected` device event for this player's `PlatformUserId` without requiring a `UInputDeviceSubsystem` hardware identifier or a specific prior `ActiveGamepadDeviceId` (aligned in both `stories/PLANNER_LOG.md` and `Specs/design_decisions_log.md`).
9. **Dialog hint bar inside the plate (Round 3 PM call, 2026-12-10):** Overrides `Design/TinTally/ds/project/components/Dialog/README.md` (lines 19, 62), which says the hint bar sits centred 24 px under the plate: `UMordecaiConfirmationDialog` / `UMordecaiErrorDialog` draw the footer hint bar inside the plate, so it can never float over gameplay or other UI under the modal. The Dialog card should be updated to match.

### Playable Status (`STORY_FORMAT.md` §4)
- Playable status: death_screen — PLAYABLE (input) (Tier 4 Saved/Playtests/20261210-113032-us091death/report.md + Tier 3 Saved/Playtests/20261210-112432-boot/report.md @ 063f439e1f)
- Playable status: dialogs — PLAYABLE (input) (Tier 4 Saved/Playtests/20261210-113208-us109_dialogs/report.md + Tier 3 Saved/Playtests/20261210-112449-boot/report.md @ 063f439e1f)
- Playable status: inventory_item_card — PLAYABLE (input) (Tier 4 Saved/Playtests/20261210-113220-us109_inventory/report.md + Tier 3 Saved/Playtests/20261210-112432-boot/report.md @ 063f439e1f)
- Playable status: controller_disconnect — PLAYABLE (boot) — input not yet accepted (PENDING TIER 4 (bridge cannot drive: device connect/disconnect); Tier 3 Saved/Playtests/20261210-112432-boot/report.md @ 063f439e1f)
- Playable status: spell_card — NOT PLAYABLE (no live host; Tin Tally gallery and Tier 1 automation only)
- Playable status: live_item_comparison — NOT PLAYABLE (no item-to-weapon mapping on `UMordecaiItemDefinition`; Tin Tally gallery and Tier 1 automation only)

### Round 3 Implementation Summary (Final Code & Package Commit `063f439e1f68f326fd21fd029b9def4db3762b23`)
- **Item 1 & Item 5 (Controller disconnect reconnect & Tier 1 coverage — commit `19421594`):**
  - `Source/LyraGame/Mordecai/UI/MordecaiControllerDisconnectedScreen.h/.cpp`: on `EInputDeviceConnectionState::Connected` for this player's `PlatformUserId`, immediately hides `ActiveScreen` / clears pending state without requiring a `UInputDeviceSubsystem` Gamepad hardware identifier; removed unused `ActiveGamepadDeviceId` and legacy `Handle*ForTest` hooks; added `HasConnectedGamepadForUser` + `SetHardwareIdentifierResolverForTest` so Tier 1 exercises the real delegate handler for both remaining-gamepad-scan `true` and `false`, `FTSTicker::GetCoreTicker().Tick` deferred retry, and real-delegate `Connected` dismissal with no hardware identifier.
  - Updated `Specs/agent_playtest_plan_v1.md` B6 to state exact Tier 1 coverage; appended synchronized 2026-12-09 clarification entries to `Specs/design_decisions_log.md` and `stories/PLANNER_LOG.md`.
- **Item 6 & Item 7 (Dialog pool reset, single-button Back keycap / primary OK, footer hint bar — commit `34137ab3`):**
  - `Source/LyraGame/Mordecai/UI/MordecaiConfirmationDialog.h/.cpp`: `EntryBox_Buttons` Reset lambda now clears `Button.SetTriggeringInputAction(FDataTableRowHandle())` so pooled buttons cannot retain stale `CancelAction`; fallback OK button and single-button error dialogs are styled primary with the leading Back keycap (`SetLeadingBackKeycapVisible(bIsPrimary)`); moved `DialogHintBar` inside `DialogPlateOverlay`'s `BodyStack` footer so it renders inside the plate in both live and gallery (`GetDialogPlateWidget()` / `GetHintBarWidget()`).
- **Item 8 (ItemCard clipping, `bShowPartialInfoBeforeIdentify`, bridge/gallery geometry & marketing stills-only — commit `063f439e`):**
  - `Source/LyraGame/Mordecai/UI/MordecaiItemCardWidget.h/.cpp`: set explicit `WrapTextAt` on `ItemNameText`, `UnidentifiedNote`, `DescriptionText`, and `EffectList` lines for both compact (`320 px`) and full (`384 px`) widths; implemented `bShowPartialInfoBeforeIdentify == false` so unidentified items with partial info off display `"Unknown Item"`, rarity+type band (`ItemType` only, never leaking `Subtype`), and collapse `UnidentifiedStamp`, `UnidentifiedNoteRow`, `StatStripBorder`, `EffectList`, and `DescriptionText`.
  - `Source/LyraGame/Mordecai/UI/TinTally/MordecaiTinTallyGallerySubsystem.cpp`: enabled `SetAutoSize(true)` on ItemCard gallery canvas slots so cards grow vertically to fit without bottom clipping; emitted `gallery_geometry` metadata rects for `Dialog` and all 3 `ItemCard` fixtures.
  - `Source/LyraGame/Mordecai/Playtest/MordecaiAgentBridgeState.cpp` & `Specs/agent_bridge_v1.md` (§10 only): added `dialog.plate_rect`, `dialog.hint_bar_rect`, and `item_card.{card_rect, last_text, last_text_rect, all_texts_inside_card}` to `widgets[]`; asserted in `us109_dialogs.py`, `us109_inventory_cards.py`, and `capture_us109_menu_auxiliaries.py`.
  - `Scripts/capture_us109_marketing.py`: added `--stills-only` / `--reuse-clip-from` mode, documented the 4.5 s capture respawn countdown vs 3 s shipping default in `manifest.md`, and ensured all `_tmp_*` directories are cleaned up.

### Round 3 Verification Evidence (Final Code & Package Commit `063f439e1f68f326fd21fd029b9def4db3762b23`)
- **Round 3 RED Proofs (`@ 731198c5`, before Round 3 implementation):**
  - Python RED (`logs/red_python.log`): `py Scripts/run_python_tests.py -k us109 -v` exited `1` (`9 run, 3 failed` on missing `dialog.plate_rect` / `item_card` geometry metadata).
  - C++ RED (`logs/red_cpp_tests.log`, `logs/red_cpp_ue.log`): `2 matched == 2 performed, 2 failed` (`Mordecai.UI.Dialog.SafeDefaultFocus` failed 6 new assertions across Items 5/6/7; `Mordecai.UI.ItemCard.RarityAndUnavailableActions` failed 12 new assertions across Item 8). Note: the `FTSTicker::GetCoreTicker().Tick(0.016f)` deferred layout retry assertion (Item 1a) was already green on `d6854d6b` because `EnsureRetryTicker()` already registered the core ticker in Round 2.
- **Dev Editor Build (`LyraEditor Win64 Development`):** Exit `0` (`@ 063f439e`, `logs/green_dev_build.log`).
- **FULL Shipping Build (`LyraGame Win64 Shipping`, Item 9):** Exit `0` (`@ 063f439e`, `logs/green_shipping_build.log`; cleaned `Intermediate\Build\Win64\x64\LyraGame\Shipping\LyraGame` and Shipping binaries first — log proves UHT + 18/18 actions compiled all 16 `Module.LyraGame.1..16.cpp` unity files and linked `LyraGame-Win64-Shipping.exe`).
- **Tier 1 Automation (`py -X utf8 Scripts/run_tests.py`):** Exit `0` — `Matched: 1062, Performed: 1062, Passed: 1062, Failed: 0` (`@ 063f439e`, `logs/green_tier1.log`, `logs/green_tier1_ue.log`). Count remains `1062` because Round 3 added assertions inside the existing `Mordecai.UI.Dialog.SafeDefaultFocus` and `Mordecai.UI.ItemCard.RarityAndUnavailableActions` test classes (zero tests added, removed, or renamed).
- **Tier 2 PIE Smoke (`py Scripts/run_pie_verify.py`):** Back-to-back Run 1 `25/25 PASS` (exit `0`, `logs/green_tier2_run1.log`) and Run 2 `25/25 PASS` (exit `0`, `logs/green_tier2_run2.log`) (`@ 063f439e`, zero flakes or retries).
- **Python Test Gate (`py -X utf8 Scripts/run_python_tests.py -v`):** Exit `0` — `910 run, 0 failed, 0 errors, 0 skipped` (`@ 063f439e`, `logs/green_python.log`). Disclosure: an earlier attempt on Dec 9 (`logs/green_python_interrupted_20261209.log`) was cut off at 01:29 MT when the laptop dropped offline; the full suite was rerun from scratch on Dec 10 and passed cleanly.
- **Playtest Lint (`py Scripts/playtest_story.py US-109 --lint`):** Exit `0`, 0 problems (`@ 063f439e`, `logs/green_lint.log`).
- **Content Guard (`py Scripts/check_content_committed.py`):** Exit `0`, PASS (`@ 063f439e`, `logs/green_content_guard.log`).
- **Clean Development Package (`py Scripts/package_playtest.py`):** Exit `0`, `commit=063f439e1f68f326fd21fd029b9def4db3762b23`, `dirty=false`, `source_changed_during_build=false`, `uat_log=Saved\Playtests\package-20261210-111623.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`, `@ 063f439e`):**
  - `MovementTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-112412-boot`)
  - `DevTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-112432-boot`)
  - `L_LyraFrontEnd` (`--frontend`): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-112449-boot`)
- **Both-Theme Captures (`Scripts/capture_us109_menu_auxiliaries.py`, `@ 063f439e`, 43/43 numeric & geometry assertions PASS — theme-distinct check only, NOT a design-preview comparison):**
  - Gallery `Dialog` (both themes): `confirm_hint_bar_rect=[643.5, 608.65, 353, 38.4]` inside `confirm_plate_rect=[500, 394.95, 640, 282.11]` (`hint_bar_inside_plate=True`).
  - Gallery `ItemCard` (both themes): `GalleryRealItemCard_Rare`, `GalleryRealItemCard_Unid` (`card_rect=[1088, 344, 384, 487.91]`, `last_text='A humming charm sealed with arcane wax.'`, `last_text_rect=[1110, 719.36, 340, 84.55]`), and `GalleryRealItemCard_Gold` all have `all_texts_inside_card=True`.
  - Live `Dialog` (both themes): `hint_bar_rect=[783.5, 612.7, 353, 38.4]` inside `plate_rect=[640, 398.9, 640, 282.1]` (`hint_bar_inside_plate=True`).
  - Live `ItemCard` (both themes): `live_itemcard_unid` and `live_itemcard_id` both have `all_texts_inside_card=True`.
- **Tier 4 Real-Input Playtests (`@ 063f439e`):**
  - `us001_movement.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-112854-us001`)
  - `us069_pause_menu.py` (covers US-095): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-112921-us069`)
  - `us079_inventory.py` (unmodified): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113013-us079`)
  - `us091_death_layering.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113032-us091death`)
  - `us091_weapon_hud.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113123-us091weapons`)
  - `us104_device_keycaps.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113147-us104`)
  - `us104_frontend_keycaps.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113159-us104_frontend`)
  - `us109_dialogs.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113208-us109_dialogs` — 19/19 PASS, `hint_bar_rect=[560.3, 407.8, 159.3, 22.1]` inside `plate_rect=[426.7, 270.1, 426.7, 179.8]`; 6 non-blank `bridge_01..06.png`)
  - `us109_inventory_cards.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-113220-us109_inventory` — 20/20 PASS, `empty_tag_center_err=(0.1,0.1)dp`, `filter_padding=(7.9,8.0)dp`, unidentified `last_text_rect=[757.3, 370.1, 184, 54.5]` inside `card_rect=[742.7, 198.7, 213.3, 244.7]`, identified `last_text_rect=[757.3, 302.4, 184, 81.8]` inside `card_rect=[742.7, 198.7, 213.3, 204.2]`; 4 non-blank `bridge_01..04.png`)
- **Full Sweep (`py Scripts/playtest_story.py --all`, `@ 063f439e`):**
  - Final Sweep Run 2 (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-114938-sweep`, `logs/full_sweep_run2.log`): `7/7` Tier 3 PASS, `28/29` Tier 4 initial PASS (`us079_inventory.py` hit known flake `#238` at `Saved\Playtests\20261210-115432-us079`), single retry (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261210-120401-us079`, `logs/full_sweep_run2_retry_us079.log`) PASSED (`56/56`, exit `0`) -> `7/7` Tier 3 PASS, `29/29` Tier 4 PASS, `pass_to_fail: []` vs baseline `Saved\Playtests\20261208-111008-sweep` (`751330ad6a`).
  - Disclosure of earlier Sweep Run 1 (`Saved\Playtests\20261210-113300-sweep`, `logs/full_sweep.log` + `logs/full_sweep_retry_us079.log`): `7/7` Tier 3 PASS, `28/29` Tier 4 PASS; `us079_inventory.py` hit known flake `#238` on both initial run (`20261210-113802-us079`) and retry (`20261210-114714-us079`).
- **Marketing Stills-Only Capture (`Scripts/capture_us109_marketing.py --stills-only`, `@ 063f439e`):** PASS — reused Round 2 `us109_death_screen_arena.mp4` (`sha256=9887cf4a6d7103cc2cba7f5bb6d395873ee8b58dd0b00c9b1bbb918b81739f8a`, `1920x1080`, `30/1` fps, `11.73s`, `mpdecimate 352/352 = 100.0%`, `0` black segments) and `still_01_death_screen.png` unchanged; freshly recaptured `still_02_item_card_unidentified.png` and `still_03_quit_dialog.png` at `1920x1080` on `063f439e`; documented 4.5 s capture countdown vs 3 s shipping default in `manifest.md`; zero `_tmp_*` folders left.

### Round 2 Implementation Summary (Historical — `0d7f3914f0f3505b251556a1e1512233085e807a`)
- **AC-109.1 (DeathScreen — Item 7):** Replaced static countdown border and per-tick brush rebuilds in `UMordecaiDeathScreenWidget` (`Source/LyraGame/Mordecai/UI/MordecaiDeathScreenWidget.h/.cpp`) with custom Slate `SMordecaiCountdownRing` / `UMordecaiCountdownRingWidget` drawing the circular seal progress band (`remaining / RespawnDelay`, anticlockwise drain from 12 o'clock, zero per-tick brush allocations), synced `NativeTick` countdown delta to `UWorld::GetTimeSeconds()` so fixed-timestep/multi-Slate-tick frames never double-tick, set `DeathDivider` to `Colors.Rim` at 50% alpha, and set `KillCountText` to `Colors.Text`. Kept `UI.Layer.Game` via `UMordecaiDeathScreenComponent` and automatic arena respawn.
- **AC-109.2 (Dialogs & Controller Disconnected — Items 2, 3, 10):**
  - `UMordecaiControllerDisconnectSubsystem` (`Source/LyraGame/Mordecai/UI/MordecaiControllerDisconnectedScreen.h/.cpp`): added `Collection.InitializeDependency<UCommonInputSubsystem>()` in `Initialize`, separated `bDisconnectPending` from `bScreenRequested` (setting `bScreenRequested` only after `ResolveLayout()` and `PushWidgetToLayerStack` succeed, with next-tick `FTSTicker` + input-change retry), classified lost gamepad by scanning remaining connected gamepads mapped to `PlatformUserId` (Lyra pattern), and routed production delegates and `...ForTest` hooks through shared internal handlers (`ProcessInputMethodChanged` / `ProcessGamepadPresenceChanged`).
  - `UMordecaiConfirmationDialog` (`Source/LyraGame/Mordecai/UI/MordecaiConfirmationDialog.h/.cpp`): non-error confirmations with empty body collapse `RichText_Description` (fallback `"Something went wrong."` kept for errors only); moved `Border_TapToCloseZone` to a full-screen background sibling behind `DialogColumn` with `PlateHitShield` absorbing plate clicks so only clicks on the veil outside the plate cancel; updated hint bar copy per `Dialog/README.md` (`Move` / `Select`); `CancelAction` is null on the registered native class (Back works through `bIsBackHandler` / `NativeOnHandleBackAction` / `NativeOnKeyDown`, and when a subclass configures `CancelAction` it is bound on `Cancelled` actions and cleared in the `EntryBox_Buttons` Reset lambda).
  - Agent bridge (`Source/LyraGame/Mordecai/Playtest/MordecaiAgentBridgeState.cpp`) & `Specs/agent_bridge_v1.md` §10: added `dialog.layer` resolution from `UPrimaryGameLayout` and synced §10 spec text to match emitted fields (no `id`/`enabled`, `focused_index` `int | null`).
- **AC-109.3 (ItemCard & `#242` folds — Items 3, 4, 5, 8):**
  - `UMordecaiItemCardWidget` (`Source/LyraGame/Mordecai/UI/MordecaiItemCardWidget.h/.cpp`): switched rarity display words to `Common`/`Green`/`Blue`/`Purple`/`Red`/`Gold` with upper-cased band prefix (`"PURPLE · Amulet"`); removed stray mid-card left-edge grommet; laid out the Mage Tower note in a bordered `UnidentifiedNoteRow` with 20x20 `T_UI_Glyph_mage_tower` left icon and wrapping text, hidden in compact mode per `ItemCard/README.md`; rendered filled delta pills (`Colors.DeltaUp` / `Colors.DeltaDown` with `Ink` border and `Ink` text).
  - **Item 4 (Live Weapon Comparison Finding):** Inspected `UMordecaiItemDefinition`, `UMordecaiInventoryComponent`, `UMordecaiEquipmentComponent`, and `UMordecaiWeaponDataAsset`; no mapping exists between `UMordecaiItemDefinition` and `UMordecaiWeaponDataAsset` without adding new asset fields. Per instructions, stat rows and comparison deltas remain hidden for live inventory items (synthetic/gallery comparison continues to be verified in the gallery and Tier 1 tests) and this limitation is stated plainly here rather than claimed live.
  - Emitted additive `pause_menu.inventory_tab` geometry (`list_area_rect`, `list_empty_tag_rect`, `filter_rects`) so `us109_inventory_cards.py` verifies empty-tag centering and 8/8 filter padding numerically from live bridge rects.
- **AC-109.4 (SpellCard — Item 9):** Removed stray left-edge grommet from `UMordecaiSpellCardWidget` (`Source/LyraGame/Mordecai/UI/MordecaiSpellCardWidget.cpp`), split label (0.42 fill, left) and value (0.58 fill, right-aligned, wrapping, 12px gap) into separate columns with concise targeting copy (`"Projectile, 18 m"`). Confirmed `UMordecaiSpellDataAsset` has no icon/glyph field, so the title-row spell glyph remains omitted.
- **AC-109.5 (StatusTooltip):** `UMordecaiStatusTooltipWidget` shares display-name/icon lookup with `UMordecaiStatusEffectIndicatorWidget` (read-only) and exposes tagline/counterplay only when approved data exists.
- **AC-109.6 (Both-Theme Captures — Item 1):** Kept **UNTICKED** (`pending coordinator visual review`). All 10 gallery PNGs and 8 live PNGs verified numerically at 1920x1080; Diorama-vs-HighContrast pixel diffs are a **theme-distinct check only** and NOT a design-preview comparison.
- **Parallel-Work Fence:** 100% clean (zero edits to `us079*`, `MordecaiItemPickup*`, `MordecaiPickupInteractionComponent*`, `MordecaiPickupPromptWidget*`, `MordecaiCombatHUDWidget*`, `MordecaiDamagePopComponent*`, `MordecaiEnemyIndicator*`, `actors[]`/`text_labels`/`MakeActorEntry`, `State_Dead`, status display-name API, `MordecaiPauseMenuWidget*`, `fake_bridge.py` pre-US-109 inventory lines, or `agent_bridge_v1.md` outside §10).

### Round 2 Verification Evidence (Final Code & Package Commit `0d7f3914f0f3505b251556a1e1512233085e807a`)
- **Round 2 RED Proofs (before Round 2 implementation):**
  - Python RED (`@ 16d588c1`): `py Scripts/run_python_tests.py -k us109 -v` exited `1` (`7 run, 4 failed` on Round-1 `fake_bridge.py` / rarity words / dialog assertions).
  - C++ RED (`@ 60c4b3c2`): `py Scripts/run_tests.py Mordecai.UI.DeathScreen.CopyAndTheme+Mordecai.UI.Dialog.SafeDefaultFocus+Mordecai.UI.ItemCard.RarityAndUnavailableActions+Mordecai.UI.SpellCard.AvailableDataOnly+Mordecai.UI.StatusTooltip.SharesDisplayData` exited `1` (`5 matched == 5 performed`: 4 FAIL on Round-1 DeathScreen/Dialog/ItemCard/SpellCard; 1 PASS on unmodified `StatusTooltip.SharesDisplayData`).
- **Dev Editor Build (`LyraEditor Win64 Development`):** Exit `0` (`@ 0d7f3914`).
- **Shipping Build (`LyraGame Win64 Shipping`):** Exit `0` (`@ 0d7f3914`).
- **Tier 1 Automation (`py Scripts/run_tests.py`):** Exit `0` — `Matched: 1062, Performed: 1062, Passed: 1062, Failed: 0` (`@ 0d7f3914`).
- **Tier 2 PIE Smoke (`py Scripts/run_pie_verify.py`):** Back-to-back Run 1 `25/25 PASS` (exit `0`) and Run 2 `25/25 PASS` (exit `0`) (`@ 0d7f3914`; one earlier attempt hit a 30s UDP remote-exec timeout on `verify_pie_loading_screen.py`, logged separately for full transparency).
- **Python Test Gate (`py Scripts/run_python_tests.py -v`):** Exit `0` — `908 run, 0 failed, 0 errors, 0 skipped` (`@ 0d7f3914`).
- **Playtest Lint (`py Scripts/playtest_story.py US-109 --lint`):** Exit `0`, 0 problems (`@ 0d7f3914`).
- **Content Guard (`py Scripts/check_content_committed.py`):** Exit `0`, PASS (`@ 0d7f3914`).
- **Clean Development Package (`py Scripts/package_playtest.py`):** Exit `0`, `commit=0d7f3914f0f3505b251556a1e1512233085e807a`, `dirty=false`, `source_changed_during_build=false`, `uat_log=Saved\Playtests\package-20261208-231948.log`.
- **Tier 3 Packaged Boots (never `--allow-stale`, `@ 0d7f3914`):**
  - `MovementTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232313-boot`)
  - `DevTestMap`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232335-boot`)
  - `L_LyraFrontEnd` (`--frontend`): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232353-boot`)
- **Both-Theme Captures (`Scripts/capture_us109_menu_auxiliaries.py`, `@ 0d7f3914`, 29/29 numeric assertions PASS — theme-distinct check only, NOT a preview comparison):**
  - Gallery Diorama vs HighContrast theme-distinct diffs: `DeathScreen` (`99.916%`, PSNR `14.877 dB`), `Dialog` (`33.17%`, `18.376 dB`), `ItemCard` (`27.813%`, `22.512 dB`), `SpellCard` (`33.266%`, `20.346 dB`), `StatusTooltip` (`33.26%`, `20.319 dB`).
  - Live gameplay Diorama vs HighContrast theme-distinct diffs: `live_dialog` (`8.847%`, `23.607 dB`), `live_itemcard_unid` (`99.768%`, `16.26 dB`), `live_itemcard_id` (`99.787%`, `16.288 dB`), `live_death` (`99.915%`, `16.4 dB`).
- **Tier 4 Real-Input Playtests (`@ 0d7f3914`):**
  - `us001_movement.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232701-us001`)
  - `us069_pause_menu.py` (covers US-095): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232728-us069`)
  - `us079_inventory.py` (unmodified): PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232821-us079`)
  - `us091_death_layering.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232839-us091death`)
  - `us091_weapon_hud.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232931-us091weapons`)
  - `us104_device_keycaps.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232939-us104`)
  - `us104_frontend_keycaps.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-232952-us104_frontend`)
  - `us109_dialogs.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-233001-us109_dialogs` — exact title `'Exit Game'`, layer `'UI.Layer.Modal'`, buttons `['Yes' (x=659) | 'No' (x=775, primary)]`, `focused_index=1`, KBM Left/Right + Escape, Gamepad `input_type=Gamepad`, D-pad Left/Right + B, Gamepad A on `'No'` closes safely; 6 non-blank `bridge_01..06.png`)
  - `us109_inventory_cards.py`: PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-233014-us109_inventory` — `empty_tag_center_err=(0.1,0.1)dp`, `filter_padding=(7.9,8.0)dp`, compact ItemCard `'PURPLE · Amulet | ? | Unidentified Purple Amulet | Magical Item | Properties ??? | An amulet of unknown power.'` with Mage Tower note hidden in compact mode and no Equip/Use, Identify clears `'Properties ???'`; 4 non-blank `bridge_01..04.png`)
- **Full Sweep (`py Scripts/playtest_story.py --all`, `@ 0d7f3914`):** PASS (`C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Saved\Playtests\20261208-233347-sweep`) — `7/7` Tier 3 PASS, `29/29` Tier 4 PASS, `0` retries, `pass_to_fail: []` vs baseline `Saved\Playtests\20261208-111008-sweep` (`751330ad6a`, `7/7` Tier 3, `27/27` Tier 4).
- **Marketing Capture (`Scripts/capture_us109_marketing.py`, `@ 0d7f3914`, `DevTestMap`):** PASS — `us109_death_screen_arena.mp4` (`1920x1080`, `30/1` fps, `11.73s`, `death_at_s=5.60s`, `respawn_at_s=10.10s`, `death_hold_s=4.50s`, `mpdecimate 352/352 = 100.0%`, `0` black segments, `sha256=9887cf4a6d7103cc2cba7f5bb6d395873ee8b58dd0b00c9b1bbb918b81739f8a`) + 3 non-blank 1080p stills (`still_01_death_screen.png`, `still_02_item_card_unidentified.png`, `still_03_quit_dialog.png`); `marketing/us109/` kept in agent store bundle only (clean checkout).

### Still-Blocked / Explicitly Unclaimed Portions
- **AC-109.6:** Kept unchecked (`pending coordinator visual review`); theme-vs-theme diff is a theme-distinct check only, not a preview comparison.
- `#27` (N22): `ItemCard` Equip / Use actions remain hidden per D24 until equip/use gameplay actions exist.
- **Live ItemCard weapon comparison (Item 4):** `UMordecaiItemDefinition` has no mapping to `UMordecaiWeaponDataAsset` without adding new asset fields; stat rows and comparison deltas remain hidden for live inventory items (gallery/synthetic comparison still exercised in gallery and Tier 1 tests).
- Field-vs-Mage-Tower Identify gating unchanged (Identify remains accessible per current US-079 behavior).
- Campaign death / respawn button omitted (arena death only; `#222` remote-client death screen remains deferred).
- `SpellCard` live cooldown state and undecided `Description`/`Icon`/`AbilityType` fields omitted (no icon/glyph field exists on `UMordecaiSpellDataAsset`); `SpellCard` hosted in Tin Tally design gallery and Tier 1 automation only.
- `StatusTooltip` codex placement, static `UMordecaiStatusDisplayDataAsset`, and counterplay copy (including Bleeding `"X sec"`) omitted.
- Controller disconnect Tier 4 coverage: `PENDING TIER 4 (bridge cannot drive: device connect/disconnect)` (bridge gap `B6` appended to `Specs/agent_playtest_plan_v1.md`).
- Media viewing: per the 2026-11-26 media-viewing decision, all screenshots and marketing captures were verified numerically only; visual sign-off rests with the coordinator.
