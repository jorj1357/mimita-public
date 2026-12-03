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

Build/test/runtime IDs and journal paths: **pending** (shared build generation
994 was still compiling under host memory pressure when this note was written).
Fill in this section with the pinned run ID, generation/SHA, `survive.*` event
quotes, and the 20-cycle result before closing the issue.

## Known gaps

- Avalanche/Jason run through the primitive lane's `disaster-primitives.*`;
  this lane only calls the hooks.
- The shop unlock does not equip a weapon until the per-player hotbar owner
  exists.
- The client survival-points mirror packet is deferred.
- Invalid inline disasters are rejected by the mode-pack loader rather than
  skipped; the v2 package catalog skips invalid packages.
- The 100 m authored arena and required region ids remain M2 (`survive-arena.md`).
