# Creator Studio: open and run a project script in MiMITA

## Change

Connected `worldproject script-open <project-id> <script-id>` to the existing
Luau scratchpad. The selected working-copy document now carries its project,
script, path, source hash, and project head into the editor and its Run event.
The editor protects a modified buffer from accidental replacement and uses
the JSON configured title to show the selected document. The code-editor spec
records the event contract, limits, and measured runtime proof.

## Build evidence

- Build request: `build-request-2b7c83e938cb` (auto-approved
  `auto:no_peers`).
- DLL attempt: `game-dll-20261204T233306870024Z-4412c3`, published generation
  1044; build status succeeded, 5 compiled and 725 skipped, 32.922 seconds
  total, 22.344 seconds compile, 4.219 seconds link, no errors.
- Changed compiler inputs: `src/luau/luau-code-editor.cpp`,
  `src/luau/luau-code-editor.h`, and `src/mapeditor/map-editor-projects.cpp`.
- Postmortem: `.dev/build-timings/game-dll-20261204T233306870024Z-4412c3.json`.
  The slowest translation unit was `src/mapeditor/map-editor.cpp` at 19.510
  seconds. Host CPU peaked at 100%; minimum available memory was about 3,077
  MiB. The postmortem suggests keeping concurrent builds/tests off the critical
  path.

## Runtime evidence

- Pinned visible test run: `20261204_234000`; client PID 5640; EXE build
  `2026-12-04T23:02:41.343781Z:a1d0757fd664182576b6f7b6f3b15949f7200247c297084e1b07aeb18cab016a`;
  DLL generation 1044.
- The existing command path accepted `mapeditor 1`,
  `worldproject script-open creator_goal_live_1204 main`, and
  `code_editor run` without restarting the client.
- `code_editor.script.document.opened` recorded source SHA-256/revision
  `fffe78611199b6a52147cb2c9ee236c07a3bb470db7771c65007aa4f34977b80` and
  project head
  `e2305cce8f475e516f819b665312d86a233f75ca20e9058c5a61d10df74e9023`.
- `code_editor.scratchpad.rendered` reported 10 configured elements, a valid
  JSON layout, focus, and submitted drawing. A captured live frame showed the
  selected project path and `return 6 * 7` source.
- `code_editor.scratchpad.run` recorded the same project/script identity and
  base hash, 12 source bytes, and `succeeded=true` with one safepoint.
- Journal: `logs/2026-12-04/20261204_234000/client-01/events.jsonl`.

## Performance and limits

- Frame report: `creator-studio-p0-2-frame-report.json`; 281
  `PERFORMANCE_FRAME` rows, with p95 of the `p95_frame_ms` distribution at
  5.644 ms against the 4.167 ms 240 FPS budget. There are also 1,392 frame-slice
  rows, including a 1,629.741 ms startup/outlier maximum.
- Server report: `creator-studio-p0-2-server-tick-report.json`; 282 tick
  windows, `total_max_ms` p95 7.624 ms and maximum 70.986 ms. This does not
  establish that every server tick met the 16.667 ms 60 Hz budget.
- P0.2 proves open/render/run for persisted source. It does not prove saving
  edited text back to the project, a script tree, C++ game API bindings, a
  world-script scheduler, the sandwich-shop loop, video/audio editor goals, or
  the integrated performance target.

