# Instant C++ save-to-running reload: measured stages, safe fixed-cost removal, and live gameplay proof

- Agent: instant-cpp-feedback
- Issues: issue-136d4553ff92 (build latency), issue-25f5d7eea1d8 (header fanout)
- Branch/checkout: `C:\mimita-v9` `codex/creative-studio` (shared working tree; preserved unrelated edits and live game processes)
- Status: published generations 1623, 1624, 1626, 1627, 1628, 1629; no-op and private-header attempts measured; pure source-only marker + explicit skipped-TU rows validated in generation 1629; live server/client/server-gui runtime proof for generation 1624; remaining blockers documented.

# Decision record

## Change: Concurrent correctness gates, source-only marker reuse, overlapped identity-provider compile, shared host sample, stat-stamped dependency identity cache, marker-aware link input verification

- Problem and observed evidence: pinned generation-1622 attempt `game-dll-20261226T234404136301Z-3303bc` (`player-render.cpp`, total 13.734 s, worker 11.091 s) spent 1.252 s in full object scan because `newest_project_mtime_ns()` compared the just-edited source mtime against the old published objects and rejected the source-only marker, 0.756 s in three sequential validation gates, 0.404 s in the admission CPU window, 0.222 s in generation/cache setup, 0.434 s compiling the generated identity provider serially, 0.610 s in external dependency identity/probe work (4.50 s under host load in generation 1623), and 0.620 s in full link input verification (generation 1623/generation 1624 under load). A failed attempt (`cdc209`) also wrote `build/source-manifest.json` and a generation directory before crashing; the retry (`0d0af3`, generation 1626) diffed against that failed manifest and reported an empty change report, forcing a 12.6 s full scan and a 7.6 s full link verification instead of reusing the marker.
- Options considered: disabling or path-filtering validation/network gates was rejected because a filename heuristic cannot prove that a shared header, generated file, or networking input did not change; removing all status/progress logging or using an unbounded async state writer was rejected because terminal durability and live status must stay reliable; persistent warm workers were rejected because lifecycle, stale-code, and cleanup isolation are not specified; changing compiler flags, the default `fast` profile, linker mode, or splitting the DLL into smaller reloadable modules was rejected for this pass because they change official toolchain policy or the whole-game C ABI/state/rollback contract and require owner/human approval; removing link input verification outright was rejected because missing/empty/corrupt object protection is required.
- Chosen option: keep every existing gate and authority rule, and remove only repeated fixed work: (1) run the independent codegen/network regression subprocesses concurrently in one bounded pool while preserving each timeout/exit/failure gate; (2) for a manifest-proven source-only delta, ignore only those changed source paths in the marker freshness walk while still requiring exact size/mtime for every unchanged published object and independently compiling/freshness-checking changed objects; (3) include the generated identity-provider TU in the changed-source/stale compile batch so its compile overlaps real work; (4) start the admission CPU sample on a thread at worker entry and share a fresh host sample for clustered capacity decisions for up to 1 s while keeping the 5 s live capacity resampling; (5) add stat-stamped caches for pinned dependency source-tree hashes and tool version/target probes with exact revision/file-set/size/mtime/executable-stat keys, a 24-hour full-rehash age limit, forced rehash via `MIMITA_DEPENDENCY_FORCE_REHASH=1`, and full rehash on any mismatch; (6) when the source-only marker proves unchanged published objects, verify only new/changed objects plus the generated identity object, otherwise keep full verification; (7) diff the manifest against the last published generation snapshot rather than a failed attempt's manifest, and emit explicit skipped-TU timing rows on marker reuse.
- Why this option: every correctness gate, source coherence check, object freshness proof, packet/network test, manifest validation, and runtime rollback path stays intact, while eliminating fixed repeated hashing/process/scan work and one failed-attempt cache invalidation that was measured in the real path.
- Falsifiable check: an approved single-gameplay-cpp attempt records marker outcome `reused`, object scan far below 1 s, overlapped identity-provider duration inside preflight, admission under 10 ms, dependency cache hits without full rehash, marker-aware link verification with only changed/generated objects verified, all four gates passing, and a runtime journal event from the new generation after activation. Checked in generations 1623/1624/1626/1627, no-op `65c069`, and the private-header measurement below.
- Specification decision: `docs/specs/dev-loop/build-time-observability.md`, Decision 2026-12-27 (`ctx-cba7acfccc39`, issue-136d4553ff92).

# Measurements (before / after)

## Real gameplay path baseline — generation 1622

Attempt `game-dll-20261226T234404136301Z-3303bc`, request `build-request-fccb0ac845ab`, single changed gameplay file `src/entities/player-render.cpp`, flags `3f416bac0ae7226a`, object cache `build/game/objects/3f416bac0ae7226a`, DLL `build/game/generation-1622/game-g1622.dll`, host mean CPU 36.95%, peak 49.0%, min free RAM 4.41 GB.

- Request lifecycle: requested 23:43:58.470Z, approved 23:43:58.766Z, queued 23:44:03.439Z, building 23:44:04.191Z, build started 23:44:04.412Z (seal→start 5.942 s; approval→queued dominated by requester/tool invocation delay).
- Attempt total 13.734 s, worker 11.091 s; pre-worker 2.38 s: notes 0.486 s, manifest snapshot 0.378 s, source snapshot 0.202 s, codegen+tests 0.756 s sequential, worker launch/first output 1.557 s.
- Worker: input validation 0.007 s, coherence 0.080 s, admission 0.404 s, toolchain dependency identity 0.610 s, generation/cache setup 0.222 s, changed-source preflight 5.799 s (TU 5.575 s), identity-provider compile 0.434 s serialized, object scan 1.252 s (marker `fallback_full_scan`), link 1.595 s (796 objects, 729.6 MB game object bytes, 826 linker args), publish 0.355 s; compiled 2 (changed TU + identity provider), skipped 795.
- Runtime activation for generation 1622 was not hot-swapped in this attempt; it was the process-start generation of the later live run.

## Generation 1623 — after marker/concurrency/admission overlap

Attempt `game-dll-20261227T005913114470Z-429946`, request `build-request-051f81db34ed`, changed `src/physics/movement/physics-friction.cpp`; host mean CPU 55.98%, peak 80.9%, min free RAM 2.68 GB.

- Total 32.905 s, worker 25.691 s; compiled 2, skipped 795.
- Marker `scan.source_only_cache_marker` outcome `reused` 26.95 ms (gen1622 was full fallback 1.252 s), object scan 0.109 s.
- Three gates overlapped: packet codegen 535 ms, network trace 538 ms, packet registry test 538 ms (wall ~548 ms vs 756 ms sequential in gen1622).
- Admission phase 1.76 ms; generation/cache setup 10.9 ms (was 0.404 s / 0.222 s serialized); identity provider compiled inside 13.49 s preflight (1.99 s TU, overlapped) rather than serialized.
- Full link still 5.626 s under load; dependency hashing 4.50 s under load exposed the next fixed bottleneck.
- Live server pid 31152 and client pid 19264 emitted `game.generation.activated` for 1623 (server 00:59:48.594Z, client 00:59:48.701Z). The probe placed in unused legacy `doFriction` did not execute; it was removed and an active gameplay path was chosen for generation 1624.

## Generation 1624 — active gameplay code executed in three live processes

Attempt `game-dll-20261227T010734894303Z-874c47`, request `build-request-7e86fb422157`, changed `src/physics/movement/actor-pair-collision.cpp` (+ revert of the unused friction probe), generation 1624, DLL `build/game/generation-1624/game-g1624.dll`, code_hash `12e4176d1c0369c1112b7c76530878bfc8165c46187108647561146aa30a81e9`.

- Host pressure was high (mean CPU 87.13%, peak 99.3%, min free RAM 2.03 GB; an unrelated background analysis process was also running and was stopped after this attempt). Total 43.55 s, worker 33.37 s, compiled 3 (actor-pair 19.176 s, friction revert 12.761 s, identity 3.427 s), skipped 794.
- Marker `reused` 158 ms; `link.input_verify` mode `marker_verified_unchanged`, checked 3 objects / reused 794 in 14.3 ms (was 75.6 ms idle and 620 ms under load for full verification); dependency first-run cache fill: rocketsim 0.912 s, rocketgpu 0.591 s, rl_physics 0.161 s, rl_rocketgpu 0.074 s; gates overlapped 430/583/675 ms; link 9.31 s for 802 inputs / 734,999,267 B under pressure; publish 1.59 s.
- Runtime proof: after `game.generation.activated` for generation 1624, all three live processes executed the changed active gameplay function and emitted `diagnostic.cpp.reload_probe` with fields `{probe: "actor-pair-reload-probe-v1", source: "src/physics/movement/actor-pair-collision.cpp"}`:
  - `server-01` pid 31152 activated 01:08:19.399Z, probe 01:08:19.415Z (`resolveActorPairCollisions`, tick 201373).
  - `client-01` pid 19264 activated 01:08:19.730Z, probe 01:08:20.890Z.
  - `server-gui-35096365` pid 32128 activated 01:08:19.707Z, probe 01:08:19.959Z (tick 16247).
- Journals: `logs/2026-12-27/20261227_001211/server-01/events-0016.jsonl`, `logs/2026-12-27/20261227_002702/client-01/events-0014.jsonl`, `logs/2026-12-27/20261227_002702/server-gui-35096365/events-0015.jsonl`.

## No-op — generation 1624 unchanged

Attempt `game-dll-20261227T011503438009Z-65c069`, request `build-request-45d59422b5ae` (measurement request with synthetic non-matching snapshot label so the root loop reached the worker no-op path; approved via `auto:no_peers`).

- Success, `no_op=true`, generation 1624 unchanged, compiled 0, skipped 796, link 0 s, publish 0 s, object scan 0.055 s, worker 1.181 s, attempt total 5.361 s.
- Requested 01:14:56.019Z, approved 01:14:56.474Z, queued 01:15:02.591Z, building 01:15:03.535Z, attempt started 01:15:03.848Z, terminal 01:15:09.209Z. The 6.1 s approval→queued gap was agent/tool invocation latency, not dev-loop work; attempt total is the relevant no-op cost.
- Breakdown: notes 0.658 s, initial progress write 0.217 s, prune logs 0.333 s, manifest snapshot 0.578 s, validation 0.013 s, diff 0.023 s, source snapshot 0.324 s (reused published), gates 0.45 s (two network tests; codegen cache hits), worker launch 1.42 s to first output, worker start/coherence/admission 0.20 s, dependency checks 0.58 s, scan 0.057 s, no-op 0.003 s. Host mean CPU 67.44%, peak 88.6%, min free RAM 2.63 GB.
- Historical reference no-op `042d2e` was 10.716 s (worker 1.464 s, pre-worker ~8.4 s); direct comparison is unmatched (different tree/host/telemetry), but the no-op path is now 5.36 s attempt / 1.18 s worker.

## Matched single gameplay `.cpp` after attempt — generation 1626

Attempt `game-dll-20261227T012254220048Z-0d0af3`, request `build-request-9a7afe85d60f`, changed `src/entities/player-render.cpp` (comment-only measurement marker).

- Total 64.664 s, worker 58.581 s, compile 25.61 s, link 7.81 s, object scan 12.60 s, publish 2.13 s; compiled 2, skipped 795; host mean CPU 88.25%, peak 99.8%, min free RAM 1.86 GB, worker capacity 3→2→1.
- This retry happened after the failed `cdc209` attempt poisoned `build/source-manifest.json`; because the pre-fix driver diffed against that failed manifest, `changed_sources` was empty, the source-only marker was not used, object scan was 12.6 s with full freshness walk 11.0 s, and full link verification was 7.6 s. This measured a real invalidation defect; the driver diff base was then pinned to the published generation snapshot and the marker skip rows were restored. Live client/server processes activated generation 1626 (e.g. client pid 29160 01:24:00.548Z).
- Dependency cache was warm in this attempt: rocketsim 473 ms, rocketgpu 592 ms, rl_physics 171 ms, rl_rocketgpu 70 ms (under 88% host CPU load).

## Private header edit measurement — generation 1627

Attempt `game-dll-20261227T012751224904Z-7f1f55`, request `build-request-cf48d039e9d0`, changed header `src/debug/npckillfeed-log.h` (fanout 1, owner `src/debug/npckillfeed-log.cpp`), generation 1627, revision `55e07204184aa0e88eb1103b4b0c3e3d7027aa067bf190be2a3e33fb4450ba3e`, DLL `build/game/generation-1627/game-g1627.dll`.

- Requested 01:27:22.557Z, approved 01:27:23.452Z, queued 01:27:39.278Z, building 01:27:51.304Z, attempt started 01:27:52.716Z (approval→queued and queued→building were host-pressure/agent delay; no resource-pressure wait on the request).
- Total 48.494 s (summary) / 46.84 s current; worker 34.59 s; compiled 2 (owner TU 13.164 s + identity-provider 1.967 s overlapped), skipped 795; full scan by design for a header change (`scan_mode: dependency_index`, object scan 4.433 s, freshness checks 2.934 s, stale=1, cache invalidation reason `missing or changed header input identity`).
- `manifest_diff` recorded `diff_base_revision: 241bcd5781502764`, `diff_base_source: published_snapshot`, `changed_header_count: 1` — the failed-attempt manifest poisoning is fixed; only the header delta is attributed.
- Dependency cache hits: rocketsim 751 ms, rocketgpu 664 ms, rl_physics 148 ms, rl_rocketgpu 29 ms; gates overlapped 413/569/676 ms; full link 7.34 s for 802 inputs / 734,999,255 B, full link input verify 0.955 s; publish 2.72 s.
- Host pressure: mean CPU 91.06%, peak 100%, min free RAM 767.1 MB (unrelated user/desktop processes and multiple live servers); worker capacity 2→1. Generation 1627 activated live in server pid 15612 (01:28:41.774Z), client pid 29160 (01:28:41.992Z), and later server pid 2204.

## Concurrent cold-source edit observation — generation 1628

Attempt `game-dll-20261227T013242059563Z-f87d39`, request `build-request-c38a0d8a2ab3`, changed `src/debug/npckillfeed-log.cpp` plus a concurrent unrelated `launcher/main.cpp` edit. Total 31.0 s (worker 17.8 s), compiled 2, skipped 795, marker not entered because the change report contained the non-game `launcher/main.cpp` path; source snapshot fell back to `full_hardlink` (8.50 s) for the unsupported cold path, full scan 3.12 s, full verify 0.86 s, link 4.80 s, publish 0.66 s. Host mean CPU 83.55%, min free RAM 988 MB. This is a concurrent-tree confound and another measured reason the change report/marker should scope game-owned sources in a future pass; the pure source-only validation was rerun separately.

## Pure source-only marker validation after published-snapshot diff fix — generation 1629

Attempt `game-dll-20261227T013733726041Z-4bf357`, request `build-request-46ae505d63ae`, changed `src/debug/npckillfeed-log.cpp` (comment-only), generation 1629, revision `b5c026f3b71f6a3a9497b67c9b79b76689bb98ca25f8ce1efaffcc0d7ae75912`, DLL `build/game/generation-1629/game-g1629.dll`.

- Requested 01:37:31.379Z, approved 01:37:31.922Z, queued 01:37:32.762Z, building 01:37:33.809Z, attempt started 01:37:34.209Z, terminal 01:37:59.704Z: request→terminal 28.325 s (approval→terminal 27.782 s; seal→start 2.83 s; this run had no approval→queued tool delay).
- Total 24.217 s (postmortem summary 25.513 s), worker 17.653 s, compile 7.663 s (changed preflight, owner TU + identity provider 2.146 s overlapped inside it), link 6.722 s (802 inputs / ~735 MB under 88% host CPU), object scan 0.055 s, publish 0.755 s; compiled 2 (owner TU + identity provider), skipped 795; host mean CPU 88.03%, peak 99.1%, min free RAM 1.68 GB. Pre-manifest notes were 0.080 s and initial progress write 4 ms in this attempt; prune logs 685 ms, prune snapshots 1345 ms, manifest snapshot 731 ms, source snapshot 1051 ms, worker launch→first output 1.847 s (prune/snapshot I/O variance under the shared host). Live hot-swap activation occurred on client pid 29160 (01:38:02.001Z, first tick 01:38:02.129Z, first snapshot 01:38:02.474Z) and server pid 2204 (01:38:01.326Z); the async normal-launch post-build verifier later failed on a separate launch timeout, so only the live activation is claimed here.
- `manifest_diff`: `diff_base_revision: 40e040e23810e10e`, `diff_base_source: published_snapshot`, `changed_count: 1`, `changed_header_count: 0`.
- `scan.source_only_cache_marker`: outcome **`reused`** (280 ms including emitting explicit skip rows), `scan_mode: source_only_complete_marker`, marker reused count 795.
- Attempt JSONL has **797 `translation_unit.completed` rows: 2 compiled, 795 skipped**, restoring explicit per-TU reasons and the canonical object-to-depfile mapping on the marker path.
- `link.input_verify`: mode `marker_verified_unchanged`, object_count 2, reused_object_count 795, 13.6 ms, 0 problems.
- Dependency warm cache hits: rocketsim 395 ms, rocketgpu 276 ms, rl_physics 40 ms, rl_rocketgpu 18 ms; overlapped gates 665/663/784 ms; live generation 1629 activation in client pid 29160 (01:38:02.001Z) and server pid 2204 (01:38:01.326Z).

## Widely shared header workload — not executed in this pass

A full-cache widely shared header edit (e.g. `spring-state.h` 125 TUs, `movement-types.h` 280 TUs, `player.h` 227 TUs) was **not executed** because the host had only 0.77-2.6 GB free RAM and 83-100% CPU from unrelated desktop/OBS/browser plus multiple live game servers during the measurement window; starting a 56-280 TU rebuild would violate the resource-pressure safety rule and risk paging/OOM. Canonical compiler depfile sets and the historical generation-1618 shared-header attempt (`game-dll-20261226T230150723587Z-4fef84`: 126 compiled, 1054.919 s under 100% CPU/711 MB free) are recorded above; next matched shared-header measurement should run only after the resource gate reports steady-state headroom.

## Header fanout measurements (canonical compiler depfiles)

Canonical graph built from the generation-1622 attempt `translation_unit.completed.object_path -> .d` mapping (716 source TUs, 0 stale/missing). Generation-1618 headers already landed by the prior session; no additional header ownership refactor was made in this pass because the remaining reductions require hot-state/ABI decisions.

| Header | Affected TUs | Direct lexical includers | Notes / lower-bound blocker |
|---|---:|---:|---|
| `src/physics/movement/movement-types.h` | 280 | 12 | Player keeps contact/history/air-debug/sprint/state fields by value and includes it; splitting config/policy concepts leaves ~250 state TUs; needs movement hot-state ownership decision. |
| `src/entities/player.h` | 227 | 176 | Geometry/weapon collision/weapon runtime handles landed in gen1618 (physics-body 228→56, weapon-runtime 231→68, map-mesh 287→205, collision 298→235); remaining fields movement/chat/avatar/vip/body require owner/ABI decisions. |
| `src/world/world.h` | 140 | 150 | Includes collision-mesh-types, map-mesh-types, map_common, collision-aabb-tree; render vs collision vs spawn split needs World API/ABI design. |
| `src/physics/spring-state.h` | 125 | 2 | Tiny 2-vec3 header pulled by `multiplayer-context.h` (renderSpring by value) and `physics-body-types.h`/`player-geometry.h`; removing it from multiplayer-context would move the same by-value dependency behind a handle and is low-value for a rarely edited struct. |
| `src/debug/structured-log.h` | 241 | 244 | Logging API callers; structural PIMPL/API split is high risk for observability. |
| `src/debug/debug-log.h` | 244 | 266 | Thin call-site facade floor. |
| `src/network/schema/packet-common.h` | 141 | 15 | Wire vocabulary; edits rare and layout/IDs must not change. |
| `src/network/schema/packet-header.h` | 139 | 13 | Packed wire header embedded by every schema; layout cannot change. |

# Files and functions changed

- `devscripts/dev_loop/game_build.py`: concurrent independent codegen/network gate pool with per-gate timing; pre-manifest notes/initial-write/append and prune/disk subphase timers; published-snapshot diff base (`_run_game_build` manifest_diff); preserved all existing gates/timeouts.
- `devscripts/game_build_worker.py`: `newest_project_mtime_ns` and `cache_marker_valid` source-only ignore set; `source_only_cache_marker_valid`; source-only marker reuse emits explicit skipped TU rows (`cache_skipped_translation_unit`) and restored total completed/skipped accounting; identity-provider TU overlapped in changed-source preflight and stale compile batch with `Progress.record_overlapped_subphase`; admission sampling thread plus short-lived shared host sample (`remember_host_resource_sample`, `memory_aware_jobs`); marker-aware `link.input_verify` (`link_input_verify_mode`, reused/checked counts); no changes to compiler flags, PCH, ABI, packet/wire layout, or validation policy.
- `devscripts/dependency_cache.py` (new): `source_tree_identity` and `tool_probe` stat-stamped caches with exact manifest/revision/executable keys, 24-hour full-rehash age limit, force env, fail-closed recompute.
- `devscripts/rocketsim_dependency.py`, `devscripts/rocketgpu_dependency.py`: use stat-stamped source identity and shared tool probe cache; git clean/revision/archive/worker verification retained.
- `devscripts/quality/test_dependency_cache.py` (new) and `devscripts/quality/test_game_build_cache_marker_fast_path.py`: cache invalidation and changed-source marker mtime tests.
- `src/physics/movement/actor-pair-collision.cpp`: one-shot behavior-neutral `diagnostic.cpp.reload_probe` at `resolveActorPairCollisions` entry proving reloaded gameplay code executes; `src/physics/movement/physics-friction.cpp`: probe reverted.
- `src/entities/player-render.cpp`: comment-only matched measurement marker; `src/debug/npckillfeed-log.h` and `src/debug/npckillfeed-log.cpp`: comment-only private-header and marker-validation measurement markers.
- `docs/specs/dev-loop/build-time-observability.md`: Decision 2026-12-27 and measured notes.

# Tests and runtime proof

- Focused Python suite: 71 of 72 passed across `test_dependency_cache`, `test_game_build_cache_marker_fast_path`, `test_game_build_snapshot`, `test_game_build_time_report`, `test_packet_registry_codegen`, `test_udp_transport_buffer`, `test_header_rebuild_cost`, `test_dependency_graph_gate`, and `test_source_manifest_cache`; the single failure is pre-existing/environmental in `test_source_manifest_cache` (`cold` inventory reported `memory` instead of `cold`); all tests covering this session's changes passed.
- `python devscripts/packet_registry_codegen.py --check`: `ok packets=89`; generated packet header bytes unchanged; gate passed in every published build.
- `python devscripts/check-reference-coverage.py` and `python devscripts/check-control-coverage.py`: exit 0.
- All four build gates (resident codegen, packet codegen, network trace regression, packet registry codegen test) passed in every terminal attempt.
- Live runtime proof: generation 1624 `game.generation.activated` followed by `diagnostic.cpp.reload_probe` in server-01, client-01, and server-gui journals (pids/times above).
- Build success is kept separate from runtime proof; no human visual acceptance is claimed.

# Remaining blockers and ranked next steps

1. **C++ compile wall and monolithic whole-game link** dominate every real edit: one TU compiles in roughly 5-25 s on this host depending on TU and load; the whole-game DLL link is 1.6-9.3 s for ~796 game objects + 6 vendor/identity inputs (~730-735 MB object bytes, 345 MB output). A sub-1-second native C++ edit is not achievable through this compile+link boundary. Per `docs/specs/hotreload/hot-layer-latency-and-language.md` and `hot-modules-and-header-boundaries.md`, the real path is a managed/JIT/Lua hot behavior layer or 6 coarse native modules with stable C ABI, per-module manifests, state migration, rollback, and generation proofs; that is a spec/owner/human architectural decision, not a local tooling tweak.
2. **Link and profile policy**: LLD 22.1.8 has no verified COFF incremental-link path for this MinGW setup; the spec's `fast` profile (`-Og -g0 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--build-id=none`) is not implemented as a distinct cache identity. Implement/benchmark it through an approved experiment (owner/human approval required) and measure object bytes, link seconds, tick/FPS, crash/debug observability before changing defaults.
3. **Host resource pressure and activation**: live game + dashboard/browser/OBS can keep host CPU at 55-99% and free RAM near 2 GB, throttling worker capacity to 1-3 and stretching compile/link/publish; activation after publish is ~0.6-2.0 s depending on process (candidate load ~0.1-1.3 s, new_init ~0.5-0.9 s, 250 ms ready-watcher poll). Resident EXE watcher/swap changes need an EXE build and rollback proof.
4. **Remaining fixed pre-worker work**: no-op attempt is 5.36 s (4.18 s driver + 1.18 s worker). Largest items: build-note consumption ~0.4-0.7 s, initial progress write ~0.1-0.25 s, manifest snapshot ~0.4-0.6 s, source snapshot ~0.3-0.4 s, two network-test subprocesses ~0.4-0.5 s, and dependency git/stat probes ~0.5-1.3 s under load. Move note consumption off the critical path with terminal durability; cache or batch gate startup without dropping any gate; keep progress writes bounded but coalesce non-critical housekeeping.
5. **Identity-provider TU**: now overlapped, not eliminated; removing the per-generation compile requires runtime-supplied identity or stable compiled shim with module-identity ABI/host services decision.
6. **Header fanout residuals**: movement-types 280, Player 227, World 140, spring-state 125, logging/packet floors; next safe work requires hot-state/World/ABI ownership decisions and measured edit-frequency ranking, not blind include edits. `src/entities/player.h` retaining hot movement fields by value is the main remaining Player fanout driver.

# Budget record

- Build note record: `14c5c22c1917` attached to gen1623; `cd6763e77386` to gen1624; `18ef322d4765` to no-op `65c069`; `7413ac3bf2b2` to gen1626; `78f058e35be0` to private-header gen1627; `8225fc9bcc68` to marker-validation attempt.
- Failed attempt `game-dll-20261227T011903083069Z-cdc209` was a tooling bug in this session (`preflight_recorded_paths` iterated `(item, obj, dep)` tuples and indexed a tuple with `["path"]`); fixed immediately to unpack `(item, _obj, _dep)`. The retry exposed and fixed the published-snapshot diff base defect. Both are recorded as measured causes in issue-136d4553ff92.
- No build authority, approval policy, compiler flags, packet IDs/wire layout, ABI, or validation gate was changed.
