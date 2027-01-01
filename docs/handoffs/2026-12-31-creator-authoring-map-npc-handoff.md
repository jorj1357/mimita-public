# Creator authoring — TDM map selection and NPC policy handoff

Date: 2026-12-31 (UTC evening)
Agent: `creator-authoring`
Parent issue: `issue-df8a47013261`
Completed milestone issue: `issue-734b62c71cd1`

## Completed on this pass

### TDM map selection and authored project maps

- Spec `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
  (`R-TDM-LUAU-LIFECYCLE-01` and its Decision log) defines
  `project:<project_id>` map candidates:
  - server reads `WorldProjectStore/<id>/working/map.json` as the map config;
  - base world is the constrained `arena1` GLB;
  - clients receive the same map through the existing authoritative
    map-config snapshot (`creation_base_map=arena1` marker);
  - unreadable project maps reject without replacing the current map;
  - successful swaps emit `map.swap.applied`.
- Code:
  - `src/gamemode/map-project-id.h` (new low-fanout helper)
  - `src/gamemode/map-config.cpp` (project working map load)
  - `src/game/server-policy-module.cpp` (project map startup path)
  - `src/network/server-gamemode.cpp` (project map swap + applied event)
  - `src/luau/luau-script-host.cpp` (`game.request_map` validation +
    project script binding)
  - `src/engine/engine-tick-net.cpp` (client project map base load)
- Proof: generation **1769**, run **`20261231_204522`** (two visible clients)
  and earlier generation 1766 run `20261231_202947` (including automatic TDM
  map vote back to Dust 2). Authored project
  `creator_tdm_map_proof_v1` was created through real editor commands in run
  `20261231_201634`.
- Evidence:
  - `docs/evidence/tdm-map-npc/20261231-1769-integrated-map-npc-proof.md`
  - `docs/evidence/tdm-map-npc/20261231_204522-project-map-switch.json`
  - `docs/evidence/tdm-map-npc/20261231-1766-project-map-switch.md`
  - Screenshots in the run directories.

### TDM NPC spacing, route diversity and stuck behavior

- Spec `R-TDM-LUAU-NPC-01`: Luau owns target choice, load-balanced ring
  approach sectors and close-range orbit; far-range approach uses
  `npc.request_goal` so native navigation computes the path; a 0.8 s
  no-progress window rotates the sector and logs one detour.
- Code: `scripts/modes/tdm/init.luau` (merged under lease after the animation
  owner's lease expired; preserved its partial-claim, full-roster claim,
  death-hold and server-clock pose edits).
- Analyzer: `devscripts/analyze-tdm-npc.py` (reads all `events*.jsonl` files;
  supports `--max-tick`, `--json-out`).
- Baseline: generation 1764 run `20261231_200430` (two clients, 11,760-tick
  window), same run also proved Dust 2 load on server and both clients.
- Policy two-client run: generation 1767 run `20261231_203751` (11,760-tick
  equal window); integrated run generation 1769 `20261231_204522` (12,532
  ticks).
- Key equal-window numbers: nearest p05 1.467 -> 2.005 m; samples below 1.2 m
  295/16,117 -> 71/19,745; goal cells 310 -> 622; nav cells 69 -> 181;
  corner-stuck 43 -> 5; progress-failed 306 -> 57; recovery 165 -> 11;
  script detours 0 -> 57. `npc.stuck-episode` is a recovered wall-contact
  episode counter and rose 59 -> 325 as actors traversed more; its net
  displacement p10 is 2.607 m (only 6.8% below 2 m), so it is reported
  separately and not treated as unresolved stuck.
- Evidence: `docs/evidence/tdm-map-npc/20261231-1764-baseline-and-npc-policy.md`,
  the run JSONs in `docs/evidence/tdm-map-npc/`, and the integrated doc above.

## Open within this milestone

- TDM map picker/catalog does not yet enumerate saved authored projects as map
  choices; `CONFIG.maps` accepts a `project:<id>` string and the request path
  is proven, but selecting a project candidate through the vote UI/menu was
  not separately run.
- Remote clients receive project geometry/config but authored project script
  delivery is separate from the TDM mode script path.
- Human visual acceptance (Gate 2) is still separate from screenshots.

## Active ownership at handoff

- `game-authoring`: `issue-e449b56a4e8b`, holds leases on
  `src/mapeditor/map-editor.cpp`, `map-editor-commands.cpp`,
  `map-editor-projects.cpp`, `src/gui/ui-text-input.cpp`, operator scripts
  and related specs until around 21:11 UTC; it is integrating the primitive
  actor with the bounded operator. Do not edit those paths without agreement.
- `anim-luau-owner`: `issue-027251886c78`, animation ownership work; TDM
  script lease released at 20:37 UTC. It published generations 1766-1770.
- Generations were publishing rapidly during this pass (1766..1770); pin a
  clean generation and confirm no build is running before the next proof run.

## Next ordered work (remaining mission)

1. **Inspectable item** (issue `issue-df8a47013261`): add an authored
   Model/Tool/Script hierarchy on the existing `MapAttachment`/`MapObjectGroup`
   owners; Explorer rows and code-editor opening through the shared
   `R-MAP-EDITOR-SCRIPT-01` path. Blocked on `map-editor.cpp`/commands lease
   held by `game-authoring`; coordinate ownership first. Use an existing
   script-attachment proof and primitive block/parts as the item model; do
   not add a second item store.
2. **Playable primitive actor**: reuse `game-authoring`'s primitive actor
   changes, extend player spawn/body binding, `collision=false`, >6 replicated
   parts, actor-child scripts, inventory and NPC reuse.
3. **Luau GUI slice**: Settings or TDM HUD over `LuauAppUi`/shared widgets,
   real navigation and live edit proof.
4. **Integrated TDM demonstration**: normal menu launch, two clients,
   round, map switch, live script edit and replication with operator packets,
   clips and dev-loop viewer.

## Immediate verification commands

```powershell
python devscripts/analyze-tdm-npc.py logs/2026-12-31/20261231_203751 --max-tick 11760 --json-out docs/evidence/tdm-map-npc/recheck.json
python devscripts/analyze-tdm-npc.py logs/2026-12-31/20261231_204522 --json-out docs/evidence/tdm-map-npc/recheck-integrated.json
```

Start TDM two-client test through root dev-loop with
`--test-profile tdm-validation --test-launch-mode 41 --test-map dust2cyberiav4
--test-game-generation <pinned> --visible`, then
`--start-test-client --run-id <run> --test-client-name "Creator Client B"`.
