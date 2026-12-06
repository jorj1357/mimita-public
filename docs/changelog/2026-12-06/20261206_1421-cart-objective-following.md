# Client AI follows the group objective (payload cart) and reaches the representative scene

- Task ID: issue-8bfc1ca56222 / client-perf
- Session ID: ses_db67df601ffeMFtfgrKi0FIpJl
- Owner: client-perf
- Focus: src/actor/player-ai.cpp
- Summary: `PlayerAiController` now reads the replicated group objective (payload cart) and routes to it through the existing `NpcNavGraph` owner, advancing toward it while fighting. It emits bounded `player.ai.objective` evidence and adds objective fields to `player.ai.state`. This gives the automated client a representative 24-NPC Payload scene instead of an idle spawn view.
- Status: built and runtime-proven on generation 1062; visual/feel acceptance still needs a human
- Date, time, timezone: 2026-12-06T14:21:39Z, ISO 8601
- Branch: current shared checkout
- Base commit: 7a156d0a (working tree has unrelated uncommitted changes)
- Final commit: working tree (uncommitted)

# Pre-existing changes

- Exact status output: the shared tree already had unrelated edits by other agents:
  vehicles/rocket physics, NPC brain and payload NPC work, player animation, render,
  perf, host logger, specs, issues, and dev-loop launch modes. Preserved and not
  claimed here.
- Files not created or modified by this session: everything outside
  `src/actor/player-ai.cpp` and this changelog.

# Requested behavior

- User locked decisions (2026-12-06, `issue-8bfc1ca56222`, recorded in
  `docs/specs/actor-presets/actor-presets.md`): the follow objective is the group
  objective (payload cart); the client actor is a full participant; the camera is
  third-person player; the mode is generalized for normal play.
- Handoff `docs/handoffs/2026-12-06-agent-1-client-perf.md`: the automated test
  camera drew only 5 of 24 NPCs, so client performance numbers were not
  representative. The first deliverable is a client that reaches the action.

# Decision record (required for every source or config change)

## Change: objective-first steering in PlayerAiController

- Problem and observed evidence (run/issue link): run `20261206_140531`
  (gen 1059, `mimita-pipes` payload, 24 NPCs, `player_control ai`) drew only
  5-11 of 24 NPCs. The client spawns ~56 m below the cart (player z 846,
  cart z 902) and the heuristic explorer/duelist never reached the group.
  A `teleport` to the cart was reconciled back by the server, so a camera
  trick is not a valid harness.
- Options considered:
  1. Teleport the client to the cart for measurement - rejected because
     position authority reconciled it back (observed), and it is not normal
     play, which the user explicitly locked.
  2. Keep the existing exploration heuristic and aim the camera at the cart -
     rejected because camera-following keeps a stale body far from the action,
     which does not produce the user's scene.
  3. Objective-first steering in `PlayerAiController`, reusing the existing
     `NpcNavGraph` route owner and the replicated payload HUD/objective -
     chosen.
  4. Wire `NpcBrain::decide` to the player now - deferred, not rejected:
     `decide` currently owns only the intent/facing transition
     (`src/npc/npc-brain.cpp:34-138`), and `ActorIntent` cannot express
     `downDash`, `freeze`, `reload`, `secondary`, `sprint`, `crouch`, slot
     masks, or interact edges that the player controller uses. There is also no
     shared `ActorIntent -> InputFrame` adapter yet. Wiring it today would drop
     behavior; it is recorded as Slice 2 with the adapter/brain owner.
- Why this option: it uses one route owner (no second navigation system), keeps
  physics/weapons/network authority unchanged, is confined to the owned
  `src/actor/player-ai.cpp`, and directly implements the locked user decision.
- Falsifiable check (event or metric that proves it worked):
  `player.ai.objective` reports `following=true` with a falling `distance` on
  the representative Payload run, and `client.actors.budget.npcs_drawn` rises
  well above the old 5.
- Rollback: `git checkout -- src/actor/player-ai.cpp`.

# Specification alignment

- Current specification paths: `docs/specs/actor-presets/actor-presets.md`
  (controller decision log), `docs/specs/performance/performance.md`
  (measurement needs the representative scene),
  `docs/specs/npc-behavior/npc-brain.md` (shared decision boundary).
- Exact requirements: the follow objective is the group objective; the client
  actor is a full participant; the camera is third-person player; the mode is
  generalized for normal play. Performance work must be measured on the real
  scene, not a stale spawn view.
- Why the change follows the specification: the controller drives the real
  local player through the normal `InputFrame` path, the cart comes from the
  replicated objective, and the route comes from the existing nav-graph owner.
- Conflicts or decisions: `npc-brain.md` R-NPC-BRAIN-01 requires every
  controller to use the same `ActorIntent` adapter, but the only adapter
  returns `InputState` while the local player consumes `InputFrame`. This slice
  does not add a second translation owner; the gap and the proposed shared
  `toInputFrame` owner are recorded in `issue-8bfc1ca56222` for the brain lane.

# Exact implementation changes

## File: `src/actor/player-ai.cpp`

- Lines/functions/headings: `planRouteTo` (new shared route helper),
  `planRoute`/`planObjectiveRoute`, `playerObjectivePoint`, `buildFrame`.
- Old content or behavior: with no hostile the controller explored toward a
  far map point; with a hostile it dueled in place. It never read the
  replicated objective and could not reach the cart level.
- New content or behavior: `playerObjectivePoint` reads
  `CommunityMatchClient::payloadHud().cartPosition` when payload is active,
  else the generic replicated objective. When the objective is out of range and
  no close visible target owns steering, the controller plans and follows a
  nav-graph route to it with the reserved route id `0xFFFFFFFE`. A visible
  fight within 18 m still owns steering but blends 45% toward the objective
  when it is more than 10 m away. With no target, the camera looks along the
  route. Bounded `player.ai.objective` evidence fires on change and at 1 Hz;
  `player.ai.state` gains `objective_known`, `objective_distance`, and
  `objective_following`.
- Reason: produce the user's representative scene with the real local player
  and the group objective, without a second AI or a second navigation owner.
- Why unrelated behavior is preserved: the new branches only run when the
  client has an active replicated objective; TDM/other modes with no objective
  keep the exploration path. Route planning, physics, collision, weapons,
  ammo, damage, and server authority are unchanged. `player_control ai melee`
  and the existing TDM assertions still use the same input frame fields.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/actor/player-ai.cpp` | explored/dueled away from the cart | objective-first steering + `player.ai.objective` | reach the representative scene | `git checkout -- src/actor/player-ai.cpp` |

# Contract / ABI changes

- Contract: additive event `player.ai.objective`; additive fields on
  `player.ai.state`; additive `objective_goal` field on `player.ai.navplan`.
- Version bump: none.
- Compatibility: readers ignore unknown fields; no packet, schema, or save
  change.
- Reverse: see table.

# State / schema changes

- Domain: client AI diagnostics only.
- Old schema: `player.ai.state` without objective fields.
- New schema: additive fields plus the new event.
- Migration: none.
- Reverse: see table.

# Deleted paths

- None.

# Diagnostics

- Owner/category: `player.ai.objective` (General/Important), emitted on change
  and at 1 Hz while following; `player.ai.navplan` gains `objective_goal`.
- Input: replicated cart/objective position, player position, route node count,
  current target and distance.
- Decision: follow the objective when it is more than 12 m away and no close
  visible target owns steering; blend 45% toward it during a close fight.
- Output: bounded JSON records (no per-tick flood).
- Failure or rejection reason: none; the controller never writes authoritative
  state.
- Rate limiting: 1 Hz plus change edges.

# Validation

- Focused skill paths and results: `docs/specs/performance/performance.md`,
  `docs/specs/actor-presets/actor-presets.md`,
  `docs/specs/npc-behavior/npc-brain.md` consulted.
- Tests and exact commands: build through the root dev-loop only; no direct
  compiler.
- Build status: **PUBLISHED generation 1062**, shared attempt
  `game-dll-20261206T141443320270Z-dcaccf`, success, 26.45 s wall (compile
  16.20 s, link 4.73 s, object scan 1.01 s, publish 0.32 s, validation 0.31 s),
  3 compiled / 728 skipped, no errors. The attempt carried two notes: this
  change (note `449086939364`, `src/actor/player-ai.cpp`, compiled 13.34 s) and
  infra-evidence's hot journal rotation (note `a07c95047258`,
  `src/game/host-log-bridge-module.cpp`, compiled 11.01 s). The postmortem
  reports no dominant phase, mean host CPU 38.6% (peak 60.6%), and min free RAM
  4491 MB; cache invalidations were the expected "missing or invalid dependency
  file" for the two changed TUs.
- Runtime or hot-reload evidence: isolated visible run `20261206_141602`,
  pinned EXE artifact `2026-12-06T01:10:15.187977Z` (sha `b0129739...`) and
  game generation 1062 (`game-g1062.dll`, sha `a1eaad0f...`), map
  `mimita-pipes`, launch mode 21 payload, 24 server NPCs, client under
  `player_control ai` for 264 s.
- Output files: `.dev/evidence/20261206_141602-client-gate.json`,
  `.dev/build-timings/game-dll-20261206T141443320270Z-dcaccf.json`,
  `build/game/current.json`.
- Journal: `logs/2026-12-06/20261206_141602/client-01/events.jsonl` (52.7 MB).

# Measured evidence

- Before values: run `20261206_140531` (gen 1059) drew at most 11 of 24 NPCs;
  no `player.ai.objective` events; a teleport to the cart was reconciled back.
- After values (run `20261206_141602`):
  - `player.ai.objective`: `following=true`, distance 53.75 m -> 26.93 m ->
    14.03 m while climbing from z 895.4 to 900.1 (route nodes 4 -> 6 -> 2).
  - Full participant: the client died twice at the cart (position
    `3.24,-35.98,904.25` and the following life), with
    `player.ai.fall_detected reason=dead`; it respawns and climbs again.
  - `client.actors.budget`: max `npcs_drawn` **17 of 24** (mean 8.1 over 251
    samples, 36 samples >= 12, 4 samples >= 15; before max 11).
  - `client.frame.gate` in the action window: p50 5.12-7.05 ms, p95
    6.93-10.89 ms, p99 8.16-14.09 ms, `hitch_count` 1-34/s, swap
    0.55-0.61 ms; 100% of frames remain over the 4.167 ms gate.
  - Per-scope at 17 visible actors (`performance.resource-window.scopes`,
    14:18:16 window, self ms/frame): `Rendering::Actors::NetworkEntities`
    0.715, `PlayerBody` 0.245, `PlayerOutline` 0.111,
    `Rendering::Shadows` 0.198, `HUD::Game` 0.110, `UI::Overlays` 0.044,
    `Swap` 0.566, `Rendering` total 2.828.
- Timestamps: build published 2026-12-06T14:15:10Z; run 14:16:02-14:20:26Z.
- Tick/frame/network measurements: build mean host CPU 38.6% (peak 60.6%),
  min free RAM 4491 MB; run in-action windows were measured after the
  concurrent EXE build finished at 14:16:35Z.
- Persisted report path: `.dev/evidence/20261206_141602-client-gate.json`.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no confirmed regression. TDM
  and modes without an active replicated objective keep the previous
  exploration behavior; the player still executes through the same input,
  physics, weapon, and network path.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed. A human should watch the client climb and
  fight at the cart and confirm the camera/feel is the intended "full
  participant" behavior.
- Gameplay review: not performed beyond the runtime journal.
- Multiplayer review: the run used a real dedicated server and a real client.
- Still unverified: whether a human perceives the climb as good play; the
  `ActorIntent`/`NpcBrain` wiring (Slice 2); the render and hitch improvements.

# Agent handoff context

- Owner: client-perf (next activation or a human).
- Focus: use run `20261206_141602` as the representative baseline for render
  slices; wire `NpcBrain::decide` through one shared `ActorIntent -> InputFrame`
  adapter in Slice 2 with the brain lane.
- Files to check: `src/actor/player-ai.cpp` (`playerObjectivePoint`,
  `planObjectiveRoute`, `buildFrame`), `src/npc/npc-brain.h/.cpp`.
- What another agent should not redo: do not add a second navigation or a
  teleport-based harness; do not replace the player frame with `ActorIntent`
  until the adapter exists.
- Next exact step: base-frame and effect render slices on the same
  `mimita-pipes` payload camera/workload, then hitches/memory.
- Hot-reload gap: none for this file.

# How to reverse

- Uncommitted source file: `git checkout -- src/actor/player-ai.cpp`.
- DLL generation: keep generation 1059 available; the dev-loop pins the active
  generation.

# Related feature record

- `docs/specs/performance/performance.md`;
  `docs/specs/actor-presets/actor-presets.md`;
  `docs/specs/npc-behavior/npc-brain.md`;
  `docs/handoffs/2026-12-06-agent-1-client-perf.md`.
