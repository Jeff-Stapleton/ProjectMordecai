# US-005: Dodge System

## Execution Mode
**Mode:** HEADLESS

## Overview
Implement the dodge mechanic as a GAS Gameplay Ability. Dodge grants invincibility frames (i-frames) during a configurable window, consumes stamina, moves the character in the input direction, and has a "perfect dodge" timing window that rewards skilled play. Dodge is on a dedicated button (B / Left Alt) and is always available regardless of stamina (per stamina tier rules — effectiveness may be reduced at low stamina, but never blocked).

## References
- Design doc: `combat_system_v1.md` — Defense section (dodge i-frames, perfect dodge)
- Design doc: `control_bindings_v1.1.md` — Dodge: B / Left Alt, always possible
- Design doc: `character_attributes_v1.md` — END affects stamina regen; DEX affects attack speed (dodge speed TODO)
- Design doc: `game_design_v2.md` — "Skill-first" pillar; dodge is primary defensive tool
- Agent rules: `agent_rules_v2.md` — GAS for all abilities; server-authoritative; UE 5.7

---

## Acceptance Criteria
- [x] AC-005.1: `UMordecaiGA_Dodge` (UGameplayAbility subclass) exists and can be granted to an ASC
- [x] AC-005.2: Activating dodge applies `Mordecai.State.Dodging` gameplay tag for the full dodge duration
- [x] AC-005.3: During dodge, incoming damage is negated — implemented by checking `Mordecai.State.Dodging` tag in the damage pipeline (gameplay tag requirement on damage GE, NOT collision disable)
- [x] AC-005.4: Dodge direction is determined by movement input at activation time; if no input, dodge direction defaults to backward (opposite of character facing)
- [x] AC-005.5: Dodge applies a movement impulse in the dodge direction (configurable `DodgeDistance` and `DodgeDuration`)
- [x] AC-005.6: Dodge consumes stamina on activation — configurable `StaminaCost` (default placeholder: 15.0)
- [x] AC-005.7: Dodge can be activated during an attack's Recovery phase if the active attack profile has `CancelableIntoDodge=true` (cancel the attack ability, then activate dodge)
- [x] AC-005.8: Perfect Dodge window: the first 150 ms of dodge is the tunable perfect window (approved by D125-2)
- [x] AC-005.9: Perfect Dodge reward: an enemy hit actually evaded inside the perfect window refunds 10 stamina once per dodge and sends `Mordecai.Event.PerfectAction`, with no slow motion (approved by D125-3)
- [x] AC-005.10: Dodge has a recovery period after completion — cannot dodge again until recovery expires (configurable `DodgeCooldownMs`, default placeholder: 300ms)
- [x] AC-005.11: Dodge is blocked while `Mordecai.State.PostureBroken` is active (staggered characters cannot dodge)
- [x] AC-005.12: Dodge is NOT blocked by `Mordecai.State.Rooted` — per status_effects doc, Rooted prevents movement but dodge is a stamina-break action that can break root (interface only for now; root-break logic in Epic 4)
- [x] AC-005.13: Character movement is locked to the dodge impulse direction during dodge (no steering mid-dodge)

## Technical Notes
- Implemented in `Source/LyraGame/Mordecai/Combat/`.
- Use `UGameplayAbility` subclass with instancing policy `InstancedPerActor`
- I-frames: do NOT disable collision. Instead, add `Mordecai.State.Dodging` as a tag requirement on the damage-receiving GE (or check in the damage execution calculation). This keeps physics/overlap intact.
- Movement uses a collision-aware root-motion constant-force task and finishes at zero velocity.
- Perfect Dodge detection is success-based: `NotifySuccessfulEvade` rewards one real hit evaded inside D125-2's 150 ms window, refunds D125-3's 10 stamina once, and sends `Mordecai.Event.PerfectAction`; opening the window alone grants no success tag or HUD feedback.
- Dodge cancel asks the active melee ability to cancel only from profile-enabled light-attack Recovery.
- Cooldown uses the `Mordecai.State.DodgeCooldown` timer tag. The unchanged 300 ms base is multiplied by the owning ASC's `DodgeRecoveryMultiplier` when cooldown starts and clamped to at least 1 ms.
- Do NOT implement animation integration — use timer-based phases. Animation hookup is a separate story.
- Stamina cost is consumed even if stamina is at 0 (stamina can go negative per tier system design). The dodge still fires.

## Tests Required
- [x] `Mordecai.Dodge.AbilityActivatesSuccessfully` — grant ability, activate, verify Dodging tag applied (AC-005.1, AC-005.2)
- [x] `Mordecai.Dodge.GrantsIFramesDuringDodge` — activate dodge, apply damage during dodge, verify no health loss (AC-005.3)
- [x] `Mordecai.Dodge.DamageAppliesAfterDodgeEnds` — apply damage after dodge expires, verify health reduced (AC-005.3)
- [x] `Mordecai.Dodge.DirectionMatchesMovementInput` — set movement input to right, dodge, verify impulse direction is right (AC-005.4)
- [x] `Mordecai.Dodge.DefaultsToBackwardWithNoInput` — no movement input, dodge, verify impulse is backward relative to facing (AC-005.4)
- [x] `Mordecai.Dodge.AppliesMovementImpulse` — dodge, verify character position changes in dodge direction (AC-005.5)
- [x] `Mordecai.Dodge.ConsumesStaminaOnActivation` — activate dodge, verify Stamina reduced by StaminaCost (AC-005.6)
- [x] `Mordecai.Dodge.CancelsAttackRecoveryPhase` — activate melee attack with CancelableIntoDodge=true, trigger dodge during Recovery, verify attack ends and dodge activates (AC-005.7)
- [x] `Mordecai.Dodge.PerfectDodgeWindowDefaults` — verify the perfect-dodge tag/configuration and inactive defaults (AC-005.8)
- [x] `Mordecai.Dodge.CooldownPreventsImmediateRedodge` — dodge, immediately try to dodge again, verify second dodge blocked until cooldown expires (AC-005.10)
- [x] `Mordecai.Dodge.BlockedDuringPostureBroken` — apply PostureBroken tag, attempt dodge, verify blocked (AC-005.11)
- [x] `Mordecai.Dodge.MovementLockedDuringDodge` — during dodge, attempt to change movement direction, verify character continues on original dodge vector (AC-005.13)

---

## Playtest
- **Launch path:** CombatTestMap with `B_MordecaiArenaExperience`.
- **Player steps:** Walk into the fixed-cadence TestAttacker's reach, establish an undefended-hit control, then dodge a timed swing with real Left Alt input.
- **Visible on screen:** The player moves through the dodge while the TestAttacker swings and takes no health damage.
- **Proof:** `Scripts/playtests/us101_defenses.py` covers AC-005.3 through the real input path. The remaining US-005 ACs are logic/configuration checks.

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `walk_to_fight_spot` | walk_to(2000, 0) -> within 25 cm (100 cm -X of the TestAttacker at (2100, 0)); state actors (radius 3000) -> the TestAttacker (by label, else class) alive, within its 150 cm reach | - |
| 2 | `undefended_hit` | no input: wait_until the TestAttacker's actors[] ai_state leaves 'Attack', read player, wait_until it is 'Attack' (the edge, poll_s 0), wait_until player.attributes.health drops; after the swing -> health -15 and posture -4.5 (+-0.5): the control, the swing lands at this spot | AC-101.10 |
| 3 | `block_mitigates` | axis Gamepad_LeftTriggerAxis=1 held from the attacker's Recover ('Mordecai.State.Blocking' seen before the edge), after axis Gamepad_RightY=-1 faces the attacker, through its swing -> health -7.5, not -15, and stamina -9.375 (+-0.5); then Gamepad_LeftTriggerAxis=0 | AC-101.11, US-006:AC-006.3, US-006:AC-006.4, US-121:AC-121.5 |
| 4 | `rear_unblocked` | axis Gamepad_RightY=1 faces away from the attacker, then Gamepad_LeftTriggerAxis=1 held from Recover ('Mordecai.State.Blocking' seen) through its swing -> health -15, posture -4.5, stamina unchanged (+-0.5); then Gamepad_LeftTriggerAxis=0 | US-121:AC-121.5 |
| 5 | `perfect_block` | axis Gamepad_RightY=-1 faces the attacker again; Gamepad_LeftTriggerAxis up at the edge; ~0.3s after it (shifted by the measured hit time) axis Gamepad_LeftTriggerAxis=1, wait_until health drops -> health -7.5 and stamina unchanged (+-0.5); the edge, LT and hit times are in the detail | AC-101.12 |
| 6 | `dodge_evades` | press W ~0.15s and tap LeftAlt ~0.25s after the edge (a dodge +X, into the attacker), release W; poll state -> 'Mordecai.State.Dodging' seen, health unchanged (+-0.5), and the player within 150 cm of the attacker at the reads around the expected hit (needs the control) | AC-101.13, US-005:AC-005.3 |
| 7 | `jump_evades` | tap SpaceBar ~0.15s after the edge; poll state -> 'Mordecai.State.Airborne' in player.tags at a read with player.movement_mode=="Falling", health unchanged (+-0.5), within reach around the expected hit, and no 'Mordecai.State.Airborne' once Walking again (needs the control) | AC-101.14, US-003:AC-003.7 |
| 8 | `parry_negates` | axis Gamepad_RightY=-1 faces the attacker; axis Gamepad_LeftTriggerAxis=1 held from Recover ('Mordecai.State.Blocking' seen), axis Gamepad_RightTriggerAxis=1 for 0.1s ~0.25s after the edge (the parry chord) -> health unchanged (+-0.5), 'Mordecai.State.Riposte' in player.tags and 'Mordecai.State.Parried' in the attacker's actors[] tags inside their 1-second windows; then Gamepad_LeftTriggerAxis=0 (needs the control) | AC-101.15 |

## Definition of Done
- [x] All tests written and failing (red phase confirmed)
- [x] All implementation complete
- [x] All tests passing (green)
- [x] Project compiles with zero errors
- [x] Code committed and pushed with `[US-005]` prefix
