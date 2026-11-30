# Payload contest and NPC movement tech, batch 1

- Task ID: `work-c287950b52dd`
- Agent: `payload-contest-tech`
- Issue: `issue-1d1b9c62ac08` (Payload Arcade NPCs fall through the world)
- Date, time, timezone: 2026-11-29T21:32Z, ISO 8601

# Requested behavior

The user wants a fully NPC-vs-NPC payload game that is heavily contested and
that can finish: either the attackers push the cart the whole 787.34 m route on
mimita-pipes, or the defenders hold the box through overtime. Every NPC is
elite/ultra difficulty and should use movement tech as normal movement: rocket
jump, bhop with air strafing, air dash, down-dash speed, slope launches, and
shortcuts instead of the long way. At least once, an entire team should be at
the cart, and attackers should barely be away from it.

# Exact implementation changes

1. `src/npc/npc-behavior-module.cpp` `assignPayloadRole`: every attacker gets
   role 1 and every defender role 3. Removed the push-cap slot split and the
   outside holding ring. Attackers ring the cart hull (~1.2 m); defenders ring
   the interaction-box mid-radius (~5.5 m), so both teams are inside the box.
2. `config/gamemodes/payload.json`: `max_push_attackers` 6 -> 64 (no role cap),
   `push_meters_per_second_per_attacker` 10.0 -> 2.0. The old 10.0 with no cap
   would have moved the cart at 120 m/s with 12 pushers. 2.0 was fitted from the
   measured net-positive time: predicted 796 m over a round.
3. `src/npc/npc.cpp` bhop: the hold now starts for `elite` and `ultra_elite`;
   ultra keeps a longer hold (base 75 ticks vs 45). The spawn-wave spread for
   rocket jumps moved from the input owner into `npc-traversal.cpp` so the
   one-shot per traversal cannot be dropped; the same 1-in-21 tick spread is
   preserved.
4. `src/npc/npc.cpp` movement metric: the `fun_cs_rush`-only gate is replaced by
   `StructuredLogger::shouldLog(NpcMovement, Important)`, so every NPC emits the
   1 Hz metric and `npc_movement` in `config/debuglogger.json` is the switch.
5. Rocket jump: `npcFindRocketJumpWeapon` (declared in `src/npc/npc-internal.h`,
   defined in `src/npc/npc-traversal.cpp`) searches the loadout for a
   rocket-family weapon with ammo. `npcCanRocketJump` uses it, so the traversal
   can choose a rocket jump even when the launcher is not equipped. On the
   request tick, `npc.cpp` equips that launcher, clears any reload on it, and
   sets `rocketJumpRequested`; the shared rocket owner applies the projectile,
   self-damage and knockback, and the normal weapon choice resumes next tick.
6. Air strafe: while airborne, `moveDir` gets an alternating lateral component
   (`sin(t*12) * 0.6`) so source-style air acceleration adds speed toward the
   goal. Aim is unchanged.
7. Slope launch: new `NpcNavigation::groundNormalAt` in
   `src/npc/npc-navigation.{h,cpp}` returns the up-facing floor normal and
   height (highest downward ray hit). A grounded actor running up a 23-63 degree
   ramp at >6 units/s sets dash and jumps at the lip; emits `npc.slope-launch`
   (1/s) with speed, normal and z.
8. `src/gamemode/payload-runtime.{h,cpp}`: added
   `metricsAttackerAbsentSeconds`, `metricsMaxAttackerAbsentSeconds`,
   `metricsDefenderAbsentSeconds`, `metricsMaxDefenderAbsentSeconds`, reset and
   accumulated per tick; emitted by `payload.team-metrics` in
   `src/network/server-gamemode.cpp`.
9. Net push in `src/gamemode/payload-runtime.cpp`: when attackers > defenders,
   the surplus pushers move the cart at `(attackers - defenders) * rate`;
   each defender negates one pusher. Any defender still blocks/denies and the
   box stays contested. `blocked_meters` now counts the negated pushers.
   Without this rule the cart was frozen whenever any defender was in the box,
   which made a contested round a permanent stalemate (measured 160.7 m of
   787.34 m in 480 s, no end event).

# Build and identity evidence

- Batch 1 (items 1-8): build notes `3f87f59ce2a1`; request
  `build-request-b9662230a073` (superseded by a queue race), then
  `build-request-da2009bd892a` published generation 897. The 897 snapshot
  matches the tree, the newest objects for `npc.cpp`, `npc-traversal.cpp`,
  `npc-behavior-module.cpp`, `payload-runtime.cpp` and `server-gamemode.cpp`
  are from the 19:5x compile wave, and `game-g897.dll` contains the new strings
  `npc.slope-launch` and `max_attacker_absent_seconds`.
- Net push (item 9): build note `1b8a9f379c6b`; request
  `build-request-e06b9fbcc693`; published generation 900 with a fresh
  `payload-runtime.cpp` object at 20:27Z and the net-push source in the
  snapshot. `push_meters_per_second_per_attacker` 2.0 is config-only and needs
  no DLL.

# Runtime evidence

Run `20261129_200150` (gen 897, mimita-pipes, payload, 23 NPCs, 948.6 s):
- 48 `payload.team-metrics` samples over 480.6 s active; 43 had attackers,
  38 had defenders, 34 had both; max 10 attackers and 10 defenders;
  both_seconds 314.0, blocked_seconds 314.0; max attacker-absent 8.1 s.
- Cart 160.7 m of 787.34 m; no round end (permanent stalemate).
- `npc.rocket-jump` 106 (previously 0 in every payload run).
- `npc.movement-metric` 11,047 samples for all 23 NPCs; example actor 100013 in
  a 307 s life: 1424 dashes, 316 air dashes, 155 down dashes, 185 jumps,
  43 bhops, 52% airborne, max planar 78.2 m/s, 3.9 km path for 125 m net
  displacement, objective distance 14.8 m.
- 0 crash, 0 below-map respawns.

Run `20261129_203806` (gen 900, net push at 0.5): the round ENDED by
`payload.overtime-expired` at t=701.97, tick 27530, distance 160.86 m, and
`round.result` winner_team=1 (Defense), reason 3. Round-1 final:
elapsed 440.2 s, pushed 160.9 m, blocked_m 117.4, blocked_s 172.8,
both_s 172.8, max 10 vs 10, max attacker-absent 28.3 s. `npc.rocket-jump` 130.

Run `20261129_205522` (gen 900, net push at 2.0): the round also ended by
`payload.overtime-expired` at t=1622.15, tick 36883, distance 215.04 m,
`round.result` winner_team=1 (Defense), reason 3. 60 samples, elapsed 598 s,
pushed 215.0 m, blocked_m 1723, blocked_s/both_s 445.7, max 8 attackers vs
9 defenders, last sample 0 attackers / 3 defenders, max attacker-absent 10.0 s.
The server ticked at ~23 Hz under host load, so the round took ~27 minutes.

Proof tasks: `task-proof-b03a61010430` (defender hold win) and
`task-proof-fa01db187e68` (rocket jump in payload) = proven.

# What is proven and what is not

Proven: the NPC game is contested (10 vs 10 in the box, hundreds of seconds of
both-team occupancy), it terminates, and defenders win by holding overtime in
two independent rounds on generation 900. Rocket jump is reachable in normal
payload play and the movement metric shows bhop/air-dash/down-dash activity.

Not proven: the attacker finish. The cart peaked at 215.0 m of 787.34 m (27%).
Net-positive time is small because defenders are usually equal or greater in
the box and respawn in 0.01 s. `npc.slope-launch` is 0: no mimita-pipes surface
met the normal/speed/lip condition; the event and query exist but are
unexercised.

# Reverse steps

| File | Reverse |
|---|---|
| `src/npc/npc-behavior-module.cpp` | restore the push-cap/ring role assignment |
| `src/npc/npc.cpp` | restore the elite-only bhop gate, the fun_cs_rush metric gate, remove air strafe and slope launch, restore the equipped-weapon rocket check call site |
| `src/npc/npc-traversal.cpp` | restore `npcCanRocketJump` equipped check and the original RocketJump case |
| `src/npc/npc-internal.h` | remove `npcFindRocketJumpWeapon` |
| `src/npc/npc-navigation.{h,cpp}` | remove `groundNormalAt` |
| `src/gamemode/payload-runtime.{h,cpp}` | remove absence metrics and net push; restore the defender-freeze rule |
| `src/network/server-gamemode.cpp` | remove the four absence fields from `payload.team-metrics` |
| `config/gamemodes/payload.json` | restore `max_push_attackers` 6 and rate 10.0 |
| generated artifacts | generations 897 and 900 are append-only; keep |

# Pre-existing changes preserved

`src/npc/npc.cpp` had uncommitted peer edits (nav diagnostics in
`npc.movement-decision`, a ledge-ascent guard, per-actor rocket-jump/volley
spread, reaction-time spread). They are preserved; the rocket-jump spread was
relocated into `npc-traversal.cpp` to keep its behavior while making the
one-shot request reliable. The live RL run and other agents' processes were
preserved; only this agent's runs were stopped.

# Remaining work

1. Give attackers a finishing window: raise `respawn_seconds` from 0.01 s, or
   make defenders slow the cart instead of negating a pusher. Then rerun the
   full round and prove `payload.finished`.
2. Exercise `npc.slope-launch` on a ramp-bearing map, or relax/tune the
   normal-speed-lip condition, before claiming the slope tech.
3. The round takes 20+ minutes of wall time under host load; schedule the
   proof run off-peak or reduce concurrent runs.

# Follow-up: spec-first updates (same session)

The user asked for the spec to be the durable record and for the payload spec
to be accurate to the new behavior. Spec-only changes (no source edit, no
build):

- `docs/specs/gamemodes/payload.md`:
  - Status/owner/companions block; the spec is a TARGET CONTRACT, not a
    "works" claim.
  - New **Evidence contract** before the design sections: good events, bad
    events, and accuracy indicators (the README proof contract).
  - §0.12 implementation update: net push, all-team contest roles, movement
    tech status, metrics, and the proven/unproven split.
  - §5 rewritten to the net model (`net = max(0, attackers - defenders)`; one
    defender cancels one attacker; no push cap; no speed cap pending the
    decision; 2.0 m/s base).
  - §6 cart proximity VFX: client-side green sphere, (0,255,0), 1.0 diameter,
    alpha 0.5 -> 0.0, 10 tick lifetime, rises 0.1 m/tick, shared effect pool,
    no replication.
  - §7 greybox-first mapping method (fights first, gray blocks, route, then
    geometry) and any map is allowed if it authors the route/spawns.
  - §8 instant respawn 0.01 s and "multiple spawns later".
  - §12 contest role assignment and movement-tech requirements.
  - §20 NPC-vs-NPC acceptance status.
  - §22 handoff checklist (pre-existing peer text preserved).
  - §23 Decision log: net push, instant respawn, proof goals, no cart/push cap,
    ramps/walls/ability reset, shortcut preference, cart VFX, open decisions.
  - §24 History: regressions, tried/did not work, currently working, open gaps.
- `docs/specs/movement/movement.md`: ramps 5-85 degrees, walls 90 degrees,
  contact resets abilities, wall jump/climb/rocket jump are legal movement.
- `docs/architecture/player-npc-systems/npc-movement.md`: NPC wall traversal
  and shortcut-selection requirement with the proof events.
- `docs/specs/dev-loop/spec-authoring.md`: now defers to the normative
  `docs/specs/README.md` standard and `docs/workflows/spec-first.md` workflow.
- `docs/ROUTER.md`: the spec-first paragraph and the normative standard link.

Chat decisions promoted with context ids `ctx-27e7bbfa2b50`,
`ctx-5e6c4f079d7b`, and `ctx-7a75457a993b`; issue `issue-1d1b9c62ac08`.

No code, build, or runtime change in this follow-up.

## Spec refinement (same session, latest decisions)

- Attacker win is defined as **unit coordination**: attackers move as one
  group, kill or push the defenders off the cart, then keep pushing by staying
  near it. Proof is `payload.finished` with a sustained net-positive window and
  `max_attacker_absent_seconds <= 10 s`, not a lucky sample.
- All movement options are declared **equal and combinable**: walk, jump, ledge
  drop, rocket jump, bhop, air strafe, down-dash onto a slope, bounce off
  another actor, dash into a slope, wall jump/climb, wall rocket jump.
- Shortcut stage 2 (nav-graph capability edges) is explicitly **deferred**; the
  navigator heuristic is the approved first proof.
- Open decisions are kept in the spec, and the normative standard
  (`docs/specs/README.md`) plus the workflow now require every agent to surface
  them when the spec is read, discussed, or changed.
- The payload spec was rebuilt from the committed peer version plus the spec
  edits above after a formatting mistake concatenated its lines; no content was
  dropped, and the peer's §22 handoff/future-sections are preserved.

# Follow-up: slope gate, shortcut heuristic, cart proximity VFX (gen 911)

Spec-first note: the payload spec §23/§24 was updated with the decisions and the
measured results below before the implementation pass.

Changes (build note `6d16d37aca81`, request `build-request-555a073cd79e`,
generation 911):
- `src/npc/npc.cpp`: slope-launch ramp gate widened from 23-63 degrees to
  5-85 degrees (normal.z 0.08-0.996), per the spec.
- `src/npc/npc-navigator.cpp`: shortcut heuristic. When a plan exists but the
  planned walk is >1.6x the direct distance and the goal is above jump+dash
  reach, the navigator prefers a `findClimbStep` climb/rocket step.
- `src/engine/engine-tick-ui-overlays.cpp`: client-side cart proximity VFX.
  When the local player is within 8 m of the cart, one green sphere is spawned
  per simulated tick through the shared effect pool: 1.0 diameter, alpha 0.5
  -> 0.0, 10 tick lifetime, 6 m/s rise, no gravity, no server event.

Runtime, gen 911, run `20261129_231318` (mimita-pipes, 23 NPCs, 12 min cap):
- `npc.climb-step` 218, `npc.rocket-jump` 137 (vs 3 and 26 early in the 897
  round): the shortcut heuristic is active.
- Cart reached 287.8 m of 787.34 m, up from 215.0 m on gen 900.
- Round ended by `payload.overtime-expired` (defense); 0 crash, 1 below-map
  respawn.
- `npc.slope-launch` still 0: the 5-85 gate alone is not enough on the
  mimita-pipes route; the grounded normal/speed/lip condition is not met. A
  bounded `npc.slope-probe` diagnostic is the next step.
- Attacker win still unproven. Measured limiter: the attacker spawn is fixed at
  the route start; at ~130 m of cart progress the nearest attacker respawn was
  ~84 m from the cart and grows with progress. The spec open decision records
  the options (forward spawn at the last checkpoint, route length, or accept
  that attackers rarely finish).
- Cart VFX is implemented but not visually verified; a client visual pass is
  still required.

No other processes touched; the run was stopped by this agent.

## Slope probe result (gen 914, run 20261129_233840)

Added `npc.slope-probe` (bounded 1/s) to diagnose why slope launch is 0. Two
samples in a 3-minute mimita-pipes round: `normal_z 0.999` (flat), speed 7.1 and
22.8, `up_dot 0`, `ramp false`. The route's walkable surface under the capsule
is flat (stairs/step tops), not an inclined ramp. The 5-85 gate is not the
blocker; slope launch needs authored ramps (greybox method) or payload1's ramps.
Decision recorded: fixed spawns for both teams, no forward spawn; the attacker
win is a movement/outplay and team-grouping problem, not respawn position.

## Slope launch proven (gen 921, run 20261130_023010)

The slope-probe diagnosis found the real bug: the ground-normal query searched
only 1.5 m below the capsule center, while the 3.5-unit capsule puts the floor
~1.75 m below the center, so the floor was almost never found (1 flat sample in
100 s). The query now uses the capsule height plus margin, and the launch no
longer requires a lip ahead (jumping on a climbing ramp converts the along-ramp
velocity).

Result, mimita-pipes, 3 minutes, 23 NPCs:
- `npc.slope-probe` 3,493 samples: 1,391 ramp, 436 climbing, `normal_z`
  0.470-1.000 (up to ~62 degrees).
- `npc.slope-launch` **129** events, speed 6.1-67.4 (mean 25.0), 0 crashes.
- Proof `task-proof-adb53fd7b206` = proven; report
  `.dev/measurements/20261130_023010-payload-slope-launch.json`.

The probe is still bounded per actor at 1/s and should be removed now that the
case is proven. The user's correction ("slopes are in mimita pipes all over")
was right: the map was fine; the query distance was wrong.

## Air-strafe/bhop gain metrics and wall jump (gen 926, run 20261130_053624)

Changes (build note `cd72ff5d68a4`, request `build-request-572e17189c53`):
- `npc.movement-metric` now carries `air_strafe_gain_mps`,
  `air_strafe_gain_ticks`, and `bhop_gain_mps` (positive planar speed gain while
  airborne with movement held, and at a bhop landing).
- Wall jump is allowed while following a route (not only when pathless) and
  `NpcJumpReason::Climbable` bypasses the recovery-hop cooldown so the shared
  contact reset can chain a wall climb. Bounded `npc.wall-jump` event with the
  wall normal.

Full round, mimita-pipes, 23 NPCs, 12 min:
- `npc.wall-jump` **352** (proof `task-proof-eba17d69ac91` = proven).
- `npc.slope-launch` **487**, `npc.rocket-jump` **141**.
- Cart peak **319 m** of 787.34 m (up from 287.8); round ended by
  `payload.overtime-expired` (defense). 0 crashes; 8 below-map respawns (up
  from 0-1: wall jumps/slope launches throw actors off edges).
- Gain fields: `air_strafe_gain_mps` in 10,003 of 11,121 samples (max 182.2),
  `bhop_gain_mps` in 968 (max 40.1). Caveat: the values include rocket/explosion
  impulses, so they are an upper bound, not pure input gain. An
  impulse-excluded metric is the next step.

The attacker win is still open: movement tech is now heavily used, but the
cart peak (319 m) and the defender overtime win show the remaining gap is team
grouping/coordination, as decided with fixed spawns.

## Payload attacker objective lock (gen 930)

Change: payload attackers (team 0) now get the same hard `MoveToObjective`
travel lock that FCS terrorists (team 1) already had. Previously the lock was
gated to `matchTeam == 1`, but payload attackers are team 0, so combat utility
could pull them away from the cart and they did not regroup as a unit.

Build note `c49aa9b5c977`, request `build-request-bdc91854e8d0`, generation 930
(npc.cpp present in the snapshot).

Proof attempt blocked: the root dev-loop refused `--start-test-run` with
"root dev-loop has a pending or active EXE build" from another agent for ~20
minutes, so the gen-930 full round did not run. The next agent should run:

```text
python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation \
  --test-launch-mode 15 --test-map mimita-pipes --test-game-generation 930
```

and check `max_attackers` near team size, `both_seconds`, cart progress, and
`payload.finished` / `payload.overtime-expired`. The lock is a one-pass local
behavior change; no schema or ABI change.

## Gen-935 grouping proof attempt: attacker lock works, defenders stuck

Run `20261130_063439` (gen 935, mimita-pipes, 23 NPCs, stopped at 12 min):
- Attackers grouped and pushed: `max_attackers` 8; cart 89 -> 293 m in the
  first 60 s of active play; then attackers dropped to 0 for ~150 s and the cart
  rolled back to 255 m, then returned to 310 m.
- **Defenders never contested.** Every defender stayed at the authored spawn
  `-120, 215, 903` at 100 HP; `defenders` was 0 for the whole round; 802
  `npc.stuck-episode`, 526 `npc.movement-progress-failed`, 0 `npc.death`.
- No `payload.finished` or `payload.overtime-expired` before the stop; 0
  crashes, 0 falls; `npc.wall-jump` 241, `npc.slope-launch` 315,
  `npc.rocket-jump` 77.
- Conclusion: the attacker objective lock (team 0) does what it was meant to do
  (attackers regroup at the cart), but the run is an uncontested push because
  the defenders cannot path from spawn to the cart. The attacker-win proof is
  blocked on that defender navigation defect, not on attacker grouping.

Next: diagnose the defender path (`npc.nav-plan-failed`, Recast start/end
polygon from the defender spawn, and the gen-900 -> 935 navigation changes), fix
it, then rerun the gen-935 proof.
