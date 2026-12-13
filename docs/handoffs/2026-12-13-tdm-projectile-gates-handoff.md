# TDM fast projectile issue handoff

Date: 2026-12-13 UTC
Issue: `issue-0eb35083fb73`
Related proof-oracle issue: `issue-3100aa7b5807`

## Objective

Apply the user's two-gate issue process, then make only the TDM revolver and
shotgun use fast physical projectiles. Keep the rest of the TDM loadout and
every other mode's revolver/shotgun behavior intact. The issue remains open
until its gates and postmortem are complete.

## Durable process added

- `docs/workflows/issue-intake-and-triage.md`: maps the user's nine stages to
  intent, behavior sketch, capability inventory, proof design, change plan,
  implementation, Gate 1, Gate 2, and issue closeout/postmortem.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: defines Gate 1 evidence,
  Gate 2 human acceptance, UTC ISO 8601 gate timestamps, and the closeout
  retrospective. It explicitly rejects treating 99.99999% as statistical
  confidence without a calibrated model.
- `docs/specs/gamemodes/teamdeathmatch.md` and
  `docs/specs/weapons/weapons.md`: define the mode-scoped projectile target.

## Current repository observations

Observed at current checkout HEAD/worktree on 2026-12-13:

- `config/weaponsets.json` entry 29 (`tdm`) uses shared IDs `revolver` and
  `shotgun`; other weapon sets also use those IDs.
- `config/weapons/revolver/config.json` has `behavior_type: hitscan`,
  `uses_physics_projectile: false`, `projectile_speed: 350.0`, and damage 15.
- `config/weapons/shotgun/config.json` has `behavior_type: hitscan`,
  `uses_physics_projectile: false`, `projectile_speed: 400.0`, `pellet_count: 15`,
  `spread: 10.0`, `square_spread: true`, and damage 5 per pellet.
- Both weapon config files and `config/gamemodes/tdm.json` already had unrelated
  working-tree edits when inspected. Preserve those edits; do not replace or
  reformat those files wholesale.
- `GamemodeRegistry::loadFile` in `src/gamemode/gamemode.cpp` parses mode JSON
  into `Gamemode` (`src/gamemode/gamemode.h`).
- `gamemode-runtime-resolver.cpp` currently applies only mode presentation to
  `ActorPresetWeapons`; it is a possible mode-override integration point.
- `ActorPresetWeapons::applyOverride` in
  `src/combat/actor-preset-weapons.cpp` applies actor-preset weapon settings.
  TDM human team roles are `elite_fighter`; NPC role is `tdm_elite_npc`. There is
  no TDM actor-preset JSON defining firearm execution overrides.
- Client weapon execution dispatches `WeaponBehaviorType::Projectile` through
  `fireGenericProjectile` in `src/combat/weapon-system.cpp`.
- Server projectile validation requires `WeaponExecutionType::Projectile` in
  `src/network/server-projectiles.cpp`.
- Existing event names observed in source include `weapon.attack.fired`,
  `server.projectile.spawn`, and `server.damage.applied`. Their current field
  payloads and a suitable authoritative travel event still need exact inspection.

## Before/after map

| Owner | Before | Required change |
|---|---|---|
| Mode definition loader: `GamemodeRegistry::loadFile` | TDM selects weapon set 29; no per-mode attack-execution override | Parse/validate only the mode-scoped override needed for these existing weapon IDs, if this remains the agreed design |
| Mode runtime resolver: `gamemode-runtime-resolver.cpp` | Applies presentation settings to active weapon definitions | Resolve the same mode override for local prediction and server authority, and clear it on mode change |
| Weapon definition resolver: `ActorPresetWeapons` / `WeaponRegistry` | Actor presets can change limited hit/damage/presentation fields | Reuse or extend the existing generic owner; do not create another registry or duplicate global weapon JSON |
| Client firing: `WeaponSystem::fire` / `fireGenericProjectile` | Projectile path handles one generic projectile; shotgun pellet count is currently hitscan rays | Preserve prediction identity and generate the specified independent pellet trajectories from deterministic spread |
| Server firing: `server-attack.cpp` and `server-projectiles.cpp` | Validates projectile execution and simulates/replicates projectiles | Validate and spawn the matching number of pellets with stable identity, authoritative collision and existing damage path |
| Event owners | Spawn, attack, and damage events exist; generic causal assertion support is incomplete | Add bounded owner-level fields/events only if existing records cannot correlate attack, projectile, travel, contact, and damage |

The exact per-file implementation remains subject to the first proof-oracle
task and source inspection. Do not edit weapon config until mode resolution and
pellet transport are understood. No implementation source changes, build,
runtime launch, or human acceptance have occurred in this activation.

## Gate 1 prerequisite

`docs/investigations/2026-12-12-scenario-runner-capability-report.md` reports
that the existing evaluator supports event presence/absence, field equality,
counts, numeric ranges, and limited `where` filtering, but has no general
ordered-event assertion, cross-event ID equality, causal-parent assertion, or
explicit experiment boundary. Its tests were synthetic evaluator fixtures, not
runtime proof. The missing predicates are proposed under existing
`issue-3100aa7b5807`; use that existing runner and issue rather than adding a
parallel harness.

Required Gate 1 experiment after the oracle is ready:

1. Pin the approved EXE/build artifact, game generation, TDM run and journals.
2. Fire each firearm in a bounded scenario. Record the owner-produced event
   chain: attack fire → projectile creation → movement across simulation time
   → actor/world contact or expiry → resulting authoritative damage, with
   matching request/projectile/target IDs.
3. Assert revolver count 1 and shotgun count 15 per accepted trigger; configured
   speed in m/s; spread and per-pellet damage; no TDM hitscan resolution.
4. Exclude setup events by scenario phase/window, not by hoping setup never
   fires a weapon.
5. Run a deliberate mutation that disables mode projectile resolution; the
   event-chain assertion must fail. Restore and rerun to pass.
6. Run a non-TDM mode control and linked regressions; collect FPS and server
   tick evidence against the applicable budgets. Report actual values and
   sample windows.
7. Keep human feel review outside Gate 1. Gate 2 tests whether the speed feels
   right; a feel miss must be recorded and corrected through supported config.

## Current status and next step

- Process/spec: written in the linked repo docs.
- TDM behavior: specified, not implemented.
- Gate 1: not run; runner prerequisite outstanding.
- Gate 2: not run; requires human playtest after Gate 1.
- Build/runtime: none for this work.
- Next check: inspect issue `issue-3100aa7b5807` readiness/ownership and advance
  the existing runner predicates; then re-check projectile packet/pellet
  authority before the first compiler-input edit.
- Preserve unrelated user edits and keep the issue open.
