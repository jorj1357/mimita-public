# Session lifecycle spec, runtime invariants, and spawn/ack recovery

Date: 2026-12-03. Lane: shot-and-swarm-2. Issues: `issue-058f36d86d25`,
`issue-d2a8614db704`, `issue-8bfc1ca56222`.

## What was added

### Specs (source of truth)

- **`docs/specs/networking/session-lifecycle.md`** — the missing state machine:
  join → map → spawn → ack/active → playing → dead → respawn; reliable ordered
  vs event-deduplicated channels; session adoption; spawn ACK timeout and
  recovery; per-life equip identity; required good/bad events; three-life
  acceptance.
- **`docs/specs/dev-loop/invariants.md`** — the “must always work” contract,
  checker behaviour, loud failure, attribution, ownership, and noise rules.
- Amendments: `networking.md` (session lifecycle pointer), `weapons.md`
  (simulation-clock queue, one impact-presentation owner), `launch-feedback.md`
  (room code + spawn + mode readiness before “ready”).

### Runtime invariant registry and checker

- **`config/invariants/network-lifecycle.json`** — nine machine-readable
  invariants: mode started, room code visible, spawn activates, first attack
  accepted, three lives, spawn ACKed, session adopted, damage presentation,
  server tick alive.
- **`devscripts/invariant-watch.py`** — dev-only sidecar. Reads all rotated
  journals, evaluates the registry, prints a green/red report, and on failure
  names the owner, evidence, likely files, recent commits, and dirty paths.
  Supports `--watch`, `--json`, `--out`, `--raise`.

The checker was run against live run `20261203_193622_01` and correctly
reported:

- `spawn.activates` FAIL: generations 3/5/6/7/8 published but only 1 activated
  on both sides.
- `attack.first_accepted` FAIL: 0 accepted, 44 `spawn_invalid`, 8
  `weapon_not_equipped`.
- `respawn.activates_and_equips` FAIL: 1 life activated, need 3.
- `launch.mode_started` FAIL: no `network.mode.active`.
- `launch.room_code_visible` FAIL: `hud_room_code` empty.
- `server.tick_alive` PASS (after switching to `server.tick.rate.hz`).

That report is the loud failure the user asked for: any agent can run it and
see the same red facts with the likely owner and paths.

### Implementation (Agent A/B partial)

- **Client session adoption** (`multiplayer-projectiles.cpp`,
  `multiplayer-context.h`, `multiplayer-tick.cpp`): a spawn/respawn packet with
  a rotated server session is adopted, stale dedupe state is cleared, and the
  packet is ACKed instead of silently dropped. Ordinary mismatches log one
  `network.reliable.session-mismatch`.
- **Server spawn ACK recovery** (`server-runtime-module.cpp`): if a player
  stays `AwaitingSpawnAck` for 120 ticks, the server re-publishes the spawn
  (two retries) and then forces `Active` with
  `server.spawn.ack_timeout.forced`, so a lost ACK cannot lock a life out.
- **Post-respawn equip adoption** (`server-attack.cpp`): a request for an owned
  weapon in the current spawn generation is adopted instead of rejected with
  `weapon_not_equipped`; recorded as `weapon.attack.equip_adopted`. The stale
  spawn-generation check now runs first.
- **Simulation-clock queue** (`server-attack-clock.*`, `server-attack.cpp`,
  `server-projectiles.cpp`): cadence and queue age use simulation milliseconds
  advanced once per tick by the measured delta, capped at 250 ms per tick.
  Integer ticks would stretch the cadence at low server rate; raw per-packet
  time adds jitter. `requested_tick`/`fired_tick` remain recorded.

## Build status

Live generations **999/1000** are published from the current source revision.
The session-lifecycle source files were already compiled by earlier generations
and are linked in gen 999; the no-op attempt `...1c38e3` confirmed the DLL
matches the current tree. `gen 999 changed_sources` lists only the delta
(`multiplayer-tick.cpp` from this lane), not every file linked in the DLL.

A new P0 startup regression was found while proving it:

- Isolated runs `20261203_211531` and `20261203_212226` stop at
  `npc.navmesh.prewarm`, never log `server.startup.stage network_bind`, and the
  dev-loop fails with "test server did not publish a local gameplay port".
- The new invariant `launch.server_bind` catches it and names the dirty paths
  `src/network/server-npcs.cpp` and `src/npc/npc-navigator.cpp`.
- The immediate cause is the global-profile prewarm fallback in
  `server-npcs.cpp`: because any profile in the registry (for example
  `juggernaut_swarm`) selects recast, every mode launched a second full-map
  async bake while the startup path already runs
  `RecastNavigationBackend::prepare` synchronously.
- Minimal fix applied (lease holder inactive >1h, P0 blocking all runs):
  remove the global-profile fallback; explicit
  `MIMITA_NPC_NAV_BACKEND`/`MIMITA_NPC_NAV_COMPARE`/`MIMITA_NPC_NAV_PREWARM`
  still control the prewarm. Recorded in issue `issue-8f8147abb1ec`.
- The first fix published as **generation 1003** (attempt `...b3add3`, 47.8 s,
  `changed_sources: src/network/server-npcs.cpp`). A startup run still stopped
  before `network_bind`, now **before** the prewarm event.
- Second P0 fix applied in `src/game/server-policy-module.cpp`: the
  synchronous `RecastNavigationBackend::prepare` bake is skipped by default.
  Its own comment already recorded startup heap corruption in that bake, but
  the default still ran it. Opt-in is `MIMITA_NPC_NAV_SYNC_BAKE=1`; the async
  prewarm/first-query fallback owns the bake. Published as **generation 1005**
  (attempt `...2c7e08`, 142 s).
- **Startup P0 verified fixed:** run `20261203_214059` (gen1005, atdm,
  counterstrike) reached `server.startup.stage network_bind` with
  `actual_bind=127.0.0.1:63175` and logged
  `server.policy.recast.prepare-skipped`; `launch.server_bind` is green.
- **New P0:** the server crashes about 1.4 s after spawn generation 2 and
  `npc.spawn.resolved`: access violation `0xc0000005` at
  `game-g1005.dll+0x84e24e`, stack in the game server policy module. Dump:
  `C:\Users\guita\AppData\Local\MiMITA\crashes\crash-2026-12-03_16-41-29-13248.dmp`.
  New invariant `launch.server_alive` is red. Issue `issue-867117dc2f01`;
  NPC/server owners notified.
- The client did apply spawn gen1 and gen2, adopted the rotated reliable
  session, and sent both spawn ACKs. The crash prevented the attack proof.
- **Async prewarm fix:** after the sync bake skip, mode-requested NPC navmesh
  prewarm is enabled off-thread (`allowRecastPrewarm`) so the first NPC spawn
  has a navmesh. Attempt `...bad871` (gen1006) **failed at link** on a missing
  cached object after `recast-navigation.bak-20261203T215735Z` was quarantined
  mid-build; no compile error. Retry `build-request-360aa6576506` published
  **generation 1007**. Run `20261203_220704` still crashed ~3 s after gen2,
  matching the spawn-ACK-timeout re-publish path.
- **Spawn-timeout crash fix:** `tickSpawnAckRecovery` now **forces Active** on
  timeout instead of calling `completeAuthoritativeSpawn` from the players
  phase. The note was absorbed into build `...e623a2`, which published
  **generation 1009** with `changed_sources = [src/game/server-runtime-module.cpp]`.
- **Dev-loop daemon restart:** PID 3612 was wedged (control endpoint
  unresponsive; `--request agent-build` refused). Restarted per the skill:
  killed 3612, `--ensure-running` started 24080; watchdog 26992 and dashboard
  16900 remain; game pair `20261203_220224` preserved; status answers again.

### Green proof (run `20261203_223415`, gen1009, TDM/atdm)

`invariant-watch` result:

- PASS `launch.server_alive` (no `process.crash`)
- PASS `launch.server_bind` (`actual_bind=127.0.0.1:55816`)
- PASS `spawn.activates` (18 generations activated on both sides)
- PASS `attack.first_accepted` (15 accepted after spawn)
- PASS `respawn.activates_and_equips` (18 lives)
- PASS `reliable.spawn_acked`
- PASS `damage.presentation` (712 blood effects)
- PASS `server.tick_alive`
- FAIL `launch.mode_started` / `launch.room_code_visible` — dev-loop C (leased)
- FAIL `reliable.session_adopted` (high) — three mismatches during the session
  rotation; the spawn adoption still worked and no spawn was lost.

Shot proof: 25 commands → 25 local requests → 24 `weapon.attack.fired`,
1 `aim_invalid`; **5 rocket-launcher shots fired and 5 authoritative
`server.projectile.spawn` records** appeared. The rocket now spawns.

Compilation and behavior are claimed only through generation 1009 and the run
above. Room-code visibility and `network.mode.active` remain open (Agent C).

## Deferred

- **Agent C (dev-loop):** `devscripts/dev-loop.py` and `server.h` are leased by
  `rl-controls`; the room-code wait/retry and the dashboard readiness gate need
  that lease or a separate owner. The invariant checker already makes an empty
  room code loud.
- **Impact packet unification:** the spec defines one impact batch (1 for
  revolver, N for shotgun). The shared client effect function and packet batch
  are the next combat slice; not implemented here.
- **Agent D broadcast integration:** the checker prints the raise command; the
  automatic `agent-coord alert` broadcast and dashboard banner are next.

## Evidence boundaries

- Spec and checker: source + local run against the live journals.
- Implementation: source edits; build/proof pending.
- No human acceptance and no claim that the spawn lockout is fixed until a
  pinned run shows `spawn.activates` and `attack.first_accepted` green.
