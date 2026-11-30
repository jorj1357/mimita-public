# 2026-11-29 — Damage-queue flush, server-disagreement beam, and the 240/60 execution start

Agent: `perf-240-60`. Issues: `issue-7451c3a8f6bb` (client-visible hits vs
authoritative damage), `issue-8bfc1ca56222` (Horde 60 Hz / 240 FPS).
This session started the plan: locate the queued-damage owner, implement the
explicit flush + effect, and begin the pinned perf baseline. The perf program
itself (client render, server tail) is not solved here.

## First cause: the local damage queue is deliberate

`src/network/multiplayer-projectiles.cpp` queues each authoritative
`HitConfirmed` change as `PendingVictimHealth` with
`applyAtMs = now + remoteEffectMaximumHoldMs` (default **250 ms**).
`src/network/multiplayer-reconcile.cpp::mpDrainPendingVictimHealth` only applies
the HP drop when the attacker's visual timeline has rendered past the shot tick
or the max-hold elapses; NPC damage (`shooterId == 0`) applies immediately.
On a slow frame or a stalled timeline several hits accumulate, then all apply
in one frame — the reported "get all the queued damage at once, without a
matching shot".

## Change (compiled in generation 900)

- `src/network/multiplayer-reconcile.cpp`: bounded backlog. When the queue has
  >= 3 pending entries or the oldest is >= 120 ms, the whole queue is applied in
  one explicit step instead of waiting for the visual timeline. Emits
  `client.damage.queue-flush` with queued count, oldest age, max hold, health
  before/after, killed, tick, position.
- `src/network/disagreement-visuals.cpp/.h`: `spawnDamageQueueFlushEffect` —
  a white sky beam of 10 stacked 50 m segments (1 m thick), one loud bass cue
  (`serverdisagree`, pitch 0.6, volume 1.0, 400 m range), and the label
  "server disagree: damage queue applied (N hits, T ms)".
- `config/serverdisagree.json`: `damageQueueFlush` block (segments, length,
  thickness, lifetime, color, label, sound).
- Shared-build unblocks recorded separately: `src/vehicles/vehicle-system.cpp`
  line 4849 `const VehicleProfile*` -> `const auto` (`profileFor` now returns
  `ProfilePtr`), and the stale `config/hot-reload/packet-ledger.json` was
  regenerated with `devscripts/packet_registry_codegen.py`. The vehicle owner
  (`rocket-rl-parity`) was messaged with the exact line.

## Build and dev-loop state

- Published generation **900** (`build/game/generation-900/game-g900.dll`),
  `changed_paths` include `src/network/multiplayer-reconcile.cpp`; header
  dependents (`engine-tick-net.cpp`, `engine-tick-render.cpp`, ...) recompiled
  and the link resolved the new effect symbol.
- Postmortem: total 707.8 s, compile 678.7 s, link 9.8 s, peak host CPU 100 %,
  minimum free RAM 13.6 MB. Slowest TUs: map-editor 530 s, main-systems 457 s,
  server-gamemode 405 s. Cause: full rebuild plus extreme host pressure from
  five concurrent agents/test runs, not a cache fault.
- Dev-loop restart per the restart skill: a shared build attempt had made no
  progress for ~18 minutes (four `cc1plus` at ~6 % CPU; three TUs had taken
  1000-1035 s), and the control endpoint was unresponsive. Old daemon 6440 ->
  new daemon 29288 under the preserved watchdog 26732. No healthy game pair was
  running; none was stopped. The stale `build-request-b9662230a073`
  (payload-contest-tech) was released as superseded and its owner was messaged.

## Runtime evidence and the proof gap

Three pinned agent runs on generation 900 (Horde 99 NPCs at dust2cyberiav4,
TDM atdm 5 NPCs, FCS dust2cyberiav4 20 NPCs): the server applied damage
(6 `server.damage.applied` in the FCS run) but **none to local player 1**, so
the client `pendingVictimHealth` queue never filled and no
`client.damage.queue-flush` fired. The flush path and the beam therefore have
build evidence and source evidence, not yet a pinned runtime event.

Next proof step: a scenario that reliably damages the local player (human
playtest, or a test-only injector that queues 3 confirmed hits), then verify
one `client.damage.queue-flush`, no unbounded queue growth, and the visible
beam/bass/label. Do not claim the user-visible effect until that run exists.

## All-victim queue extension (generation 904) and the server-event blocker

Added `src/network/pending-victim-damage.{h,cpp}`: a bounded presentation queue
for **non-local victims** (remote players and NPC replicas), fed from
`DamageConfirmedEventPacket`. Same bounds as the local player (3 entries,
120 ms, 512-entry cap). When any victim crosses the bound, `mpDrainPendingVictimHealth`
flushes the local queue and `mpDrainRemoteVictimHealth(ctx, true)` flushes every
remote/NPC queue in one step, then spawns the single disagreement effect and
logs `client.damage.queue-flush` with `local_applied`/`remote_applied`.

Build generation 904 (`changed_paths` includes `pending-victim-damage.cpp` and
`multiplayer-reconcile.cpp`; `multiplayer-projectiles.cpp` compiled at 658/658;
postmortem 115 s total, compile 87 s, link 8.3 s).

**Blocker found:** `queueServerDamageConfirmedEvent` (server-damage.cpp) only
takes a `const ServerPlayer& target` and is called only when the victim is a
player. NPC-vs-NPC damage goes through `applyActorDamage` with no confirmed
event, so the client never receives per-hit NPC damage — NPC health only arrives
in snapshots. The remote queue therefore has no NPC input yet, and a 99-NPC
Horde run on generation 904 logged zero `client.damage.queue-flush` events.

Next step (server owner): generalize the confirmed-event send to an actor victim
(id, kind, spawn generation, health before/after, killed), call it from the NPC
damage paths, and send it only to relevant clients (distance/visibility gated
and rate-limited, because 99 NPCs in sustained combat cannot broadcast one
packet per hit). The client queue is already ready for those events.


## Perf baseline (unchanged by this session)

Still the generation-893 sample: client median ~24.7 FPS with
`Rendering::Actors::NetworkEntities` 25.6 ms (19.3 self); server 1.39 % of
ticks > 100 ms and `npc_avg` 30.5 ms mean. The staged plan (harness, client
render/LOD/batching, remote-entity processing, effects/animation/allocations,
server tail determinism, 10-minute acceptance) is the next body of work.
