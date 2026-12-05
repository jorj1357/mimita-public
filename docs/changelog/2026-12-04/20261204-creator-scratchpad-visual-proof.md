# Creator Studio: scratchpad visual proof

## Objective

Verify the current Luau scratchpad through the actual pinned MiMITA process,
capture its visible state, and record the next concrete gap toward the full
Creator Studio goal.

## Work performed

- Inspected the visible MiMITA window first. It belonged to unverified server
  PID 16928, so it was left untouched.
- Started isolated run `20261204_185322` against game DLL generation 1032, but
  omitted the profile's matching launch mode. The CLI defaulted to mode 41
  TDM, and startup failed with “test client never produced
  `vehicle.input.local` (no seated local driver).” Stopped the isolated run
  through the root dev-loop and verified both processes had exited.
- Started corrected isolated run `20261204_185600`, pinned to generation 1032,
  mode 60 Vehicle Arena Free Play, map `rl_arena`, profile `vehicle-freeplay`,
  zero configured NPCs, client PID 26268, server PID 22920.
- Delivered `mapeditor 1`, `code_editor open`, and `code_editor run` through
  the root dev-loop. The client emitted `code_editor.scratchpad.opened` with
  `source_bytes=32`, then successful Luau compile/execution and
  `code_editor.scratchpad.run` with `run_sequence=1`, `succeeded=true`, and
  `safepoints=1`. This is evidence for the default in-memory buffer and
  terminal-to-runtime path only.
- Captured the isolated client window after opening the editor. The screenshot
  showed a black scene and no editor panel. The journal contained the
  map-editor render path event, while `MapEditor::render` calls
  `LuauCodeEditor::render`; no editor-specific render event proves that the
  panel drew. Visible UI acceptance remains incomplete.
- Computer Use keyboard injection failed with Windows `GetCursorPos` access
  denied. The user-authorized Python fallback verified the run manifest PID
  and target HWND but `SetForegroundWindow` was denied before any text was
  sent. Therefore this turn did not prove typing.
- Stopped run `20261204_185600` through the root dev-loop and verified both
  PIDs exited. Journals and reports remain under its run directory.

## Performance evidence

Persisted reports:

- `logs/2026-12-04/20261204_185600/creator-studio-frame-measurement.md`
- `logs/2026-12-04/20261204_185600/creator-studio-server-tick-measurement.md`

The frame report covers 250 `PERFORMANCE_FRAME` windows and 1,241
`performance.frame-slice` rows. Across the window summaries, p95 of
`p95_frame_ms` is 4.366 ms and p95 of `p99_frame_ms` is 6.007 ms. The maximum
`frame_max_ms` in the frame-slice series is 1,348.545 ms. The server report
covers 251 `performance.server-tick-window` rows: p95 `total_max_ms` is
4.774 ms and maximum is 23.284 ms. This zero-NPC editor-opening workload does
not meet the integrated 240 FPS / 60 Hz target and is not the full Creator
Studio acceptance workload.

## Review and next step

- The first proven path is still `code_editor open` / `code_editor run`; no
  source text was typed in this run, and no project script was saved.
- The first visible mismatch is after the scratchpad-open event: no panel is
  visible in the captured frame. The exact failed draw step remains unknown.
- Added this result to `docs/specs/creator-tools/code-editor.md` and the issue
  discussion for `issue-5534074d9309`.
- Next: add a bounded render event at the editor owner with process ID, open
  and focus state, source byte count, resolved layout bounds, and draw outcome;
  then fix the first missing render step and verify a visible panel plus typed
  source in a fresh pinned same-process run.

## Validation

- `git diff --check -- docs/specs/creator-tools/code-editor.md` passed.
- No source code, build, or DLL change was made in this turn.
- Focused review used `docs/skills/spec-behavior-review-v1.md`,
  `docs/workflows/runtime-scenario-validation.md`,
  `docs/specs/dev-loop/dev-loop.md`, `docs/specs/creator-tools/code-editor.md`,
  and `docs/specs/performance/performance.md`.
