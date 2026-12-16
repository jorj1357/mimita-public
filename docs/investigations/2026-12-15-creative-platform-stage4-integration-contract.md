# Stage 4 creative platform integration contract (Agent 1 coordinator)

**Date:** 2026-12-15 (UTC)
**Coordinator:** `opencode-creative-platform-agent1` (Agent 1 of 4)
**Master issue:** `issue-7fa82d2dcce5`
**Shared source of truth:** `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`
(ledger), `docs/investigations/2026-12-15-creative-platform-investigation.md`,
`docs/specs/creator-tools/creative-platform-architecture.md`, Stage 3 findings,
and the parent/child issue threads. No product behavior claim is made by this
contract; it coordinates implementation and evidence.

## Assignments and file ownership

| Agent | Issue(s) | Primary owned files/areas | Do not edit without coordination |
|---|---|---|---|
| Agent 1 (`opencode-creative-platform-agent1`) | C14 `issue-f672e2f8db63` verification foundation; C15 `issue-9e9f2c635018` external reuse/licensing; integration coordinator | `devscripts/creative-verify.py` (new), `devscripts/quality/test_creative_*.py` (new), `docs/investigations/2026-12-15-creative-platform-*` verification/licensing docs, `docs/investigations/2026-12-15-creative-verification-*` reports, `docs/specs/creator-tools/creative-platform-licensing.md`, `docs/third-party-licenses.md`; ledger JSON updates and parent issue integration notes; coordination | Product C++/config/Lua source, other agents' issue implementation files, central packet schemas/headers without dialogue |
| Agent 2 (C01) | `issue-7c09f9f8bea1` creative kernel | New kernel project/operation/revision/history/journal/persistence/undo source/headers + wrappers/adapters around existing stores; its own issue/changelog files | `config/luau/capabilities.json`, `devscripts/luau-api-docs.py`, terminal registry (C02); replay capture files (C05); C14/C15 docs/tools; shared headers without coordination |
| Agent 3 (C02) | `issue-0e45626f7eda` capability registry | `config/luau/capabilities.json` schema/data, `devscripts/luau-api-docs.py`, registry/validation tooling, console `functions list/describe` + Lua metadata APIs/terminal registration; its issue/changelog | Kernel storage/schema (C01); replay capture (C05); C14/C15 files |
| Agent 4 (C05) | `issue-09ac398deea2` recording completeness | Replay scene/recorder/io/player/capture/engine capture hooks + ReplayFactory/Browser reuse; its issue/changelog | Kernel operation schema (C01); capabilities registry (C02); C14/C15 files |

**Shared-file protocol:** only root dev-loop may build; any native compiler-input
save requires `build-note.py` then `agent-coord.py build request --auto ...`
(and one shared build train/batch when possible; never start a second loop). If
two agents need the same shared header/registry/packet schema, send one bounded
message/issue note first, record ownership and interface, and avoid
overlapping edits. Preserve all unrelated dirty work already in the tree.

## Shared interfaces to freeze/align now

1. **Canonical event vocabulary/envelope (C01/C02/C05/C14):**
   - Use `StructuredLogger` canonical JSONL envelope; no parallel log.
   - C01 emits `creative.operation.*`, `creative.project.*` fields per ledger
     contract: `schema_version`, `operation_id`, `project_id`, `branch_id`,
     `principal_id`/author, `client_id`/`session_id`, `operation_type`,
     `base_revision`, `server_seq`, `revision`, `content_hash`, `reason_code`,
     `tick`, `accepted_at_utc/applied_at_utc/persisted_at_utc` etc. Include
     `operation_id`/`server_seq` correlation on domain events.
   - C02 implements `creative.capability.described/called/denied` and must not
     rename existing `luau.*`/`code_editor.*`/terminal events; `functions
     list/describe` output + metadata JSON should expose stable capability name,
     namespace, source, args/returns, defaults, permission, context, remote_safe,
     side effects, reversibility, persistent flag, events, examples.
   - C05 emits `replay.record.started/stopped` (with record_id/source_kind/
     ticks/schema_version/source_hash/categories_present/categories_unsupported),
     `replay.playback.started`, and preserves existing `replay.*`/scenario
     capture events; replay source immutable/stable recorded entity IDs.
   - C01/C02/C05 keep event payloads deterministic/serializable and bounded
     (aggregate high-rate progress; no unbounded per-tick events).
2. **Ledger/verification IDs:** implementation evidence must map to the
   agent's ledger capability IDs and master assertion/test/mutation/visible IDs
   (`A-*`/`T-*`/`M-*`/`V-*`/`P-*`). New events/fields not in the ledger must be
   reported to Agent 1 before/with implementation; Agent 1 updates the ledger/
   parent so there is no undocumented drift. Agents should append substantive
   evidence/corrections to their own issue thread and notify Agent 1.
3. **C14 verification harness (Agent 1):** `devscripts/creative-verify.py`
   extends/reuses existing `dev-loop.py` evaluator and `rl-regression.py`
   suites; subcommands will provide fixture matrix, mutation self-test,
   convergence verifier, creative event/performance report check, and Gate 1
   contract manifest validation. C01/C02/C05 should add reproducible scenario
   JSONs using existing dev-loop schema and pass fixture/state assertions; do
   not create a second log/runner/fixture framework. Agent 1 will accept
   contract/evidence reports from agents and validate them.
4. **Export/query hooks for verification (C01/C02/C05):** expose deterministic
   state/IDs/hashes in existing journal/CLI/API so tests can assert resulting
   state independently of success events (e.g., project canonical hash,
   revision, capability descriptors, replay capture manifest/summary). Keep
   JSON schema versioned and bounded; document in the owning issue/spec.
5. **C15 licensing gate (Agent 1):** no new external library is integrated
   without recorded license/notice check. Existing FFmpeg.exe subprocess/GPL
   obligations and LGPL dynamic library choices require explicit owner decision;
   GPL/incompatible code is not copied/linked into MIT source. Agent 1 will
   publish `docs/specs/creator-tools/creative-platform-licensing.md` and
   `docs/third-party-licenses.md`; C09/C08 library choices must wait C15 gate.
6. **Replay/replay-world/video schema contract (C05 consumers):** keep stable
   recorded entity IDs and capture categories in replay manifest/scene schema;
   document schema changes/compat with existing replay JSONs. C06/C07/C09 depend
   on C05; Agent 1 publishes when C05/C01/C02 complete.

## Current dependency/readiness state (Stage 3 graph)

- **Wave 0 ready now:** C14 (Agent 1), C15 (Agent 1), C01 (Agent 2), C02
  (Agent 3), C05 (Agent 4) — execute simultaneously.
- **Blocked until prerequisites done:** C03/C04 wait C01+C02; C10 waits
  C01+C02; C06 waits C01+C04+C05; C09 waits C01+C04+C15; C08 waits
  C01+C03+C04+C15; C11 waits C01+C10; C12 waits C01+C03+C11; C13 waits
  C10+C11; C07 waits C01,C03,C04,C05,C06,C08,C09.
- **Unlock rule:** when a prerequisite issue reports verified/published state,
  Agent 1 checks evidence/traceability, updates ledger status/evidence + parent
  issue readiness note, and publishes newly unlocked child issues with any
  interface contract updates. Do not claim Gate 1/Gate 2 or platform completion
  early; unit/fixture/source evidence and runtime/visible proof are separate.

## Build scheduling and integration verification

- Builds: only through root `devscripts/dev-loop.py`; queue `build-note.py`
  before each change's first compiler-input save, request build via
  `agent-coord.py build request --auto --kind integration ...`; coordinate
  combined C01/C02/C05 integration build train when changes are ready instead of
  redundant builds; use background watcher/handoff (never block main agent
  sleeping on a build). Read `game-generation.ready.postmortem` after each
  build and record cause/suggestion.
- Non-build verification now: Python unit/CLI tests in `devscripts/quality/`,
  evaluator fixture tests, suite comparator tests, license checker tests,
  synthetic convergence/perf/fault-matrix tests. Runtime/visible scenarios
  require an approved build/run and must record pinned build/generation/run ID
  and canonical journal paths.
- Integration evidence: each agent posts files changed, commands/results,
  events/assertions/mutations/prohibitions, remaining blockers, and dependency
  unlock requests on its issue; Agent 1 consolidates into ledger/parent and
  flags conflicts/gaps. No source/ABI/packet/registry changes outside owner
  boundaries without agreement.

## Stage 4 work state

_Update this section and the parent issue as work lands._

- 2026-12-15: Agent 1 claimed C14/C15; shared contract published; Wave 0 peers
  C01/C02/C05 notified and ownership/interface/build-train confirmations sent.
- 2026-12-15: Agent 1 implemented and tested C14 pure verification foundation:
  `devscripts/creative-verify.py` (56 fixtures/9 validation, 10 mutations+guard,
  10 convergence cases, 4 perf cases, 23 Gate1 scenarios/36 prompt steps, 14
  fault modes), `devscripts/dev-loop.py` duplicate assertion-id validation and
  cross-event numeric tolerance, `devscripts/rl-regression.py` generalized suite
  docs, `devscripts/quality/test_creative_verification.py` (17 tests passed;
  existing scenario contract 20 and rl-regression 15 tests passed), persisted
  `docs/investigations/2026-12-15-creative-verification-report.json`. Live
  creative suite/Gate1/fault/perf product runs remain pending C01/C02/C05/
  C07/product features.
- 2026-12-15: Agent 1 implemented and tested C15 licensing decision/notices:
  `docs/third-party-licenses.md`, `docs/specs/creator-tools/creative-platform-licensing.md`,
  `docs/investigations/2026-12-15-creative-platform-license-decisions.json`,
  `devscripts/check-third-party-licenses.py`,
  `devscripts/quality/test_creative_third_party_licenses.py` (13 tests passed),
  persisted license check report. No new external library integrated; owner
  gates remain for FFmpeg binary redistribution/LGPL dynamic/OpenFX trust/new
  libraries/codec matrix.
- 2026-12-15: Peer state: C01 Agent2, C02 Agent3, C05 Agent4 implementing in
  parallel; C01 queued build note; C02/C05 asked to queue note before compiler
  saves and hold separate requests for one combined C01+C02+C05 integration
  build train; no peer verified completion yet, no dependent issue unlocked yet.
  Agent 1 rejected stale vehicle build request `build-request-cc772aea3ca7`
  (superseded by newer active vehicle build); unrelated vehicle build active in
  root dev-loop (not Agent1 build).
- Evidence record: `docs/investigations/2026-12-15-creative-platform-stage4-agent1-evidence.md`.

## Wave 0 readiness and verification matrix (2026-12-16)

### Status vocabulary

- **Source implemented**: agent reports compiler inputs saved; files exist in shared tree.
- **Static evidence**: offline tests/preflight commands run and passed; does not prove
  compilation or runtime behavior.
- **Compiler success**: a root dev-loop game-DLL attempt compiled and published
  the shared tree generation containing the inputs; verified from
  `build/game/current.json` generation/status/changed_sources and
  `game-generation.ready.postmortem`.
- **Runtime verified**: pinned isolated run IDs/journals show required events,
  assertions, prohibited-event absence and visible behavior. No Gate 1/Gate 2
  claim follows from a single workstream.

### C01 creative kernel (`creative-kernel-agent2`, `issue-7c09f9f8bea1`)

- **Source implemented (frozen)**: `src/creative/creative-kernel.{h,cpp}`,
  `creative-lua.{h,cpp}`, `creative-commands.{h,cpp}`,
  `config/coverage/creative-operations.json`, wrappers in
  `src/replay/video-project-store.{h,cpp}`, `src/replay/replay-editor-commands.cpp`,
  `src/mapeditor/world-edit-commands.cpp`, `src/luau/luau-runtime.cpp`,
  `src/main-systems.cpp`; scenarios `creative_kernel_{console,lua,persist_write,persist_reopen}_v1.json`
  and fixture `docs/evidence/creative-kernel/c01_fixture_replay.json`.
- **Static evidence**: all four scenario JSONs pass dev-loop
  `_scenario_validate`; `check-json-contracts.py --changed` PASS;
  `packet_registry_codegen.py --check` PASS. Earlier attempt 701713 partially
  compiled `creative-kernel.cpp`, `creative-commands.cpp`, `creative-lua.cpp`
  before failing on then-unfixed `src/replay/replay-capture.cpp`; final wrapper
  edits and normalization fixes had not compiled before active build.
- **Required events in source**: `creative.operation.{requested,validated,authorized,rejected,accepted,applied,persisted,replicated,acknowledged,conflict,undone,redone}`,
  `creative.project.{created,opened,saved,restored,forked,migrated,queried}`,
  `creative.keyframe.{created,updated,deleted}`,
  `creative.render.{started,validated,completed}`, `creative.selftest.completed`,
  `creative.capability.denied` on authorization failure; checked fields on
  requested/validated/authorized/rejected/accepted/applied/persisted/undone/redone
  present (operation_id, server_seq, revisions, before/after hashes, tick,
  persisted_at_utc/durable, reason_code/stage).
- **Scenarios**: console (25 assertions), Lua (24), persist_write (2),
  persist_reopen (5). Positive lifecycle, keyframe/render/fork/migration/owner
  events asserted; prohibited duplicates/stale/unauthorized covered by
  `event_absent`/`event_count_at_most` assertions (e.g. one duplicate apply, no
  stale/unauthorized apply). In-engine `creative selftest` covers A-OP-01..06,
  A-CANON-03/04, A-DUR-01 torn-write, world/video handler pipelines and guarded
  mutation checks M-OP-01..04, M-UNDO-01, M-CANON-01/02.
- **Gaps**: compiler success/runtime pending; no standalone offline C++ kernel
  unit test run pre-build; shared A-VID/A-EXP/A-CANON-05/A-FX assertions remain
  owned by C04/C07/C09 workstreams; no fresh build-note attached to the active
  attempt (earlier notes consumed by failed preflight attempts).

### C02 capability registry (`creative-c02-agent3`, `issue-0e45626f7eda`)

- **Source implemented (frozen)**: `config/luau/capabilities.json` schema v2
  (73 entries), `config/luau/mimita-api.luau`, `devscripts/luau-api-docs.py`,
  `docs/specs/mods/luau-api-reference.md`, `src/luau/capability-registry.{h,cpp}`,
  `src/luau/luau-script-host.{h,cpp}`, `src/devtools/terminal.{h,cpp}`,
  `src/terminal/terminal-help-commands.cpp`,
  `devscripts/scenarios/capability_registry_v1.json`,
  `devscripts/quality/test_capability_registry.py`.
- **Static evidence**: `test_capability_registry.py` 11/11 PASS (offline
  schema/validator/binding/doc mutations incl duplicate name, missing owner/source,
  missing proof-event emitter, removed/renamed entry, removed binding, remote-safe
  leak, forbidden native namespace, stale doc); `luau-api-docs.py --check` 73
  entries valid; scenario passes `_scenario_validate`; preflight green.
- **Required events in source**: `creative.capability.described` (per-entry and
  bounded list summary; metadata digest, permission, context, remote_safe,
  registry_version, requester_principal), `creative.capability.called` (capability,
  principal, context, args_digest, result, duration_ms, tick, call_id),
  `creative.capability.denied` (capability, principal, context, reason_code,
  required_capability, args_digest), `luau.api.call` (bounded 1 Hz sampler +
  immediate first sample) and `luau.api.denied`.
- **Scenarios/regression/mutations**: `capability_registry_v1` has 29 assertions
  (metadata fields/source/reversibility/persistent, list filter, validator pass,
  remote-safe visible/hidden, Lua list/describe/call called events, denied events,
  no part spawn/no crash). T-REG-01/02 and M-REG-01/02 equivalents covered by
  offline test suite + runtime scenario; runtime execution pending compiler success.
- **Gaps**: compiler success/runtime pending; no fresh build-note attached to the
  active attempt (note 1799f5a7e9f2 consumed by earlier failed attempt).

### C05 replay capture (`opencode-creative-platform-agent4`, `issue-09ac398deea2`)

- **Source implemented (frozen pending review)**: `src/replay/replay-capture.{h,cpp}`,
  `replay-recording-commands.cpp`, recorder/io/player/converter/export hooks,
  `src/terminal/replay-commands.cpp`, `engine-tick-replay.cpp`,
  `weapon-rocket-launcher.cpp`, `dynamic-light.h`,
  `worldproject-sha256.{h,cpp}`, `config/source-owners.json` minimal classification;
  scenarios `replay_recording_{completeness,mutations,vehicle}_v1.json`;
  helper `devscripts/quality/test_replay_capture.py`; spec `docs/specs/replay/replay.md`.
- **Static evidence**: three scenarios pass `_scenario_validate`;
  `test_replay_capture.py self-test` PASS (SHA-256 offline stream helper);
  previous attempt 701713 compile failure at `replay-capture.cpp:1898`
  (`*state = RecorderState{}` deleted move-assign with mutex) fixed by
  `state->resetSession()` in current source; 817/818/819 failed preflight only
  (stale packet ledger, then manifest ownership); active build compiles fixed source.
- **Required events in source**: all 13 documented replay events emitted in
  `replay-capture.cpp` with required fields: record started/stopped/checkpoint,
  playback.started, export started/progressed/completed/failed/validated,
  source.rejected, verify.completed/failed, inspect.sampled. `verifyStreamDetailed`
  compares live checkpoints with reconstructed state and hashes/tick continuity.
- **Scenarios/mutations**: happy completeness scenario asserts started/stopped/
  checkpoint/verify.completed/inspect.sampled + absent verify.failed/source.rejected/
  export.failed; vehicle scenario asserts same for Vehicle Arena; mutation scenario
  asserts 4 verify failures + 4 source rejections and absent verify.completed.
  `prepare-mutations` creates hash flip/category omission/actor-ID rehash mutations.
- **Gaps to close after active build (do not edit compiler inputs during build)**:
  scenarios do not yet assert `replay.playback.started`/`replay.export.*` lifecycle
  or field-level stopped/verify values (`source_hash`, `categories_unsupported`,
  `checkpoints_checked>=1`, `total_ticks`); `inspectPath` currently sets
  `tick_verified:true` without a checkpoint comparison at that tick (verification
  path does compare; derive/rename honestly or compare expected checkpoint);
  mutation preparation requires a real recording before runtime; A-REC-05 export
  rejection on mutated source not directly asserted; runtime proof pending.

### Build train state (2026-12-16 ~00:32 UTC)

- Request `build-request-3eb2d2ebd130` (agent4, `issue-09ac398deea2`) is the
  active whole-game build, auto-approved, building revision
  `c5268d96e0ca225ddbbc33209df5c18581106ea33f14cfb8cb03d059357eb3b8` from the
  full shared tree (includes C01+C02+C05 source changes despite C05-oriented
  request paths). Source ownership blocker
  `devscripts/quality/vehicle_control_arbiter_test.cpp` was resolved by a minimal
  `tool` rule for `devscripts/**/*.cpp` in `config/source-owners.json` (Agent4,
  notifying vehicle agent; vehicle agent may refine to `test`).
- Stale requests 817/818/819 failed preflight (stale packet ledger, then manifest
  ownership); request 8321f215a120 (C01 combined) was rejected by Agent1 as
  superseded by the active build; C05's prior 71b/0421/a3e requests failed
  preflight. No second build may start while active.
- Note: pending build-note folder was empty at build start; earlier notes were
  consumed by failed preflight attempts. Compiler/runtime evidence from this
  attempt remains valid for behavior proof, but the missing attached notes are a
  process gap; queue fresh notes for any follow-up build before edits.

### Runtime verification log (pinned generations, serialized)

- **2026-12-16 01:11Z — generation 1304 published** (`build-request-d4421570c000`,
  attempt `game-dll-20261216T004823316459Z-b08bd7`, revision
  `9dc1804f...`, 761 sources, 110 compiled). Compiler success for C01
  creative-kernel/commands, C02 luau-script-host, C05 replay-capture/recording
  commands; verification report: 1373s total (compile 1324.9s, queue_wait max
  1309s, host CPU 100%, min free RAM 534MB, 110 compiled due vehicle-system.h
  25 fanout + resource contention). Recorded to C14/parent/build-friction.
- **C02 gen1304**: run `20261216_011213` FAIL 31/33 (scenario expected
  remote_safe false mismatch + 3 part-spawn side effects from demo script);
  run `20261216_011331` INCONCLUSIVE (pin_project command delivery timeout
  under overlap); run `20261216_011520` PASS 33/33 asserted functions
  validate/describe/list/call/remote/remote_call and Lua host behavior.
  Observed 1238 `creative.capability.called` events in 45s from per-tick
  `world.get_time`; C02 added bounded Lua called-event aggregation (first call
  immediate then ≤1Hz with calls count), fixed in generation 1305.
- **C05 gen1304**: run `20261216_011159` INCONCLUSIVE. Recording started via
  `record_start gameplay` (196s? client process) and produced a 193MB
  `replays/recordings/20261216_011221-rpl-20261216_011221-5232-1.replaylog.jsonl`,
  but no `replay.record.*/verify.*/inspect.*` events appeared in the client
  journal because game-DLL `StructuredLogger::writeEventChecked` is bridged to
  host `writeEvent` which filters `StructuredCategory::Replay`; default
  `config/debuglogger.json` sets replay level `off`. `replay.verify_latest`
  held the main thread and triggered stall watchdog (>15s) and the scenario
  command timed out without `terminal.command.completed`. C05 fixed event
  category to General/Important (canonical event names unchanged), batched
  flushes, captions/voice_chat coverage; gen1305 includes fix. Run
  `20261216_012239` BLOCKED at run_start (host contention), run `20261216_012802`
  INCONCLUSIVE (test client died mid-run when new build/restarted main run),
  confirming runtime runs must be serialized and never overlap a build.
- **C01 gen1304**: runs `20261216_011525` and `011634` BLOCKED at run_start
  (client did not observe active mode under host contention); run
  `20261216_011806` FAIL 23/25 on `creative_kernel_console_v1`: the entire
  23-assertion operation pipeline passed (create/import/set/keyframe/render/
  delete/fork/stale reject/duplicate reject/unauthorized reject/owner events/
  migrate), but `A-SELFTEST-PASSED`/`A-SELFTEST-MUTATIONS` failed because
  selftest read events.jsonl before flush / mutation detector fault-flag
  propagation. C01 fixed selftest shared-read/flags; generation 1306 includes it.
- **2026-12-16 01:20Z — generation 1305 published** (`build-request-cd5a4b514487`,
  attempt `661c00`, changed `src/luau/luau-script-host.cpp` and
  `src/replay/replay-capture.cpp`, compile 66.7s/link 4.8s); gen1306 published
  01:29Z (`build-request-58f9b7065b99`, attempt `ce06a5`, C01 creative-kernel.cpp
  230s compile + vehicle observation change, total 434s). No build may run while
  serialized runtime proof runs are active.
- Runtime serialization rule announced: one isolated run at a time in order
  C01 console → C01 lua → C01 persist_write → C01 persist_reopen → C02
  capability_registry_v1 → C05 completeness → C05 vehicle → mutations; no
  overlapping build.
- **Shared game-DLL logger bridge finding**: `StructuredLogger::eventsPath()`
  in the game-DLL bridge is the inline header implementation and returns an
  empty `mEventsPath` (bridge does not initialize host logger state). C01
  selftest's A-EVT-01 reader got `lines=0`; fix uses `MIMITA_EVENTS_FILE` env
  fallback (generation 1307). C05 `loadCheckpoints()` in replay-capture.cpp has
  the same empty-path assumption and therefore reads no checkpoints until
  fixed with the same fallback; verification/mutation proof must include
  checkpoint comparison once fixed (follow-up build after runtime handoff).
- **C01 gen1306 run `20261216_013036`** (console): 24/25 assertions PASS; full
  operation pipeline PASS; selftest mutations_detected=7; only
  `A-SELFTEST-PASSED` failed because A-EVT-01 lifecycle-order/prohibited-rejected
  read `lines=0` from empty eventsPath. Fix in generation 1307.
- **C02 gen1305 run `20261216_013200`**: INCONCLUSIVE at `create_demo_project`
  (`luau_demo` isolated command delivery timeout) because run was pinned to
  gen1305 and overlapped C01's run 013036; no feature result. Serialized rerun
  on latest generation (1307) required; earlier gen1304 run 011520 PASS 33/33
  remains valid pre-bounded-fix evidence.
- **C05 gen1305 run `20261216_012802`**: INCONCLUSIVE at cycle_09_shoot
  (`test client client-01 is not alive`) because dev-loop published/restarted
  generation mid-run; proves runs must not overlap builds.
- Build acd7f1ffed62 (C01 eventsPath fallback, attempt `bd7766`, generation
  1307) failed on unrelated vehicle `model-runtime.cpp` ONNX include (snapshot
  omits repo `third_party/`); resolved by placing ONNX headers under
  `include/third_party/onnxruntime/include` and fixing include path. Combined
  unblock build `build-request-cff744178bbd` (C01 eventsPath fallback, C05
  checkpoint MIMITA_EVENTS_FILE fallback/General replay events, Agent1
  whole-game-entry queue-reader patch, ONNX include fix) published generation
  1309 (attempt `game-dll-20261216T014548291500Z-c69827`, 91s, compiled
  model-runtime/whole-game-entry/replay-capture; creative-kernel cache from
  prior successful compile).
- **Open runtime harness blocker (gen1309)**: isolated scenario command queue
  still intermittently stops delivering appended lines after first 1-3 commands
  (run `20261216_014840` delivered only 2/3 commands; line present in
  `.dev/agent-command-...jsonl`); Agent1 replaced stat-cache polling with
  25ms continuous offset reads in `src/engine/whole-game-entry.cpp` but failure
  reproduced. Runtime proofs (C01 console 25/25, C01 lua/persist, C02 bounded
  called, C05 replay/verify/mutations) remain pending harness fix; no runtime
  verification or Gate1/Gate2 claim.

### Unlock plan (shortest path to first replay-to-music editing slice)

- Dependency readiness for C03/C04/C10 requires C01+C02. Once the active build
  compiles/publishes C01+C02 inputs (compiler success), unlock and distribute:
  - C03 (`issue-85403918c14e`, Lua-native app layer) -> Agent 3 (`creative-c02-agent3`);
  - C04 (`issue-bb26b5394484`, shared property/keyframe/time infrastructure) -> Agent 2 (`creative-kernel-agent2`);
  - C10 (`issue-e60d14559ef0`, local-first server modes/assets) -> Agent 4 (`opencode-creative-platform-agent4`) after C05 runtime handoff or Agent 1 if Agent4 remains on C05; coordinate `worldproject-sha256`/`world-project-store` ownership.
- Do not wait for the entire Wave 0 runtime proof set: C03/C04/C10 unlock on
  C01+C02 compiler/source readiness; C06 unlocks on C04+C05; C08 on C03+C04+C15;
  C09 on C04+C15; C07 on C03+C04+C05+C06+C08+C09. C11 waits C10; C13 waits
  C10+C11; C12 waits C03+C11.
- Runtime verification (pinned generation/run IDs + journal evidence) remains
  required before marking any workstream verified; compiler success is not
  runtime proof and neither is Gate 1/Gate 2.

### Command-queue investigation and first-slice owner decisions (2026-12-16)

- **Scientific investigation:** See
  `docs/investigations/2026-12-16-agent-command-queue-investigation.md`.
  Existing journal evidence isolates the observed failure between
  command-flushed (queue file/request event present) and terminal delivery:
  missing/late `dev-loop.command.delivered`/`terminal.command.received` events
  (runs 011331, 013200 16s late, 013708 3/4, 014840 2/3, 015034 12.6s gap).
  Independent C++ harness target `agent_command_queue_reader`
  (`devscripts/quality/agent_command_queue_reader_test.cpp`, run via
  `module_verify.py`, no game build) traces all nine causal stages per unique
  correlation ID and passes 1/10/100/1000 sequential commands, partial writes,
  delayed writes, concurrent activity, repeated runs, restart+file replacement,
  and a mutation case (dropped command detected at
  `reader_observed/terminal_received`). Production correction in
  `src/engine/whole-game-entry.cpp` uses byte reads/complete-LF consumption and
  emits `dev-loop.command.reader-observed` plus rate-limited open/stat failure
  diagnostics; build note `3fe096219557` attached to active shared build
  `9fdabc81db16`/attempt `3d2fce`.
- **Owner decisions for first slice (2026-12-16):** use WAV initially; defer
  MP3 encoding if necessary; permit explicitly documented unsupported replay
  categories with tracked requirements; no new GPL-linked/copied dependencies;
  existing FFmpeg allowed for local development with redistribution compliance
  unresolved; defer optional external dependencies unless they demonstrably
  shorten critical path.

### Owner decisions that genuinely block implementation (options)

1. **C15-GATE-FFMPEG-BINARY-REDISTRIBUTION** — `tools/ffmpeg.exe` is a local
   GPL-enabled binary (`--enable-gpl --enable-libx264 --enable-static`) currently
   shipped and invoked only as an external subprocess by replay export/predecode.
   This does not block local compilation or the internal first slice, but it
   blocks any distribution/redistribution compliance claim and therefore full
   C07/C09 export acceptance.
   - Option A (recommended smallest local-first): keep `tools/ffmpeg.exe` as a
     separate external subprocess and satisfy GPL source/notice obligations on
     redistribution (publish exact corresponding source/build script/license for
     the binary and include written offer/notice); no linking into `mimita.exe`.
   - Option B: replace the default export/transcode path with a permissively
     licensed or OS-provided encoder (e.g. Media Foundation fallback) and make
     FFmpeg optional/tooling-only.
   - Option C: require source-built LGPL-only FFmpeg with dynamic libraries and
     explicit `C15-GATE-LGPL-DYNAMIC` approval; more build/packaging work.
   - Blocked until owner chooses: redistribution compliance statement and final
     export default; internal implementation can proceed with Option A-compatible
     external-subprocess path.
2. **MP3 encoder choice for C08** — current native/miniaudio path handles WAV;
   no MP3 encoder is approved/integrated. WAV export and the replay-to-music
   editing slice can proceed without MP3, but the C08 acceptance "approved MP3"
   needs a decision.
   - Option A: defer MP3 export; ship WAV first and mark MP3 acceptance exempt
     with owner reason.
   - Option B: use the existing external `tools/ffmpeg.exe` subprocess for MP3
     encoding under the same redistribution gate as decision 1 (no library
     linking; requires FFmpeg build with an MP3 encoder).
   - Option C: approve a specific LGPL/compatible MP3 encoder under
     `C15-GATE-LGPL-DYNAMIC`/new-library notice review; requires packaging and
     license-notice work. No GPL copy/link is acceptable under the MIT project.
3. **C05 unsupported presentation categories (non-blocking first slice)** —
   full skeletal rig/skinning beyond existing 6-part rig, continuous voice-chat
   capture, caption/layout geometry and full ragdoll joint physics are explicitly
   recorded unsupported with reconstruction plans. No owner decision is needed
   to accept C05 first slice if unsupported categories remain explicit in every
   summary; owner must decide later whether any of these become mandatory before
   Gate 1/target acceptance (options: accept explicit unsupported lists for the
   first slice, or schedule owner-backed follow-up capabilities).
4. **Optional later integrations (not blocking)** — OpenFX plugin trust
   (`C15-GATE-OPENFX-TRUST`), LGPL dynamic FFmpeg/MLT (`C15-GATE-LGPL-DYNAMIC`),
   OTIO interchange, ImGui, Syncthing/Yjs/Automerge, and branch compare/merge
   are deferred optional decisions; current shortest path does not require them.
   Default is continue internal owners and revisit when a concrete feature asks.

No other owner decision currently blocks C03/C04/C06/C08/C09/C10 internal
implementation on the shortest replay-to-music video editing path.

## Gen1312 runtime evidence and corrected queue-reader root cause (2026-12-16 02:33-03:18Z)

All runs below were pinned to generation 1312 (`game-g1312.dll` sha256
`5cdc880c6078e4cad10cb46469bd81cc73587ae28826d331f588e56e70cb2b02`),
serialized one at a time.

- **C01 console run `20261216_023303`** (gen1312): command queue delivered all
  32 commands promptly (new `reader-observed`→`delivered` stage evidence).
  Result 21/25 assertions; schema/pipeline assertions passed, but
  `creative selftest` threw `json.exception.type_error.306` because selftest
  journal scan used `fields.value("operation_id", std::string())` on canonical
  RPG events with numeric `operation_id` (1/2). Owner fixed with `stringField`
  helper; build note `6f0fc735ccbd`; snapshot in combined build 32fbf5 includes
  fix. Selftest runtime proof pending generation 1314.
- **C02 `capability_registry_v1` run `20261216_023435`** (gen1312): **PASS
  33/33**, execution_complete true. Required events present
  (described/called/denied/luau.api.call/denied), remote-safe filtering and
  no-part-spawned/no-crash assertions pass. **Bounded aggregation proven**
  from server-01 journal: 30 `creative.capability.called` events cover 561
  calls; 9 are `aggregated:true` with `calls:60` (world.get_time 542 calls in
  11 events); `luau.api.call` 31 events/561 calls; no per-tick flood.
  Evidence: `docs/evidence/creative-kernel/c02-bounded-calling-evidence-20261216_023435.json`.
  Owner also separately verified duplicate run `20261216_023508` PASS 33/33.
- **C05 completeness run `20261216_023744`** (gen1312): all 39 steps executed,
  execution_complete true, recording 16,645,603 bytes / 4,762 ticks / 9
  checkpoints, 26/40 assertions passed. Harness delivered all 30
  commands promptly; inspect checkpoint verified; verify hash matched and
  took 2.27s with bounded_read, but verification failed first at
  `category_missing:captions`. Root cause isolated in
  `src/replay/replay-capture.cpp coverageObject`: the captions/voice_chat
  branch executed `continue` before `out[category] = std::move(entry)`, so
  those entries never entered footer coverage; verify then rejected required
  category missing. Owner fixed assignment before continue, added regression
  self-test (PASS `sha256+coverage_unsupported_matrix`), build note
  `7bab8d228e12`; fix in combined build 32fbf5 snapshot.
- **C05 vehicle run `20261216_024309`** (gen1312): INCONCLUSIVE at first
  command `record_start gameplay` with isolated command delivery timeout.
  Timeline isolates Priority 1 root cause: last `reader-stat-failed` 02:43:21.080,
  queue file created 02:43:22.081 (complete 211-byte line), request
  02:43:22.089, client healthy/rendering through 02:43:38.828, but zero
  further stat-failed/open-failed/reader-observed/delivered events. Successful
  runs observed first command in 14-46ms. This matches the documented gen1158
  blocking stack `NtCreateFile -> CreateFileA -> _sopen_s -> fsopen ->
  basic_filebuf::open -> basic_ifstream` on this same file (3.7-4.7s; now
  12-16s or lost): worker thread still reopened queue file every 25ms, and
  CreateFile/open can block under OS/AV open latency. `getline`/`tellg` was
  not the cause. Corrected fix: `whole-game-entry.cpp` opens the queue once
  and keeps a persistent `std::ifstream` handle, logs
  `dev-loop.command.reader-opened` with `open_ms`/`slow_open`, and frame
  watchdog logs `dev-loop.command.reader-stalled` phase/stalled_ms;
  `parallel_test_runs.py` precreates empty isolated queue before launch and
  waits for `reader-opened` before scenario commands. Standalone
  `module_verify.py agent_command_queue_reader` now covers persistent-handle
  cases plus `slow_open` fault injection (reopen misses 400ms deadline with
  1200ms open; preopened persistent delivers within deadline) and remains
  PASS. Build note `1177c78d09b1`; change present in build 32fbf5 snapshot.

Build friction observed: failed preflight attempts (`31f95f` disk_low,
`857612` stale packet codegen) consume all pending notes; after concurrent
build request race, `creative-c02-agent3`'s `build-request-b10a38710ca5` /
attempt `game-dll-20261216T031631606575Z-32fbf5` became the active combined
build (generation 1314) with all fixes in snapshot. Agent1 rejected duplicate
request `da253b59ae0b`; pending proofs wait on 32fbf5 terminal status.


## Gen1314/gen1315 runtime verification, false hotswap recovery, and final combined build (2026-12-16 03:35-04:01Z)

- Build gen1314 succeeded (`b10a38710ca5` / attempt `32fbf5`, 17 compiled,
  933.16s) and included the persistent queue-reader fix, C01 stringField, and
  C05 coverageObject captions/voice_chat fix. Post-build hot-reload verification
  falsely marked it failed because it targeted stale shared client PID 29652,
  which had gracefully exited at 02:59:45.600Z (run 20261216_014726 journal).
  Agent1 backed up `.dev/hotswap-failed.json` / restored `ready.json`, restored
  published identity for gen1314, and verified fresh isolated loads.
- Gen1314 runtime evidence: queue reader `reader-opened` open_ms 0.16/0.17ms,
  zero reader-stalled events, all commands delivered promptly. C01 console
  `20261216_034041` PASS 25/25 (selftest passed, 7 mutations); C01
  persist_write `20261216_034439` PASS 2/2; persist_reopen `20261216_034512`
  PASS 5/5; C02 `20261216_034542` PASS 33/33 with bounded aggregation (server
  30 called events/561 calls, 9 aggregated calls=60 bursts; 31 luau.api.call
  events/561 calls; evidence docs/evidence/creative-kernel/c02-bounded-calling-evidence-20261216_034542.json);
  C05 completeness `20261216_034614` PASS 40/40 (4761 ticks, 9 checkpoints,
  verify 5417ms, evidence docs/evidence/creative-kernel/c05-completeness-evidence-20261216_034614.json).
- Gen1314 failures found: C01 lua `20261216_034150` failed 19/24 because C03
  wrapCreativeBindings gated unprefixed API keys against `creative.*` (fix
  note 7c33a45659c4); C05 vehicle `20261216_034821` failed when synchronous
  replay.verify_latest blocked main thread >17.5s in CreateFileA/NtCreateFile
  on the vehicle recording (async off-main fix note 33336e2853e3); C05
  mutations `20261216_035025` failed because actor_id_change verified with
  checkpoints_checked=0 when loadCheckpoints only read the current journal
  (fix: checkpoint sidecar + prepare-mutations copy, notes 64edf02bca32 /
  b78a834ad71c). C14 evaluator `_field_path` fixed to prefer payload fields
  over colliding top-level journal metadata (`reason` etc.), 18 tests PASS and
  creative-verify all PASS.
- Build gen1315 (`0a08c12fd963` / `81ef36`) published during verification with
  C04 integration + C03 demo fixes; it lacks the final C03/C05/checkpoint
  fixes, so it is not used for final proofs.
- Final combined build request `build-request-78a6916f33e2` / attempt
  `game-dll-20261216T040047920310Z-4df7ca` (generation 1316) is building with
  all four pending notes attached (7c33a45659c4, 33336e2853e3,
  b78a834ad71c, 64edf02bca32). Serialized final proofs will run on the
  published generation.


## Final combined generation 1316 proof results (2026-12-16 04:04-04:15Z) — all priority C01/C02/C05 PASS

- Build request `build-request-78a6916f33e2` / attempt
  `game-dll-20261216T040047920310Z-4df7ca` published generation 1316
  (`code_hash d8a61a9c6b3d7755f441f91f79fbd3d59d1f6b4282c05347f33be2a82917045a`,
  4 compiled / 769 skipped, 233.8s). Notes attached: `7c33a45659c4`,
  `33336e2853e3`, `b78a834ad71c`, `64edf02bca32`. `current.json` and
  `ready.json` both generation 1316; no 1316 hotswap-failed marker (normal
  launch verifier only reported leftover cleanup PIDs).
- Serialized pinned gen1316 runs, every result loaded_generation=1316 and
  game_dll_sha256 d8a61a9c...:
  - C01 console `20261216_040701` PASS 25/25 (selftest passed, mutations=7).
  - C01 lua `20261216_040738` PASS 24/24 (creative.* Lua parity equal=true for
    video and world; fix 7c33a45659c4 proven).
  - C01 persist_write `20261216_040812` PASS 2/2; persist_reopen
    `20261216_040830` PASS 5/5.
  - C02 capability_registry_v1 `20261216_040849` PASS 33/33; bounded
    aggregation server 29 called events cover 501 calls (8 aggregated calls=60,
    max 60), 30 luau.api.call events/501 calls; client 6 called events/4 calls.
  - C05 completeness `20261216_040913` PASS 40/40 (4675 ticks, verify 3280ms,
    9 checkpoints checked, inspect tick 600 checkpoint/tick verified).
  - C05 vehicle `20261216_041108` PASS 29/29 (705 ticks, 3 checkpoints,
    verify 416ms, inspect tick 60 checkpoint/tick verified; sidecar 14,408B).
  - C05 mutations `20261216_041313` PASS 6/6: four verified failures/source
    rejections (source_hash_mismatch; category_missing:damage_numbers;
    checkpoint_mismatch:actor_missing@tick=0; source_missing), zero
    verify.completed, zero export.failed.
- Command-queue reader runtime proof across all 8 runs: 8 reader-opened events
  open_ms 0.0875-0.3689ms, 0 reader-stalled events, observed==delivered counts
  (36/31/8/9/11/30/8/4). Priority 1 fixed on pinned generation.
- C05 main-thread responsiveness: terminal.command.completed for async
  verify/verify_latest occurred 0-1ms after command received in every run;
  worker verify durations were 3.28s completeness, 0.42s vehicle, 0.4-12.2s
  mutation fixtures while render path/frame events continued and zero
  stall-watchdog events occurred during any worker window. Evidence:
  `docs/evidence/creative-kernel/stage4-gen1316-runtime-evidence.json` and
  `docs/evidence/creative-kernel/stage4-gen1316-c05-async-responsiveness.json`.
- Unlocks after actual prerequisite verification: C06 (C01+C04+C05 source/
  compiler+runtime), C08 (C01+C03+C04+C15 first-slice decisions, WAV first/defer
  MP3/no new GPL), C09 (C01+C04+C15), and minimal C07 replay-to-music-to-export
  video slice (WAV first). Full C07 acceptance still waits C06/C08/C09; C03/C04
  own runtime scenario slots are open on gen1316; owner license/redistribution
  gates remain. No Gate 1/Gate 2 claims.

## C07 first playable slice coordination (2026-12-16)

- Contract/implementation notes:
  `docs/evidence/creative-c07/c07-interface-contract.md`.
- Agent 1 implemented `scripts/apps/video-editor.luau`,
  `config/gui/create-video-menu.json`, `gui-main.{h,cpp}` Create -> Video and
  `GUI_MENU_VIDEO_EDITOR` rendering/ticking, `luau-script-host.{h,cpp}`
  `launchVideoEditorProject`/`editorTick`/`video.preview`/`video.editor`/
  `video.export`, capability registry/docs entries, scenario
  `devscripts/scenarios/video_editor_slice_v1.json`, fixture
  `docs/evidence/creative-c07/c07_music.wav`, offline static+mutation test
  `devscripts/quality/test_creative_c07.py`, and spec decision log.
- Shared-owner contract agreed with peers: C01 kind=video project; C04 timeline
  `main` + `camera-main` position/rotation/fov property tracks; C08
  `audio.import`/`audio.clip` WAV path; C09 explicit `c09_composition` object
  (permissive C01 object schema by Agent2) and primary replay layer id
  `camera-main` for FOV evaluation; C09 export/open via
  `startVideoExport`/`videoExportStatus`/`openVideoExportOutput`.
- Shared build request `build-request-de6d35cdb60c` auto-approved
  (`auto:peers_idle`) with build-note `fb3601b21fbc`; offline checks PASS
  (C02 registry 11/11, C03 app layer, C07 static + 8/8 mutations, scenario
  canonical validator). Prior gen1326 attempt `27f0c5` failed only at
  `creative-video.cpp:3161 const codecStart` (C09; fixed by Agent3; C07 TUs
  cancelled before compile). Runtime proof pending published generation; this
  is an intermediate slice, not full C07 closure or Gate 1/Gate 2.
