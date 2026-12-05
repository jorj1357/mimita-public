# Creator Studio scratchpad run action

## Scope

Added `code_editor run` to execute the currently open in-memory Luau scratchpad
through the existing `LuauCodeEditor::runSource` and `LuauRuntime::execute`
owners. This provides a repeatable terminal and automation entry point; it does
not stand in for editing source in the UI or the full Creator Studio goal.

## Evidence

- Implementation and spec are on branch `codex/creative-studio`.
- Build request `build-request-760464e54c08` published as
  `game-dll-20261204T183416400586Z-a50b33`, generation 1032, with no compiler
  errors. Total time was 36.141 s (compile 22.641 s, link 5.312 s); four TUs
  compiled, slowest `src/mapeditor/map-editor.cpp` at 19.710 s. The embedded
  postmortem is `.dev/build-timings/game-dll-20261204T183416400586Z-a50b33.json`;
  the resource trace is the adjacent `.resource.jsonl`. A separate
  `game-generation.ready.postmortem` file was not present.
- The postmortem reported mean host CPU 61.16%, peak 100%, and minimum free RAM
  4559.3 MB over 36.125 s. Peak sample was during `codegen_check`; process
  attribution and runtime alignment have known gaps documented in
  `issue-136d4553ff92`. The host CPU aggregate does not reconcile with the
  reported 62.15% idle-process share in the same raw sample, so no cause is
  inferred.
- Isolated, hidden-window run `20261204_183905` pinned generation 1032 (DLL SHA
  `aaf784e444c7`). The root dev-loop delivered `mapeditor 1`, `code_editor
  open`, and `code_editor run`. Client journal
  `logs/2026-12-04/20261204_183905/client-01/events.jsonl` shows
  `code_editor.scratchpad.opened`, `luau.runtime.compile.succeeded`,
  `luau.runtime.execution.succeeded`, and `code_editor.scratchpad.run` for
  buffer `scratch-1`, sequence 1, 32 source bytes, success true, one safepoint.
  This proves the current buffer executed in the game client; it does not prove
  UI typing or visible rendering. The run was stopped and its journals remain.
- The attempted `zero-actor-floor` profile did not yield zero actors: the
  authoritative server journal reported one player and nine NPCs despite the
  profile setting `npc_count: 0` and launch arg `--no-npcs`. After editor open,
  549 of 4727 frames exceeded 4.167 ms (11.6%, worst window 83.170 ms), and
  139 of 2020 server ticks exceeded 16.667 ms (6.88%, maximum 57.843 ms). Full
  reports: `logs/2026-12-04/20261204_183905/frame-report.md` and
  `server-tick-report.md`. This workload misses both budgets and is not an
  accepted Creator Studio performance run.

## Next

Resolve the profile-to-live-NPC mismatch, then measure an intended editor
workload. Reestablish visible client input/capture to verify source edits in the
panel and Run button, malformed-source recovery, infinite-loop safepoints,
live reload, and same-PID editor state continuity. Continue into the
project-backed script workspace, safe game capabilities, and the remaining
media editors without reducing the full Creator Studio acceptance goal.
