# issue-be69eaf53717: Wire C0-C4 preflight (C3 syntax-only) into the build path and split mega-TUs/top fan-out headers for fast independent verification

## Human report (verbatim, immutable)

> Compile/preflight/link failures are 126/258 (48.8%) and compilation is 6,019.3s of 8,143.5s recent successful exec time; failed recent attempts compiled 328 TUs (5,233.8s) for no DLL; giant TUs (creative-video.cpp 193s; map-editor-commands 607s recorded) and headers with 20-760 dependents multiply cost. Existing build_preflight.py/module_verify.py/dependency_graph.py/hot-modules spec exist but are not wired into the build gate.


## Agent suggestion

### 2026-12-17T02:11:05.234Z — forensics-analysis

Implementation-ready plan (forensics 2026-12-16):

Phase 1 — wire existing C0-C4 checks (low behavior risk, immediate failure prevention):
1. Add dev-loop check path/record using existing devscripts/build_preflight.py (C0 freshness + C4 cached symbol index) and new C3 syntax-only mode reusing worker compiler/include/PCH/standard selection (source_uses_pch, ROCKETSIM_CXX20_SOURCES, flags identity) with memory_aware_jobs and below_normal priority; no link/publish/current.json mutation. Check record stores revision, snapshot path, changed paths, affected TU counts, per-header fanout, syntax checked/passed/failed, symbols missing/duplicate, estimate, elapsed ms.
2. In game_build_worker.py before full compile wave (around source_only_preflight / object cache scan, lines 2658-2710, 3369-3410), run C0/C1/C3/C4 for changed TUs when MIMITA_BUILD_GATES=enforce (migrate default warn->enforce after proof); abort before broad compile waves and return exact file:line error/owner; worker must not start full changed-header fanout before syntax check of direct changed TUs. Add expanded C3 `-fsyntax-only` cache by source hash+flags identity; integrate estimate/history.
3. Bind build request/check to revision check_id (spec build-preflight-and-admission.md): dev-loop rejects mismatched/stale check; check invalidated by any source/header/flag/PCH/generated input change; emit check.requested/started/stage/failed/passed/invalidated events. Keep compatibility path for urgent human builds.
4. C1 fanout budget with dependency_graph.py: report exact affected TU count and budget status for every changed header before compile; enforce report-only then ratchet gate per hot-modules spec; config header-fanout-allowlist.json exists.
Phase 2 — split hottest TUs/headers:
5. Order from timing summaries/spec: creative-video.cpp (325,328 bytes, 192.9s one TU), map-editor-commands.cpp (307s recorded), server-gamemode.cpp, luau-script-host.cpp, vehicle-system.cpp, replay-world.cpp; split along cohesive feature boundaries described in hot-modules spec/required splits, keeping public headers minimal/stable and preserving ABI where required. Add include lint/upward-edge checks (dependency_graph hot_to_cold_edges) and top header splits (structured-log.h, physics-types.h, movement-types.h, map-mesh-types.h, weapon-types.h, config.h, avatar-rig.h, actor-body.h).
6. Add extracted subsystem targets to existing config/module-targets.json and use devscripts/module_verify.py frozen-byte content cache for independent sub-second verification; no new build system.
7. Cache explainability: persist normalized identity diff, pre-build cache inventory, per-reason invalidation counts/examples, external dependency records, ccache stats; retain summaries beyond recent subset with request ids; use estimates for C5 (see issue-1d8c82e7b1ee).
8. Tests: add unit tests in devscripts/quality/test_game_build_preflight_ladder.py: syntax error fixture (temp C++ file via fake compiler/tool or approved check harness) reports exact file:line before wave; flags/PCH/standard identity match; stale revision invalidates; symbols missing fixture caught; header budget rejects new over-budget edge; no-op warm check timing assertion; changed-path preflight skips unrelated unchanged TUs. Extend test_game_build_timeout_classification/test_game_build_snapshot; add module targets compile tests for extracted TUs; verify existing behavior tests/scenarios pass after splits. Measure per-TU compile seconds before/after from attempt summaries and record in issue evidence.

Exact source refs: devscripts/build_preflight.py:1-400; devscripts/game_build_worker.py:123-160 (PCH exclusions), :1299 (flags_identity), :1442 (marker), :2658-2710/3369-3410 (compile/preflight), :508-590 (jobs); devscripts/module_verify.py; config/module-targets.json; devscripts/dependency_graph.py; docs/specs/dev-loop/build-preflight-and-admission.md; hot-modules-and-header-boundaries.md; build-performance-budget.md; report §4/§6/§11 rank 6, §12.1/12.2/12.4/12.5.
