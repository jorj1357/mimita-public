# Cold handoff: generalized NPC behavior authored and live-edited in Luau

**Primary issue:** `issue-b3d7a9a0efb8` — Redesign melee and Lua-authored NPC combat behavior  
**Related architecture issue:** `issue-495b31431059` — Lua-first game architecture  
**Mode-specific existing issues:** see the ownership table below.  
**Status:** planning and source review only; no implementation or current runtime proof is claimed.

## Outcome the user wants

The user wants NPC behavior to be authored in `.lua`/Luau files and editable
while the game is running. A changed script should change an NPC's next choices
without editing or rebuilding C++. The same policy system should support
different NPC forms and modes:

- Fun Counter Strike: Terrorists move decisively toward planting; after a plant,
  protect it. CTs prevent a plant; after a plant, a defuser acts while others
  cover. Both sides actively seek legal fights and use available weapons rather
  than abandoning their objective or repeating one weapon/tactic.
- Payload: attackers and defenders pursue the cart and fight around it while
  navigating the multi-level `mimita-pipes` map.
- Other profiles: a rolling Griever can choose legal stair routes; flying
  Wasps can use a flight policy; a biped can select dash, jump, bhop, air
  strafe, slope dash/down-dash, or rocket jump when eligible.
- Actor presets should be selected by a stable, path-independent asset/preset
  identity. A machine-specific absolute `path\to\actor-preset` must not be the
  gameplay contract.

## One important tuning distinction

Do not implement `local desired_speed = 999` as direct velocity or as a way to
override the movement model. Physical movement configuration owns speed and
ability limits. Luau should choose a goal and request legal movement inputs or
techniques that pursue that goal; the native movement owner produces and
reports actual velocity. If a desired speed is useful, define it as a policy
target consumed by a controller that tries to approach it subject to the
configured physical limits, then measure target-versus-actual speed and
progress. Keep strategic goals separate from combat targets: an enemy can be
the combat target while the cart/site remains the movement objective.

## Current-state findings to recheck against HEAD

1. `docs/specs/npc-behavior/npc-behavior.md` has the desired Luau ownership
   decision near its beginning: Luau owns perception policy, goals, targeting,
   combat/movement choices and sequencing; native C++ owns observations,
   validation and execution. However, later legacy sections still say NPCs
   select techniques from a C++ repertoire. Resolve this stale contradiction
   before coding and make the spec's rule IDs, event contract and decision log
   consistent. The migration target is not a second parallel policy.
2. Current source still has C++ policy providers and decision call sites,
   including `src/npc/npc-behavior-module.cpp`, `src/npc/npc.cpp`,
   `src/npc/npc-combat.cpp`, `src/npc/npc-navigator.cpp`, and
   `src/network/server-npcs.cpp`. `src/luau/luau-script-host.cpp` can set an
   NPC behavior preset and can live-reload scripts, but a preset-change event
   does not prove the script selected the target, movement or attack.
3. `docs/specs/npc-behavior/npc-tuning-inventory.md` lists bhop, air strafe,
   slope launch, down-dash and rocket-jump values as migration work. Reuse
   existing movement, navigation, weapon, bomb and server owners. Add a generic
   native capability only when a concrete scenario proves it is missing.
4. The prior Gate 1/Gate 2 proof design is appended in issue
   `issue-b3d7a9a0efb8`. Required causal proof links the active script hash to a
   specific policy decision, validated native action and observed outcome via
   a stable decision ID. Gate 1 is live/automated proof; Gate 2 is human feel
   acceptance on that same pinned run.

## Existing owner map: keep these issues distinct

| Concern | Canonical existing record | Cold-agent direction |
|---|---|---|
| General Luau NPC policy migration | `issue-b3d7a9a0efb8` | Parent for ownership inventory, common action/event contract, staged migration, and live script edit proof. |
| Lua-first architecture and hot live updates | `issue-495b31431059` | Cross-link/reuse for script lifecycle, revision identity, rollback, and activation target. |
| Fun Counter Strike rushing/objective behavior | `issue-be1adb51b6ac` | Keep the actual FCS corner/rush behavior and current FCS runtime proof here. FCS is the first NPC-policy vertical slice, not a new mode fork. |
| Payload NPCs seeking/contesting cart | `issue-676d43d88c5a` | Keep cart home, attacker/defender behavior and live NPC route proof here. |
| Payload 3D routes / cart rendezvous | `issue-a2f28921218c` | Keep multi-level path topology and route-progress proof here. Do not treat a correct cart goal as proof of movement. |
| Payload cart collision | `issue-87d8c9c7ffb1` | Keep cart solidity/collision failure here; it is an independent physics/contact owner. Cross-link it to payload NPC playtests. |
| NPC behavior numbers / live tuning | `issue-efeaa9effcc3` | Reuse current tuning inventory and migrate decision values under the Luau owner without duplicating configuration. |
| Replay / tick data | `docs/specs/replay/replay.md` | Reuse replay/TAS capture. The spec says input-and-state capture is a target and implementation is partial; first verify that a short clip contains the needed fields. |

## Recommended dependency order

### 0. Cold-agent read-only inventory and proof review

Use `issue-b3d7a9a0efb8` as the entry point. Re-read this handoff, the router,
the issue's appended Gate 1/Gate 2 matrix, the NPC and Luau specs, the replay
spec, and all linked owner issues. Map each behavior decision to:

`current source/function -> current C++ choice -> Luau API/capability -> shared native action owner -> existing event -> missing proof/capability -> canonical issue`.

Mark each item present, partial, absent, or runtime-unverified. Do not start
with a full NPC rewrite or a C++ build. In particular, list every C++ branch
that currently chooses the next movement technique, target, weapon, combat
intent, objective intent, recovery, and squad action.

### 1. Make the contract internally consistent

Update the NPC behavior spec so it says one thing everywhere: Luau chooses
behavior; native code observes bounded facts, validates requests, and executes
shared movement/weapon/combat/network systems. Define a common policy input,
state/memory lifetime, requested-intent shape, tick cadence, script revision
activation, deterministic randomness, arbitration/interruptions, error and
budget handling, and fallback to last-good policy. Include rule IDs, good/bad
events, units, budgets, and a decision log. Do not rewrite Fun Counter Strike
round/bomb mechanics into Luau as part of moving NPC decisions.

### 2. Instrument the decision-to-result path once

Reuse the Gate 1 event work in `issue-b3d7a9a0efb8`. Record bounded decision
events with actor, team/mode, script ID/hash, decision ID, tick, selected goal,
target, weapon/move/action and a compact reason. The native validation/action
record must carry the same decision ID, accepted/rejected result and reason.
Join to existing goal/target/shot/objective/movement outcomes by stable actor
and decision identity. Keep event rates bounded (change-edge plus sampled
summary); do not log every decision every tick. Register canonical event names
and exact producer fields before implementation. The current goal/target/shot
events alone do not prove Lua was the decision source.

### 3. First live behavior slice: one FCS NPC, then both teams

Start with one NPC and one deliberate Luau edit that selects a visibly distinct
goal. Prove save -> active script hash -> Luau decision -> native accepted
action -> observed goal/movement in a live FCS round, then prove malformed edit
rollback and a deliberate behavior mutation that fails the intended runtime
assertion. Then expand the same policy to both teams using separate strategic
objective priorities and tactical combat intent:

- Terrorist strategic order: reach/plant at a valid site; after planting,
  protect the bomb and prevent a defuse. Fight legal, visible threats that
  block the route or objective while maintaining useful objective progress.
- CT strategic order: prevent the plant; after a plant, assign a legal,
  reachable defuser and have teammates cover. Fight legal, visible threats that
  threaten the site, operator or route.
- Both teams seek frequent legal fights and actually use ready weapons when
  eligible. Objective ownership and tactical target are separate so combat
  does not make the NPC forget the bomb/site.

Measure rush using spawn-to-first-goal, spawn-to-site, net displacement toward
the objective, route progress, stuck time, time to first legal shot, weapon
selection distribution, kills/deaths, plant/defuse completion, and objective
outcome. Do not claim `desired_speed=999` as the solution. Tune the policy
target and action choices against physical movement limits and measured speed.

### 4. Generalize the same policy API by capability, not by special NPC code

After the FCS brain proves the API, migrate decision slices: target/perception;
strategic goals; path choice and path diversity; combat/weapon rotation;
bhop/air-strafe; slope dash/down-dash; rocket-jump eligibility and timing;
stuck/recovery; then squad coordination. Use actor/preset stable IDs and a
content manifest or registry to resolve assets. Let the script choose
species-appropriate actions, while native movement adapters own rolling,
flying, walking, collision and stair traversal mechanics. A Griever/Wasps/FCS
NPC should use shared capabilities rather than separate policy engines.

### 5. Keep Payload map problems in the existing payload issues

For the `mimita-pipes` run, prove the cart's collision independently from NPC
behavior. In the NPC journal, trace cart/home goal -> route/waypoint -> legal
traversal action -> fixed-tick progress, for attackers and defenders on
multiple levels. Then prove distinct legal paths can reach the same goal and
that NPCs select bhop, air-strafe, slope/dash and rocket-jump when eligible.
Cross-link `issue-87d8c9c7ffb1`, `issue-676d43d88c5a` and
`issue-a2f28921218c`; do not close any of them just because Luau loaded.

## Human movement capture: recommended, with a small first recording

Yes, a player's movement recording is valuable as a reference for the
decision/action vocabulary and for comparing momentum outcomes. Begin with a
short, controlled, same-build replay rather than a long free-form demo. The
existing replay contract calls for per-tick inputs and actor state, but says
implementation is partial, so first verify what the recorder actually stores.
For every tick in each maneuver, capture or confirm:

- normalized movement buttons/stick values and jump/dash/down-dash/fire;
- view/facing direction and any roll/rotation axis;
- position, velocity, grounded/airborne, contact surface/normal, and ability
  availability/cooldowns;
- movement preset/config hash, weapon/ammo/health where relevant, and map/run
  identity;
- maneuver start/end markers and outcome (height gained, route distance,
  horizontal speed, landing, ability reset, collision/death).

Record separate labelled trials: rocket jump; repeat bhop; air-strafe with A/D;
air-strafe using W plus front-axis rotation; down-dash onto a downhill slope;
dash on a slope; and combined route traversals. Repeat key maneuvers at least
once with a changed approach/input so the reference shows choices and
alternatives rather than one memorized button tape. A replay is a reference
trajectory, not proof that the NPC learned a general policy. The NPC must use
observations and choose its own valid path; compare speed/progress and outcome
against the demonstration while allowing alternate routes.

## Updated capability audit — 2026-12-15

The source/spec capability map is now recorded in
`docs/specs/npc-behavior/npc-behavior.md` and in the discussion of
`issue-b3d7a9a0efb8`. The canonical capability manifest has 69 entries. Four
registered APIs are NPC-specific: `npc.request_goal`, `npc.clear_goal`,
`npc.set_behavior`, and `npc.set_loadout`. Shared read APIs can find actors,
read actor state, and raycast. General actor actions can spawn/remove/heal/damage
or grab/release/throw actors. None provides a full NPC movement/weapon policy
controller. In particular, Luau cannot currently give an NPC player-equivalent
per-tick movement inputs or explicitly choose its weapon attack/technique.

The full manifest, host-consumer and proof-event search commands and hit counts
are appended to the issue. The source audit found no registered endpoint for
NPC movement input, weapon action, route candidates, movement state, or policy
blackboard. The scripting spec now gives Luau ownership of route and replan
choices; native navigation supplies bounded path facts and executes the chosen
movement.

The NPC and replay specs now distinguish exact replay from dynamic NPC policy.
Capture fixed-tick player inputs, state, contacts, target/goal context and
outcomes; label maneuver intent and conditions; author a reusable parameterized
Luau skill; then test it against altered start/goal/route contexts. A replay is
the reference trace and regression case, not the live decision algorithm.
Automatic replay-to-policy conversion is not currently present.

## Gate status and cold-agent next deliverable

- **Completed in the source/spec audit:** map the major C++ policy owners,
  enumerate the current NPC-facing Luau APIs and missing generic actions,
  reconcile stale Luau/C++ ownership language, and define how a motion demo
  becomes a dynamic Luau skill. All details and search evidence are appended to
  the parent issue and linked specs.
- **Next before implementation:** inspect the current capability manifest and
  host registration alongside each mapped call chain; produce the implementation
  packet that groups native decision functions into migration slices, assigns
  each slice a generic observation/action API, and lists the owning C++ mechanism
  to retain. Verify the replay recorder's actual fields in a short capture.
- **Gate 1:** follow the event/assertion/mutation/regression/performance matrix
  already appended to `issue-b3d7a9a0efb8`. The first runtime proof is one NPC's
  live Luau goal edit; expansion and mode acceptance follow in slices. Keep
  each result pinned to executable/DLL/script hash, run, actor IDs and journals.
- **Gate 2:** after Gate 1 passes, the human observes that same visible run and
  accepts/rejects responsiveness, rush, tactical variety, movement smoothness,
  readability, fairness and fun. An agent cannot self-approve this gate.
- **This handoff's first deliverable:** a review-ready implementation packet
  and dependency DAG with exact files/functions/API gaps, proof event contract,
  assertion IDs, edit/reload scenario, rollback/mutations, existing regressions,
  and a tiny reference replay plan. Do not mark the full NPC migration done.
