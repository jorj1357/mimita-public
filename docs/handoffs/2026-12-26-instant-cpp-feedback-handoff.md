# Instant C++ edit-to-running-game feedback — handoff (2026-12-26)

- Handoff agent/session: `instant-feedback-handoff` / `work-2173b704fc8d` (`session-3bcc9cc8d0a6`)
- Checkout/branch: `C:\mimita-v9`, `codex/creative-studio` (shared working tree, many unrelated concurrent edits)
- Published generation at handoff: **1610** (`game-dll-20261226T181013677916Z-bc19cf`, revision `cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`, flags `3f416bac0ae7226a`)
- Work state: **research handoff only**. This session did not edit C++, config, build tooling, or start a build.
- Primary issues to expand (do not duplicate):
  - `issue-25f5d7eea1d8` — header fan-out plan/results and residual ownership (Player, World, physics, weapon, movement, packet, logging)
  - `issue-136d4553ff92` — account for every DLL build stage and investigate end-to-end speed
- Related existing issues:
  - `issue-196c3045b4cb` — high-inclusion header fan-out, NPC tranche
  - `issue-7d3dcfd7433b` — measure every dev-loop wait stage and reduce avoidable latency
  - `issue-8358938e06c8` — builds must fail fast / C0–C5 preflight ladder
  - `issue-1bdac0adb9cf` — build fast-fail backlog and request-path gate enforcement
  - `issue-a1ae485b0002` — game DLL linker idle after incremental compile
  - `issue-15e04a1c9d6e` — replace main-agent build waiting with a first-class completion event
  - `issue-1198a47be544` — disk gate blocks DLL builds; auto-prune failures
- Governing docs read for this handoff: `AGENTS.md`, `docs/ROUTER.md`, `docs/architecture/headers/header-hygiene.md`, `docs/specs/dev-loop/build-time-observability.md`, `build-performance-budget.md`, `build-preflight-and-admission.md`, `change-to-evidence-latency.md`, `hot-modules-and-header-boundaries.md`, `agent-context-handoff.md`, `issue-research-packets.md`, `agent-issue-contract.md`, `docs/workflows/issue-intake-and-triage.md`, `measurement-hypothesis-driven-improvement.md`, `spec-first.md`, `docs/specs/hotreload/live-cpp-dependencies.md`, `hot-layer-latency-and-language.md`, `hotreload.md`, and `docs/operations/build-and-exe/build-and-exe.md`.

---

## A. Current evidence

### A1. Generation 1610 report and implementation

Full report: `docs/changelog/2026-12-26/20261226-player-hybrid-boundary-and-build-latency.md`.
Spec decision and measured paragraph: `docs/architecture/headers/header-hygiene.md` (R-HEADER-USAGE-01, Decision 2026-12-26 `player-fanout`).

Published build:

- Build attempt: `game-dll-20261226T181013677916Z-bc19cf`
- Request: `build-request-128375837db2` (`auto:no_peers`)
- Generation: **1610**
- Revision: `cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`
- Flags identity: `3f416bac0ae7226a`
- DLL: `build/game/generation-1610/game-g1610.dll` (345,094,144 bytes; SHA-256 `6c1cf889bee40f09cbbae989a8e8b4c90687f2a6125727d78d2ddc68bcf7bd1c`)
- Published (`ready_utc`): `2026-12-26T18:15:21.736Z`
- Build result: compiled **122**, skipped **674**, failed **0**, cancelled **0**; total **308.475 s**, compile **284.184 s**, link **5.410 s**, object scan **2.174 s** (phase wall 2.209 s), publish **0.441 s** (phase 0.523 s), coherence validation 0.192 s.
- Build timings/postmortem: `.dev/build-timings/game-dll-20261226T181013677916Z-bc19cf.json` and `.jsonl`
- Build notes: one note attached (`decabab336fe`, `src/main-systems.cpp`, why references `issue-25f5d7eea1d8`).

What changed in generation 1610 (Player hybrid boundary):

- New headers:
  - `src/entities/player-animation-types.h` — animation configuration vocabulary
  - `src/entities/player-model-load.h` — `PendingPlayerModel` plus tinygltf/JSON; only loader implementation includes it
  - `src/combat/weapon-collision-debug.h` — weapon collider debug types
- `src/entities/player.h` no longer includes `animation-clip-types.h`, `avatar-cosmetic-types.h`, `chat-state.h`, `weapon-bounce-mode.h`, `avatar-rig.h`, `actor-body.h`, `actor-final-pose-state.h`, `vip-appearance.h`, `tinygltf/tiny_gltf.h`, or `<nlohmann/json.hpp>`.
- Cold/config/presentation state now uses forward declarations plus opaque value handles or immutable shared values: `PlayerChatState`, `PlayerWeaponCollisionDebug`, `PlayerFinalPoseState`, `PlayerBodyState`, `PlayerVipStateHandle`, shared immutable cosmetics vector, shared immutable `AvatarRig` with `avatarRig()`/`setAvatarRig()`/`clearAvatarRig()`, `vipAppearance()`/`vipStyleDetail()`.
- Mutable cold handles deep-copy on `Player` copy; cosmetics/rig are immutable shared values; hot state remains by value. No packet IDs, wire layouts, serialization, or gameplay formulas changed.
- `player-avatar-animations.h` and `player-animation-config.h` include the new animation-types/rig owner headers instead of `player.h`.
- `config/hot-reload/packet-ledger.json` line references regenerated; packet ledger remains `packets=89`.
- `config/header-fanout-allowlist.json` ratcheted to measured generation-1610 maxima for improved headers; no existing maxima were raised.

Measured compiler fan-out (durable claim; pinned snapshot of compiler depfiles):

Source: `post-graph.json` captured 2026-12-26T18:16:50Z from the generation-1610 object cache `build/game/objects/3f416bac0ae7226a`: 861 depfiles, 715 `src/` sources, 718 headers, 0 stale. Baseline: generation-1603 `baseline-graph.json` (815 depfiles, 715 sources). Working copies were at `C:\Users\guita\AppData\Local\Temp\opencode\player-fanout\{baseline-graph,post-graph}.json`; durable counts are also in the header-hygiene spec and changelog.

| Header | Before | After | Delta |
|---|---:|---:|---:|
| `src/avatar/avatar-cosmetic-types.h` | 245 | 41 | -204 |
| `src/gui/hud/chat-state.h` | 233 | 25 | -208 |
| `src/combat/weapon-bounce-mode.h` | 233 | 12 | -221 |
| `src/entities/avatar-rig.h` | 266 | 117 | -149 |
| `src/entities/animation-clip-types.h` | 235 | 36 | -199 |
| `src/vip/vip-appearance.h` | 270 | 157 | -113 |
| `src/entities/actor-body.h` | 258 | 92 | -166 |
| `src/physics/movement/actor-final-pose-state.h` | 233 | 98 | -135 |
| `src/entities/player.h` | 233 | 228 | -5 |
| `src/map/map-mesh-types.h` | 292 | 287 | -5 |
| `src/physics/physics-body-types.h` | 233 | 228 | -5 |
| `src/physics/collision-primitives.h` | 300 | 298 | -2 |
| `src/combat/weapon-runtime-types.h` | 235 | 231 | -4 |
| `src/physics/movement/movement-types.h` | 282 | 280 | -2 |
| `src/entities/player-animation-types.h` (new) | 0 | 34 | new |
| `src/combat/weapon-collision-debug.h` (new) | 0 | 9 | new |
| `src/entities/player-model-load.h` (new) | 0 | 1 | new |
| `src/entities/player-avatar-animations.h` | 28 | 28 | 0 |
| `src/entities/player-animation-config.h` | 4 | 4 | 0 |

**Measurement caveat — resolve before using counts for planning (observed, cause unknown):**

- The generation-1610 build artifact `current.json`/postmortem's own `header_fanout_top` reports different values from the post-graph table: `player.h` 219 (not 228), `collision-primitives.h` 286 (298), `map-mesh-types.h` 278 (287), `movement-types.h` 268 (280), `physics-body-types.h` 219 (228), `structured-log.h` 237 (244), `debug-log.h` 241 (248), `weapon-runtime-types.h` 221 (231), `vip-appearance.h` 209 (157!), `avatar-rig.h` 186 (117), `actor-body.h` 168 (92), `actor-final-pose-state.h` 164 (98), `avatar-cosmetic-types.h` 137 (41).
- `dependency_graph.py` default discovery now (during this handoff) also sees other cache generations in the shared checkout: 1546 depfiles, 785 sources, 746 headers, 23 stale sources and 72 allowlist growth violations. That is live shared-tree drift and **not** the generation-1610 baseline.
- Hypothesis to test: `dependency_graph.py` walks all `.d` files in the object cache and chooses newest per source, while the worker uses its manifest-selected object set/token normalization; duplicate `.d` files exist (861 depfiles vs 795 sources). Do not mix the two sets. The next agent should first produce one canonical pinned dependency report tied to a manifest revision and exact object map, then re-run the generation-1610 comparison.
- At the spec-recorded generation-1610 measurement, six pre-existing allowlist growth entries were left unraised: `pch.h` 697>629, `movement-types.h` 280>277, `structured-log.h` 244>243, `ui-system.h` 133>115, `terminal.h` 132>114, `game-state.h` 127>113. The current live tree has more due concurrent changes; do not “fix” them by raising maxima.

Verification evidence for generation 1610:

- Focused Python tests: 45 passed (`test_packet_registry_codegen`, `test_udp_transport_buffer`, `test_game_build_snapshot`, `test_header_rebuild_cost`, `test_dependency_graph_gate`).
- `python devscripts/packet_registry_codegen.py --check`: `ok packets=89`; generated `src/host/generated/packet-registry-v1.h` unchanged.
- `check-reference-coverage.py` and `check-control-coverage.py`: exit 0 (31/31 consumed in prior session report).
- Isolated runtime run **`20261226_181713`**:
  - Pinned EXE artifact `2026-12-26T03:38:38.587791Z` / build ID `2026-12-26T03:38:38.587791Z:5bba56f3d08bdf662ec2b2f77bbea14029adc1bac06bb20050c028f2d57cf7cc`
  - Server and client both emitted `game.host.probe.started` with generation 1610 and `game-g1610.dll`; server PID 28388 / client PID 29904 from the prior report; test run stopped through dev-loop.
  - Client `network.client.join.accepted`: player 1, map `atdm`, transport `ice`.
  - Client `network.client.snapshot.applied` (52 sampled rows; latest fields): `snapshots_received=6752`, `snapshots_missed=0`, `entity_count=10`, `remote_npcs=9`, `server_tick=3190`, `snapshot_interarrival_ms=1000`.
  - `agent.snapshot player-fanout-check` completed at tick 2567 (prior report).
  - Journals: `logs/2026-12-26/20261226_181713/server-01/events.jsonl`, `logs/2026-12-26/20261226_181713/client-01/events.jsonl`, run record `logs/2026-12-26/20261226_181713/run.json`.
  - Proof record `evidence-3595a8e41dc1` recorded on `issue-25f5d7eea1d8`.

Remaining uncertainties/limits from A:

- Exact canonical fan-out counts (above discrepancy) and current residual sets must be regenerated from a pinned source snapshot/object mapping.
- Generation 1610 was not a clean build: 122 compiled after earlier failed convergence attempts; the cache was validated for all 795 sources, but compile count reflects accumulated invalidation, not a cold rebuild. Failed attempts are recorded in the player-fanout issue (compile/type errors exposed by removed hub includes); final state compiles.
- Shared working tree is heavily dirty (unrelated C++/config/devscripts/docs changes). Preserve all unrelated edits and running processes. No commit/push was made.

### A2. Build latency evidence (including corrections to the earlier “one-TU” interpretation)

**Important correction from reading the artifact (`game-dll-20261226T031616359001Z-785185.json`):**

The changed path in that attempt was `src/host/vr-openxr.cpp`, whose manifest owner is **`resident`**, not a game-owned TU. The whole-game worker compiled only the generated `module-identity-provider.cpp` (1.180 s) plus fixed setup; `vr-openxr.cpp` was not compiled by the DLL worker. This is a **generation/fixed-overhead baseline**, useful for studying the ~24 s floor, but it is **not** a warm game `.cpp` edit baseline. Any future comparison must use a game-owned `.cpp`.

Attempt `785185` facts:

- Build: `game-dll-20261226T031616359001Z-785185`; generation **1595**; request `build-request-4037ec32b2db`; mode `debug`; flags `3f416bac0ae7226a`; toolchain `C:\important\msys64\mingw64\bin\g++.exe`; linker `lld`; jobs 10; object inputs 795 game objects + 6 extra vendor/identity objects = 801 total, 738,367,647 bytes object inputs (game objects 733,058,112 bytes), staged DLL 345,396,736 bytes.
- Artifact: `generation-1595/game-g1595.dll`; started 03:16:16.842Z; `ready_utc` 03:16:41.222Z; summary `total_seconds` 24.394; `worker_total_seconds` 10.595; `worker_metrics.total_seconds` 23.528.
- Resources: mean host CPU 63.01%, peak 80.3%, min available RAM 6978.6 MB; 24 one-second samples.

Request → attempt → completion (do not confuse wall intervals across processes; use the timeline):

| Boundary | Time / duration | Source |
|---|---:|---|
| Requested | 03:16:14.329Z | `request_lifecycle` |
| Requested → approved (`auto:peers_idle`) | 0.364 s | `postmortem.request_timing` |
| Approved → queued | 0.431 s | same |
| Queued → building | 1.301 s | same |
| Building → attempt started | 0.417 s | same |
| Seal → build started | 2.554 s | `end_to_end.seal_to_start_seconds` |
| Request created → terminal/published | 26.893 s | `request_timing` |
| Attempt started → `build.started` | 0.041 s | timestamps |
| `build.started` → worker launch marker | 12.717 s | `driver.subphase` elapsed 12,716.6 ms |
| Worker launch → driver-recorded first output (`[GAME BUILD]`) | 2.201 s | driver subphase |
| Worker total (reported) | 10.595 s | `worker_total_seconds` |
| `build.started` → `build.completed` | 24.276 s | JSONL |
| Attempt total (`total_seconds`) | 24.394 s | summary |
| Publish readiness (`ready_utc` after build start) | 24.339 s | timestamps |

Worker phase measurements (`phase_durations_ms` / subphases; intervals can overlap and are not additive with driver first-output time):

| Phase / subphase | Measured | Notes |
|---|---:|---|
| `worker_input_validation` | 0.012 s | manifest read, source selection |
| `initial_source_coherence` | 0.088 s | source hash/stat coherence |
| `admission` | 0.002 s | warn-only gate |
| `toolchain_setup` | 1.459 s | includes `generation_and_cache_setup` 0.250 s; `dependency.rocketsim_static` 0.817 s; `dependency.rocketgpu_cpu` 0.291 s; `rl_physics_isolated` 0.024 s; `rl_rocketgpu_simulation` 0.010 s |
| `identity_and_cache` | 0.031 s | |
| `identity_provider_source_generation` | 0.009 s | generates `module-identity-provider.cpp` |
| `object_cache_scan` | 2.236 s phase (field `object_scan_seconds` 2.214) | prepass 0.895 s (index load 0.130 s, save 0.104 s, path/normalize/fanout 0.185 s, parse 0.090 s, other 0.386 s), unique stat prewarm 0.377 s, object freshness 0.924 s, changed-header priority 0.005 s |
| `vendor_compile` | 0.005 s | |
| `compile` | 1.981 s phase | generated identity provider subphase 1.402 s; `link.input_verify` 0.565 s is inside this phase; `compile_seconds` metric 1.407 s; actual compiled generated TU 1.180 s (the changed resident source was not compiled) |
| `link` | 3.858 s phase | response prep 0.013 s; LLD linker 3.830 s; 795+6 objects / 738 MB inputs; input verify 0.565 s is accounted under compile phase above |
| `coherence_validation` | 0.115 s | |
| `publish` | 0.467 s phase (field 0.378 s) | rename+hash 0.374 s, current metadata 0.006 s, generation metadata 0.006 s, external dep manifest 0.005 s, cache marker 0.013 s |
| Driver post-worker summary/output handling | ~0.66 s to `build.completed` (result output handler 0.535 s) | driver timeline; not a worker phase |

**Pre-worker 12.717 s reconciliation (important unmeasured/under-timed overhead):**

From `game-dll-...-785185.jsonl`, named stage wall intervals (stage.started → stage.completed / driver subphase) total about **8.488 s**. There are also **~4.229 s of gaps** outside those timed stages (including 1.473 s before `manifest_snapshot` starts and 0.28–0.42 s between successive stages). The reported `duration_ms` fields for several stages are shorter than their stage wall intervals because timing starts after `set_stage`/progress output work:

| Pre-worker item | Wall interval / reported | Notes |
|---|---:|---|
| `build.started` → manifest stage start | 1.473 s | unattributed by timed subphase; code here includes `_prune_logs`, `_prune_snapshots`, disk checks and initial progress/note writes |
| `manifest_snapshot` | 0.521 s wall / 0.264 s reported | 46 manifest progress rows |
| `manifest_validation` | 0.308 s wall / 0.010 s reported | includes manifest write/validation output |
| manifest diff + snapshot | ~0.440 s source snapshot (0.201 s reported) + 0.015 s diff | |
| snapshot prune | ~0.014 s | |
| `codegen:resident_state_codegen.py` | 0.475 s wall / 0.0 s reported (cache hit) | progress/stdout overhead visible in wall |
| `codegen:packet_registry_codegen.py` | 1.264 s | cache miss because revision changed |
| `network_regression:test_network_trace` | 3.302 s | unconditional test |
| `network_regression:test_packet_registry_codegen` | 1.757 s | unconditional test |
| context/progress writes (+ small driver steps) | ~0.370 s + misc | |
| module slot wait | 0.010 s | |
| Inter-stage gaps | ~2.75 s total (0.28–0.42 s each) | **hypothesis:** synchronous progress/state/event writes and output callback handling; not yet proven |

The ~4.2 s of gaps + ~0.8 s of stage wall vs reported-timer differences are **unaccounted by existing named clocks**. The first concrete investigation should instrument these boundaries rather than guessing at Python overhead.

**No-op reference (existing, not a full matched baseline):** `game-dll-20261226T033552214513Z-042d2e` (generation 1598, request ID not a coordinator request; approval/request times unknown): `no_op=true`, compiled 0, skipped 795, total **10.716 s**, worker total **1.464 s**, object scan 0.038 s, link/compile/publish 0. Unconditional network tests consumed 1.501 s + 2.255 s = 3.756 s. Pre-worker to worker launch was ~8.40 s. This proves the current no-op path does **not** meet the spec's 1 s worker-start no-op objective, and that fixed pre-worker work is the dominant issue.

**Game single-`.cpp` reference (existing, not matched):** `game-dll-20261226T035335122377Z-3d2f59` (generation 1603, request `build-request-c694627722f6`), changed `src/ragdoll/ragdoll-mode.cpp`: total **25.021 s**, seal→attempt start **9.312 s** (approval→queued alone 8.317 s), worker 15.562 s, `changed_source_preflight` **10.275 s** (source compile 10.055 s), compile phase 0.552 s (generated identity provider 0.234 s), object scan 1.263 s, link 1.536 s, publish 0.397 s; 2 compiled / 794 skipped. Request→terminal 34.246 s. This is a more realistic single-game-`.cpp` reference than 785185, but still needs a matched baseline series.

Activation/readiness:

- `785185` has **no runtime activation timestamp**; `ready_utc` is publication readiness, not `game.generation.activated`. Activation latency is unknown for this attempt and must be measured from runtime journals: publish/ready → ready watcher poll → `game.generation.swap_begin` → candidate load → `game.generation.activated` → first tick/snapshot → owner event.
- Owner path: `src/host/host-runtime.cpp::HostRuntime::startReadyWatcher` sleeps 25 ms and polls at most every 250 ms for `build/game/ready.json`; `HostRuntime::poll` performs quiesce/load/commit and emits `game.generation.*`; post-build verification is `devscripts/dev_loop/post_build_verify.py`.

---

## B. Build overhead investigation — starting map and required work

**Goal:** trace every boundary from save to verified running code, then make correctness-preserving, evidence-backed reductions. Do not claim any speedup until matched before/after attempts and pinned runtime evidence show it. Preserve shared root dev-loop authority, build notes, approval/queue rules, resource limits, source coherence, and existing validation for changes that require it.

### B1. Stage-by-stage ownership, triggers, reuse, and research questions

All paths below are observed starting points; verify current line numbers/function bodies in the checkout. “Estimate” values are opportunity ceilings from measured stages, **hypotheses** unless explicitly marked observed.

| Stage | Measured / observed baseline | Exact starting owners | Why it runs; invalidation inputs; existing cache/incremental mechanism | Required investigation / candidate (label hypothesis) and correctness floor |
|---|---|---|---|---|
| Save detection and batching | Not yet measured save→detection. Mode 3 default records `hot.build.plan`/pending batch; no auto compile unless mode allows. | `devscripts/dev-loop.py`: `DirectoryChangeNotifications`, `DevLoop.watch` (5351), `snapshot_inputs`, `changed_input_paths`, `classify_changed_paths`, `record_source_change` (5192), `queue_game_dll_request` (3889), `start_game_build_worker` (3990). Source watcher contracts in `dev-loop.md`/`hotreload.md`. | Windows `ReadDirectoryChangesW` path events with fallback full scans; `WATCH_FILES`/`WATCH_DIRECTORIES`/`WATCH_EXTENSIONS`; `source_generation` increments on every observed change; batch seals via explicit request or auto path. Inputs: file paths, mtime/size, module-owner exclusions. | Instrument first observed file change → watcher wake → `record_source_change` → request/seal. Check whether save→batch-seal delay is intentional human/agent batching policy versus overhead; measure with both auto and explicit seal. Preserve pending-batch semantics, path classification (`src/host` vs game), coalescing/supersession, and module-source exclusions. |
| Approval and queue | `785185`: seal→start 2.554 s (approval .364, ie queue/building .431+1.301+.417); `3d2f59`: seal→start 9.312 s with approval→queued **8.317 s**. Contention can make this dominate. | `devscripts/agent_coord.py`: `build_request` (6162), `build_policy` (6532), `build_approve` (6693), `build_auto_approve` (6761), build lifecycle (6311); `devscripts/dev-loop.py`: `queue_game_dll_request`, `start_game_build_worker`, `BuildResourceAdmission`, `acquire_build_slot` (`devscripts/build_scheduler.py`), `queue_game_dll_request`/module slot in `_run_game_build`; `AGENTS.md` gates 0 and build queue specs. | Durable request and approval policy; one active build; resource admission; module build slot; coordination DB/lifecycle events. Inputs: peer activity, edit leases, active build/run state, resource snapshot, request path/issue metadata. | Explain the 8.3 s approval→queued interval in `3d2f59` (observed) and 0.43+1.30 s queued/building intervals in `785185`; identify whether dev-loop main-loop cadence, resource admission, queue/state writes, or external wait. Explore event-driven immediate dispatch, not busy polling; preserve approval policy, single-flight, queue order, resource safety, and no duplicate builds. |
| Snapshot creation | `785185`: manifest snapshot wall .521 s, source snapshot wall .440 s; `042d2e` no-op: .544 s + .319 s wall; 1.47 s pre-manifest gap separate. | `devscripts/dev_loop/game_build.py::_run_game_build` (1486), `build_manifest`/`diff_manifests`/`validate` in `devscripts/source_manifest.py` (887/1095/1075), `_update_source_mirror` (208), `_create_source_snapshot` (315), `_create_junction_overlay_snapshot` (469), `_create_overlay_snapshot` (724), `_prune_*` (278/859/957), `_min_free_bytes`/`_disk_free_bytes` (257/976). | Runs on every whole-game attempt. Inputs: hashes/cache in `.dev/source-hash-cache.json`, source manifest, mirror delta, previous published snapshot; hash cache reuses unchanged stat entries; junction overlay reuses prior snapshot for <=256 path delta; full hardlink fallback. | Instrument pre-manifest 1.47 s and per-stage gaps first. Test overlapping non-dependent snapshot/housekeeping work with later gates/worker startup (only after snapshot revision is immutable). Verify immutable manifest/revision, coherence retry/fallback, disk-floor checks, snapshot retention/protection, and publication from exact snapshot. |
| Pre-build checks (disk, manifest validation, diff) | Validation reported .010 s; disk/prune gaps part of ~4.2 s unattributed pre-worker time. | `game_build.py::_run_game_build`; `_prune_logs`, `_prune_snapshots`, `_prune_generations`, `_min_free_bytes`, `_disk_free_bytes`; `validate`; `diff_manifests`; `set_driver_subphase`/`set_stage` and `_write_json` (50) / `_append_timing` (70); dev-loop `_record_game_build_output`/`save_state`/`record_runtime_event`. | Runs every attempt for safety/observation. Disk check and pruning before manifest; manifest validation; change diff; progress/timing/event writes throughout. | Add micro-timers/aggregate wall cost for each `set_stage`/`set_driver_subphase`/progress write/output callback; test whether the 0.28–0.42 s inter-stage gaps are progress/state serialization (hypothesis). Consider batching/async telemetry without losing bounded live status or audit events. Preserve disk floor, manifest validation, revision identity, failure attribution. |
| Packet/resident codegen checks | `785185`: packet registry **1.264 s** + resident cache-hit check wall .475 s (reported 0); no-op `042d2e`: both cache-hit 0 reported but stage wall ~.475 s total. | `game_build.py::_run_game_build` codegen loop (around 2084), `_codegen_validation_fingerprint` (105), `_CODEGEN_VALIDATION_FILES`; `devscripts/resident_state_codegen.py --check`; `devscripts/packet_registry_codegen.py --check`; generated `src/host/generated/packet-registry-v1.h`, `config/hot-reload/*ledger.json`. | Runs every attempt. Cache in `.dev/codegen-validation-cache.json`; resident keys local script/schema/ledger/output only; packet keys **complete source manifest revision** because script scans all source references, so every C++ edit misses. | Research splitting packet registry validation into a change-aware reference scan/content cache keyed by actual source inputs, tool version, generated bytes, and ledger; preserve full packet-ID/wire/generated-file verification for packet/schema/network changes and periodic audit. Test against codegen tests. Expected saving on non-network edits: ~1.26 s per attempt (high confidence if validation equivalence is proven; correctness risk if cache key under-approximates inputs). |
| Unconditional network regression tests | `785185`: 3.302 s + 1.757 s = **5.059 s**; no-op `042d2e`: 1.501 s + 2.255 s = **3.756 s**. Runs even for resident/non-network edit. | `game_build.py::_run_game_build` loop near lines 2115–2160; `_run_checked` (1317); `devscripts/quality/test_network_trace.py`; `devscripts/quality/test_packet_registry_codegen.py`. | Hard-coded unconditional per-attempt tests with comment: networking is shared runtime surface; prevents a path filter bypassing regressions. Inputs: whole network/schema/codegen/runtime/quality code and tests; no persistent result cache currently. | Measure and implement **safe content-addressed test-result caching and path/input-based selection**: key by tool/test source hashes plus complete transitive network/protocol/quality inputs (including generated files and shared headers), and always run full tests when network/schema/codegen inputs or test code change; preserve a periodic/full audit policy and clear invalidation. Also check whether tests can run in parallel with snapshot/codegen or overlap worker startup only if failure still blocks publish/activation. Expected ceiling ~5 s on non-network one-TU/generation builds (high confidence for test cost, medium for exact safe input set; must prove no missed network coupling). |
| Object/dependency scanning | `785185`: phase **2.236 s** (prepass .895, stat prewarm .377, freshness .924); `3d2f59`: 1.263 s; no-op: .039 s. 795 objects / 2527 unique stat targets / 1829 unique deps in 1610. | `devscripts/game_build_worker.py::build` (2254), `scan_entries` (3142), `dep_is_stale` (2106), `load_dependency_index` (1855), `cached_dependency_tokens` (1876), `parse_depfile` (1780), `dependency_relative` (1913), `cached_stat` (2000), `header_input_signature` (1795), `object_header_identity_matches` (1811), `cache_skipped_translation_unit` (397), `object_inputs_current` (2916), `source_only_preflight_eligible` (1458). | Runs on all source and mixed changes; source-only preflight may compile changed `.cpp` early then still scans full cache (as seen in 3d2f59). Inputs: manifest source hashes, object/dep paths, all transitive `.d` headers, PCH, compiler/flags identity, external deps. Existing: persistent `dependency-index.json`, per-object header identity, object-cache marker, source-only cache marker. | Instrument each cost inside scan; reconcile duplicate `.d`/canonical graph. Explore avoiding full 795-object freshness walk on proven single-source changes using validated reverse index, source hash/dep-index stamps, and lazy verification at link/publish; consider parallel stat/parse; verify header identity, missing/empty objects, source/header/PCH freshness, compiler/flags identity, and stale dependency correctness. Ceiling ~2.2 s per one-file edit; confidence medium-high for scan cost, medium for safety of partial scan. |
| Worker startup | Driver launch→first `[GAME BUILD]` output **2.201 s** (`785185`), 1.560 s (`3d2f59`), 1.582 s (no-op). First worker phase appears ~0.217 s after launch marker; most of interval is Python import/startup + `toolchain_setup` + initial checks. | `game_build.py::_run_game_build` subprocess launch via `_run_checked` (1317); `devscripts/game_build_worker.py::build` entry (2254), module-level imports/top code; `devscripts/build_toolchain.py` import at line 2255; early phases `worker_input_validation`/`initial_source_coherence`/`admission`. | Runs every actual worker start. Inputs: worker code/env, manifest/snapshot path, attempt context. No persistent warm worker process. | Break down process creation→Python init→threadpool/progress setup→first manifest read→toolchain import; consider overlapping worker startup with pre-worker snapshot/gates (only after immutable inputs exist), avoiding redundant initial full-source hashing when snapshot manifest already contains hashes, and a long-lived worker process **only if** lifecycle/safety is specified. Preserve fresh-process isolation and attempt identity. Ceiling ~1–2 s; confidence medium. |
| Toolchain discovery/setup | `toolchain_setup` **1.459 s** in 785185; .931 s in 3d2f59; .919 s no-op. Includes external dependency cache checks (`rocketsim` .817, `rocketgpu` .291, `rl_physics` .024, `rl_rocketgpu` .010) and generation/cache setup .250. | `game_build_worker.py` import from `build_toolchain.py`: `compiler`, `ccache`, `glfw_include`, `glfw_lib`, `runtime_path`, `run_tool`; `game_build_worker.py` lines 2502–2512 and 2868+; external dependency checks/subphases in worker; toolchain identity/flags at 1472/2630. | Runs every worker start even when compiler/libs are cached; inputs compiler presence/version, flags, include/lib paths, cache keys/hashes of external libs, build mode/PCH. | Measure each sub-call; cache stat/version/hash resolution for unchanged toolchain/external caches and avoid re-verifying heavy archives each generation; keep complete toolchain/flags/external freshness identity, compiler selection, and cache keys. Expected saving maybe 0.5–1 s (medium confidence; must prove no stale external/toolchain reuse). |
| Compilation | `785185`: only generated identity provider compiled (1.180 s); phase 1.981 s, metric 1.407 s. `3d2f59`: ragdoll-mode.cpp 10.055 s + identity provider 0.234 s; total compile work 10.289 s. Broad header builds compile many TUs (gen1610: 122 compiled / 284 s under contention). | `game_build_worker.py`: `compile_command` (2947), `compile_one` (2980), `compile_with_capacity` (3102), `run_compile_batch` (3063), `object_key` (1410), `flags_identity` (1472), `identity_provider_text` (1496), `write_identity_if_changed`, PCH flags around 2627–2636, `PCH_EXCLUDED_SOURCES`/`ineffective` lists; `build_toolchain.py`; `build.py` is forbidden to invoke directly. | Every build compiles generated `module-identity-provider.cpp` because generation/revision are embedded; flags mode `debug`; PCH `src/pch.h.gch`; object cache per `flags_identity`; optional ccache policy in `build-performance-budget.md`; source-only preflight compile wave. Inputs: changed source bytes, transitive header hashes, PCH, flags/toolchain, external deps. | Investigate: (a) eliminate or drastically cheapen the per-generation identity-provider compile while keeping runtime identity exact and standalone module ABI valid (e.g. precompiled/stable provider + host-supplied values only with a spec/ABI decision; do not break shared-state safety); (b) compile flags/profile experiment (`fast` `-Og -g0` vs `debug` `-Og -g1`) on matched editors/TUs with correctness/tick checks; (c) PCH/build command overhead; (d) header fan-out work in section C. Preserve identity source, object key correctness, PCH/flags cache keys, failure attribution, no interpretation of build success as runtime proof. |
| Monolithic DLL link | **3.858 s** phase / 3.830 s LLD (`785185`), 1.536 s (`3d2f59`), 5.410 s (`1610` under contention), earlier broad builds 2–22 s. 795 game objects + 6 extra = 801 link inputs, ~738 MB object bytes, 345 MB DLL. | `game_build_worker.py`: `verify_link_object_inputs` (1538), link section around 3928–4010, `_run_link_tool` (177), response `link.rsp`; `build_toolchain.py`; toolchain/paths/flags in `current.json`; `docs/specs/dev-loop/build-performance-budget.md` (“Link budget”), `hot-layer-latency-and-language.md`, `docs/architecture/live-development/module-migration-plan.md`, `hotreload.md`; `FOLDED_MODULE_SYMBOLS`/`IDENTITY_SOURCE_PATHS` in worker. | Every non-no-op publish relinks whole DLL. Inputs every object plus vendor libs/Manifold/GLFW/import libs; `-shared -fuse-ld=lld -o staging -Wl,-Map=... @link.rsp`. No incremental link in current command. Whole-game DLL is currently sole replaceable module load boundary. | **Dedicated link investigation required:** verify actual GCC/LLD version/capabilities; why all 795 objects are linked (list composition, identity/vendor objects); measure link sensitivity to object count, debug info/profile, section GC, response file, map generation, output hashing; research supported LLD/COFF incremental-link or split-module options and whether they are compatible with `HostRuntime`/`ModuleHost` DLL swap and ABI. Per budget spec, likely path is coarse native module boundaries (8–16 modules, not per-file) and fast profile, requiring spec/architecture approval; incremental linking feasibility with MinGW LLD is unverified and must not be assumed. Preserve generation identity, shared-state migration/rollback, and hot-reload proofs. Ceiling for monolithic one-TU link ~3.9 s; larger structural savings need a module-boundary design. |
| Publishing | `785185`: publish phase .467 s + driver result handling ~.66 s; `1610`: .523 s phase; ~345 MB DLL hashed. | `game_build_worker.py` publish section 4035–4245: `os.replace`, `sha256_file`, `current.json`, `generation.json`, external dep manifest, `write_cache_marker`; `game_build.py` after worker: `ready.json`, summary, `progress.json`, pruning, `dev_loop.result_output_handled`. | Runs every successful non-no-op build. Inputs artifact bytes, metadata, hashes, cache marker. | Measure hash cost (345 MB) versus metadata/telemetry; candidate overlap hash with metadata writes or reuse link-time hash only if artifact bytes immutable; avoid double hashing (worker + dev-loop? verify). Preserve atomic current/ready publication, immutable generation path, artifact hash identity, cache marker correctness, no partial publish on failure. Ceiling ~0.4–0.8 s; confidence high for measurement, medium for safe overlap. |
| Hot-reload activation and runtime readiness | **Unmeasured** in 785185. Spec expects publish+activate 1–2 s budget; ready watcher polls 25 ms sleep / 250 ms cadence; swap does quiesce/load/commit/rollback validation. | `src/host/host-runtime.cpp`: `HostRuntime::startReadyWatcher` (~1870), `HostRuntime::poll` (3182), `emitProbeEvent` `game.generation.*`, `GameModuleV1` loader/host ABI (`src/host/host-loader.h`, `src/game/`, `src/hot-reload/module-host.*`); `host-runtime.h` ready state; `devscripts/dev_loop/post_build_verify.py`, `hotswap.py`, `runtime(s).py`, `dev-loop.py` launch/control; `docs/specs/hotreload/hotreload.md`. | Only when a compatible live process polls `ready.json`; initial process launch/readiness separate. Inputs: ready manifest, generation/DLL, network/mode state, quiescence barrier, module ABI. | Instrument end-to-end: publish/ready write → watcher poll → swap_begin → candidate load → swap_end/activated → first_tick/first_snapshot → required owner event; measure process launch→ready for fresh runs separately. Check poll interval (250 ms worst-case), ready write timing, loader/validation cost, post-build verification does not delay activation unless required, and whether publish can atomically trigger earlier. Preserve quiescence, network suspend/resume, rollback/last-known-good, state continuity, and journal provenance. |
| Post-build verification / follow-up queue | Not on publish critical path? `start_post_build_verification` runs after drain success; queued edits handled by next batch. | `devscripts/dev-loop.py::drain_game_build_completions` (4221), `start_post_build_verification` (4379), `_run_post_build_verification` (4405); `post_build_verify.py`; `dev-loop.py` watch loop. | Verification runs asynchronously after success (thread) for live processes; pending batch waits for explicit seal/mode policy. | Verify whether verification or state writes contend with next save/build; measure queued follow-up acceptance. Preserve verification gates and snapshot publishing (`pending_after_generation`). |

### B2. Safe caching and change-based test selection rules

Use existing owners and evidence; do not create a second cache/report system:

- Reuse `source_manifest` content hashes, `.dev/source-hash-cache.json`, object `header_input_signature`/marker, `dependency-index.json`, `.dev/codegen-validation-cache.json`, external dependency cache keys, and `.dev/build-timings` observability.
- Every new cache key must include all transitive inputs that can change output: compiler/tool/test versions and flags, PCH, generated files/ledgers, source and header content hashes, include paths/defines, environment-affecting inputs, and explicit schema/version. Record hit/miss reasons in the attempt record (`R-BUILD-CACHE-EXPLAIN-01`).
- Preserve **full** validation for changes that actually require it: network/protocol/schema/codegen/tooling changes run network regressions and packet checks; header/shared changes invalidate affected objects and codegen as applicable; periodic/forced audits catch missed couplings; never silently skip a failing or invalidated check. Path filters need positive controls (change each transitive input or test a known coupling mutation).
- Prefer content-addressed results and exact dependency metadata over filename/path heuristics. Existing tests that cover snapshot/dependency/index/codegen behavior are in `test_game_build_snapshot.py`, `test_packet_registry_codegen.py`, `test_dependency_graph_gate.py`, `test_header_rebuild_cost.py`, `test_udp_transport_buffer.py`; extend those owners where appropriate.

### B3. Measurement and staging requirements for the next agent

Before proposing implementation, instrument/measure:

1. Save → watcher observation → batch record/seal detection (auto and explicit modes).
2. Seal → approval → queued → building → attempt start; reasons for any wait (resource/peer/queue/main-loop).
3. Pre-worker driver substeps, including every `set_stage`/`set_driver_subphase`/progress/state/event write and every unexplained gap; do not call gaps “Python overhead” without evidence.
4. Snapshot/manifest/mirror/subphase timings and bytes/hits; disk checks/prune.
5. Codegen check timing and cache key/hit evidence; network tests duration/selection.
6. Worker startup, Python import, toolchain setup, external dependency checks, object scan (parse/stat/dependency-check distributed), actual compiled TUs and compile wall, identity-provider compile, PCH decision, link inputs/bytes/link phases, publish/hash/metadata.
7. Runtime activation/readiness from journals and exact process identity; include first tick/snapshot/owner event.

Do not add a compiler invocation outside the root dev-loop; for any later build, obey `AGENTS.md` gate 0 (build note, approval request, root dev-loop, postmortem review) and delegate long build waits per gate 5b. Preserve unrelated edits/processes. Do not lower budgets or raise allowlist maxima.

---

## C. Remaining header fan-out — starting map and required trace

### C1. Pinned graph snapshot (generation 1610 post-graph)

These counts are affected **translation units** (not direct `#include` edges) from the `post-graph.json` 861-depfile snapshot. The exact canonical graph still needs reconciliation as noted in A1. Lexical direct include counts below are from scanning `src/**/*.h|*.cpp` at handoff time and are starting leads, not compiler proof.

| Header | Affected TUs | Lexical direct header includers | Main transitive paths / observed issue |
|---|---:|---:|---|
| `src/physics/collision-primitives.h` | 298 | 30 headers | `player.h` 228, `physics-body-types.h` 228, `collision-mesh-types.h` 164, `collision-aabb-tree.h` 142, `physics-collision.h` 100, weapon quick-hit/spyknife 90 each, `server.h` 72, `destructible-geometry.h` 54, `physical-entity.h` 51, `world.h` 140 via collision-mesh/aabb; types: `Capsule`, `CollisionTriangle`, `SweepHit`, `Contact`, `AABB`, `CollisionTriangleOBB`, `CollisionSmoothEdge/Vertex`. |
| `src/map/map-mesh-types.h` | 287 | 12 headers | `player.h` 228, `world.h` 140, `destructible-geometry.h` 54, `weapon-viewmodel.h` 31, `map_loader.h` 19, `map-loader-mesh.h` 11, `weapon-model-cache.h` 7, `streamed-world-layer.h` 7, `cosmetic-system.h` 6; defines `Vertex`, `Face`, `MapGLBObject`, `Mesh` (+ `Batch`). |
| `src/physics/physics-body-types.h` | 228 | 2 headers | Only lexical includers `player.h` (228 affected) and `physics-types.h` (0 active affected in post-graph). Defines `TransformNode`, `Force`, `Collider`, `SpringState`, `ProceduralPose`, `BodyPart`, `PhysicsBody`; includes `collision-primitives.h`. **All 228 dependents are inside Player's dependent set.** |
| `src/combat/weapon-runtime-types.h` | 231 | 8 headers | `player.h` 228, `weapon-system.h` 25, `weapon-runtime.h` 19, `weapon-audio.h` 17, `weapon-fire.h` 16, `revolver-system.h` 2, `weapon-manager.h` 1, `weapon-types.h` 0. Defines `WeaponRuntime`, `DamageContext`, `AudioEventType`, `WeaponFireBlockReason`, `ShotClaim`, `RevolverShotResult`. 228 of 231 overlap Player; only 1 outside Player∪World. |
| `src/physics/movement/movement-types.h` | 280 | 12 headers | `player.h` 228, `network/movement-validation.h` 130, `physics-collision.h` 100, `physics-collision-shared.h` 30, `community-match-client.h` 28, `match-roles.h` 19, `movement-step.h` 18, `npc-difficulty-config.h` 17, `movement-config.h` 15, `motion-policy.h` 13, `movement-conversion.h` 9, `physics-mini.h` 6. Movement contact types and config; 52 dependents outside Player alone (many via network/physics paths). |
| `src/entities/player.h` | 228 | 8 headers (`npc.h` 95 affected, `multiplayer-context.h` 89, `physics-collision-shared.h` 30, `death-system.h` 29, `ragdoll-mode.h` 20, `void-death.h` 12, `physics-freeze.h` 2, `player-model-load.h` 1) | Real Player API floor after phase 2; still includes four heavy headers: `weapon-runtime-types.h`, `physics-body-types.h`, `collision-primitives.h`, `map-mesh-types.h`, `movement-types.h`. |
| `src/world/world.h` | 140 | 7 headers | `world-gltf-loader.h` 14, `procedural-world-client.h` 6, `server-authored-rebuild.h` 3, `client-collision-world-view.h` 2, `world-loader.h` 2, `physics-collision-subgrid.h` 2, `world-mesh.h` 0. Owns `Block`, `Sphere`, `Chunk`, `CollisionSubGrid`, `Plane`, `SpawnPoint`, and `World` (render meshes, collision mesh/chunks/AABB trees, spawn points, authored objects, methods). |
| `src/network/schema/packet-common.h` | 141 | 15 headers | Included by all packet schemas; `packet-combat.h` 136, `packet-snapshot.h` 120, `packet-player.h` 119, `packet-physical.h` 91, `multiplayer-context.h` 89, `packet-chat.h` 75, `packet-avatar.h` 73, `server.h` 72, etc. Tiny POD enums/constants; likely unavoidable network vocabulary unless packet schema consumers are narrowed. |
| `src/network/schema/packet-header.h` | 139 | 13 headers | Same packet schema consumers; `PacketHeader` 20-byte packed wire struct and protocol constants. Editing it rebuilds ~139 TUs; wire layout cannot change. |
| `src/debug/debug-log.h` | 248 | 1 header (`replay-export.h` 34) | Tiny facade (enum, functions). 248 dependents mainly direct source includes; high edit-frequency/ubiquity floor unless declarations can be split/narrowed or edits batched. |
| `src/debug/structured-log.h` | 244 | 2 headers (`network-events.h` 6, `thread-name.h` 7) | Includes `<nlohmann/json.hpp>`, `<atomic>`, STL; macros/inline helpers expose `StructuredLogger::Entry` and JSON in header. High fanout and heavyweight transitive include; investigate facade/API split only if it preserves logging semantics and performance. |

Other useful post-graph counts: `collision-aabb-tree.h` 142; `collision-mesh-types.h` 164; `collision-owner-kind.h` 164; `chunk-size.h` 178; `map_common.h` 158; `weapon-definition.h` 161; `input-frame.h` 147; `pch.h` 697. `pch.h` is forced into most TUs and must stay third-party/system only.

### C2. Player geometry and residual fields — exact starting facts

`Player` currently embeds these geometry/cold fields **by value** (see `src/entities/player.h`):

- `Mesh renderMesh` (plus `modelLoaded`, `nodes` vector, `restLocalTransforms`, `bodyColliders`, `bodyParts`, `bodyPartMeshes`, `origin`, `movementCapsule`, `perfectPoseSkeleton`, `physicalBody`).
- `PerfectPoseSkeleton { std::vector<TransformNode> nodes; std::vector<glm::mat4> restLocalTransforms; }`.
- `PhysicalBodyPart { name, nodeIndex, Collider collider, ProceduralPose pose/perfectPose, SpringState x2, world/previous transforms, std::array<Mesh,3> layerMeshes, damage holes }`.
- `PhysicalBody { std::vector<PhysicalBodyPart> parts, extraParts; std::vector<Mesh> partMeshes, extraPartMeshes; }`.
- Weapon collision geometry: `std::vector<CollisionTriangle> weaponColliderMesh`, `weaponColliderMeshPath`, `previousWeaponModelTransform`, `Capsule weaponCollisionCapsule`, `std::vector<Capsule> weaponCollisionCapsules`, `Capsule prevWeaponCollisionCapsule`, transform/string fields (`weaponModelTransform`, `weaponLocalToArm`, `weaponCollisionWorld`, `weaponGripLocal`, `weaponMuzzleLocal`, `weaponRadiusLocal`, recoil/ADS state).
- `std::unordered_map<std::string, WeaponRuntime> weaponRuntimes`; `std::vector<glm::vec3> previousBodySamplePositions`.
- `PlayerGeometry`-like fields are also mirrored in `PendingPlayerModel` (`src/entities/player-model-load.h`: `nodes`, `restLocalTransforms`, `bodyColliders`, `bodyParts`, `bodyPartMeshes`, `perfectPose`, `physicalBodyData`, `renderMeshData`) which is already off `player.h` and only loaded by `player-loader.cpp`.
- Note naming: `Player::body` is a `PlayerBodyState` handle over `ActorBodyState` (part health/gore; `src/entities/actor-body.h`), **not** geometry. Do not conflate `body` with `physicalBody`.
- Coarse lexical field-access scan (not symbol-resolved; verify with compiler/usage tool): `physicalBody` appears in ~50 files/~259 field references; geometry-field aggregate (`physicalBody`, `perfectPoseSkeleton`, weapon collider mesh/capsule, `bodyPartMeshes`, `bodyColliders`, `bodyParts`, `renderMesh`) appears in ~65 `.cpp` files. Top files include `entities/player-loader.cpp`, `ragdoll/ragdoll-mode.cpp`, `render/render-player.cpp`, `entities/player.cpp`, `entities/player-animation.cpp`, `entities/player-render.cpp`, `physics/movement/actor-triangle-solver.cpp`, `actor-collision-mesh.cpp`, `physics-collision-body.cpp`, `physics-collision-glb-body.cpp`, `mapeditor/map-editor.cpp`, `avatar/avatar-atlas.cpp`, `combat/weapon-collision-config.cpp`, `weapon-fire-raycast.cpp`, `replay/...`, `network/server-*`, `engine/engine-tick-replay.cpp`, `avatar/avatar.cpp`, `debug/debug-visuals-*`. These geometry users will still need a complete geometry owner header; the win is removing the other ~160+ Player consumers from that header.

Sibling residual state in `player.h`:

- `MovementContactSet movementContacts` (32 contacts), `MovementContactHistory movementContactHistory` (64 contacts), `MovementAirDebug airDebug`, `MovementSprintState sprint`; `MovementState` conversion in `physics/movement/movement-conversion.cpp`. Coarse lexical use: `movementContacts` 7 files/27 refs; `movementContactHistory` 1/2; `airDebug` 4/45 (`movement-step.cpp` 39); `sprint` 8/22. `player.h` includes `movement-types.h`; 280 dependents, 228 overlap Player; outside paths include `network/movement-validation.h` 130, `physics/movement/physics-collision.h` 100.
- `weaponRuntimes` map: coarse lexical scan of `weaponRuntimes` finds ~26 files/~197 refs across Player and other actor/server owners (not symbol-resolved). These include `ServerPlayer::weaponRuntimes` (`ServerWeaponRuntime`) and `npc.body.weaponRuntimes` in `npc-spawn.cpp`/`npc.cpp`, which must be traced separately from `Player::weaponRuntimes`. Top Player-side users include `entities/player-animation.cpp`, `entities/player.cpp`, `combat/weapon-system.cpp`, `combat/weapon-runtime.cpp`, `network/multiplayer-interpolation.cpp`, `multiplayer-projectiles.cpp`, `server-attack.cpp`, `combat/melee-client.cpp`, `death-system.cpp`. 228 of 231 `weapon-runtime-types.h` dependents are Player dependents; only 1 outside Player∪World.
- `World` residual: `World` is referenced in ~159 cpp/~122 headers (lexical), 140 affected TUs via graph. `world.h` holds both render mesh/render metadata and collision identity/broadphase/AABB trees. Many consumers take `World&`/`World*` and only use specific fields or methods (procedural/network/server/editor/render/collision). Splitting needs an owner trace, not just forward declarations, because `World` members are accessed directly across files (`world.mesh`, `world.collisionMesh`, `world.collisionTree`, `world.collisionChunks`, `world.blocks`, spawn points, methods).

### C3. Candidate ownership directions to investigate (hypotheses; do not implement before trace/spec)

For each candidate, trace exact fields read/written and expected remaining TU set using a fresh pinned depfile baseline; predicted reductions below are approximate bounds from overlap sets, not promised results.

1. **Player geometry handle / existing model owner (largest Player opportunity).**
   - Candidate: move `PhysicalBody`, `PhysicalBodyPart`, `PerfectPoseSkeleton`, `Mesh` arrays, `TransformNode`/`Collider`/`BodyPart` sets, and model-specific state into a geometry/model-state owner (reuse/extend `PendingPlayerModel` or a new `PlayerGeometryState` in `entities/`), store behind an opaque value handle or shared immutable model data + per-actor mutable transforms. Keep `Player` public accessors/queries (`getCapsule`, `getOBB`, load/render/animation APIs) working through out-of-line definitions.
   - Observed overlap: `physics-body-types.h` 228/228 dependents are Player dependents; `map-mesh-types.h` 287 total, 228 via Player, 140 via World, 27 outside Player∪World; `collision-primitives.h` 298 total, 260 in Player∪World, 38 outside. Removing Player's includes can shrink `physics-body-types.h` toward the ~50–65 geometry-user TUs / geometry owner headers, `map-mesh-types.h` toward World/render/weapon/map owners, and `collision-primitives.h` toward actual physics/world/weapon owners. Remaining geometry users still need complete types: plan accessor/include shape and avoid hot-path indirection (physics uses `physicalBody` every tick).
   - Constraints to trace: deep copy/move semantics of `Player` (currently vectors copied by value; moving handle changes copy cost/ownership), hot-path pointer chase/cache locality in 60 Hz collision/animation/render, thread/background loader (`mPendingModel` worker thread writes), lifetime of cached model data (`clearPlayerModelCache`, shared upload cache), `sizeof`/layout/ABI-sensitive use (search for raw `sizeof(Player)`/memcpy/serialization; prior report found none), module hot-reload symbol/ABI, and test/runtime proof. Do not move hot fields without measuring hot path.
2. **Weapon runtime owner (next Player reduction).**
   - Candidate: move `weaponRuntimes` into a dedicated player weapon-state owner/header or opaque handle with accessors, similar to phase-2 handles, preserving deep-copy semantics and reference stability where callers take pointers (`WeaponRuntime*`, `const void*` seen in `weapon-system.cpp`). Check existing weapon owners (`combat/weapon-runtime.*`, `weapon-system.*`) before creating a new one.
   - Observed overlap: 231 dependents, 228 overlap Player, only 1 outside Player∪World; 26 files/~197 refs. Expected remaining set: weapon/player/network/NPC consumers that actually touch the map, not all Player consumers. Remaining owners may still need `weapon-runtime-types.h` via `ServerPlayer`/NPC body/weapon headers; trace separately. Constraints: hot per-tick lookups, hash map allocation/copy, iterator/pointer lifetimes, replication paths, no wire changes.
3. **Movement state split (Player + movement owner).**
   - Candidate: split neutral contact/history/air-debug/state/config vocabulary; move per-player transient contact/history/air/sprint fields behind an opaque movement-state handle owned by Player; keep hot position/velocity/jump/dash/ground fields by value. Reuse `physics/movement/movement-conversion.*` and movement-step owners.
   - Observed: `movement-types.h` 280 affected; 228 overlap Player, 52 outside Player (through `network/movement-validation.h` 130, `physics-collision.h` 100, etc.). Contact/history fields have few readers (~7 files), but wider movement headers include the full vocabulary; expected residual floor is those direct movement/network/physics consumers. Constraints: 60 Hz contact dedupe/history semantics, copy/reset lifecycle, input generation, config hot reload, network validation.
4. **World split (render vs collision vs spawn/editor).**
   - Candidate: separate `World` render mesh/metadata, collision mesh/chunk/broadphase fields, and spawn/editor metadata behind owned sub-objects or narrower interfaces; avoid making all 140 `World`-including TUs pay for `map-mesh-types.h`/`collision-mesh-types.h`/`collision-aabb-tree.h`. Trace member accesses (`world.mesh`, `collisionMesh`, `collisionTree`, blocks/spheres/chunks, spawn points, methods) and ownership/load lifecycle (`world-gltf-loader`, `world-loader`, `map-editor`, `procedural`, server/client). Check existing `HeadlessWorld` and `CollisionMeshCache` owners for reuse; preserve broadphase cache path/avoid per-query allocations and world hot reload.
5. **Physics primitive/vocabulary split.**
   - Candidate: split `collision-primitives.h` by value/use: hot POD geometry (`AABB`, `Capsule`, `CollisionTriangle`) vs cold/result structs with strings (`SweepHit`, `Contact`, debug/broadphase metadata); use forward declarations where only references/pointers occur and include at owners. Trace actual complete-type uses; do not assume moving declarations alone reduces fanout. Note `collision-aabb-tree.h` includes `collision-primitives.h` and reaches 142 TUs; `collision-mesh-types.h` 164; `physics-body-types.h` 228 via Player.
6. **Packet-common/header and logging floors.**
   - `packet-common.h`/`packet-header.h` are tiny wire vocabulary headers; edits are rarer and wire layouts/IDs cannot change. Determine consumers that need protocol values versus accidental includes; narrow packet-schema aggregation and split network-only constants only if source compatibility/wire checks remain. Do not change packet packing/enum types/layouts for fanout.
   - `debug-log.h`/`structured-log.h`: trace macro/API use. Candidate is to move nlohmann/Entry/inline implementation out of the widely included facade (opaque logger API/format helpers) while preserving logging output/performance and all call sites; `debug-log.h` is already tiny, so its 248 count is mostly unavoidable call-site demand unless domain logging wrappers replace universal usage. Treat logging-header changes as high risk/behavior-observability-sensitive; measure edit frequency × fanout. `structured-log.h` is currently 244 affected and includes JSON/STL, so separating its heavy implementation is worth a safe design, but not a blind include removal.
7. **Name/aggregation transparency: private implementation headers.**
   - For any new private implementation header, target 0–1 affected TUs (owner `.cpp` only) and never include it from any aggregate/interface header. For shared interface headers, expected residual sets are the true symbol readers; record them before/after with a pinned compiler depfile report and prove no remaining transitive path is hidden by aggregate headers (`world.h`, `player.h`, `npc.h`, `multiplayer-context.h`, `physics-types.h`, packet schemas, pch).
   - `dependency_graph.py --usage`/`--usage-json` helps find declaration mentions in direct include consumers, but lexical mention is not proof of complete-type need; use compiler depfiles and targeted builds.

### C4. Constraints and expected removals

- Never trade gameplay/network evidence for compile metrics: keep packet IDs/wire sizes/packing unchanged; no type duplication or parallel owners; no header moved into another header with the same by-value fanout; no `pch.h` project headers; no per-file DLL assumption.
- `Player` copy/move, lifetime, background loader, hot path, and serialization/ABI constraints must be traced per field before choosing handle/shared-immutable ownership. Shared immutable values must never be mutated through another Player copy.
- Trace remaining transitive includes after every proposed move (e.g., `world.h`, `player.h`, `npc.h`, `multiplayer-context.h`, `movement-config.h`, `network/movement-validation.h`, `physics-collision.h`) using a pinned graph built from the same manifest/object mapping.

---

## D. Issue quality, reuse, and research packet

The next agent must investigate and write the implementation-ready issue/spec before changing code.

- Primary issue updates:
  - Header ownership/fanout analysis/design: expand **`issue-25f5d7eea1d8`** (link `issue-196c3045b4cb`; do not create a duplicate).
  - Build-stage/latency/test-selection/link investigation: expand **`issue-136d4553ff92`** (cross-link `issue-7d3dcfd7433b`, `issue-8358938e06c8`, `issue-1bdac0adb9cf`, `issue-a1ae485b0002` as relevant; do not duplicate).
  - A cross-cutting proposal that changes both spec contracts should be split into the owning issue with explicit cross-links; do not open a third “instant builds” duplicate.
- Use the issue forum/findings contract:
  - Append structured findings with `agent-coord.py issue finding add <issue> --section ... --status observed|inferred|hypothesized|disproved|unknown|pass ... --data ...` for `current_code`, `hypothesis`, `alternative`, `event`, `test`, `implementation`, `related_issue`, `external_reference` as appropriate; then `issue research check`, `issue research complete`, and `issue brief --cold`.
  - Use `issue suggest`/`issue review` for debate; preserve original human text verbatim; avoid status-only chatter.
- Each expanded issue must contain:
  - reproducible baseline with pinned build IDs, generation IDs, flags, cache state, source sets, artifact/journal/JSONL paths, resource pressure, links and sample sizes;
  - exact source/symbol ownership (`file:line/function`, producers/consumers, copy/lifetime);
  - measured bottlenecks (including unexplained gaps labeled unknown);
  - alternatives and rejected options (why rejected);
  - ranked implementation tranches with exact files/functions, dependency ordering, predicted savings and confidence, risks/rollback;
  - falsifiable acceptance criteria, build and pinned runtime proof requirements, regression coverage;
  - remaining unknowns and one next discriminating research action per item.
  - Separate observed facts, hypotheses, architectural decisions; record decisions in the relevant spec Decision log per `spec-first.md` before implementation (especially module boundaries, build pipeline policy/gates, validation selection, and any ABI/ownership change). No design decision only in chat.

---

## E. Implementation boundaries for this handoff and next research

- This handoff session is research/documentation only: **do not edit C++ or build tooling or start a build merely to prepare research**. No compiler/build authority changes are proposed here.
- Next agent may inspect code/artifacts/specs/journal read-only, query coordination state, and (once this handoff is accepted) run the root dev-loop's permitted read-only/approved paths. Any build requires: build note (`build-note.py` with why/expected/risk/proof), durable build request (`agent-coord.py build request --auto ...`), then `dev-loop.py --request agent-build --build-request <id>` only when approved; never call compiler/build.py/worker directly, never start a second dev-loop, never set `MIMITA_BUILD_OVERRIDE`; read postmortem after every build and record friction/result.
- Preserve all unrelated working-tree edits and running processes; shared tree has concurrent changes. Use edit leases for shared files; record issue/decision changes append-only.
- Before implementing cross-owner or pipeline changes, update the owning spec (`header-hygiene.md`, `build-time-observability.md`, `build-performance-budget.md`, `hotreload.md`, etc.) and get owner agreement; keep packet/network contracts and runtime safety invariants.
- Long build waits: delegate observation to a background subagent or use event-driven wake; never poll/sleep in main agent per AGENTS.md 5b.

---

## F. Success criteria for eventual implementation (measurement contract)

Do not promise one-second builds without evidence. The specs' desired end state is <1 s accepted-request-to-ready for no-op/every C++ edit (aspirational; currently unproven), with interim warm one-leaf-under-10 s objective; segment by change class and report distributions (p50/p95, min/max, sample size), not just one success.

Measure and record these boundaries separately for every matched attempt (label observed/unknown; do not zero-fill unknowns):

1. Save → detection (and batch/seal boundary; specify auto vs explicit policy).
2. Detection/seal → build start (approval, queue, resource admission, module slot, dev-loop cadence).
3. Preflight (manifest/snapshot/diff/checks/codegen/network tests/disk/housekeeping; include unexplained gaps).
4. Worker startup and toolchain setup.
5. Dependency/object scan (parse/stat/dependency checks, cache invalidation reasons).
6. Actual compiled TUs (paths/count, cache hits, identity provider, headers/TUs; compile wall vs summed TU time).
7. Compile wall time and peak resource usage.
8. Link wall time, input count/bytes, output size/bytes.
9. Publish time (hash, metadata, atomic artifact visibility).
10. Activation (`ready` write → watcher poll → swap begin → candidate loaded → activated) and first tick/snapshot.
11. Save → verified running code / expected owner event in pinned journal.

Matched workload matrix to run with **root dev-loop** builds and isolated pinned runs (record build ID, generation ID, flags/config, cache state, source set, resource pressure, journal paths; repeat enough samples to separate fixed noise from queue/contention):

1. Small game-owned `.cpp` edit (e.g. a small leaf owner; do not use resident `vr-openxr.cpp` as a game TU).
2. Private implementation header edit (should affect owner TU only if genuinely private; verify 0–1 dependents).
3. Widely shared header edit (e.g. `player.h`/`world.h`/movement/packet/logging owned header; measure exact affected TUs and wall).
4. No-op build/request (must not compile/link/publish or increment generation; measure fixed overhead and activation if live).

For each optimization round, preregister the falsifiable hypothesis: one change, expected stage/delta, correctness checks that must remain (packet registry checks, codegen/tests, full network regressions for relevant inputs, source/header freshness, link input verification, snapshot coherence, hot-reload rollback, pinned join/snapshot/owner-event runtime proof), and before/after numbers on matched attempts. Keep build proof separate from runtime proof and human review.

---

## G. Decisions requiring human/owner input (only before implementation; none blocks this research)

No question blocks the next agent's investigation. Decisions that will require explicit owner/human agreement before implementation, because they change shared policy/architecture or ABI:

1. Changing validation policy for network regression tests/codegen checks (e.g. content-addressed cache/change-based selection versus unconditional per-attempt execution) — needs build owner review of cache inputs, audit policy, and failure behavior.
2. Changing official toolchain/build profile defaults (`fast` vs `debug`), PCH policy, compiler/linker mode, or adopting any new incremental/module-link mechanism — needs measured experiment, ABI/hot-reload compatibility proof, and owner approval.
3. Any coarse native-module split, persistent worker, or Player/World ownership/ABI/copy-semantics change that crosses subsystem owners — spec-first decision in `header-hygiene.md`/`build-performance-budget.md`/`hotreload.md` or a new approved spec, with rollback and runtime proof.
4. Changing packet wire layout/IDs or generated packet registry behavior — not authorized as a fanout optimization; would require separate protocol design and network proof.

---

## Ready-to-copy prompt for the next agent

```text
Work in C:\mimita-v9 on the current checked-out branch. Read AGENTS.md, docs/ROUTER.md, and docs/handoffs/2026-12-26-instant-cpp-feedback-handoff.md first.

Your goal: get as close as technically possible to instant C++ edit-to-running-game feedback, without breaking gameplay, packet/wire/ABI contracts, hot-reload safety, or build authority.

Start from the handoff evidence:
- Published generation 1610 (build game-dll-20261226T181013677916Z-bc19cf) has the Player hybrid-boundary results, measured fanout caveats, tests, and runtime proof 20261226_181713.
- The earlier one-TU attempt game-dll-20261226T031616359001Z-785185 actually changed resident src/host/vr-openxr.cpp and only compiled the generated module-identity-provider.cpp; treat it as a fixed-overhead baseline, not a game-TU compile baseline. Also use the no-op 042d2e and game-cpp 3d2f59 references in the handoff.
- Re-read the referenced timing JSONL/artifacts rather than trusting summary fields: identify the ~4.2 s pre-worker gap/unattributed intervals and the overlap/naming differences between phase durations and compile_seconds/link.input_verify.

Your investigation must:
1. Trace the complete path from save to new code running in the exact process: watcher/detection/batching -> approval -> queue/resource admission -> snapshot/manifest -> prebuild checks -> packet/resident codegen -> unconditional network regression tests -> worker startup/toolchain -> dependency scan -> compile (including generated identity provider/PCH) -> monolithic link -> publish -> hot-reload activation -> runtime readiness/first tick/first snapshot/owner event.
2. For every expensive stage, record exact owner file:function, why it runs, whether every change runs it, actual invalidation inputs, existing cache/incremental mechanism, whether it can be safely skipped/cached/moved/overlapped, expected time saved with confidence, and correctness checks that must remain. Investigate safe content-addressed caching and change-based test selection; preserve full validation when required and account for transitive inputs, tool versions, flags, generated files.
3. Investigate linking separately: why a one-TU change links ~795 objects/~733 MB; examine actual GCC/LLD toolchain support, incremental-link feasibility, object layout/module boundaries, and compatibility with the existing whole-game DLL hot-reload/ABI. Do not assume a flag or per-file DLL works. Keep spec budgets and hot-reload constraints in view.
4. Trace residual header fan-out from the actual compiler dependency graph, including Player, World, physics, weapon, movement, packet-common/header, debug-log/structured-log. Start with collision-primitives.h, map-mesh-types.h, physics-body-types.h, weapon-runtime-types.h, movement-types.h, player.h, world.h and the exact Player geometry fields (PhysicalBody, PhysicalBodyPart, PerfectPoseSkeleton, Mesh, TransformNode, Collider, BodyPart, weapon collider state). For each: embedded fields, readers/writers, reusable existing owners, proposed move/access path, copy/move/lifetime/hot-path/serialization/network/ABI implications, expected remaining TU sets, and unavoidable floors. Reconcile the generation-1610 graph-vs-worker fanout discrepancy and live shared-cache drift before using counts. Do not assume moving declarations reduces fanout; trace transitive includes.
5. Expand existing issues, not duplicates: issue-25f5d7eea1d8 for header ownership/fanout and issue-136d4553ff92 for build latency/stages (cross-link issue-196c3045b4cb, issue-7d3dcfd7433b, issue-8358938e06c8, issue-1bdac0adb9cf, issue-a1ae485b0002 as applicable). First produce an implementation-ready research/planning packet with reproducible baselines/artifacts, exact owners/symbols, measured bottlenecks (unknowns labeled unknown), alternatives/rejections, ranked implementation tranches with exact files/functions and dependencies, predicted savings/confidence, risks/rollback, falsifiable acceptance criteria, build/runtime proof requirements, and remaining research actions. Record architectural decisions in the relevant spec Decision log before implementation.
6. Measure baseline and future improvements with matched root-dev-loop workloads: small game .cpp edit, private header edit, widely shared header edit, and no-op. Report separately: save->detection, detection/seal->build start, preflight, worker startup, dependency scan, actual compiled TUs, compile wall, link, publish, activation, and save->verified running code. Record build/generation IDs, flags, cache state, source sets, resources, and pinned journal paths. Include the existing no-op and game-cpp reference attempts, but establish matched baselines before claiming anything.

Boundaries: this is research preparation first. Do not edit C++ or build tooling or start a build solely to write the issue. Later builds must use the root dev-loop only, with build notes, approved requests, postmortem review, and the build-wait delegation rule in AGENTS.md. Preserve all unrelated edits/running processes. Do not claim proposed improvements are achieved until matched build and runtime evidence exists.
```
