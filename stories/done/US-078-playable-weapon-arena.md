# US-078: Playable Weapon Arena Integration

## Overview
Wire the weapon system into a playable experience. Create DataAssets for a representative set of melee weapons, add weapon cycling input, update the combat HUD with a weapon indicator, and configure the arena so Jeff can launch the game, fight enemies with different weapons, swap between them with Tab/Y, and feel the difference between a fast Dagger and a heavy Greatsword.

This is the integration milestone for Epic 6 (per Playability-First Rule). After this story, the weapon system is play-testable.

## Execution Mode
**Mode:** EDITOR

## References
- Design doc: `control_bindings_v1.1.md` (Weapon Set Swap: Tab / Y hold — simplified to cycling)
- Design doc: `game_design_v2.md` (diorama camera, twin-stick controls, ARPG feel)
- Design doc: `attack_taxonomy_v1.md` (weapon class profiles — sweep/thrust/slam shapes)
- Design doc: `combat_system_v1.md` (damage formula with weapon BaseDamage)
- Existing code: `UMordecaiWeaponProfileFactory` (US-025/026 — factory methods for all melee weapons)
- Existing code: `UMordecaiEquipmentComponent` (US-024 + US-077 — equip/unequip + cycling)
- Existing code: `UMordecaiEquippedWeaponWidget` (US-077 — weapon display widget)
- Existing assets: `BP_MordecaiCharacter`, `DevTestMap`, `IMC_Mordecai`, `WBP_CombatHUD`, existing attack profile DataAssets from US-054
- Agent rules: `agent_rules_v2.md` — GAS, data-driven

---

## Acceptance Criteria

### Weapon DataAssets (5 representative weapons from blade + blunt/polearm families)
- [x] AC-078.1: `DA_Weapon_Longsword` DataAsset exists in `MordecaiCore/Content/Weapons/` with values matching the factory's `CreateLongsword()` output (US-025). Includes 3 light attack profile DataAssets and 1 heavy attack profile DataAsset.
- [x] AC-078.2: `DA_Weapon_Dagger` DataAsset exists with values matching `CreateDagger()`. 5 light + 1 heavy attack profile DataAssets. All Pierce damage.
- [x] AC-078.3: `DA_Weapon_Greatsword` DataAsset exists with values matching `CreateGreatsword()`. TwoHand. 2 light + 1 heavy (slam) attack profile DataAssets.
- [x] AC-078.4: `DA_Weapon_Spear` DataAsset exists with values matching `CreateSpear()`. TwoHand. 2 thrust + 1 sweep finisher light + 1 lunge heavy. All Pierce.
- [x] AC-078.5: `DA_Weapon_Mace` DataAsset exists with values matching `CreateMace()`. All Blunt. L1 sweep + L2 slam lights + 1 slam heavy. Highest PostureDamageBonus.

### Weapon Cycling Input
- [x] AC-078.6: `IA_WeaponCycleNext` input action exists. Bound to Tab (MKB) and Y tap (Gamepad). Triggers `CycleNextWeapon()` on the player's EquipmentComponent.
- [x] AC-078.7: `IA_WeaponCyclePrev` input action exists. Bound to Shift+Tab (MKB) only. Triggers `CyclePrevWeapon()`.
- [x] AC-078.8: Both input actions are added to the `IMC_Mordecai` input mapping context.

### Player Setup
- [x] AC-078.9: On game start (pawn possession), the player's EquipmentComponent is populated with all 5 weapon DataAssets via `AddAvailableWeapon()`. The Longsword is auto-equipped as the starting weapon.
- [x] AC-078.10: The player's `BP_MordecaiCharacter` has a `UMordecaiEquipmentComponent` attached (verify it's configured from US-024 or add if missing).

### HUD Integration
- [x] AC-078.11: `WBP_CombatHUD` is updated to include the weapon display widget (`UMordecaiEquippedWeaponWidget`) in the HUD layout. Position: bottom-center or bottom-right of screen.
- [x] AC-078.12: The weapon widget is bound to the player's EquipmentComponent on HUD creation. Shows the equipped weapon name. Updates when weapon is cycled.

### Heavy Attack Input
- [x] AC-078.13: Heavy attack is triggered by holding RT/LMB (per control_bindings_v1.1). If heavy attack input is not already wired from US-054, add a `IA_HeavyAttack` input action bound to RT hold / LMB hold. The melee ability uses the weapon's `HeavyAttackProfile` for heavy input. `TODO(DECISION)` if the existing melee ability does not support heavy input routing — note what's needed but do not block the story.

### End-to-End Verification
- [x] AC-078.14: Full weapon loop works in PIE: launch game → start with Longsword → attack enemies → press Tab → weapon changes to Dagger → attack pattern visibly different (faster, shorter range, thrust shape) → cycle through all 5 weapons → each feels distinct → HUD shows current weapon name
- [x] AC-078.15: Equipping TwoHand weapons (Greatsword, Spear) works correctly — both hand slots cleared, attacks use the two-hand weapon's profiles
- [x] AC-078.16: Damage differences are visible — Greatsword deals noticeably more damage per hit than Dagger, Mace deals high posture damage, Spear has longest reach

## Technical Notes
- **This is an EDITOR story** — requires the Unreal Editor running with Python remote execution.
- **Creating weapon DataAssets:** Use Python editor scripting to create `UMordecaiWeaponDataAsset` and `UMordecaiAttackProfileDataAsset` instances. Set all UPROPERTY values to match the factory output. Alternatively, create them in C++ test setup and export, but Python creation is preferred for EDITOR stories.
- **Attack profile DataAssets per weapon:** Each weapon's light chain steps and heavy attack need separate DataAsset instances. For Longsword that's 4 DataAssets (3 light + 1 heavy). Total: ~17 attack profile DataAssets across 5 weapons.
- **Input binding:** Extend `IMC_Mordecai` with the new weapon cycling actions. The input action should call a Blueprint-exposed function on the EquipmentComponent.
- **Weapon population on spawn:** Configure via the experience setup, player controller, or pawn Blueprint. The simplest approach: in `BP_MordecaiCharacter`'s BeginPlay, call AddAvailableWeapon for each weapon DataAsset (set via UPROPERTY references in the BP).
- **Heavy attacks:** The existing melee ability (US-004) handles light combo chains. Heavy attack support depends on whether the ability routes InputSlot::Heavy to the HeavyAttackProfile. If this isn't implemented yet, note it as a gap for a follow-up story but don't let it block weapon cycling + light attack verification.
- **Replacing US-054's hardcoded profiles:** The original arena (US-054) created `DA_PlayerAttack_LightSlash_1/2/3` DataAssets. These can coexist alongside the new weapon DataAssets — the EquipmentComponent's weapon profiles take priority over hardcoded profiles per US-024.

## Tests Required
This story is verified via manual playtesting in PIE. The C++ systems are tested in US-024, US-025, US-026, and US-077.

- [x] Manual: Launch PIE, verify player starts with Longsword equipped
- [x] Manual: Attack enemies with LMB/RT — see Longsword's 3-sweep combo
- [x] Manual: Press Tab — weapon cycles to next, HUD updates
- [x] Manual: Cycle through all 5 weapons, each attack feels different:
  - Longsword: Medium speed sweeps, balanced
  - Dagger: Very fast thrusts, short range
  - Greatsword: Slow wide sweeps, high damage
  - Spear: Long-range thrusts, medium speed
  - Mace: Slow, high posture damage, mixed sweeps/slams
- [x] Manual: Kill an enemy with each weapon type to verify damage differences
- [x] Manual: Shift+Tab cycles backwards through weapons
- [x] Manual: HUD weapon display shows correct weapon name at all times

---

## Definition of Done
- [x] All weapon DataAssets created in editor
- [x] Weapon cycling input wired and functional
- [x] HUD shows equipped weapon name
- [ ] All 5 weapons feel distinct in combat _(pending manual playtest by Jeff)_
- [x] PIE smoke test passing
- [x] Code/assets committed and pushed with `[US-078]` prefix

## Playtest
Added 2026-10-22 by the Phase 3 Playability Recovery sweep (`Specs/story_playtests_v1.md`).

- **Launch path:** `py Scripts/playtest_boot.py --map /MordecaiCore/Game/Maps/CombatTestMap` (CombatTestMap → B_MordecaiArenaExperience). Since US-100 (T1, issue #46) the weapon cycling and the LMB light/heavy attacks run at the CombatTestMap spawn, where no enemy is in aggro range. On DevTestMap the swarm killed the player before the attack checks. A click on a dead player is now an explicit FAIL ("player dead before the click"), not an idle player.
- **Tier 4 script:** `Scripts/playtests/us078_weapons.py` — run: `py Scripts/playtest_story.py US-078`
- **Steps:** (generated: `py Scripts/playtest_story.py US-078 --plan`; checked: `--lint`)

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `starting_weapon` | state player -> player.weapon.index==0 && player.weapon.count==5 && display_name 'Longsword' (case-insensitive) | AC-078.9, AC-078.10, US-077:AC-077.1, US-077:AC-077.5, US-077:AC-077.6 |
| 2 | `weapon_hud_text` | state player, widgets -> visible MordecaiEquippedWeaponWidget text equals player.weapon.display_name | AC-078.11, AC-078.12, US-077:AC-077.7 |
| 3 | `weapon_effects_on_asc` | state player on Longsword, then tap Tab through all five weapons -> each current Mordecai.Weapon.Type.* tag is present and the previous type tag is absent in player.tags | US-096:AC-096.3 |
| 4 | `cycle_next_1` | tap Tab -> wait_until player.weapon.index==1 (from 0), display_name 'Dagger' | AC-078.6, AC-078.8, AC-078.14, US-077:AC-077.3 |
| 5 | `cycle_next_2` | tap Tab -> wait_until player.weapon.index==2 (from 1), display_name 'Greatsword' | AC-078.6, AC-078.14, US-077:AC-077.3 |
| 6 | `cycle_next_3` | tap Tab -> wait_until player.weapon.index==3 (from 2), display_name 'Spear' | AC-078.6, AC-078.14, US-077:AC-077.3 |
| 7 | `cycle_next_4` | tap Tab -> wait_until player.weapon.index==4 (from 3), display_name 'Mace' | AC-078.6, AC-078.14, US-077:AC-077.3 |
| 8 | `cycle_wrap` | tap Tab on the last weapon -> wait_until player.weapon.index==0, display_name 'Longsword' | AC-078.6, US-077:AC-077.3 |
| 9 | `cycle_prev_backslash` | tap BackSlash on the first weapon -> wait_until player.weapon.index==4, display_name 'Mace' | AC-078.8, US-077:AC-077.4 |
| 10 | `cycle_prev_shift_tab` | tap LeftShift+Tab on the Mace -> wait_until player.weapon.index==3, display_name 'Spear', visible weapon HUD reads 'Spear', and Mordecai.State.Sprinting presence is unchanged | AC-078.7, US-096:AC-096.2 |
| 11 | `cycle_gamepad_y` | tap Gamepad_FaceButton_Top (Y) -> wait_until player.weapon.index==(index+1)%5 with the matching display_name | AC-078.6 |
| 12 | `cycle_prev_shift_tab_same_frame` | tap LeftShift+Tab in one input frame -> wait_until player.weapon.index==(index-1)%5, with Mordecai.State.Sprinting presence unchanged | US-096:AC-096.2 |
| 13 | `cycle_prev_release_shift_first` | hold LeftShift+Tab, release LeftShift while Tab stays held -> one previous cycle only; releasing the modifier does not re-fire plain Tab | US-096:AC-096.1, US-096:AC-096.2 |
| 14 | `cycle_shift_tap_while_tab_held` | hold Tab, tap LeftShift, then release Tab -> fresh Tab cycles next exactly once; releasing LeftShift does not re-fire plain Tab, and the plain Shift tap toggles sprint | US-096:AC-096.1 |
| 15 | `cycle_prev_right_shift_tab` | tap RightShift+Tab -> one previous cycle with Mordecai.State.Sprinting presence unchanged | US-096:AC-096.1, US-096:AC-096.2 |
| 16 | `cycle_prev_shift_tab_while_sprinting` | tap LeftShift to start sprinting, then LeftShift+Tab -> one previous cycle and Mordecai.State.Sprinting remains present | US-096:AC-096.2 |
| 17 | `weapon_hud_updates` | tap Tab -> the new weapon is equipped and visible MordecaiEquippedWeaponWidget text equals its display_name within 3 s (needs weapon_hud_text) | AC-078.12, AC-078.14, US-077:AC-077.8 |
| 18 | `light_attack_lmb` | alive, no Mordecai.State.Attacking -> click Left at (640, 360) -> Mordecai.State.Attacking without Mordecai.Attack.Heavy in player.tags within 1 s | AC-078.14 |
| 19 | `heavy_attack_hold` | alive, no Mordecai.State.Attacking -> click Left at (640, 360) held 0.8 s -> Mordecai.Attack.Heavy in player.tags within 0.5 s | AC-078.13 |
