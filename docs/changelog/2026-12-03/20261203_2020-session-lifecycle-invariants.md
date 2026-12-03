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

A whole-DLL build `game-dll-20261203T201554145956Z-e5653c` (gen994) was already
running when the changes were saved; its changed paths include all six source
files above plus an unrelated RL/NPC set. It did not attach this lane's build
note because the build had already snapshotted. Build outcome is recorded in
the handoff. Compilation is not claimed until it publishes.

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
