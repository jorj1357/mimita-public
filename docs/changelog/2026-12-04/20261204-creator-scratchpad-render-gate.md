# Creator scratchpad render-gate evidence

## Change

- Added `code_editor.scratchpad.render_blocked` at the map-editor inactive
  early return, rate-limited to one event until the gate clears.
- Added `code_editor.scratchpad.rendered` after the scratchpad submits its UI
  draw helper calls, once per open. The event includes focus, panel/source
  rectangles, UI dimensions, and `draw_submitted=true`.
- Updated the code-editor event contract to distinguish helper submission from
  visible-pixel proof. A same-PID live frame remains required.

## Evidence

- Prior runtime run `20261204_185600` on generation 1032 emitted open and run
  events, but the captured client frame showed no panel. See issue
  `issue-5534074d9309` and its persisted measurement reports.
- Build `game-dll-20261204T191419541019Z-a618b5` published generation 1033
  successfully with SHA-256
  `3b4039e0ec9323d42c6a0b0ac9ae4f3aa81d14ec45fe4f83e36d4314526c024d`.
  It compiled three TUs, with no errors; total time was 25.39 seconds,
  including 16.796 seconds compile, 2.172 seconds link, and zero queue wait.
  The embedded postmortem is `.dev/build-timings/game-dll-20261204T191419541019Z-a618b5.json`;
  no standalone `game-generation.ready.postmortem` existed. It reports mean
  host CPU 46.27%, peak 74%, minimum free memory 3945.6 MB, and slowest TUs
  `map-editor.cpp` at 16.058 seconds and `luau-code-editor.cpp` at 5.797
  seconds. Its suggestion is to keep watching TUs, queue wait, header fanout,
  cache invalidations, and CPU/memory; there was no dominant phase.
- Run `20261204_191721` pinned generation 1033, DLL SHA prefix
  `3b4039e0ec93`, Vehicle Arena Free Play / `rl_arena`, zero NPCs. Client PID
  30676 emitted `code_editor.scratchpad.opened` and a
  `code_editor.scratchpad.rendered` event with nonzero geometry, focus, and
  `draw_submitted=true`; no `render_blocked` event appeared. Same-PID CUA
  screenshots showed no editor or map-editor panel. A temporary magenta panel
  color followed by `gui_load config/gui/code-editor.json` still showed no
  panel; the config was restored exactly to SHA-256
  `6c16bc125e284ddbf7d4b676485a08ab89ee01f8d696dac696fae6ca04d68d63`.
  The CUA Escape-key attempt failed with Windows access denied. No text was
  entered. `uiEndFrame` does call `uiFlushBatch`, so a missing final UI batch
  flush is ruled out; resolved layout color and actual GPU presentation remain
  unknown.
- Persisted frame measurements cover 89 `PERFORMANCE_FRAME` windows: p95 of
  `p95_frame_ms` was 4.647 ms, p95 of `p99_frame_ms` 7.905 ms, and the maximum
  `frame_max_ms` was 24.027 ms. Server measurements cover 1062 windows: p95
  `total_max_ms` was 5.006 ms and maximum 10127.060 ms. This workload missed
  the 240 FPS target and does not prove the full editor workload or 60 Hz.
- Stopped run `20261204_191721` through the root dev-loop; run manifest records
  both PIDs 27556 and 30676 stopped.
- Source trace placed `MapEditor::renderUI` inside the gameplay UI frame. Its
  inactive-map-editor early return can skip the open scratchpad render call.
  This is a hypothesis to measure, not a confirmed cause.
- Build note `6044d24519c1`; approved integration request
  `build-request-5887e7155e83`.

## Validation

- `git diff --check` passed for the edited C++ sources and code-editor spec.
- `git diff --check` passed, generation 1033 published, runtime events and
  same-PID screenshots were captured, measurements were persisted, and the
  isolated run was stopped. Visual acceptance failed; this changelog makes no
  240 FPS / 60 Hz acceptance claim.

## Scope

Visual acceptance remains open: the editor draw call was observed, but no
panel appeared in the captured live frame. Frame-time acceptance also remains
open for this workload.
