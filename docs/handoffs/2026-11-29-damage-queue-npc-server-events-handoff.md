# Handoff — 2026-11-29 — damage queue: all-victim client queue done, NPC events blocked

Agent: `perf-240-60`. Issues: `issue-7451c3a8f6bb` (client hits vs authoritative
damage), `issue-8bfc1ca56222` (Horde 60 Hz / 240 FPS).

## State

The client damage-queue fix and the all-victim generalization are implemented
and compiled into **game DLL generation 904**. The local-player flush is ready;
the remote/NPC queue is ready but receives no NPC input because the server sends
no per-hit confirmed-damage event to NPC victims.

## Files

- `src/network/pending-victim-damage.h` (new): bounded remote-victim queue API.
- `src/network/pending-victim-damage.cpp` (new): per-victim queue, bounds
  3 entries / 120 ms / 512 total, spawn-generation and monotonic-health guards,
  applies to `ctx.remoteNpcs` / `ctx.remotePlayers` (`Player::currentHp`).
- `src/network/multiplayer-reconcile.cpp`: global flush — any victim crossing
  the bound flushes the local queue and every remote/NPC queue in one step,
  spawns one effect at the local player, logs `client.damage.queue-flush` with
  `local_applied`, `remote_applied`, `oldest_age_ms`, health before/after.
- `src/network/multiplayer-projectiles.cpp`: queues non-local victims via
  `mpQueueRemoteVictimHealth` in the `else` branch of the confirmed-damage
  handler.
- `src/network/disagreement-visuals.{h,cpp}` + `config/serverdisagree.json`:
  `spawnDamageQueueFlushEffect` (10 x 50 m white beam segments, 1 m thick, loud
  bass, "server disagree: damage queue applied").

## Build evidence

- Generation **900**: local flush + effect (`multiplayer-reconcile.cpp` changed,
  link resolved the effect).
- Generation **904**: all-victim queue (`changed_paths` include
  `pending-victim-damage.cpp`, `multiplayer-reconcile.cpp`;
  `multiplayer-projectiles.cpp` compiled 36.7 s; postmortem 115 s, compile 87 s,
  link 8.3 s).
- Builds under five-agent load took 700-1080 s and one hit the worker timeout;
  a later build at 4 GB free finished in 115 s. Quiet-host rule matters.

## Blocker (server side)

`src/network/server-damage.cpp::queueServerDamageConfirmedEvent` takes
`const ServerPlayer& target` and is only called for player victims (see the
`npc_hits_player` path in server-npcs.cpp). NPC-vs-NPC damage goes through
`applyActorDamage` and emits no `DamageConfirmedEventPacket`, so clients only
see NPC health in snapshots. A 99-NPC Horde run on gen 904 had 8 kills and 428
projectiles but zero `client.damage.queue-flush` and zero `npc.damage` events.

## Next steps

1. Server: generalize the confirmed-event send to an actor victim descriptor
   (id, kind, spawn generation, healthBefore/After, killed). Call it from the
   NPC damage sites (hitscan, projectile, melee, physical contact, gamemode
   damage volumes).
2. Relevance-gate and rate-limit those sends per client (distance/visibility,
   max per tick). Do not broadcast one packet per NPC hit at 99 NPCs; that
   fights the 60 Hz/240 FPS target.
3. Client: no change expected; the queue already consumes the packet.
4. Proof: pinned Horde run with NPC damage showing one `client.damage.queue-flush`
   with `remote_applied > 0`, no health regression, and the beam/bass/label;
   then a human visual check.
5. Perf program remains: harness, client remote-actor cost (NetworkEntities
   25.6 ms), remote-entity processing, effects/animation/allocations, server tail
   determinism, 10-minute acceptance on a quiet host.

## Ownership / coordination

`src/network/server-damage.cpp` and the packet send path are the server/network
owner's; coordinate before editing. `rocket-rl-parity` owns the vehicle files
touched only as compile unblocks. `payload-contest-tech` had a stale build
request released after the dev-loop restart (daemon 6440 -> 29288).
