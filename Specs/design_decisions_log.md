# Design Decisions Log

Decisions made by Jeff, recorded for reference across stories and epics.

---

## 2026-03-19 — Combat Timing & Tuning

### Parry / Block Windows
- **Standard parry window**: 500ms
- **Perfect parry/block window**: 250ms
- Perfect window is entirely inside the standard window — all perfect parries are parries, but not all parries are perfect parries
- Source: Jeff via Discord (#coder-cron-debug)

### Failed Parry Consequences
- **No extra damage multiplier** on failed parry
- Player is **animation-locked** (cannot activate any abilities) for ~600ms
- Design intent: "helpless to avoid or block incoming hits" — like Super Smash Bros dodge/counter recovery
- The punishment is being a sitting duck, not taking bonus damage

### Posture Break / Stagger / Knock Down
- **Stagger duration**: 1 second (1000ms) when posture breaks
- **Stagger damage multiplier**: 1.5x
- **Knock Down**: If enough damage is dealt during the stagger window, enemy transitions to "knocked down" state
  - Extends the vulnerability window (longer than 1s stagger)
  - **Knock Down damage multiplier**: 2.0x
  - Knock Down replaces Stagger (escalation, not stacked)

### Stamina Tier Multipliers
- **Green (full stamina)**: 1.25x (25% bonus — reward for managing stamina well)
- **Yellow (mid range)**: 1.0x (normal — this is the "standard" operating range)
- **Red (low)**: 0.75x (25% penalty)
- **Exhausted (depleted)**: 0.5x (50% penalty)
- Design intent: Full stamina should feel rewarding. Normal range is a big chunk of the bar. Penalties ramp up at the bottom.

### Pierce / Projectile Range
- **Pierce count**: Per-projectile (e.g., arrow can pierce up to 2 targets)
- **Pierce damage falloff**: NONE — 100% damage to all pierced targets
- **Max range**: All projectiles and attacks must have a max range/lifetime. Nothing should travel much further than the edge of the screen. Despawns after max range or lifetime (whichever first).
- **Damage consistency**: Full damage to every target hit, whether first or last in a pierce chain

---

## 2026-07-10 — Inventory Vertical Slice ("initial-inventory" request)

### Press-to-Pickup (supersedes US-079 overlap-auto-pickup note)
- Items on the ground are picked up with the **Interact** input (**F** keyboard / **X** gamepad, per control_bindings_v1.1 "Talk, loot, activate"), not by walking over them
- Driven by Jeff's "initial-inventory" request: UI must prompt the player with the pickup key, which requires a deliberate press
- Auto-store routing (materials/town resources → ledger) is unchanged — only the trigger moved from overlap to key press
- Source: Jeff via "initial-inventory" pipeline request (2026-07-10)

### Inventory / Pause Menu Key Bindings
- **Esc / Gamepad Start** toggles the pause menu (last-active tab), matching control_bindings_v1.1 "Pause / Menu"
- **I** additionally toggles the pause menu open directly on the **Inventory** tab
  - Rationale: Esc stops PIE in-editor, so the slice needs a PIE-usable key; "I" is the genre-standard inventory key
  - TODO(DECISION): "I" is not yet in control_bindings_v1.1 — confirm and fold into the next bindings doc revision
- UI assist hint shows "[I] Inventory"; pickup prompt shows "[F] Pick up <item>"
- Device-aware key glyphs (controller glyphs when on gamepad) deferred — prompts show keyboard keys for the slice
- Source: Jeff via "initial-inventory" pipeline request (2026-07-10)

---

## 2026-10-29 — Test maps (T1, issue #46)

Context: T1 (`Specs/agent_playtest_plan_v1.md`) gives the Tier 4 playtests their own cooked maps. MovementTestMap has no enemies; CombatTestMap has a dummy and a fixed-cadence attacker. Implemented by US-100. The choice of T1 over moving the Frontliners out of aggro was made earlier (Jeff, 2026-10-28, issue #19; plan entry N14).

### Crouch is out of scope
- Issue #46 asked whether the movement test map should test crouch. Decided: **no**. T1 builds no crouch geometry or check.
- Mordecai's crouch is the spec'd **Sneak (Toggle)**: Ctrl / R3, "reduces detection + footstep noise; reduces move speed" (`control_bindings_v1.1.md`). The Sneaking skill is crouched movement (`skill_sheet_v1.1.md`).
- It belongs to US-034 (Movement Skills), which is blocked on placeholder skill values. No crouch control is bound today: Lyra's crouch binding was removed in US-083 (N23).
- Source: Jeff via Claude Code session (2026-10-29)

### Which playtest runs on which map
- **us069 (pause menu) moves to MovementTestMap**, alongside us001 (movement) and us083 (combat input), which issue #46 and US-100 already put there. Issue #46 had not listed us069.
- **us079 (inventory) stays on DevTestMap.** Its six test pickups stay where US-079 placed them, and US-079's "reuse the existing arena, do not create a new level" note stands. Consequence: the inventory route still races the Frontliner swarm, so US-094, US-079 and US-071 still close at Jeff's call (one exit-0 run so far: `Saved/Playtests/20261028-232550-us079`).
- Source: Jeff via Claude Code session (2026-10-29)
- For reference (from issue #46 and US-100, not part of this decision): us054's melee/dodge/death/respawn chain (new script `us054_combat.py`), us057 (magic) and us078 (weapons) run on CombatTestMap. us054's enemy-AI checks (`us054_arena.py`) stay on DevTestMap.

### Close the inventory slice on the US-100 us079 run
- **US-094, US-079 and US-071 are closed** on `Saved/Playtests/20261029-175841-us079` (exit 0, 56/56, fresh package of `9904cde`). The player won the race against the swarm in that run.
- Accepted with the closing: AC-079.2's overlap pickup is superseded by Press-to-Pickup (above). AC-079.10's `BP_MordecaiItemPickup` was never made; the native `AMordecaiItemPickup::NameLabel` serves its purpose.
- Source: Jeff via Claude Code session (2026-10-29)

---

## 2026-10-30 — Defenses against enemy melee (issue #53, US-101)

Context: nothing applied block, parry, dodge i-frames, Blink invulnerability or jump-avoid to an enemy melee hit (N32). US-101 routes every melee hit through the target's defenses in `UMordecaiGA_MeleeAttack::ApplyDamageToTarget` (`FMordecaiHitDefense`). The specs leave the points below open. They were **taken by the coding agent for Jeff** so the fix could land; each one is reversible, and Jeff may revisit any of them.

### Precedence
- I-frames first (`Mordecai.State.Invulnerable`, `Mordecai.State.Dodging`), then an active parry window, then an active block. Whether a jump avoids the hit is decided earlier, in the hit query (`Mordecai.State.Airborne` + `JumpAvoidable`, AC-003.7).
- Only AC-006.17 orders anything (parry over block). The rest is new.

### What a negated hit skips
- I-frames and a successful parry negate the whole hit: health, posture, the enchant bonus, on-hit payloads, status effects and the damage number.
- Sources:
  - "incoming damage is negated" (AC-005.3)
  - "avoiding all damage" (`skill_sheet_v1.1.md`, Dodge)
  - "immune to all damage" (the Invulnerable tag)
  - `ReceiveParriedHit` takes no damage argument
- Not decided: whether a dodge or Blink should also protect from projectiles, spells and DoT ticks. Today only melee consults the defenses.

### Block
- A perfect block still mitigates health (×(1 − Mitigation)), as `ReceiveBlockedHit` already did. AC-006.10 only names the stamina and attacker-posture rewards.
- Blocked hits, perfect ones included, take posture × `BlockPostureDamageMultiplier` 0.5 (AC-007.5).
- The hit that breaks the guard is still mitigated. Hits during the guard break land in full.
- The damage number shows the health actually taken.
- **Still open, left as before:**
  - Block covers every direction. `skill_sheet_v1.1.md`'s shields say "frontal", but US-006 has no direction.
  - A blocked hit still applies on-hit payloads, status effects and the enchant bonus in full. Nothing that enemies swing today has any.

### Airborne
- `Mordecai.State.Airborne` is on exactly while the character's movement mode is Falling: a jump, a drop off a ledge, a launch (including a dodge's few launch frames, which are inside its i-frames anyway).
- This applies to the player and to every enemy.
- Not "a jump only" and no height threshold; neither is specified.

### Blink's invulnerability is fixed here (N19)
- US-101 fixes N19 ahead of US-087, because once damage honors Invulnerable, a stuck tag means a permanently invulnerable player.
- The fix is the one US-087 AC-087.7 prescribes: a duration GameplayEffect grants the tag.
- The duration stays `DA_Spell_Blink`'s BuffDuration (0.3 s; AC-021.3 says "default 0.2s").

- Source: decisions taken by the coding agent for Jeff (Claude Code session, 2026-10-30), pending his review

---

## 2026-10-30 — Pause menu input (issues #23 and #32, US-095)

### LB/RB switch pause-menu tabs (N18)
- **Kept.** AC-069.4's controller tab switching stands. While the pause menu is open, LB selects the previous tab and RB the next, wrapping at either end (Character ↔ Settings).
- It does not conflict with LB/RB = Skill B / Skill A in game (`control_bindings_v1.1.md`): CommonUI's Menu input mode blocks game input while the menu is open, and the menu consumes the shoulder presses.
- No keyboard equivalent was added (none is specified); the mouse switches tabs by clicking the tab headers.
- Source: Jeff via Claude Code session (2026-10-30): "Fix this issue" on issue #23, whose open question was keep or drop.

### I closes the open pause menu
- I already toggled the menu open on the Inventory tab (2026-07-10 above). Since US-095, I closes the open menu through CommonUI UI action bindings, like Escape and Gamepad B.
- The close happens on the **key-up** of an I press made in the open menu (the press arms it). The key-up and repeats of the press that opened the menu do not close it.
- Why the key-up: the menu consumes the whole press. Closing on the press would let the OS key repeats of a held I reach the game after the menu is gone, and the Inventory action would reopen the menu about 0.5 s later. Escape still closes on the press through CommonUI's back action, so a held Escape can still do that. That is pre-existing and left as is.
- Still open: the 2026-07-10 TODO(DECISION) to add "I — Inventory" to `control_bindings_v1.1.md`. The bindings doc also does not list in-menu LB/RB yet.
- Source: issue #32 / US-095 AC-095.1 (fixed with #23 in the same story, Claude Code session, 2026-10-30)

---

## 2026-11-04 — What the kill counter counts, and when it resets (issue #6, US-086)

### What counts
- Only an enemy death the player caused counts. The credit comes from the killing blow's GAS effect context: its instigator is the player's PlayerState (whose ASC made the effect), or its effect causer is the player's pawn. That covers the player's melee, projectiles, spells and DoT ticks.
- An enemy that dies to itself, to another enemy, to a Health change with no effect context (the environment, a direct set) or to a direct `EnterDeathState` call counts 0. Nothing in the game kills enemies that way today.
- A dead enemy counts once. It can count again only after `ResetForArena` revives it.
- A kill that lands while its player is dead (a projectile or DoT from the life that just ended) scores for no one. Jeff: "Ideally the kill isn't awarded to anyone", and minor.
- The 2026-11-02 note that a refreshed Burning keeps its original applier's credit (closed PR #76) is not built. The case needs an enemy's Burning and a player's on the same enemy, and that cannot happen today: enemies never hit each other (friendly fire is off between `Mordecai.Team.Enemy` holders). Today the credit follows the context of the active Burning spec.

### When it resets
- **At the player's death.** `AMordecaiGameMode::NotifyPlayerDeath` saves the life's total for the death screen and resets the live count to 0 (AC-063.2). `HandlePlayerDeath` calls it before `Mordecai.State.Dead` goes on, so the death screen reads the saved total and does not depend on the order of its tag listener.
- **Not at the respawn.** The respawn's automatic arena reset revives the enemies and leaves the count alone.
- **At a manual arena reset.** A manual `ResetArena` call resets the count too.
- AC-062.2's "session kill count" on the death screen therefore means the kills of the life that just ended.
- AC-063.1 and AC-063.2 named the mechanism, `Mordecai.Event.EnemyKill` / `Event.PlayerDeath` tag events, and it never worked. The behaviour stands: the count goes up on a kill and resets at the death. The reset runs in the same `HandlePlayerDeath` call that sends `Event.PlayerDeath`.

### One count
- `AMordecaiGameMode::GetEnemyKillCount()` is the one count. The HUD counter shows it through `OnEnemyKillCountChanged`, and the agent bridge reports it as `player.kills`. The dead `Mordecai.Event.EnemyKill` / `Event.PlayerDeath` tag-count listeners are gone; the `Event_EnemyKill` tag stays defined, unused.
- Single-player: one count for the local player of a standalone or listen-server game. Per-player replicated counts, and a HUD and death screen for remote clients, are issue #77.

- Source: Jeff via Claude Code session (2026-11-04). He confirmed "reset at death" and "only player-caused kills", first recorded on the unmerged branch of closed PR #76, and chose that a death-window kill scores nothing.

---

## 2026-11-05 — Enemy indicator dual-bar interim hold (issue #22, US-092)

- **Interim decision for US-092:** keep both the legacy `WBP_EnemyHealthBar` and the new IndicatorSystem enemy readout. Do not remove the old bar or rewrite `enemy_health_bars` in this story.
- Packaged screenshots now show both readouts together and confirm that their bars and labels overlap heavily.
- **Final decision remains open:** Jeff still needs to choose whether to remove `WBP_EnemyHealthBar` and migrate `enemy_health_bars` to the indicator, or keep both readouts.
- Source: Jeff via Cursor session (2026-11-05): hold dual-bar removal until packaged screenshots show both; the screenshots now exist, so the hold becomes an explicit `TODO(DECISION)` rather than permission to remove either bar.

## 2026-11-05 — Enemy indicator replaces legacy health bar (issue #22, US-092)

- **Final decision (supersedes the interim hold above):** remove `WBP_EnemyHealthBar` entirely.
- The EnemyIndicator health bar is always red and keeps the retired bar's 150 px width.
- `enemy_health_bars` migrates to the single EnemyIndicator readout and verifies that no legacy actor-attached bar remains.
- Source: Jeff via Cursor session (2026-11-05), after reviewing the packaged dual-bar screenshots.

## 2026-11-05 — Enemy indicators are always on from spawn (issue #22, US-092)

- **Final decision:** every living enemy shows its EnemyIndicator from spawn, like the retired legacy bar. Registration is not gated on aggro or damage.
- Death still unregisters the indicator. Arena reset restores it and rebinds the widget to current health.
- The Idle CombatTestMap TestDummy (`AggroRange = 0`) therefore shows its one red, 150 px EnemyIndicator throughout its living state.
- Source: Jeff via Cursor session (2026-11-05), resolving the AC-100.3 product call.

---

## 2026-11-08 — Isolated pickup-projectile test fixture (issue #16, US-087)

- Jeff's approval, verbatim: **“Yes, add the isolated test map and expand the change budget as needed for that coverage and validation.”**
- Authorized fence: add one enemy-free isolated test map for real-pickup projectile coverage and validation.
  All existing maps and gameplay remain unchanged.
- The characterization does not assume or establish a native-pickup bug. An inconclusive shared-arena failure
  with enemy interference is not collision proof.
- The saved fixture was a one-time EDITOR authoring step. Remaining US-087 Blink work stays HEADLESS, and the
  fixture does not change acceptance ownership: `us087_fireball.py` solely owns AC-087.4/.5;
  `us087_pickup_lane.py` owns no AC (`COVERS=()`, every `proves=()`).
- Source: Jeff via Cursor session (2026-11-08).

---

## 2026-11-09 — Facing arrows on dead enemies (issue #17)

- **Jeff's exact decision:** “Keep the arrow visible on dead enemies.”
- **Implementation context (not Jeff's words):** `AMordecaiEnemyCharacter::EnterDeathState` hides the issue #19 placeholder `BodyMesh` but leaves the green facing arrow registered and visible. `ResetForArena` later revives the enemy and restores the body; the same arrow component remains registered throughout.
- Source: Jeff via Cursor session (2026-11-09, about 15:30 MST).

---

## 2026-11-09 — Weapon effects reach the ASC (issue #36, US-096)

- Jeff: "Repair the five weapon tags in this PR and add the packaged us078 tag check"
- Jeff: "Prove stat modifiers with a test-only modifier in automated tests, no balance change"
- Jeff: "Only AC-096.3 in this PR; leave previous-weapon N9 open"
- Jeff: "File a separate issue for multiplayer equipment replication"
- **Implementation context (not Jeff's words):** issue #95 tracks multiplayer equipment replication.
  This change keeps replication out of scope, repairs only the five existing weapon type tags,
  and adds no stat modifiers to game assets.
- Source: Jeff via Cursor session (2026-11-09).

---

## 2026-11-12 — Combat callout grows upward from a fixed bottom (US-106)

- **Final decision:** the combat callout's bottom edge remains fixed at centre `+180` for Normal, Large and XL text.
- Large and XL increase the callout slot height upward from that fixed edge.
- The combo remains fixed immediately below it at centre `+184`; the two regions do not overlap at any supported text size.
- Source: Jeff via the US-106 fix-round-2 coordinator decision (2026-11-12).

---

## 2026-11-13 — Starting skill registrations (US-093 round 2)

- Zero registered skills is a real content gap, not an acceptable empty state for AC-093.4.
- Register every nonblank row of `Specs/skill_sheet_v1.1.md` with its exact skill name and mapped existing `EMordecaiSkillCategory`. Do not add a category enum for an unmatched sheet category.
- All starting skills begin at rank 0 with max rank 20. Registration itself grants no abilities and changes no attributes or skill points.
- Keep registration data-driven through `UMordecaiSkillDataAsset` and `UMordecaiSkillComponent::RegisterSkillDataAsset`; a compiled native table sourced from the sheet is acceptable and must work in a packaged build.
- Settings remains the accepted `Coming Soon` placeholder; a Tin Tally restyle remains outside US-093.
- Source: US-093 round-2 coordinator decisions for Jeff (2026-11-13).

---

## 2026-11-13 — US-093 round-3 review decisions

### Magic Missile spelling
- **Final decision:** correct the skill-sheet typo `Magic Missle` to `Magic Missile` everywhere: stable skill ID, localized display name, Markdown sheets, the editable v1.1 workbook, and downstream design research.
- This matches the existing ability and glyph spelling.
- Source: US-093 round-3 coordinator decision for Jeff (2026-11-13).

### Laptop-builder screenshot review
- For laptop-agent runs, builders never open PNG/image files with the file-read tool because doing so crashes the agent.
- Builders validate captures with PIL/scripted image analysis, preserve the original images in the checksummed evidence bundle, and do not claim that a person viewed them.
- Mordecai Bot opens and describes the bundled captures before merge. This coordinator rule overrides the builder image-opening steps in `CLAUDE.md` 4c.4 and 4d.4; all other Tier 3/Tier 4 evidence rules remain in force.
- Source: US-093 round-3 coordinator decision for Jeff (2026-11-13).

---

## 2026-11-13 — Verdant Wilds v3 tile footprints and fixture orientation (US-120)

- For 1x1 cliff and pit edge pieces, the local origin is the midpoint of the authored grid edge between tiles. The body/high-or-land side is local +Y, and collision uses the high/land-side tile footprint: X -100..100, Y 0..200, with Z from the piece.
- Corners use the high/land-side tile quadrant or quadrants implied by their bounds. Ramps use the catalog ramp pivot and `run_tiles`/`width_cm`.
- Pond amendment: the bank and bed deliberately extend into the adjacent water tile; this basin is not a lip. Pond edges allow X -100..100 (plus 15 cm tolerance), Y -200..200, and Z down to -200; pond corners allow X/Y -200..200. Shallow hulls may not rise above +15 except for the land body. Deep blocking walls may rise to Z 250 but may not intrude more than 15 cm into the land side (local Y >15 for edges; the land region for corners). Record every pond hull's extents in the import report.
- Measure every piece's visual overhang past the face into local -Y. An overhang above 15 cm is a per-piece art defect to report with its measured value; it does not stop the import and must not be fixed by editing the mesh.
- `L_VW_TileTest` uses camera yaw 0: screen-up/north is Unreal +X and screen-right/east is Unreal +Y. Report the imported FBX face/downhill local axis for a straight cliff and the 2T ramp.
- Source: US-120 coordinator clarification for Jeff (2026-11-13).

---

## 2026-11-14 — Verdant Wilds pond fixture correction (US-120)

- The flat test floor covering the pond basin invalidated the original pond behavioral proof; walking above a hidden basin is neither a shallow crossing nor a deep-bank rejection.
- Build each pond fixture with open water-side floor, visible bank/bed, a non-colliding water surface at Z -8, and the catalog bed height (shallow -38, deep -141). Shallow acceptance requires a Z dip and far-bank exit. Probe each deep representative from its land side, perpendicular to the face (or along the corner arc radius), and require the character to remain on land.
- Withdraw any art-defect claim based on the covered-floor fixture.
- Source: coordinator decision for Jeff after evidence review (2026-11-14).

---

## 2026-11-14 — Verdant Wilds round-3 import contracts (US-120)

- **R1 — orientation:** Do not mirror imported geometry. UE's legacy FBX importer performs the correct right-handed-to-left-handed conversion by negating source Y. Preserve catalog bounds as `source_bounds_cm`, convert bounds/contracts to UE space before use, and require unattended commandlet import readback to match converted bounds within 1 cm. Measure the resulting catalog-bearing-to-UE-yaw offset and face/downhill axis; stop if bounds match neither source nor converted space.
- **R2 — material slots:** The FBX `ImportedMaterialSlotName` set is authoritative. Match by name, never pad or positionally rename, require `ImportedMaterialSlotName == MaterialSlotName`, and require every slot to be used by a mesh section. The six pond FBXs omit the catalog's `CliffFace` slot (FBX has `Grass`, `YarnRoot`); preserve and report that catalog mismatch.
- **R3 — textures and budget:** Derive each mesh's texture references from its actual slots/material instances and import only sampled textures. Omit unused CliffFaceB/C, Moss, WoodSlat, Pond_N, StitchSeam, and Height maps until sampled. Give the terrain master neutral engine defaults, set role-appropriate texture LOD groups (`WorldNormalMap` for normals, `World` otherwise), and report complete packaged `.pak + .ucas + .utoc` totals plus cooked terrain size.
- Source: coordinator rulings for Jeff from the two read-only PR reviews (2026-11-14).

---

## 2026-11-17 — Near-wall player visibility (issue #26, US-099)

- **Final decision:** walls between the fixed camera and the player fade out (N21 option a).
- Fade only geometry that actually blocks a camera-to-player line of sight, not every near-side
  wall.
- Prefer a dithered/masked fade to avoid translucent sorting. Ease it in and out over roughly
  0.2–0.3 seconds and restore the wall fully after the player moves clear.
- Floors, ground and the player's own tile never fade. Enemies and other actors are untouched.
- The camera never rotates and its follow/location behavior does not change.
- **Implementation call supplied with the decision:** a local-player trace from the camera to
  capsule top/centre/bottom may drive a scalar fade through a dither material parameter or Custom
  Primitive Data; prefer the smallest engine-provided mechanism.
- Source: Jeff's owner decision supplied with issue #26 / US-099 on 2026-11-17.

---

## 2026-11-25 — Screenshot review for agent stories

- Screenshot review for agent stories is done by the coordinator from the checksummed evidence
  bundle; builders verify images by script only and never open PNG/JPG/video with the file-read
  tool.
- Completion Notes state what is on screen from the coordinator's review and identify which
  frames the coordinator reviewed.
- This supersedes the `CLAUDE.md` Step 4c/4d builder screenshot-reading steps for agent stories.
- Source: decided by the coordinator for Jeff through the standing no-Read rule supplied with
  US-099 round 2 on 2026-11-25.

---

## 2026-11-17 — Player aim drives facing (issue #34, US-098)

- **Final decision:** the player character faces the aim direction.
- Mouse and keyboard aim toward the mouse cursor projected onto the horizontal plane at the character's height.
- Gamepad aim follows the right-stick direction with a deadzone. Releasing the stick preserves the last facing; movement does not replace an established aim direction.
- The camera remains fixed at yaw 0 (map north / screen-up is Unreal +X), while WASD and the left stick remain camera-relative and independent of character facing.
- Melee direction, block facing, backward-dodge fallback and spell aim use the character's facing. Existing combat and spell code that reads `GetActorForwardVector()` remains the shared direction source.
- Keep the existing player capsule radius 40, half-height 90 and maximum step height 45.
- Scope remains the local player plus the existing server-authoritative actor-rotation replication path. Any broader multiplayer prediction or reconciliation work is a follow-up, not part of issue #34.
- Source: owner decision supplied with the issue #34 builder task (2026-11-17).

### Round-2 facing locks and physical mouse

- **Final decision:** aim-facing is locked while the controller ignores look input, the pawn is dead, or the ASC has the real stunned/posture-broken, knocked-down, dodging or parrying state.
- A melee swing commits its direction during Windup and Active (`Mordecai.State.Attacking`). Aim-facing resumes when Recovery begins.
- With mouse and keyboard as the last-used input, gameplay shows a live physical cursor plus a simple screenshot-visible ground-aim reticle; attack clicks continue to reach gameplay. The cursor and reticle hide when gamepad becomes the last-used input.
- Mouse aim is deprojected every tick while mouse and keyboard is active so camera follow and height changes cannot leave stale facing. A dead radius approximately equal to the 40 cm player capsule radius prevents jitter when the projected cursor is too close to the character.
- Source: owner decisions supplied with the issue #34 round-2 builder task (2026-11-17).

### Round-3 melee ownership and single-cursor policy

- `Mordecai.State.Attacking` remains activation-owned for the full melee ability lifetime so light and heavy attacks stay mutually exclusive through Recovery and light combo chaining remains within the active ability.
- A separate loose `Mordecai.State.AttackCommitted` tag is present only during melee Windup and Active. It locks aim-facing for the committed swing direction, then is removed on Recovery so facing resumes without ending `State.Attacking`.
- Gameplay presents exactly one cursor affordance: mouse/keyboard keeps the physical Win32 position live for aiming but hides the OS cursor and displays only the HUD reticle. Menus, pause, inventory and death restore the normal OS cursor; the gameplay reticle is hidden while paused or when gamepad is last-used.
- During active gameplay, viewport mouse lock confines the physical cursor to the game window. Menu input releases the lock.
- Source: owner decisions supplied with the issue #34 round-3 builder task (2026-11-17).

---

## 2026-11-18 — Directional block and parry (issue #71, US-121)

- **Final decision:** an unshielded block covers a 120 degree arc centred on the defender's actor forward. Actor forward is the aim-facing direction delivered by US-098.
- Hits outside the arc are ordinary unblocked hits: full health and posture damage, no block stamina drain, and no perfect-block reward.
- Equipped shield data carries a tunable block arc. Initial tuning defaults are **Buckler/small 150 degrees**, **standard 180 degrees**, and **tower 210 degrees**.
- Attack direction is flattened to the ground plane and points from defender to attacker. Projectile and projectile-spell delivery uses the projectile source/origin, falling back to the inverse travel velocity when the source coincides with the defender.
- The current parry was omnidirectional and no spec grants that exception. Parry therefore uses the same effective arc as block; an out-of-arc hit neither succeeds nor consumes the parry window.
- These values are balance defaults, not locked constants; shield assets may tune their arc.
- Source: owner decision supplied with the issue #71 builder task (2026-11-18).

---

## 2026-11-18 — Stamina runtime tuning (issue #143, US-122)

- The existing US-008 tuning remains authoritative: base regeneration is **15 stamina/second**, the post-spend delay is **1000 ms**, and sprint drains **10 stamina/second**. Regeneration is multiplied by the replicated `StaminaRegenMultiplier`.
- Exactly one authoritative tier tag is active. `Exhausted` replaces `Red` at stamina `<= 0`; it is not an overlapping overlay at runtime.
- The 1.25/1.0/0.75/0.5 tier multiplier scales total melee health damage and total dodge distance. For block, it scales the configured stability before drain is calculated: `EffectiveStability = Stability × TierMultiplier`.
- Sprint is never stopped by low or negative stamina. Its total speed multiplier is `SprintSpeedMultiplier × TierMultiplier`; at zero stamina the 0.5 Exhausted multiplier applies. This makes the existing US-008 AC-008.16 “continues at reduced speed” rule concrete while preserving the game-design rule that stamina never blocks an action.
- Sprint-drain attempts at the stamina floor continue resetting the post-spend delay, so regeneration starts one full delay after sprint is toggled off.
- Source: issue #143 builder task, applying US-008 and `game_design_v2.md`'s existing “never blocks actions” rule (2026-11-18).

### Round-2 sprint and activation-tier tuning

- **Supersedes the sprint-speed and stationary-drain choices above.** Sprint
  speed is the legacy **1.5x walk speed at every stamina tier**. AC-008.8
  applies tier multipliers only to dodge distance, melee damage and block
  stability/stamina mitigation; it does not scale sprint speed.
- Sprint drains stamina and restarts the regeneration delay only while the
  sprint toggle is active and horizontal speed exceeds **10% of base walk
  speed**. The toggle and `Mordecai.State.Sprinting` auto-clear after
  **0.25 seconds** below that threshold. These are tunable initial values.
- Dodge, attack windup, block, parry, micro-stun, posture break, knockdown,
  death, respawn and ASC/pawn uninitialization clear sprint. A newly attached
  pawn always starts unsprinted, including when its PlayerState ASC survived a
  previous pawn.
- Dodge and each melee attack step snapshot their stamina-tier multiplier at
  activation, before paying that action's stamina cost. Melee retains that
  snapshot through hit delivery.
- Any authoritative `MaxStamina` change refreshes the mutually exclusive tier
  tag, including recalculation from Endurance.
- Remote-client sprint/tier movement prediction remains a multiplayer
  follow-up tracked with issue #95; the existing `TODO(DECISION)` remains in
  `AMordecaiCharacter`.
- `StaminaTierPenaltyMultiplier` (Focused/Fear),
  `BlockStabilityMultiplier`/`BlockStaminaCostMultiplier`, and the break-free
  stamina gate are explicitly deferred follow-ups and are not wired into this
  runtime change.
- Source: coordinator decisions supplied for issue #143 round-2 review
  (2026-11-18). These coordinator choices, including the numeric defaults,
  remain tunable.

### Issue #145 stamina follow-up tuning

- **Sprint-toggle grace (tunable):** the stopped auto-clear begins counting
  only after this toggle has actually moved, or after a **1.0 second** grace
  from the toggle, whichever happens first. The existing **0.25 second**
  stopped threshold then applies. Standing with sprint toggled never drains
  stamina.
- **Interrupt refusal (tunable policy):** a new sprint toggle is refused while
  block, parry, attack committed, dodge, micro-stun, posture break, knockdown
  or death is already active. An interrupt that begins during sprint still
  clears it.
- **Tier-penalty scaling (tunable):** for tier multipliers below Normal,
  `Effective = clamp(1 - (1 - Tier) * StaminaTierPenaltyMultiplier, 0.25, 1)`.
  A penalty multiplier of 0 therefore makes Red/Exhausted Normal (1.0), while
  preserving Green's 1.25 bonus. Fear's 1.5 amplifies the shortfall below 1.0.
- **Block status multipliers (tunable):**
  `EffectiveStability = clamp(Stability * TierMultiplier *
  BlockStabilityMultiplier, 0, 1)`, and the resulting stamina drain is
  multiplied by `BlockStaminaCostMultiplier`.
- **Low-stamina break-free (tunable):** the Rooted specs require break-free to
  cost stamina but do not require enough stamina up front. Following the
  locked rule that low stamina never blocks actions, break-free remains
  available below its cost and spends down to the shared -50 stamina floor.
- Source: coordinator decisions supplied for issue #145 (2026-11-18).

---

## 2026-11-19 — Posture runtime (US-123, issue #152)

- `ParriedDurationMs` and `RiposteWindowMs` are both **1000ms**.
- A riposte is a **critical 1.5x** hit. It does not stack multiplicatively
  with stagger or knockdown; the larger active multiplier wins.
- Knockdown begins at **40 health actually taken after all multipliers** while
  posture-broken, lasts **2000ms**, and applies a **2.0x** damage multiplier.
  It replaces stagger rather than stacking with it.
- This threshold was changed from **50** to **40** by Jeff on 2026-11-19
  because the 50-health route was too difficult to land in real play.
- The perfect-parry versus normal-parry reward split is out of scope for
  US-123. Any landed player melee swing counts as the riposte and consumes
  `Mordecai.State.Riposte` once after its whole hit sweep, regardless of which
  enemy it hits. The 1.5x critical multiplier applies to eligible targets that
  carry `Mordecai.State.Parried`; every eligible target in a multi-target sweep
  uses the same swing-level Riposte snapshot, independent of hit order.
- Player posture will use the same break behavior as enemy posture in US-124.
  US-123 adds shared player regeneration only: the player does not posture
  break in this story.
- On **2026-11-20**, Jeff increased `PostureBrokenDurationMs` from **1000ms**
  to **1500ms**. A Longsword L2 lands about 750–900ms after its press, so L1
  and L2 could not both land inside the old 1-second stagger window. Knockdown
  remains a 40-health threshold, 2000ms duration and 2.0x multiplier; Parried
  and Riposte remain 1000ms each.
- Source: Jeff's decisions supplied with US-123 on 2026-11-19 and 2026-11-20.

### US-124 round-2 player knockdown attribution

- Player knockdown accumulation counts only health damage attributed to a
  hostile enemy instigator, matching the enemy posture runtime's player-source
  rule. Environmental damage and self damage do not advance the 40-health
  knockdown threshold.
- The existing orphaned-projectile fallback remains unchanged: attribution
  checks the original instigator, effect causer, and either actor's instigator.
  A projectile whose enemy instigator relationship has already been cleared is
  a follow-up issue rather than US-124 round-2 scope.
- Source: coordinator decision supplied for issue #153 round-2 review
  (2026-11-20).

---

## 2026-11-21 — Attack cancellation and dodge runtime (US-125, issue #160)

### D125-1 — Baseline attack-cancel policy

- Every player may cancel a light attack's Recovery into Dodge or Block when the active attack
  profile enables `CancelableIntoDodge` or `CancelableIntoBlock`.
- Windup and Active remain committed. Heavy attacks remain committed. Parry never cancels an
  attack.
- The Dodging rank 10 perk is intentionally unchanged in US-125 and must be reworked later,
  because its current recovery-cancel text is redundant with this baseline rule.

### D125-2 — Perfect-dodge window

- The perfect-dodge window is **150 ms** from dodge activation and remains tunable.

### D125-3 — Successful perfect-dodge reward

- A hit actually evaded inside the perfect window refunds **10 stamina exactly once per dodge**
  and sends `Mordecai.Event.PerfectAction`.
- There is no slow-motion reward.

### D125-4 — Dodge distance

- Yellow/Normal base dodge distance is **400 cm**.
- The activation-time stamina tier scales total travel to **500 / 400 / 300 / 200 cm** for
  Green / Yellow / Red / Exhausted.

### D125-5 — Dodge movement method

- Dodge uses a CharacterMovement root-motion constant-force source/task, respects collision,
  and finishes with zero velocity.
- Shared braking and friction are not changed. Player capsule radius **40**, half-height **90**,
  and maximum step height **45** remain unchanged.
- Dodge cleanup must not restore or override `MOVE_None` applied by posture break or knockdown.

### D125-6 — Weapon change during a combo

- The active attack step pins its profile and weapon-derived values.
- `OnWeaponChanged` clears any queued continuation and the pinned current step finishes without
  being replaced. The new weapon's next attack starts at combo step 1.
- A missing/null profile must end safely and never leave `Mordecai.State.Attacking` stuck.
- Spear's light chain is **three hits**.

### Held Block and perfect-dodge HUD rules

- A held Block input rejected during a committed attack must not activate automatically when
  Recovery begins. The player must release and freshly press Block.
- The HUD shows **“Perfect Dodge!” only after a real perfect evasion**, never merely because the
  timing window opened.

- Source: Jeff's decisions and PM rulings supplied with issue #160 on 2026-11-21.

---

## 2026-11-22 — Spell point regeneration and respawn refill (US-090, issue #164)

- Base spell-point regeneration is **0.25 SP per second**, multiplied by the
  existing `SpellPointsRegenMultiplier` (`1 + 0.02 × effective INT`). At a
  multiplier of 1.0, regenerating from 0 to the fresh maximum of 10 takes 40
  seconds.
- Regeneration runs continuously while alive, in and out of combat, with no
  post-cast delay.
- Regeneration pauses while Dead or Silenced. The single ongoing effect is
  inhibited by those tags; Silenced's existing -1 multiplier is not the only
  guard.
- Cursed retains its existing additive -0.5 multiplier, so regeneration runs at
  half speed while Cursed.
- Runtime implementation is one non-stacking infinite native GameplayEffect
  with a 1-second period and
  `bExecutePeriodicEffectOnApplication=false`. It is applied exactly once on
  authority in `AMordecaiPlayerState::PostInitializeComponents` and persists
  across pawn respawns.
- Respawn immediately sets SpellPoints to MaxSpellPoints with
  `SetNumericAttributeBase` in `AMordecaiCharacter::HandlePlayerRespawn`, beside
  the Health, Stamina and Posture refills.
- Spell-point behavior remains wholly inside GAS. The fresh
  `MaxSpellPoints` default remains **10**.
- Source: Jeff and PM decisions supplied in GitHub issue #164 (2026-11-22).

---

## 2026-11-24 — Previous-weapon keyboard chord (US-096, issue #14)

- **Shift+Tab** cycles to the previous weapon.
- Plain **Tab** continues to cycle to the next weapon.
- **Q** remains ability/spell slot 1 and is not used for weapon cycling.
- Left Shift remains the immediate sprint toggle. A plain Left Shift tap must
  toggle sprint with no added delay.
- When Left Shift becomes part of Shift+Tab, completing the chord restores the
  sprint state that existed before Shift was pressed, so Shift+Tab has no net
  effect on sprint.
- Either Left Shift or Right Shift may form the previous-weapon chord with Tab.
  Right Shift is not a sprint key and must never affect sprint state.
- BackSlash remains an additional previous-weapon binding.
- **Implementation context (not Jeff's words):** Shift+Tab retains a dedicated
  runtime input action instead of sharing `IA_Mordecai_WeaponCyclePrev`.
  Enhanced Input action callbacks do not identify which mapping key fired the
  action; sharing it with BackSlash would therefore risk applying keyboard
  sprint correction to a BackSlash press. Both actions call the same previous-
  weapon gameplay method.
- Source: Jeff's decisions supplied with issue #14 and PR #167 review on
  2026-11-24.

---

## 2026-11-26 — US-085 Frontliner content closeout

- The base `BP_MordecaiEnemy_Frontliner` uses only
  `DA_EnemyAttack_BasicSlash`. A Blueprint child,
  `BP_MordecaiEnemy_Frontliner_Fire`, uses only
  `DA_EnemyAttack_FireSlash`. Exactly one of DevTestMap's three existing
  Frontliners uses the child without changing its transform.
  `EnemyAttackProfiles` remains defaults-only and is not made instance
  editable.
- AC-054.2 keeps `AttackRange=200`. The active profile's 150 cm reach is the
  effective attack range under issue #47, so no content number changes.
- AC-085.4 is accepted when `move_a` and `walk_lane_wp1` pass in
  `Scripts/playtests/us001_movement.py` on enemy-free MovementTestMap. Other
  filed known failures in that run do not block this AC.
- AC-085.3 requires `enemy_damages_player` to pass on DevTestMap. The
  `player_dies`, `dead_no_move`, `respawn`, `arena_reset`, `respawn_moves` and
  `burning_on_hit` results from `us054_combat.py` are all reported; each
  failure is a follow-up before closeout.
- AC-085.6 is accepted only when `py Scripts/check_content_committed.py`
  passes.
- Source: decided by the coordinator for Jeff for US-085 closeout
  (2026-11-26).

---

## 2026-11-26 — DECIDED (coordinator for Jeff): media viewing

- Builder agents must not open or delegate images or video because the model provider rejects those requests.
- Builders verify media numerically only: ffprobe, frame uniqueness, black/freeze detection, and colour stats.
- The coordinator views acceptance screenshots and marketing media and records what is on screen in the story's Completion Notes.
- This supersedes the "open every screenshot with the Read tool" instruction for builders in `CLAUDE.md` Step 6 and the playtest harness documentation.

---

## 2026-11-26 — Issue #37 inventory filter wrapping ahead of US-108

- Fix issue #37 standalone before US-108. Keep the optional binding name
  `FilterBar`, but bind and build it as a `UWrapBox` with `UWrapBoxSlot`
  padding and inner row spacing so all eight existing filters stay inside the
  list column and cannot overlap the ledger header.
- Keep every shipping filter and string unchanged. Do not restyle the
  inventory, add filters, add copy, or pull Tin Tally theme work forward;
  US-108 AC-108.4 remains the styling owner.
- Verify the no-overlap layout at 1920x1080 and 1280x720. Add a minimum ledger
  width or list-column clipping only if wrapping alone does not provide the
  guarantee.
- Source: decided by the coordinator for Jeff for issue #37 (2026-11-26).

---

## 2026-11-27 — Stamina spend at the floor (issue #148)

- Any accepted stamina spend resets the regeneration delay, including
  break-free when stamina is already at, or is clamped to, the shared `-50`
  floor. Stamina never goes below `-50`.
- Spend amounts, the floor, delay length, and regeneration rate remain
  unchanged.
- Keep this behavior in the shared stamina-spend path when that does not alter
  other behavior; do not special-case break-free unnecessarily.
- Source: decided by the coordinator for Jeff for issue #148 (2026-11-27).

---

## 2026-11-28 — Held pause-menu close inputs (issue #178)

- A single press-and-hold of Escape, Gamepad B or Gamepad Start that closes the
  pause menu must leave it closed after release; the same held press must never
  reopen it. A fresh press after release still opens or closes normally.
- Prefer the existing I-key close-on-release pattern, or consume the held input
  until release, over a new mechanism. Normal-tap menu feel remains unchanged.
- Fix the lost-I-key-up edge case only if it falls out of the same small change;
  otherwise keep it as a follow-up.
- Source: decided by the coordinator for Jeff for issue #178 (2026-11-28).

---

## 2026-12-04 — Stone Skin flat 5 incoming damage reduction (issue #206)

- Stone Skin reduces every incoming hit by a **flat 5 damage** for **10 s**
  (cost **4 SP** and cooldown **15 s** unchanged). `DA_Spell_StoneSkin`
  `BasePower` is configured to `5.0` (superseding the earlier `50.0` shield /
  percentage-armor wording in `combat_system_v1.md`, `skill_sheet_v1.1.md`, and
  `US-020-damage-spells.md`).
- The flat cut is applied **after** posture-break (1.5x), knockdown (2x),
  riposte (1.5x), and block mitigation. Example: a 15 hit becomes 10; a 15 hit
  at 2x knockdown is 30, which becomes 25.
- Applies to every kind of incoming health damage: melee, projectile
  (Fireball), cone/ice (Cone of Cold), burning ticks, and block chip damage.
- Incoming damage is floored at 0 and never heals.
- The damage remaining **after** the flat 5 cut is what counts toward the
  40-damage posture-broken knockdown threshold.
- Blocking still costs full stamina; the flat cut changes health damage only.
- Reduction ends when Stone Skin expires or is removed.
- Server-authoritative (damage is server-only since US-123); applied centrally
  in `UMordecaiAttributeSet::PreGameplayEffectExecute`.
- Source: Jeff decision 2026-12-04, flat 5 per hit (issue #206).

---

## 2026-12-04 — Stone Skin flat 5 cut remains per damage instance (issue #211)

- Stone Skin's flat 5 damage reduction stays **per damage instance** (current
  `UMordecaiAttributeSet::PreGameplayEffectExecute` behavior, floored at 0 per
  instance), with no gameplay change.
- Rationale: no attack that hits a Stone Skin player today produces two damage
  instances — both current multi-instance paths are player-sourced only:
  - Enchant Weapon bonus fire GE in
    `Source/LyraGame/Mordecai/Combat/MordecaiGA_MeleeAttack.cpp:796` and
    `Source/LyraGame/Mordecai/Combat/MordecaiGA_MeleeAttack.cpp:846-862`
    (`ApplyEnchantWeaponBonusDamage` applying `GE_MordecaiEnchantWeaponFireDamage`).
  - Projectile splash re-application in
    `Source/LyraGame/Mordecai/Combat/MordecaiProjectile.cpp:590-596`
    (AoE hit loop calling `ApplyDamageToTarget`, stacking with direct impact).
- Damage-over-time ticks are separate instances too, so Stone Skin's flat 5
  (floored at 0) cancels Burning's 3-per-tick
  (`Source/LyraGame/Mordecai/StatusEffects/Effects/MordecaiGE_Burning.cpp:24`)
  entirely while it is active. This is consistent with the 2026-12-04 owner rule
  that Stone Skin covers every kind of incoming health damage.
- Changing reduction semantics to per-attack would be speculative today; revisit
  this decision if enemies gain multi-instance attacks.
- Documented by automation test
  `Mordecai.Spell.StoneSkin.ReducesEachDamageInstanceSeparately`.
- Source: PM design call for Jeff (issue #211, 2026-12-04).

---

## 2026-12-06 — DECIDED (coordinator for Jeff): duration debuffs remove on target death (issue #223, PR #224)

- The specs and `Specs/skill_sheet_v1.1.md` are silent on debuff lifetime at
  death.
- `Enfeeble`, `Sleep`, and `Snare` debuffs now remove when the afflicted target
  receives `Mordecai.State.Dead` (target-side
  `UTargetTagRequirementsGameplayEffectComponent`), matching the five player
  duration buffs (`StoneSkin`, `Bless`, `FireWard`, `Blur`, `EnchantWeapon`) and
  `Restoration` (PR #221).
- These spells also block activation while the caster has `Mordecai.State.Dead`.
- **Not yet covered (tracked as follow-up issue #225):** status-effect-system
  GEs (`Rooted`, `Weakened`, `Burning`, etc.), `Blink` invulnerability, and
  spell cooldown GEs.
- Source: DECIDED (coordinator for Jeff) during issue #223 / PR #224 review
  (2026-12-06).

---

## 2026-12-06 — DECIDED (coordinator for Jeff): spell dead-guard and mid-cast caster death policy (issue #226, PR #229)

- All spells now block activation while the caster has `Mordecai.State.Dead`
  (enforced once in `UMordecaiGA_SpellBase` constructor `ActivationBlockedTags`),
  and caster death during Windup or Cast cancels immediately via a `State_Dead`
  tag listener in `UMordecaiGA_SpellBase`.
- **Mid-cast death policy:** spell points stay consumed (no refund) and no
  cooldown is applied, matching US-019 interrupt rules (AC-019.4 / AC-019.8: SP
  committed on activation, no refund on interrupt; cooldown only after
  `OnSpellCast`). Respawn already refills SP (US-090). Docs were silent on
  caster death specifically, so this is a coordinator call; Jeff can revisit.
- **Known gap (issue #230):** Magic Missile's volley timer (missiles 2..N during
  Recovery) is not cleared on cancel; Magic Missile is not in the default loadout.
- Source: DECIDED (coordinator for Jeff) during issue #226 / PR #229 review (2026-12-06).

---

## 2026-12-07 — DECIDED (coordinator for Jeff): Magic Missile normal Recovery end deferred until full volley completes (issue #230, PR #231)

- Magic Missile living caster always completes the full volley; normal Recovery end is deferred until the last missile; death/cancel clear it immediately (coordinator, 2026-12-07, #230).
- `UMordecaiGA_MagicMissile::HandleRecoveryComplete()` marks recovery complete (`bRecoveryCompleted = true`) and defers `EndAbility` when `MissilesRemaining > 0 && IsActive() && !IsCasterDead()`; the final `HandleMissileTimerTick()` then ends the ability cleanly once `MissilesRemaining` reaches 0.
- Cooldown still starts at `HandleCastComplete` (unchanged from `main`), and moving the volley into the Cast phase (US-020 spec note drift) remains a separate follow-up.
- Source: DECIDED (coordinator for Jeff) during issue #230 / PR #231 Round 2 review (2026-12-07).

---

## 2026-12-07 — DECIDED (Jeff + coordinator for Jeff): Tin Tally device-aware keycaps policy (US-104 / GitHub #103)

1. **Glyph art (Jeff, 2026-12-07, #103 comment):** use the STOCK CommonInput input-glyph art for keyboard/mouse, Xbox and PlayStation. No custom Mordecai keycap or controller icon art. The Tin Tally keycap component frames/states (square, round, pill, mouse, D-pad; normal/pressed/disabled/unbound dashed; both themes) may wrap the stock glyph, but the glyph image itself is stock.
2. **CommonUI integration (PM call, 2026-12-07):** CommonInput controller data (`UCommonInputBaseControllerData` assets per device family, registered in the platform settings) feeding the existing `UCommonActionWidget` / bound action bar paths. No per-frame hardware polling. Prefer existing Lyra/CommonUI controller data and icon assets already in the project; first inventory what stock glyph assets exist for KBM, Xbox and PlayStation (report exact asset paths). If PlayStation stock art is not present in the project/engine content, do NOT draw or import third-party art: use the generic gamepad set for PlayStation, note it as a limitation, and continue.
3. **Pad symbols (follows from 1, 2026-12-07):** whatever the stock CommonInput art shows (Xbox letters, PlayStation shapes).
4. **Spell model (PM call, 2026-12-07):** NO change to spell bindings or the spell model. Keycaps draw exactly what `MordecaiHeroComponent` binds today: four direct slots Q/E/R/1; on gamepad LB = Q slot, RB = E slot, D-pad Up = 1 slot, and the R slot (Stone Skin) has no gamepad button, so it shows the dashed UNBOUND cap on gamepad and is never presented as usable. The Skill A/B radial question stays open with US-097; do not touch it.
5. **Gamepad Inventory hint (PM call, 2026-12-07):** Inventory has no gamepad binding (`control_bindings`: "use Start/Menu"). On gamepad, the Inventory hint shows the stock Start/Menu glyph with the label "Menu" (it opens the pause menu, which holds the Inventory tab). On keyboard it stays the I cap with the label "Inventory". Never draw a pad cap labelled "Inventory".
- Source: Jeff (#103 comment) + coordinator/PM calls for Jeff (US-104, 2026-12-07).

---

## 2026-12-08 — DECIDED (coordinator for Jeff): US-108 Tin Tally Pause Shell and Inventory FilterBar (issue #107, PR #241)

- Keep the Inventory FilterBar in the left column wrapping 4+3+1 rather than the card's full-width 5+3 bar, because the #37/#176 no-overlap regression tests depend on it; the full-width bar and search field are deferred to the inventory-tab story.
- Source: PM call (2026-12-08, decided by the coordinator for Jeff for US-108 / issue #107).

---

## 2026-12-08 — DECIDED (coordinator for Jeff): Pause shell focus ring follows `:focus-visible` (US-242 / issue #242, supersedes 2026-12-08 US-108 mouse-focus ring call)

- Supersedes the 2026-12-08 US-108 PM call ("Accept for US-108 that the tab focus ring also shows after a mouse click and on open", `stories/PLANNER_LOG.md:3164`).
- `UMordecaiPauseMenuWidget` now follows the PauseShell card's `:focus-visible` rule: `TabFocusRing` is shown when the pause menu opens via keyboard/gamepad and on keyboard/gamepad-caused focus (`EFocusCause::Navigation`, `EFocusCause::SetDirectly`, or Gamepad input mode), and is hidden on mouse-caused focus (`EFocusCause::Mouse`) and pointer clicks (`OnMouseButtonDown`, including clicking an already-focused tab).
- Source: PM call (2026-12-08, decided by the coordinator for Jeff for US-242 / issue #242).

---

## 2026-12-09 — DECIDED (coordinator for Jeff): Remove 4:3 spike collapse/re-centre branch in PauseShell; keep nameplate-string stretch fix (US-242 / issue #242 Round 2, S3)

- With `UIScaleRule=ScaleToFit` at `1920x1080` design space, the `1440x1080` 4:3 spike collapse and re-centre branch (`SyncResponsiveChromeGeometry`) cannot trigger at runtime, and the PauseShell design card specifies no 4:3 collapse rule.
- **Decision:** Remove the 4:3 spike collapse/re-centre branch and its synthetic `1440x1080` unit-test assertion; keep the nameplate hanging-string stretch fix (`AddString` anchored to top-left/top-right with exact string lengths across `16:9` / `16:10` / `4:3`).
- Also refined `:focus-visible` for `EFocusCause::SetDirectly` (S2): maps to the last input modality (`!bLastInputWasPointer || CurrentInputType == ECommonInputType::Gamepad`) rather than unconditionally `true`, so programmatic focus after pointer input does not flash the ring.
- Source: DECIDED (coordinator for Jeff) during issue #242 / PR #244 Round 2 review (2026-12-09).
## 2026-12-08 — DECIDED (coordinator for Jeff): US-109 Tin Tally Death, Dialog, Cards, and Status Details (issue #108, PR #243)

1. **Blocked actions / TODO(DECISION) defaults (Round 1, 2026-12-08):** All US-109 `TODO(DECISION)`s take the D24 default: hide, do not accept. `ItemCard` Equip/Use actions stay hidden until those actions exist (N22); no field-vs-Mage-Tower Identify change.
2. **DeathScreen scope (Round 1, 2026-12-08):** Arena death only, no respawn button, no campaign death. Remote clients getting no death screen stays deferred to #222 (no `State_Dead` or replication changes in US-109).
3. **ControllerDisconnected & Dialog copy (Round 1, 2026-12-08):** Show `UMordecaiControllerDisconnectedScreen` when the active gamepad disconnects, on PC too; no `"Continue"` button; it dismisses when a gamepad reconnects or the player uses keyboard/mouse. Confirmation/error dialogs use the failure text the code already reports; where an error dialog has none, fall back to `"Something went wrong."` (non-error confirmations with empty body collapse the body).
4. **SpellCard data & hosting (Round 1, 2026-12-08):** Static data only (no live cooldown state); show `BasePower`; omit `Description`/`Icon`/`AbilityType` (role falls back to `"Spell"`). Do not add fields to `UMordecaiSpellDataAsset`. Hosted in the Design Gallery and Tier 1 only (live menu hosting remains open).
5. **StatusTooltip data (Round 1, 2026-12-08):** `DisplayName` and remaining duration only (from existing `FindStatusEffectDisplayData` / `GetStatusEffectCategory`, read-only); no codex, no new `UMordecaiStatusDisplayDataAsset`, no counterplay text (Bleeding's `"X sec"` must not ship).
6. **Issue #242 folds (Round 1, 2026-12-08):** Fold in inventory filter padding `8/8` per the InventoryTab card and center the `"Inventory is empty."` tag inside the list area; reference #242 as partially addressed without closing it.
7. **ItemCard rarity band text (Round 2, 2026-12-08):** Follow `Design/TinTally/ds/project/components/ItemCard/README.md` verbatim: the rarity band displays the colour word upper-cased (`COMMON`, `GREEN`, `BLUE`, `PURPLE`, `RED`, `GOLD`), e.g. `"PURPLE · Amulet"` (matching `"Unidentified Purple Amulet"`), rather than RPG tier synonyms.
- Source: PM calls (2026-12-08, Round 1 and Round 2, decided by the coordinator for Jeff for US-109 / issue #108 / PR #243).

---

## 2026-12-09 — DECIDED (coordinator for Jeff): US-109 Round 3 controller-reconnect dismissal clarification (issue #108, PR #243)

- Clarifies item 3 above (`UMordecaiControllerDisconnectSubsystem` reconnect wording, aligned with `stories/PLANNER_LOG.md`): when `UMordecaiControllerDisconnectedScreen` is up (or pending), **any** `EInputDeviceConnectionState::Connected` event for that player's `PlatformUserId` hides the screen immediately without requiring a specific prior gamepad device ID (`ActiveGamepadDeviceId` removed) or a `UInputDeviceSubsystem` Gamepad hardware identifier (which can be absent for a freshly reconnected pad). Switching to keyboard/mouse also dismisses it.
- Source: Round 3 review call (2026-12-09, decided by the coordinator for Jeff for US-109 / issue #108 / PR #243).

---

## 2026-12-09 — DECIDED (coordinator for Jeff): US-110 world-label marketing suppression and critical-bracket window (issue #109, PR #245)

- **Restored marketing suppression (`-MordecaiMarketingCapture`):** during marketing capture, `AMordecaiItemPickup::NameTag` (`UMordecaiPickupLabelWidget`), `UMordecaiEnemyIndicatorComponent` / `UMordecaiEnemyIndicatorWidget`, and world-space `UMordecaiDamagePopWidget` entries stay suppressed both before and after combat aggro/damage, preserving the clean marketing frame policy (`capture_us090_marketing._label_proof`).
- **Critical brackets on the posture-break window only:** `UMordecaiEnemyIndicatorWidget::CriticalBrackets` appears only during the `State_PostureBroken` / `State_KnockedDown` vulnerable riposte window (and never merely below 25% HP), matching the `EnemyTag` card's `Critical window · riposte` band.
- Source: PM call (2026-12-09, decided by the coordinator for Jeff for US-110 / issue #109 / PR #245).

---

## 2026-12-09 — CORRECTION — DECIDED (coordinator for Jeff): US-110 marketing capture keeps damage pops visible (issue #109, PR #245)

- **Correction to the 2026-12-09 marketing-suppression entry above:** Damage pops (`UMordecaiDamagePopWidget`) are **NOT** suppressed during `-MordecaiMarketingCapture`. Only enemy tags (`UMordecaiEnemyIndicatorComponent` / `UMordecaiEnemyIndicatorWidget`) and pickup/world text labels (`AMordecaiItemPickup::NameTag`) are suppressed; HUD-on marketing footage keeps floating damage pops for combat feedback.
- Source: PM call (2026-12-09, Round 4 correction decided by the coordinator for Jeff for US-110 / issue #109 / PR #245).

---

## 2026-12-10 — DECIDED (coordinator for Jeff): US-109 dialog hint bar inside the plate (issue #108, PR #243)

- Overrides `Design/TinTally/ds/project/components/Dialog/README.md` lines 19 and 62 ("centred 24 px under the plate") and `preview.html`: the Mordecai Dialog footer hint bar sits inside the dialog plate (`MordecaiConfirmationDialog.cpp`), so it never floats detached over the scene below the modal. The Dialog card and preview should be updated to match in a later design pass.
- Source: Round 3 re-review (2026-12-10), decided by the coordinator for Jeff.

---

## 2026-12-10 — DECIDED (coordinator for Jeff): US-110 EnemyTag critical window includes State_Parried (issue #109, PR #245)

- Extends the 2026-12-09 critical-window entry (`Design/TinTally/ds/project/components/EnemyTag/README.md` lines 19–20 and 34): the four `CriticalBrackets` (framing the enemy's projected screen bounds + 12 px) and the `RiposteTag` (to the right of the brackets, vertically centred) always appear **together** as one critical window whenever the enemy holds `Mordecai.State.PostureBroken` (1.5 s), `Mordecai.State.KnockedDown` (2 s), **or `Mordecai.State.Parried`** (the 1 s riposte window after a successful parry).
- Outside those three states, neither shows; Far LOD hides both; `UnbindFromASC` collapses both.
- Source: Round 6 re-review (2026-12-10), decided by the coordinator for Jeff for US-110 / issue #109 / PR #245.

---

## 2026-12-10 — DECIDED (coordinator for Jeff): US-110 marketing crit-window exception `-MordecaiMarketingShowCritWindow` (issue #109, PR #245)

- Narrow exception to the 2026-12-09 marketing-suppression rule above: when launched with `-MordecaiMarketingShowCritWindow` alongside `-MordecaiMarketingCapture` (used for the critical-strike starburst still), marketing capture may show **only** `CriticalBrackets` and `RiposteTag` on the posture-broken / parried enemy, while the rest of `UMordecaiEnemyIndicatorWidget` (`TagColumn`: name pill, tier marks, health/posture gauge, state chip, status tokens) remains collapsed (`tag_column_visible == false`).
- All non-critical enemy indicators, pickup labels, interaction prompts, and world text labels remain suppressed, and `_marketing_label_proof(allow_crit_brackets=True)` enforces that only Riposte/keycap text appears and `tag_column_visible` is `false`.
- Source: PM call (2026-12-10, Round 7, decided by the coordinator for Jeff for US-110 / issue #109 / PR #245).

---

## 2026-12-10 — DECIDED (coordinator for Jeff): US-112 Native Tin Tally Front-end Screens PM calls (issue #111, PR #254)

- **Round 1 PM calls (2026-12-10, also logged in `stories/PLANNER_LOG.md`):**
  1. Show `"Options"` and `"Credits"` on `UMordecaiTitleScreenWidget` disabled and non-focusable (`SetIsEnabled(false)`, `SetIsFocusable(false)`, lock glyph / unavailable styling); never route to Lyra options or credits.
  2. `"Play"` opens `UMordecaiExpeditionSelectScreen`; `"Start"` on an expedition card fires an overridable native hook/delegate carrying that card's descriptor (default hosts an offline session; US-118 wires the real front-end experience IDs).
  3. Filter playlists strictly to `/MordecaiCore/` paths; hide the version stamp in all builds until a version scheme exists; Quit/Back on Title open US-109's `UMordecaiConfirmationDialog` with the safe default; Back on ExpeditionSelect returns to Title; zero Lyra host/join/replay/add-player routes; device-aware keycaps via US-104 stock CommonInput art; cooked Tin Tally foundation assets only.
- **Round 2 PM calls (2026-12-10, D1–D5):**
  - **D1 (AC-112.5 deferral & mechanism):** AC-112.5 (keyboard/gamepad navigation) is DEFERRED to Tier 4 acceptance in US-118. Keep AC-112.5 unchecked in US-112, annotated `"code done, Tier 1 covered, Tier 4 acceptance in US-118"`, and describe the real mechanism (hand-written `NativeOnKeyDown` navigation; do not claim CommonUI directional navigation or left-stick support). `playtest_story.py US-112 --lint` remaining exit 2 without a Tier 4 script is expected and accepted until US-118.
  - **D2 (PR #254 issue link):** Because AC-112.5 is deferred to US-118, PR #254 uses `Part of #111` (not `Closes #111`), keeping `Refs #57, #60, #61, #62` with no close/fix keywords elsewhere.
  - **D3 (ExpeditionSelect empty-state copy):** The empty-state copy is the card's `"Coming Soon"` (`.tt-empty`, `Design/TinTally/ds/project/components/ExpeditionSelect/README.md:18`), replacing `"No expeditions available."`.
  - **D4 (ExpeditionSelect Save slot & dev-card flag — resolves `ExpeditionSelect/README.md:44-45` `TODO(DECISION)`):** The Continue/New Game slot stays locked with `"Coming Soon"`. Dev cards are separated using a `bIsDevOnly` flag. `RefreshPlaylistsFromAssetManager()` derives `bIsDevOnly` from real asset metadata (`ExtraArgs` keys `"DevOnly"`/`"bIsDevOnly"` or Asset Registry tags `"bIsDevOnly"`/`"DevOnly"`, with a `TODO(DECISION)` noting that `ULyraUserFacingExperienceDefinition` itself has no native `bool bIsDevOnly` UPROPERTY until US-118 adds a Mordecai subclass or authors the `ExtraArgs` tag).
  - **D5 (LoadingScreen random tips & Inventory keycap rule):** Wire random tip selection per load (persisted across loads so consecutive loads never repeat the previous tip) reading from `LoadingTipsTable` / `DT_LoadingTips` with built-in curated fallback. The `"Open your Inventory. Press I again to close it."` tip binds only `EKeys::I` on keyboard/mouse (no gamepad keycap) and is excluded from the random tip pool when the active input mode is Gamepad.
- **Round 3 PM calls (2026-12-10, D6–D11):**
  - **D6 (Keycap art — card override per Jeff's keycap decision):** Jeff's 2026-12-07 decision (stock CommonInput art only; no custom Mordecai keycap or controller icon art) overrides the `TitleScreen` / `ExpeditionSelect` card request for `T_UI_Glyph_arrow_*` glyphs in keycaps. Stock CommonInput keyboard/mouse assets contain mouse icons only (no keyboard arrow-key glyphs), so keyboard arrow keycaps render as text keycaps (`Up`/`Down`/`Left`/`Right`) with widened boxes.
  - **D7 (Scoped keycap label/glyph padding):** Revert the global `UMordecaiKeycapWidget` label/glyph padding change so pause shell, pickup prompt, CombatHUD, and US-109 dialog keycaps stay pixel-unchanged. Scope centered front-end keycap padding behind an explicit opt-in (`SetUseCenteredFrontEndPadding(true)`) used on US-112 front-end keycaps (`MordecaiTitleScreenWidget` hint bar, `MordecaiExpeditionSelectScreen` hint bar, `MordecaiMenuTagButton` confirm key, `MordecaiExpeditionCard` primary/dev Start hint keys, and `MordecaiLoadingScreenWidget`'s `TipKey`).
  - **D8 (ExpeditionSelect veil token):** Restore `Colors.Veil` from tokens on `UMordecaiExpeditionSelectScreen` (High Contrast veil is black `0.85` per `tokens.json`). Theme invariance applies to thumbnails and level-art stand-ins only, not the veil.
  - **D9 (Wordmark plate size & padding):** Accept `760x368` with `44 px` right padding on `UMordecaiTitleScreenWidget`'s wordmark plate (card specifies `~740x310` / `48 px`) so the tagline fits inside the plate with clean inset padding.
  - **D10 (Hint bar implementation & deferral):** Accept the `UBorder`-based hint bar for US-112 (`TitleScreen` and `ExpeditionSelect`); replacing both hint bars with `UCommonBoundActionBar` is deferred to US-118 (`TODO(DECISION) / TODO(US-118)` added at both sites).
  - **D11 (US-118 backlog ACs):** Explicitly list under `stories/backlog/US-118-tin-tally-front-end-content.md` ACs: AC-112.5 keyboard/gamepad navigation (including dev-column Up/Down and Left/Right columns), bridge-visible labels, the `UCommonBoundActionBar` hint bar, and the real-input Tier 4 script (`Scripts/playtests/us118_front_end.py`).
- **Round 5 PM call (2026-12-11, D12):**
  - **D12 (Front-end keycap size):** Follows the Keycap card (`Design/TinTally/ds/project/components/Keycap/README.md:33`): front-end caps are **32 px tall** in hint bars, hint pills, and button leads. Width is sized to the label, with at least **6 design px horizontal padding per side** and a **32 px minimum**, so single-letter caps (`F`) are square (`32x32`). Keep Round 4's **8 px** inter-cap gap. Replaces Round 4's `34 px` minimum and `48.4 px` tall caps.
- Source: PM calls (2026-12-10 Rounds 1–3; 2026-12-11 Round 5 D12, decided by the coordinator for Jeff for US-112 / issue #111 / PR #254).

---

## 2026-12-11 — DECIDED (coordinator for Jeff): US-118 Tin Tally Front-end Content and Backdrop PM calls (P1–P8, issue #112)

- **P1 (Grey-box toy-island backdrop):** Author a grey-box toy-island-in-a-display-case backdrop on `L_LyraFrontEnd` (not a static texture, not the Lyra lobby), built from existing VerdantWilds terrain kit pieces plus clean diorama plinth, lantern, and ambient lighting, framed with `x=0..940` clear on the left for `TitleScreen` and a subtle camera shift on `ExpeditionSelect`. Replaceable in a future art pass.
- **P2 (Front-end experience & startup/splitscreen cleanup):** Point `B_LyraFrontendStateComponent::MainScreenClass` to `UMordecaiTitleScreenWidget`; drop `W_LyraStartup` (`PressStartScreenClass`), `B_LoadRandomLobbyBackground` on `L_LyraFrontEnd`, and `GameFeatureAction_SplitscreenConfig` on `B_LyraFrontEnd_Experience` (#61).
- **P3 (Sample plugins & playlists):** Disable `ShooterCore`, `ShooterMaps`, `TopDownArena`, `ShooterExplorer`, and `ShooterTests` in `ProjectMordecai.uproject` (do not delete plugin folders); stop cooking `/Game/System/Playlists` (`DA_Frontend`, `DA_ExamplePlaylist`) and clean sample-plugin config references after verifying zero Mordecai asset dependencies via the Asset Registry.
- **P4 (Dev-only playlists):** Keep `DA_Mordecai_Arena` untouched; author `DA_Mordecai_MovementTest` (`MovementTestMap`) and `DA_Mordecai_CombatTest` (`CombatTestMap`) under `/MordecaiCore/System/Playlists/` with `B_MordecaiArenaExperience` and `ExtraArgs` `bIsDevOnly=true` (visible in non-Shipping dev column, hidden in Shipping).
- **P5 (Options & Credits):** Keep `"Options"` and `"Credits"` disabled and non-focusable on `TitleScreen` until US-113+; never route to Lyra options or credits.
- **P6 (`UCommonBoundActionBar` hint bars):** Replace both `UBorder`-based hint bars on `UMordecaiTitleScreenWidget` and `UMordecaiExpeditionSelectScreen` with a `UCommonBoundActionBar` subclass (`UMordecaiBoundActionBar`) whose entry widget (`UMordecaiBoundActionButton`) wraps `UMordecaiKeycapWidget` and reflects real registered CommonUI actions.
- **P7 (Quit dialog labels):** Keep US-109's `"Yes"` / `"No"` labels on `UMordecaiConfirmationDialog`; verb labels stay in #247.
- **P8 (`DT_LoadingTips`):** Author cooked `/MordecaiCore/UI/TinTally/DT_LoadingTips` (`FMordecaiLoadingTipRow`) with accurate Mordecai combat/controls tips matching `Specs/control_bindings_v1.1.md`, loaded by `UMordecaiLoadingScreenWidget`.
- Source: PM call (coordinator for Jeff), 2026-12-11, for US-118 / issue #112.

---

## 2026-12-11 — CORRECTION (append-only, Round 2): US-118 PM calls P1, P3, P4, P5, P7, P8 (issue #112, PR #257)

Correction to the 2026-12-11 US-118 P1–P8 summary above (recording the exact calls from the US-118 brief):

- **P1 (Toy-island backdrop):** Author the toy-island-in-a-display-case backdrop under `/MordecaiCore/` (referenced by `L_LyraFrontEnd`, not authored directly inside `/Game/System/FrontEnd/Maps/L_LyraFrontEnd`), using `world-*`/`biome-*` token colors from `Design/TinTally/ds/tokens.json` (no ad-hoc `LinearColor`), featuring the counting machine relic with moss and a ticket (no invented stone Keep, pines, or lantern), vignette/light pool via post-process (no point lights), diorama camera at `-50°` pitch with zero yaw, zero roll, zero sway, and zero Title dolly (ExpeditionSelect may dolly in only, with zero yaw), and framed strictly in the right-hand area with nothing of the island at `x < 980` (1920 px reference) behind the menus.
- **P3 (Sample plugins, playlists, and pak proof):** Disable `ShooterCore`, `ShooterMaps`, `TopDownArena`, `ShooterExplorer`, `ShooterTests`, **and `LyraExampleContent`** in `ProjectMordecai.uproject`; stop cooking `/Game/System/Playlists` (`DA_Frontend`, `DA_ExamplePlaylist`); and prove via a pak/utoc listing or asset-registry inspection on the packaged build (not merely a config grep) that `DA_Frontend`, `DA_ExamplePlaylist`, and `LyraExampleContent` are absent from the cooked package.
- **P4 (Dev-only playlists & exact card copy):** Keep `DA_Mordecai_Arena` untouched; author `DA_Mordecai_MovementTest` (`"MovementTestMap"` / `"An enemy-free floor with steps."`) and `DA_Mordecai_CombatTest` (`"CombatTestMap"` / `"A passive TestDummy and a fixed-cadence TestAttacker."`) under `/MordecaiCore/System/Playlists/` with `B_MordecaiArenaExperience`, `ExtraArgs` `bIsDevOnly=true`, and an explicit `DevSortOrder` field (no substring sort on `"Movement"`).
- **P5 (Thumbnails & Options/Credits):** Keep Options and Credits disabled/non-focusable until US-113+, and reuse existing card thumbnail/placeholder treatment with **no new `TileIcon` art** authored in US-118.
- **P7 (Quit dialog & confirmation reuse):** Reuse US-109's `UMordecaiConfirmationDialog` on `UI.Layer.Modal` with `"Quit to desktop?"`, `"The Tally will keep count."`, and `"Yes"` / `"No"` (risky left plain, safe right primary focused by default; verb labels deferred to #247), restoring focus on Cancel to whichever Title tag (`Play` or `Quit`) opened the dialog.
- **P8 (`DT_LoadingTips`):** Author cooked `/MordecaiCore/UI/TinTally/DT_LoadingTips` (`FMordecaiLoadingTipRow`) with **exactly the four tips** from the `LoadingScreen` card (`Design/TinTally/ds/project/components/LoadingScreen/README.md`) matching `Specs/control_bindings_v1.1.md` (`Tip_Pickup`, `Tip_Inventory`, `Tip_HeavyAttack`, `Tip_Stamina`) — no invented tips.
- Source: US-118 Round 2 independent review / coordinator audit correction (2026-12-11, PR #257).
