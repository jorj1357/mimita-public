# Authored-block collision parity — continuation handoff

Date: 2026-11-28
Owner: next `map-authored-parity` agent
Issue: `issue-056d0b8d487f` (primary), `issue-97cbf6d16f47` (this
continuation/unfinished work), and `issue-393bcc508040` (build/test friction)
Code state: committed on `checkpoint/one-checkout-condensation-20261111`
(`33ea17d5` contains the implementation and docs; `1357f347` layered later
`server-gamemode.cpp`/`map-editor.cpp` work without removing these paths).

## Goal

What the map editor shows must equal the collision players and NPCs collide with.
The editor writes the map JSON; the authoritative server must apply block changes
in one tick without a whole-world or whole-navmesh rebuild.

## What is done

- Block-only authored edits are detected by a non-block geometry signature and
  applied to the live authoritative headless world without the world LOD pass.
- Rejected authored rebuilds are no longer marked applied.
- Presentation-only editor rebuilds no longer clear the client collision mesh.
- Incremental NPC mirror patch:
  - captures each authored block's triangle range after one full non-finalized
    apply;
  - hides removed/edited ranges (`hidden` + `kRemovedCollisionSolidId`), appends
    added/edited triangles from the headless tail, updates AABB/OBB caches,
    `collisionChunks`, `collisionTree`, solid bounds, and revision;
  - clears stale smooth topology; falls back to a full NPC build and recaptures
    when ranges cannot be trusted.
- Recast:
  - `RecastNavigationBackend::markDirtyTiles(bounds)` maps a block AABB to the
    32 m navmesh tiles;
  - `prepare()`/`query()` accept explicit dirty tiles when the collision content
    changed instead of marking every tile;
  - navmesh candidates are now built tiled and `adopt` copies tile refs/origin/
    count, so the tile path is active;
  - one authored tile may rebuild inside the fixed tick even when the navigation
    policy defers rebuilds; whole-map bakes stay forbidden.
- Hidden-triangle compaction: at `>=1024` hidden authored triangles or `>25%` of
  the NPC mesh, the block-delta path does one full NPC rebuild and recaptures.
- Automatic measurement tooling:
  - `devscripts/measure-events.py` (presets, A->B latency, `--compare`,
    `--json`, `--out`, `--self-test`);
  - measurement workflow section 4a, ROUTER route, AGENTS persistence gate.
- Automatic build approval:
  - `build request --auto`, `build auto-approve`, `build policy`, `build release`;
  - 5-minute peer TTL, idle-peer auto-approval, working-peer ask,
    no-response after two asks, path-lease/active-build/resource/halt guards;
  - `build_approvals` audit and `coord.build.finished` events.

## Proven runtime evidence

Journals still present at the time of this handoff; journals are pruned, so copy
numbers into the issue before relying on them.

- Run `20261127_175851`, gen 799, mode 45, `dust2cyberiav4`:
  - first add: `npc_full_rebuild=true`, `npc_ms=871.4`;
  - subsequent delete/add/delete: `npc_full_rebuild=false`,
    `npc_ms=21.05/21.81/21.66`, `authored_ms=78-170`.
  - persisted: `.dev/metrics-npc-patch-799.md`.
- Run `20261127_183715`, gen 804, mode 45, `dust2cyberiav4`:
  - first add: `npc_full_rebuild=true`, `npc_ms=1571.6` (tiled candidate);
  - delete: `FULL=false`, `npc_compacted=false`, `npc_ms=103.8`;
  - `npc.navmesh.tiles.marked {"marked":1,"dirty_total":1,"x0":2,"x1":2,"y0":0,"y1":0}`;
  - no full `npc.navmesh.bake-success` after the edit.
- Gen 805 adds the bounded in-tick tile rebuild and published. Final
  `navmesh_version` increment after the tile rebuild is **not yet verified**;
  isolated test clients failed to connect (`did not connect to <port>`).

## Unfinished work

1. Verify the tile rebuild end-to-end on a healthy gen 805+ run:
   - delete a block, confirm `npc.navmesh.tiles.marked` and then
     `navmesh_version` increments (the `rebuildDirtyTiles` path bumps version);
   - confirm no full `npc.navmesh.bake-success`.
2. Verify compaction: it needs ~86 edits (`1024/12`) or a lower threshold in a
   test. Confirm `npc_compacted=true` once and `hiddenTriangles` resets.
3. Verify the real editor UI path (`mapeditor add/delete`), not only the direct
   map-file poll. The dev-loop `--command` router currently reports live test
   clients dead.
4. Verify remote-client parity: the snapshot path still applies a full authored
   rebuild; it should use the same block delta and be measured by RTT.
5. Editor exit parity: if the authority has not applied the edit, show
   "collision pending" or wait, instead of resuming against stale collision.

## Suggested optimizations (all optional follow-ups)

1. Make the headless authored apply incremental too. Today it re-applies GLB
   overrides and the authored tail from raw on every block edit
   (`authored_ms=50-270`). Track per-block tail ranges and append/remove only;
   skip GLB re-application when the GLB list is unchanged.
2. Compact the authored NPC tail instead of a full NPC rebuild: erase hidden
   authored triangles in one linear pass, remap chunk/tree indices, and rebuild
   the broadphase; keep the full rebuild as the fallback. Lower the compaction
   threshold or trigger on editor exit/idle.
3. Recast: add `npc.navmesh.tiles.rebuilt` with rebuilt/remaining counts; flush
   dirty tiles off-tick when the policy allows; make the tile budget
   configurable.
4. Tiled candidate cost: the first full NPC build rose to ~1.57 s because the
   candidate builds every tile. Cache tiled candidates by signature or build
   tiles lazily; measure before/after.
5. Remote clients: diff `config.blocks` on `MapConfigSnapshot` and apply the
   delta to the client `World` instead of a full authored rebuild.
6. Editor UX: expose authoritative "applied/pending signature, pending ms" in
   the editor status; use it on unfreeze/exit.
7. Add `npc_compacted` and `tiles_marked` to the `authored-block-parity` preset
   and add a scenario that asserts them.

## Build/test friction to fix

- `dev-loop.py --command` reports `client-01 is not alive` for live isolated
  clients (journal and PID alive). This blocked the final proof.
- Coord build requests can stay `status=building` after a failed/queued build or
  a daemon restart. Mitigations now exist (`build release`, stale reaper,
  `--stale-minutes`), but the dev-loop should own the terminal transition.
- Some peer requests carry future-dated `updated_utc` (~5 h skew), so the stale
  reaper never fires. Detect/report clock skew.
- `packet_registry_codegen.py` was stale repeatedly; a new packet source change
  should regenerate it or the build should do so automatically.
- `game-generation.ready.postmortem` was missing on at least one build; the new
  AGENTS gate requires it.
- Isolated test runs intermittently fail with `client did not connect to <port>`
  or `did not report module.host.started`.
- The shared launch once failed a changed-source preflight on another agent's
  `src/engine/engine-tick-camera.cpp`; treat as cross-agent friction, not this
  feature.

## How to verify

```text
python devscripts/agent-coord.py begin --agent <name> --task "verify authored block parity"
python devscripts/dev-loop.py --start-test-run --test-launch-mode 45 \
  --test-map dust2cyberiav4 --test-game-generation <gen>
# if --command is still broken, edit config/maps/dust2cyberiav4.json directly
# (add then remove one block) to drive the server's production map poll.
python devscripts/measure-events.py <run> --preset authored-block-parity \
  --out .dev/metrics-authored-block-parity.md
```

Expected: `npc_full_rebuild=false`, `npc_ms` around 20-100 ms, one or two
`npc.navmesh.tiles.marked` tiles, no full bake, and a `navmesh_version` bump.
Restore the test block and any temporary `config/debuglogger.json` change.

## File ownership / state

Touched by this work: `src/map/authored-block-rebuild.{h,cpp}`,
`src/map/map-authored-geometry.cpp`, `src/network/server-gamemode.cpp`,
`src/network/server-world.cpp`, `src/npc/recast-navigation.{h,cpp}`,
`src/mapeditor/map-editor.cpp`, `devscripts/agent_coord.py`,
`devscripts/measure-events.py`, `devscripts/quality/test_agent_coord.py`,
`AGENTS.md`, the changelog, and the build-queue/coordination specs.

The map and debug-logger test changes were restored. The working tree was clean
except `config/hot-reload/packet-ledger.json` at handoff time. Do not revert
unrelated dirty files; coordinate with their owners.

## Claims at handoff

- Source: committed; build: gen 805 (tile rebuild) and 827 current.
- Runtime: NPC patch 21 ms (gen 799) and tile marking + no full bake (gen 804).
- Not proven: gen 805 in-tick tile rebuild version bump, compaction trigger,
  editor UI path, remote-client delta path, human/visual acceptance.
