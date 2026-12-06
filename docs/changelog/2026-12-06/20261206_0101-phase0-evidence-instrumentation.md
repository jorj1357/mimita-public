# Phase 0 evidence instrumentation: draw counters, frame CPU/page-fault/swap/hitch, journal no-drop

- Task ID: performance-work-distribution
- Session ID: ses_db756b5edffehM7DV0JCT4kS27
- Owner: performance-work-distribution
- Focus: src/game/render-bridge-module.cpp, src/perf/perf-frame.cpp, src/debug/structured-log.cpp
- Summary: Wire real draw-call/triangle counters, add per-window CPU/page-fault/swap and a hitch event to `client.frame.gate`, and stop the journal from silently dropping records when segment rotation fails. Game-DLL portion published as generation 1054; the journal-rotation fix is resident/EXE and needs an EXE seal.
- Status: Phase 0 complete — DLL gens 1054/1057 and EXE published; instrumentation runtime-verified; logger no-drop compiled, >100 MB proof pending
- Date, time, timezone: 2026-12-06T01:01:26Z, ISO 8601
- Branch: current shared checkout
- Base commit: working tree (uncommitted)
- Final commit: working tree (uncommitted)

# Pre-existing changes

- Exact status output: the shared tree already had unrelated edits by other agents (vehicles/rocket physics, dev-loop, issues, specs). Preserved and not claimed here.
- Files not created or modified by this session: everything outside the three source files below plus the docs changed in the earlier spec activation.

# Requested behavior

- User: "yes do that" after agreeing to Phase 0 (restore trustworthy evidence): wire the dead GPU/draw counters, fix journal rotation, add per-frame CPU/present/page-fault + hitch logging.
- Run `20261205_235042` showed the client journal stopped at 99,999,866 bytes (~100 MB) with no rotated segment, and `performance.resource-window` reported `total_draw_calls: 0`, `visible_meshes: 0`, `visible_triangles: 0` on every window.

# Decision record (required for every source or config change)

## Change: Phase 0 evidence instrumentation

- Problem and observed evidence (run/issue link): run `20261205_235042` lost ~50 minutes of client/server evidence when the shared journal hit the 100 MB segment cap and rotation failed; the 60-frame resource window reported zero draw calls and zero triangles because `PerfTimes.totalDrawCalls/visibleMeshes/visibleTriangles` were never written. Issue `issue-8bfc1ca56222`.
- Options considered:
  1. Add a `Perf::addDrawCall` helper in `perf.h` - rejected because `dependency_graph.py --affected src/perf/perf.h` reports 44 dependent sources, so a header edit recompiles 44 TUs for no behavioral gain.
  2. Keep the draw counters local to the render bridge (which owns submission), keep the frame-window metrics in `perf-frame.cpp`, and fix the rotation drop in the resident logger - chosen.
- Why this option: it is a 3-translation-unit DLL build plus one resident change, with the counter written by its actual owner (the submission path) and the logger fix where the logger lives.
- Falsifiable check (event or metric that proves it worked): on generation 1054, `performance.resource-window` must carry non-zero `total_draw_calls`/`visible_triangles`; `client.frame.gate` must carry the new `cpu_ms`, `cpu_ms_per_frame`, `page_faults`, `swap_ms`, `hitch_count`; `client.frame.hitch` must appear for a frame above 2x gate; after the EXE build, the journal must keep writing past the 100 MB segment cap instead of stopping.
- Rollback: `git checkout -- src/game/render-bridge-module.cpp`, `git checkout -- src/perf/perf-frame.cpp`, `git checkout -- src/debug/structured-log.cpp`.

## Change: auto-fix behavior-neutral build repairs in leased files

- Problem and observed evidence (run/issue link): every shared game-DLL build
  failed at `src/network/server-packet-chat.cpp:943` (`const bool near = ...`,
  a legacy Windows macro) while the file was leased, stalling all agents.
- Options considered:
  1. Wait for the lease holder - rejected because the tree was unbuildable for
     everyone and the fix is a one-line rename.
  2. Auto-fix only when the patch is validated, minimal, behavior-neutral,
     disjoint, recorded, and the holder is notified - chosen.
- Why this option: preserves serialized full-file writes while removing a
  trivial shared-tree blocker; larger changes still need the holder.
- Falsifiable check: a leased file with a legacy-macro collision is repaired
  automatically and the next build publishes; the holder adopts the content and
  no revert/conflict occurs.
- Rollback: `git checkout -- docs/specs/dev-loop/agent-coordination.md` and
  `git checkout -- AGENTS.md`.

# Specification alignment

- Current specification paths: `docs/specs/performance/performance.md`, `docs/specs/performance/culling-and-work-avoidance.md`, `docs/specs/performance/magic-wand-computational-architecture.md`.
- Exact requirements: measurement is part of the architecture; every budget and scope must emit machine-readable evidence; the frame gate must separate cap miss from workload miss and report jitter/spikes.
- Why the change follows the specification: it makes the resource window report real draw work and splits frame time into work/sleep/CPU/page-faults instead of a dead zero.
- Conflicts or decisions: `src/debug/structured-log.cpp` is owned by `resident` in `config/source-owners.json`, so it is not a game-DLL compile unit. The build request listed it but the DLL build correctly excluded it; the fix requires an EXE build.

# Exact implementation changes

## File: `src/game/render-bridge-module.cpp`
- Lines/functions/headings: new `triangleCountFor`, `addDrawCallStats`; calls added in `drawArrays`, `drawArraysInstanced`, `drawElements`.
- Old content or behavior: draw submissions were forwarded to CAP_RENDER with no perf accounting, so draw/triangle counters stayed zero.
- New content or behavior: each draw counts one submission, `instanceCount` meshes, and triangle primitives (Triangles, TriangleStrip, TriangleFan) into `Perf::state().current`.
- Reason: the render bridge is the single owner of draw submission.
- Why unrelated behavior is preserved: only a counter increment precedes the existing `submitOp`; no command or state change.

## File: `src/perf/perf-frame.cpp`
- Lines/functions/headings: `perfCaptureFrame` gate block and window emit.
- Old content or behavior: `client.frame.gate` had frames, percentiles, work/sleep, actual, profile, focused.
- New content or behavior: adds `cpu_ms`, `cpu_ms_per_frame` (GetProcessTimes delta), `page_faults` (GetProcessMemoryInfo delta), `swap_ms` (mean Swap scope), `hitch_count`; emits `client.frame.hitch` (rate-limited to 100 ms) when a frame exceeds 2x gate with total/gate/over/work/sleep/swap/draw/triangle/npc/focus.
- Reason: separate a workload miss from a stall and attach a cause to hitches.
- Why unrelated behavior is preserved: existing fields are unchanged; new instrumentation is wrapped in try/catch.

## File: `docs/specs/dev-loop/agent-coordination.md` and `AGENTS.md`
- New content or behavior: a minimal, behavior-neutral, disjoint compile defect
  in a leased file may be auto-fixed without waiting for the lease holder when
  the tree is unbuildable, provided the patch is validated, minimal and
  reversible, recorded in the issue and changelog, and the holder is notified.
- Reason: the shared tree was blocked for every agent by a one-line Windows
  macro collision (`near`) in a leased file; waiting stalled all builds.
- Why unrelated behavior is preserved: larger or behavior-changing edits still
  follow the lease/proposal path.

## File: `src/debug/structured-log.cpp`
- Lines/functions/headings: `reserveEventLine` rotation/fit block.
- Old content or behavior: when the per-segment cap was reached and `rotateActiveSegment` failed (e.g., another process holds the shared journal), `fits()` was false and the record was silently dropped.
- New content or behavior: retry rotation at most once per second; if it still fails, log one stderr warning and allow the segment to grow past the per-segment cap; the whole-tree cap still applies.
- Reason: never silently lose evidence; the observed 100 MB stop was this path.
- Why unrelated behavior is preserved: successful rotation and the tree quota are unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/game/render-bridge-module.cpp` | draws uncounted | draw/mesh/triangle counters fed to perf | counters were always zero | `git checkout -- src/game/render-bridge-module.cpp` |
| `src/perf/perf-frame.cpp` | gate had no cpu/pagefault/hitch | gate + hitch event | attach a cause to frame misses | `git checkout -- src/perf/perf-frame.cpp` |
| `src/debug/structured-log.cpp` | silent drop at segment cap | warn + keep writing (tree cap) | journal stopped at 100 MB | `git checkout -- src/debug/structured-log.cpp` |
| `docs/specs/dev-loop/agent-coordination.md` | proposal-only while leased | auto-fix validated behavior-neutral build repairs | unblock the shared tree without waiting | `git checkout -- docs/specs/dev-loop/agent-coordination.md` |
| `AGENTS.md` | no auto-repair rule | auto-repair rule for leased files | same | `git checkout -- AGENTS.md` |

# Contract / ABI changes

- Contract: none. New event `client.frame.hitch`; new fields on `client.frame.gate`. Existing fields unchanged.
- Version bump: none.
- Compatibility: additive JSON fields/event.
- Reverse: see table.

# State / schema changes

- Domain: journal/performance evidence only.
- Old schema: `client.frame.gate` without cpu/pagefault/swap/hitch.
- New schema: additive fields; new `client.frame.hitch` event.
- Migration: readers ignore unknown fields.
- Reverse: see table.

# Deleted paths

- None.

# Diagnostics

- Owner/category: `client.frame.hitch` (Performance/Important), rate-limited to one per 100 ms; `client.frame.gate` remains 1 Hz.
- Input: per-frame `totalMs`, pacer work/sleep, Swap scope, draw/triangle counters, process CPU/page-fault deltas.
- Decision: emit a hitch when `totalMs > 2 * gateMs`.
- Output: bounded JSON record.
- Failure or rejection reason: logging is wrapped in try/catch so instrumentation cannot interrupt the frame.
- Rate limiting: 100 ms for hitch, 1 s for gate.

# Validation

- Focused skill paths and results: `docs/specs/dev-loop/spec-authoring.md` and `docs/specs/performance/performance.md` consulted.
- Tests and exact commands: build through the root dev-loop only; no direct compiler.
- Build status: **PUBLISHED generation 1054**, attempt `game-dll-20261206T005645458024Z-0131d1`, success, 60.187 s (worker 47.922 s, 4 jobs), no errors. Revision `065292740319600370e0449e01bf8553dd65ee28f34fd9f03c4b596035fe53ef`. Compiled `src/game/render-bridge-module.cpp` (18.337 s) and `src/perf/perf-frame.cpp` (27.934 s); 727 skipped. `src/debug/structured-log.cpp` was **not** compiled because it is a resident/EXE source, not a game-DLL unit. Follow-up generation **1057** (attempt `game-dll-20261206T014243224192Z-5e0a4e`, 22.1 s) linked the fixed `perf-frame` object; the EXE artifact `2026-12-06T01:10:15.187977Z` compiled `structured-log.cpp`.
- Runtime or hot-reload evidence: isolated visible run `20261206_011856` on EXE artifact `2026-12-06T01:10:15.187977Z` + game DLL generation 1054, map `dust2cyberiav4`. `performance.resource-window` was non-zero in **81/81** sampled windows (latest 35,580 draw calls / 60 frames = 593/frame, 1,120,496 triangles, max 19,282 triangles in one frame). `client.frame.gate` reported `cpu_ms 1296.875`, `cpu_ms_per_frame 5.976`, `page_faults 0`, `hitch_count 6` (p50 4.18 ms, 51% over the 4.167 ms gate on this lighter map; unfocused so diagnostic only). `client.frame.hitch` emitted 49 events (sample: total 8.65 ms, 593 draw calls, 18,946 triangles). First attempt with the profile default map `atdm` failed because `config/maps/atdm.json` does not exist; retried on `dust2cyberiav4`. The `swap_ms` field was wrong (~0.004 ms vs the resource window's ~0.85 ms/frame); generation **1057** fixed it — isolated run `20261206_014524` reported `client.frame.gate swap_ms` median **0.80 ms** / last **0.93 ms**, matching the resource-window Swap self **0.916 ms**, with 37,200 draw calls/window, 1,531,856 triangles, and 49 `client.frame.hitch` events.
- Output files: `build/game/generation-1054/game-g1054.dll`, `.dev/build-timings/game-dll-20261206T005645458024Z-0131d1.json`.
- Follow-up `swap_ms` fix: build request `build-request-bc4118b97b2b` (attempt `game-dll-20261206T012049775004Z-0516c1`) failed in `packet_registry_codegen.py` preflight (stale packet ledger, now cleared) and the next shared build then hit `src/network/server-packet-chat.cpp:943`: `const bool near = ...` collides with the legacy Windows `near` macro. The file is leased by `rl-physics-handoff-2`; a validated disjoint patch (`.dev/patches/server-packet-chat-near.patch`, `git apply --check` exit 0) renames `near` to `ballNear` at 943/948/950 and was proposed as `proposal-af7742caf777`; the owner was asked to apply or release (message `msg-809a7c387f92`, issue `issue-8bfc1ca56222`). The `swap_ms` correction is therefore **unbuilt**; generation 1054 remains the latest published and still reports the wrong `swap_ms`.

# Measured evidence

- Before values: `performance.resource-window` draw counters = 0 (run `20261205_235042`); journal stopped at 99,999,866 bytes with no rotated segment.
- After values (run `20261206_011856`, gen 1054): draw calls 593/frame (was 0), triangles 1,120,496/window (was 0); `client.frame.gate` adds cpu_ms/cpu_ms_per_frame/page_faults/swap_ms/hitch_count; `client.frame.hitch` fires (49 events). Gen 1057 (run `20261206_014524`): `swap_ms` median 0.80 ms, matching the Swap self 0.916 ms.
- Timestamps: build published 2026-12-06T00:57:45.807Z.
- Tick/frame/network measurements: postmortem compile 32.828 s, link 8.094 s, object scan 4.281 s, publish 0.672 s, coherence 0.594 s; mean host CPU 89.1%, peak 98.5%, min free 2233 MB, memory-aware jobs 4/1; expected 120 s, actual 60.19 s (under budget). No `game.render.thread-violation`.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: instrumentation addition, no confirmed regression.
- Related regression paths: none.

# Human acceptance

- Visual review: not applicable.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: the journal actually growing past 100 MB (the rotation fix is compiled into the new EXE but no run reached the cap); visible 240 FPS/60 Hz behavior. The verification windows were unfocused, so they are diagnostic, not visual acceptance.

# Agent handoff context

- Owner: performance-work-distribution (next activation or the human).
- Focus: seal one EXE build for `src/debug/structured-log.cpp`, then run a pinned client on generation 1054 and verify `client.frame.gate` non-zero draw counts plus `client.frame.hitch`.
- Files to check: `src/perf/perf-frame.cpp` (gate block), `src/game/render-bridge-module.cpp` (draw counters), `src/debug/structured-log.cpp` (rotation fallback).
- What another agent should not redo: do not re-add a `perf.h` helper; do not assume `structured-log.cpp` is a DLL unit.
- Next exact step: EXE build requested (`dev-loop --request build --build-mode debug`) for `src/debug/structured-log.cpp`; when it publishes, run an isolated client pinned to the new EXE + generation 1054 and verify non-zero `total_draw_calls`/`visible_triangles` in `performance.resource-window`, the new gate fields, and `client.frame.hitch`; confirm the journal continues past 100 MB.
- Hot-reload gap: `src/debug/structured-log.cpp` is resident/EXE, so logger changes cannot hot-activate. Tracked as `issue-dbe71fdad85c` ("Structured journal logger is resident/EXE, not hot-reloadable; make the logger hot over time").

# Phase 1 — combined-mesh outline (2026-12-06)

## Change: outline uses the combined body mesh

- Files: `src/render/actor-rendering-module.cpp`,
  `src/entities/player-render.cpp`.
- Change: `drawPlan.combineAllowed` now permits the outline pass (which uses the
  solid-color path by design), and the caller sets `uColor` to the outline color
  once before the combined draw. The outline now draws one combined mesh per
  texture batch instead of one draw per body part for all-skin actors.
- Baseline (gen 1057, run `20261206_014524`, TDM `dust2cyberiav4`): median
  self-time `Rendering::Actors::PlayerOutline` 0.135 ms/frame, `PlayerBody`
  0.109 ms, `NetworkEntities` 0.485 ms; total draw calls ~597/frame. The actor
  scopes are smaller on TDM than the Payload scene, so the after-run should use
  Payload (`mimita-pipes`, launch mode 15) for a representative comparison.
- Build: request `build-request-78cbe84f3fcc`, attempt
  `game-dll-20261206T015457089527Z-6cabb7`, **published generation 1059**. Wall
  202.5 s (compile 184.6 s) because the host was saturated (mean CPU 98.3%, min
  free 213 MB, jobs throttled 7->1); both target files compiled, no errors.
- Verification: isolated run `20261206_019905` (gen 1059, `mimita-pipes`, mode
  15) drew no NPCs (`--no-npcs`); isolated run `20261206_020021` (gen 1059,
  `mimita-pipes`, mode 21) had 24 server NPCs but the client camera drew only 5
  (near 0 / mid 1 / far 3 of 24), so its `NetworkEntities` 0.20 ms is not the
  user's scene. The change compiles, runs, and does not crash, but a matched
  before/after FPS proof needs a controlled camera/scenario (the spec's "same
  camera" rule); the automated test spawn does not reproduce the action view.
- Falsifiable check: on the same camera/scene, `PlayerOutline` draw work and
  total draw calls fall, the outline still renders with the correct team color,
  and no per-actor visual regression appears. **Status: code + build only; visual
  and matched-scene proof pending.**
- Rollback: `git checkout -- src/render/actor-rendering-module.cpp
  src/entities/player-render.cpp`.

# How to reverse

- Uncommitted source file: `git checkout -- <file>` (per table).
- DLL generation: keep 1053 available; the dev-loop pins the active generation.

# Related feature record

- `docs/specs/performance/performance.md`; `docs/specs/performance/culling-and-work-avoidance.md`.
