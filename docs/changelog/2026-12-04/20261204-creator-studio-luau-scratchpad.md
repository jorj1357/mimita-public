# Creator Studio Luau scratchpad P0.1

## Scope

Added an initial in-game multiline Luau scratchpad over the Map Editor as the
first incremental slice of the larger Creator Studio goal. This does not
complete the project-backed code editor, audio editor, video editor, or
sandwich-shop authoring goal.

## Implementation

- Added an in-memory source buffer with keyboard editing, selection, clipboard,
  undo/redo, newline and indentation, a source-size cap, and Run through the
  existing `LuauRuntime::execute` owner.
- Added the `code_editor` terminal command and JSON layout at
  `config/gui/code-editor.json`.
- Routed Map Editor text input and rendering to the scratchpad and blocked
  world-edit input while its modal panel is open.
- Specified P0.1 behavior and bounded open/run/limit-rejected events in
  `docs/specs/creator-tools/code-editor.md`.

## Evidence

- Build request `build-request-aa09ac3f0516` was auto-approved as
  `auto:no_peers` and published as build
  `game-dll-20261204T181252248927Z-a2f288`, generation 1031. The attempt took
  39.672 s (compile 23.844 s, link 4.203 s, queue wait 0); four TUs compiled,
  with no compiler errors. `src/mapeditor/map-editor.cpp` was the slowest TU at
  20.655 s. Peak host CPU was 65.6%, minimum free memory was 2369.4 MB. The
  embedded postmortem is `.dev/build-timings/game-dll-20261204T181252248927Z-a2f288.json`;
  no separate `game-generation.ready.postmortem` file was present.
- Isolated run `20261204_181919` pinned generation 1031 and emitted
  `code_editor.scratchpad.opened` in
  `logs/2026-12-04/20261204_181919/client-01/events.jsonl` after the `mapeditor`
  and `code_editor` commands were delivered. This proves command routing and
  the open event in the client process.
- The captured game window was black, and Computer Use key/raise actions failed
  with `GetCursorPos failed: Access is denied`; a narrow Python foreground
  attempt also returned no foreground window. Editing, visible rendering,
  `code_editor.scratchpad.run`, malformed/infinite-loop runs, and human
  interaction are unproven. The agent-owned test run was stopped; its journals
  remain for inspection.
- Frame report:
  `logs/2026-12-04/20261204_181919/frame-report.md`. After the scratchpad open
  event, 771 frame windows covered 42,226 frames with 8,352 over-budget frames
  (19.8%); the worst reported frame was 3477.857 ms. Server tick report:
  `logs/2026-12-04/20261204_181919/server-tick-report.md`. During the 161
  server tick windows after the scratchpad opened, 389 of 9655 ticks exceeded
  16.667 ms (4.03%); the maximum was 60.618 ms. The full-run report also
  records startup stalls, including one 3064.598 ms tick before the scratchpad
  opened. This TDM validation workload fails the 240 FPS / 60 Hz budgets and
  does not identify the cause. It is not a representative accepted Creator
  Studio workload.
- Static checks run: `git diff --check`, JSON parsing of
  `config/gui/code-editor.json`, `python devscripts/check-control-coverage.py`,
  `python devscripts/check-reference-coverage.py`, and
  `python devscripts/source_manifest.py --check`; all returned exit code 0.
  These checks do not replace editor interaction or performance acceptance.

## Next

Resolve native UI capture/input for the exact isolated client, then edit and run
a valid program, malformed source, and an infinite loop and inspect the same
client journal. Fix the visual/UI blocker if it reproduces in a user-visible
session. Repeat with a controlled creator workload and diagnose the frame/tick
budget exceedances before claiming 240 FPS or 60 Hz acceptance.
