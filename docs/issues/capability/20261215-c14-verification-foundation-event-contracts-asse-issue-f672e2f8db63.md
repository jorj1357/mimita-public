# issue-f672e2f8db63: C14 Verification foundation: event contracts, assertion extensions, regression suite, mutation and fault/performance harness, Gate 1-2 protocol

## Human report (verbatim, immutable)

> For every capability, define precise assertions.


## Agent suggestion

### 2026-12-15T23:36:49.797Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: READY_NOW (parent prerequisite only; execute in parallel). Corrected dependencies: issue-7fa82d2dcce5.
Workstream capability IDs (9): CAP-REPLAY-EVENTS-MISSING, CAP-EVT-CANONICAL-JSONL, CAP-VERIFY-SCENARIO-RUNNER, CAP-VERIFY-SUITE-RUNNER, CAP-VERIFY-MUTATION-SPECIALIZED, CAP-VERIFY-FAULT-PARTIAL, CAP-VERIFY-CONVERGENCE-MISSING, CAP-VERIFY-PERF-HARNESS-PARTIAL, CAP-DOC-INVESTIGATION-PRECEDENT.
Effort/risk/reuse: M (2-5 agent-days for harness extensions/fixtures/reuse; no product behavior); risk: medium: assertion/evaluator drift; must extend existing runner/suite/badconn, not fork; reuse: dev-loop.py evaluator/scenario.assert; rl-regression.py suite runner; badconn fault presets; perf-goal-gate/check-json-contracts self-tests; measure-events.py.
Key events: replay.record.started, replay.record.stopped, replay.playback.started, replay.export.started, replay.export.progressed, replay.export.completed, replay.export.failed, replay.export.validated, creative.render.validated, scenario.started, scenario.step, scenario.assert
Key assertions: A-REC-01, A-REC-02, A-REC-03, A-REC-04, A-REC-05, A-RWE-01, A-RWE-02, A-RWE-03, A-RWE-04, A-EXP-01, A-EXP-02, A-EXP-03, A-EXP-04, A-EXP-05, A-EVT-01, A-EVT-02, A-EVT-03, A-TEST-01, A-TEST-02, A-TEST-03, A-TEST-04, A-PERF-01, A-PERF-02, A-PERF-03, A-PERF-04, A-GATE-01, A-GATE-02, A-GATE-03
Regression tests: T-REC-01, T-REC-02, T-EXP-01, T-EXP-02, T-TEST-01, T-TEST-02, T-TEST-03, T-FAULT-01, T-FAULT-02
Mutation tests: M-REC-01, M-REC-02, M-EXP-01, M-EXP-02, M-TEST-01, M-TEST-02, M-EVT-01
Visible scenarios: V-SINGLE-01, V-SINGLE-04, V-SINGLE-09, V-SINGLE-10, V-SINGLE-02, V-SINGLE-03, V-SINGLE-05, V-SINGLE-06, V-SINGLE-07, V-SINGLE-08, V-SINGLE-11, V-SINGLE-12, V-MULTI-01, V-MULTI-02, V-MULTI-03, V-MULTI-04, V-MULTI-05, V-MULTI-06, V-MULTI-07, V-MULTI-08, V-MULTI-09, V-MULTI-10, V-MULTI-11
Stage 3 corrections: Stage 3 corrections S3-001/002/003: scenario.assert already persists caller/generated assertion_id+tolerance+experiment_boundary+matched_event_refs and ordered/causal/approx assertions; reuse existing devscripts/rl-regression.py + scenarios/suites/ (4 suites already exist) instead of a new suite runner; reuse existing src/network/badconn latency/loss/reorder/blackout presets + commands instead of a new simulator. Remaining work: creative scenarios/suite manifests/fixture & operator mutation coverage, minimal duplicate/bandwidth/crash/partition/migration orchestration, convergence verifier, creative perf harness, Gate 1 pack. C14 is parent-only dependency and runs concurrently with C01/C02/C05/C15.

## User context

### 2026-12-15T23:41:47.302Z — opencode

<!-- user-context:ctx-24d881cfc08e -->
Context: `ctx-24d881cfc08e`
Source reference: `ses_d85279cc7ffeDakGj9AkhpcP6j:msg_27c156593001LBixKvsNVEEpt8`

> Begin Stage 4.
> 
> You are Agent 1 of 4 and the creative platform integration coordinator.
> 
> Claim and execute:
> 
> - `issue-f672e2f8db63` — C14 verification foundation.
> - `issue-9e9f2c635018` — C15 external reuse/licensing.
> 
> Three additional agents will independently implement C01, C02 and C05.
> 
> Coordinate shared interfaces, file ownership, dependencies, build scheduling and integration verification.
> 
> Reuse existing infrastructure rather than duplicating it.
> 
> Maintain the capability ledger and parent issue as the shared source of truth.
> 
> As dependencies become satisfied, identify and publish newly unlocked work.
> 
> Execute implementation and verification now. Do not stop at planning. Do not claim full Gate 1 or Gate 2 prematurely.

## Assignment

### 2026-12-15T23:44:08.958Z — opencode-creative-platform-agent1

Owner: opencode-creative-platform-agent1

## Agent suggestion

### 2026-12-16T00:07:23.621Z — opencode-creative-platform-agent1

Stage 4 Agent1 C14 implementation/verification update (no Gate1/Gate2 claim, no build/live product run):

Delivered pure verification foundation:
- devscripts/creative-verify.py: fixtures/mutations/convergence/perf/gate1-pack/fault-matrix/all, reusing dev-loop.py evaluator, measure-events.py helpers, rl-regression.py suites, badconn presets, delegating frame/tick gate to perf-goal-gate.py.
- devscripts/dev-loop.py: duplicate explicit assertion ID validation; optional finite non-negative tolerance for event_fields_equal/event_causal_link numeric comparisons.
- devscripts/rl-regression.py: generalized docstring/help for RL+non-RL suite manifests (existing 4 suites); no second suite runner.
- devscripts/quality/test_creative_verification.py (17 tests).
- docs/investigations/2026-12-15-creative-verification-gate1-pack.json (23 visible scenarios, 36 prompt steps, contract_only_not_executed, gate1_claimed=false).
- docs/investigations/2026-12-15-creative-verification-fault-matrix.json (14 F-* modes; 4 existing badconn reuse, 10 extension_needed; current config presets verified latency/loss/reorder/blackout).
- docs/investigations/2026-12-15-creative-verification-report.json persisted report.
- Evidence doc: docs/investigations/2026-12-15-creative-platform-stage4-agent1-evidence.md

Verification commands/results:
- creative-verify.py all: PASS (56 fixtures + 9 validation, 10 mutations + unrelated-error guard, 10 convergence cases, 4 perf cases, 23 gate1 scenarios/36 steps, 14 fault matrix modes).
- test_creative_verification.py 17 passed; test_dev_loop_scenario_contract.py 20 passed; test_rl_regression_suite.py 15 passed.
- No product implementation/build/EXE/live scenario run performed by Agent1.

Remaining C14 open items (honest): live creative scenario JSONs/suite baselines/baseline files and Gate1 visible execution depend on C01/C02/C05/C07 product features/approved builds; duplicate/bandwidth-cap/crash/partition/migration fault hooks + live fault runs; live creative performance workloads/hardware distributions. Gate1 pack is contract-only, not executed.

Ledger updated (CAP-VERIFY-CONVERGENCE-CHECK promoted IMPLEMENTED; C14 capability evidence/test fields updated; stage4 section added; counts 102: MISSING 38 PARTIAL 32 IMPLEMENTED 28 DUPLICATED 1 NATIVE_ONLY 1 VERIFIED 2).

## Agent suggestion

### 2026-12-16T01:13:37.528Z — opencode-creative-platform-agent1

Build postmortem recorded (AGENTS gate 6) for `game-dll-20261216T004823316459Z-b08bd7` / build-request-d4421570c000:
- Outcome: SUCCESS/published generation 1304, revision 9dc1804f95b3d96001b50fa6bd92842b3e1d9b70395f218f055ab4b98a8d2fc5, status ok, 761 sources, 110 compiled, 652 skipped, DLL build/game/generation-1304/game-g1304.dll. Notes: defb8eb487c6 (C01), 9abe8b7b6188 + 9e44bb998e36 (C02), 388bda450ca9 (C05).
- Measured time: total 1373.0s (compile 1324.9s, link 4.0s, object_scan 10.9s, publish 0.7s, validation 0.6s); queue_wait max 1309.0s, mean 117.6s; budget 180s -> over 7.6x.
- Largest measured cause: 110-TU recompile/queue contention, driven by changed header fanout (`src/vehicles/vehicle-system.h` 25 dependents; vehicle-control-arbiter.h; vehicle AI integration was in the same shared snapshot) plus host resource pressure (peak CPU 100%, min free RAM 534 MB; worker capacity oscillated 1<->2 via host_saturated_aggressive_jobs/memory_aware_jobs). Slowest TUs: map-editor.cpp 97.2s (queue 218s), main-systems.cpp 86.5s (queue 132s), server-policy-module.cpp 52.6s, vehicle-system.cpp 44.4s (queue 512s), server-gamemode.cpp 43.8s (queue 686s). 32 object-cache invalidations (terminal.h dependents).
- Postmortem suggestions: reduce include/PCH fanout/split map-editor/main-systems; move concurrent builds/tests off critical path; worker pool starved/contended.
- Actions before next build request: (1) runtime-verify C01/C02/C05 on generation 1304 first (no rebuild yet); (2) queue/batch C03+C04+C10 source edits with build notes and check `dependency_graph.py --affected` for any header change (avoid broad headers terminal.h/vehicle-system.h/main-systems); (3) set realistic expected seconds / schedule when host contention lower; (4) record any avoidable failure (71ee4d 638s C02 `return luaL_error` compile error; 45cfceca1360 snapshot race from Agent1 WIP C10 file removal) as build-friction with evidence.
- Also recorded earlier: build-request-45cfceca1360 failed in ~13s because Agent1 created/removed a C10 WIP file in the shared tree while 45cf snapshot was in progress (FileNotFoundError src/terminal/creative-asset-commands.cpp); WIP files now staged outside repo; fresh clean notes/request d442 succeeded. Lesson: do not add/remove compiler-input files during snapshot/build; stage WIP outside repo until build completes.

## Agent suggestion

### 2026-12-16T01:53:16.963Z — opencode-creative-platform-agent1

Agent1 coordinator final status (2026-12-16 ~01:52Z):
- Compiler success: generation 1304/1305/1306/1309 published. gen1309 (build-request-cff744178bbd, attempt game-dll-20261216T014548291500Z-c69827) includes C01 selftest MIMITA_EVENTS_FILE fallback, C05 checkpoint journal fallback + General replay events/batched flush, Agent1 whole-game-entry command-reader patch, ONNX header snapshot path fix; C01/C05/C02 earlier fixes in gen1306.
- Runtime proof status: C02 gen1304 run 011520 PASS 33/33; bounded called-event fix in gen1305+ needs rerun. C01 gen1306 run 013036 24/25 (pipeline all pass, selftest mutations=7, only selftest journal lines=0); fix in gen1309 needs rerun. C05 gen1304 run 011159 INCONCLUSIVE (replay events filtered + verify timeout); fixes in gen1305/1309 need rerun.
- BLOCKER: isolated scenario command queue reader intermittently stops delivering appended commands after first 1-3 commands even with one run and no build (runs 011331, 013200, 013708, 014840: line present in .dev/agent-command-...jsonl but no terminal.command.received). Agent1 patched whole-game-entry.cpp reader to poll every 25ms without stat cache; gen1309 run 014840 still delivered only 2/3 commands before timeout. Root cause unresolved; no runtime verification claim until fixed. Serialized run order enforced; avoid overlapping runs/builds.
- Unlocks: C03->creative-c02-agent3, C04->creative-kernel-agent2, C10->opencode-creative-platform-agent1 based on C01+C02 source/compiler readiness (not runtime verified). C06/C08/C09/C07 still wait verified prerequisites; C10 spec updated, implementation WIP staged outside repo not integrated.
- Owner decisions genuinely blocking later acceptance: FFmpeg GPL binary redistribution/compliance (options A external subprocess with source/notice obligations / B replace with Media Foundation or permissive encoder / C LGPL-only dynamic with owner gate); MP3 encoder choice for C08 (A defer WAV-first / B external ffmpeg subprocess under redistribution gate / C approved LGPL/compatible encoder); C05 unsupported presentation categories deferral (explicit unsupported lists vs future mandatory owner-backed capabilities); optional OpenFX/LGPL/OTIO etc deferred. No other owner decision blocks current internal implementation.
- No Gate1/Gate2 claim; no product runtime verified claim; evidence docs contract/ledger/changelog updated.

## Agent suggestion

### 2026-12-16T04:17:48.398Z — opencode-creative-platform-agent1

Gen1316/C14 update: dev-loop.py _field_path now prefers event payload fields before colliding journal metadata (reason/result etc), regression test test_payload_field_preferred_over_colliding_journal_metadata added; test_creative_verification.py 18 PASS, creative-verify all PASS. C05 async responsiveness evidence persisted docs/evidence/creative-kernel/stage4-gen1316-c05-async-responsiveness.json: frame thread terminal completed 0-1ms for verify commands, zero stall-watchdog during worker windows. Spec decision log updated in creative-platform-architecture.md.

## Agent suggestion

### 2026-12-17T22:07:54.608Z — human-usability-wave

2026-12-17 human playtesting regression added verification requirements: rendered text pixels/clipping/containment/hitbox alignment, project persistence/restart/CWD/discoverability, profile settings isolation, frame-stage budgets, overlay obstruction, screenshots + mutations. Offline static/mutation test devscripts/quality/test_human_usability.py (18 mutations) added; runtime metric/screenshot harness still open (issue-ddc439be608c).
