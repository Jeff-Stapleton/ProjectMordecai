# US-250: Pause Shell Veil Pickup Prompt Suppression & Zero-Lag Tab Focus Ring

**Epic:** Epic Tin Tally: In-engine UI
**Priority:** P1
**Depends on:** US-108, US-242, US-110
**Paired story:** none
**Issues:** #250, #251

## Overview
Follow-up fixes from #242 (PR #244):
1. **#250:** While the pause shell is open, hide the world pickup interaction prompt (`UMordecaiPickupPromptWidget` prompt tag/text/keycap) and screen-space pickup world label (`AMordecaiItemPickup::NameTag`) so they do not bleed through under the pause veil, while preserving the always-visible D20 `[I] Inventory` / `[Menu] Menu` HUD pill; restore both immediately on pause close if the player is still in range.
2. **#251:** Position the pause shell's `.tt-focus--own` focus ring (`TabFocusRing`) and active-tab join bridge (`SelectedTabJoinBridge`) in the **same Slate frame** as menu open, keyboard focus navigation, and gamepad RB/LB tab cycling — eliminating the one-frame layout lag without any `NativePaint` re-prepass hack.

## Execution Mode
**HEADLESS**
Native C++ UMG/Slate UI and pickup actor lifecycle changes; no new Blueprint/content assets required.

## References
- GitHub issues #250 and #251; PR #244
- `stories/done/US-108-tin-tally-pause-shell.md`
- `Design/TinTally/ds/project/components/PauseShell/README.md`
- `Design/TinTally/ds/project/components/PickupLabel/README.md`
- `Source/LyraGame/Mordecai/UI/MordecaiPauseMenuSubsystem.h/.cpp`
- `Source/LyraGame/Mordecai/UI/MordecaiPauseMenuWidget.h/.cpp`
- `Source/LyraGame/Mordecai/UI/MordecaiPickupPromptWidget.h/.cpp`
- `Source/LyraGame/Mordecai/Items/MordecaiItemPickup.h/.cpp`
- `Specs/design_decisions_log.md`

## Acceptance Criteria
- [ ] AC-250.1: While the pause shell is open (`UMordecaiPauseMenuSubsystem::IsMenuOpen()`), `UMordecaiPickupPromptWidget` hides its pickup interaction prompt (`PromptTag`, `PromptText`, `InteractKey`; `IsPromptVisible() == false`) and `AMordecaiItemPickup::NameTag` hides its screen-space world pickup label, while the always-visible D20 `[I] Inventory` / `[Menu] Menu` hint pill stays visible under the pause veil.
- [ ] AC-250.2: When the pause shell closes, `UMordecaiPickupPromptWidget` and `AMordecaiItemPickup::NameTag` immediately restore if the player is still in range of a pickup, and stay hidden if focus was cleared while paused (or when `-MordecaiMarketingCapture` is active).
- [ ] AC-250.3: In a packaged build on `DevTestMap` standing next to a pickup, opening the pause shell via real input hides the pickup prompt and world label under the veil (confirmed by both bridge state and pixel check over the prompt region) and closing the pause shell restores them.
- [ ] AC-250.4: `TabFocusRing` and `SelectedTabJoinBridge` position onto the focused/active tab's exact geometry in the **same single Slate frame** (zero one-frame lag, no extra tick or second paint pass) on menu open (`ActivateWidget()`), keyboard focus navigation (`EFocusCause::Navigation`), and gamepad RB/LB tab cycling (`SelectNextTab()` / `SelectPreviousTab()`).
- [ ] AC-250.5: Real-input Tier 4 playtest on `DevTestMap` exercises keyboard (`Escape`, `Right`/`Left` + `Enter`) and gamepad (`Gamepad_RightShoulder`, `Gamepad_LeftShoulder`, `Gamepad_FaceButton_Right`, `Gamepad_Special_Right`) tab focus transitions next to a pickup, verifying zero stray ring on previous tabs and clean pickup prompt suppression/restoration.

## Technical Notes
- `UMordecaiPauseMenuSubsystem` exposes a native multicast delegate `OnPauseMenuOpenChanged(bool bIsOpen)` broadcast on open/close transitions so `UMordecaiPickupPromptWidget` and `AMordecaiItemPickup` react with zero per-frame polling.
- `UMordecaiTabChromePanel` / `SMordecaiTabChromePanel` arranges `TabBar` first inside `OnArrangeChildren`, queries `TabBar`'s live same-frame arranged child geometries, and immediately arranges `SelectedTabJoinBridge` and `TabFocusRing` in that single pass.
- No PIE-only paths (`IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`).
- Parallel-work fence: do not touch front-end, loading screen, keycap, dialog, or `.ini` files owned by US-118.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.UI.PickupPrompt.HiddenWhilePauseMenuOpenAndRestoredOnClose` (`AC-250.1`, `AC-250.2`)
- `Mordecai.UI.PauseShell.FocusRingPositionsInSameFrame` (`AC-250.4`)
- All existing `Mordecai.*` tests remain green (matched == run)
### Tier 2 — PIE smoke (editor integration)
- `py Scripts/run_pie_verify.py` twice back to back
### Tier 3 — Packaged playtest
- `MovementTestMap`, `DevTestMap`, and `--frontend` boots on a clean Development package + both-theme captures (`capture_us108_pause_shell.py`)
### Tier 4 — Real-input playtest
- `Scripts/playtests/us250_pause_veil_ring.py` (plus `us108`, `us001`, `us079`, `us095`/`us069`, `us110`, and full `--all` sweep)

## Playtest
- **Launch path:** `DevTestMap` (`B_MordecaiArenaExperience`)
- **Player steps:** walk next to `TestPickup_HealthPotion` so the pickup prompt and focused `NameTag` appear; press `Escape` to pause and verify prompt + `NameTag` are hidden by bridge state and pixel check while D20 hint pill stays visible and focus ring wraps Character; step tabs via keyboard (`Right` + `Enter`) and gamepad (`RB` / `LB`) verifying the focus ring snaps onto each focused tab; close with gamepad `B` and verify prompt + `NameTag` restore; reopen with gamepad `Start` and close with `Escape` verifying prompt + `NameTag` hide and restore again.
- **Visible on screen:** pickup prompt `[F] Pick up Health Potion` and world `NameTag` visible before pause, absent under the translucent pause veil while open, restored immediately on close; `.tt-focus--own` focus ring snapped onto the active/focused tab across menu open, keyboard, and gamepad transitions.
- **Proof:** Tier 4 `Scripts/playtests/us250_pause_veil_ring.py` + `Scripts/playtests/us108_pause_shell.py` + `Scripts/capture_us108_pause_shell.py`
- **Tier 4 script:** `Scripts/playtests/us250_pause_veil_ring.py` (run with `py Scripts/playtest_story.py US-250`)
- **Steps:**

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `hud_ready` | boot DevTestMap; combat HUD and D20 Inventory hint pill are on screen | AC-250.1 |
| 2 | `walk_to_pickup` | walk (WASD) to TestPickup_HealthPotion -> pickup prompt and focused NameTag appear on screen | AC-250.1, AC-250.3 |
| 3 | `pre_pause_prompt_pixels` | bridge screenshot next to pickup shows bright enamel pickup prompt in PromptTag region | AC-250.3 |
| 4 | `pause_hides_prompt_state` | press Escape -> pause shell opens on Character, pickups.prompt.visible==false, NameTag visible==false, hint_visible==true | AC-250.1, AC-250.3 |
| 5 | `pause_hides_prompt_pixels` | paused bridge screenshot confirms PromptTag region no longer draws bright enamel under the veil | AC-250.3 |
| 6 | `ring_on_open` | paused bridge screenshot on Escape open shows focus ring on Character tab | AC-250.4, AC-250.5 |
| 7 | `kb_nav_skills_ring` | keyboard Right + Enter -> active_tab=='skills' and focus ring snaps onto Skills (not Character) | AC-250.4, AC-250.5 |
| 8 | `gp_rb_feats_ring` | gamepad RB -> active_tab=='feats' and focus ring snaps onto Feats (not Skills) | AC-250.4, AC-250.5 |
| 9 | `gp_lb_skills_ring` | gamepad LB -> active_tab=='skills' and focus ring snaps onto Skills (not Feats) | AC-250.4, AC-250.5 |
| 10 | `gp_b_close_restores_prompt` | gamepad B closes pause -> pickups.prompt.visible==true, NameTag visible==true, enamel prompt returns in pixels | AC-250.2, AC-250.3, AC-250.5 |
| 11 | `gp_start_reopen_hides_prompt` | gamepad Start reopens pause on Skills -> prompt and NameTag hidden again, focus ring on Skills | AC-250.1, AC-250.4, AC-250.5 |
| 12 | `escape_close_restores_prompt` | press Escape to close -> pickups.prompt.visible==true and NameTag visible==true | AC-250.2, AC-250.5 |

- **Playable alone:** YES

## Definition of Done
- [ ] All ACs (`AC-250.1..5`) checked; RED tests fail for intended reasons before implementation
- [ ] Tier 1: Development Editor + Shipping builds exit 0; ALL `Mordecai.*` automation tests pass (matched == run) and Python tests pass
- [ ] Tier 2: `py Scripts/run_pie_verify.py` passes twice back to back
- [ ] Tier 3: Clean Development package boots `MovementTestMap`, `DevTestMap`, and `--frontend` with exit 0 + both-theme pause captures pass
- [ ] Tier 4: `Scripts/playtests/us250_pause_veil_ring.py`, `us108`, `us001`, `us079`, `us069`, `us110`, and full `--all` sweep pass with empty `pass_to_fail` against baseline
- [ ] `py Scripts/playtest_story.py US-250 --lint` and `py Scripts/check_content_committed.py` exit 0
- [ ] Story moved to `stories/done/` in a doc-only closing commit carrying the evidence run dirs
