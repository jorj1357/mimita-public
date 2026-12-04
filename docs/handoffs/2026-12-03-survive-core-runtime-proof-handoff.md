# Handoff: Survive core runtime proof (blocked by shared server crash)

Date: 2026-12-03.
Lane: `survive-core`.
Issue: `issue-397c6c6d0e90`.
Status: **core proof complete on game DLL generation 1012.** The loop,
10-actor roster, no-repeat selection, durable counter, duration end, survivor
result, 100-point awards, shop-pad unlock, zero-actor early end, cleanup, fog
restore, and process-restart continuity are verified in runs
`20261203_230922` and `20261204_000503` (plus restart probe `20261204_002524`).
Residual primitive-lane notes: contact events were not observed in the long
run; `hazard_count` is still sampled at GO before the first primitive tick.

## What is already done

The surviving core first playable is implemented and committed in the shared
checkout (see `docs/changelog/2026-12-03/20261203_2025-survive-core-first-playable.md`):

- `survive_duration` loop: 10s intermission, 3s countdown, 45s round,
  4s results, repeat.
- 10-actor `SURVIVORS` team with `team_roster` bot fill.
- Per-round, no-repeat disaster selection from `(server_id, disaster_number)`,
  durable counter + last-disaster memory under
  `%LOCALAPPDATA%\Mimita\ServerState\survive_disasters.json`.
- Two inline placeholder disasters plus the primitive lane's
  `config/disasters/survive/{avalanche,jason_fog}` packages.
- Primitive hooks: `disasterPrimitivesBegin` at GO,
  `disasterPrimitivesTick` each ACTIVE tick, one cleanup tick in RESULTS,
  `disasterPrimitivesValidate` at selection.
- Survivor result announcement with chat fallback; 100 points per human
  survivor via `mode-points.*` (duplicate-safe, monotonic).
- Authored touch shop pad on `funworld3` (100-point `shotgun` unlock; never
  subtracts; equip waits on the per-player hotbar owner).
- Launch mode 78 and `devscripts/dev-profiles/survive-core.json`.

Build evidence:
- EXE `2026-12-03T21:14:40.778409Z:9adf6ec0…` (after fixing a shared
  `src/network/server.cpp:577` JSON initializer brace).
- Game DLL generation 1005 loaded by the latest run.
- `server-gamemode.cpp`, `mode-pack-registry.cpp`, `mode-points.cpp`,
  `map-config.cpp`, `disaster-package.cpp`, `disaster-primitives.cpp` compiled;
  `survive-counter.cpp`/`disaster-runtime.cpp` linked as cached objects.

## First runtime evidence

Run `20261203_214724` (server pid 27316, `funworld3`, `survive_disasters`):

- `survive.counter.loaded` at t=8.405:
  `server_id=server-043683680733c2a9`, `disaster_number=0`, `next_number=1`,
  paths under `%LOCALAPPDATA%\Mimita\ServerState\`, no corrupt/error.
- `network.server.local-gameplay-ready` at t=8.406, port 53088.
- Then `process.crash` at t=8.639: `0xC0000005`, write at 0x0,
  `game-g1005.dll+0x9a2f9b`, on the `server-room-register` worker right after
  `coordinator_room_registration completed`.
- Crash files: `.dev/crashes/20261203_214724/crash-2026-12-03_16-47-34-27316.txt`
  and `.dmp`.
- No `survive.disaster.selected`, `survive.intermission.begin`,
  `survive.disaster.begin`, or `survive.round.end` yet.

The same access violation occurs in runs where Survive never runs, so it is not
a mode branch. It is tracked as `issue-6ee631f88fa1` and appears to be a
session-lifecycle/ICE registration race or a null module-API write in
`src/network/server.cpp` around the `server-room-register` thread
(`registrationResult` captured by reference).

## Next steps after the crash is fixed

1. Start launch mode 78 on the root dev-loop with
   `devscripts/dev-profiles/survive-core.json` and confirm:
   - `survive.counter.loaded`
   - `survive.disaster.selected`
   - `survive.intermission.begin` (`actors=10` after bot fill)
   - `survive.disaster.begin` for `avalanche` and `jason_fog`
   - `survive.actor.eliminated`
   - `survive.round.end`, `survive.result.announce`,
     `survive.points.awarded`, `survive.map.reset`
   - `disaster.*` primitive events and `disaster.cleanup.done` with
     `orphans=0`.
2. Prove zero actors early end: use `healthall 1` (existing host command) and
   let an Avalanche/Jason round kill the 1-HP actors; confirm
   `survive.round.end reason=zero_actors`.
3. Prove one actor continues: leave one bot alive after all humans die and
   confirm the round runs to the 45s timer.
4. Prove the shop pad: survive one round (100 points), stand on the
   `funworld3` `shop_pad_shotgun` pad at the next spawn, confirm
   `survive.tool.unlock result=unlocked`, points unchanged, second touch
   `already_owned`.
5. Prove the counter across restart: stop/restart the server, confirm the
   loaded `disaster_number` resumes and the next number increments.
6. Run 20 cycles and persist `measure-events.py <run> --event "survive.*"
   --out ...`; quote the report in the issue and changelog.

## Ownership and notes

- Do not edit `src/network/server-gamemode.cpp`, `mode-pack.*`,
  `disaster-runtime.*`, `survive-counter.*`, `mode-points.*`, or `map-config.*`
  without checking the survive-core activity; the core loop is landed.
- `src/network/server.cpp` had a minimal shared-build fix: line 577 now ends
  `avgMs(...))}},` to close the `nlohmann::json{` opened at line 530.
- `src/network/vehicle-seat-policy.h` was fixed by the owner to wrap the
  declarations in `namespace MimitaNet`.
- The dedicated server always starts the coordinator/ICE registration thread;
  local-only test runs have no documented switch, so the crash blocks isolated
  and primary launches alike.
