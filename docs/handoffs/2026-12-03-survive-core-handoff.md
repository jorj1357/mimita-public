# Handoff: Survive the Disasters — core mode

Date: 2026-12-03.
Lane: **survive-core**.
Parallel lane: **survive-disaster-primitives**
(`docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md`).
Status: **core implementation in progress (2026-12-03).** The mode-pack v2
loader, per-round selection/counter, generic `survive_duration` rule, roster,
result, points ledger, and touch-pad unlock are written. The primitive lane's
`disaster-primitives.*` and `config/disasters/survive/{avalanche,jason_fog}` are
integrated through the five hooks. Build and runtime proof are the remaining
gate; see `issue-397c6c6d0e90`.

Implementation decisions (durable copy in the spec decision logs):

- Win condition: `survive_duration`.
- Counter/points root: `%LOCALAPPDATA%/Mimita/ServerState/` with
  `MIMITA_MODE_STATE_ROOT` for isolated runs; stable generated `server_id`.
- Guest identity: normalized name + short hash; registered: `acct-<id>`.
- First shop pad: records an unlock and announces it; no equip until the
  per-player hotbar owner exists.
- Placeholder inline disasters: `nothing_happens`, `random_weapons`; catalog
  packages from the primitive lane are appended by `disaster_catalog: survive`.
- Zero-actor proof stimulus: host-only `damageall <hp>` through the shared
  damage owner.
- Client points mirror packet deferred; server ledger + notification totals are
  authoritative for the first playable.


Read first:

- `AGENTS.md`
- `docs/ROUTER.md`
- `docs/specs/gamemodes/survive-the-disasters.md`
- `docs/specs/gamemodes/mode-packs.md`
- `docs/specs/gamemodes/disaster-primitives.md`
- `docs/specs/gamemodes/disaster-packages.md`
- `docs/specs/gamemodes/survive-arena.md`
- `docs/specs/data-saving/mode-points-ledger.md`
- `docs/specs/networking/server-notifications.md`
- `docs/specs/gui/inventory.md` and `docs/specs/tools/tools.md` (later slice)

## Task

Make `survive_disasters` the actual endless social mode:

```text
open mimita.exe
host a Survive server
join
10-second intermission
10 actors
disaster
result
repeat forever
```

The core agent owns the stage and the schedule. The disaster-primitives agent
owns the props and effects. Do not implement each other's work.

## Current state (facts)

- `config/gamemodes/survive_disasters.json` is still the old 15-second,
  random-weapon, last-actor-alive prototype.
- `config/mode-packs/survive_disasters.json` contains one disaster,
  `random_weapon_last_alive`.
- `src/gamemode/disaster-runtime.*` selects a disaster and assigns weapons; it
  has no hazards, points, counter, or packages.
- `src/network/server-gamemode.cpp` configures a disaster once per match and ends
  on `last_actor_alive` or timeout.
- `matchSeed` is set once at match start; the same disaster repeats.
- `ActionGraph` is built but not queried.
- There is no survival-point store, shop pad, 10-actor roster, or per-server
  disaster counter.
- The server-to-all message path exists:
  `broadcastCommunityNotification()` in
  `src/network/server-gamemode.cpp`.
- `docs/specs/gamemodes/survive-the-disasters.md` is the authoritative mode
  contract and contains the first-playable scope and traceability table.

## First-playable scope

Implement only this first:

- 100 m arena blockout
- 10 actors: human first, bots fill the rest
- 10-second intermission
- 45-second disaster
- two disasters: Avalanche and Jason + fog (owned by the primitive agent)
- zero actors → end early
- one actor alive → round continues
- survivor result + 100 survival points
- one simple shop pad that unlocks an existing weapon by lifetime points
- no immediate disaster repeat
- per-server disaster number
- loop forever

Not in this slice: full inventory, skateboard/BMX/car, duck/laser, custom asset
download, destructible house, NPC chat, voice, moon.

## Shared handshake with the primitive lane

The primitive agent owns `src/gamemode/disaster-primitives.*`. The core calls
only these hooks:

```cpp
// Proposed header, owned by the primitive lane.
namespace MimitaGamemode {

bool disasterPrimitivesValidate(const DisasterDefinition& disaster,
                                std::string& error);

void disasterPrimitivesBegin(ServerGamemodeState& state, uint32_t tick);

void disasterPrimitivesTick(ServerGamemodeState& state, uint32_t tick);

void disasterPrimitivesEnd(ServerGamemodeState& state, uint32_t tick);

DisasterPrimitiveReport disasterPrimitivesReport(
    const ServerGamemodeState& state);

} // namespace MimitaGamemode
```

Rules:

- Core calls `validate` at catalog load/selection, `begin` at GO, `tick` once per
  fixed tick while ACTIVE, `end` before RESULTS/intermission.
- Primitive never calls `endRound()`, never changes the roster, never awards
  points, and never sends its own mode result.
- Core never spawns a hazard, contact event, NPC, fog, beam, decal, or shockwave
  itself.
- If the primitive header is not ready, core uses a no-op implementation for the
  dummy-disaster milestone.
- Both agents agree on the same event names from the specs:
  `survive.*` for the mode loop; `disaster.*` for primitive execution.
- Shared region ids come from `survive-arena.md`:
  `arena_center`, `arena_bounds`, `hazard_bounds`, `safe_zone`, `shop_floor`,
  `house_group`, `spawn_group`.
- Shared disaster data shape comes from `mode-packs.md` +
  `disaster-packages.md`: `config/disasters/<catalog>/<id>/config.json`.
- Shared packet changes are coordinated: one owner at a time. Core owns
  `DisasterStatePacket`; primitive requests fields through the handoff, not by
  editing the same file concurrently.

## Tasks, in order

1. **Start coordination.** `agent-coord begin`, `sync`, `board`; inspect current
   mode/config and claims. Do not edit a file another agent has leased.
2. **Core loop with a dummy disaster.** Make the mode start, 10 actors, 10s
   intermission, countdown, active, results, repeat. Do not wait for hazards.
3. **Duration win condition.** Add/choose a generic `win_condition` for
   survival duration (for example `survive_duration`). It must:
   - end at the configured duration;
   - end early only when zero actors are alive;
   - continue if one actor (human or NPC) is alive;
   - use the shared match lifecycle, not a mode-name branch.
4. **Roster to 10.** Configure one survivor team with `players: true`,
   `npcs: true`, capacity 10, and bot fill. A human replaces a bot at the next
   safe boundary. Dead actors spectate; bots do not end the round.
5. **Disaster selection + counter.** Per-round selection, no immediate repeat,
   deterministic seed, invalid package skip, per-server `disasterNumber`
   persisted. A new server starts at 1.
6. **Result path.** Build the survivor list; announce through
   `broadcastCommunityNotification()` and chat if the list exceeds 192 bytes.
   `Nobody survived!` for zero actors. Do not add a per-mode result renderer.
7. **Points.** Integrate the mode-points ledger: 100 non-spendable points per
   human survivor, server-authoritative, local mirror. No points for dead humans
   or bots. Allow replay-safe duplicate rejection.
8. **Minimal shop pad.** One authored touch pad checks lifetime points and grants
   one existing weapon through the normal hotbar. No spending, no full
   inventory. Use the shared interaction path, not a shop-only input.
9. **Integrate primitives.** When the primitive lane provides a no-op runtime,
   switch the dummy disaster to the real hook. Then enable Avalanche and Jason.
10. **Prove 20 cycles.** No repeat, counter, reset, result, points, no stall, no
    orphan hazards/NPCs. Record run/build IDs and journal paths.

## File ownership

Core owns:

- `src/gamemode/disaster-runtime.*`
- `src/gamemode/mode-pack*`
- `src/gamemode/action-graph.*` (only if the core uses it)
- the mode-loop parts of `src/network/server-gamemode.cpp`
- `config/gamemodes/survive_disasters.json`
- `config/mode-packs/survive_disasters.json`
- `config/onlinemodes.json`, `config/gui/gamemode-meta-gui.json` for mode/HUD
- points/result integration
- `src/network/schema/packet-gamemode.h` for `DisasterStatePacket` (coordinate)

Primitive lane owns:

- new `src/gamemode/disaster-primitives.*`
- `config/disasters/survive/*`
- hazard spawn/contact/cleanup/effects
- Avalanche/Jason content

Do not edit:

- `src/vehicles/*`, `src/network/vehicle-networking.*` — vehicle lane
- `src/phys*` contact/solver internals — RL physics lane, unless coordinated
- `src/gui/inventory*`, `src/rpg/*` — inventory lane
- `src/npc/*` AI internals — NPC lane
- another agent's active lease

## Evidence required

Good events (bounded):

- `survive.intermission.begin` (`actors`, `humans`, `bots`, `duration_ticks`)
- `survive.disaster.selected` (`number`, `id`, `seed`, `duration`, `tags`)
- `survive.countdown.begin`
- `survive.disaster.begin`
- `survive.actor.eliminated`
- `survive.round.end` (`reason`, `survivors`, `human_survivors`, `bot_survivors`)
- `survive.result.announce`
- `survive.points.awarded`
- `survive.counter.loaded` / `.saved`
- `survive.map.reset`
- `disaster.primitive.spawn` / `disaster.contact.begin` /
  `disaster.cleanup.done` (from the primitive lane)

Bad events to prove absent outside their failure path:

- `survive.disaster.repeat`
- `survive.round.stall`
- `survive.roster.overflow`
- `survive.points.duplicate`
- `survive.counter.corrupt`
- `survive.result.truncated`
- `disaster.primitive.orphan`

Acceptance:

1. Join → 10 actors, 10s intermission.
2. 20 cycles without restart.
3. No immediate repeat.
4. Counter increments and survives restart.
5. Zero actors → early end; one actor → continue.
6. Survivor message and points correct.
7. Shop pad unlocks once, never subtracts.
8. Per-round reset leaves no runtime hazards/NPCs.
9. Invalid disaster skipped; loop continues.
10. No mode-name branch.

## Commands

```text
python devscripts/agent-coord.py begin --agent survive-core --task "..."
python devscripts/agent-coord.py --agent survive-core sync
python devscripts/agent-coord.py board
python devscripts/dev-loop.py --status
```

Builds/test runs only through the root dev-loop after the approval protocol:

```text
python devscripts/build-note.py --changes "..." --why "..." --files ...
python devscripts/agent-coord.py build request --auto --kind integration \
  --why "..." --expected-seconds 300 --paths ... --issue <id>
python devscripts/dev-loop.py --request agent-build --build-request <id>
python devscripts/dev-loop.py --start-test-run ...
```

Never call `build.py`, a compiler, or a second dev-loop directly.

## Coordination

- One build at a time; one request at a time.
- Use `agent-coord edit begin/commit` for shared files.
- The primitive lane may edit `disaster-primitives.*` and disaster content; core
  edits the loop and selection.
- If you need a field in `ServerGamemodeState`, add it once in the core; notify
  the primitive lane.
- If the primitive lane needs a packet field, ask core; do not edit the packet
  concurrently.
- Run `sync`/`board` every activation; record activity with paths, issue, next
  step, blocker.
- Preserve other agents' runs and uncommitted changes.

## Known limits

- No runtime proof exists yet; the mode is still the old prototype.
- The first playable does not include inventory, vehicles, destruction, custom
  assets, duck/laser, NPC chat, or moon.
- The disaster package/client asset sync is specified but can start with
  built-in assets only.
- The exact `survive_duration` win-condition name and the per-server counter
  storage path are implementation decisions; record them in the spec decision
  log when chosen.

## Handoff acceptance

A fresh core agent can read `AGENTS.md`, the router, this handoff, and the specs,
then implement M1 without re-discovering the mode. The primitive agent can read
the sibling handoff and implement M2 against the shared hooks without editing the
core loop.
