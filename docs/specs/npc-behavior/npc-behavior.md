2026 10 20 1733 jorj  todo the avatrs need better coliiosnssssss
like big avatars just have ehtier arms and stuff go int ehground that cant happen
npc avatars need like 
idk
matbe like a bounding box around them
or something
idk how tod o it we need betterplanning for it 

2026 10 20 1635 jorj todo : NPCS NEED COLISIONS 
npc = monsters
actor 
its shouldbe actor vs actor collisions
right now, monsters can just walk thru me 
not good
npc need to colide with each other
npc vs npc 
plr vs npc
plr vs plr
and for now, jsut do capsuels vs capsule 
and flat top, so u can stand on them, anyone can stand on anyone 

C:\mimita-v9\config\npc-difficulty.json - also we need to make this like
generalized? per actor?
the jump is a issue 
like jump cooldown , make that a jump cooldown max vs min not just 1 number 

we also need npc collisions, and zombie tower need the npcs to actual attack me, like, monsters just use like 
the force punch maybe? not sure 

2026 10 19 1814 jorj  
- "
npcs need to have a new like allied mode, follow me/follow each other/go more nad more thru to the checkpoints 
then when someone is attacking then attack that attacker 
and stuff " C:\mimita-v9\docs\specs\gamemodes\zombie-tower\zombie-tower.md writing abt this right now 

<!--
Purpose: Define desired combat and reusable movement behavior for NPCs.
Audience: Designers and developers authoring NPC roles, profiles, moves, and
shared actor behavior.
Does not: Define navigation implementation, weapon physics, movement formulas,
or runtime ownership; those remain in their existing specifications.
-->

# NPC Combat and Movement Behavior Specification

- Status: Desired behavior; implementation is partial and described below.
- Scope: Profile-selectable NPC combat cadence, weapon rotation, and reusable
  movement patterns that use the same legal actor actions as players.
- Related references: `docs/specs/weapons/weapons.md`,
  `docs/specs/movement/movement.md`, and
  `docs/architecture/player-npc-systems/npc-movement.md`.

## Luau-owned behavior and native C++ action base (2026-12-13)

NPC behavior decisions are authored in server Luau. A script calls the shared
native C++ capability base for bounded actor/world observations and legal
action requests. Luau owns perception policy (sensing cadence, FOV/range/LOS
gates, memory and prediction), targets, goals, combat intent, team coordination,
weapon/move selection, action timing, traversal choice, technique selection,
and recovery behavior. The C++ base validates and executes requests through
the shared game owners; it does not decide what the NPC should do.

C++ owns the authoritative actors and world state, bounded world/navmesh query
mechanisms, movement and physics execution, collision, weapon/ammunition/
cooldown legality, authoritative contact/damage/knockback, networking, and the
fixed tick. The capability registry exposes reusable observations/actions.
When a scenario needs a new primitive, add one generic reviewed C++ capability
and call it from Luau; do not add role-, mode-, or weapon-specific behavior
branches in C++. Editing an existing policy through Luau must not relink the
EXE. A new one-off host call site that duplicates policy is a
`HOT_RELOAD_BOUNDARY_VIOLATION`.

### Source ownership map and migration contract (2026-12-14)

This is a complete ownership map by NPC decision domain and current source
owner. It is intentionally grouped by decision, not by every helper function:
helpers that calculate facts stay native only when they do not choose policy.
Every listed C++ policy implementation is a migration gap until its decision
is made by the selected server Luau behavior and the competing C++ branch is
removed. Native C++ remains responsible for actor existence, stable identity,
world facts, bounded queries, action validation/execution, authoritative
simulation, and factual telemetry.

| Decision domain | Current C++ owner / observed decision surface | Luau policy owner after migration | Native capability that remains |
|---|---|---|---|
| Actor roster, spawn/respawn, role/profile resolution, loadout initialization | `src/npc/npc-spawn.cpp` (`spawnNpc`, `npcInitLoadout`, `npcApplyLoadout`, `npcApplyBehaviorDifficulty`); `src/network/server-npcs.cpp` roster/profile/respawn flow | Role or mode script selects archetype, profile, spawn request and requested loadout; Luau owns respawn policy where mode-defined | Create/destroy authoritative actor, assign stable actor ID, validate role/archetype IDs, apply requested spawn/loadout |
| Perception cadence, memory, prediction, threat/sensing filters | `src/npc/npc.cpp` perception/update branches; `src/npc/npc-perception.cpp` (`npcPerceptionPerceive`, `npcPerceptionStep`); `src/npc/npc-behavior-module.cpp` | Per-actor script chooses what to sense, when, what to remember, decay/predict and how facts affect belief | Enumerate bounded candidate actors; ray/LOS/collision queries; return timestamped factual observations |
| Hostility, target selection, focus, aim target | `src/npc/npc-targeting.cpp`; `src/npc/npc-behavior-module.cpp` (`selectTarget`, `decideTargetingPolicy`); `src/npc/team-brain.cpp` (`selectFocus`) and `server-npcs.cpp` target update | Script chooses hostile policy, target score/tie-break, focus sharing, retarget and persistence | Return candidates and teams/positions; validate actor references; replicate selected target |
| Objectives, utility, role assignment, team/squad strategy, bomb/payload priorities | `src/npc/npc-utility.cpp` (`scoreUtilityGoal`, `selectUtilityGoal`, `actionForGoal`); `npc-behavior-module.cpp` (`decide`, `assignPayloadRole`, `scoreGoal`, `actionForGoalEvent`); `team-brain.cpp` (`updateAssignments`, `chooseAttackSite`, `updateSquad`, `objectiveTargetPosition`); `src/npc/npc.cpp`, `src/network/server-gamemode.cpp` | Mode/role scripts define ordered goals, utility, team coordination, CT/T priorities, defend/attack/plant/defuse/payload choices, swarm focus and recovery | Expose authoritative objective/bomb/cart/team state and bounded queries; execute objective interactions and score/state transitions |
| Navigation goal, route choice, path alternatives, commitment, stuck recovery | `src/npc/npc-navigator.cpp` (`update`, `updateCommitment`, backtrack/local-correction helpers); `src/npc/npc.cpp` goal construction and navigation branches; `src/network/server-npcs.cpp` route/target plumbing | Luau chooses destination, route candidate/variation, commitment, replan timing, flank/cover/rejoin strategy and recovery action | Query bounded navmesh/graph paths, reachable links, distances and hazards; execute selected movement through shared movement solver |
| Movement technique and input sequence (rush, bhop, air-strafe, dash/down-dash, slope chain, rocket jump, jump/drop, wall/climb, juke) | `src/npc/npc.cpp`; `src/npc/npc-traversal.cpp` (`npcCanRocketJump`, rocket-weapon selection); `src/npc/npc-navigator.cpp`; `src/npc/npc-behavior-module.cpp` (`decideDash`); `src/npc/npc-state-machine.cpp` | Script selects technique, eligibility, sequence, timing, facing/strafe inputs, interruption and recovery; reusable techniques are libraries composed by each archetype | Report movement facts/ability availability and accept validated movement input/action; shared physics performs acceleration, dash, jump, collision and contact |
| Weapon choice, switch order, reload/cadence policy, attack intent, aim skill, fire permission, grenade/self-launch tactics | `src/npc/npc.cpp` weapon-cycle and attack branches; `src/npc/npc-combat.cpp` (`aimErrorDegrees`, `effectiveAimErrorDegrees`, `tryFire`, `trySelfLaunch`); `npc-behavior-module.cpp` (`decideAttack`, `decideFireGate`, `decideAim`, `decideWeaponChoice`, `decideGrenade`) | Script chooses weapon preference/rotation, when to reload/switch/attack, aim target/skill, firing cadence, grenade/self-launch tactics and risk policy | Validate ownership/ammo/cooldown/weapon legality; execute shared weapon/projectile/contact/damage path and report actual result |
| State transitions, tactical actions, retreat, hold/strafe/random movement | `src/npc/npc-state-machine.cpp`; `npc-behavior-module.cpp` (`decideStateTiming`, `decideActorState`); `src/npc/npc-utility.cpp` | Script owns states, transitions, timers, conditions, action arbitration and behavior memory | Store bounded actor state/blackboard and apply requested action; native lifecycle states (alive/dead/respawning) remain authoritative facts |
| Actor preset and locomotion/archetype behavior (giant, fast shooter, duel rival, flyer, roller, swarm) | `src/npc/npc.cpp` preset/policy gates; `src/npc/npc-behavior.cpp` profile resolution; `src/npc/npc-spawn.cpp` role/loadout application | Luau archetype modules compose reusable perception, objective, combat, locomotion and coordination policies; named preset IDs are stable/content-defined | Resolve actor definition/model/hitbox/physics capabilities and enforce bounds; no per-archetype policy branch |
| What/when/how the NPC speaks or expresses emotion | Existing behavior/profile and actor-chat decision sites; routed contracts are `docs/specs/npc-behavior/actor-chat-and-emotion.md` and `docs/specs/ingame-chat/ingame-chat.md` | Script selects dialogue/emotion/gesture and conditions/timing using the NPC's authored state | Validate/route chat, moderation, audio playback, animation/rendering and replication |
| Deterministic policy numbers and random decisions | `src/npc/npc-behavior.cpp` profile/tier loading and reload; literals/branches across the decision owners above | Live Luau modules own policy numbers, priorities and deterministic rolls; authored presets/config are script data | Provide deterministic per-actor/per-tick RNG primitive, validated config/script loading, revisions and rollback |
| Animation/action presentation choice | NPC action/state branches in `src/npc/npc.cpp` and actor presentation owners | Luau selects semantic action/clip/emote intent | Native animation evaluation, interpolation, IK, pose replication and rendering |
| Decision evidence | `src/npc/npc.cpp`, `src/npc/npc-combat.cpp`, `src/network/server-npcs.cpp`, `src/luau/luau-script-host.cpp` emit facts; existing events include `npc.goal-changed`, `npc.target-changed`, `npc.fire-gate`, `npc.shot`, `npc.movement-metric`, `luau.script.reloaded`, and `luau.npc.behavior` | Luau supplies decision ID, policy ID/version, reason and requested action; its policy explains why | Native emits observed input/state/action/outcome facts. Events must causally join script revision → decision → validated action → visible result |

The compiled behavior provider's current decision entry points include
`decide`, `assignPayloadRole`, `actionForGoalEvent`, `decideGrenade`,
`scoreGoal`, `selectTarget`, `decideAttack`, `decideFireGate`, `decideAim`,
`decideWeaponChoice`, `decideDash`, `decideTargetingPolicy`,
`decideStateTiming`, and `decideActorState` in
`src/npc/npc-behavior-module.cpp`. These are incumbent policy owners to migrate
or dismantle, not the native capability API. Higher-level procedural choices
also exist in `NpcSystem::updateOneNpc` and its helpers in `src/npc/npc.cpp`,
policy portions of `NpcCombat::tryFire` in `src/npc/npc-combat.cpp`,
`scoreUtilityGoal`/`selectUtilityGoal`/`actionForGoal` in
`src/npc/npc-utility.cpp`, the navigation planner and commitment code in
`src/npc/npc-navigator.cpp`, and `TeamBrain` strategy in
`src/npc/team-brain.cpp`. A migration review must follow each call chain until
it reaches a generic host observation or action, and remove policy branches
from the native caller after script-backed proof.

Actor preset references use stable content IDs resolved by the Luau module
registry, not absolute or repo-relative filesystem paths. A Luau archetype is a
composable policy/data package; actor model, hitbox and physical capabilities
remain native actor-definition data. This makes presets portable across project
layout changes and allows giant, fast shooter, duel, flying, rolling and swarm
behaviors to share modules without C++ archetype branches.

The current registered capability inventory is
`config/luau/capabilities.json` (69 entries at the 2026-12-15 source audit).
Its NPC-specific operations are `npc.request_goal`, `npc.clear_goal`,
`npc.set_behavior`, and `npc.set_loadout`. Relevant shared observations include
`world.get_time`, `world.find_actors`, `world.get_aim_point`, `world.raycast`,
`actor.get_state`, `player.input` (human input only), `game.round`,
`game.on_round_phase`, `on_tick`, and `combat.on_hit`. Generic actor actions
include `actor.spawn`, `actor.remove`, `actor.heal`, `actor.apply_damage`,
`actor.grab`, `actor.release`, and `actor.throw`; these are not a general
player-equivalent NPC movement/weapon controller. `player.equip_weapon` and
related player weapon APIs apply to players, not arbitrary NPCs. The scripting
spec also names APIs such as `world.get_actor`, `actor.set_speed_multiplier`,
`actor.play_action`, and `actor.say`; source search found no matching registered
capability in the manifest/host, so those declarations must not be counted as
available until implemented and verified.

Missing for the target are a generic per-tick NPC input/action request; explicit
movement/ability requests (walk, jump, dash, down-dash, air-control, attack
recoil or other allowed impulse technique); NPC weapon equip/attack/reload/aim
requests; bounded route/transition candidate queries with Luau-controlled
selection/replan timing; policy memory and deterministic per-actor random
state; and bounded team/squad messages/state. Physics, collision, navmesh search
mechanics, weapon legality, damage and networking remain native owners. This
inventory is based on source search on 2026-12-15 (roots: `src/npc`,
`src/network/server-npcs.cpp`, `src/luau/luau-script-host.cpp`, and
`config/luau/capabilities.json`). The issue tracks moving each mapped policy
branch to a Luau decision function and the smallest generic host fact/action
surface needed to execute it. Do not describe an NPC as Lua-controlled merely
because a script can assign a preset or request a goal.

Native must not retain fallback policy that silently acts when Luau is absent,
except a clearly reported fail-closed lifecycle/safety path. A script reload
must preserve actor state, apply revised policy at a defined decision boundary,
and roll back to the last valid revision on syntax/schema/runtime failure.
Policy updates are server-authoritative and hot-applied without C++ relink or
NPC respawn. Factual physics/collision/weapon legality is not policy and must
remain in the shared engine path.

Migration is incremental but the final invariant is global: every NPC policy
branch in all modes is Luau-authored, live-editable and revision-identifiable.
The intended reusable content includes a large slow enemy, fast fun Counter-
Strike actors, a high-skill 1v1 opponent, flying and rolling archetypes, and
large coordinated swarms. No mode-, role-, weapon-, or archetype-specific
decision branch is added to C++ during migration.

### R-NPC-GOAL-01 — Script goal arbitration and causal goal outcome (2026-12-19)

Status: draft until live runtime proof.

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | all server NPCs with an authored Luau goal | npc-behavior; `NpcSystem::requestGoal`, `NpcSystem::clearGoal`, `NpcSystem::updateOneNpc` in `src/npc/npc.cpp`; `api_npc_request_goal` in `src/luau/luau-script-host.cpp` | - | 2026-12-19 |

Intent: make the authored-goal path provable end to end for the first
navigation slice before broader policy ownership is migrated. Issue
`issue-b3d7a9a0efb8`; checklist
`docs/handoffs/2026-12-19-npc-luau-execution-plan.md` phases 2-3.

Arbitration (one point, `NpcSystem::updateOneNpc` before `navigator.update`):

1. A mode-owned objective (`NpcMovementContext::hasGoalOverride`) stays
   authoritative when explicitly set. While it overrides an active script
   decision, native emits exactly one `npc.goal.outcome` with
   `outcome="preempted"`, `reason="mode_goal_override"`, so the replacement is
   never silent. The script decision stays pending until it later resolves,
   is superseded or is cleared.
2. Otherwise an active script goal wins over the native goal mapping
   (`makeNavGoal`). The script goal is bounded by `duration_seconds` in
   `(0, 600]`; there is no unbounded or infinite authored goal.
3. Otherwise the native mapping decides, as before.

Decision identity and outcome edges (no per-tick events):

| Event | When | Required fields | Proves |
|---|---|---|---|
| `luau.world.npc_goal` | one row per accepted actor goal request | `world_id`, `script_id`, `source_hash`, `actor`, `decision_id`, `accepted=true`, `count`, `kind`, `ticks`, `x`,`y`,`z`, `tolerance`, `tick`, `since_reload_ms` (first effect) | the active script revision requested this actor goal |
| `luau.world.npc_goal.rejected` | malformed request, unknown/non-living actor, or unauthorized call | `script_id`, `source_hash`, `accepted=false`, `actor`, `decision_id` when allocated, `reason_code`, `tick` | invalid requests are visible and have no effect |
| `npc.goal-changed` | goal kind, target actor, source, decision or position (0.01 m) changed | `actor`, `goal_kind`, `goal_source` (`script`/`mode`/`native`), `goal_decision`, `goal_script_hash`, `goal_pos`, `goal_tolerance`, `pos`, `state` | the accepted goal reached native arbitration |
| `npc.goal.outcome` | one row per accepted script decision | `actor`, `decision_id`, `script_id`, `source_hash`, `outcome`, `reason`, `goal_kind`, `goal_pos`, `pos`, `distance_units`, `goal_tolerance` | the goal reached (`reached`), its bounded lifetime ended (`expired`), a newer goal replaced it (`superseded`), the script cleared it (`cleared`), or a mode override preempted it (`preempted`) |

Arrival semantics: `reached` is reported once per decision when the shared 3D
arrival test succeeds. The authored goal then stays committed and holds the
destination until its bounded `duration_seconds` elapses, a newer goal
replaces it, `npc.clear_goal` removes it, or a mode override preempts it. The
policy therefore observes its own arrival from actor state and stops renewing;
native chase movement must not take the actor away in the gap after arrival.

Numbers: `reached` uses the one shared `npcArrivedAtGoal3D` test (planar
`<= goal.tolerance`, vertical `<= goalArrivalVerticalM`);
`duration_seconds` defaults to 5 and is rejected outside `(0, 600]`;
`tolerance` and `desired_distance` must be finite and non-negative; goal
positions must be finite; `decision_id` is unique per accepted actor request
within a process. Unknown actor ids are rejected, never silently ignored.

Good events: `luau.script.loaded`/`luau.script.reloaded` (old/new hash, tick)
then `luau.world.npc_goal` with the new `source_hash` and a `decision_id`, then
`npc.goal-changed` with the same `goal_decision`/`goal_script_hash`, then
`npc.goal.outcome` `reached` with actual position inside tolerance. Optional
script-authored `label` text is copied from the accepted request into
`luau.world.npc_goal` and `npc.goal-changed` so role/intent joins remain
observable without a mode-specific event.
Bad events: a decision is used after its hash was rejected, an unknown actor
request has no `luau.world.npc_goal.rejected`, a mode override replaces a
script goal with no `preempted` outcome, a script decision emits two outcomes,
or accepted requests produce per-tick goal events.

Script-owned arbitration: an active accepted script goal also owns the actor's
mode-level navigation/role policy. The native Payload role, guard, Return and
home-press paths and analogous mode goal overrides must not choose or alter the
owned actor's destination. The first transition to owned and the release back
to native policy emit edge events (`npc.policy-owned` / `npc.policy-released`)
with actor, source_hash and decision_id. A mode override that cannot run for an
owned actor is recorded as `npc.policy-owned` evidence instead of silently
competing. Modes without a script-owned actor keep their existing policy.

Falsifier: a live edit to the script changes the accepted goal/decision and the
following native goal change and reached outcome for the same living NPC
without a rebuild or respawn; a rejected/malformed edit leaves the prior
`source_hash` continuing; a deliberate wrong-goal script mutation fails the
goal-reached assertion.

### R-NPC-MOVE-01 — Script movement input owns the shared movement kernel (2026-12-20)

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | all server NPCs with an active authored movement input | npc-behavior; `npcSetScriptMoveInput`/`npcClearScriptMoveInput` and `NpcSystem::updateOneNpc` in `src/npc/npc.cpp`; `api_npc_set_move_input` in `src/luau/luau-script-host.cpp` | - | 2026-12-20 |

Intent: a server Luau script can attach raw generic movement input to one
living NPC without depending on any behavior profile or preset, edit that
script while the NPC lives, and change its movement without rebuilding or
respawning. Issue `issue-b3d7a9a0efb8`; movement slice requested 2026-12-20.

Authority: `npc.set_move_input(actor_id, input)` and
`npc.clear_move_input(actor_id)` (server-only, registered in
`config/luau/capabilities.json`). While an input decision is active, the script
input owns the shared movement kernel input for that actor: native state
machine, behavior module, navigator, traversal, situational dash, recovery,
air strafe and facing policies do not choose movement, and `NpcBrain::decide`,
`ActorIntentAdapter` and behavior presets are not consulted. Shared native
physics, collision, ground/air motion, jump/dash/down-dash legality, damage and
contact remain authoritative and execute unchanged.

Input contract:

- `x`, `y`: world-planar wish direction; must be finite; length > 1 is
  normalized to unit, length <= 0.0005 is zero (`stop`).
- `jump`: held jump (`jumpHeld`; first active tick is a press edge).
- `dash`, `down_dash`: edge-triggered once per decision (held true does not
  re-press). `sprint`, `crouch`: held flags.
- `duration_seconds` in `(0, 30]`, default 2.0; `ticks = round(seconds*60)`.
  A newer call replaces the active decision.
- Unknown/non-living actor ids, non-table input, non-finite direction and
  invalid duration are rejected and change nothing.
- `npc.clear_move_input` removes the active input; native movement policy
  resumes next tick.

| Event | When | Required fields | Proves |
|---|---|---|---|
| `luau.world.npc_move_input` | one row per accepted actor call | `world_id`, `script_id`, `source_hash`, `actor`, `decision_id`, `accepted=true`, `count`, `x`, `y`, `jump`, `dash`, `down_dash`, `sprint`, `crouch`, `duration_seconds`, `ticks`, `tick`, `since_reload_ms` (first effect) | the active script revision requested this movement input |
| `luau.world.npc_move_input.rejected` | malformed request or unknown/non-living actor | `script_id`, `source_hash`, `actor`, `decision_id` when allocated, `accepted=false`, `reason_code`, `tick` | rejection is visible and has no effect |
| `npc.move-input.applied` | first native tick a decision is applied | `actor`, `decision_id`, `script_id`, `source_hash`, `x`, `y`, `jump`, `dash`, `down_dash`, `sprint`, `crouch`, `ticks_remaining`, `pos`, `velocity`, `on_ground`, `tick` | the accepted input reached the shared movement execution boundary |
| `npc.move-input.outcome` | one row per accepted decision | `actor`, `decision_id`, `script_id`, `source_hash`, `outcome` (`replaced`/`expired`/`cleared`), `reason`, `applied`, `applied_ticks`, `first_applied_tick`, `path_distance_units`, `net_displacement_units`, `net_displacement`, `start_pos`, `end_pos`, `x`, `y`, `jump`, `dash`, `down_dash`, `sprint`, `crouch`, `tick` | actual movement executed under that decision and why it ended |
| `luau.world.npc_move_input_cleared` | clear call | `count` | clear request recorded |

Good events: `luau.script.loaded`/`reloaded` (hash, old/new) then accepted
`luau.world.npc_move_input` decision_id, then `npc.move-input.applied` with the
same `decision_id`/actor/source_hash, then `npc.movement-decision`/
`npc.move-input.outcome` displacement consistent with `x`/`y`. A live edit
changes the movement direction for the same living actor (no respawn) with a
new decision_id; a rejected edit leaves the prior hash running.
Bad events: native movement input chosen while script input is active (missing
applied row for the decision), input applied after expiry/clear, a rejected
hash used, actor respawn or id change across the proof, displacement opposite to
the requested direction, or per-tick input events.

Falsifier: editing a live NPC movement script during play changes the direction
of its actual displacement under the same actor id without a rebuild or
respawn; an invalid edit keeps the prior revision moving; a deliberate
wrong-policy mutation (zero movement) fails the displacement assertion and the
restored script passes.

## Live numeric tuning and decision ownership (2026-12-13)

> **NPC decision logic and character behavior live in Luau. The native C++ base
> supplies validated capabilities and executes the selected action.**

This is the target for all NPC behavior in all modes, not only newly authored
modes. Luau modules own NPC behavior code and behavior-specific values.
`config/movement/*.json` owns shared physical movement mechanics only. Legacy
NPC profile/difficulty JSON is a migration source, not the final policy owner.
Luau owns eligibility, ordering, arbitration, sequencing, conditions, state
transitions, tuning and action selection. Chat and transient tuning are not
sources of truth; the active script revision and authored Luau data are.
The preceding 2026-12-03 C++ decision-logic rule and the limited migration
scope introduced by the 2026-12-13 Random Weapon TDM work are superseded by this
user decision. Existing C++ policies are migration gaps, not the desired
architecture.

Definitions:

- **Decision logic** is eligibility, ordering, arbitration, sequencing,
  conditions, state transitions, failure handling, and event emission.
- **A number** is any chance, cooldown, duration, distance, height, speed,
  angle, weight, tick count, health floor, ammo floor, tolerance, search radius,
  hold time, or multiplier used by a decision.
- **Structural values** allowed in C++ are `0`, `1`, array bounds, loop
  indices, math constants such as `pi`/`pi/2`, deterministic RNG normalization
  constants, and exact sentinel checks. These are not tuning values.

### Ownership

| Data | Owner |
|---|---|
| NPC behavior numbers, skill tiers, priorities, chances, cooldowns, ranges and technique parameters | The live Luau behavior/archetype module and its Luau-authored data |
| Legacy profile and difficulty values during migration | `config/behavior-profiles.json` and `config/npc-difficulty.json`, imported only for compatibility until each policy slice moves |
| Physical movement values (dash impulse, air acceleration, gravity, speed caps, friction) | `config/movement/*.json` |
| NPC decision logic and behavior policy | Server Luau script selected by the role/world/mode |
| Capability checks and authoritative action execution | Native C++ base and existing movement, weapon, contact, damage, and networking owners |
| Physical execution, collision, authoritative validation, fixed 60 Hz tick | host |

NPC behavior code and behavior-specific values live in live-editable Luau
modules/data. Do not add a parallel JSON policy system or a mode-specific C++
behavior branch. Existing `config/behavior-profiles.json` and
`config/npc-difficulty.json` are migration inputs and are retired from the
active policy path as equivalent Luau data is proved. `config/movement/*.json`
continues to own shared physical movement mechanics; NPC Luau reads physical
facts/capabilities through the native API and does not redefine the physics.

### Luau migration and legacy profile compatibility

All NPC policies and behavior parameters use the selected server Luau module
as the source of truth. Archetypes compose shared Luau policy modules and
Luau-authored parameter tables. Existing behavior profiles and difficulty
values are imported as migration inputs only; once a slice moves, the live
Luau module owns its resolved values and native C++ cannot make a competing
decision from legacy configuration. Both script and data revisions are
observable so each choice can be reproduced. The Random Weapon
TDM contract (`docs/specs/gamemodes/npc-random-weapon-tdm.md`,
`issue-2b0780a4d20c`) is one application: Luau chooses weapon and hold time;
C++ validates equip/fire and executes the weapon action.

### Precedence and live reload

1. explicit value in the active behavior profile;
2. explicit value in the mode/role profile;
3. `skill_tiers.<tier>` default;
4. `config/npc-difficulty.json` global fallback;
5. shared movement config for physical values only.

The resolved values are cached on the actor and refreshed when the owning
config revision changes. A valid edit applies on the next decision tick without
a rebuild or NPC respawn. An action already in progress keeps its starting
values until it ends or is interrupted, matching the existing melee-profile
rule in `docs/specs/gamemodes/supersmashbrosmelee.md`.

If the config is missing or invalid, the process keeps the last valid values and
emits a degraded-mode event naming the file and field. It does not silently fall
back to a different gameplay behavior.

### Technique arbitration

Movement-technique selection is Luau decision logic:

- the native host supplies bounded facts: grounded/airborne, ability
  availability, route, hazard, stuck and target state, slope normal, health,
  ammo, and cooldowns;
- the selected Luau policy chooses at most one optional technique per decision
  window from the eligible set using the actor's deterministic `(actorId,
  tick)` roll and the configured profile values;
- required traversal (a gap dash, climb jump, or rocket step needed to reach the
  goal) is identified in the facts and takes precedence in Luau policy;
- Luau requests the chosen technique through the generic action capability;
  C++ validates and applies it through the existing shared movement and
  collision path.

Existing host-side bhop, slope, air-strafe, rocket-jump, and other decision
branches are migration gaps. They are not additional policy owners. Every
behavior change must move its choice into the relevant Luau script and extend
the existing bounded decision/action evidence, not add another host branch.

### Enforcement

`devscripts/check-npc-tuning-literals.py` scans the NPC decision files
(`npc.cpp`, `npc-traversal.cpp`, `npc-combat.cpp`, `npc-utility.cpp`,
`npc-behavior.cpp`, `npc-behavior-module.cpp`, `npc-navigator.cpp`) for
gameplay numeric literals. New literals fail the check unless the file records a
structural/math exemption. The failure names the config field that should own
the value. This gate is what keeps the rule true over time.

## Demonstration-driven movement skills (2026-12-15)

### R-NPC-DEMO-01 — Demonstrations teach reusable dynamic skills

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | NPC movement in every mode | npc-behavior; replay recording; server Luau policy | - | 2026-12-15 |

A human movement recording is a versioned, fixed-tick demonstration of inputs,
state and outcomes. It supplies evidence for authoring and validating reusable
skills; it is not by itself an automatic learning result or a list of absolute
positions that an NPC blindly replays. Any action available to a human through
the shared movement/combat system is available to Luau NPC policy through
generic validated requests, subject to the same physics and gameplay legality.
NPCs MUST use the current
world, current goal, route candidates, actor capabilities and movement state to
choose an action. They MUST adapt when the start pose, target, geometry, contact,
velocity, cooldown, or other actor differs from the demonstration.

A movement demonstration preserves, on the same simulation tick timeline:
the actor's input (forward/back/left/right/jump/dash/down-dash/attack and view
orientation), position/orientation/linear and angular velocity, grounded or
airborne state, contact surface/normal, ability and weapon state, nearby actor
and target context, current objective, and resulting movement/combat/world
events. It identifies the game/content/config revision and random seed. A
creator may mark maneuver boundaries and intent (for example “gain height to
reach upper ledge” or “preserve speed through the turn”); unlabeled segments
remain usable for replay and measurement, not silently treated as a semantic
skill.

The authored behavior composes a demonstrated skill from its context and
outcome, then conditions it at runtime:

1. Luau selects an objective and destination, then requests bounded reachable
   route/transition candidates from the native navigation mechanism.
2. Luau compares current movement state and the skill's preconditions with
   those candidates, then chooses a skill sequence and produces player-equivalent
   per-tick inputs/actions.
3. Native shared physics, collision, weapons and contact execute those inputs
   and return actual observations. They do not choose the NPC's next skill.
4. Luau checks progress against the live goal and continues, interrupts,
   recovers or selects a different route/skill. The policy does not force a
   demonstrated action when current geometry or state makes it invalid.

Record representative maneuvers such as rocket jump, bunny hop, air-strafe
(including forward input with view rotation), slope dash/down-dash, momentum
capture from actor contact, and weapon recoil used to change trajectory. Include
different approach directions, initial velocities, floor heights, target
locations and interruption conditions so skill conditions can be separated
from memorized coordinates. Exact replay remains the regression/reference trace;
dynamic navigation and feedback control are evaluated against the same intent
from changed starts/goals and available alternate routes.

The authoring flow turns a recording into a candidate Luau policy: segment the
trace, label intent and preconditions, identify state variables and reusable
input/action sequences, author a parameterized skill, then run it against the
recorded trace and altered starts/goals. A recording alone never writes or
activates executable behavior. Generation/assistance may propose Luau code, but
the candidate must pass the script validation and runtime proof contract before
it becomes the active policy.

Numbers: capture and align inputs/state at the authoritative 60 Hz simulation
tick. Each reusable maneuver has at least 3 demonstrations with different
initial movement states and at least 2 start/goal contexts; where the map has
alternatives, the dynamic policy is observed on at least 2 reachable routes.
Each run's movement target (speed, arrival tolerance, or time budget) is
authored by its Luau archetype/mode profile, and every request/result is
associated with the exact script revision and tick.

Good evidence reuses the existing `luau.script.reloaded`,
`npc.movement-decision`, `npc.goal-changed`, `npc.nav.result`, and
`npc.movement-metric` streams, joined by actor/tick and a stable decision ID:
the active Luau revision chooses a skill and route; the native movement owner
accepts or rejects the requested input/action with a reason; observed movement
produces progress toward the live goal. Bad evidence includes a skill request
whose preconditions are false, native-policy fallback after script reload,
repeating a recorded input/position sequence despite a changed world/goal,
unreported rejected actions, route oscillation, or no-progress recovery loops.
The numeric target comes from the selected Luau archetype/mode policy and the
shared physical movement config, not hidden NPC C++ thresholds.

## Objective behavior: movement objective vs combat target (2026-12-06)

Status: active target contract. Applies: objective modes, with payload-specific
rules. Owner: npc-behavior. Supersedes the payload role/travel text in the
2026-11-08 "Payload hot behavior boundary" note and the payload exception to
section 15. Implementation and runtime proof are tracked by
`issue-676d43d88c5a`; the navigation spine and fastest rejoin are tracked by
`issue-a2f28921218c`; hot-reloadability of the decision logic is tracked by
`issue-02c435ab3913`.

First slice: the behavior logic lives in compiled C++ (`src/npc/npc.cpp`,
`src/network/server-gamemode.cpp`). The numeric thresholds reuse the existing
hot-reloaded navigation tuning (`goal_arrival_vertical_m`,
`vertical_step_search_radius_m`, `plan_radius_m`); the dedicated payload keys
are a follow-up and the code is not hot-reloadable yet. Do not claim a live
policy edit until `issue-02c435ab3913` proves it.

The movement objective and the combat target are separate decisions. An NPC
MUST NOT change its movement objective because an enemy is visible, remembered,
or selected as squad focus. In an objective mode, the objective commitment wins;
combat may choose who to aim at and when to fire, but it does not choose where to
walk.

### R-NPC-OBJECTIVE-01 - Movement objective outranks focus travel

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | objective modes | npc-behavior; `src/npc/npc.cpp`, `src/npc/npc-behavior-module.cpp` | - | 2026-12-06 |

Squad focus MAY be the shared aim target. In an objective mode it MUST NOT be
the shared travel target. An NPC may move toward a focus actor only when that
actor is inside the objective's local combat volume (R-PAYLOAD-NPC-02).
Otherwise the NPC keeps its objective movement target.

Numbers: `proposed: focus_travel_allowed` (`config/behavior-profiles.json`;
false in objective modes).

Good events: `npc.utility-decision` with an objective goal and
`npc.target-changed` for an aim target inside the objective volume.
Bad events: `npc.target-changed` with a target outside the objective volume while
`npc.utility-decision` shows `FocusTarget` or `KillTarget` as the movement goal.
Falsifier: a pinned run shows an NPC walking more than the engage leash away from
the objective to reach a focus target.

### R-PAYLOAD-NPC-01 - Cart is home

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | payload | npc-behavior; `src/npc/npc.cpp`, `src/network/server-gamemode.cpp` | 2026-11-08 payload role text | 2026-12-06 |

Every living payload NPC's home target is the cart's current position. The NPC
MUST seek it continuously with a configurable epsilon and MUST NOT treat the
exact centre as reached. Normal movement and collision resolve the crowd; do not
add a special press force, ring slot, or second crowd system. The cart is the
destination, not an obstacle to route around: when the cart blocks the final
segment, the NPC keeps the seek direction instead of turning away.

Numbers: `proposed: cart_seek_epsilon_m`, `proposed: cart_contact_slop_m`
(`config/gamemodes/payload.json`).

Good events: `payload.npc-home` with `in_volume=true` or `contact=cart|actor`.
Bad events: `payload.npc-home` with `goal=KillTarget` while `in_volume=false`;
`npc.stuck-episode` while `in_volume=false`; no contact for a full window while
alive and inside the cart area.
Falsifier: an NPC parked under the cart for more than 5 s with no contact or
return event.

### R-PAYLOAD-NPC-02 - Combat is local to the cart

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | payload | npc-behavior; `src/npc/npc-behavior-module.cpp`, `src/npc/npc.cpp` | 2026-11-08 visible-enemy priority | 2026-12-06 |

An NPC may engage a target only when the target is within the cart engage leash
in X/Y, within the same height band as the cart floor, and has line of sight.
Visible, remembered, and focus targets obey the same test. While engaged, the
movement home target stays the cart; the NPC may aim, fire, and strafe inside the
volume but MUST NOT chase outside it. If the NPC's own feet are outside the
height band, it MUST NOT engage; it returns first.

Numbers: `proposed: engage_leash_m`, `proposed: cart_level_band_m`,
`proposed: los_grace_s` (`config/gamemodes/payload.json`).

Good events: `payload.npc-engage-denied` with reason
`off_level|out_of_leash|no_los`; `payload.npc-home` with `in_volume=true`.
Bad events: `npc.utility-decision` with `KillTarget`/`FocusTarget` while the NPC
or target is outside the band/leash; `npc.shot` from outside the volume at an
off-level target.
Falsifier: a target 50 m below the cart is engaged while the NPC is on the cart.

### R-PAYLOAD-NPC-03 - Return mode for off-level NPCs

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | payload | npc-behavior + navigation; `src/npc/npc-navigator.cpp`, `src/network/server-gamemode.cpp` | - | 2026-12-06 |

If an NPC is not on the cart level or outside the cart volume, it enters Return:
it MUST NOT engage, it seeks the cart, follows the authored route/terrain, and
uses the existing movement techniques (dash, bhop, air strafe, slope launch,
down-dash, jump, dash-jump, rocket jump, ledge/actor bounce) to reach a
rendezvous with the moving cart as fast as possible. It resumes combat only when
back inside the volume. The route is the vertical spine on payload: project onto
the route, choose the nearest same-level entry, and advance toward a rendezvous
ahead of the cart, not the cart's current point from below. Return MUST NOT
teleport, respawn, or redeploy the actor at the cart; NPCs always start from
their map spawn and run back. Long spawn-to-cart runs are accepted.

Numbers: `proposed: return_lookahead_m`, `proposed: return_replan_s`;
technique chances in `config/behavior-profiles.json` and
`config/gamemodes/payload.json`.

Good events: `payload.npc-return` at start/end with route entry, rendezvous, ETA,
and techniques; `npc.nav.result` with a complete route or bounded climb/drop
chain whose endpoint is on the goal level.
Bad events: `npc.nav.level-mismatch` sustained without a return event; an NPC
stationary under the cart; a `KillTarget` goal while in Return.
Falsifier: an off-level NPC has a complete route to the cart and does not use it.

### R-PAYLOAD-NPC-04 - All defenders contest

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | payload | npc-behavior; `src/network/server-gamemode.cpp` | 2026-12-04 defender guard-plan split | 2026-12-06 |

All living defenders use the same cart home target. There is no separate path
guard role, no outside holding ring, and no "real target releases the hold" rule
in payload. The cart remains the home target when an enemy is visible.

Numbers: `proposed: defender_guard_slots` = 0
(`config/gamemodes/payload.json`).

Good events: `payload.npc-home` for every living defender with the cart as
target.
Bad events: `npc.payload-role` assigning a defender to a non-cart guard anchor; a
defender holding a path anchor while the cart is contested.
Falsifier: a pinned run has a defender parked at a path anchor instead of the
cart.

### R-PAYLOAD-NPC-05 - Arrival is 3D

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | payload | payload + navigation; `src/gamemode/payload-runtime.cpp`, `src/npc/npc-navigator.cpp` | - | 2026-12-06 |

An NPC is at the cart only when its X/Y is inside the cart interaction area and
its feet are within the height band of the cart floor, or it is on the cart top.
Being under the cart is not arrival. Planar tolerance alone MUST NOT complete a
payload objective goal. If the cart floats, the nearest reachable cart surface
owns the height, not the floor under it.

Numbers: `techniques.navigation.goal_arrival_vertical_m`,
`techniques.navigation.level_mismatch_m` (`config/npc-difficulty.json`);
`proposed: cart_level_band_m`, `proposed: cart_top_band_m`
(`config/gamemodes/payload.json`).

Good events: `payload.npc-home` with `in_volume=true` and `level_delta` inside
the band; `npc.nav.goal-reached` with vertical delta inside the band.
Bad events: `npc.nav.goal-reached` or `replan_reason="finished"` with vertical
delta above the band; `payload.npc-home` `in_volume=true` while under the cart.
Falsifier: an NPC directly below the cart is counted as at the cart.

### Superseded text

The 2026-11-08 "Payload hot behavior boundary" note is history. Its visible-enemy
priority, inside-hull ring, and defender split are replaced by R-PAYLOAD-NPC-01
through R-PAYLOAD-NPC-05.

## 1. Goals

NPCs should be able to sustain a visible firefight by firing the weapons in
their loadout, changing weapons promptly when a firing segment is exhausted,
and selecting varied movement techniques from an authored repertoire. These
behaviors are profile choices: a designer can opt an NPC role or game mode
into them without changing every NPC globally.

NPCs use the same weapon definitions, ammunition, cooldowns, movement abilities,
collision, and fixed-tick actor execution rules as players. A behavior profile
chooses when and how to request an action; it does not grant extra shots,
invent ammunition, bypass cooldowns, or bypass movement ability availability.

The default high-skill combat profile is elite. Elite competence means strong
target selection, team coordination, weapon choice, and context-aware movement;
it does not mean guaranteed hits, extra ammunition, or bypassed weapon and
movement rules. Lower difficulty profiles reduce these decision skills through
their profile settings. Debug options that force hits are not valid for normal
gameplay profiles.

### Elite enemy knowledge

An explicitly selected elite profile may know the exact current positions of
all living enemies, including through walls, and may share that information
with its team. This is an intentional high-difficulty advantage. It grants
target and route knowledge only: NPCs still need legal line of sight to aim and
fire, and they must use ordinary navigation and collision to reach a target.
Knowledge does not reveal future movement or inputs. Profiles below elite use
their configured perception and team-shared reports instead.

## 2. Sustained-fire weapon rotation

A selectable combat profile may request a sustained-fire cycle over the
weapons available in that NPC's resolved loadout.

The default elite weapon policy is varied and difficult to predict. At a new
combat cycle, choose a usable starting weapon from the resolved loadout using
the NPC's deterministic per-actor random stream; do not always begin with the
same weapon in the same order. For each visit, choose a bounded firing segment
from profile-authored minimum and maximum values. For magazine weapons, the
segment may use a random portion of the usable magazine or the whole magazine,
but can never exceed available ammunition. For melee or other weapons without
a magazine, define the visit by a bounded accepted-action count or duration.
Selection may weight choices by range, role, and current tactical value, while
retaining enough variation that equally valid encounters do not always produce
the same sequence. A profile may still explicitly request a fixed cycle when
that is the intended behavior.

The cycle must:

1. Fire the current weapon at its configured attack cadence while the NPC has a
   valid target and the weapon can legally fire.
2. Track shots fired during the current visit to each weapon. A profile may
   specify a shot count for a visit; absent an override, the weapon's usable
   magazine is the visit length.
3. After the revolver visit reaches six accepted shots, treat it as empty for
   this cycle and request the next available weapon on the next 60 Hz
   simulation tick. If the revolver's actual configured magazine is smaller,
   its real ammunition still governs and the NPC must not create extra rounds.
4. Allow a profile to set the shotgun visit to two accepted trigger shots.
   Each trigger shot uses the normal shotgun definition, including its pellet
   pattern, ammo cost, and cooldown. The two-shot count means two attacks, not
   two pellets.
5. Continue through other configured and usable loadout weapons, then begin
   another visit only when at least one weapon can legally fire. Skip weapons
   that are unavailable, empty without reserve, disallowed by the role or mode,
   or otherwise unusable.
6. Preserve each weapon's own fire cooldown, reload rules, authoritative ammo,
   and normal attack validation. Cycling must not reset cooldowns merely
   because another weapon was equipped.
7. Keep the cycle moving when a visit is exhausted: do not wait for an empty
   weapon to reload if another usable weapon is available. Weapon selection
   may still pause or change when there is no valid target, an attack is
   blocked, or the NPC is interrupted by a higher-priority state.

For the requested revolver/shotgun example, the intended order is six accepted
revolver attacks, switch on the following fixed tick, two accepted shotgun
attacks at the shotgun's normal cadence, then continue to other available
weapons. Switching is prompt; firing remains cooldown-limited.

Weapon-cycle policy and per-visit counts belong in an NPC behavior profile (or
an explicitly selected combat sub-profile). They do not belong in a global
weapon definition because other actors and profiles may use the same weapon
with different tactics. Resolved role/mode loadout remains the authority for
which weapons exist.

Randomness must remain reproducible: the same NPC seed, loadout, profile, and
combat events produce the same selection sequence. Every shot still respects
the weapon's configured cadence, any profile minimum interval, ammunition,
reload, and attack validation. Aim error and reaction delay remain effective;
normal elite play must not use a force-hit override. In particular, a revolver
must not empty its magazine at a cadence faster than its legal weapon interval
and profile floor, and one burst must leave the player a reasonable opportunity
to react. Balance that opportunity through the existing difficulty and weapon
timing owners, not by changing revolver ammunition or hit validation globally.

## 3. Luau-authored movement technique repertoire

NPCs select and sequence movement techniques in the active server Luau policy.
Profiles and archetype modules provide editable numbers and behavior; they do
not dispatch into a C++ policy procedure. A technique uses shared actor facts
and calls the generic native action surface. Native movement and collision
remain the shared execution system.

Each technique should be able to state:

- a stable move ID and human-readable purpose;
- selection weight and eligibility conditions, such as grounded/airborne,
  visible target, distance, available abilities, movement preset, or clear
  landing space;
- an ordered action sequence using existing movement inputs (forward,
  backward, strafe, jump, dash, down-dash, and facing/aim direction);
- waits or event conditions, including fixed-tick delays and contact/landing;
- repetition limits and completion conditions;
- interruption conditions, so danger, target loss, death, or an invalid path
  can cancel the move and return control to the normal actor behavior.
- whether the move is intended for travel, combat, recovery, or reaching an
  authored navigation point, so unrelated actions do not compete for control.

Selection may be randomized among eligible moves using the NPC's deterministic
per-actor random stream. Randomness selects an authored, context-valid
technique; it must not produce unbounded random key noise or bypass movement
rules. Geometry and current ability availability are checked before a move
starts and while it runs.

The reusable Luau technique library should include these examples. Each is a
script-authored sequence over shared actor facts; editable profile data supplies
its parameters:

### Contact-triggered down-dash and forward-dash chain

When enabled and the NPC has the necessary abilities, request a down-dash.
After the NPC touches the ground or another contact that restores abilities,
wait one fixed simulation tick, request a forward dash, then request another
down-dash. Repeat after the next valid contact. Contact, collision, and the
shared ability-reset rules remain authoritative; if an ability is unavailable,
the move waits for its stated event or cancels rather than fabricating a
reset.

### Rapid dash burst

An eligible move may request up to five quick dashes. Each request still
requires dash availability under the shared movement rules. Contact may
replenish the ability between requests. If the required reset does not occur,
the move must stop or wait according to its authored condition.

### Bunny hop

An eligible move repeatedly requests jump at landing or uses held jump only
where the active movement preset's auto-bhop behavior permits it. It does not
add a separate NPC-only jump rule.

### Air strafe

While airborne, the move changes camera/facing-relative directional input to
steer under the selected movement preset's air-control rules. The movement
specification owns the physics and grounded-versus-airborne distinction.

### Airborne point approach

When an authored navigation or tactical point is within the profile's
configured reach and has a clear, physically reachable landing area, an NPC
may jump or remain airborne and air-strafe toward it. The point is a destination
for navigation, not a command to teleport or freeze in midair. On arrival, the
NPC transitions to the point's authored action, such as holding position,
defending, or resuming its team objective. If the point is blocked, unreachable,
or no longer useful, the NPC cancels the move and returns to navigation or
combat behavior.

### Slope contact dash chain

An eligible profile may use a repeated dash technique while traversing a
downward-facing slope. On a valid downward-slope contact, request down-dash;
on the next fixed tick, request forward dash only if the shared movement state
reports dash available and the resulting motion is still advancing along the
route. Repeat after the next qualifying slope contact. Continue only while the
NPC remains on the downhill route, abilities are available, and measured
progress remains positive. Do not down-dash into an uphill-facing surface or
repeat a sequence that redirects the NPC backward, loses progress, leaves the
slope, or conflicts with a higher-priority combat, hazard, or recovery action.
Use ordinary dash where it advances over an uphill or neutral slope. Ability
resets and contact eligibility come from shared movement rules; the NPC must
never fabricate a reset or assume every wall touch restores an ability.

### Rocket jump and vertical gain

An eligible profile may gain height it cannot reach with a jump or dash-jump by
rocket-jumping. The launch is the shared self-impulse path: the actor fires its
own rocket-family weapon at the ground, and the normal projectile, explosion,
self-damage, and knockback owners apply the result. The NPC never teleports and
never receives free vertical velocity.

Required behavior:

- The required case is a goal that needs more rise than a standing jump plus
  dash-jump can reach, or an authored route that explicitly needs a rocket
  launch. An eligible profile may also use a configured optional rocket jump as
  a first-class movement choice; it is not only a recovery fallback.
- Health floor and cooldown are mandatory. They are configured in
  `techniques.rocket_jump.min_health` and
  `techniques.rocket_jump.cooldown_seconds`; the starting default is 45 HP and
  3 s. `ultra_elite` raises the floor to 65 HP so an optional launch does not
  trade a likely death for a traversal.
- A profile with a non-zero optional chance must have a rocket-family weapon in
  its role loadout with ammo. The elite TDM role uses
  `config/weaponsets.json` `elite_arsenal`; an empty or non-rocket loadout makes
  the move unreachable by design, not a silent code fallback.
- The launcher is equipped for the launch tick even when the actor's combat
  weapon is different; the shared projectile/explosion/self-damage path applies
  the result. Do not gate the technique on the currently equipped weapon.
- The launch may cancel that tick's normal attack, but only that tick. The actor
  re-selects its combat weapon and resumes fire as soon as the cooldown allows.
- A failed clearance or a blocked route cancels the move and returns the actor
  to navigation or combat.

Events and acceptance:

- `npc.rocket-jump` per launch with actor, team, weapon, aim, origin, hp, ammo.
- Acceptance: a profile that needs a high route reaches it without a stall, and
  a profile that does not need height never rocket-jumps in the same scenario.

### Anticipatory wall avoidance

NPCs must use their existing route corridor and bounded look-ahead geometry to
steer around walls before contact. A visible obstacle that blocks the next
route segment causes the navigator to select a legal open direction or request
a route update. The NPC must not keep selecting a blocked direction, grind into
the wall, or oscillate between sides. If no legal route exists, report the
blocked or unreachable goal and choose a valid recovery or alternate objective
instead of repeatedly pushing into geometry. Wall probes and candidate
geometry must reuse the existing spatial query path and avoid per-tick heap
allocations.

### Forward-only facing sweep

The move holds forward while turning the NPC's facing/aim direction. Since
forward is horizontal camera/facing-relative input, turning changes the
world-space direction represented by forward. The move may define its turn
direction, rate, duration, and termination condition in actor-relative terms;
it must not store map-specific world coordinates.

## 4. Authoring and selection boundary

The active server Luau module selects the behavior profile/archetype and owns
combat-cycle settings, technique eligibility/weight/chance/cooldown/sequence,
and interruption. Shared native owners execute legal actions, weapon statistics,
movement presets/physics, contact, and collision. Behavior-specific values and
sequences are authored in Luau modules/data; legacy JSON values are imported
only while their policy slice is being migrated. The technique repertoire is
composable script code, not a collection of C++ NPC procedures.

High-level profile names should hide confusing low-level combinations. A
designer should be able to select an elite, standard, or beginner behavior and
get a coherent bundle of target knowledge, combat decision quality, weapon
variation, and eligible movement techniques. Individual fields remain
available for deliberate tuning, but a designer must not need to coordinate
unrelated global fallback settings to obtain the named behavior.

The implementation of this rule is the `skill_tiers` and technique fields in
`config/behavior-profiles.json`, with `config/npc-difficulty.json` as the global
fallback. See the live numeric tuning section above.

## 5. Acceptance scenarios

### High-challenge combat profile

Profiles should support a deliberately high-challenge opponent that wins
through accurate decisions, movement, defensive timing, and legal weapon use,
not through extra ammunition, hidden health, or hitbox advantages. Calibrate
the requested benchmark (a strong player struggling to land five hits while
the NPC can score around twenty kills in a comparable session) through
repeatable playtests; this is an aspiration, not a locked balance target.
Record player skill assumptions, mode, map, duration, kills, confirmed hits,
weapon use, and movement profile before adjusting difficulty.

### Actor-to-actor collision scope

**Desired behavior:** players, NPCs, and monsters are all actors. There is no
special “local player” collision rule. Every actor uses the same actor-pair
collision path and can collide with every other actor:

The table describes pairs of living actors. Dead-body contacts follow the
corpse rule below.

| First actor | Second actor | Required collision |
| --- | --- | --- |
| Player | Player | Capsule pair |
| Player | NPC or monster | Capsule pair |
| NPC or monster | NPC or monster | Capsule pair |

Living actors must not pass through one another. The capsule is the first,
simple body shape; add a flat, standable-top support rule so any actor can
stand on any other actor. A supported actor must move along with its moving
support. This does not replace actor-vs-world collision.

### NPC and monster final-pose world collision

**Desired behavior:** a living NPC or monster must not visibly occupy static
world geometry. Its final animated body and held weapon determine collision, not
a single scaled actor-pair capsule and not a root-point query.

Rules:

1. Movement collision runs first using the shared actor path.
2. Procedural animation, AimBody, and arm ragdoll run next and own the final
   body-part transforms.
3. Final-pose static-world containment runs after every pose writer and before
   snapshot/broadcast.
4. Containment tests all final body-part collision meshes and held-weapon
   attachments against nearby static world triangles.
5. The actor root is the only translation state containment may change.
   Containment must not rewrite limb transforms, animation samples, or weapon
   attachment transforms.
6. If a limb or weapon overlaps the world beyond the configured standoff, the
   root is translated until the final pose is clear. The root may move as far
   as needed to clear the pose within the bounded solve.
7. The allowed standoff is 1–2 cm. The goal is no visible overlap, not exact
   geometric touching.
8. If containment cannot resolve the pose, restore the last known clear
   position, yaw, and grounded state and zero velocity. If that pose is invalid,
   use a bounded nearby safe standing point; respawn only when no valid point
   exists.
9. Recovery must not raycast downward through a solid to a lower floor and must
   not accept a root-point-only query as proof that the final pose is clear.
10. The same final-pose containment owner applies to players, NPCs, and
    monsters. The player pass runs after animation/AimBody and again after the
    current weapon pose is published. Body and weapon contact may lift or
    support the actor at a ledge; that is intentional gameplay.

Implementation status: `actor-final-pose.cpp` runs after `updateNpcAim` and
tests all final body/weapon meshes, including canonical and extra/generic parts.
Root-only correction, last-clear restore, bounded safe-point fallback, and the
server no-valid-pose respawn hook are implemented. That last case logs
`npc.pose.reset`.

Headless server NPC status (2026-11-03): a headless NPC has no real avatar
collision mesh. It must not fabricate body-part colliders from the player
template. Headless NPCs use the shared capsule movement path plus the bounded
ground clamp, which is the Nov 2 behavior. Final-pose body containment applies
only when the actor actually owns avatar collision meshes. The server NPC world
must still contain valid map support geometry; the solid-id fallback in
`buildNpcWorldCollision()` covers maps whose triangles are all marked removed.

### Spawn pose and avatar order (2026-11-01)

A spawn is not accepted merely because its root point and a capsule fit. The
first authoritative tick after spawn validates the final animated body and held
weapon against static world geometry before normal AI movement or combat. If the
pose is not clear, the existing root-only correction, last-clear, and bounded
safe-point paths run; respawn occurs only when bounded recovery fails. A pose
fully inside a closed block may not intersect any face, so containment also
rejects a root inside the closed solid named by its nearest supporting triangle.

A mode avatar policy must not expose a generic per-life placeholder avatar
before the policy's first selection. The placeholder is cleared before the
mode's first `keep_per_npc` selection, so a disallowed monster or headless
avatar cannot appear and then be corrected. Respawns preserve the selected
avatar for `keep_per_npc`; a mode that rerolls each spawn selects the new life's
avatar before the first pose is broadcast.

### Crowd and corner behavior (2026-11-01)

Actor-pair support and static-world contact remain distinct. Any actor-pair
correction or push is re-checked against static world geometry in the same
fixed tick, so a crowd pushing into a corner cannot bury an actor through the
floor or wall. The response may distribute simultaneous contacts, but it keeps
the shared fixed-tick solver and does not add a second collision path.

NPC navigation treats dense corners as a movement problem: it should choose a
different approach sector, hold back, or use wall-avoidance instead of walking
into a crowd that is already occupying one corner. This uses existing
approach-sector and navigation knowledge; it does not grant collision immunity.

### Out-of-bounds and inaccessible-perch recovery (spec only, not implemented)

A player report on the `badhouse` map showed NPCs getting stuck outside the map
on the roof. This is a different failure from being inside a closed solid: the
root can be outside all collision volumes yet still be on an unreachable or
out-of-bounds perch. The desired recovery owner must eventually distinguish:

- inside a recognized closed solid (push out through the nearest enclosing face);
- below the map floor for a bounded duration (respawn at a validated spawn);
- outside the playable bounds or on a surface the navigation graph cannot reach
  (return to a validated reachable spawn without waiting for normal navigation).

Do not implement the out-of-bounds/perch checker as part of the 2026-11-03
solid-interior fix. This paragraph records the required behavior and the human
report so it is not lost.

**Monster avatar shapes:** tall, wide, thin, and multi-limb monster models use
their actual body/weapon collision geometry for static-world contact. A capsule
profile may remain the actor-vs-actor first slice, but it must not silently
replace the avatar's world hitbox. Render meshes may remain high-detail;
collision meshes may be decimated or simplified only under an explicit
collision-mesh budget and must preserve the body region they represent. Optional
limb capsule proxies are allowed only as documented coarse/LOD or actor-pair
shapes, not as hidden substitutes for final world containment.

**Triangle performance:** automatic body-triangle vs nearby-world-triangle
collision is the target. Cost is bounded by cached broadphase candidates, actor
local BVHs, and explicit per-actor/per-tick budgets. The specification must not
claim unlimited model complexity; high-poly collision meshes require
decimation/LOD or a documented proxy fallback.

**Caught investigation:** a large speed collapse is evidence to investigate, not
automatically proof of a collision bug. Record `collision.speed_collapse` when
horizontal or total speed drops by more than 90% within two fixed ticks. Include
held input, grounded/freeze state, contacts, normals, triangle ids, penetration,
before/after velocity, and whether a real wall, slope, actor, or intentional
state explains it. Curated automated scenarios fail only on unexplained
collapses or when a known-good exception is missing.

### No-pinning movement rule

In plain language: touching an NPC or another player may push the actors apart,
but it must not glue either actor in place. When a moving actor reaches another
capsule, remove only the part of the remaining movement that points into the
contact surface. Use the rest of that same fixed tick to move along the surface,
and keep velocity along it. Do not discard the whole remainder of the tick or
zero all horizontal movement because of one actor contact. The client and server
must use the same rule so prediction does not repeatedly push the player back
into a collision that the server resolves differently.

Repeated actor contacts must not keep an actor stationary when it has a clear
sideways route. NPC navigation may steer around living actors, while the shared
collision solver remains the final contact owner. Collision response must not
add movement substeps or run outside the fixed 60 Hz gameplay tick.

The dedicated server owns the final collision result for every actor pair.
Resolve collisions in the authoritative fixed 60 Hz simulation and send the
resulting actor state so clients converge to it. Client prediction may help
nearby contact feel responsive, but it must reconcile to the server; a
client-only collision path is not sufficient. Keep pair ordering stable so
the same server tick produces repeatable results.

**Performance for the first version:** do not compare every actor with every
other actor. Use a simple spatial grid or reuse an existing suitable spatial
broadphase to find nearby capsule pairs. Only nearby candidate pairs receive
the more expensive capsule check. Include each actor's movement for the
current tick when finding candidates, so fast movement or a grid-cell edge
cannot make actors pass through one another. Process each pair once, avoid
per-pair heap allocations, and keep collision work on the fixed tick rather
than the render loop. Start with this bounded simple approach; profile the
70-actor Juggernaut scenario before adding more complex optimization.

**Dead actors:** a corpse may keep one ground-level capsule for contact and
support, but it must not become a horizontal wall that traps a living actor or
blocks an NPC route. A living actor may move past a corpse; a valid top contact
may still support an actor standing on it. The corpse remains a visual/ragdoll
body and does not gain separate arm, leg, or torso movement blockers from this
rule. Weapon hit detection remains owned by the weapon collision path.

**Collision diagnosis:** when an actor contact changes movement, bounded
structured events should name both actors and their kinds, whether either actor
is dead or static, the contact direction and time within the tick, incoming and
outgoing movement/velocity, and the response (slide, support, corpse pass-through,
or push). NPC stuck records should include the movement intent and current
velocity so a repeated actor contact can be correlated with a stuck episode.

**Later:** body parts may get their own collision shapes that follow animated
or physical limbs. That is out of scope until the shared root-capsule path
works for all actor pair types.

**Collision data and live tuning:** `config/actor-collision.json` is the
current source of truth for actor-pair capsule sizes and push-response tuning.
Capsule dimensions are stored per actor/collision profile so a large monster can
differ from a player while both use the same solver. Each actor resolves its
profile through its existing actor-preset identity; an empty or unknown preset
uses `default`. The whole file is validated before installation, and an invalid
save keeps the previous valid settings.

A valid save is installed at the next fixed-tick boundary by
`ActorCollisionConfig::pollHotReload()`. Existing players, NPCs, and monsters
read the current profile again on that tick, so radius/height changes apply
without a respawn. `dead_capsule_length_m: 0` means “derive from the standing
capsule height”; a positive value must still be at least twice the radius.
Reload success and rejection are recorded in the canonical journal, and the
periodic `actor.collision.profile` record carries the resolved profile
dimensions so the active values are inspectable.

It owns, at minimum:

- per-actor capsule radius and standing height;
- the ground-level ragdoll capsule length; and
- push tuning for weak-hit distance, minimum and maximum impact speed,
  maximum knockback speed, impact-angle scaling, and the hard-hit-versus-
  landing support cutoff.

Put units in each field name. Reuse existing actor-preset identity for profile
lookup when the loader can support it; do not create a second identity map.
Read existing capsule values before assigning initial profile dimensions. Do
not put these settings in `npc-difficulty.json`.

**Push response:** actors push one another according to impact speed and
contact angle. The push points away from the actor that hit: a hit from the
left pushes to the right; a hard hit from above can push downward. Stronger and
more direct impacts push more, using a continuous response rather than a binary
“push/no-push” rule. Keep the response curve and limits in
`config/actor-collision.json` for live tuning. Initial tuning targets, not
locked balance values: a weak hit moves the target about 0.1 m total; a direct
impact around 100 m/s or above can reach a maximum knockback speed around
5 m/s. Glancing impacts push less than direct impacts at the same speed. Use
the existing physics impulse/velocity path to produce the movement; do not
teleport actors to meet the distance target. The implementation should record
how its configurable response curve maps these targets to the current physics
units, so the designer can tune it in-game.

**Support versus top impacts:** a gentle landing on another actor registers
support, and the actor on top remains standing and is carried if the support
moves. A hard downward impact pushes the lower actor down instead of treating
the impact as a gentle landing. Put the soft-landing versus hard-impact cutoff
and response in `config/actor-collision.json` so it can be tuned live. Do not
let an actor fall through a stable support.

**First-slice acceptance:**

- All three pairings in the table block passage using the same capsule-pair
  owner.
- Any actor can stand on any other actor; moving support carries the actor on
  top. The server's result is visible and clients reconcile to it.
- A dead actor remains a solid, ground-level, lengthwise capsule and cannot be
  walked through.
- Fast actors do not tunnel through actors, including across spatial-grid
  cells. Each candidate pair is resolved no more than once per tick.
- A real 70-actor Juggernaut run records actor count, candidate pairs checked,
  collision time, and render frame time. Confirm the server still simulates at
  60 Hz and compare rendering with the existing 240 FPS goal on the same
  machine. Report measurements; do not claim the goal is met without them.
- Change a profile's radius or height while actors are active. On the next
  fixed tick, the same actors use the new capsule values without respawning;
  an invalid save retains the last valid values.
- No limb-specific collision is required for this first slice.
- With a revolver/shotgun/other-weapon loadout and the sustained-fire profile,
  the NPC produces six accepted revolver attacks, switches on the next fixed
  tick, produces two accepted shotgun attacks at normal shotgun intervals,
  and continues to the next usable weapon.
- Empty weapons, reloads, cooldowns, role restrictions, mode restrictions, and
  weapon attack rejection never create free or duplicate shots.
- The contact-triggered chain waits exactly one simulation tick after a
  qualifying reset before the forward dash, then attempts the down-dash using
  current shared ability state.
- The rapid burst never performs a dash without availability; bunny hop and
  air strafe use the selected movement preset; forward-only facing sweep turns
  forward input with NPC facing.
- A blocked route, invalid landing area, target/lifecycle change, or higher
  priority threat interrupts the move without corrupting movement state.
- The same seeded NPC and same fixed-tick inputs choose the same randomized
  move sequence for deterministic reproduction.
- Across different NPC seeds, elite combat does not always start with the same
  weapon or use the same visit length; every selection stays within the
  resolved loadout and actual ammunition.
- Melee visits terminate by their configured action count or duration and do
  not depend on nonexistent magazine ammunition.
- Elite enemies can use exact enemy positions through walls to choose targets
  and routes, but do not aim or fire through walls; lower profiles follow their
  perception and team-report rules.
- On a downhill route, the contact dash chain requests down-dash then forward
  dash only when contact, ability availability, and positive route progress
  permit it. It stops on uphill faces, route exit, blocked progress, or
  interruption.
- On a route with a wall ahead and a legal open route around it, the NPC turns
  before contact and makes positive progress without repeated wall-grinding or
  side-to-side oscillation. An actually unreachable goal is reported rather
  than pursued through solid geometry.
- With normal gameplay settings, elite revolver aim error is not overridden by
  forced hits; shots respect cadence, ammunition, and reaction opportunity.

## 6. Current implementation status

Current source audit (2026-10-20/21): the first actor-pair capsule slice is
implemented in one shared owner,
`src/physics/movement/actor-pair-collision.cpp`, with
`config/actor-collision.json` as the validated, fixed-tick-hot-reloadable
capsule/push/support source. Players, NPCs, and monsters are all actors in the
same pass. The pass uses a swept spatial grid, resolves each candidate pair
once, supports dead actors as ground-level lengthwise capsules, applies
flat-top support/carry, and applies an impact-angle/speed external impulse.
The dedicated and listen servers run the authoritative pass in
`simulateSharedNpcs`; clients run the same solver for local prediction and
apply the server's `NET_STATE_ACTOR_COLLISION` result through local-player
reconciliation. The old client-only `resolveCapsuleVsCapsule` and the server
`resolvePlayerCollision` no-op are removed.

Runtime evidence from a one-client 68-actor Juggernaut run recorded 67-68
actors, roughly 24-139 unique candidate pairs per second, 0.02-0.09 ms
collision time, NPC-vs-NPC contacts/pushes, and support contacts. The server
remained near 60 Hz with 4-9 ms tick cost during that run. Two-client
player-vs-player runtime acceptance remains open because a manually launched
second client hit an unrelated ICE transport crash; the player-player pair is
covered by the same solver and pair-kind counters, but has not been accepted
visually in a clean two-client session. Per-limb/ragdoll-limb collision
remains later work.

The repository already has pieces that can be used immediately:

- `config/roles.json` selects `behavior_profile`, `weapon_set`, and
  `starting_weapon`; game modes can also select `npc_behavior_profile`.
- `config/behavior-profiles.json` already exposes `fire_cadence_multiplier`,
  weapon range/damage/safety preference weights, and
  `weapon_switch_threshold`.
- `config/npc-difficulty.json` already defines the NPC loadout, starting
  weapon, `switchCooldown`, `fireDelayMin`/`fireDelayMax`, and dash/down-dash
  chances. Its current loadout includes revolver, shotgun, and rocket launcher.
- `config/weapons.json` currently gives the revolver a six-round magazine, so
  the requested six-shot first visit matches its current weapon definition.
- `config/weapons.json` currently gives the shotgun a two-round magazine and
  15 pellets per attack, matching a two-shot visit followed by its standard
  pellet pattern.
- `src/npc/npc.cpp` scores usable weapons by profile and uses a switch cooldown.
  It has a forced empty-magazine switch in the no-active-profile legacy
  distance-selection branch; the active-profile scoring branch is not the
  requested guaranteed next-tick, per-magazine rotation.
- `src/npc/npc-combat.cpp` fires using the equipped weapon runtime and normal
  weapon cooldown/ammo rules.
- `config/movement/movement-source.json` enables auto-bhop for the Source
  preset. `docs/specs/movement/movement.md` defines forward as horizontal
  camera-relative movement and air strafing as airborne-only.
- `src/npc/npc.cpp` produces NPC movement inputs and feeds shared movement
  execution. Dash and down-dash inputs exist, but the current host-side
  chance branches are transitional; the target ownership is the hot
  `npc-behavior` technique arbiter described in section 17.

These bullets describe current implementation controls and migration gaps, not
the target policy boundary. Existing JSON controls may still affect behavior
today, but they are transitional. The target is that behavior code and its
parameters are authored in live Luau; only shared physical-mechanics values
remain with the movement configuration and native physics owner.

### What can be configured today

- Choose an existing NPC role's `behavior_profile` in `config/roles.json`, or
  choose a mode-wide `npc_behavior_profile` in its game-mode JSON.
- Tune `fire_cadence_multiplier`, weapon preference weights, and
  `weapon_switch_threshold` in `config/behavior-profiles.json`. These alter
  cadence and scored weapon choice; they do not define a fixed weapon visit
  order or guarantee a switch on the tick a magazine empties.
- Choose the loadout and starting weapon through the role's `weapon_set` and
  `starting_weapon`. The global fallback is `weaponLoadout` and
  `startingWeapon` in `config/npc-difficulty.json`. The global
  `switchCooldown` can be lowered, but profile scoring still decides whether
  to switch.
- Select a movement preset in the role or NPC difficulty configuration.
  `config/movement/movement-source.json` currently enables auto-bhop. The
  global `dashChance`, `downDashChance`, `jukeFrequency`, and the
  `techniques.*` fields are legacy inputs consumed by existing C++ techniques
  during migration. In the target, a sequence such as “on contact, wait one
  tick, dash, then down-dash” is authored and sequenced in Luau; the active
  script owns its eligibility and timing while native code validates and
  executes each requested movement action.

These are current compatibility controls only. Their presence does not satisfy
the Luau target: the weapon visit cycle, movement technique sequences and all
other behavior policy must be moved to Luau modules/data and hot-applied.

## 7. Elite skill tier implementation — historical implementation notes; Luau owns target policy

The following configuration describes the legacy C++ consumer during
migration. It is not the final authoring format: skill-tier behavior, skill
parameters and profile composition belong in live Luau modules/data. Keep this
snapshot only to identify existing values that must be migrated and proved.

The default strong behavior is a config-authored `skill_tier` baseline. The tier
values live in `config/behavior-profiles.json` under `skill_tiers`; C++ validates
and applies the resolved tier. `elite` starts from the strongest complete
behavior set and explicit profile fields override it; `advanced`,
`intermediate`, `beginner`, and `idle` scale the same capability set down.
Profiles without `skill_tier` keep their previous explicit values.

The elite baseline enables squad focus and swarm, Recast navigation, fast
target tracking, small aim error, target leading, persistent pursuit, and short
movement commitments through config values rather than compiled-in numbers.
Duel, TDM, and Payload select the `elite_squad` profile through their mode/team
roles. Selecting a tier is a JSON decision; no competence number is compiled
into the decision code.

A visible legal target is sufficient to request attack in code, independent of
the current movement state; firing still requires the shared line-of-sight,
weapon, ammo, cooldown, and reaction gates. Bounded `npc.fire-blocked`,
`npc.attack-gate`, and per-shot diagnostics name the exact gate or shot state in
the runtime journal.

This is source and configuration behavior. Runtime acceptance still requires a
real Duel/TDM playtest and human review; the 50/50 top-one-percent Duel target
and the approximately 3-kill player result against 20 NPC kills remain
calibration aspirations, not verified outcomes. Team focus is movement
knowledge only: it never grants aim or fire permission through cover.

## 8. Weapon visit cycle implementation — 2026-10-25

The elite profile now authors a `weapon_cycle` and `weapon_visit_shots`.
Accepted attacks decrement the current visit; the next legal tick switches to
the next usable attack-capable weapon when the visit is complete, the magazine
is empty, or the weapon becomes unusable. Background reload continues while a
weapon is holstered, so the authored example works as:

```text
2 accepted shotgun attacks -> 6 revolver attacks -> 1 rocket attack
-> 2 projectile-rifle attacks -> 6 hitscan-rifle attacks
-> 1 big-shotgun attack -> 12 machine-gun attacks -> repeat when loaded
```

TDM NPCs use the same mode weapon set as players. The `elite_fighter` and
`elite_npc` roles no longer override the set, so both inherit the active TDM
loadout. The cycle includes the mode's melee weapons, and continuous-contact
melee weapons count as usable without a magazine. Their visit is consumed when
the shared server action starts or completes, not by a hitscan `fired` result.
Payload keeps its class-specific role loadouts. Non-attack items are skipped;
the `npc.weapon-cycle` journal record names the reason for any skip.

## 9. Persistent target pursuit (2026-10-29)

All NPCs keep a target and pursue it after line of sight is lost. Forgetting a
target immediately when it leaves view makes ranged NPCs appear passive and
lets them stand still while the player repositions.

The intended profile defaults are:

- `information_mode: "memory"`;
- `pursuit_mode: "persistent"` or `"last_known_position"` with
  `continue_through_cover: true`;
- `pursue_last_known_position: true`;
- `after_reaching_last_known` continues the search instead of stopping;
- a meaningful `pursuit_search_ticks` window.

Profiles such as `juggernaut_limited`, `nervous`, and `nervousbad` currently
opt out of memory or pursuit. They must be brought in line so the default
experience is retention. A profile may still opt out explicitly, but “forget
the moment the player breaks line of sight” is no longer the default. Target
selection itself stays nearest-target; this section changes retention, not
which candidate is preferred.

## 10. Role weapon cycle and dash (2026-10-29)

Every combat role with more than one attack-capable weapon must use its full
role loadout through the behavior-profile `weapon_cycle` and
`weapon_visit_shots`, not only its `starting_weapon`.

The Juggernaut Fighter role (`juggernaut_fighter`) must cycle through
revolver, shotgun, rocket launcher, and spy knife. The Juggernaut role
(`juggernaut_mode`) must cycle its heavy shotgun, large machine gun, and force
punch. The weapon cycle remains a shared NPC rule and respects the resolved
role loadout, ammo, and reload rules.

Roster NPCs must not be hardcoded to a low difficulty that suppresses shared
movement abilities. Dash use follows the shared dash rules and the resolved
`techniques.dash.*` values from the role/behavior profile. Other technique
counts and cooldowns are resolved the same way. The acceptance case is a live
Juggernaut round where hostile Fighters use a varied movement mix and visibly
use more than one weapon from the role set.

## 11. Target-relative approach sectors (2026-10-29)

Group-focused NPCs should approach from different sides instead of occupying
the same point. The behavior profile opts in; existing profiles keep their
current behavior.

Profile fields:

```jsonc
"approach_style": "sectors",
"approach_directions": 4,          // 0/1 disables sectors
"approach_reassign_ticks": 300,    // 60 Hz ticks between re-draws
"approach_distance_meters": 6.0,   // optional; defaults to spread radius
"slot_stickiness": 0.8             // keep the previous sector sometimes
```

`approach_directions: 4` means front, right, back, left relative to the
target's planar look direction. Assignment is deterministic for a given actor
id and epoch, but distributed across sectors so a group does not all pick the
same side. A group with eight NPCs and four directions distributes roughly
evenly, and re-randomizes every `approach_reassign_ticks` with per-actor
staggering and stickiness.

TeamBrain owns the assignment. It receives the focus actor's look direction
(`ServerPlayer.input.camForward` or `ServerNpc.aim`), produces a balanced sector
map, and publishes a movement-only approach direction to `UtilityContext`. The
navigator and combat movement consume that direction as a staging point. This is
the same “why / where / how” split required by
`docs/architecture/player-npc-systems/npc-movement.md`: TeamBrain chooses the
side, the navigator finds the route, and shared movement executes it.

The sectors remain movement-only. Separately, the squad focus actor is the
shared **aim** target for an elite squad (see section 15): every member engages
the same hostile, while each member still needs its own legal line of sight to
fire.

## Live NPC render presence — 2026-11-01

A living NPC that remains an active combatant must not silently lose its visible
model while continuing to move, attack, or deal damage. Normal camera frustum
and world occlusion still apply; this requirement forbids an invisible active
mesh caused by a client entity, snapshot, model-resolution, or render-state
mismatch. The same actor identity must remain traceable from authoritative NPC
state through client replication and model rendering. If the render asset or
binding is unavailable, emit a bounded diagnostic that identifies the actor and
failure stage rather than leaving an apparently invisible combatant active.

## 12. Objective rush and team commitment (2026-11-01)

This section is a Fun Counter Strike behavior-profile contract. Counter Strike
typical keeps its deliberate movement feel. Both modes share the TeamBrain,
utility, navigation, and objective owners; no parallel AI system is created.

### Simulation time

NPC decisions and travel measurement use fixed server ticks. Human-facing
diagnostics may derive seconds as `ticks / 60`. Path commitment, dash cadence,
bunny-hop timing, and hazard reaction windows are expressed in ticks.

### Terrorist team commitment

- At round start, Terrorist NPCs choose **one bomb site for the whole round** as
  a team. The choice is deterministic for a given round and map seed, stable for
  the round, and logged as `team.site-choice`.
- Every living Terrorist NPC moves to that chosen site. The bomb carrier plants;
  supporters escort, clear the route, and fight only when a hostile interrupts.
- If the carrier dies and the bomb drops, the nearest living Terrorist is
  assigned to recover it. That NPC paths to the bomb, picks it up, then resumes
  travel to the chosen site to plant.
- After the plant, Terrorists defend the bomb. The bomb position is their
  objective point. They kill enemies close to the bomb, prioritise an active
  defuser, and do not chase enemies far outside the defend radius.

### Counter-Terrorist response

- CTs do **not** receive the Terrorists' round site choice.
- Below-elite CT profiles use perception-gated shared reports and memory. A
  team report must come from an actor that actually perceived the target; these
  profiles must not receive exact positions of every living enemy every tick.
- An explicitly selected elite profile may use the exact enemy-position
  knowledge exception in section 1. CTs still do not receive the Terrorists'
  round site choice, and no profile may aim or fire through blocked line of
  sight.
- With a report, CTs rush toward the reported enemy area, fight, and try to
  prevent a plant. Without a report, they defend usable sites and rotate on new
  reports.
- After a plant, the nearest CT is assigned to defuse (the existing
  `TeamAssignment::Defuse`); the others cover. Defusing outranks hunting.

### Movement efficiency and rush

- NPCs use the known navigation route directly. They must not explore, wander,
  or oscillate when a valid objective route exists.
- While travelling to a known objective and no visible target interrupts, an
  NPC may request dash when the shared dash ability is available. The selected
  behavior profile's `dash_chance` controls optional route-dash probability;
  the Fun Counter Strike easy profile uses `0.1` while retaining objective
  rush. Dashes required to cross a path gap or large step remain available.
- Fun Counter Strike profiles may combine jump/bunny-hop and air-strafe inputs
  to reduce start-to-goal time. These are existing shared movement inputs, not a
  new movement implementation. Rocket-jumping and other exploits are future
  authored techniques, not a requirement for this slice.
- Rush is opt-in through the Fun Counter Strike behavior profile. It must not
  change human movement or Counter Strike typical movement.
- Log bounded `npc.rush` samples with goal, distance, net progress, dash count,
  and path state.

## 13. Grenade hazard avoidance (2026-11-01)

NPCs consume one shared per-tick hazard snapshot built from authoritative area
effects and active grenade projectiles. Do not add a second smoke/fire query or
a parallel damage path.

- **Smoke** blocks NPC line of sight. A smoke volume between an NPC and a
  target makes the target non-visible. Log `grenade.smoke.block` on a
  rate-limited basis.
- **Fire** is a hazard. NPCs avoid entering the cylinder and path around it when
  an alternative route exists.
- **Frag** projectiles and fresh frag blasts are hazards. NPCs that see a live
  frag projectile or are inside its blast radius run away from it.
- **Darkbang** is a hazard. NPCs look away and prefer distance when no closer
  visible target forces engagement.
- Hazard responses reuse the existing `Survive`/flee and navigation goals. They
  do not create a new damage, movement, or navigation owner. Log decisions as
  `npc.hazard-avoid`.

## 14. NPC tuning cheat sheet (policy owner corrected 2026-12-13)

Tune decision values through the profile data consumed by the active Luau
policy. Change behavior decisions in the Luau script; add a generic C++
capability only when the native base lacks a required observation or legal
action. A C++ NPC-policy branch is not an extension surface, and a parallel
tuning file is forbidden. The owners are:

The file/field entries below identify the current legacy source during
migration. Their destination is the corresponding Luau archetype, mode or
shared policy module/data; only physical-mechanics entries remain native.

| What to tune | File | Field |
|---|---|---|
| Which profile a role uses | `config/roles.json` | `behavior_profile` |
| Which movement preset a role uses | `config/roles.json` | `movement_preset` |
| Which weapon set a role uses | `config/roles.json` | `weapon_set` |
| Which actor preset a role uses | `config/roles.json` | `actor_preset` |
| Skill-tier baseline | `config/behavior-profiles.json` | `skill_tiers.<tier>` |
| Minimum gap between accepted shots | `config/behavior-profiles.json` | `fire_interval_ticks` (fixed 60 Hz ticks) |
| Fire cadence scaling | `config/behavior-profiles.json` | `fire_cadence_multiplier` |
| Dash probability / cooldown | `config/behavior-profiles.json` | `dash_chance`, `dash_cooldown_ticks`, `techniques.dash.*` |
| Bunny-hop enable/chance/hold | `config/behavior-profiles.json` | `techniques.bhop.*` |
| Air-strafe strength/frequency | `config/behavior-profiles.json` | `techniques.air_strafe.*` |
| Slope-launch thresholds | `config/behavior-profiles.json` | `techniques.slope_launch.*` |
| Down-dash slope chain | `config/behavior-profiles.json` | `techniques.down_dash.*` |
| Rocket-jump health/cooldown/chance | `config/behavior-profiles.json` | `techniques.rocket_jump.*` |
| Level-arrival tolerances | `config/behavior-profiles.json` | `techniques.navigation.*` |
| Objective-rush mode | `config/behavior-profiles.json` | `objective_rush` |
| Objective formation spread | `config/behavior-profiles.json` | `formation_slots`, `formation_radius_m` |
| Nearby-actor separation | `config/behavior-profiles.json` | `separation_m` |
| Global fallback fire pacing | `config/npc-difficulty.json` | `fireDelayMin`, `fireDelayMax` |
| Global fallback dash chance | `config/npc-difficulty.json` | `dashChance`, `techniques.dash.optional_chance` |
| Global fallback technique values | `config/npc-difficulty.json` | `techniques.*` |
| Global fallback movement preset | `config/npc-difficulty.json` | `movementPreset` |
| Shared speed, dash impulse, speed limit | `config/movement/movement-*.json` | `ground_speed`, `air_speed`, `ground_dash_impulse`, `air_dash_impulse`, `speed_limit_enabled` |

Precedence for per-actor combat/movement tuning:

1. explicit behavior-profile value;
2. mode/role loadout or movement preset;
3. `skill_tiers.<tier>` default;
4. `config/npc-difficulty.json` fallback;
5. weapon definition (fire delay floor) and shared movement physics.

`fire_interval_ticks` is a hard floor: no weapon, cadence multiplier, or
aggression setting may produce an accepted NPC shot faster than that interval.
The weapon's own fire delay still applies when it is longer.

Fun Counter Strike keeps two profile variants so difficulty can be switched
with one setting. Change `npc_behavior_profile` in
`config/gamemodes/funcounterstrike.json` between `fun_cs_rush` (elite) and
`fun_cs_rush_easy` (beginner with 25-degree aim error, a 120-tick minimum shot
gap, and 0.1 optional dash chance). Both profiles retain the same objective
rush and formation settings.

Example easy Fun Counter Strike profile:

```json
{
  "id": "fun_cs_rush_easy",
  "skill_tier": "beginner",
  "objective_rush": true,
  "aim_error_deg": 25.0,
  "fire_interval_ticks": 120,
  "dash_chance": 0.1,
  "dash_cooldown_ticks": 3,
  "formation_slots": 6,
  "formation_radius_m": 5.0,
  "separation_m": 1.5
}
```

Edit the JSON and let the existing hot-reload path apply it. Do not add a
parallel NPC tuning file or a mode-specific combat branch.

## Payload hot behavior boundary (source attempt, 2026-11-08) — SUPERSEDED

Status: superseded by R-PAYLOAD-NPC-01 through R-PAYLOAD-NPC-05 and
`issue-676d43d88c5a`. Kept as history. The visible-enemy priority, inside-hull
ring, and defender split below are not the current contract.

The server keeps actor lists, perception, cart transforms, navigation, weapon
legality, and damage authority. The `npc-behavior` module accepts plain-data
utility facts and a Payload role request. It assigns up to
`max_push_attackers - human_pushers_in_interaction_box` NPCs to push positions,
then places the other attackers near the cart; defenders receive distinct
positions with one contesting the box. The module also gives a visible enemy
combat priority and releases a hidden target beyond 25 m from the cart. The
host retains the selected utility goal on the NPC, while the role is
deterministically recalculated from the actor slot and cart facts each tick.

This is a source-only hot-boundary slice. The module now also owns target
priority/retention scoring, attack intent with the exact suppression reason,
and dash/down-dash threshold policy. The host still gathers candidates, owns
perception and actor state, validates weapon legality, applies damage, executes
movement, and owns navigation. State-machine transition extraction remains host
code and is deferred until the performance pass; do not treat the current
source ownership as runtime proof.

The reported missed-attack symptom remains unreproduced; see the Payload combat
regression record for the required live target-correlated capture. Live
validation is currently blocked by the 19-NPC navigator stall recorded in the
server-tick budget regression.

## 15. Difficulty policy and elite default (2026-11-23)

The goal is to start NPCs at the maximum legal difficulty and tune downward,
not to start easy and hope to raise it. A lower difficulty is an explicit
choice through a lower `skill_tier` or profile override. Maximum legal
difficulty means elite aim, turn rate, target selection, squad coordination,
objective priority, and movement-technique use. It never means force-hits, extra
ammunition, hidden health, firing through blocked line of sight, or bypassed
movement, collision, weapon, or interaction rules.

Fun Counter Strike uses `fun_cs_rush` as its default elite profile. The values
below are starting defaults; the resolved fields in
`config/behavior-profiles.json` are authoritative and hot-reloaded:

- `aim_error_deg: 0.06`, `turn_speed_deg_per_sec: 1800`,
  `reaction_delay: 0.2`, `fire_interval_ticks: 3` (50 ms accepted-shot floor).
- `focus_enabled: true`, `swarm: true`, `approach_style: "sectors"`, with
  formation slots and separation for a squad that converges as a unit.
- `information_mode: "memory"`. Elite FCS CTs must still split, scan, and share
  legitimate sightings; they do not receive through-wall radar.
- `dash_chance: 0.85`, with down-dash, freeze, bhop, air movement, and gap
  traversal using the shared movement inputs. Rocket jumping and knockback
  movement use the same self-impulse path and a health floor.

`fun_cs_rush_easy` remains the one-setting accessibility alternative. It keeps
the objective behavior with a lower skill tier, larger aim error, a longer shot
interval, and reduced optional technique use.

### Plant and defuse priority

A Terrorist carrying the bomb and standing inside a valid site locks
`PlantObjective`; the designated CT locks `DefuseObjective` after a plant. Both
hold position for the interaction. A real hazard may interrupt. Other living
team members cover the operator. A human may still start or finish a defuse; the
NPC designation must never block a human, and an NPC preference must never make
the team wait on a human who is fighting or unaware.

### Measurement contract and unit scale

The human's stated intention is **one world unit equals one metre**, so gameplay
can reuse real-life physics. The current engine evidence indicates a 2:1
convention instead: the default 3.6-unit capsule represents a 1.8 m human, and a
20-unit authored block crosses in one second at the configured 20 unit/s speed.
The metric instrument reports both raw world units and calibrated metres using a
provisional **0.5 m per world unit** scale. This is a measurement convention, not
a decision to change the engine scale. Correct it only with a measured player
probe; retain raw values so calibration changes do not discard evidence.

Required per-NPC and per-team measurements, reported per round and per match:

- travel speed: average, median, p90, max; purposeful travel separated from
  intentional holds;
- dash, air-dash, down-dash, jump, bhop, freeze, and air-time counts/ratios;
- wall contact or near-wall avoidance time, blocked-motion time, and stuck
  episodes per NPC-minute;
- NPC-vs-NPC kills, time to kill, kill intervals, and kills per round;
- plant/defuse attempt start, interruption, reassignment, and completion;
- objective travel progress and net displacement. A single aggregate count is
  not sufficient evidence for a behavior change.

The worst legal case is the starting point; tune difficulty down only after the
numeric baseline and a live journal show the behavior is understood.

## 15. Squad focus-fire and fair reacquisition (2026-11-28)

This section changes the earlier rule that squad focus was a travel target only.
For an elite squad, the focus actor is the shared **travel and aim** target:
every living member of the team engages the same hostile while it remains a
valid, living enemy. Firing still requires that member's own legal line of sight,
weapon, ammunition, cooldown, and reaction gates. Focus never grants through-wall
fire or an extra shot.

**Objective-mode exception (2026-12-06):** in payload and other objective modes,
focus is aim-only. It MUST NOT select the movement target outside the objective
volume. See R-NPC-OBJECTIVE-01 and R-PAYLOAD-NPC-02.

Rules:

1. One focus actor per team. All living members target it. When it dies, leaves,
   or becomes invalid, the team reacquires on the next decision tick.
2. The focus is chosen from living hostiles only. A stale report for a dead actor
   is rejected before it reaches the aim layer.
3. In a mode with no objective commitment (for example Team Deathmatch), if no
   perception report exists, the focus is the nearest living enemy to the team
   centroid. It is never a spawn point and never an empty position.
4. **Fair reacquisition, no human priority.** Every enemy is a candidate on equal
   terms. If an enemy within a bounded radius has not been targeted by the team
   for a meaningful window (starting point: 8 seconds at 60 Hz), the nearest
   such enemy becomes the focus. This applies equally to human and NPC enemies,
   so a human can always re-enter the target set without a human-specific flag.
5. **Damage retaliation is generic.** Any actor that damages a team member
   becomes that team's next stale-priority focus candidate. The rule is the same
   for human and NPC attackers.
6. A mode may add a human-preference policy later for a deliberate design
   choice, but it is disabled by default. The default experience treats one NPC
   and one human as one actor for targeting.
7. The movement layer still spreads the squad into approach sectors and slots;
   "focus" does not mean every member occupies the same point.

Acceptance:

- In a pinned team-mode run, at least 80% of a living squad shares one hostile
  target at a sampled tick.
- After a human respawns, at least 80% of living enemy NPCs reacquire that human
  within one second, without a human-specific priority flag.
- No living hostile within the rotation radius stays untargeted for more than
  the configured window while its team is in combat.
- A dead or teamless reported actor is never retained as the focus.
- Focus-fire does not produce a shot without legal line of sight.

## 16. TDM ultra-elite knowledge and aggression (2026-11-28)

Team Deathmatch may select the config-authored `ultra_elite` tier. It is a
gameplay-cheat profile for NPCs only, default off, and must not change human
actors. The `ultra_elite` values live in
`config/behavior-profiles.json` under `skill_tiers.ultra_elite`; the profile
opts in and may override any field. No competence number is compiled into the
decision code.

Profile flags:

```jsonc
{
  "shared_enemy_knowledge": true,
  "enemy_positions_through_walls": true,
  "direct_rush": true,
  "dash_to_target": true,
  "stuck_recovery": true,
  "pacing_penalty": true,
  "symmetric_awareness": true,
  "awareness_radius_m": 50.0,
  "fastest_kill_weapon": true
}
```

Behavior:

1. **Shared enemy knowledge.** The server publishes every living enemy's exact
   position to the team's TeamBrain. This is target and route knowledge only;
   each NPC still needs its own legal line of sight to fire.
2. **Reciprocal awareness.** Inside `awareness_radius_m`, if the ray is clear,
   the NPC sees the player even when its facing cone would normally disagree.
   LOS is required; this never grants wall vision or wall fire.
3. **Personal retaliation.** Any actor that damages an NPC becomes that NPC's
   immediate target for a short window. If the NPC can see the attacker, it turns
   and attacks immediately. Other teammates that can see the attacker also
   engage. The rule is identical for human and NPC attackers.
4. **Direct rush.** While a known hostile exists, the NPC paths directly to it
   and does not orbit, strafe, or pace instead of closing. Zero net movement is
   penalized and the route is re-planned.
5. **Movement variety, not dash spam.** When the focus or squad slot is far and
   the route is safe, the NPC may use the configured optional techniques
   (dash, bunny-hop, air strafe, slope launch, downhill down-dash chain, or
   rocket jump) according to `techniques.*` and the shared ability rules. A
   single optional technique is chosen per decision window; the durable target
   is a varied mix, not one repeated action. The profile field `dash_chance` is
   the optional dash weight, not a guarantee.
6. **Fastest-kill weapons.** Choose the usable weapon with the highest expected
   burst damage per second at the current range; switch as soon as a better
   weapon is legal. Ammunition, reload, cooldown, and attack validation remain
   authoritative.
7. **Ultra aim and cadence.** The starting defaults are 200 ms acquisition,
   tight aim error, high turn rate, fast fire cadence, and fast weapon
   switching. The authoritative values are the resolved profile fields, including
   `reaction_delay`, `aim_error_deg`, `turn_speed_deg_per_sec`,
   `fire_cadence_multiplier`, and `fire_interval_ticks`. `fire_interval_ticks`
   is a configured accepted-shot floor; the starting default is three fixed
   ticks (50 ms).

Acceptance:

- A human shot at an NPC causes that NPC's next target change to the human and
  the NPC holds the retaliation target while the human remains valid.
- Every teammate with line of sight to the attacker also targets it.
- A human inside the awareness radius is acquired without relying on the NPC's
  facing cone when line of sight exists.
- Shared focus still holds: at least 80% of a living squad is on one target at a
  sampled tick.
- Time to first contact, time to first shot after LOS, dash/min, path
  efficiency, stationary time, and TTK are measured before and after.
- A literal zero-second kill is not claimed; the target is the first legal shot
  after LOS and the lowest TTK the weapon permits.

### 16.1 Payload ultra profile (2026-11-28)

Payload selects `payload_ultra` (`config/gamemodes/payload.json`
`npc_behavior_profile`). It uses the same `ultra_elite` competence tier and the
same knowledge flags as `tdm_ultra`, plus `objective_rush: true` so attackers
press the cart instead of pacing.

The 2026-11-08 cart role split (push, attack cover, contest, defend) and its
inside-hull ring are superseded by R-PAYLOAD-NPC-01 through R-PAYLOAD-NPC-05
(2026-12-06). `objective_rush` remains: it means press the cart, not pace. The
profile still does not add a second objective state machine.

Flags are ordinary overrides: an explicit `false` in a profile turns an
ultra-tier flag off, and an absent key keeps the tier value. A profile that
needs no wall knowledge can therefore set
`"enemy_positions_through_walls": false` without a code change.

Verified activation: run `20261128_222552` (gen 838, mimita-pipes, mode payload,
launch mode 15) logged `npc.nav.result` and `npc.target-sense` with
`profile=payload_ultra` and 103 `npc.payload-role` assignments (push 491, attack
cover 411, contest 82, defend 913 samples).

## NPC shot hit registration (2026-12-03)

An NPC shot must always test a real hitbox for its target. Measured failure on
gen 976 (live run `20261203_031017`): 22,565 `npc.shot` records, **zero** with
`hit_entity=true`, zero mirror damage, zero `npc.damage-sync`. NPC fire was
world-only because the server's target mirror has no body parts and the
`standardPlayerBodyTemplate()` fallback was empty, so the beam had no actor
boxes to test.

Rules:

- The shot trace must have a target hitbox owner that works on the server. If
  the loaded body template is empty, reconstruct the standard template in the
  module that traces, or fall back to a server-only capsule at the mirror's
  `pos`/`yaw`; a shot must never silently become world-only.
- A one-shot diagnostic `weapon.trace.no-target-hitbox` records
  `template_parts`, `target_pos`, and whether the fallback hit, the first time a
  mirror target has no body parts. `npc.shot` already carries `hit_entity`, and
  it must be true whenever the beam hits the fallback.
- NPC damage remains server-authoritative through the mirror: mirror HP
  decrease is routed to the real actor (`npc.damage-sync`), never applied to
  the mirror permanently.
- A queued or deferred shot (weapons spec) does not change the hit path; the
  same trace must run when it finally fires.

Acceptance: an NPC shooting a visible player or hostile NPC produces
`npc.shot.hit_entity=true`, `npc.damage-sync`, and `server.damage.applied` with
`attacker_type="npc"`; `npc.shot.hitboxes` is absent after the fix.

## NPC root containment and bounded recovery (2026-12-03)

Measured on gen 983, live run `20261203_172446` (juggernaut horde, ~100 NPCs):
`npc.root.pushout` 1,062 with 536 rejected, and 21,818 `npc.stuck-episode`
records. The current pushout picks the nearest enclosing face, and the caller
rejects that correction when it points down, which is the common case for a
floor slab. The actor then falls back to a standing-point search or a respawn.
This is a containment failure, not an intentional hold.

Rules:

- A pushout that clears penetration must not be rejected only because its
  normal points down. Choose the smallest exit whose normal is **not downward**
  first; use a downward exit only when no non-downward exit exists inside the
  configured `maxSolidPushOut` budget. This is a candidate-order change in the
  shared pushout owner, not a new collision path.
- Every accepted correction records `npc.root.pushout` with the chosen axis,
  `solid_id`, `from`, `to`, and `correction`. A rejection is recorded as
  `npc.root.pushout.rejected` with `reason`, `solid_id`, and the rejected
  correction, and only when no ordered candidate clears containment.
- If no candidate clears containment within the bounded candidate/time budget,
  the actor recovers at the last validated safe point, or at a validated
  reachable spawn when no safe point exists. Emit
  `npc.recovery.teleport{ticks, solid_id, from, to, reason}` so the jump is
  visible in the journal instead of an unexplained displacement.
- `npc.stuck-episode` carries `duration_s`, `reason`, `solid_id` when known,
  start/end position, net displacement, and the recovery count. A stuck episode
  is not "recovered" until the actor has moved clear for the configured clear
  window; a zero-progress actor inside geometry must recover, not idle.
- Recovery stays on the fixed 60 Hz tick and inside the existing candidate and
  time budgets; no new per-tick allocation or unbounded scan.

Acceptance: in a pinned 100-NPC horde run, no living NPC remains inside a
closed solid or stationary without an explicit recovery/action state for more
than 1 s; `npc.root.pushout.rejected` only appears when no ordered exit clears;
every forced displacement has a matching `npc.recovery.teleport`.

## 17. Legacy JSON tuning schema (migration reference, 2026-12-03)

This section records the existing JSON implementation so agents can migrate
each value without losing behavior. It is not the desired behavior-authoring
surface. NPC policy code and behavior values move into live Luau; only shared
physical movement mechanics remain in their existing configuration owner. A
migrated value must be revisioned with the Luau script and apply without C++
relink or NPC respawn.

### 17.1 `config/behavior-profiles.json`

The file gains a top-level `skill_tiers` object and a per-profile
`techniques` object. Existing keys keep working.

```jsonc
"skill_tiers": {
  "elite": {
    "aim_error_deg": 0.06,
    "reaction_delay": 0.01,
    "fire_cadence_multiplier": 1.35,
    "fire_interval_ticks": 3,
    "turn_speed_deg_per_sec": 1800.0,
    "dash_chance": 0.85,
    "dash_cooldown_ticks": 30,
    "techniques": {
      "dash": { "optional_chance": 0.85, "optional_cooldown_seconds": 6.0 },
      "bhop": { "enabled": true, "start_chance_per_tick": 0.02, "hold_ticks_min": 45, "hold_ticks_max": 120 },
      "air_strafe": { "enabled": true, "strength": 0.6, "frequency_rad_per_sec": 12.0 },
      "slope_launch": { "enabled": true, "min_speed": 6.0, "min_normal_z": 0.08, "max_normal_z": 0.996, "dash_cooldown_seconds": 4.0 },
      "down_dash": { "enabled": true, "chance": 0.8, "cooldown_seconds": 3.0, "slope_chain": true },
      "rocket_jump": { "enabled": true, "min_health": 45, "cooldown_seconds": 3.0, "optional_chance": 0.0 },
      "navigation": { "goal_arrival_vertical_m": 2.0, "level_mismatch_m": 2.0, "max_climb_step_rise_m": 2.5, "max_drop_step_m": 30.0 }
    }
  },
  "ultra_elite": {
    "inherits": "elite",
    "reaction_delay": 0.20,
    "aim_error_deg": 0.02,
    "turn_speed_deg_per_sec": 2200.0,
    "fire_cadence_multiplier": 1.5,
    "fire_interval_ticks": 3,
    "dash_chance": 0.15,
    "dash_cooldown_ticks": 300,
    "techniques": {
      "bhop": { "enabled": true, "start_chance_per_tick": 0.03 },
      "rocket_jump": { "optional_chance": 0.02, "min_health": 65 }
    }
  }
},
"profiles": [
  { "id": "tdm_ultra", "skill_tier": "ultra_elite", "shared_enemy_knowledge": true }
]
```

Rules:

- `inherits` is resolved before explicit fields.
- Per-profile `techniques` override the tier values.
- `dash_chance` and `dash_cooldown_ticks` remain for compatibility; when a
  `techniques.dash` field is present it wins.
- `rocket_jump.optional_chance` is zero by default for normal profiles. It is
  enabled only after a measured self-damage and death check.
- The file is JSONC and may contain comments. A writer must preserve comments or
  refuse to write; a generic JSON dump is not an acceptable editor.

### 17.2 `config/npc-difficulty.json`

The write-safe global fallback block is `techniques` with the same field names.
It is used only when the active profile does not supply a value. It is not a
second per-profile tuning surface.

### 17.3 Live edit evidence

- A config edit changes the next decision without a rebuild or NPC respawn.
- `npc.technique` reports the chosen technique, the config revision, and the
  resolved values for that decision.
- `npc.technique-blocked` reports why a candidate was not eligible.
- The literal gate fails if a new gameplay number appears in a decision file.

Evidence contract:

| Event | When | Fields | Proves |
|---|---|---|---|
| `npc.technique` | on a technique change, or 1 Hz per actor | actor, team, profile, technique, eligible techniques, config revision, resolved chance/cooldown | the chosen technique and its config values |
| `npc.technique-blocked` | on a blocked candidate, change-edge | actor, technique, reason, cooldown, ability, route, health, ammo | why variety is unavailable |
| `npc.movement-metric` | 1 Hz per actor | bhop/dash/down-dash/air-dash counts, air gain, jump count | the observed mix and speed gain |
| `npc.config.rejected` | on an invalid field | file, field, value, reason, previous value | no silent fallback |

Bad/inaccuracy indicators:

- one technique above the configured dominance share for a long window;
- zero bhop/rocket/slope/down-dash in a scenario whose profile enables them;
- a valid JSON edit with no `npc.technique` value change on the next decision;
- a new gameplay literal in a decision file;
- any technique applied without the shared ability/cooldown gate.

### 17.4 Human editing contract

`config/behavior-profiles.json` is a human-authored JSONC file. The comments are
part of the source of truth because they carry units, ranges, and intent. A
tool that rewrites the file must preserve comments and formatting or refuse to
write. A generic JSON dump is forbidden.

The supported human edit loop is:

1. Open `config/behavior-profiles.json` or `config/npc-difficulty.json`.
2. Edit the number, boolean, string, or array in place.
3. Save.
4. The owning registry `pollReload()` detects the change, validates the whole
   file, and publishes a new revision.
5. The next NPC decision uses the new resolved values. No rebuild and no NPC
   respawn is required. An action already in progress keeps its starting values
   until it ends or is interrupted.

Field rules:

- Every field name is stable and descriptive; no generated or opaque keys.
- Units are in the field name or an adjacent comment (`_m`, `_seconds`,
  `_ticks`, `_deg`, `_rad_per_sec`, `_fraction`).
- A number that can be negative or unset has an explicit documented sentinel.
- A nested block is preferred over a long flat namespace only when it groups one
  technique. `techniques.dash.optional_chance` is preferred over
  `technique_dash_optional_chance`.
- Arrays keep their existing order and meaning. `weapon_cycle` and
  `weapon_visit_shots` are not reordered by a tuning edit.

The comment-preserving writer is `devscripts/npc-tune.py`:

- `npc-tune.py show [profile]` prints the global value, resolved value, and
  source layer.
- `npc-tune.py set <profile|tier:name|global> <path> <value>` replaces the
  scalar token for an existing key, inserts a new key inside the target object,
  or creates the missing parent object blocks for a nested path.
- It handles profile entries that are followed by a comma in the `profiles`
  array and one-line empty `{}` blocks without rewriting the surrounding file.
- It validates the patched text with `devscripts/jsonc.py` before writing.
- It writes atomically and refuses on an ambiguous target, parse failure, or
  unsupported value.
- It never reorders existing keys and never removes comments.

The in-game terminal command `npc_move_status` is read-only for
`behavior-profiles.json`. The terminal write path remains limited to the
write-safe `config/npc-difficulty.json` global fallback.

### 17.5 Startup with missing or invalid skill tiers

The tier baselines are data, not compiled-in defaults. At startup:

- If `skill_tiers` is missing, empty, or invalid, the process logs a fatal
  configuration error naming the file and missing tier, and does not synthesize
  a tier from compiled-in numbers.
- Profiles that reference a missing tier keep their neutral field values and an
  `npc.config.rejected` record names the profile and missing tier.
- A live reload that becomes invalid keeps the last valid registry. The process
  does not partially apply a broken tier table.

This is deliberate: a missing tier is a content error, not a reason to silently
change every NPC's competence.

### 17.6 Literal gate baseline

`devscripts/check-npc-tuning-literals.py` starts with a checked-in baseline at
`config/coverage/npc-tuning-literals.json`.

- The baseline records the existing gameplay literals that are not yet migrated
  in Phase 1 (initially utility/targeting scoring and other Phase 2 values).
- A new gameplay literal that is not in the baseline fails the gate.
- Removing a baseline entry is expected as values migrate; adding one requires a
  review note and an issue id in the baseline record.
- Structural/math exemptions are explicit in the same file and name the reason.

### 17.7 Phase 1 tuning inventory

`docs/specs/npc-behavior/npc-tuning-inventory.md` lists every Phase 1 value, its
current source location, config owner, default, units, and migration status. It
is the human checklist for this rule. A value missing from the inventory is a
spec gap, not an acceptable hidden literal.

## 18. Level-aware navigation (2026-12-03)

Status: active navigator contract. In payload, the objective is the cart; an
off-level enemy is not a navigation goal. R-PAYLOAD-NPC-02 and R-PAYLOAD-NPC-03
own the objective-level behavior; this section owns the navigator's 3D arrival
and climb/drop mechanics.

NPCs must treat the world as 3D when deciding whether a goal is reached. The
current navigator uses planar distance only and reports a target 40-60 m above
or below as `replan_reason="finished"`; the actor then walks at the wrong Z.
That is a navigation defect, not a target-selection preference.

Rules:

1. **Arrival is 3D.** A goal is reached only when planar distance is within the
   planar tolerance **and** `abs(goal.z - actor.z)` is within
   `techniques.navigation.goal_arrival_vertical_m`.
2. **A cached path is complete only when its endpoint is on the goal's level.**
   An endpoint Z difference above `level_mismatch_m` is not completion.
3. **No planar-only finish.** Horizontally inside tolerance but vertically
   outside it must produce a vertical step or a replan, never `finished`.
4. **Explicit vertical intent.** The navigator reports `up`, `down`, or `none`.
5. **Up:** use the existing climb-step search, bounded by
   `max_climb_step_rise_m` and the actor's legal jump/dash/rocket reach.
6. **Down:** add a drop-step search. Route to a reachable lower surface toward
   the goal, then use the existing drop/down-dash traversal.
7. **Stacked floors:** do not skip the only vertical link as an "unreachable
   stacked floor"; keep it as a traversal target.
8. **Route quality:** a route that ends on a different level than the goal is
   rejected in favor of a vertical step or a replan.
9. **No invented routes:** disconnected levels report no route; do not
   fabricate a path through solid geometry.
10. **Evidence:** emit `npc.nav.level-mismatch` with actor, goal, waypoint,
    plan endpoint, nearest surface, delta, chosen direction, and reason. Rate
    limit it to 1 Hz per actor.

**How to do level-aware navigation (design, 2026-12-06):**

Use one navigator. The goal carries its level; the navigator chooses the path.

1. **Whole-map route first.** A complete Recast corridor to the goal polygon is
   authoritative. If it is partial, reject it as completion. This is already the
   whole-map/tile-stitch contract above.
2. **Authored spine when one exists.** If the objective has an authored path
   (payload cart route, escort route), the path is the vertical spine. Project
   the actor onto the route, choose the nearest route point at the actor's level
   (or the nearest reachable entry), and advance along the route toward the
   objective. This is the payload behavior in R-PAYLOAD-NPC-03.
3. **Stacked-surface graph for generic maps.** Use the existing
   `NpcNavGraph` stacked-surface A* with explicit walk/jump/drop/ledge links.
   A level change is legal only when a link exists and the actor's legal
   jump/dash/rocket/drop reach covers it. Do not invent a path through geometry.
4. **Rendezvous, not chase.** For a moving objective, target where it will be
   (`objective distance + objective speed * ETA`), not its current point. This
   avoids arriving behind it forever.
5. **Bounded replanning.** Plan on goal move, route empty, real blocked/progress
   failure, or navmesh version change. Never query Recast for a zero-distance
   goal and never replan every tick. Use the existing plan token budget.
6. **Technique selection is separate.** The navigator supplies the next 3D
   waypoint and its level delta; the traversal owner selects walk/jump/drop/
   dash/rocket/ledge. Rejoin may raise the optional technique chances, but it
   does not add a new movement system.

New evidence for this design: `npc.nav.route-progress` (1 Hz per actor) with
actor, goal, route id, route entry distance, current route distance, rendezvous
distance, level delta, and path state. Existing `npc.nav.result`,
`npc.nav.level-mismatch`, `npc.climb-step`, and `npc.drop-step` keep their
contracts.

### 18.1 Payload route-link contract (B3, proposed)

Status: proposed. Owner split: `server-gamemode.cpp` derives the link data;
`npc-nav-graph.*` / `recast-navigation.*` (Lane C) inserts and queries it;
`npc-navigator.cpp` / `npc-traversal.cpp` filter by actor capability.

The payload cart route is the vertical spine, but consecutive route points do
not carry a traversal technique. A global height clamp was measured twice and
rejected: run `20261206_210537` (8.81 m) and `20261206_213459` (13.8 m) both
produced zero `npc.climb-step` and worse occupancy. The route needs explicit
links.

A link is built for each consecutive enabled route pair:

`{ routeIndex, from, to, technique, maxRiseM, maxDropM, gapM, confidence }`

`technique` is one of `walk`, `jump`, `dash-jump`, `rocket-jump`, `drop`, or
`slope`. The derivation samples the actual collision/world surface along the
segment and the actor-independent geometry; it must not branch on a map name.
A link with no legal surface or no capability match is missing, not invented.

Ordering and failure:

1. Build/rebuild the link array when the route, map, or relevant geometry
   changes; keep the last valid array during a rebuild.
2. A planner may cross a link only when the technique is in the actor's
   capability set and the rise/drop/gap is inside its numbers.
3. No plan may end at a non-traversable waypoint. If no legal link reaches the
   cart level, emit `npc.nav-gap` with the route index and the missing technique.
4. The link array is data; it does not add a second movement system or a
   per-map shortcut.

Acceptance: a pinned `mimita-pipes` payload run plans to the cart floor through
legal links, or emits `npc.nav-gap` with the route index/technique; no actor is
left at a non-traversable waypoint; `npc.climb-step` / `npc.drop-step` still
show the chosen technique.

Open decisions (Lane C): header ownership and graph insertion API; rebuild
cadence; whether links are stored per route index or per authored point pair;
how link confidence is surfaced.

Physical compatibility:

- Down-dash into a normal slope is intentionally allowed to launch; do not add
  safety logic that removes it (`docs/specs/movement/movement.md`).
- `flat` authored surfaces suppress slope launch; respect the resolved surface
  type (`docs/specs/movement/surface-traversal.md`).
- Air strafe remains airborne-only.
- The host still owns collision, physics, and the fixed 60 Hz tick.

Evidence contract:

| Event | When | Fields | Proves |
|---|---|---|---|
| `npc.nav.level-mismatch` | horizontal arrival with remaining vertical error, 1 Hz per actor | actor, goal, waypoint, plan endpoint, nearest surface, delta, direction, chosen step | the vertical error and the chosen correction |
| `npc.nav.goal-reached` | goal reached | actor, goal, planar distance, vertical delta, tolerance | arrival required both axes |
| `npc.movement-decision` | 1 Hz per actor | goal, nav height delta, position, velocity, path state | the actor actually moved toward the goal level |
| `npc.climb-step` / `npc.drop-step` / `npc.rocket-jump` | on a vertical step/launch | rise/level delta, jump reach, origin, goal | the vertical traversal path used |

Bad/inaccuracy indicators:

- `replan_reason="finished"` or `npc.nav.goal-reached` with vertical error above
  `level_mismatch_m`;
- an actor pacing at the same X/Y for a full window while the goal is on another
  level;
- a route endpoint on a different level than the goal;
- an invented route through solid geometry.

Acceptance:

- On mimita-pipes, an NPC whose target is on another level routes to a ramp,
  drop, or climb and reduces `abs(goal.z - actor.z)`.
- No `npc.nav.goal-reached` or `replan_reason="finished"` remains when the
  vertical error is above `level_mismatch_m`.
- `npc.nav.level-mismatch` appears only when no legal route exists.
- Client and server agree on the resolved surface and the actor's level.

## 19. NPC observation telemetry and journal budget (2026-12-06)

Status: active target contract. Applies to NPC observation in every mode;
payload adds cart/route fields. Owner: npc-behavior; host writer in
`src/network/server-npcs.cpp` and `src/network/server-gamemode.cpp`.
Implementation and proof: `issue-879697346dab`. Behavior proof remains
`issue-676d43d88c5a`.

The visible payload run `20261206_015110_01` produced 100 MB-class journals in
seven minutes for 24 NPCs. The facts needed to explain the behavior were present
but unreadable: 22/24 NPCs were 2-60 m below the cart at the end, 711/788 shots
were fired from below it, target median was 119 m from the cart, 109 return-end
events were >50 m from it, and tick p50/p95/p99 were 30.3/65.2/80.7 ms. The
journal was dominated by repeated per-tick, per-query, per-shot, per-technique,
and per-collision records with repeated JSON keys.

The contract is a three-tier journal:

1. **Semantic tier** - 1 Hz or change-edge facts that answer where, what goal,
   what target, what path state, and why it failed.
2. **Batch tier** - one `npc.window` event per second with a fixed column list
   and one row per living NPC, so keys are not repeated per actor.
3. **Debug tier** - per-tick/per-shot/per-pellet/verbose traces are off by
   default and kept only in a short per-actor ring buffer, dumped on a
   reversal/corner-stuck/crash or an explicit deep-dive query.

### R-NPC-TELEMETRY-01 - Tiered journal and size budget

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | all NPC modes | npc-behavior; `src/network/server-npcs.cpp` | - | 2026-12-06 |

The default journal MUST contain only the semantic tier, the batch tier, and
failure-window dumps. Per-tick movement/collision traces, per-shot/per-pellet
records, and per-query route dumps MUST be verbose-only and MUST NOT be emitted
by default. Keep a ring buffer of the last `npc_ring_seconds` per actor and dump
it only when a reversal/corner-stuck/crash event fires or a deep-dive command
asks for it. Every run MUST report its journal bytes/minute, events/second, and
top event types by count and bytes.

Numbers: `proposed: npc_journal_mb_per_minute` = 1.5,
`proposed: npc_window_hz` = 1, `proposed: npc_ring_seconds` = 20,
`proposed: npc_deep_slice_seconds` = 10,
`proposed: npc_reversal_net_m` = 1.0,
`proposed: npc_reversal_window_s` = 10,
`proposed: npc_stuck_progress_m` = 0.5
(`config/debuglogger.json` `telemetry` block; the budget is launch-time policy
like `storage_limits`).

Good events: `npc.telemetry-window` with bytes, events_per_second,
window_bytes, top_types; `npc.window` row count equals living NPC count.
Bad events: `npc.telemetry.budget-exceeded`; a per-shot or per-tick flood in the
default profile; a 5-minute run that exceeds the budget; a missing `npc.window`.
Falsifier: a 5-minute, 24-NPC, visible run exceeds 1.5 MB/min or an agent cannot
answer where each NPC is from the journal.

Pending: issue-879697346dab

### R-NPC-TELEMETRY-02 - Batched `npc.window`

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | all NPC modes | npc-behavior; `src/network/server-npcs.cpp` | payload.npc-home as a separate per-actor sample | 2026-12-06 |

Emit one `npc.window` event per second. The event carries a fixed `cols` header
once and one row per living NPC for that tick. Payload fills the route/cart/dz
columns; non-payload modes use sentinels. Rows MUST NOT repeat field names.
Required columns:

`tick,id,team,x,y,z,vx,vy,vz,route,route_total,cart,dz,in_volume,goal,target,target_distance,path_nodes,path_index,blocked,replan,reversals_10s,net_2s,flags`

`route`/`route_total`/`cart`/`dz`/`in_volume` are payload fields; use `-1` or `0`
when not applicable. `reversals_10s` counts direction reversals with net
displacement under `proposed: npc_reversal_net_m` in a 10 s window.
`net_2s` is net displacement over 2 s. `flags` is a bitmask for at-cart,
returning, path-blocked, target-visible, and target-in-leash.

Numbers: schema only; the rate is `proposed: npc_window_hz` from
R-NPC-TELEMETRY-01. No per-actor numeric literal is added.

Good events: `npc.window` at 1 Hz with one row per living NPC and a stable
column header; the table can be rendered without parsing per-actor objects.
Bad events: 24 separate per-actor objects with repeated keys; a missing or
duplicated actor row; more than one window per second; a column order change
without a schema version.
Falsifier: a 60 s window does not contain one row per living NPC per second.

Pending: issue-879697346dab

### R-NPC-TELEMETRY-03 - Change-edge failure and decision events

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | all NPC modes; payload fields where present | npc-behavior; `src/npc/npc.cpp`, `src/network/server-gamemode.cpp` | per-shot/per-query analysis records | 2026-12-06 |

Add the following bounded events. They explain the batch table; they do not
repeat it.

- `npc.target-decision` (change-edge when the target changes, or 1 Hz while a
  target exists): actor, tick, target, reason, candidate_count,
  target_cart_distance, target_level_delta, rejected_off_level,
  rejected_out_of_leash, rejected_no_los. This is the record that explains why a
  target 119 m from the cart was chosen.
- `npc.path-progress` (change-edge: waypoint index or blocked/replan change;
  the batch `npc.window` already carries the 1 Hz route/cart/dz/path columns, so
  a per-second copy would duplicate them): actor, tick, route, route_delta,
  cart, dz,
  waypoint_index, path_nodes, progress_mps, blocked_reason, replan_reason.
- `npc.reversal` (change-edge): actor, tick, position, route, cart, dz,
  reversals_10s, net_2s, previous_direction, new_direction, blocker.
- `npc.corner-stuck` (change-edge): actor, tick, position, route, cart, dz,
  path_waypoint, blocker, seconds_without_progress, last_10s_positions[].
- `npc.engage-summary` (1 Hz): actor, tick, shots, hits, shots_from_below,
  denied_shots, denied_reason, target_distance, target_level_delta.
- `npc.telemetry-window` (1 Hz): bytes, events_per_second, window_bytes,
  top_types[], budget_exceeded.
- `payload.cart-summary` (1 Hz): cart position, speed, distance, attackers,
  defenders, in_box, blocked, percent.
- Extend `npc.fire-gate` with `in_volume`, `self_level_delta`,
  `target_level_delta`, `leash`, and a single `reason`. This is required because
  the visible run proved the goal gate did not stop fire from below the cart.

Numbers: each event's rate is declared above; thresholds reuse
`proposed: npc_reversal_net_m`, `proposed: npc_reversal_window_s`, and
`proposed: npc_stuck_progress_m` from the telemetry contract.

Good events: each event at its declared rate; `npc.corner-stuck` identifies the
actor, route distance, cart distance, level delta, and blocker; `npc.reversal`
and `npc.engage-summary` explain the observed back-and-forth and shots from
below.
Bad events: `npc.corner-stuck` without a blocker or route distance; a reversal
without previous/new direction; `npc.engage-summary` missing `shots_from_below`;
`npc.target-decision` omitting rejected reasons.
Falsifier: a run with 7 reversals/10 s has no `npc.reversal` or
`npc.corner-stuck` record.

Pending: issue-879697346dab

### R-NPC-TELEMETRY-04 - Observer bundle and query tools

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | agent/human observation | npc-behavior; `devscripts/events-query.py`, `devscripts/npc-observe.py` | raw-journal grep as the primary workflow | 2026-12-06 |

`events-query.py --run <id> --stats` reports event counts and bytes by type,
events/second, and the top event types. `npc-observe.py --run <id> --preset
<payload-cart|npc-targeting|npc-stuck|npc-combat> --bundle <dir>` writes:

- `summary.md` - the story: per-actor route, cart distance, level delta, goal,
  target, path state, reversals, stuck reason.
- `actors.csv` - one row per NPC for the selected window.
- `topdown.txt` and `topdown.html` - X/Y map with route, cart, NPC dots, trails.
- `route-profile.txt` - route distance vs height, showing who is above/below.
- `events-10s.jsonl` - only the failure window.
- optional `screenshot.png` captured at the same tick.

The bundle MUST answer, for every living actor: where it is, what it is trying
to do, whether it is at/above/below the cart, whether it is reversing, and the
first blocker/reason. A visible-behavior test remains visible; headless is not
visual acceptance (see `docs/specs/README.md`).

Numbers: the bundle keeps `proposed: npc_deep_slice_seconds` from
R-NPC-TELEMETRY-01; no new numeric literal is added.

Good events: bundle files exist; `summary.md` and the actors table agree with
`npc.window`; the route profile shows the off-level actors; an agent can name the
stuck actor from the bundle.
Bad events: missing bundle; summary disagrees with the event table; no stuck
actor named when `reversals_10s` is high; the agent must read the raw 100 MB
journal to answer.
Falsifier: an agent cannot answer "where is each NPC and why is it stuck" from
the bundle alone.

Pending: issue-879697346dab

### R-NPC-TELEMETRY-05 - Retire duplicate and noisy records

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | all NPC modes | npc-behavior; `src/network/server-npcs.cpp`, `src/network/server-gamemode.cpp` | separate `payload.npc-home` samples and full per-NPC cart traces | 2026-12-06 |

Fold duplicate and noisy records into the tiered journal:

- `payload.npc-home` folds into `npc.window`; do not emit both per actor per
  second.
- `payload.cart-trace` keeps the cart summary and a compact per-NPC array
  (`id`, `dz`, `in_volume`, flags); detailed capsule/grounding/velocity moves to
  `npc.window` or the verbose tier.
- `npc.technique`, `npc.nav.result`, `npc.movement-commitment-created`,
  `npc.collision.fall-sample`, `npc.slope-probe`, `npc.payload-role`,
  `npc.attack-gate`, and `npc.pursuit-state` are change-edge/1 Hz or verbose-only.
  They must not dominate the default journal.
- No per-shot/per-pellet records; use `npc.engage-summary`.
- No per-tick movement trace in the default profile; use the ring buffer.

Numbers: no new numbers; the budget and rates come from R-NPC-TELEMETRY-01.

Good events: `events-query --stats` shows no retired type in the top five by
bytes; `npc.window` is the largest recurring semantic record.
Bad events: a retired type still dominates; duplicate `payload.npc-home` and
`npc.window`; a per-shot flood in the default profile.
Falsifier: `events-query --stats` shows a retired type as the largest source.

Pending: issue-879697346dab

### Existing owners / reuse map (2026-12-06)

| Quantity | Owner |
|---|---|
| batched `npc.window`, `npc.telemetry-window`, reversal/stuck history | `src/network/server-npcs.cpp` (`emitNpcObservationWindow`, `npcTelemetrySettings`) |
| telemetry config (`debuglogger.json` `telemetry` block) | DLL-side loader in `server-npcs.cpp`; the EXE logger keeps `storage_limits` |
| payload route distance and return latch | `server-gamemode.cpp` `serverPayloadRouteDistance`, `serverPayloadReturnActive` |
| cart summary and trimmed cart trace | `server-gamemode.cpp` payload tick |
| stats and observer bundle | `devscripts/events-query.py` (`iter_records`), `devscripts/npc-observe.py` |
| logging categories and budget values | `config/debuglogger.json` `telemetry` |

### Implementation status (2026-12-06)

Landed: `npc.window`, `npc.telemetry-window`, `npc.path-progress` (change-edge),
`npc.reversal`, `npc.corner-stuck`, `payload.cart-summary`; `payload.npc-home`
folded; `payload.cart-trace` per-actor rows trimmed to `id/dz/in_volume/flags`;
`events-query.py` bytes/min and `iter_records`; `npc-observe.py` bundle.

Module boundary: `StructuredLogger` is resident (EXE) and is not part of the
hot DLL link, so new logger symbols and `ioStats` are not safely callable from
`server-npcs.cpp`. The window reads the `telemetry` block through a DLL-local
mtime-cached loader, measures whole-journal bytes by summing `events*.jsonl`
under `MIMITA_EVENTS_FILE`, and emits `top_types` as an empty array with
`details_source="events-query.py --stats"`. Events/second and per-type byte
rankings come from the offline analyzer; exporting counters across the EXE/DLL
boundary is a cold ABI change and is not part of this slice.

Cadence: `npc.window` fires at the existing 60-tick budget boundary, so its wall
period follows the server tick rate. On the loaded 24-NPC run
`20261206_202843` (generation 1078) the median window was 1.25 s (~48 Hz), and
`npc.window` rows still matched living NPCs exactly. The 1 Hz wall cadence is a
60 Hz consequence, not an independent timer (R-NPC-SERVER-60HZ-01 owns it).

Pending with an owner:

- `npc.target-decision` and `npc.engage-summary` need the target-selection
  rejection counts and per-actor shot/hit counters that live in
  `src/npc/npc.cpp`/`npc-utility.*` (Lane B `npc-arrival`). Proposed, not
  duplicated by the host writer.
- The 1.5 MB/min budget is not met by the NPC slice alone. Measured on run
  `20261206_170635` (24-NPC payload, server journal 1,442 MB / 60.6 min =
  23.8 MB/min): `npc.technique` 262 MB, `npc.movement-metric` 141 MB,
  `server.projectile.tick-cost` 131 MB, `anim.state.changed` 131 MB,
  `collision.capsule-world.solve` 68 MB, `npc.nav.result` 68 MB. Folding
  `payload.npc-home` and trimming `payload.cart-trace` removes ~68 MB/h
  (about 1.1 MB/min). Reaching 1.5 MB/min needs the per-tick families demoted
  by their owners (B: `npc.technique`/`npc.movement-metric`/`npc.nav.result`;
  C: `server.projectile.tick-cost`; client: `anim.state.changed`).

### Acceptance

- A 5-minute, 24-NPC, visible `mimita-pipes` payload run stays within the
  journal budget.
- `npc.window` has one row per living NPC per second.
- `npc.target-decision`, `npc.path-progress`, `npc.reversal`,
  `npc.corner-stuck`, `npc.engage-summary`, and `npc.telemetry-window` are
  present at their declared rates.
- `events-query.py --stats` lists the top event types by count and bytes.
- `npc-observe.py --bundle` produces the summary, actors table, top-down map,
  route profile, and 10 s slice.
- The summary identifies a stuck actor with route distance, cart distance, level
  delta, reversal count, and blocker.
- No per-shot/per-pellet/per-tick flood appears in the default profile.

## Whole-map static navigation and route completeness (2026-12-04)

Measured failure: run `20261204_023526`, game DLL generation 1017, map
`dust2cyberiav4`, mode `funcounterstrike`. T NPCs selected a bombsite and held
`goal=MoveToObjective` with `objective_known=true`, but all 4,108 successful
`npc.nav.result` routes had a median length of 8.8 m and a maximum of 44.6 m
regardless of goal distance; T spawn to site A returned a 10.6 m route for a
292 m goal. T actors stalled at x ≈ -705 for 120 s and replanned `finished`
into the same stub. Root cause: the tiled Recast bake did not apply a tile
border, so every 32 m tile eroded its own edge and no two tiles shared a poly
edge; Detour then returned `DT_PARTIAL_RESULT` corridors that the navigator
accepted as complete.

Rules:

1. **One whole-map mesh per static map.** Build once at map start from the
   static collision set and reuse it for every query. A static map has
   `world_mode: "static"` and no streamed chunks. Keep the bake off the fixed
   tick (async prewarm); never bake inside gameplay.
2. **Stitched tiles.** A tiled bake must use `borderSize = walkableRadius + 3`,
   expand the per-tile build bounds by `borderSize * cs` in the horizontal
   axes, pass the border to region building, and let contour building strip
   the pad. A tile that cannot build is reported, not silently skipped.
3. **A route is complete only if it reaches the goal polygon.** The query
   result must identify a partial corridor (`DT_PARTIAL_RESULT`, last polygon
   different from the destination polygon, or straight-path endpoint farther
   than the arrival tolerance from the projected goal). A partial corridor is
   not authoritative and must not set `recastAuthoritative`.
4. **Fallback is explicit.** When Recast cannot produce a complete route, the
   custom planner and the existing climb/drop step chain own the route; the
   actor must not walk a stub and report `finished`.
5. **Connectivity is verified at startup.** After adopting the baked mesh,
   query every team spawn to every objective (bomb site, payload cart origin)
   and record the result. A static map with an unreachable objective is a
   loud, rate-limited defect; it is never silent.
6. **Vertical goals use the same rule.** A route whose endpoint is on a
   different level than the goal is incomplete; use climb/drop/off-mesh links
   and report the chosen vertical step.

Evidence contract:

| Event | When | Fields | Proves |
|---|---|---|---|
| `npc.navmesh.bake-success` | prewarm/adopt | navmesh_polys, walkable_triangles, triangle_count, build_ms, tile_count, linked_tiles, connected_components | a usable mesh exists |
| `npc.navmesh.connectivity` | once after adopt, and on map change | from, to, reachable, path_length, straight_distance, polygon_count | spawns can reach objectives |
| `npc.nav.result` | per sampled query | path_length, straight_distance, polygon_count, complete | the returned route length matches the goal |
| `npc.nav.partial-route` | partial corridor returned | actor, destination, path_length, straight_distance, polygon_count, failure | the planner rejected a stub |
| `npc.rush` | 5 s while objective rush is active | goal, distance_m, path_state, path_nodes_remaining, last_replan_reason | the actor actually closes on the objective |

Bad/inaccuracy indicators:

- a successful route whose `path_length` is bounded by one tile diagonal
  (32√2 m) on a longer goal;
- `path_length / straight_distance < 0.5` for a goal above ~50 m;
- a partial corridor for an **objective** goal (chosen bomb site, planted bomb,
  or cart level) on a static map;
- `replan_reason="finished"` while the actor is more than one goal tolerance
  from the goal;
- an actor holding position for 10 s with `objective_known=true` and
  `goal=MoveToObjective`.

Partial corridors for chase or off-level goals are expected on a map with
props and stacked floors; they must be rejected as authoritative and followed
by a climb/drop step, not silently adopted.

Acceptance:

- Canary: the startup long-route check (approximately 90 m) returns a route of
  at least 85 m.
- `dust2cyberiav4` FunCS: T spawn to the chosen site returns a route within
  1.5× the straight-line distance; a living T reaches the site within 25 s of
  round live; no partial corridor is returned for the chosen-site route.
- `mimita-pipes` payload: attackers enter the cart interaction box at each
  elevated route level; climb/drop events name the level change.
- Bake remains async; `npc.navmesh.bake-success` is present and no
  `npc.tick-cost` bake spike appears in a live tick.

Verified 2026-12-04 (run `20261204_033354`, generation 1019,
`dust2cyberiav4` FunCS): `npc.navmesh.bake-success` reported
`connected_components=1`, `tile_count=138`, `linked_tiles=138`;
`npc.navmesh.connectivity` was reachable for both team spawns to both sites
(T spawn→A 395.7 m path for 321.0 m straight, ratio 1.23); sampled routes were
complete with median `path_length` 190.1 m (max 389.2 m) and a median
path/straight ratio of 1.21; round 1 ended with a T plant on site A and an NPC
CT defuse. Run `20261204_033731` on `mimita-pipes` baked 216/216 linked tiles
(one component), answered every attacker/defender spawn→cart/route query as
reachable (attacker spawn→route_16 317.5 m for 103.6 m straight), and pushed
the cart from z=843.1 to z=882.9 (checkpoint 8 of 20) with 251
`npc.rocket-jump` and 20 `npc.drop-step` events.

## Decision log

- 2026-12-20 — R-NPC-MOVE-01: generic server-Luau NPC movement input.
  `npc.set_move_input(actor_id, input)` accepts bounded raw input (`x`,`y`,
  `jump`, `dash`, `down_dash`, `sprint`, `crouch`, `duration_seconds` in
  (0, 30]) and a unique `decision_id`; while active the script input replaces
  the native movement decision boundary in `updateOneNpc` without calling
  `NpcBrain::decide`/behavior presets, and native reports `npc.move-input.applied`
  plus a one-shot `npc.move-input.outcome` with path/net displacement.
  Rejected alternatives: reusing `npc.request_goal` (a goal only picks a
  destination through the native navigator and still depends on preset
  navigation policy; it cannot express raw per-tick movement, jump, dash or
  direct displacement), adding fields to the public `Npc` struct (requires
  recompiling ~100 hot-module dependents; a per-actor side table in `npc.cpp`
  keeps the hot header stable), and putting input as attack/action bytes on the
  existing behavior module (keeps the legacy preset contract). Falsifier: live
  movement-script edit changes the direction of actual displacement for the
  same living actor id without rebuild/respawn; mutation fails; restore passes.
  Context: `issue-b3d7a9a0efb8`, user context 2026-12-20.
- 2026-12-19 — R-NPC-GOAL-01: the first proven migration slice is one live
  Luau navigation goal on one living NPC. Kept the existing
  `npc.request_goal` capability and native `NpcSystem::requestGoal` owner,
  added per-actor decision identity (`decision_id`, `source_hash`), visible
  rejection (`luau.world.npc_goal.rejected`), one arbitration point that reports
  mode-goal preemption (`npc.goal.outcome` `preempted`) instead of silently
  replacing a script goal, expansion of the `npc.goal-changed` change edge to
  source/decision/position, and a one-shot `npc.goal.outcome`
  (`reached`/`expired`/`superseded`/`cleared`/`preempted`). Rejected
  alternatives: a new parallel decision event/API (duplicates the existing
  capability and registry entry); letting the script override an explicit mode
  objective (breaks objective authority); clearing a mode override silently
  (hides stale script intent); logging per-tick goals (event flood, and 1 Hz
  movement snapshots already exist). Falsifier: a live script edit changes the
  accepted goal, native goal change and reached outcome for the same living
  NPC without rebuild/respawn, invalid edits keep the prior hash, and a wrong
  goal mutation fails the reached assertion. Context:
  `issue-b3d7a9a0efb8`, `ctx-892917164b79`.
- 2026-12-15 — Human movement recordings are fixed-tick demonstrations and
  regression references, not absolute input/position scripts for live NPCs.
  Luau uses annotated intent and varied demonstration contexts to author
  reusable, state-conditioned skills; runtime policies select and adapt them to
  current goals, route facts, motion state, contact and ability availability.
  Physical execution remains on shared native systems. Falsifier: with a
  changed start/goal/world, an NPC blindly follows the recorded coordinates or
  cannot choose another reachable route. Context: `issue-b3d7a9a0efb8`.
- 2026-12-14 — Every NPC policy decision across every mode belongs to server
  Luau, including goals, navigation choices, perception policy, target and
  weapon selection, combat intent, movement techniques, recovery, team behavior,
  dialogue, emotion and archetype composition. C++ supplies actor lifecycle and
  identity, bounded world facts, generic validated actions, and shared
  authoritative physics/combat/network/presentation. Existing native policy is
  migration debt and must be mapped then removed after script-backed runtime
  proof. Rationale: live script edits let designers iterate without C++ relink
  and let one generic capability surface compose very different enemies and
  modes. Falsifier: a policy edit requires a C++ change/relink, or a Luau
  revision cannot be causally joined to its decision, executed action and
  observed outcome. Context: `issue-b3d7a9a0efb8`.

- 2026-12-06 — Payload NPCs always run from their map spawn and never respawn
  or redeploy at the cart. Rejoin uses the authored route and movement
  techniques; long spawn-to-cart runs are accepted. Context: user request
  (2026-12-06); issue `issue-676d43d88c5a`.
- 2026-12-06 — Payload combat gating is authoritative at the fire path, not only
  at the utility goal. `NpcCombat::tryFire` requires the shooter and target to be
  on the cart level band and inside the engage leash with LOS; denials emit
  `npc.fire-gate` and `npc.fire-blocked`. R-PAYLOAD-NPC-02. Return is a latched
  episode in `server-gamemode.cpp` (enter clearly off-level/out-of-volume, end on
  arrival or death, 90 s route re-plan) so it no longer toggles on the level
  band. R-PAYLOAD-NPC-03. The finally-selected aim target is filtered to the same
  cart leash/band, so focus/retaliation/module/proximity cannot aim far from the
  cart. Implemented by `issue-676d43d88c5a`; visible proof pending. Context
  `ctx-f5fea0a676ca`.
- 2026-12-06 — NPC observation uses a tiered journal: a 1 Hz `npc.window`
  batch with one row per living NPC, change-edge decision/failure events, a
  20 s per-actor ring buffer for verbose detail, and a 1.5 MB/min budget.
  `payload.npc-home` folds into `npc.window`; per-shot/per-pellet/per-tick and
  per-query detail is verbose-only. An observer bundle (`events-query.py`,
  `npc-observe.py`) turns a run into a summary, actors table, top-down map,
  route profile, and 10 s slice so an agent can answer where each NPC is and why
  it is stuck. Context `ctx-c2919b677fdb`; issue `issue-879697346dab`.
- 2026-12-06 — NPC observation telemetry implementation choices (issue
  `issue-879697346dab`). (1) Budget, window rates, and the reversal/stuck
  thresholds live in the `config/debuglogger.json` `telemetry` block and are
  read by a DLL-local mtime-cached loader in `server-npcs.cpp`, because
  `StructuredLogger` is resident (EXE) and its config is not linkable from the
  hot module; the budget remains run policy, not a per-tick toggle.
  (2) Reversal/net-displacement history is a
  telemetry-only side table in `server-npcs.cpp`, not new `Npc` fields, so the
  simulation layout and Lane B's files stay untouched. (3) `npc.path-progress`
  is change-edge, not 1 Hz, because `npc.window` already carries the same
  route/cart/dz/path columns at 1 Hz (R-NPC-TELEMETRY-05 one-source rule).
  (4) Per-type byte rankings are produced by `events-query.py --stats` rather
  than a C++ counter: the hot module cannot link new resident-logger symbols,
  and adding fields to `structured-log.h` would force a 378-source rebuild for a
  telemetry field. `npc.telemetry-window` therefore carries bytes/events/MB/min
  and an empty `top_types` with `top_types_source`. Falsifier: `npc.window` is
  absent, or a required column repeats a quantity another event already owns, on
  the next pinned payload run.
- 2026-12-06 — Objective commitment owns movement; combat owns aim. In payload,
  the cart's current position is every living NPC's home target with a nominal
  0.0001 m epsilon; normal physics resolves the crowd; there is no press force or
  ring slot. Combat is local to the cart floor and engage leash; all defenders
  contest; off-level NPCs return via the authored route and movement techniques.
  Focus is aim-only in objective modes. This supersedes the 2026-11-08 payload
  role note and the payload exception to section 15. Context
  `ctx-ebdc649f8ee8`; issues `issue-676d43d88c5a`, `issue-a2f28921218c`.
- 2026-12-06 — Level-aware navigation treats the goal level as part of the goal.
  If an objective has an authored path, use it as the vertical spine: project
  the actor, choose the nearest same-level entry, and advance toward a
  rendezvous ahead of the moving objective. Generic maps use the stacked-surface
  graph with explicit climb/drop/jump links. Replanning is bounded; no per-tick
  Recast and no zero-distance query. Context `ctx-4d6ee279eca6`; issue
  `issue-a2f28921218c`.
- 2026-12-04 — Static maps use one whole-map stitched Recast mesh queried once
  per route; partial Detour corridors are not authoritative; startup
  connectivity is verified from every spawn to every objective. Context
  `ctx-5d54e980011d`; issue `issue-b18e63894585`.
- 2026-12-13 — All NPC behavior decisions are authored in server Luau and call
  the shared C++ capability base; C++ validates and executes actions but does
  not choose NPC policy. Existing `behavior-profiles.json` and
  `npc-difficulty.json` remain tuning data consumed by Luau; physical movement
  values remain in `config/movement/*.json`. This supersedes the 2026-12-03
  decision that C++ owns NPC decisions. Context: `issue-b3d7a9a0efb8`.
- 2026-12-03 — Historical decision: NPC decision logic was assigned to C++
  with tunable numbers in JSON and movement-technique arbitration in the hot
  `npc-behavior` module. Superseded 2026-12-13 by the Luau policy contract
  above. Earlier evidence and implementation work remain historical context;
  they do not define the desired owner.
- 2026-12-03 — NPC navigation arrival is 3D: planar tolerance plus vertical
  tolerance, no planar-only `finished`, explicit up/down intent, climb and drop
  steps, and `npc.nav.level-mismatch` evidence. Context
  `ctx-39fdb05965b5`; issue `issue-efeaa9effcc3`.
- 2026-12-03 — Phase 1 literal migration covers skill tiers, movement
  techniques, traversal, combat cadence, and navigation. Utility/targeting
  scoring stays in the literal-gate baseline and migrates in Phase 2. Context
  `ctx-3580499d7481`; issue `issue-efeaa9effcc3`.
- 2026-12-03 — Human editing is first-class: `behavior-profiles.json` stays
  comment-bearing JSONC, the comment-preserving writer is
  `devscripts/npc-tune.py`, and the in-game terminal is read-only for that file.
  Context `ctx-3580499d7481`; issue `issue-efeaa9effcc3`.
- 2026-12-03 — An elite profile with a non-zero optional rocket-jump chance
  must carry a rocket-family weapon in its role loadout. `elite_npc` uses
  `elite_arsenal`; the optional move is unreachable without that authored
  weapon, and no code path invents one. Issue `issue-efeaa9effcc3`.

