# issue-612ce59ed73d: Repair replay export and build the local video-editor path

## Human report (verbatim, immutable)

> distribution where replay export doens twork need that to work


## Assignment

### 2026-11-20T14:55:59.749Z — context-bus

Owner: context-bus

## User context

### 2026-12-15T18:05:17.844Z — opencode

<!-- user-context:ctx-ef486cac58da -->
Context: `ctx-ef486cac58da`
Source reference: `ses_d851eac93fferiPX4PZND4cNxh:msg_27ae15456001S6zoRDMnJPwsJI`

> You are a subagent spawned by another session.
> READ-ONLY investigation of C:\mimita-v9 (do not modify any file). Task: inventory existing MULTIPLAYER/COLLABORATION, ASSET CONTENT, PERSISTENCE, REPLAY/SCENARIO RECORDING, and EVENT/VERIFICATION infrastructure relevant to a live-collaborative creative platform and video editor built on recorded 3D game worlds.
> 
> Inspect:
> - Server modes/creation/discovery/auth/rooms/join/permissions/accounts/identity: src/network, src/server, config/onlinemodes.json, docs/specs/networking/**, docs/specs/live-collaboration/**, docs/specs/data-saving/**, docs/specs/accounts/**, src/account* etc. What exists for offline/private/public, room codes, NAT/relay/Steam? packets/snapshot/ordering/ticks/authoritative server, client prediction, host authority/migration.
> - Assets: content hashes (SHA-256), mod/asset transfer/file download/hash verification, asset packaging, worldprojects, mods, config assets. Exact files/symbols.
> - Persistence/serialization/snapshots/autosave/crash recovery: world projects, map editor saves, profiles, JSON serialization, revisioning/branch/fork/history/undo.
> - Replay/scenario recording & export: src/devtools/scenario-recorder*, replay specs/code, exported video path (docs/issues bug issue-612ce59ed73d), what runtime state is recorded per tick (positions/rotations/animations/effects/projectiles/audio/HUD/etc), and gaps for presentation-quality editable replay.
> - Events/evidence/testing: canonical events.jsonl envelope/schema and where it's emitted, scenario runner/assertions, dev-loop test runs, quality tests, mutation testing if any, performance/measure-events tooling, existing scenario files. List exact event families relevant to Lua/network/replay/render/audio/build and how assertions are declared (examples from scenario JSON). Note any existing mutation-test infrastructure.
> Deliver concise evidence-rich markdown (<= 2000 words) with tables: capability, status, path:symbol:lines, exposure, existing events/tests/runtime evidence, gap. Include exact paths for reusable mechanisms. Do not claim runtime proof without citing run/journal/scenario path.
