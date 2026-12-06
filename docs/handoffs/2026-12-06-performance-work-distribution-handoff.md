# Performance work distribution — Phase 0 complete, Phases 1-5 next

- Date: 2026-12-06 UTC
- Agent: performance-work-distribution
- Status: Phase 0 complete and runtime-verified. Phases 1-5 are specified/planned but not started.

## What is done

### Specs (landed)
- `docs/specs/performance/magic-wand-computational-architecture.md`: work distribution (GPU throughput / CPU workers / main records commands); GL single-thread; render-submit thread only after a measured A/B; Decision log.
- `docs/specs/performance/performance.md`: Normal per-phase budgets fixed to sum <= 4.167 ms (was 4.5 ms); Decision log.
- `docs/specs/performance/culling-and-work-avoidance.md`: instancing/batching, <=1.0 ms scope targets, prewarm, effect caps promoted to MUST.
- `docs/specs/performance/server-tick-budget.md`: sim thread owns state; NPC think + net I/O off-thread only as immutable work with ordered apply.
- `docs/specs/simulation/time-and-ordering.md`: determinism across threads.
- `docs/specs/networking/networking.md`: receive/send off-thread, ordered authoritative apply.
- `docs/changelog/TEMPLATE.md` + `devscripts/changelog.py --validate` + `AGENTS.md`/`docs/ROUTER.md`: changelogs require a Decision record (problem, rejected alternatives, chosen, falsifiable check).
- `docs/specs/dev-loop/agent-coordination.md` + `AGENTS.md`: a minimal, behavior-neutral, disjoint compile defect in a leased file may be auto-fixed without waiting, if validated and recorded.

### Phase 0 code (published, runtime-verified)
- `src/game/render-bridge-module.cpp`: real draw-call/mesh/triangle counters fed to `Perf::state()`.
- `src/perf/perf-frame.cpp`: `client.frame.gate` adds `cpu_ms`, `cpu_ms_per_frame`, `page_faults`, `swap_ms`, `hitch_count`; new `client.frame.hitch` event; `swap_ms` reads the Swap scope self time.
- `src/debug/structured-log.cpp` (resident/EXE): when rotation fails, warn once and keep writing past the segment cap (tree cap still applies).

### Issue
- `issue-dbe71fdad85c`: structured journal logger is resident/EXE, not hot-reloadable; make the logger hot over time with a crash-safe resident sink.

## Evidence (pinned)
- Game DLL generation **1054** (`game-dll-20261206T005645458024Z-0131d1`, 60.19 s): draw counters + gate/hitch.
- Game DLL generation **1057** (`game-dll-20261206T014243224192Z-5e0a4e`, 22.1 s): fixed `swap_ms`.
- EXE artifact `2026-12-06T01:10:15.187977Z` (`mimita.exe` sha256 `b0129739...`): compiled `structured-log.cpp` no-drop (artifact is `published_stale`; source changed during build).
- Run `20261206_011856` (gen 1054, `dust2cyberiav4`, isolated visible): 81/81 resource windows non-zero; 593 draw calls/frame; 1,120,496 triangles; 49 `client.frame.hitch`; gate `cpu_ms`/`page_faults`/`hitch_count` present.
- Run `20261206_014524` (gen 1057, isolated visible): `swap_ms` median 0.80 ms / last 0.93 ms, matching resource-window Swap self 0.916 ms; 37,200 draw calls/window; 1,531,856 triangles.
- Changelog: `docs/changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md` (passes `changelog.py --validate`).

## Open items (in order)

1. **Journal >100 MB proof**: the no-drop rotation is compiled into the new EXE; no run has reached the cap. Run a long client/server pair and confirm the journal keeps writing past 100 MB with at most one rotation-failure warning.
2. **Phase 1 — instanced actors** (biggest client win): batch rigid-part actors by mesh into instanced draws; GPU outline pass; GPU particles; persistent world buffers. Targets: `NetworkEntities`/`PlayerBody`/`PlayerOutline`/`EffectParts` <= 1.0 ms each at 25 visible actors. Verify draw-call drop and visuals.
3. **Phase 2 — workers**: animation pose at 60 Hz + interpolate; culling prep; asset decode; network receive/send off main. Main thread records commands only.
4. **Phase 3 — hitches**: async asset streaming + PBO uploads; precompile shaders; pre-cook navmesh; no hot-frame GPU readback/realloc.
5. **Phase 4 — server 60 Hz**: NPC sub-phase instrumentation (nav/movement/combat/collision/animation), then cadence/time-slice; parallel per-actor AI only with deterministic ordering proof.
6. **Phase 5 — optional**: GL 4.3+ compute/multi-draw-indirect GPU-driven culling, A/B measured.
7. **`issue-dbe71fdad85c`**: investigate why `structured-log.cpp` is resident; split a hot logger from the resident crash sink.

## Cautions
- The live run `20261206_002739` is stale (older DLL); do not treat it as current evidence. Do not stop it.
- One shared build at a time; use the build-note + request + auto-approve protocol. The tree is churning with other agents (vehicles/player-animation), so expect `source_changed_during_build`.
- The isolated test profile default map `atdm` has no config; pass `--test-map dust2cyberiav4`.
- Unfocused isolated windows are diagnostic, not visual acceptance.

## Context
- User direction: GPU/CPU split, 240 FPS consistent, hitches are the main issue, net off main thread, make the logger hot-reloadable, auto-fix simple leased-file build breaks.
- Context ids: `ctx-a3f94c7c9b85`, `ctx-23ee46f5b779`, `ctx-9bb848f71f7c`, `ctx-b1a0687b22d3`, `ctx-8945a2361062`.
- Issue: `issue-8bfc1ca56222`, `issue-dbe71fdad85c`.
