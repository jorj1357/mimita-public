# Handoff: session lifecycle, invariants, and spawn/ack recovery

Date: 2026-12-03. Lane: **shot-and-swarm-2**. Continues
`docs/handoffs/2026-12-03-shot-queue-npc-continuation-handoff.md`.
Issues: `issue-058f36d86d25`, `issue-d2a8614db704`, `issue-8bfc1ca56222`.

## What is done

### Specs (read these first)

- `docs/specs/networking/session-lifecycle.md` — the new state machine and
  spawn/ACK/session-adoption/per-life-equip contract.
- `docs/specs/dev-loop/invariants.md` — the must-always-work list, checker,
  loud failure, attribution, ownership.
- `config/invariants/network-lifecycle.json` — nine machine-readable
  invariants.
- `devscripts/invariant-watch.py` — checker. It reads all rotated journals and
  prints green/red with owner, evidence, commits, dirty paths.
- Amendments: `networking.md`, `weapons.md`, `launch-feedback.md`.

### Implementation saved (build pending)

- `multiplayer-projectiles.cpp` / `multiplayer-context.h` /
  `multiplayer-tick.cpp`: client adopts a rotated server session for spawn
  packets, clears stale dedupe, ACKs; ordinary mismatches log once.
- `server-runtime-module.cpp`: spawn ACK timeout at 120 ticks, two re-publishes,
  then force `Active` with `server.spawn.ack_timeout.forced`.
- `server-attack.cpp`: owned-weapon equip adoption (no post-respawn
  `weapon_not_equipped`); stale spawn generation checked first.
- `server-attack-clock.{h,cpp}` + `server-attack.cpp` + `server-projectiles.cpp`:
  simulation-time queue/cadence clock, advanced once per tick, capped 250 ms.

## Build status at handoff

Live generations **999/1000** are published from the current source revision.
The session-lifecycle files are linked in gen 999; the no-op attempt
`...1c38e3` confirmed the DLL matches the tree.

A P0 startup regression was found while proving it: isolated runs
`20261203_211531` and `20261203_212226` stop at `npc.navmesh.prewarm` and never
log `network_bind`; `launch.server_bind` is red. Cause: the global-profile
prewarm fallback in `src/network/server-npcs.cpp` launches a second full-map
bake in every mode because any profile in the registry selects recast. Minimal
fix applied (lease holder inactive >1h, P0): the fallback is removed; explicit
env controls remain. Issue `issue-8f8147abb1ec`. That fix published as
**generation 1003** (attempt `...b3add3`, 47.8 s). A startup run still stopped
before `network_bind`, now before the prewarm event.

Second P0 fix: `src/game/server-policy-module.cpp` now skips the synchronous
`RecastNavigationBackend::prepare` bake by default (its own comment recorded
startup heap corruption in that bake). Opt-in `MIMITA_NPC_NAV_SYNC_BAKE=1`.
Published as **generation 1005** (attempt `...2c7e08`, 142 s).

**Startup P0 verified fixed:** run `20261203_214059` (gen1005, atdm,
counterstrike) reached `server.startup.stage network_bind` with
`actual_bind=127.0.0.1:63175`; `launch.server_bind` is green.

**New P0:** the server crashes ~1.4 s after spawn generation 2 and
`npc.spawn.resolved`: access violation `0xc0000005` at
`game-g1005.dll+0x84e24e`, stack in the game server policy module. Dump:
`C:\Users\guita\AppData\Local\MiMITA\crashes\crash-2026-12-03_16-41-29-13248.dmp`.
New invariant `launch.server_alive` is red. Issue `issue-867117dc2f01`; NPC and
server owners were messaged.

**Async prewarm fix:** mode-requested NPC navmesh prewarm is enabled off-thread
(`allowRecastPrewarm`); the sync bake stays skipped. Attempt `...bad871`
(gen1006) failed at link on a missing cached object after
`recast-navigation.bak-20261203T215735Z` was quarantined mid-build; no compile
error. Retry `build-request-360aa6576506` published **generation 1007**. Run
`20261203_220704` still crashed ~3 s after gen2, matching the spawn-ACK-timeout
re-publish path.

**Spawn-timeout crash fix:** `tickSpawnAckRecovery` now forces Active on timeout
instead of calling `completeAuthoritativeSpawn` from the players phase. The note
was absorbed into build `...e623a2`, publishing **generation 1009** with
`changed_sources = [src/game/server-runtime-module.cpp]`. The dev-loop daemon
was restarted (old 3612 wedged, new 24080; watchdog 26992; game pair
`20261203_220224` preserved).

**Green proof (run `20261203_223415`, gen1009, TDM/atdm):** server_alive,
server_bind, spawn.activates, attack.first_accepted, respawn.activates_and_equips,
reliable.spawn_acked, damage.presentation, and server.tick_alive all PASS.
25 commands -> 24 fired / 1 aim_invalid; 5 rocket shots produced 5
`server.projectile.spawn` records. Remaining red: `launch.mode_started` and
`launch.room_code_visible` (Agent C, leased), and `reliable.session_adopted`
(high; three mismatches during rotation, but spawn adoption worked).

Next steps:

1. Agent C: room-code wait/retry and mode-active readiness.
2. Exercise the queued fire at a low server tick (the sim-clock path is in the
   build; this run had at least one accepted shot and one `aim_invalid`, not a
   cooldown reject).
3. Per-weapon blood proof (revolver and shotgun) with a controlled aim.
4. Re-run the invariant report until the two remaining critical reds are green.

## First next steps

1. Confirm the build published. If not, re-request after the queue clears with
   the queued note `3c13d57adb7a`; read the postmortem.
2. Run `python devscripts/invariant-watch.py --run <new-run>` against a pinned
   run with a real player. Required green: `spawn.activates`,
   `attack.first_accepted`, `respawn.activates_and_equips`,
   `reliable.spawn_acked`, `reliable.session_adopted`.
3. If `spawn.activates` is still red, inspect
   `client.session.adopted` / `server.spawn.ack_timeout` in the run journals;
   the client adoption and server timeout are independent recoveries.
4. Prove three lives: spawn, fire, die, respawn, fire, repeat. The rocket must
   fire on life 2+ without a manual re-equip.
5. Update the issue and changelog with the run ID, generation, and invariant
   report; do not close until green.

## Remaining work

- **Agent C (dev-loop):** `devscripts/dev-loop.py` is leased by `rl-controls`
  (and `server.h` is leased by the same agent). The room-code wait/retry and
  readiness gate need that lease. The checker already makes an empty room code
  loud (`launch.room_code_visible`).
- **Impact presentation:** spec says one batch packet (1 revolver, N shotgun).
  Implement the shared client effect function first, then the batch. Do not
  merge damage authority; it is already one `server.damage.applied`.
- **Checker broadcast:** `--raise` prints the exact coordination/issue command.
  Automate `agent-coord alert` + dashboard banner next.
- **Agent D proof:** three-life scenario and last-green tracking are specified
  but not yet an automated runner step.

## Ownership / leases

My edit leases were taken on `multiplayer-projectiles.cpp`,
`multiplayer-context.h`, `multiplayer-tick.cpp`, `server-runtime-module.cpp`,
`server-attack.cpp`. `server.h`, `server-players.cpp`, and `dev-loop.py` are
held by `rl-controls`; do not edit them without a lease or a reply.
