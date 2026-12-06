# Task

- Task ID: `issue-676d43d88c5a`
- Session ID: `session-9a96d9b06963`
- Owner: `payload-npc-at-cart`
- Focus: Payload NPCs must seek the cart, stay on the cart level, and stop fighting from the floors below it.
- Summary: Added an authoritative payload fire gate in `NpcCombat::tryFire`, latched the Return episode so it is no longer a per-tick level-band toggle, and (proposed) filtered the finally-selected NPC aim target to the cart engage leash/level band. This is slices A-C of the queued handoff.
- Status: Source saved and published in generation 1060. A visible payload run proves slices A-B stop off-level fire and Return oscillation; NPC arrival/occupancy (slices C-E) remains open.
- Date, time, timezone: 2026-12-06T04:35:10Z, ISO 8601 UTC
- Branch: `codex/creative-studio`
- Base commit: `7a156d0ab78440f2282653900d7a59445846172b`
- Final commit: not committed

# Pre-existing changes

- The shared tree already carried the previous session's payload home/route-spine
  work and `npc-server-perf`'s in-progress `npc-brain.h`, `NpcBrainState`
  base-class change, NPC phase instrumentation, and server `npc.tick-cost`
  window. Those files are owned by another active agent; this session did not
  edit `src/npc/npc.cpp`, `src/npc/npc-internal.h`, `src/npc/npc-brain.*`, or the
  `server-npcs.cpp` window block.
- `devscripts/blender-ai` submodule status may report a pre-existing dirty state;
  unrelated to this change.

# Requested behavior

The user asked that all payload NPCs be at the cart as much as possible, on the
cart's level, and fight near it, not on lower floors. The user decided
(2026-12-06): NPCs always run from their map spawn and never respawn or redeploy
near the cart; long spawn-to-cart runs are accepted. The durable decision is in
`docs/specs/gamemodes/payload.md` 0.14 and
`docs/specs/npc-behavior/npc-behavior.md` R-PAYLOAD-NPC-01..05.

The previous visible run `20261206_015110_01` proved the first slice was not
enough: 711/788 shots were fired from >2 m below the cart, 378 Return start /
379 Return end events oscillated, and the target median was 119 m from the cart.

# Decision record

## Change: Gate the fire path, latch Return, filter the chosen target

- Problem and observed evidence (run/issue link): `issue-676d43d88c5a`, run
  `20261206_015110_01`. The utility brain already replaced `KillTarget` with the
  objective goal, but `npc.sensors.hasTarget` still drove the attack-intent and
  `NpcCombat::tryFire` paths, so off-level NPCs kept shooting. `payload.npc-return`
  was derived from the ±2 m level-band bit every tick, so it chattered. Target
  selection still chose enemies far from the cart.
- Options considered:
  1. Clear `sensors.hasTarget` globally when off-level - rejected because target
     sensing is shared with non-payload modes and with aim animation; suppressing
     it at the source would also hide legal on-level senses and complicate the
     NpcBrain contract another agent is extracting.
  2. Keep the goal-only gate and add a second movement weight - rejected because
     the goal was already correct; the missing step was the fire decision, not
     the movement score.
  3. Gate `NpcCombat::tryFire` itself, latch Return in the gamemode context, and
     filter the finally-selected target - chosen because it reuses the existing
     decision/execute owners, changes no shared mode behavior, and keeps every
     payload number in the existing hot-reloaded navigation tuning.
- Why this option: The fire path is the last authority before a shot; gating it
  guarantees zero off-level shots even if another selection path picks a far
  target. The Return latch belongs with the objective context that already owns
  the cart and route. The candidate filter is one insertion after every selection
  path funnels into `nearestPlayer`/`nearestNpc`.
- Falsifiable check (event or metric that proves it worked): In a pinned visible
  `mimita-pipes` 24-actor payload run, `events-query.py --preset payload-cart`
  shows zero `npc.shot` whose actor `self_level_delta_m` is below -2 m at an
  off-level target; `npc.fire-gate` denials carry `self_off_level`; the count of
  `payload.npc-return` start/end events is a small number of episodes, not
  hundreds, and every `end` is inside the cart volume; `npc.target-changed`
  `target_cart_distance` median is near the cart.
- Rollback: Revert the fire gate block in `NpcCombat::tryFire`, remove the
  `gPayloadReturnActive`/`gPayloadReturnStartTick` latch and restore the
  level-band `payloadReturning` expression in `serverTeamBrainTick`, and drop the
  target filter insertion in `server-npcs.cpp`.

# Specification alignment

- Current specification paths: `docs/specs/npc-behavior/npc-behavior.md`
  (R-PAYLOAD-NPC-02, R-PAYLOAD-NPC-03, R-NPC-TELEMETRY-03),
  `docs/specs/gamemodes/payload.md` 0.14.
- Exact requirement: payload combat is local to the cart (target inside the
  leash in X/Y, same level band, LOS); an off-level NPC returns via the route and
  does not engage; Resume combat only back in the volume; a fire from outside the
  volume at an off-level target is a bad event.
- Why the change follows the specification: the gate requires self and target on
  the level band, both inside the engage leash, and LOS; Return is a state that
  ends on arrival/death; the target filter keeps aim local to the cart.
- Conflicts or decisions: The first slice reuses `goal_arrival_vertical_m`,
  `vertical_step_search_radius_m`, and `plan_radius_m` instead of adding the
  dedicated payload keys before behavior is proven; this is recorded in the
  payload.md 0.14 decision log and tracked by `issue-02c435ab3913`.

# Exact implementation changes

## File: `src/npc/npc-combat.cpp`

- Lines/functions/headings: new `emitPayloadFireGate`, and the top of
  `NpcCombat::tryFire`.
- Old content or behavior: `tryFire` checked target death, weapon, ammo, cooldown,
  and LOS, but had no cart-level/leash gate. An off-level NPC with a mirrored
  target could fire.
- New content or behavior: when `utilityContext.payloadObjective` is set,
  `tryFire` computes self/target feet-vs-cart delta, X/Y cart distance, and LOS;
  it rejects the shot unless self and target are within the level band, both are
  within the engage leash, and LOS is clear. It emits change-edge `npc.fire-gate`
  (`allow`, `reason`, `in_volume`, `self_level_delta_m`, `target_level_delta_m`,
  `leash_m`, `level_band_m`, `target_cart_distance_m`) and `npc.fire-blocked` on
  deny.
- Reason: this is the authoritative last step before a shot.
- Why unrelated behavior is preserved: the gate only runs in payload modes; all
  other fire legality (dead target, weapon, ammo, cooldown, module gate) is
  unchanged.

## File: `src/network/server-gamemode.cpp`

- Lines/functions/headings: `serverTeamBrainTick`, the payload objective-context
  block.
- Old content or behavior: `payloadReturning = payloadObjective && !payloadOnLevel`
  was recomputed every tick and `payload.npc-return` was emitted from the
  objective-context bit, so Return chattered at the ±2 m band. The route-spine
  travel slot was used for any actor that was merely off-level.
- New content or behavior: a file-local per-actor latch
  (`gPayloadReturnActive`, `gPayloadReturnStartTick`) enters when the actor is
  clearly off-level (>1.5x band) or clearly outside the volume (>1.25x leash),
  ends only when the actor is inside the volume or dies, and re-plans the route
  entry after 90 s. `payload.npc-return` start/end/retry is emitted on the latch
  edge. The route-spine travel slot is used only while returning AND off-level;
  otherwise the cart position is the home target. Stale latch state is erased
  outside payload mode.
- Reason: fix the 378/379 Return oscillation without adding payload config keys.
- Why unrelated behavior is preserved: non-payload objective context and the
  existing `npc.objective-context` fields are unchanged.

## File: `src/network/server-npcs.cpp` (proposed, owned by `npc-server-perf`)

- Lines/functions/headings: after the target-selection timing block, before
  `if (thinkingDue || !n.hasTargetScanSnapshot)`.
- Old content or behavior: a chosen target could be any distance from the cart.
- New content or behavior (proposal `proposal-015c3554fadc`, patch
  `.dev/propose/server-npcs-payload-target-filter.patch`): when
  `utilityContext.payloadObjective` is set, clear `nearestPlayer`/`nearestNpc`
  unless the candidate is within the cart engage leash in X/Y and the cart level
  band (+1 m capsule half-height). All selection paths funnel through these two
  pointers, so focus/retaliation/module/proximity are covered by one insertion.
- Reason: keep the aim target near the cart without touching each selection path.
- Why unrelated behavior is preserved: it does not run outside payload and does
  not touch the phase-window/budget block.

## File: `docs/specs/gamemodes/payload.md`, `docs/specs/npc-behavior/npc-behavior.md`

- Lines/functions/headings: 0.14 decision log; NPC behavior Decision log.
- Old content or behavior: the decision log recorded the spawn decision and the
  first-slice number reuse, not the fire-path/latch/target-filter implementation.
- New content or behavior: added a dated entry naming the fire-path gate, the
  latched Return, and the target filter, with the evidence, owner files, context,
  and issue.
- Reason: chat decisions and implementation reasoning must be durable.

## File: `devscripts/events-query.py` (new)

- Lines/functions/headings: whole script.
- Old content or behavior: no journal summarizer; agents re-ran ad hoc one-liners.
- New content or behavior: stream a run's journals and report event count, bytes,
  event/s, top types by count and bytes, a `payload-cart` preset, JSON output,
  and a retired/noisy-type budget warning.
- Reason: implement the requested journal summarizer (R-NPC-TELEMETRY-04 first
  slice) and make the next run cheap to analyze.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/npc/npc-combat.cpp` | No payload cart gate in `tryFire` | Fire rejected unless self+target on level, in leash, LOS | Authoritative fire fix | Remove `emitPayloadFireGate` and the gate block |
| `src/network/server-gamemode.cpp` | Return toggled on the level band | Latched Return episode + route spine only when off-level | Stop oscillation | Remove latch maps and restore the bit expression |
| `src/network/server-npcs.cpp` | Aim target could be anywhere | Proposed filter to cart leash/band | Keep targets near cart | Drop the proposal |
| `docs/specs/gamemodes/payload.md` | No fire/latch/target decision | Dated decision entry | Durable record | Remove the entry |
| `docs/specs/npc-behavior/npc-behavior.md` | No fire/latch/target decision | Dated decision entry | Durable record | Remove the entry |
| `devscripts/events-query.py` | Absent | New summarizer | Analysis tool | Delete the file |

# Contract / ABI changes

- Contract: no packet, schema, or config-schema change. New events
  `npc.fire-gate` (change-edge) and the existing `npc.fire-blocked` carry payload
  fields.
- Version bump: none.
- Compatibility: payload only; other modes are unaffected because the gate is
  guarded by `utilityContext.payloadObjective`.

# Evidence

- Build attempt `game-dll-20261206T043113285769Z-5aa0ad` (request
  `build-request-be5d28d6b3c6`) failed at codegen before compiling:
  `codegen check failed: packet_registry_codegen.py` (stale
  `config/hot-reload/packet-ledger.json` after source line shifts). Postmortem
  total 17.859 s, header fanout estimate 99, mean host CPU 66.1%, minimum free
  memory 2946.2 MB, no compile phase ran.
- Fix: ran `python devscripts/packet_registry_codegen.py` then
  `python devscripts/packet_registry_codegen.py --check` ->
  `[PACKET CODEGEN] ok packets=82`.
- Published build attempt `game-dll-20261206T044829718243Z-0092ff` (request
  `build-request-7ac786927a19`): generation **1060**,
  `build\game\generation-1060\game-g1060.dll`, SHA-256
  `3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d`.
  Postmortem: compile 646.7 s, link 5.2 s, total 695.0 s (budget 600 s, over by
  95 s), queue_wait_max 472.75 s, peak host CPU 100%, minimum free RAM 288 MB.
  `src/network/server-gamemode.cpp` was the slowest TU at 114.9 s. The 99-source
  `npc.h` fanout (npc-server-perf base-class change) caused 93 extra compiles;
  this session deliberately kept its latch state out of `npc.h` for that reason.
- Visible runtime run `20261206_050735`: generation 1060, `mimita-pipes`,
  launch mode 33, `tdm-validation`, 24 NPCs, visible client. Journals:
  `logs/2026-12-06/20261206_050735/{server-01,client-01}/events*.jsonl`.
  Analyzed with `devscripts/events-query.py` and
  `.dev/analyze-payload-proof.py`.
  - **Shots:** 5 total (previous run `20261206_015110_01`: 711, 711/788 from >2 m
    below the cart). All 7 `npc.fire-gate` allow samples have `in_volume=true`,
    `|self_level_delta_m| <= 2.0`, and `target_cart_distance_m <= 15.3`.
    `npc.fire-gate` denials: self_off_level 74, target_off_level 56,
    self_out_of_leash 17, target_out_of_leash 1, no_los 4. Every shot passes
    this gate before firing, so there were zero shots from >2 m below the cart.
  - **Targeting:** `payload.npc-engage-denied` off_level 2023, out_of_leash 5;
    `npc.target-changed` reasons squad_focus 1089, retaliation 61,
    module_scored 13 (slice C filter not yet applied, so far targets are still
    selected; the fire gate prevents the shot).
  - **Return:** 149 starts (137 out_of_volume, 12 off_level), 126 clean `arrived`
    ends, 34 timeout re-plans. Previous run: 378 start / 379 end. Return no
    longer toggles every few seconds.
  - **Occupancy (open):** `payload.npc-home` in_volume 196/4440 (4.4%), level
    delta median -8.54 m. Last `payload.cart-trace` at tick 11456: **1/24 in
    volume**, 21/24 returning, level delta median -9.59 m, cart at
    `[61.07, -41.19, 885.30]`, 368.3 m travelled, `advancing=true`. 351
    `npc.stuck-episode` records. This is the slice D/E arrival blocker, not a
    fire or Return regression.
- One residual `npc.utility-decision` with `goal=KillTarget` occurred at spawn
  before the cart objective was known (`objective_known=false`,
  `payload_engage_allowed=false`, level delta 902 m). It did not fire (the gate
  denied it), but slice C should also suppress combat goals until the payload
  objective is known.
- Client launch-mode 79 ("Payload - mimita-pipes 24 actors") failed readiness
  twice with generation 1060 (`20261206_050500`: hello accepted but client reset
  with `local_player_id=0`, `snapshots_received=0`; `20261206_050242`: client
  ACCESS_VIOLATION after `client.first-frame`). Launch mode 33 works with the
  same EXE+DLL; this is a client-join blocker to route to `client-perf`, not the
  server fire gate (the server held ~60 Hz with 1 actor).
- Runtime proof of the hero behavior (90% of living NPCs at the cart level) is
  **not** achieved; human visual acceptance is not claimed.

# Validation

- `python devscripts/packet_registry_codegen.py --check`: pass (packets=82).
- `python devscripts/events-query.py <journal> --stats`: verified on a live
  server journal (correctly reported 21.9 MB / 7278 events / 15.8 s / 461.4
  events/s and top event types).
- Whole-game DLL build: **published generation 1060** (attempt
  `game-dll-20261206T044829718243Z-0092ff`).
- Visible run `20261206_050735` (gen 1060, mode 33): A-B verified as above;
  arrival/occupancy still open.

# Follow-ups

- Slice C: apply the current proposal `proposal-d58e3d9cf41d`
  (`.dev/propose/server-npcs-payload-target-filter.patch`, regenerated against
  the post-build file) to `src/network/server-npcs.cpp` after
  `npc-server-perf` releases the lease, and also suppress
  `KillTarget`/`FocusTarget` until the payload objective is known.
- Slice D/E (the measured remaining blocker): 351 `npc.stuck-episode`, median
  level delta -9.6 m, 21/24 still returning at tick 11456. The authored route
  brings NPCs beside the cart but the final vertical approach does not complete.
  Next check: near the cart, target the reachable cart surface/rendezvous and
  drive the existing climb/jump/rocket techniques; add `npc.path-progress`,
  `npc.reversal`, and `npc.corner-stuck`; unstick after ~2 s without route
  progress.
- Slice E: run-from-spawn speed (route entry at actor level, rendezvous ahead,
  techniques); no cart respawn.
- Slice F: full `npc.window` batch, observer bundle, ring buffer, event budget
  (`issue-879697346dab`). `devscripts/events-query.py` is the first analyzer.
- Slice G: 60 Hz re-measure and per-tick sub-phase instrumentation
  (`issue-067bf728d818`), owned by `npc-server-perf`; the gen-1060 build
  postmortem shows compile/resource pressure, not runtime tick instrumentation.
- Client join blocker on launch mode 79: route to `client-perf`; use mode 33 for
  the payload proof until fixed.
