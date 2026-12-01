# US-123: Enemy Posture Runtime, Riposte, and Knockdown

**Epic:** Core Combat Runtime
**Priority:** P0
**Depends on:** US-101, US-121
**Paired story:** none

## Overview
Enemy posture is a server-authoritative runtime state that can stagger an enemy, open a
short parry/riposte punish window, escalate sustained damage to knockdown, and recover cleanly.
The existing CombatTestMap attacker provides a deterministic packaged real-input route.

## Execution Mode
**HEADLESS**
The delivered behavior is C++ runtime logic and automation coverage; the Tier 4 route reuses
committed CombatTestMap content.

## References
- [PR #154](https://github.com/Jeff-Stapleton/ProjectMordecai/pull/154) — merged implementation,
  acceptance evidence, and final tuning
- `Specs/combat_system_v1.md` — posture break and vulnerability rules
- `Specs/character_attributes_v1.md` — Posture and PostureRecoveryMultiplier
- `Specs/control_bindings_v1.1.md` — block, parry, attack, sprint, and dodge input
- Existing code/assets: `MordecaiPostureSystem`, `MordecaiPostureRuntimeComponent`,
  `CombatTestMap`, `BP_MordecaiEnemy_TestAttacker`

## Acceptance Criteria
- [x] AC-123.1: On authority, enemy Posture <= 0 applies replicated
  `Mordecai.State.PostureBroken` for 1500 ms, enters Staggered AI state, stops posture
  regeneration, and then restores max posture and Idle behavior.
- [x] AC-123.2: PostureBroken, Parried, and KnockedDown cancel an in-flight enemy attack
  windup and prevent its hit from resolving.
- [x] AC-123.3: Health damage is x1.5 while PostureBroken or in a valid riposte window and
  x2.0 while KnockedDown; multipliers do not stack and qualifying damage is critical.
- [x] AC-123.4: Reaching 40 actual health damage during one break replaces PostureBroken with
  `Mordecai.State.KnockedDown` for 2000 ms; 39 does not, while 40 and 41 do.
- [x] AC-123.5: Melee, projectile, parry, perfect block, enemy recovery, and player recovery
  apply the shared outgoing/incoming posture and PostureRecoveryMultiplier scaling.
- [x] AC-123.6: `Mordecai.State.Parried` and the player's `Mordecai.State.Riposte` last
  1000 ms, expire and clear on reset/death, and one landed player-melee swing consumes Riposte.
- [x] AC-123.7: Riposte availability is snapshotted once per multi-target swing, independent
  of target order, and only eligible Parried targets receive the non-stacking x1.5 critical.
- [x] AC-123.8: Player posture regenerates server-side with PostureRecoveryMultiplier;
  player posture break remains US-124 scope.
- [x] AC-123.9: Agent Bridge enemy actor state reports `posture` and `max_posture`.
- [x] AC-123.10: A fresh packaged real-input route parries twice to break the TestAttacker,
  proves a 16-to-24 critical punish, consumes Riposte, and observes recovery and resumed attacks.
- [x] AC-123.11: In the same route, Yellow-stamina Longsword L1+L2 reaches at least 40 actual
  health damage during the break and applies KnockedDown for about 2 seconds.
- [x] AC-123.12: US-101 and US-121 regressions and the content guard pass; no assets or capsule
  dimensions change.

## Technical Notes
- Shared posture mutation is authority-only and replicated through the existing tag/state path.
- Final merged tuning is: 1.5 s PostureBroken stagger, 1 s Parried and Riposte windows,
  knockdown at 40 actual health damage for 2 s, and a x2.0 knockdown multiplier.
- The larger vulnerability multiplier wins; riposte and posture-state multipliers never stack.
- No gameplay content or capsule dimensions are changed.
- No PIE-only paths.
- TODO(DECISION): none.

## Tests Required
### Tier 1 — Automation (headless)
- `Mordecai.Posture.*` — authority, replication, break/expiry, cancellation, damage
  multipliers, scaling, parry/riposte, knockdown thresholds, recovery, death, and reset.
- `Mordecai.Playtest.BridgeState.EnemyPosture` — bridge posture fields.

### Tier 2 — PIE smoke (editor integration)
- `py Scripts/run_pie_verify.py` — spawn, HUD, and CombatTestMap integration.

### Tier 3 — Packaged playtest
- See Playtest.

### Tier 4 — Real-input playtest
- `Scripts/playtests/us123_posture.py`
- Offline fake-bridge route verifies missing break, critical, expiry, or knockdown is a failure.
- Real input only; no debug command or direct gameplay call.

## Playtest
- **Launch path:** `py Scripts/playtest_boot.py --map
  /MordecaiCore/Game/Maps/CombatTestMap`; Tier 4:
  `py Scripts/playtests/us123_posture.py` on the same package.
- **Player steps:** walk to the TestAttacker, use real sprint/dodge input to pin Yellow stamina,
  parry with LT+RT, and attack with RT.
- **Visible on screen:** the TestAttacker staggered during posture break, the critical punish,
  and the knocked-down state, with the combat HUD visible.
- **Proof:** Tier 3 proves the map and HUD are cooked; Tier 4 checks below prove the runtime
  transitions and damage values.
- **Tier 4 script:** `Scripts/playtests/us123_posture.py`; run with
  `py Scripts/playtest_story.py US-123`.
- **Steps:**

| # | Check | Player step (bridge calls) → expected | Proves |
|---|---|---|---|
| 1 | `setup` | walk to the TestAttacker, pin the equipped Longsword and spend stamina with short real sprint legs at the fight spot until the authoritative 66/33 tier is Yellow | - |
| 2 | `unbroken_control` | tap RT once at Yellow stamina against the unbroken TestAttacker -> exactly 16 health taken | - |
| 3 | `break_by_parry` | hold LT and press RT during each of two TestAttacker swings -> posture reaches 0; PostureBroken and Parried tags overlap and ai_state is Staggered | AC-123.10 |
| 4 | `staggered_hit` | release LT and tap RT inside the break/riposte window -> 24 health (1.5 x the 16 control), Riposte consumed; capture the critical number | AC-123.3, AC-123.7, AC-123.10 |
| 5 | `recovers` | wait past 1.5 seconds -> PostureBroken/Parried gone, posture=max and the attacker swings again | AC-123.1, AC-123.6, AC-123.10 |
| 6 | `knockdown` | move out, refill, return, pin Longsword+Yellow, parry twice, assert the resulting authoritative tier remains Yellow, then RT L1->L2 inside the break: 24+at least 16 actual health reaches the 40 threshold and KnockedDown replaces PostureBroken for about 2 seconds; capture it | AC-123.4, AC-123.11 |
| 7 | `image_verification` | Pillow verifies all three evidence frames are 16:9, at least 1280x720 and non-blank; write image-verification.json | - |

- **Playable alone:** YES

## Definition of Done
- [x] All acceptance criteria checked off
- [x] Tier 1 build and tests pass
- [x] Python tooling and Tier 2 PIE tests pass
- [x] Fresh clean Tier 3 package and Tier 4 US-123 route pass
- [x] Full sweep comparison has no persistent PASS-to-FAIL regression
- [x] Code, docs, and evidence were delivered in PR #154

## Completion Notes
- Merged by [PR #154](https://github.com/Jeff-Stapleton/ProjectMordecai/pull/154) at
  `d329d93a1b219903897ad7236af9b6da905e08fa`.
- Tier 1: 936/936 automation tests PASS; Python tooling: 728/728 PASS; PIE: 22/22 PASS.
- Tier 3: `Saved/Playtests/20261120-095359-boot` PASS.
- Tier 4: `Saved/Playtests/20261120-100101-us123` PASS, including the 16-to-24
  critical punish and a 24+27=51 damage knockdown route.
- Full sweep: `Saved/Playtests/20261120-101504-sweep`;
  `persistent_pass_to_fail=[]` after the authorized known-flake rerun.
- Playable status: enemy posture break/riposte/knockdown — PLAYABLE (input)
  (`Saved/Playtests/20261120-100101-us123/report.md` +
  `Saved/Playtests/20261120-095359-boot/report.md` @ `d329d93a`).
