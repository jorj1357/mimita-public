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

The whole-DLL attempt `game-dll-20261203T201554145956Z-e5653c` was already
running when these edits were saved (gen994, source_generation 163). Its
changed paths include the six source files above plus unrelated RL/NPC files;
**it did not attach this lane's note** (`3c13d57adb7a`) because the snapshot
was already taken. The attempt was at 1 completed TU with host RAM pressure
(~1.3 GB free) and worker capacity 1 at 20:20Z. Check the attempt result:
`.dev/build-timings/game-dll-20261203T201554145956Z-e5653c.json`.

Do not claim compilation or behavior until `build/game/current.json` shows the
generation and `changed_sources` includes the six files. If the attempt failed
or timed out, the build-friction cause is host memory/worker capacity, not
necessarily the code.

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
