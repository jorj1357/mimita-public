# Creator authoring: TDM authored project maps and NPC spacing policy

Session: `creator-authoring` (`session-f97a8e6c864a`)
Issue: `issue-df8a47013261`; focused TDM issue `issue-734b62c71cd1`
Contexts: `ctx-afe4c0e9fefc`, `ctx-f9d51469739a`

# Decision record

**Problem and observed evidence.** The TDM script hardcoded three registered
map candidates and skipped voting on hosted creation maps; `game.request_map`
reported submission without a project-map path. On generation-1764 baseline
run `20261231_200430` (Dust 2, two clients), TDM NPCs with nearest-hostile
direct steering produced 295 sub-1.2 m nearest-neighbor samples out of 16,117,
306 `npc.movement-progress-failed`, 43 `npc.corner-stuck` and 165
`npc.stuck-recovery` events in an equal 11,760-tick window. Direct
`npc.set_move_input` spacing candidates still needed 114 script detours
(run `20261231_202004`).

**Options considered.**

1. Keep registered-map-only TDM candidates and copy authored project JSON into
   `config/maps/<id>.json` or a generated GLB for each project. Rejected because it creates a second mutable source and stale copy, and clients would not get the authoritative revision.
2. Let clients read the host's WorldProjects directory. Rejected because it is not portable, grants implicit host-file access, and diverges from multiplayer content ownership.
3. Add an explicit `project:<project_id>` map id: server reads the project's
   `working/map.json` through `WorldProjectStore`, loads the constrained
   `arena1` base world, and delivers the same map config through the existing
   authoritative snapshot. Chosen: reuses the map config, project store,
   `arena1` base, and map-config replication owners without a second map store.
4. Keep direct steering for NPCs and tune the collision offsets. Rejected because direct steering ignores native navigation and needed repeated detours. Chosen instead: Luau owns target/sector destination decisions and calls
   `npc.request_goal` for approach; native Recast computes the path and the
   shared movement kernel executes it. Luau keeps bounded `npc.set_move_input`
   only for close-range orbit.

The durable decisions live in
`docs/specs/gamemodes/luau-authored-teamdeathmatch.md` under
`R-TDM-LUAU-NPC-01`, `R-TDM-LUAU-LIFECYCLE-01`, and the Decision log.

```yaml
Why this option: Reuse WorldProjectStore, the arena1 base, the map-config snapshot, and native navigation; keep one owner per quantity.
Falsifiable check: On one pinned generation, a valid project:<id> request loads on server and two clients with the same map id while a missing project leaves the current map unchanged; and two-client TDM NPC measurement improves spacing/route/stuck counters over the gen-1764 baseline.
```

## Build and runtime evidence

- **Map loader build:** generation **1766**, request
  `build-request-1ee8783f7455`, attempt
  `game-dll-20261231T201226248013Z-59dbbd`. It compiled the map loader files
  (`map-config.cpp`, `server-policy-module.cpp`, `server-gamemode.cpp`,
  `luau-script-host.cpp`, `engine-tick-net.cpp`) and published. Postmortem:
  1,018.4 s, dominated by 206-source header fanout (from peer animation header
  edits) and concurrent build/test contention; not a loader-specific failure.
- **Shared-train build carrying the map note:** generation **1767**, request
  `build-request-6a97140aef36` (game-authoring shared train; our build note
  `ab781b31e9c9` was consumed by attempt
  `game-dll-20261231T203304232832Z-8d8426`).
- **Integrated runtime build:** generation **1769**, request
  `build-request-77600e2a1fd5`, DLL
  `build/game/generation-1769/game-g1769.dll`, SHA-256
  `7be76b39458ad52232b479db439c347a5a4ffec3f488637490f69f8e7eb63666`.
- **Authored project setup:** run `20261231_201634` created
  `creator_tdm_map_proof_v1` through `creator_template` +
  `editor world.create` + `project.save` (map hash
  `4f6def7e...918cf`).
- **Integrated map + NPC proof:** run **`20261231_204522`**, profile
  `tdm-validation` launch mode 41, two visible clients, server TDM script
  hash `d5b0c28c027d622a865a3e6ba0494b81944d5388f2d8f150d608df07896f820d`.
  - Missing project request rejected with map still `dust2cyberiav4`.
  - Valid `project:creator_tdm_map_proof_v1` request accepted;
    `map.swap.applied` recorded `base_world=arena1`, `spawn_points=3`;
    both clients logged `map-entity.loaded` (local and remote snapshot),
    `network.client.map.loaded` and `ready_sent`, and applied spawns.
  - Screenshots on both clients during the active project-map round:
    `client-01/screenshots/1225-tdm_project_map_client-01.png` and
    `client-02/screenshots/2444-tdm_project_map_client-02.png`; both show
    TDM active on the project map and `GEN: 1769`.
  - NPC policy over 12,532 ticks: p05 2.554 m, median 14.580 m,
    28/10,372 nearest-neighbor samples below 1.2 m, 550 goal cells,
    126 nav cells, corner-stuck 0, progress-failed 22, recovery 3,
    20 script detours.
- **Equal-window two-client policy run:** generation 1767 run
  `20261231_203751` (11,760 ticks) versus baseline generation 1764 run
  `20261231_200430`: p05 1.467 -> 2.005 m; sub-1.2 m 295/16,117 ->
  71/19,745; goal/nav cells 310/69 -> 622/181; corner-stuck 43 -> 5;
  progress-failed 306 -> 57; recovery 165 -> 11; script detours 0 -> 57.
  The `npc.stuck-episode` recovered-wall counter rose 59 -> 325 as actors
  traversed more; its net displacement p10 is 2.607 m (only 6.8% below 2 m)
  and it is reported separately rather than treated as unresolved stuck.
- **Earlier proof:** generation 1766 run `20261231_202947` proved the same
  project map switch and an automatic TDM map vote returning both clients to
  Dust 2.
- Evidence files:
  - `docs/evidence/tdm-map-npc/20261231-1764-baseline-and-npc-policy.md`
  - `docs/evidence/tdm-map-npc/20261231-1766-project-map-switch.md`
  - `docs/evidence/tdm-map-npc/20261231-1769-integrated-map-npc-proof.md`
  - `docs/evidence/tdm-map-npc/20261231_204522-project-map-switch.json`
  - `docs/evidence/tdm-map-npc/20261231_203751-two-client-policy-1767.json`
  - `docs/evidence/tdm-map-npc/20261231_200430-baseline.json`
  - helper analyzer `devscripts/analyze-tdm-npc.py`
- Handoff: `docs/handoffs/2026-12-31-creator-authoring-map-npc-handoff.md`.

## Changed paths

| Path | Change |
| --- | --- |
| `src/gamemode/map-project-id.h` | New low-fanout `project:<id>` parser |
| `src/gamemode/map-config.cpp` | Load project `working/map.json` as map config, mark `creation_base_map` |
| `src/game/server-policy-module.cpp` | Resolve project map startup to `assets/maps/arena1.glb` |
| `src/network/server-gamemode.cpp` | Load project map on `arena1`; emit `map.swap.applied` |
| `src/luau/luau-script-host.cpp` | Validate `project:<id>` map requests; strip prefix for project script binding; keep animation-owner changes intact |
| `src/engine/engine-tick-net.cpp` | Client loads `arena1` for project maps before/independent of snapshot |
| `scripts/modes/tdm/init.luau` | NPC load-balanced targets, `npc.request_goal` ring sectors, close-range orbit `set_move_input`, spacing, detour rotation; preserves animation owner's claim/pose edits |
| `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` | `project:<id>` map contract and NPC policy rule/decision log |
| `devscripts/analyze-tdm-npc.py` | Durable server-journal NPC spacing/route/stuck analyzer |
| `docs/evidence/tdm-map-npc/*` | Baseline, candidate and integrated proof records |
| `docs/handoffs/2026-12-31-creator-authoring-map-npc-handoff.md` | Current state, ownership, remaining mission order |

## Coordination and ownership

- `scripts/modes/tdm/init.luau` was leased by `anim-luau-owner` until
  20:37:03 UTC. Two proposals (`proposal-a5e80a954632`, then
  `proposal-4db5341883bb`) and direct messages were sent. After no reply and
  lease expiry, `creator-authoring` acquired lease `lease-699fe5876503`,
  applied only the NPC config/header/function patch, preserved the owner's
  partial-claim/death-hold/whole-roster/server-clock edits, and committed the
  lease.
- No animation source files or `game-authoring` map-editor/GUI/operator files
  were edited by this session.
- Baseline and proof test runs were created/stopped only by this session;
  no human live session was stopped. The generation-1769 run was stopped after
  evidence/screenshots were captured.

## Remaining gaps

- No TDM map picker/catalog listing of authored projects yet; `CONFIG.maps`
  accepts `project:<id>` and the request path is proven, but selecting a
  project candidate through the vote/menu was not separately run.
- Remote delivery of authored project scripts (distinct from TDM mode scripts
  and map config snapshots) remains open.
- Human visual acceptance (Gate 2) is not claimed; screenshots are provided
  for review.
- Inspectable item, playable primitive actor, Luau GUI migration, and final
  normal-menu two-client TDM integration remain open. The map-editor/Explorer
  owners are still leased by `game-authoring` as of this handoff.
