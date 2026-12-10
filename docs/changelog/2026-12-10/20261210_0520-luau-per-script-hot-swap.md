# Luau per-script hot swap (handoff item 3)

# Task

- Task ID: work-79eb42a85c5f
- Session ID: work-79eb42a85c5f
- Owner: creator-studio-luau-world-cont
- Focus: Luau per-script hot swap and runtime proof of handoff items 1-3
- Summary: Published generations 1172 and 1173; proved the starter world, the NPC aim/goal capability, the external-edit transaction, and per-script swap on pinned isolated runs. Unchanged script VMs keep their callbacks and state across an unrelated edit.
- Status: Runtime-proven on generation 1173 for the per-script swap; starter world, NPC goal, and external-edit transaction proven on generation 1172. Items 4 (native watcher + group damage) and 6 (remote distribution) remain open.
- Date, time, timezone: 2026-12-10T05:20:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d (uncommitted working tree)

# Pre-existing changes

- Exact status output: working tree was already dirty before this session (live-reload, NPC goal, starter world, and many unrelated agent changes). `git status --porcelain` lists those files as modified/untracked; this session did not revert them.
- Files not created or modified by this session: all source except `src/luau/luau-script-host.cpp`; `docs/specs/mods/luau-scripting.md` decision log addition is this session's.

# Requested behavior

Continuation handoff for `issue-5534074d9309`: build the coded Luau world-authoring batch, prove the starter world, NPC aim/goal, external-edit transaction, then implement per-script swap, the native watcher/group damage, and remote project distribution in order.

# Decision record (required for every source or config change)

## Change: per-script reload swap

- Problem and observed evidence (run/issue link): generation 1169 and earlier rebuilt every script on any external edit. Proof run `20261210_045552` showed the whole runtime restart on each edit; a single file change recreated every VM. `issue-5534074d9309`, handoff `docs/handoffs/2026-12-10-luau-world-authoring-continuation-handoff.md` item 3.
- Options considered:
  1. Keep whole-runtime reload (rejected: unrelated edits destroy long-running coroutines, callbacks, held parts, and script memory; behavior latency scales with project size).
  2. Reload only added/changed/removed scripts keyed by `script_id`, reusing unchanged VMs at the safe tick (chosen).
- Why this option: matches the spec contract that an edit activates at its declared safe boundary while unrelated scripts keep running, and it is a local change in `reloadRuntime` with no new public API.
- Falsifiable check (event or metric that proves it worked): pin a 3-server-script project, edit only `npc-zap.luau`. Expect exactly one `luau.script.reloaded`/`luau.script.stopped`/`luau.script.started` for `npc-zap`, zero restart events for `gravity-gun` and `denied-probe`, sustained `gravity-gun` crate spawns, and a `luau.api.denied` from the still-registered `denied-probe` interact callback after the edit. A broken `npc-zap` edit must produce exactly one `code_editor.live_reload.rejected` and leave the store hash unchanged.
- Rollback: restore the previous `reloadRuntime` body (all docs recompiled into a fresh vector; every live script stopped and closed before swap).

# Specification alignment

- Current specification paths: `docs/specs/mods/luau-scripting.md` (R-LUAU-EDIT-01, interactive reload, Decision log 2026-12-10), `docs/specs/creator-tools/code-editor.md` (live-reload events), `docs/specs/world-projects/world-projects.md`.
- Exact requirements: a save compiles a candidate without running on the fixed tick; a valid candidate activates at the next safe boundary; an invalid one leaves the last good script active and preserves the active hash; good events identify old/new source hash; bad events are bounded.
- Why the change follows the specification: unchanged scripts are not stopped or restarted, so the active hash and live state persist; changed scripts emit `from_hash`/`to_hash`; rejected candidates leave every VM and the canonical store untouched.
- Conflicts or decisions: spec Decision log entry 2026-12-10 records the per-script swap decision and its good/bad events.

# Exact implementation changes

## File: `src/luau/luau-script-host.cpp`

- Lines/functions/headings: `reloadRuntime` (reload candidate loop, rejection/persist failure cleanup, swap loop, event loop) and `#include <unordered_set>`.
- Old content or behavior: every doc became a fresh `Script`; on success all live scripts were stopped and closed, then the whole candidate vector replaced `runtime.scripts`; `luau.script.loaded` was emitted for every script on every reload.
- New content or behavior: live scripts are keyed by `script_id`; a doc whose id, path, and source hash match an existing script reuses that script object (VM, coroutine, callbacks, memory). Only added/changed scripts compile; removed scripts are stopped at the swap; `luau.script.loaded` and `reload_latency_ms` emission is limited to new/changed scripts. Rejection closes only freshly compiled candidates and leaves active scripts and the store intact.

# Build and environment evidence

- Generation 1172: request `build-request-d520231da3bf`, attempt `game-dll-20261210T044633075979Z-f0a429`, published 2026-12-10T04:49:57Z, 204.3 s, no errors; rebuilt the retained 79a241 snapshot (source-byte identical to the tree), `src/luau/luau-script-host.cpp` object compiled during the timed-out attempt and cache-hit on retry.
- Generation 1173: request `build-request-d97538c5be1c`, attempt `game-dll-20261210T050715990229Z-44f2b5`, published 2026-12-10T05:07:48Z, 33.0 s, compile 18.1 s, link 2.9 s, 2 units compiled / 737 skipped, `src/luau/luau-script-host.cpp` compiled (17.0 s). Postmortem `.dev/build-timings/game-dll-20261210T050715990229Z-44f2b5.json`.
- Header fan-out of `src/npc/npc.h` measured at 101 sources (over the 100 human/root-review threshold); it is the measured cause of the earlier 1080 s timeout.

# Runtime evidence (pinned runs)

- Run `20261210_045504` (generation 1172, mode 17 `npc_waves_respawn_test`, map `npcwavesv2`, headless): client command `mapeditor_create flproof-20261210-a` emitted `world-project.created`. On disk: `floor_starter` size [60,60,0.5], `starter_actor_zone` (`monster_zone`, `rpg_grasslands`), `spawn_player` [0,0,2], `working/scripts/main.luau` 107 bytes, `working/scripts.json` source hash 8630a4b4….
- Run `20261210_045552` (generation 1172, same mode/map): `luau_project flproof-20261210-a` loaded the starter script server-side; external edits applied with `reload_latency_ms` 10 ms. A `get_aim_point`-gated `npc.request_goal` alternating reach/follow produced `luau.world.npc_goal` count 2 (measurement `docs/measurements/20261210_0502-luau-world-npc-goal-proof.json`: 385 rows, count p50 2, max 2) and `npc.goal-changed` alternating kinds 1/2 for actors 100000 and 1010. Two broken revisions produced exactly one `code_editor.live_reload.rejected` each; `working/scripts.json` kept hash 3f8db39c… and mtime; no rejected blob stored; last-good script kept emitting `luau.world.npc_goal`.
- Run `20261210_051209` (generation 1173, same mode/map): pinned `luau-gravity-demo` (3 server scripts). Baseline loaded/started = 1 each. External edit of only `npc-zap.luau` (damage 2→3) produced one `luau.script.stopped`/`loaded`/`reloaded`/`started` for `npc-zap` (058dc8b4→fd55e31c, 22 ms) and none for `gravity-gun`/`denied-probe`; `luau.world.actor_damaged` amount switched 2→3. `gravity-gun` kept spawning crates across the swap; after a broken `npc-zap` edit (exactly one `code_editor.live_reload.rejected`, store hash unchanged fd55e31c) the still-registered `denied-probe` interact callback emitted `luau.api.denied`. Per-script tally over the run: `denied-probe` loaded/started 1, `gravity-gun` loaded/started 1, `npc-zap` loaded/started 3; reloads 2, stops 2 (npc-zap only). Measurement `docs/measurements/20261210_0519-luau-per-script-swap.json`: `reload_latency_ms` n=2, min 20, max 22.
- Proof records: `task-proof-ce0b53484850` (starter world), `task-proof-3e1e598ff0c7` (NPC goal), `task-proof-1a1fd2f41fee` (external-edit transaction), `task-proof-846c028b96ad` (per-script swap) — all `proven`.

# Known gaps

- The compile-stage `code_editor.live_reload.rejected` event carries `{reason, active_scripts, world_id}` but not `source_hash`/`active_hash`/`pid`/`relative_path` required by the code-editor bad-event table; the earlier `external_compile_error` pre-stage event did not appear. Event-shape/observability gap, not a store/VM fault.
- NPC goal evidence covers 2 live NPCs; a ≥3-actor run is unobserved.
- "multiple NPCs" and "unrelated script state" are proven for the demo project, not for a large project.
- Native watcher + `mimita.actor.apply_damage_group` (item 4) and remote project distribution (item 6) are not implemented.

# Validation commands

- `python devscripts/changelog.py --validate docs/changelog/2026-12-10/20261210_0520-luau-per-script-hot-swap.md`
- `python devscripts/measure-events.py 20261210_051209 --event luau.script.reloaded --field reload_latency_ms --event luau.world.actor_damaged --field amount --event luau.api.denied --out docs/measurements/20261210_0519-luau-per-script-swap.json`
- `python devscripts/agent-coord.py proof task-verify task-proof-846c028b96ad`

# Human acceptance

Not claimed. All evidence is agent-observed runtime events and pinned journals; visual/feel acceptance of live editing remains a human step.
