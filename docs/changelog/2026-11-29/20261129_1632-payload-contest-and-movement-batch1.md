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
