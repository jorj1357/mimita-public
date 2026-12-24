# issue-2c04d341647e: Per-world controls for inherited GLB spawn markers

## Human report (verbatim, immutable)

> what is spawn 0 spawn_blue and spawn_orange
> how to get rid of these and not spawn them  at the start


## Agent suggestion

### 2026-12-23T20:27:02.141Z — object-explorer-intake

Broader Explorer coverage is tracked in issue-dc2a22c7ef0a. Meshless inherited spawns should be discoverable with stable identity and per-world enabled state. The live collision report remains separately tracked in issue-e922aa742fc6.

## User context

### 2026-12-23T21:14:25.439Z — opencode

<!-- user-context:ctx-e81ba83fbb7c -->
Context: `ctx-e81ba83fbb7c`
Source reference: `ses_d5b3eb26bffeaToBZ3ygmlQScP:msg_2a4c15192001QIT66Tns3rsixs`

```text
You are a subagent spawned by another session.
Repository: C:\mimita-v9. You are subagent "explorer-slice4" for issues issue-2c04d341647e, issue-e922aa742fc6, issue-dc2a22c7ef0a. Work in shared checkout; preserve unrelated uncommitted edits. Read AGENTS.md, docs/specs/gamemodes/gamemodes.md spawn policy section, docs/specs/entity-editor/entity-editor.md spawn manifest section, docs/specs/world-projects/*. Do NOT compile, do NOT start dev-loop or game process.

Ownership: ONLY edit these files:
- src/network/server-gamemode.cpp
- src/network/server-packets.cpp
- src/network/server-players.cpp
- src/network/server-npcs.cpp
- src/network/server-world.cpp
- src/game/spawn-utils.cpp
- src/game/server-policy-module.cpp
- src/gamemode/gamemode.cpp / .h (only spawn selection helpers if needed)
Do NOT edit src/mapeditor/*, src/map/*, src/physics/*, src/world/*, src/editor/*, src/luau/*, src/gamemode/map-config.* (other agents own those; main will integrate map-config manifest schema). You may read all of them.

Before first compiler-input edit: run `python devscripts/build-note.py --agent explorer-slice4 --changes "..." --why "..." --expected-seconds 180 --files <changed files>` (retry if coord db locked). Try `agent-coord.py --agent explorer-slice4 begin --issue issue-2c04d341647e` and edit leases; retry/report if locked.

Implement what is feasible without touching map-config:
1) Investigate and consolidate spawn selection entry paths to one server-owned policy helper (initial join, respawn, map change, NPC spawn) so they do not independently pick different spawn arrays. Disabled authored spawnpoint entities and disabled inherited spawn entries must be excluded when a complete/per-world manifest is represented; raw world.spawnPoints fallback only when no manifest exists. Since Agent 2/4 may add manifest fields later, design helper to read MapConfigRegistry entities/spawn manifest via existing accessors; list exact MapConfigRegistry API additions needed in report if fields are absent (main will add them).
2) Ensure server validates authoritative spawn/collision state and records bounded events (chosen spawnpoint id/source, excluded disabled count, policy/reason) useful for join/respawn/NPC/reconnect/reload proof. Preserve existing checkpoint/teleport precedence.
3) Investigate client/server effective collision parity for deleted/collision-disabled GLB geometry. Agent 1 is fixing shared builder in src/map; in network files ensure server uses headless spawn/collision readiness and map snapshot consistency; add/report any server-side gaps (e.g., map ready gating, spawn fallback) rather than editing src/map.
4) Performance: add lightweight, bounded measurement hooks in server spawn/map snapshot paths if safe (rate-limited aggregate, no per-tick spam). For Explorer enumeration/collision attribution perf, investigate and provide a concrete baseline/benchmark plan and any counters you can add without touching Agent-owned files; record current observed timings from source analysis.
5) Run `git diff --check`. Report changed files/functions, exact API/fields needed from map-config/main, build note result, and remaining risks.
```

## Agent suggestion

### 2026-12-23T21:30:51.099Z — object-explorer-main

Design complete in entity-editor.md R-MAP-EDITOR-SPAWN-02: map-local spawn manifest with source node identity/enabled/position; one server selection policy; disabled inherited points excluded for complete manifests; fallback only for legacy maps. Subagent investigating server spawn entry points; implementation/proof pending.

## Agent suggestion

### 2026-12-23T23:32:57.045Z — object-explorer-main

Per-world spawn manifest landed in gen 1542. Run 20261223_232516: spawn_glb_spawn_blue selected+selection_enabled 0 created complete manifest with blue enabled=false; save/reload preserved enabled=0 and inventory showed no duplicate spawn rows. Run 20261223_233057 new join: server spawn.server-selected manifest_complete=true disabled_manifest_excluded=1 candidate_count=2 selected authored spawnpoint; spawn_blue excluded. arena1 run 20261223_233141 manifest_complete=false legacy fallback raw 2 candidates. Remaining: remote client edit authorization, reconnect/NPC runtime proof, human UI check.
