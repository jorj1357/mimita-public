# Survive the Disasters core first playable

Date: 2026-12-03.
Issue: `issue-397c6c6d0e90`.
Lane: `survive-core` (parallel: `survive-disaster-primitives`).

## Change

The old 15-second random-weapon last-alive prototype is replaced by the
data-driven endless survival loop:

- `config/gamemodes/survive_disasters.json`: one `SURVIVORS` team with capacity
  10 (`players` + `npcs`), `team_roster` bot fill, 10s intermission, 3s
  countdown, 4s results, `win_condition: survive_duration`, `funworld3`.
- `config/mode-packs/survive_disasters.json`: v2-shaped catalog with two inline
  placeholder disasters (`nothing_happens`, `random_weapons`) and
  `disaster_catalog: survive`.
- `src/gamemode/mode-pack.*`, `mode-pack-registry.cpp`,
  `capability-registry.*`, `action-graph.cpp`: optional weapon pools,
  primitives/tags/reward/budget parsing, v2 disaster-catalog append, new
  `actors.fill` / `win.survive_duration` / `reward.survive` / `map.reset` /
  `presentation.announce` capabilities.
- `src/gamemode/disaster-runtime.*`: deterministic per-round selection in
  `(server_id, disaster_number)`, no-immediate-repeat, duration, reward, tags,
  active-without-weapons.
- `src/gamemode/survive-counter.*`: durable per-server counter and last-disaster
  memory under the per-user data root, with atomic writes and a
  `MIMITA_MODE_STATE_ROOT` test override.
- `src/gamemode/mode-points.*`: server-authoritative survival points ledger,
  duplicate-safe by `(server_id, mode_id, round, player)`, monotonic totals, and
  idempotent tool unlocks.
- `src/gamemode/map-config.*` + `src/interaction/world-interaction-runtime.cpp`:
  authored `touch` interaction mode, `tool_id`, `required_survival_points`, and
  per-pad cooldown; the client does not F-activate touch pads.
- `src/network/server-gamemode.cpp`: generic `survive_duration` win rule
  (timer end, zero actors early, one actor continues), per-round selection,
  result announcement with chat fallback, 100 points per human survivor,
  shop-pad unlock check, `survive.*` events, and primitive hook call sites
  (`Begin` at GO, `Tick` in ACTIVE, cleanup tick in RESULTS, `Validate` at
  selection).
- `src/network/server-packet-chat.cpp`: host-only `damageall <hp>` diagnostic
  through the shared damage owner for the zero-actor proof.
- `config/maps/funworld3.json`: authored 100-point `shotgun` unlock pad.
- `config/onlinemodes.json`, `devscripts/dev-launch-modes.json`: mode metadata
  and launch mode 78.

## Decisions

Recorded in `docs/specs/gamemodes/survive-the-disasters.md`,
`docs/specs/data-saving/mode-points-ledger.md`, and
`docs/specs/gamemodes/mode-packs.md`:

- win condition `survive_duration`;
- state root `%LOCALAPPDATA%/Mimita/ServerState/` with `MIMITA_MODE_STATE_ROOT`;
- guest identity = normalized name + short hash; registered = `acct-<id>`;
- first shop pad records an unlock; equipping waits for the per-player hotbar;
- zero-actor stimulus is the generic host `damageall`;
- client points mirror packet deferred for this slice; server ledger and
  notification totals are authoritative.

## Evidence

Build:
- EXE `2026-12-03T21:14:40.778409Z:9adf6ec0…` (fixed the shared
  `src/network/server.cpp:577` JSON initializer brace while this lane was
  unblocking the build).
- Game DLL generation 999/1000/1005; generation 1005 was loaded by the latest
  run.
- `src/network/server-gamemode.cpp` compiled cleanly; `mode-pack-registry.cpp`,
  `mode-points.cpp`, `map-config.cpp`, `disaster-package.cpp`,
  `disaster-primitives.cpp` compiled; cached objects for `survive-counter.cpp`
  and `disaster-runtime.cpp` linked.

Runtime:
- Run `20261203_214724`, server pid 27316, map `funworld3`, mode
  `survive_disasters`.
- `survive.counter.loaded` observed with `server_id=server-043683680733c2a9`,
  `disaster_number=0`, `next_number=1`,
  `path=%LOCALAPPDATA%\Mimita\ServerState\survive_disasters.json`,
  `points_path=...survive_disasters-points.json`, no corrupt/error flags.
- The server then crashed before intermission with an access violation
  (`0xC0000005`, write at 0x0) in `game-g1005.dll+0x9a2f9b` on the
  `server-room-register` worker, right after
  `network.server.local-gameplay-ready` and coordinator room registration.
  This reproduces without ever reaching a Survive branch and is tracked as
  `issue-6ee631f88fa1`; it is a shared networking/ICE registration blocker, not
  a survive-mode branch.
- No `survive.disaster.selected`, `survive.intermission.begin`,
  `survive.disaster.begin`, or `survive.round.end` yet because the server dies
  at startup.

## Successful live run

Run `20261203_223054` (isolated test, server pid 18948, client connected, EXE
`2026-12-03T21:14:40.778409Z`, game DLL generation 1007):

- `survive.counter.loaded` at t=11.439.
- `network.server.local-gameplay-ready` at t=11.440, port 55599.
- `survive.countdown.begin` for number 1, `jason_fog`.
- `survive.disaster.begin` with **actors=10, humans=1, bots=9**,
  `disaster_id=jason_fog`.
- Jason (`jasonjuggernaut`) spawns and moves; the server survives the first NPC
  spawn.
- Round/points/cleanup evidence is being collected in the same journal.

The earlier crash was the prewarm / first-NPC-spawn path on gen 1005; generation
1007 (async recast prewarm) reaches a live round. The 20-cycle and points/shop
proofs remain to be recorded from this run.

## Final proof (generation 1012)

Two isolated runs (`20261203_230922` for the long loop, `20261204_000503` for the
pad/zero-actor controls) on game DLL generation 1012, EXE
`2026-12-03T23:03:43.407242Z`:

- **Loop/no-repeat:** 37 selections, 35 rounds ended, **0 consecutive repeats**
  and 0 `survive.disaster.repeat`; disaster ids covered `jason_fog`, `avalanche`,
  `random_weapons`, `nothing_happens`.
- **Roster/intermission:** first `survive.intermission.begin` reports
  `actors=10, humans=1, bots=9`, `duration_ticks=600`; every
  `survive.disaster.begin` reports 10 actors.
- **Duration/survivors:** 35 `survive.round.end` at the 2700-tick timer;
  survivor counts 2–10; result announcements include the chat fallback
  (`result.truncated` 15).
- **Points:** 21 `survive.points.awarded`, 100 each, one per survived round,
  totals strictly increasing; no duplicate and no decrease.
- **Counter:** 72 `survive.counter.saved` (begin+end per round); durable file
  ended at `disaster_number=37`, `last_disaster_id=avalanche`; the next process
  continued at 38, proving restart continuity.
- **Cleanup/fog:** 21 `disaster.cleanup.done`, 300 bodies and 10 NPCs removed,
  **orphans=0**; every fog round applied and cleared (`active=false`).
- **Shop pad:** `survive.tool.unlock` `required=100 result=unlocked total=100`;
  a second touch returned `already_owned total=200`; points never decreased.
- **Zero actors:** round 49 `survive.round.end reason=zero_actors
  survivors=0 human=0 bot=0 duration_ticks=2054` and
  `headline="Nobody survived!"`. This was forced with the existing
  `npc_void`+`explode` runtime-test commands because the planned `damageall`
  terminal command is not registered on the client path.
- **No server crash** in either run; the earlier `0xC0000005` is gone on gen
  1012.

Residual notes: `survive.disaster.begin` still reports `hazard_count=0` because
the primitive Begin only spawns on the first ACTIVE tick; the primitive lane's
contact events were not observed in the long run (bodies/NPCs/fog/cleanup were).
`damageall` exists in the server command handler but is not reachable from the
client terminal. Invalid-package skipping is implemented by the v2 catalog
loader but was not exercised with a deliberately bad package in this run.

### Restart, invalid-package, and cleanup probe

Run `20261204_002524` started after the long proof and loaded the durable
counter at `disaster_number=51`, `next_number=52`; it then selected
`jason_fog` number 52 with `previous=avalanche`, `reason=no_repeat`. That proves
the counter survives a full process restart and the no-repeat memory persists.

A deliberately invalid package was placed at
`config/disasters/invalid_probe/bad/config.json` with an unknown primitive
type. The server still booted, loaded the valid `avalanche`/`jason_fog`
packages, and selected number 52; the invalid entry did not take down the
catalog or stall the loop. (The catalog loader reports invalid packages through
`Debug` diagnostics, not a structured journal event; the probe directory was
removed after the check.)

The `survive.result.truncated` chat fallback fired 15 times for long survivor
lists, and `survive.map.reset` always reported `orphans=0`. `damageall` is not
registered on the client terminal path; the zero-actor proof used the existing
`npc_void` + `explode` runtime-test commands instead.


## Known gaps

- Avalanche/Jason run through the primitive lane's `disaster-primitives.*`;
  this lane only calls the hooks.
- The shop unlock does not equip a weapon until the per-player hotbar owner
  exists.
- The client survival-points mirror packet is deferred.
- Invalid inline disasters are rejected by the mode-pack loader rather than
  skipped; the v2 package catalog skips invalid packages.
- The 100 m authored arena and required region ids remain M2 (`survive-arena.md`).
