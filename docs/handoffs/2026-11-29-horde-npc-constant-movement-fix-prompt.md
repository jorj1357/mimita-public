# Agent task prompt — Juggernaut Horde NPCs must never sit still

- Prepared: `2026-11-29`
- Prepared by: `payload-falls-acceptance`
- User context: `ctx-8e694ae5b2a0`
- Canonical issue: `issue-73dd62d8fcae` ("Investigate NPC spawn volleys, wall trapping and actor jitter")
- Intended recipient: a fresh top-level agent that will own the fix end to end.

## Verbatim user requirement

> can u make a prompt about the NPCs sitting still fix for another agent like
> Juggernaut Horde NPCs all sitting still cant happen, all NPCs need to be
> constantly moving shooting going toward the goal, we can keep performance high
> but cannot let NPCs just sit still

This is the acceptance target. Performance is not a reason to freeze, cull, or
skip NPC locomotion; if work must be bounded, bound the decision/path cost, not
the actor's movement.

## The job

Own `issue-73dd62d8fcae` and make Juggernaut Horde NPCs continuously advance,
engage, and reposition. "Sitting still" is the failure. A build is not proof; a
pinned live Horde run with the exact NPC transforms and journals is proof.

Read first: `AGENTS.md`, `docs/ROUTER.md`,
`docs/features/npc-behavior.md`,
`docs/specs/npc-behavior/npc-behavior.md`, and
`docs/architecture/player-npc-systems/npc-movement.md`. Follow the routed
collision, navigation, networking, and performance documents the router selects.

## What is already known (source, not runtime proof)

- Horde config: `config/gamemodes/jugger_horde.json`. It sets
  `npc_behavior_profile: ""`, so roles resolve their own profiles. Fighter =
  role `juggernaut_fighter` → profile `juggernaut_swarm`; Juggernaut = role
  `juggernaut_mode_juggernaut` → profile `juggernaut_limited`
  (`config/roles.json`, `config/behavior-profiles.json`).
- Horde has no capture objective (`objectives: []`,
  `win_condition: "last_team_standing"`, `npc_travel.hunt_bias: 1.0`). For this
  mode, "the goal" means closing on and engaging the hostile team and holding
  useful space, not standing on a map point.
- State selection is `pickNextState` in `src/npc/npc-state-machine.cpp`; per-state
  movement is `computeStateMovement` in `src/npc/npc-states.cpp`. `Idle` still
  exists and returns a zero move direction (line ~91). A no-target NPC falls
  through to `Patrol`, and a stuck NPC is pushed to `Chase`/`Advance`; verify the
  actual state distribution rather than assuming it.
- `juggernaut_limited` uses `preferred_range: 16.0`. The scored state list can
  select `HoldPosition`, `Aim`, `Peek`, or `Circle` at that range; those are
  legitimate short combat states but must not become a permanent stationary
  loop. `juggernaut_swarm` uses `preferred_range: 0.1`, and the state machine
  suppresses Circle/Strafe/Retreat for close-combat profiles.
- Target selection is staggered (`thinkingDue`, `(tick + n.id) % 4`) in
  `src/network/server-npcs.cpp`. Staggering the target scan is fine; confirm it
  does not stagger or gate locomotion itself.
- Existing generic evidence already exists in `src/npc/npc.cpp`:
  - `npc.movement-decision` — 1 s snapshot per NPC with `state`,
    `target_id`/`target_visible`/`target_remembered`, `committed_direction`,
    `final_direction`, `replan_reason`, `horizontal_distance_moved`,
    `net_progress_toward_goal`, `goal_position`, `velocity`, `on_ground`.
  - `npc.state-changed`, `npc.movement-commitment-created|replaced|blocked`,
    `npc.movement-progress-failed`, `npc.nav.budget-exhausted`,
    `npc.nav.goal-reached`, `npc.nav.plan-cost`, `npc.collision.stuck`,
    `npc.root.pushout`, `npc.pose.reset`, `npc.fire-blocked`, `npc.attack-gate`,
    `npc.weapon-cycle`, `npc.rush`.
- The per-life movement metrics (`movementMetrics*`: intent seconds, blocked
  motion, local dwell, wall-avoid, dash/jump counts) are currently emitted only
  for `fun_cs_rush` / `fun_cs_rush_easy` (`src/npc/npc.cpp` around the 1 s
  sample). Horde does not get them today. Generalizing that existing measurement
  to Horde profiles is the smallest way to prove "moving vs truly stationary".

## First action: reproduce and pin the failure

1. `agent-coord.py begin` then `sync`; read the issue discussion and claim the
   issue/task before editing. No current owner is recorded.
2. Discover a live Horde run with `evidence-watch.py list --json`; if one exists,
   record its PID, executable, generation/DLL, mode `jugger_horde`, map, human
   count, and journal path. Do not stop or adopt a human/other-agent run. If none
   exists, launch one through the root dev-loop and record the run ID.
3. Establish the actual symptom before changing code. Use the existing
   `npc.movement-decision` samples (enable the verbose stream if needed) to answer
   per NPC over at least 60 s:
   - Is the authoritative capsule stationary, or is the server moving it while
     the client body jitters/freezes?
   - What `state` is it in, and does that state legitimately produce zero input?
   - Is `final_direction` zero, or is intent present but progress zero
     (`horizontal_distance_moved ≈ 0` while input exists → blocked/collision)?
   - Is there a target? Does the roster ever acquire one? Is the NPC waiting at
     spawn because target selection or navigation has not produced a goal?
   - Does the whole server tick stall (tick p95/max), or is it per-NPC?
4. Separate the three mechanics explicitly: no intent (brain/state), intent but
   no movement (nav/collision/physics), and movement in simulation but wrong on
   the client (replication/interpolation). Do not fix all three as if they were
   one cause.

The earlier report said movement only began around 3:34 into a round. Treat that
as an unverified observation; bisect what changes at that time (spawn/adoption,
navmesh readiness, target acquisition, countdown/freeze, resource pressure) with
journal timestamps rather than guessing.

## Required behavior to implement

- Every alive, active NPC has either bounded movement progress or an explicit,
  short-lived action/recovery state. No unaccounted stationary interval.
- For Horde specifically, do not let `HoldPosition`/`Aim`/`Peek`/`Circle` settle
  into a permanent stop. If an NPC is in range and shooting, it must still
  strafe/reposition; if it has no target, it must keep advancing toward the
  hostile area/objective; if blocked, it must replan/recover.
- Shooting must be role-correct and cadence/ammo-limited. Do not create a
  synchronized spawn volley or blind fire just to look active.
- Culling, LOD, distance budgets, or AI cadence may reduce decision frequency,
  but never freeze locomotion or authoritative state. No NPC may become
  stationary because it is offscreen, far away, waiting for a thinking slot, or
  temporarily targetless.
- Preserve fixed 60 Hz simulation, cached broadphase, and the single AI/movement
  owner. Do not add a second brain or a parallel movement path.

Smallest likely fix surfaces (confirm with evidence first):
- `pickNextState`/`computeStateMovement` to bound or convert stationary states;
- `juggernaut_limited` / `juggernaut_swarm` data if a value causes perma-hold;
- target acquisition / "no target → goal" path if NPCs never get a destination;
- blocked-motion recovery if intent exists but progress is zero.

## Evidence and acceptance

Use the existing diagnostics first; add bounded owner-level fields only where the
current events cannot distinguish the states. Do not add per-frame log spam.

Acceptance for this task:

1. Pinned live Horde run (record generation/DLL SHA, run ID, map, journal path)
   with 100 active NPCs plus the recorded human count/workload.
2. Per-NPC proof over a sustained window that each alive NPC either makes net
   progress toward its goal/target or is in a named, bounded action/recovery
   state — no minutes-long idle.
3. No NPC stuck at spawn after the round starts; no NPC stuck in a wall/outside
   the map; no permanent orbit; no body-vs-capsule jitter.
4. Client FPS, server tick p50/p95/max, NPC movement/update cost, and host
   resources recorded before/after so "performance stays high" is measured, not
   asserted.
5. Findings, failed attempts, and the measured result appended to
   `issue-73dd62d8fcae`. Do not mark it fixed without the pinned runtime proof or
   a reasoned proof exemption.

## Build and coordination rules

Follow AGENTS.md: queue a DLL change note before the first compiler-input save,
file an approved build request, and build only through the root dev-loop. Read
`game-generation.ready.postmortem` after every build and address the largest
measured cost before the next one. Do not call `build.py`, a compiler, or a
second dev-loop. Keep the tree buildable and record run/build IDs.

If the meaning of "goal" for a specific Horde role is ambiguous, use the loaded
mode/role config and ask one focused question in the issue rather than inventing
a new objective system.
