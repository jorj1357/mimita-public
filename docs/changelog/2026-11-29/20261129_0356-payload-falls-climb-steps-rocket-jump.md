# Payload1 falls, climb steps, and rocket jump: findings and proofs

# Task

- Session ID: session-79c65c25775f
- Owner: payload-vertical-continue
- Focus: finish the payload list — below-map falls, rocket jump, vertical planner
- Summary: added a void-drop guard and a goal-directed climb-step planner,
  moved the payload1 attacker spawn onto the cart platform, proved the climb
  steps and the rocket jump at runtime, and measured that payload1 stays
  fall-prone for scenario reasons. Actor bounce documented as blocked on
  collision support.
- Status: THREE_ITEMS_PROVEN; ONE_ITEM_BLOCKED_BY_DESIGN
- Date, time, timezone: 2026-11-29T03:56Z

# Pre-existing changes

- Shared dirty checkout with other agents' work (viewmodel/interaction queues,
  live runtime `20261129_005744`). This session edited `src/npc/npc.cpp`,
  `src/npc/npc-navigator.cpp`, `config/maps/payload1.json`, and temporarily
  `config/gamemodes/payload.json` (reverted to `weapon_set_id 29`).
- Files created: this changelog and two evidence proof tasks. Build notes
  `347466b6e42a` and `7a08384d23e2`.

# Exact implementation changes

## `src/npc/npc.cpp` — void-drop guard

- The ledge guard previously exempted every route step with `heightDelta <=
  -1.5`. It now first checks whether a landing surface exists within 40 world
  units under the projected step; if none exists the step is treated as an
  exposed edge and the guard holds or turns. Legitimate drops unchanged.

## `src/npc/npc-navigator.cpp` — goal-directed climb steps

- New `findClimbStep()`: only when the goal is above jump + dash reach and the
  plan failed, scans columns within the search radius for a walkable surface
  that needs at least a jump and is closer to the goal height, then plans to it
  with the existing local planner. Arriving re-plans from the higher origin, so
  a climb becomes a chain of bounded steps. Bounded by the existing plan token
  (4/s) and only on the failure path. Emits a rate-limited `npc.climb-step`
  event.
- `kClimbDashJumpExtraRise = 2.5` mirrors the traversal executor so a step is
  never selected that the executor cannot reach.

## `config/maps/payload1.json` — attacker spawn

- `payload_attacker_spawn` moved from (-312.589, -28.124, 1150.356) to the cart
  platform (-234.0, -22.0, 1429.0), matching how mimita-pipes authors its
  attacker spawn. Fall rate dropped about 3.7x; not eliminated.

# Validation

- Build generation 874 contains all three changes (snapshot `f60e7c`).
- `npc.climb-step`: run `20261129_034306` (mimita-pipes, gen 874), 3 events:
  rises 55-60 units against a 6.3-unit reach, steps about 21 units up
  (844.9 -> 865.9 toward a 904 goal). Proof `task-proof-0292c0f19435`.
- `npc.rocket-jump`: run `20261129_034642` (payload1, gen 874, temporary
  rocket-launcher-only weapon set, reverted afterwards), actor 100010,
  tick 3124, `hp=100`, `weapon=rocket_launcher`. Proof
  `task-proof-bd2e7c790114`.
- Stability: mimita-pipes run `20261129_034306`, 23 NPCs, 177 s, no crash,
  worst `worst_ai_ms` 126, no in-tick Recast build.
- Falls: payload1 45/122 s (was 46/25 s), 73/110 s with rockets; mimita-pipes
  2/177 s. Posted to `issue-1d1b9c62ac08` with the mechanism analysis.

# Specification alignment

- AGENTS.md gates 0/0b/4/6: build approval with documented asks and
  `auto:no_response`, build notes before saves, edit leases taken and released,
  runtime evidence separate from build evidence, no other agent's processes
  touched, temporary config reverted.

# Next steps

1. Actor bounce: implemented after this record was first written. The navigator
   now takes `const NpcSystem* system` (passed as `this` from
   `updateOneNpc`); when no world surface is reachable it targets a living
   same-team actor head above a standing jump. Verified on generation 880, run
   `20261129_044533` (payload1): 3 `npc.climb-step` events with
   `actor_bounce=true`, rises 262-295 toward goals at z 1437-1442.
   Proof `task-proof-e2ae2347d76c`.
2. If payload1 is kept as an acceptance map, author wider platforms/grounded
   per-team spawns; otherwise use mimita-pipes.
3. Consider land-checking gap-dash traversals if falls must be fixed in code.

# Build restores (peer files, minimal cause)

- `src/vehicles/vehicle-system.cpp`: `contactNormal` referenced outside the
  ground-drive block; declaration hoisted above `if (grounded > 0)`, behavior
  unchanged. Owner notified.
- `src/combat/weapon-pose.cpp`: `StructuredLevel::Warn` does not exist; changed
  to `Important` on `weapon.pose.load_failed`.
- Launch note: isolated payload runs failed at the port stage only while five
  other `mimita.exe` processes were alive; the same generation reached online on
  a free machine, so the startup bake fits the dev-loop 60 s window.
