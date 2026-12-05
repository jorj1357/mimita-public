# Creator Studio scratchpad JSON presentation

## Changes

- Moved scratchpad labels, colors, geometry, source text, line-number styling, caret styling, and status formatting into `config/gui/code-editor.json`.
- Updated `src/luau/luau-code-editor.cpp` to draw from the current layout and emit `code_editor.scratchpad.layout_invalid` when required presentation values are missing. The matching rendered event reports ten configured elements and JSON validity.
- Updated `docs/specs/creator-tools/code-editor.md` so the event means JSON values were bound and draw helpers were submitted; it explicitly requires framebuffer evidence for visible pixels.

## Build evidence

- Build request: `build-request-8f2a1e2e3f64` (auto-approved).
- DLL attempt: `game-dll-20261204T210653430092Z-66bf0a`; published generation 1038, status `ok`, changed source `src/luau/luau-code-editor.cpp`.
- Build timing: 21.453 seconds total; 11.828 seconds compile; 3.422 seconds link; 2 TUs compiled, 727 skipped. Postmortem: `.dev/build-timings/game-dll-20261204T210653430092Z-66bf0a.json`.

## Runtime evidence

- Isolated run `20261204_210934`, client PID 808, server PID 13248, pinned game DLL generation 1038. The EXE artifact identity is `2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f`.
- Through the root dev-loop, `mapeditor 1` and `code_editor open` completed. The client journal recorded `code_editor.scratchpad.rendered` with `configured_elements=10`, `presentation_config_valid=true`, `draw_submitted=true`, and nonzero panel/source rectangles at `logs/2026-12-04/20261204_210934/client-01/events.jsonl`.
- `screenshot_at_tick now scratchpad-json-gen1038` returned `terminal.command.unknown`: this command is specified but not registered. No valid framebuffer screenshot was captured; visible-pixel acceptance remains open. Evidence was appended to screenshot issue `issue-89efbbc86535`.
- Runtime performance is diagnostic only and must be read from the persisted measurement report. This run does not establish the Creator Studio 240 FPS/60 Hz integrated target.

## Remaining work

- Register and implement the specified framebuffer screenshot path, then inspect the scratchpad pixels in the same pinned runtime.
- Prove live JSON repair after a layout fault without restarting the EXE.
- Continue the separate DAW/audio/TTS and Luau world-creation slices in the Creator Studio goal. No behavior completion is claimed.

## Performance measurement

- Client report: `logs/2026-12-04/20261204_210934/creator-studio-generation-1038-frame-measurement.md` sampled 1,111 frame-slice events and 225 one-second `PERFORMANCE_FRAME` windows. The p95 of `frame_p95_ms` was 6.623 ms (4.167 ms target); p95 of window `p99_frame_ms` was 9.627 ms.
- Server report: `logs/2026-12-04/20261204_210934/creator-studio-generation-1038-server-tick-measurement.md` sampled 226 server windows and 4 stall events. The p95 of `total_max_ms` was 45.188 ms (16.667 ms target).
- This five-NPC TDM workload misses both performance thresholds. These measurements are separate from the scratchpad JSON binding event and do not establish integrated Creator Studio performance.
